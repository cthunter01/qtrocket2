package probe;

import java.io.StringWriter;
import java.io.Writer;
import java.lang.reflect.Constructor;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.EnumMap;
import java.util.List;
import java.util.Map;
import java.util.function.Supplier;

import info.openrocket.core.simulation.montecarlo.DispersionStatistics;
import info.openrocket.core.simulation.montecarlo.LandingBodyFailure;
import info.openrocket.core.simulation.montecarlo.LandingPoint;
import info.openrocket.core.simulation.montecarlo.MetricStatistics;
import info.openrocket.core.simulation.montecarlo.MonteCarloBranchResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloMetric;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSample;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;

/**
 * Milestone 7 run 3, part M3: what OpenRocket's landing-dispersion statistics and CSV export give for fixed inputs,
 * without a flight (core simulation/montecarlo/DispersionStatistics and MetricStatistics; Swing
 * gui/simulation/LandingDispersionCsvExporter, package-private, called through reflection, as is MonteCarloSample's
 * package-private constructor). Prints:
 * <ul>
 * <li>DISPERSION: for each set of landing points (the M7 Monte Carlo scout's seven points, one point, a north line,
 * DispersionStatisticsTest's two sets, ten scattered points, two signed zeros), the count, the means, the
 * covariances, the mean range and bearing, the major axis' bearing, nearest-rank containment radii and the ellipses
 * at 0, 1, 2, 3 and -0 sigma, each value with the hex of its raw bits; then the messages of the
 * IllegalArgumentExceptions of an empty set, a probability outside (0, 1] and a sigma that is negative or not
 * finite;</li>
 * <li>METRIC: for each list of values (the scout's nine, MetricStatisticsTest's three, signed zeros, a single value,
 * a list whose sum depends on the order, ten values), the count, the extremes, the mean, the median, the standard
 * deviation and nearest-rank quantiles, with raw bits; then the messages of an empty list, a list without a finite
 * value and a probability outside (0, 1];</li>
 * <li>CSV: LandingDispersionCsvExporter.write() of two hand-made results (one with three flight branches, a failed
 * trajectory, a branch abort, a missing branch, non-finite and missing metrics, quotes, commas and a non-ASCII name,
 * landing points whose ranges from the pad are exact in every math library; one without any branch), the text
 * verbatim between the lines "== CSV name" and "== END" (the line separator of the probe's platform, "\n" on
 * Linux).</li>
 * </ul>
 */
public class MonteCarloStatisticsProbe {

	static String d(double value) {
		return Double.toString(value) + " [" + Long.toHexString(Double.doubleToRawLongBits(value)) + "]";
	}

	static String failure(Supplier<?> call) {
		try {
			call.get();
			return "no exception";
		} catch (RuntimeException exception) {
			return exception.getClass().getSimpleName() + ": " + exception.getMessage();
		}
	}

	public static void main(String[] args) throws Exception {
		dispersion();
		metric();
		csv();
	}

	// ---------------------------------------------------------------------------------------- dispersion

	static List<LandingPoint> points(double... coordinates) {
		List<LandingPoint> points = new ArrayList<>();
		for (int i = 0; i < coordinates.length; i += 2) {
			points.add(new LandingPoint("body", 0, "Body", coordinates[i], coordinates[i + 1]));
		}
		return points;
	}

