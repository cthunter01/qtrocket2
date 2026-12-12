package probe;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Random;

import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.UncertaintySpec;

/**
 * Milestone 7 run 2, part S4: QtRocket's own Monte Carlo draws (the user's decision U-M7-2 of 2026-12-10), computed
 * in Java from their definition in QtRocket's include/QtRocket/simulation/montecarlo/MonteCarloSampler.h, as an
 * independent reference of what MonteCarloSamplerTests pins. OpenRocket's own MonteCarloDistribution.sample() draws
 * every variation, fed a java.util.Random whose nextDouble() and nextGaussian() are QtRocket's GaussianRandom
 * (SplitMix64 and the polar method with StrictMath.log and StrictMath.sqrt; every other draw of the Random throws),
 * so that its LOG_NORMAL goes through Math.expm1 (StrictMath's fdlibm expm1, which GaussianRandom::strictExpm1()
 * transcribes); OpenRocket's MonteCarloSettings holds the uncertainties (its Builder's rules: a spread of 0 removed,
 * LOG_NORMAL only on relative parameters). The structure is OpenRocket's MonteCarloSampler's, the generator
 * QtRocket's: the master generator's state is the master seed widened to a long; its first thirteen draws seed the
 * parameters' generators in the enum's order, its fourteenth the simulation seeds' generator; a sample draws every
 * parameter in order, then its simulation seed, the upper 32 bits of the seed generator's next draw. Prints:
 * <ul>
 * <li>GAUSSIAN: the SHA-256 of the first 100,000 nextGaussian() of the seeds 42 and 12345 (eight bytes of the raw
 * bits each, little-endian), which GaussianRandomTests pins: the replica is QtRocket's generator;</li>
 * <li>SAMPLE: the first two samples of each of the twelve configurations of the digest, every variation as the hex
 * of its raw bits;</li>
 * <li>CONFIG and DIGEST: the SHA-256 of the samples of each configuration and of all of them: for each master seed
 * of 0, -1, 13579 and Integer.MIN_VALUE, and for each distribution of NORMAL, UNIFORM and LOG_NORMAL, the settings
 * with every parameter the distribution is available for at the spread of SPREADS (the Swing dialog's default
 * spreads in SI units), 1000 samples, each as its thirteen variations (eight bytes each) and its simulation seed
 * (four bytes), little-endian;</li>
 * <li>LOG_NORMAL: for MonteCarloSamplerTest's case (seed 31337, RECOVERY_DRAG log-normal 0.30, 500 samples), the
 * smallest variation and the mean of Math.log1p of the variations.</li>
 * </ul>
 */
public class MonteCarloSamplerProbe {

	/** Per parameter, in the enum's order. */
	private static final double[] SPREADS = { 1.0, 0.17453292519943295, 0.02, 0.017453292519943295,
			0.08726646259971647, 0.02, 0.005, 0.1, 0.1, 0.05, 0.1, 0.15, 0.5 };
	private static final int[] SEEDS = { 0, -1, 13579, Integer.MIN_VALUE };
	private static final int SAMPLES = 1000;

	public static void main(String[] args) throws NoSuchAlgorithmException {
		for (long seed : new long[] { 42, 12345 }) {
			GaussianRandom random = new GaussianRandom(seed);
			ByteBuffer bytes = ByteBuffer.allocate(100_000 * 8).order(ByteOrder.LITTLE_ENDIAN);
			for (int i = 0; i < 100_000; i++) {
				bytes.putDouble(random.nextGaussian());
			}
			System.out.println("GAUSSIAN seed=" + seed + " digest=" + sha256(bytes.array()));
		}

		MonteCarloParameter[] parameters = MonteCarloParameter.values();
		ByteBuffer all = ByteBuffer.allocate(SEEDS.length * 3 * SAMPLES * (parameters.length * 8 + 4))
				.order(ByteOrder.LITTLE_ENDIAN);
		for (int seed : SEEDS) {
			for (MonteCarloDistribution distribution : MonteCarloDistribution.values()) {
				MonteCarloSettings.Builder builder = MonteCarloSettings.builder().runCount(SAMPLES).seed(seed);
				for (MonteCarloParameter parameter : parameters) {
					if (!distribution.requiresRelativeParameter() || parameter.isRelative()) {
						builder.uncertainty(parameter, distribution, SPREADS[parameter.ordinal()]);
					}
				}
				Sampler sampler = new Sampler(builder.build());
				ByteBuffer config = ByteBuffer.allocate(SAMPLES * (parameters.length * 8 + 4))
						.order(ByteOrder.LITTLE_ENDIAN);
				for (int run = 1; run <= SAMPLES; run++) {
					double[] variations = new double[parameters.length];
					int simulationSeed = sampler.nextSample(variations);
					for (double variation : variations) {
						config.putDouble(variation);
						all.putDouble(variation);
					}
					config.putInt(simulationSeed);
					all.putInt(simulationSeed);
					if (run <= 2) {
						StringBuilder line = new StringBuilder("SAMPLE seed=" + seed + " distribution=" + distribution
								+ " run=" + run + " simulationSeed=" + simulationSeed);
						for (MonteCarloParameter parameter : parameters) {
							line.append(' ').append(parameter).append('=').append(hex(variations[parameter.ordinal()]));
						}
						System.out.println(line);
					}
				}
				System.out.println("CONFIG seed=" + seed + " distribution=" + distribution + " digest="
						+ sha256(config.array()));
			}
		}
		System.out.println("DIGEST " + sha256(all.array()));

		MonteCarloSettings logNormal = MonteCarloSettings.builder().runCount(500).seed(31337)
				.uncertainty(MonteCarloParameter.RECOVERY_DRAG, MonteCarloDistribution.LOG_NORMAL, 0.30).build();
		Sampler sampler = new Sampler(logNormal);
		double logTotal = 0;
		double smallest = Double.POSITIVE_INFINITY;
		for (int run = 1; run <= 500; run++) {
			double[] variations = new double[parameters.length];
			sampler.nextSample(variations);
			double variation = variations[MonteCarloParameter.RECOVERY_DRAG.ordinal()];
			smallest = Math.min(smallest, variation);
			logTotal += Math.log1p(variation);
		}
		System.out.println("LOG_NORMAL seed=31337 smallest=" + smallest + " mean_log1p=" + logTotal / 500);
	}

