package probe;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

/**
 * Milestone 7 run 2, part S4: JDK 17's StrictMath.expm1 (fdlibm's expm1, the algorithm behind OpenRocket's
 * Math.expm1 in MonteCarloDistribution.LOG_NORMAL), which QtRocket's GaussianRandom::strictExpm1() transcribes.
 * Plain JDK 17, no OpenRocket class:
 * <ul>
 * <li>EXPM1: StrictMath.expm1 of arguments chosen for every branch of fdlibm's expm1 (|x| below 2^-54, the
 * primary range, k = -1 and k = 1 on both sides of -0.25, k from -56 to 1024, the thresholds 56 ln 2 and
 * 709.78..., subnormal, infinite and NaN arguments), each argument and result as the hex of its raw bits and as
 * Double.toString, and whether Math.expm1 gives the same bits;</li>
 * <li>DIGEST: the SHA-256 of 100,000 arguments and of their StrictMath.expm1, each as the eight bytes of its raw
 * bits in little-endian order, the arguments made by QtRocket's SplitMix64 (GaussianRandom::nextBits(), seed
 * 20261212) as arguments() says, which GaussianRandomTests makes the same way; and how many of them Math.expm1
 * gives other bits for.</li>
 * </ul>
 */
public class StrictExpm1Probe {

	public static void main(String[] args) throws NoSuchAlgorithmException {
		double[] pinned = {
				0.0, -0.0, Double.MIN_VALUE, -Double.MIN_VALUE, Double.MIN_NORMAL, -Double.MIN_NORMAL,
				Double.longBitsToDouble(0x3c8fffffffffffffL), Double.longBitsToDouble(0x3c90000000000000L),
				-Double.longBitsToDouble(0x3c90000000000000L), 0x1.0p-30, 1.0e-10, -1.0e-10, 0.1, -0.1, 0.25, -0.25,
				Double.longBitsToDouble(0x3fd62e42fefa39efL), Double.longBitsToDouble(0x3fd62e42ffffffffL),
				Double.longBitsToDouble(0x3fd62e4300000000L), -Double.longBitsToDouble(0x3fd62e4300000000L), 0.4, -0.4,
				0.5, -0.5, 0.6, -0.6, 1.0, -1.0, Double.longBitsToDouble(0x3ff0a2b1ffffffffL),
				Double.longBitsToDouble(0x3ff0a2b200000000L), -Double.longBitsToDouble(0x3ff0a2b200000000L), 1.5, -1.5,
				2.0, -2.0, 5.0, -5.0, 10.0, -10.0, 13.5, 14.0, 20.0, -20.0, 30.0, -30.0, 38.0, -38.0, 38.8, -38.8,
				Double.longBitsToDouble(0x4043687a00000000L), -Double.longBitsToDouble(0x4043687a00000000L),
				Double.longBitsToDouble(0x404368799fffffffL), -Double.longBitsToDouble(0x404368799fffffffL), 39.0,
				39.5, 40.0, -40.0, 100.0, -100.0, 700.0, -700.0, 709.0, 709.5, 709.78, 709.782712893384,
				Math.nextUp(709.782712893384), 710.0, -745.0, 1.0e300, -1.0e300, Double.MAX_VALUE, -Double.MAX_VALUE,
				Double.POSITIVE_INFINITY, Double.NEGATIVE_INFINITY, Double.NaN };
		for (double x : pinned) {
			double strict = StrictMath.expm1(x);
			double math = Math.expm1(x);
			System.out.println("EXPM1 " + hex(x) + " " + x + " -> " + hex(strict) + " " + strict + " math="
					+ (Double.doubleToRawLongBits(math) == Double.doubleToRawLongBits(strict) ? "same" : hex(math)));
		}

		ByteBuffer arguments = ByteBuffer.allocate(COUNT * 8).order(ByteOrder.LITTLE_ENDIAN);
		ByteBuffer results = ByteBuffer.allocate(COUNT * 8).order(ByteOrder.LITTLE_ENDIAN);
		int mathDifferences = 0;
		int[] kinds = new int[5];
		for (double x : arguments()) {
			double strict = StrictMath.expm1(x);
			arguments.putDouble(x);
			results.putDouble(strict);
			if (Double.doubleToRawLongBits(Math.expm1(x)) != Double.doubleToRawLongBits(strict)) {
				mathDifferences++;
			}
			kinds[kind(x, strict)]++;
		}
		System.out.println("DIGEST arguments=" + sha256(arguments.array()) + " results=" + sha256(results.array())
				+ " count=" + COUNT + " math_differences=" + mathDifferences);
		System.out.println("KINDS minus_one=" + kinds[0] + " itself=" + kinds[1] + " infinite=" + kinds[2]
				+ " zero=" + kinds[3] + " other=" + kinds[4]);
	}

	private static final int COUNT = 100_000;

	/**
	 * The 100,000 arguments of the digest, from a SplitMix64 of the seed 20261212 (u: a nextDouble(), the upper 53
	 * bits times 2^-53), by the index i modulo 5: (2u - 1) * 40 (k from -58 to 57, and below -56 ln 2); (2u - 1) *
	 * 0.75 (the primary range and k = +-1); the 64 bits of a nextBits() as a double, drawn again while they are an
	 * infinity or a NaN (every exponent, either sign, subnormal numbers too); (2u - 1) * 2^e with e the upper six bits
	 * of a nextBits() minus 60, the power of two made of its bits (u first; |x| from 2^-113 to 8, the threshold 2^-54
	 * among them); 700 + 20u (the overflow threshold).
	 */
	private static double[] arguments() {
		SplitMix64 random = new SplitMix64(20261212L);
		double[] values = new double[COUNT];
		for (int i = 0; i < COUNT; i++) {
			switch (i % 5) {
			case 0 -> values[i] = (2 * random.nextDouble() - 1) * 40;
			case 1 -> values[i] = (2 * random.nextDouble() - 1) * 0.75;
			case 2 -> {
				long bits = random.nextBits();
				while (((bits >>> 52) & 0x7ffL) == 0x7ffL) {
					bits = random.nextBits();
				}
				values[i] = Double.longBitsToDouble(bits);
			}
			case 3 -> {
				double centered = 2 * random.nextDouble() - 1;
				int exponent = (int) (random.nextBits() >>> 58) - 60;
				values[i] = centered * Double.longBitsToDouble((long) (exponent + 1023) << 52);
			}
			default -> values[i] = 700 + 20 * random.nextDouble();
			}
		}
		return values;
	}

	/** 0: -1, 1: the argument itself, 2: +infinity, 3: zero, 4: anything else. */
	private static int kind(double x, double result) {
		if (result == -1.0) {
			return 0;
		}
		if (Double.doubleToRawLongBits(result) == Double.doubleToRawLongBits(x)) {
			return 1;
		}
		if (result == Double.POSITIVE_INFINITY) {
			return 2;
		}
		return result == 0 ? 3 : 4;
	}

	/** QtRocket's GaussianRandom::nextBits() and nextDouble() (SplitMix64, Vigna's splitmix64.c). */
	private static final class SplitMix64 {
		private long state;

		SplitMix64(long seed) {
			state = seed;
		}

		long nextBits() {
			state += 0x9e3779b97f4a7c15L;
			long z = state;
			z = (z ^ (z >>> 30)) * 0xbf58476d1ce4e5b9L;
			z = (z ^ (z >>> 27)) * 0x94d049bb133111ebL;
			return z ^ (z >>> 31);
		}

		double nextDouble() {
			return (nextBits() >>> 11) * 0x1.0p-53;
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
