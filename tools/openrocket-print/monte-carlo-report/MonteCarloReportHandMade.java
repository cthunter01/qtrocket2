package info.openrocket.swing.gui.print;

import java.util.ArrayList;
import java.util.EnumMap;
import java.util.List;
import java.util.Map;

import info.openrocket.core.simulation.montecarlo.LandingBodyFailure;
import info.openrocket.core.simulation.montecarlo.LandingPoint;
import info.openrocket.core.simulation.montecarlo.MonteCarloBranchResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloMetric;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloReportSamples;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.UncertaintySpec;

/**
 * The hand-made cases of the family monte-carlo-report (README.md): results that no flight gave, each made to meet
 * one edge of the report. A result is put together from MonteCarloRunResults as MonteCarloSimulationRunner makes
 * them (a trajectory-wide failure has neither landing points nor branches; a body that did not land has a
 * LandingBodyFailure; a branch that failed has its message), and what the report prints of it OpenRocket's own
 * MonteCarloResult, DispersionStatistics and MetricStatistics compute.
 *
 * The numbers are chosen freely, with four or more decimals so that none of what the report prints is near a
 * rounding tie (the generator refuses one). A sample's simulation seed and variations are made up too: the report
 * prints neither, the files hold them as part of the result.
 */
final class MonteCarloReportHandMade {

	/** An entry of a case: what the report takes of its simulation, and its result. */
	record Entry(String simulation, String configuration, MonteCarloResult result) {
	}

	/** A case: its name, what it is for, its entries and the omitted simulations' names. */
	record Case(String name, String about, List<Entry> entries, List<String> omitted) {
	}

	private static final String SUSTAINER = "hand-made-sustainer";
	private static final String BOOSTER = "hand-made-booster";
	private static final String ABORT = "Simulation aborted: the rocket left the launch guide too slowly";
	private static final String TUMBLE = "Simulation aborted: the recovery device was deployed at too high a speed";

	private MonteCarloReportHandMade() {
	}

	// ---- the builders ----

	/** A trajectory as it is put together. */
	private static final class Flight {
		private final List<LandingPoint> points = new ArrayList<>();
		private final List<LandingBodyFailure> failures = new ArrayList<>();
		private final List<MonteCarloBranchResult> branches = new ArrayList<>();
		private double maximumAltitude = Double.NaN;
		private double flightTime = Double.NaN;
		private String failure;

		/** The sustainer landed at (east, north). */
		Flight sustainer(double east, double north) {
			points.add(new LandingPoint(SUSTAINER, 0, "Sustainer", east, north));
			return this;
		}

		/** The booster landed at (east, north). */
		Flight booster(double east, double north) {
			points.add(new LandingPoint(BOOSTER, 1, "Booster", east, north));
			return this;
		}

		/** The sustainer's flight was aborted. */
		Flight sustainerLost(String message) {
			failures.add(new LandingBodyFailure(SUSTAINER, 0, "Sustainer", message));
			return this;
		}

		/** The booster's flight was aborted. */
		Flight boosterLost(String message) {
			failures.add(new LandingBodyFailure(BOOSTER, 1, "Booster", message));
			return this;
		}

		/**
		 * The sustainer's branch with these metrics, in MonteCarloMetric's order (NaN: the branch has no such
		 * metric). The trajectory's maximum altitude and flight time are its first and sixth.
		 */
		Flight sustainerMetrics(double... values) {
			branches.add(new MonteCarloBranchResult(SUSTAINER, 0, "Sustainer", metrics(values), null));
			maximumAltitude = values[MonteCarloMetric.APOGEE_ALTITUDE.ordinal()];
			flightTime = values[MonteCarloMetric.FLIGHT_TIME.ordinal()];
			return this;
		}

		Flight boosterMetrics(double... values) {
			branches.add(new MonteCarloBranchResult(BOOSTER, 1, "Booster", metrics(values), null));
			return this;
		}

		/** The sustainer's branch failed: no metric. */
		Flight sustainerBranchFailed(String message) {
			branches.add(new MonteCarloBranchResult(SUSTAINER, 0, "Sustainer", metrics(), message));
			return this;
		}