	/** QtRocket's MonteCarloSampler, the structure of OpenRocket's on QtRocket's generator. */
	private static final class Sampler {
		private final MonteCarloSettings settings;
		private final GaussianRandom[] parameterStreams = new GaussianRandom[MonteCarloParameter.values().length];
		private final GaussianRandom simulationSeedStream;

		Sampler(MonteCarloSettings settings) {
			this.settings = settings;
			GaussianRandom master = new GaussianRandom(settings.getSeed());
			for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
				parameterStreams[parameter.ordinal()] = new GaussianRandom(master.nextBits());
			}
			simulationSeedStream = new GaussianRandom(master.nextBits());
		}

		/** Fills the variations by ordinal and returns the simulation seed. */
		int nextSample(double[] variations) {
			for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
				UncertaintySpec uncertainty = settings.getUncertainty(parameter);
				variations[parameter.ordinal()] = uncertainty.distribution()
						.sample(parameterStreams[parameter.ordinal()], uncertainty.spread());
			}
			return (int) (simulationSeedStream.nextBits() >>> 32);
		}
	}

	/**
	 * QtRocket's GaussianRandom as a java.util.Random: SplitMix64 (Vigna's splitmix64.c) for nextBits(),
	 * nextDouble() its upper 53 bits times 2^-53, nextGaussian() Random's polar method on them with StrictMath's log
	 * and sqrt. Every other draw throws, so that nothing draws from java.util.Random's own generator.
	 */
	private static final class GaussianRandom extends Random {
		private static final long serialVersionUID = 1L;
		private long state;
		private double nextNextGaussian;
		private boolean haveNextNextGaussian;

		GaussianRandom(long seed) {
			super(0);
			state = seed;
		}

		long nextBits() {
			state += 0x9e3779b97f4a7c15L;
			long z = state;
			z = (z ^ (z >>> 30)) * 0xbf58476d1ce4e5b9L;
			z = (z ^ (z >>> 27)) * 0x94d049bb133111ebL;
			return z ^ (z >>> 31);
		}

		@Override
		public double nextDouble() {
			return (nextBits() >>> 11) * 0x1.0p-53;
		}

		@Override
		public double nextGaussian() {
			if (haveNextNextGaussian) {
				haveNextNextGaussian = false;
				return nextNextGaussian;
			}
			double v1;
			double v2;
			double s;
			do {
				v1 = 2 * nextDouble() - 1;
				v2 = 2 * nextDouble() - 1;
				s = v1 * v1 + v2 * v2;
			} while (s >= 1 || s == 0);
			double multiplier = StrictMath.sqrt(-2 * StrictMath.log(s) / s);
			nextNextGaussian = v2 * multiplier;
			haveNextNextGaussian = true;
			return v1 * multiplier;
		}

		@Override
		protected int next(int bits) {
			throw new UnsupportedOperationException("not QtRocket's generator");
		}
	}

	private static String hex(double value) {
		return String.format("%016x", Double.doubleToRawLongBits(value));
	}

	private static String sha256(byte[] bytes) throws NoSuchAlgorithmException {
		StringBuilder text = new StringBuilder();
		for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes)) {
			text.append(String.format("%02x", b));
		}
		return text.toString();
	}
}