	static void printDispersion(String name, List<LandingPoint> points, double... probabilities) {
		DispersionStatistics s = DispersionStatistics.from(points);
		System.out.println("DISPERSION " + name + " count=" + s.getSampleCount());
		System.out.println("  meanEast=" + d(s.getMeanEast()) + " meanNorth=" + d(s.getMeanNorth()));
		System.out.println("  covEE=" + d(s.getCovarianceEastEast()) + " covNN=" + d(s.getCovarianceNorthNorth())
				+ " covEN=" + d(s.getCovarianceEastNorth()));
		System.out.println("  meanRange=" + d(s.getMeanRangeFromPad()) + " meanBearing=" + d(s.getMeanBearing())
				+ " majorAxisBearing=" + d(s.getMajorAxisBearing()));
		for (double p : probabilities) {
			System.out.println("  R(" + p + ")=" + d(s.getContainmentRadius(p)));
		}
		for (double sigma : new double[] { 0, 1, 2, 3, -0.0 }) {
			DispersionStatistics.DispersionEllipse e = s.getEllipse(sigma);
			System.out.println("  ellipse(" + sigma + ") centre=(" + d(e.centerEast()) + ", " + d(e.centerNorth())
					+ ") a=" + d(e.semiMajor()) + " b=" + d(e.semiMinor()) + " angle=" + d(e.angle()));
		}
	}

	static void dispersion() {
		System.out.println("== DISPERSION");
		printDispersion("scout", points(12.5, -3.25, 40.0, 7.0, -5.5, 22.75, 18.0, 18.0, 3.0, -14.5, 27.25, 9.5,
				9.0, 1.0), 0.5, 0.9, 0.95, 1.0, 0.01);
		printDispersion("single", points(3, 4), 0.5, 1.0);
		printDispersion("northLine", points(0, 0, 0, 10), 0.5, 1.0);
		printDispersion("diamond", points(1, 0, -1, 0, 0, 2, 0, -2), 0.5, 0.9);
		printDispersion("eastLine", points(0, 0, 1, 0, 2, 0, 3, 0, 4, 0), 0.8, 0.2, 0.6000000000000001);
		printDispersion("ten", points(-3.5, 1.25, 7.0, -2.0, 0.5, 0.5, 11.0, 4.0, -8.25, -6.5, 2.0, 9.0, 5.5,
				-1.0, -0.75, 3.5, 6.25, 6.0, 1.0, -4.0), 0.1, 0.3, 0.7, 1e-300, 0.30000000000000004);
		printDispersion("zeros", points(-0.0, -0.0, -0.0, 0.0), 0.5, 1.0);
		DispersionStatistics s = DispersionStatistics.from(points(1, 2, 3, 4));
		System.out.println("  from(empty): " + failure(() -> DispersionStatistics.from(List.of())));
		System.out.println("  R(0): " + failure(() -> s.getContainmentRadius(0)));
		System.out.println("  R(-0.0): " + failure(() -> s.getContainmentRadius(-0.0)));
		System.out.println("  R(NaN): " + failure(() -> s.getContainmentRadius(Double.NaN)));
		System.out.println("  R(1.0000000000000002): " + failure(() -> s.getContainmentRadius(1.0000000000000002)));
		System.out.println("  ellipse(-1): " + failure(() -> s.getEllipse(-1)));
		System.out.println("  ellipse(NaN): " + failure(() -> s.getEllipse(Double.NaN)));
		System.out.println("  ellipse(Infinity): " + failure(() -> s.getEllipse(Double.POSITIVE_INFINITY)));
	}

	// -------------------------------------------------------------------------------------------- metric

	static void printMetric(String name, List<Double> values, double... probabilities) {
		MetricStatistics m = MetricStatistics.from(values);
		System.out.println("METRIC " + name + " count=" + m.getSampleCount() + " min=" + d(m.getMinimum()) + " max="
				+ d(m.getMaximum()));
		System.out.println("  mean=" + d(m.getMean()) + " median=" + d(m.getMedian()) + " sd="
				+ d(m.getStandardDeviation()));
		for (double p : probabilities) {
			System.out.println("  Q(" + p + ")=" + d(m.getQuantile(p)));
		}
	}