		Flight boosterBranchFailed(String message) {
			branches.add(new MonteCarloBranchResult(BOOSTER, 1, "Booster", metrics(), message));
			return this;
		}

		/** The whole trajectory failed. */
		Flight failed(String message) {
			failure = message;
			return this;
		}
	}

	private static Flight flight() {
		return new Flight();
	}

	private static Map<MonteCarloMetric, Double> metrics(double... values) {
		if (values.length != 0 && values.length != MonteCarloMetric.values().length) {
			throw new IllegalArgumentException(values.length + " metrics");
		}
		Map<MonteCarloMetric, Double> map = new EnumMap<>(MonteCarloMetric.class);
		for (int i = 0; i < values.length; i++) {
			if (!Double.isNaN(values[i])) {
				map.put(MonteCarloMetric.values()[i], values[i]);
			}
		}
		return map;
	}

	/** The settings of {@code runCount} runs with {@code seed} and these uncertainties. */
	private static MonteCarloSettings settings(int runCount, int seed, Object... uncertainties) {
		MonteCarloSettings.Builder builder = MonteCarloSettings.builder().runCount(runCount).seed(seed)
				.threadCount(1);
		for (int i = 0; i < uncertainties.length; i += 3) {
			builder.uncertainty((MonteCarloParameter) uncertainties[i], (MonteCarloDistribution) uncertainties[i + 1],
					(Double) uncertainties[i + 2]);
		}
		return builder.build();
	}

	/**
	 * The result of {@code settings} whose nominal trajectory is {@code nominal} and whose runs are {@code runs}, in
	 * order, after {@code elapsedMillis} ms.
	 */
	private static MonteCarloResult result(MonteCarloSettings settings, long elapsedMillis, Flight nominal,
			Flight... runs) {
		if (runs.length != settings.getRunCount()) {
			throw new IllegalArgumentException(runs.length + " runs, not " + settings.getRunCount());
		}
		List<MonteCarloRunResult> results = new ArrayList<>();
		for (int i = 0; i < runs.length; i++) {
			results.add(run(settings, i + 1, runs[i]));
		}
		return new MonteCarloResult(settings, run(settings, 0, nominal), results, elapsedMillis);
	}

	private static MonteCarloRunResult run(MonteCarloSettings settings, int number, Flight flight) {
		// A made-up sample: a seed of the run's and, for a run, a variation within each uncertain parameter's spread
		// (StrictMath: the same double on every machine).
		Map<MonteCarloParameter, Double> variations = new EnumMap<>(MonteCarloParameter.class);
		if (number > 0) {
			for (Map.Entry<MonteCarloParameter, UncertaintySpec> entry : settings.getUncertainties().entrySet()) {
				variations.put(entry.getKey(), entry.getValue().spread()
						* StrictMath.sin(number * 12.9898 + entry.getKey().ordinal() * 78.233));
			}
		}
		return new MonteCarloRunResult(MonteCarloReportSamples.sample(number, settings.getSeed() * 31 + number,
				variations), flight.points, flight.failures, flight.branches, flight.maximumAltitude,
				flight.flightTime, flight.failure);
	}

	// ---- the cases ----

	static List<Case> cases() {
		return List.of(noResults(), omitted(), twoEntries(), allFailed(), oneLanding(), emptyBranch(), noNominal(),
				everySpread(), noUncertainties(), constantMetric(), nominalOutside());
	}

	private static Case noResults() {
		return new Case("edge-no-results", "No entry and no omitted simulation: the title and the paragraph that says "
				+ "so.", List.of(), List.of());
	}

	private static Case omitted() {
		return new Case("edge-omitted", "No entry and two omitted simulations: their heading and paragraph come before "
				+ "the paragraph that says there are no results.", List.of(),
				List.of("Simulation 1", "Windy day at the club field"));
	}

	private static Case twoEntries() {
		MonteCarloSettings first = settings(3, 20260101, MonteCarloParameter.WIND_SPEED,
				MonteCarloDistribution.NORMAL, 1.25, MonteCarloParameter.THRUST, MonteCarloDistribution.UNIFORM, 0.035);
		// Apogee and flight time alone: the other metrics have no row and no charts.
		MonteCarloResult a = result(first, 1500,
				flight().sustainer(-31.2417, 4.8263).sustainerMetrics(212.4871, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 41.3172, Double.NaN),
				flight().sustainer(-27.9183, 9.4176).sustainerMetrics(208.1163, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 40.6618, Double.NaN),
				flight().sustainer(-36.6042, -2.3381).sustainerMetrics(217.9324, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 42.1837, Double.NaN),
				flight().sustainer(-30.1126, 6.2714).sustainerMetrics(211.0468, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 41.0329, Double.NaN));

		MonteCarloSettings second = settings(2, -7, MonteCarloParameter.LAUNCH_GUIDE_ANGLE,
				MonteCarloDistribution.NORMAL, Math.toRadians(1.5));
		// Two bodies and two branches: the booster's branch has its apogee alone, the sustainer's three metrics.
		MonteCarloResult b = result(second, 0,
				flight().sustainer(112.3841, -64.2217).booster(18.4426, -9.3172)
						.sustainerMetrics(1482.3317, 241.8126, 0.7134, Double.NaN, Double.NaN, Double.NaN, Double.NaN)
						.boosterMetrics(184.2269, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN),
				flight().sustainer(131.8274, -58.9163).booster(21.3318, -12.4871)
						.sustainerMetrics(1467.9182, 239.4417, 0.7063, Double.NaN, Double.NaN, Double.NaN, Double.NaN)
						.boosterMetrics(181.7733, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN),
				flight().sustainer(96.4429, -71.3382).booster(16.2184, -7.1629)
						.sustainerMetrics(1498.6471, 244.1238, 0.7208, Double.NaN, Double.NaN, Double.NaN, Double.NaN)
						.boosterMetrics(187.3416, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN));
		return new Case("edge-two-entries", "Two entries and an omitted simulation: the second entry starts a page; "
				+ "the first has a runtime of 1.5 s and a branch with two metrics, the second two landing bodies "
				+ "and two branches, a negative seed and a configuration with a name of its own.",
				List.of(new Entry("Calm morning", null, a), new Entry("Two stages, tilted", "Booster and sustainer", b)),
				List.of("Simulation 3"));
	}

	private static Case allFailed() {
		MonteCarloSettings settings = settings(3, 404, MonteCarloParameter.TOTAL_MASS, MonteCarloDistribution.NORMAL,
				0.02);
		MonteCarloResult result = result(settings, 250, flight().failed(ABORT), flight().failed(ABORT),
				flight().failed(ABORT), flight().failed(ABORT));
		return new Case("edge-all-failed", "Every trajectory failed, the nominal one too: no landing body and no "
				+ "flight branch, so the outcomes table has its header row alone (QtRocket's fix: one cell that says "
				+ "so), and no landing or metrics section follows.",
				List.of(new Entry("Too heavy", null, result)), List.of());
	}

	private static Case oneLanding() {
		MonteCarloSettings settings = settings(2, 11, MonteCarloParameter.WIND_DIRECTION,
				MonteCarloDistribution.NORMAL, Math.toRadians(12.5));
		MonteCarloResult result = result(settings, 12345,
				flight().sustainer(-14.2183, 22.6417).sustainerMetrics(96.4172, 38.2261, 0.1128, 88.3174, 4.4183, 21.7326,
						5.1142),
				flight().sustainer(-17.3364, 19.8271).sustainerMetrics(94.8816, 37.9183, 0.1119, 87.6428, 4.3917, 21.2264,
						5.0873),
				flight().sustainerLost(TUMBLE).sustainerBranchFailed(TUMBLE));
		return new Case("edge-one-landing", "One landing point of two runs: its statistics are of one point (the "
				+ "radii and the ellipses are 0), and every metric has one value (a standard deviation of 0).",
				List.of(new Entry("One of two", null, result)), List.of());
	}