	static void metric() {
		System.out.println("== METRIC");
		printMetric("scout", List.of(310.5, 298.25, Double.NaN, 305.0, 301.75, 299.5, 312.0, Double.POSITIVE_INFINITY,
				300.0), 0.05, 0.95, 0.5, 1.0);
		printMetric("five", List.of(5.0, 1.0, 4.0, 2.0, 3.0), 0.05, 0.95);
		printMetric("finite", List.of(Double.NaN, 2.0, Double.POSITIVE_INFINITY, 4.0), 0.5);
		printMetric("even", List.of(1.0, 2.0, 4.0, 8.0), 0.5);
		printMetric("zeros", List.of(0.0, -0.0, 0.0, -0.0), 0.25, 0.5, 0.75, 1.0);
		printMetric("single", List.of(Double.NEGATIVE_INFINITY, 7.5, Double.NaN), 0.01, 1.0);
		printMetric("order", List.of(1e16, 1.0, -1e16, 1.0), 0.5);
		printMetric("ten", List.of(9.0, -1.5, 3.25, 7.0, 0.1, 2.2, -4.0, 5.5, 8.75, 6.0), 0.1, 0.3, 0.7, 1e-300,
				0.30000000000000004);
		MetricStatistics m = MetricStatistics.from(List.of(1.0, 2.0));
		System.out.println("  from(empty): " + failure(() -> MetricStatistics.from(List.of())));
		System.out.println("  from(NaN): " + failure(() -> MetricStatistics.from(List.of(Double.NaN))));
		System.out.println("  Q(0): " + failure(() -> m.getQuantile(0)));
		System.out.println("  Q(NaN): " + failure(() -> m.getQuantile(Double.NaN)));
		System.out.println("  Q(1.0000000000000002): " + failure(() -> m.getQuantile(1.0000000000000002)));
	}

	// ----------------------------------------------------------------------------------------------- csv

	static MonteCarloSample sample(int runNumber, int seed, Map<MonteCarloParameter, Double> variations)
			throws ReflectiveOperationException {
		Constructor<MonteCarloSample> constructor = MonteCarloSample.class.getDeclaredConstructor(int.class, int.class,
				Map.class);
		constructor.setAccessible(true);
		return constructor.newInstance(runNumber, seed, variations);
	}

	static MonteCarloSample nominal(int seed) throws ReflectiveOperationException {
		Method method = MonteCarloSample.class.getDeclaredMethod("nominal", int.class);
		method.setAccessible(true);
		return (MonteCarloSample) method.invoke(null, seed);
	}

	static Map<MonteCarloMetric, Double> metrics(double... values) {
		Map<MonteCarloMetric, Double> metrics = new EnumMap<>(MonteCarloMetric.class);
		MonteCarloMetric[] all = MonteCarloMetric.values();
		for (int i = 0; i < values.length; i += 2) {
			metrics.put(all[(int) values[i]], values[i + 1]);
		}
		return metrics;
	}

	static void printCsv(String name, MonteCarloResult result) throws ReflectiveOperationException {
		Class<?> exporter = Class.forName("info.openrocket.swing.gui.simulation.LandingDispersionCsvExporter");
		Method write = exporter.getDeclaredMethod("write", Writer.class, MonteCarloResult.class);
		write.setAccessible(true);
		StringWriter writer = new StringWriter();
		try {
			write.invoke(null, writer, result);
		} catch (InvocationTargetException exception) {
			throw new IllegalStateException(exception.getCause());
		}
		System.out.println("== CSV " + name);
		System.out.print(writer);
		System.out.println("== END");
	}