	private static Case emptyBranch() {
		MonteCarloSettings settings = settings(2, 5150, MonteCarloParameter.RECOVERY_DRAG,
				MonteCarloDistribution.LOG_NORMAL, 0.15);
		// The booster never lands in a run and its branch has no metric value: its landing section is the paragraph
		// alone, its metrics table has no body row. The sustainer's sections are ordinary.
		MonteCarloResult result = result(settings, 800,
				flight().sustainer(44.1273, 71.8164).booster(6.2218, 9.4173)
						.sustainerMetrics(634.2281, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN)
						.boosterMetrics(121.4417, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN),
				flight().sustainer(39.8426, 77.2291).boosterLost(TUMBLE)
						.sustainerMetrics(628.9174, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN)
						.boosterBranchFailed(TUMBLE),
				flight().sustainer(48.3317, 66.4182).boosterLost(TUMBLE)
						.sustainerMetrics(641.7326, Double.NaN, Double.NaN, Double.NaN, Double.NaN, Double.NaN,
								Double.NaN)
						.boosterBranchFailed(TUMBLE));
		return new Case("edge-empty-branch", "A landing body without a landing point (its section is the paragraph "
				+ "that says so, without a table or a chart) and a flight branch without a metric value (its metrics "
				+ "table has its header row alone; QtRocket's fix: one cell that says so), after a body and a branch "
				+ "that have theirs.",
				List.of(new Entry("Booster lost", null, result)), List.of());
	}

	private static Case noNominal() {
		MonteCarloSettings settings = settings(3, 99, MonteCarloParameter.IGNITION_DELAY,
				MonteCarloDistribution.UNIFORM, 0.25);
		MonteCarloResult result = result(settings, 61007, flight().failed(ABORT),
				flight().sustainer(8.4172, -52.3316).sustainerMetrics(301.4428, 92.1173, 0.2716, 141.2284, 7.8163, 48.2271,
						6.3318),
				flight().sustainer(11.2264, -47.9183).sustainerMetrics(297.8816, 91.4426, 0.2694, 139.8172, 7.7714, 47.6183,
						6.2871),
				flight().sustainer(5.9318, -57.1429).sustainerMetrics(306.1173, 93.0261, 0.2743, 142.9416, 7.8826, 48.9917,
						6.4129));
		return new Case("edge-no-nominal", "The nominal trajectory failed: the nominal range, the nominal bearing and "
				+ "every metric's nominal value are '-'.",
				List.of(new Entry("Nominal aborted", null, result)), List.of());
	}

	private static Case everySpread() {
		MonteCarloSettings settings = settings(2, 2026, MonteCarloParameter.WIND_SPEED, MonteCarloDistribution.NORMAL,
				1.25, MonteCarloParameter.WIND_DIRECTION, MonteCarloDistribution.UNIFORM, Math.toRadians(7.5),
				MonteCarloParameter.AIR_DENSITY, MonteCarloDistribution.LOG_NORMAL, 0.02,
				MonteCarloParameter.LAUNCH_GUIDE_ANGLE, MonteCarloDistribution.NORMAL, Math.toRadians(1),
				MonteCarloParameter.LAUNCH_GUIDE_DIRECTION, MonteCarloDistribution.UNIFORM, Math.toRadians(45),
				MonteCarloParameter.TOTAL_MASS, MonteCarloDistribution.NORMAL, 0.015, MonteCarloParameter.CG_AXIAL,
				MonteCarloDistribution.UNIFORM, 0.0045, MonteCarloParameter.AXIAL_DRAG,
				MonteCarloDistribution.LOG_NORMAL, 0.1, MonteCarloParameter.NORMAL_FORCE,
				MonteCarloDistribution.UNIFORM, 0.125, MonteCarloParameter.THRUST, MonteCarloDistribution.NORMAL, 0.05,
				MonteCarloParameter.IGNITION_DELAY, MonteCarloDistribution.NORMAL, 0.25,
				MonteCarloParameter.RECOVERY_DRAG, MonteCarloDistribution.LOG_NORMAL, 0.2,
				MonteCarloParameter.DEPLOYMENT_DELAY, MonteCarloDistribution.UNIFORM, 0.5);
		MonteCarloResult result = result(settings, 0,
				flight().sustainer(-61.3317, 18.2264).sustainerMetrics(Double.NaN, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, 5.4173),
				flight().sustainer(-74.9182, 31.4417).sustainerMetrics(Double.NaN, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, 5.2264),
				flight().sustainer(-48.2271, 6.8173).sustainerMetrics(Double.NaN, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, 5.6318));
		return new Case("edge-every-spread", "An uncertainty of each of the 13 parameters, in the three distributions: "
				+ "every spread's unit (a percentage, the wind speed's, the angle's, the motor dimensions', the short "
				+ "time's). The spreads of the three angles are where OpenRocket writes '7.5 \u00b0' and QtRocket "
				+ "'7.5\u00b0'. Its branch has the landing velocity alone.",
				List.of(new Entry("Every spread", null, result)), List.of());
	}

	private static Case noUncertainties() {
		MonteCarloSettings settings = settings(2, 1);
		MonteCarloResult result = result(settings, 4,
				flight().sustainer(-3.4172, 0.0183).sustainerMetrics(58.2264, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, Double.NaN),
				flight().sustainer(-3.4172, 0.0183).sustainerMetrics(58.2264, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, Double.NaN),
				flight().sustainer(-3.4172, 0.0183).sustainerMetrics(58.2264, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, Double.NaN, Double.NaN));
		return new Case("edge-no-uncertainties", "No uncertainty: the uncertainties table's one cell that says so; "
				+ "every run is the nominal trajectory (a landing cloud of one point, a metric of one value).",
				List.of(new Entry("Nothing varied", null, result)), List.of());
	}

	private static Case constantMetric() {
		MonteCarloSettings settings = settings(5, 1701, MonteCarloParameter.WIND_DIRECTION,
				MonteCarloDistribution.UNIFORM, Math.toRadians(20));
		// The apogee is the same in every run and in the nominal trajectory, the flight time is not.
		MonteCarloResult result = result(settings, 90,
				flight().sustainer(21.4418, 35.8173).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 33.6128, Double.NaN),
				flight().sustainer(24.9163, 33.2281).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 33.8842, Double.NaN),
				flight().sustainer(17.3829, 38.1146).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 33.2917, Double.NaN),
				flight().sustainer(28.6174, 29.7738).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 34.1163, Double.NaN),
				flight().sustainer(13.1186, 40.0427).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 33.0584, Double.NaN),
				flight().sustainer(20.2291, 36.4419).sustainerMetrics(152.4173, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 33.5276, Double.NaN));
		return new Case("edge-constant-metric", "Every run has the same apogee, the nominal trajectory too: the "
				+ "histogram pads the value by 1 %, the box plot's value axis is JFreeChart's smallest, 1e-8 wide "
				+ "(kept as OpenRocket has it). The flight time beside it varies.",
				List.of(new Entry("Same apogee", null, result)), List.of());
	}

	private static Case nominalOutside() {
		MonteCarloSettings settings = settings(6, 8128, MonteCarloParameter.TOTAL_MASS,
				MonteCarloDistribution.LOG_NORMAL, 0.12);
		// The nominal apogee lies above every run's, the nominal flight time below, the nominal landing velocity
		// between them; the last run's flight time is an outlier of the box plot.
		MonteCarloResult result = result(settings, 2750,
				flight().sustainer(-8.3317, -14.2264).sustainerMetrics(268.7134, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 29.1836, 5.3182),
				flight().sustainer(-21.7718, -39.4163).sustainerMetrics(214.3827, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 36.2219, 5.1436),
				flight().sustainer(-19.1162, -42.8837).sustainerMetrics(209.1764, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 35.7718, 5.4127),
				flight().sustainer(-24.6081, -37.2246).sustainerMetrics(221.8839, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 37.1093, 5.2264),
				flight().sustainer(-17.9346, -44.1172).sustainerMetrics(205.6618, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 35.1682, 5.5218),
				flight().sustainer(-22.8827, -40.6619).sustainerMetrics(217.2273, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 36.5327, 5.0891),
				flight().sustainer(-20.3164, -36.9281).sustainerMetrics(211.9126, Double.NaN, Double.NaN, Double.NaN,
						Double.NaN, 48.8164, 5.3673));
		return new Case("edge-nominal-outside", "The nominal apogee lies above every run's and the nominal flight time "
				+ "below: OpenRocket's axes leave the two lines out of the charts whose legend names them (QtRocket's "
				+ "fix: the value axes hold them). The nominal landing velocity lies within the runs' and changes "
				+ "nothing. One flight time is an outlier, which pulls the mean beyond the box plot's whiskers and so "
				+ "off its axis, as in the results dialog.",
				List.of(new Entry("Heavier than planned", null, result)), List.of());
	}
}