	static void csv() throws ReflectiveOperationException {
		MonteCarloSettings settings = MonteCarloSettings.builder().runCount(3).seed(-7)
				.uncertainty(MonteCarloParameter.THRUST, MonteCarloDistribution.LOG_NORMAL, 0.05)
				.uncertainty(MonteCarloParameter.WIND_DIRECTION, MonteCarloDistribution.UNIFORM, Math.toRadians(5))
				.uncertainty(MonteCarloParameter.DEPLOYMENT_DELAY, MonteCarloDistribution.NORMAL, 0.25)
				.uncertainty(MonteCarloParameter.WIND_SPEED, MonteCarloDistribution.NORMAL, 1.0).build();
		String booster = "Booster \"one\", left";
		String side = "Side \u00b0 boosters";

		MonteCarloRunResult nominalRun = new MonteCarloRunResult(nominal(-7),
				List.of(new LandingPoint("stage-a", 0, "Sustainer", 12.0, -5.0),
						new LandingPoint("stage-b", 1, booster, -0.75, 1.0)),
				List.of(),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer",
						metrics(0, 1234.5, 1, 1.0e7, 2, 0.75, 3, 3.0e-4, 4, 9.25, 5, 61.0, 6, 4.5), null),
						new MonteCarloBranchResult("stage-b", 1, booster,
								metrics(0, 250.0, 5, 12.125, 6, Double.NaN), null)),
				1234.5, 61.0, null);

		Map<MonteCarloParameter, Double> first = new EnumMap<>(MonteCarloParameter.class);
		for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
			first.put(parameter, 0.0);
		}
		first.put(MonteCarloParameter.WIND_SPEED, 0.5);
		first.put(MonteCarloParameter.WIND_DIRECTION, -0.012);
		first.put(MonteCarloParameter.THRUST, 0.031);
		first.put(MonteCarloParameter.DEPLOYMENT_DELAY, -0.0);
		MonteCarloRunResult run1 = new MonteCarloRunResult(sample(1, 123456, first),
				List.of(new LandingPoint("stage-a", 0, "Sustainer", 2.5, -6.0),
						new LandingPoint("stage-b", 1, booster, -40.0, 9.0)),
				List.of(),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer",
						metrics(0, 1200.0, 1, 99.5, 2, 0.3, 3, 120.0, 4, 9.0, 5, 60.0, 6, Double.POSITIVE_INFINITY),
						null),
						new MonteCarloBranchResult("stage-b", 1, booster, metrics(0, 240.0, 5, 12.0), null)),
				1200.0, 60.0, null);

		MonteCarloRunResult run2 = new MonteCarloRunResult(
				sample(2, -2147483648, Map.of(MonteCarloParameter.WIND_SPEED, -1.5)),
				List.of(), List.of(),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer", metrics(0, 15.0), null)),
				15.0, 2.5, "Motor \"C6-5\" failed, no thrust");

		MonteCarloRunResult run3 = new MonteCarloRunResult(
				sample(3, 2147483647, Map.of(MonteCarloParameter.THRUST, -0.04, MonteCarloParameter.WIND_DIRECTION,
						1.0E-5)),
				List.of(new LandingPoint("stage-c", 2, side, 0.0, -0.0)),
				List.of(new LandingBodyFailure("stage-a", 0, "Sustainer", "Stage began to tumble under thrust.")),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer", metrics(0, 800.0, 4, 7.5),
						"Stage began to tumble under thrust."),
						new MonteCarloBranchResult("stage-c", 2, side, metrics(5, 30.0, 6, 5.25), null)),
				800.0, 30.0, null);

		printCsv("branches", new MonteCarloResult(settings, nominalRun, List.of(run1, run2, run3), 1234));

		MonteCarloSettings plain = MonteCarloSettings.builder().runCount(2).seed(0).build();
		MonteCarloRunResult plainNominal = new MonteCarloRunResult(nominal(0), List.of(), Double.NaN, Double.NaN,
				null);
		MonteCarloRunResult plainRun1 = new MonteCarloRunResult(sample(1, 42, Map.of()), List.of(), 10.0, 1.0, null);
		MonteCarloRunResult plainRun2 = new MonteCarloRunResult(sample(2, -42, Map.of()), List.of(), Double.NaN,
				Double.NaN, "SimulationException");
		printCsv("noBranches", new MonteCarloResult(plain, plainNominal, List.of(plainRun1, plainRun2), 5));
	}
}
