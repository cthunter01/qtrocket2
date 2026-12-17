package analysis;

import java.io.StringWriter;
import java.io.Writer;
import java.lang.reflect.Constructor;
import java.lang.reflect.Method;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.models.wind.MultiLevelPinkNoiseWindModel;
import info.openrocket.core.models.wind.WindModelType;
import info.openrocket.core.motor.IgnitionEvent;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightEvent;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.exception.SimulationException;
import info.openrocket.core.simulation.listeners.SimulationListener;
import info.openrocket.core.simulation.listeners.system.InterruptListener;
import info.openrocket.core.simulation.montecarlo.DispersionStatistics;
import info.openrocket.core.simulation.montecarlo.LandingBody;
import info.openrocket.core.simulation.montecarlo.LandingBodyFailure;
import info.openrocket.core.simulation.montecarlo.LandingPoint;
import info.openrocket.core.simulation.montecarlo.MetricStatistics;
import info.openrocket.core.simulation.montecarlo.MonteCarloBranchResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloFlightBranch;
import info.openrocket.core.simulation.montecarlo.MonteCarloMetric;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSample;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.MonteCarloSimulationRunner;
import info.openrocket.core.simulation.montecarlo.UncertaintySpec;
import probe.DeterministicUuids;

/**
 * The family monte-carlo of tools/openrocket-analysis (its README.md, "The family monte-carlo"): OpenRocket's
 * landing-dispersion (Monte Carlo) analysis, MonteCarloSimulationRunner.run(), on example designs at the stable
 * step without turbulence, recording what QtRocket replays and compares: per trajectory its sample (every
 * parameter's variation and the simulation seed, exactly), its outcome (the failure), its landing points, its
 * failed bodies and its branches' metrics; the result's landing bodies and flight branches; the statistics of the
 * landing points and of the metrics (DispersionStatistics and MetricStatistics of these very values); and the CSV
 * export of the result (LandingDispersionCsvExporter, the results dialog's "Export all runs as CSV...").
 * <p>
 * A case is the simulation of an example design, settled (AnalysisEnvironment.settle()), with the stable options of
 * tools/openrocket-goldens' SimulationDumper: a time step of 0.01 s and the standard deviation of every wind model 0
 * (no turbulence; the average speed and direction as they are). Every trajectory's random seed is the sample's
 * (MonteCarloSimulationRunner.applySampledOptions(): fixed, the master seed for the nominal run). At the stable step
 * without turbulence a trajectory is reproducible to about 1e-12 m (the M7 scouting), so QtRocket, given Java's
 * samples (QtRocket draws its own: decision U-M7-2), flies the same trajectories within the stable-step tolerances.
 * The analysis runs on ONE thread (MonteCarloSettings.threadCount(1)); its results do not depend on the thread
 * count (the scouting compared 1 and 8).
 * <p>
 * OpenRocket bug 158 (the "Ignition timing" variation never shifts an ignition that the launch triggers with a
 * delay, an air start; QtRocket shifts it): no case meets it, and the program refuses one that would (a motor of
 * the simulation's configuration ignited by the launch, or automatically in the launch stage, with a delay, while
 * the case varies the ignition timing).
 * <p>
 * The last-bit decisions of a flight at the stable step (tools/openrocket-goldens' stable-step set; the rules of
 * tests/core/goldens/simulation_stable_golden_tests.cpp): two of them move a trajectory by more than its
 * tolerances when they fall the other way, E (a branch that deploys a recovery device on its way up passes its
 * apogee under the landing stepper's Euler step to it, which may take an extra step of 1 ms: its apogee 1 ms later,
 * the descent on another time grid) and T (a stage that tumbles before its apogee). The analysis keeps no flight
 * data, so the program flies every trajectory once more as the runner flies it (a duplicate of the simulation, the
 * runner's applySampledOptions() and a variation listener, by reflection), checks that it gives the runner's
 * result bit for bit, and refuses a case in which a branch deploys a recovery device or tumbles before its APOGEE
 * event or within {@link #DECISION_MARGIN} after it: such a case would need a seed or design without it.
 */
public final class MonteCarloGoldens {

	static final int SCHEMA_VERSION = 1;

	/** The stable time step: tools/openrocket-goldens' SimulationDumper.STABLE_TIME_STEP. */
	static final double STABLE_TIME_STEP = 0.01;

	/** The containment probabilities the results dialog and the report show (R50, R90, R95). */
	static final double[] PROBABILITIES = { 0.5, 0.9, 0.95 };

	/** The sigmas of the dialog's covariance ellipses. */
	static final double[] SIGMAS = { 1, 2, 3 };

	/**
	 * The least time, in s, by which a branch's recovery device deployment and TUMBLE must follow its APOGEE
	 * event (rules E and T, see the class comment): tests/core/goldens' kStableTimeAbsolute, the tolerance of an
	 * event time of the stable-step comparisons (two runs differ by 3.3e-8 s at most).
	 */
	static final double DECISION_MARGIN = 1e-4;

	/** The quantiles of the metrics panel (P5, P95). */
	static final double[] QUANTILES = { 0.05, 0.95 };

	/** One parameter's uncertainty in a case. */
	record Uncertainty(MonteCarloParameter parameter, MonteCarloDistribution distribution, double spread) {
	}

	/**
	 * A case: its name and description, the example's file name, the simulation's index, the number of runs, the
	 * master seed and the uncertainties.
	 */
	record Case(String name, String description, String example, int simulation, int runCount, int seed,
			List<Uncertainty> uncertainties) {
	}

	/**
	 * The default spreads of OpenRocket's Monte Carlo dialog (LandingDispersionDialog.createParameterRows(), in SI
	 * units; every display value converts back to the same double), all NORMAL (its "Reset to default").
	 */
	static List<Uncertainty> defaultSpreads() {
		MonteCarloDistribution n = MonteCarloDistribution.NORMAL;
		return List.of(new Uncertainty(MonteCarloParameter.WIND_SPEED, n, 1),
				new Uncertainty(MonteCarloParameter.WIND_DIRECTION, n, Math.toRadians(10)),
				new Uncertainty(MonteCarloParameter.AIR_DENSITY, n, 0.02),
				new Uncertainty(MonteCarloParameter.LAUNCH_GUIDE_ANGLE, n, Math.toRadians(1)),
				new Uncertainty(MonteCarloParameter.LAUNCH_GUIDE_DIRECTION, n, Math.toRadians(5)),
				new Uncertainty(MonteCarloParameter.TOTAL_MASS, n, 0.02),
				new Uncertainty(MonteCarloParameter.CG_AXIAL, n, 0.005),
				new Uncertainty(MonteCarloParameter.AXIAL_DRAG, n, 0.10),
				new Uncertainty(MonteCarloParameter.NORMAL_FORCE, n, 0.10),
				new Uncertainty(MonteCarloParameter.THRUST, n, 0.05),
				new Uncertainty(MonteCarloParameter.IGNITION_DELAY, n, 0.1),
				new Uncertainty(MonteCarloParameter.RECOVERY_DRAG, n, 0.15),
				new Uncertainty(MonteCarloParameter.DEPLOYMENT_DELAY, n, 0.5));
	}

	/**
	 * The default spreads with UNIFORM and LOG_NORMAL distributions where OpenRocket allows them (LOG_NORMAL on
	 * relative parameters only): the distributions of the M7 scouting's case (MonteCarloScoutProbe, with the seed
	 * 13579, whose 21 trajectories QtRocket's variation listener reproduced to 2.25e-12 m). With that seed the case
	 * meets rule E here, so its golden flies the seed 22222 (cases()).
	 */
	static List<Uncertainty> mixedDistributions() {
		MonteCarloDistribution n = MonteCarloDistribution.NORMAL;
		MonteCarloDistribution u = MonteCarloDistribution.UNIFORM;
		MonteCarloDistribution l = MonteCarloDistribution.LOG_NORMAL;
		return List.of(new Uncertainty(MonteCarloParameter.WIND_SPEED, n, 1),
				new Uncertainty(MonteCarloParameter.WIND_DIRECTION, u, Math.toRadians(10)),
				new Uncertainty(MonteCarloParameter.AIR_DENSITY, l, 0.02),
				new Uncertainty(MonteCarloParameter.LAUNCH_GUIDE_ANGLE, n, Math.toRadians(1)),
				new Uncertainty(MonteCarloParameter.LAUNCH_GUIDE_DIRECTION, u, Math.toRadians(5)),
				new Uncertainty(MonteCarloParameter.TOTAL_MASS, n, 0.02),
				new Uncertainty(MonteCarloParameter.CG_AXIAL, n, 0.005),
				new Uncertainty(MonteCarloParameter.AXIAL_DRAG, l, 0.10),
				new Uncertainty(MonteCarloParameter.NORMAL_FORCE, u, 0.10),
				new Uncertainty(MonteCarloParameter.THRUST, n, 0.05),
				new Uncertainty(MonteCarloParameter.IGNITION_DELAY, n, 0.1),
				new Uncertainty(MonteCarloParameter.RECOVERY_DRAG, l, 0.15),
				new Uncertainty(MonteCarloParameter.DEPLOYMENT_DELAY, u, 0.5));
	}

	/**
	 * The cases, in the order of the manifest. The seeds avoid what a last-bit difference could decide otherwise
	 * (README.md, "The cases"): with the seed 13579, the mixed distributions' run 5 deploys its parachute 3.6 ms before
	 * its apogee (rule E, which the program refuses), and the dual parachute deployment's run 1 is calm (its varied wind
	 * is 0) and lands where the hunting of its ascent leaves it (rule H: a one-ulp perturbation of its flight moved it
	 * by 17 % of its tolerance in QtRocket's probe).
	 */
	static List<Case> cases() {
		List<Case> list = new ArrayList<>();
		list.add(new Case("simple-default-spreads",
				"A simple model rocket: 20 runs of the 13 parameters at the dialog's default spreads, all normal",
				"A simple model rocket.ork", 0, 20, 13579, defaultSpreads()));
		list.add(new Case("simple-mixed-distributions",
				"A simple model rocket: 20 runs of the 13 parameters at the default spreads, uniform and log-normal"
						+ " where OpenRocket allows them",
				"A simple model rocket.ork", 0, 20, 22222, mixedDistributions()));
		list.add(new Case("two-stage-high-power",
				"Two stage high power rocket: 10 runs of the 13 parameters at the default spreads, two landing bodies",
				"Two stage high power rocket.ork", 0, 10, 13579, defaultSpreads()));
		list.add(new Case("dual-parachute-deployment",
				"Dual parachute deployment: 10 runs of the 13 parameters at the default spreads, a drogue and a main"
						+ " parachute",
				"Dual parachute deployment.ork", 0, 10, 24680, defaultSpreads()));
		return list;
	}

	// ---------------------------------------------------------------------------------------------- main

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		AnalysisEnvironment.bootstrap(repo, work);

		Map<String, String> exampleInputs = new HashMap<>();
		for (int i = 6; i < args.length; i++) {
			String[] parts = args[i].split("=", 3);
			if (parts[0].equals("example")) {
				exampleInputs.put(Path.of(parts[2]).getFileName().toString(), parts[1]);
			}
		}

		List<Object> manifestCases = AnalysisJson.array();
		for (Case c : cases()) {
			System.err.println(c.name());
			String input = exampleInputs.get(c.example());
			if (input == null) {
				throw new IllegalStateException("no input of the goldens' manifest is the example " + c.example());
			}
			Map<String, Object> dump = run(repo, c, input);
			AnalysisJson.write(out.resolve(c.name() + ".json"), dump);
			Map<String, Object> entry = AnalysisJson.object();
			entry.put("name", c.name());
			entry.put("file", c.name() + ".json");
			manifestCases.add(entry);
		}
		AnalysisJson.write(out.resolve("manifest.json"), manifest(args[3], args[4], Boolean.parseBoolean(args[5]),
				manifestCases));
	}

	// ---------------------------------------------------------------------------------------------- one case

	static Map<String, Object> run(Path repo, Case c, String input) throws Exception {
		DeterministicUuids.reseed(c.name());
		OpenRocketDocument document = new GeneralRocketLoader(repo.resolve("data/examples").resolve(c.example())
				.toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());
		Simulation simulation = document.getSimulations().get(c.simulation());
		SimulationOptions options = simulation.getOptions();
		options.setTimeStep(STABLE_TIME_STEP);
		options.getAverageWindModel().setStandardDeviation(0);
		for (MultiLevelPinkNoiseWindModel.LevelWindModel level : options.getMultiLevelWindModel().getLevels()) {
			level.setStandardDeviation(0);
		}

		MonteCarloSettings.Builder builder = MonteCarloSettings.builder().runCount(c.runCount()).seed(c.seed())
				.threadCount(1);
		for (Uncertainty u : c.uncertainties()) {
			builder.uncertainty(u.parameter(), u.distribution(), u.spread());
		}
		MonteCarloSettings settings = builder.build();
		refuseBug158(c, simulation, settings);

		MonteCarloResult result = new MonteCarloSimulationRunner().run(simulation, settings);
		if (result.getRunResults().size() != c.runCount()) {
			throw new IllegalStateException(c.name() + ": " + result.getRunResults().size() + " runs");
		}
		for (int i = 0; i < c.runCount(); i++) {
			if (result.getRunResults().get(i).sample().getRunNumber() != i + 1) {
				throw new IllegalStateException(c.name() + ": the run at " + i + " is not the run " + (i + 1));
			}
		}
		List<MonteCarloRunResult> trajectories = new ArrayList<>();
		trajectories.add(result.getNominalResult());
		trajectories.addAll(result.getRunResults());
		double smallestMargin = Double.POSITIVE_INFINITY;
		List<Integer> calm = new ArrayList<>();
		for (MonteCarloRunResult run : trajectories) {
			smallestMargin = Math.min(smallestMargin, refuseLastBitDecisions(c, simulation, run));
			// Informational: a trajectory whose varied average wind is calm (applyWindVariation()'s max(0, ...)).
			if (options.getWindModelType() == WindModelType.AVERAGE && options.getAverageWindModel().getAverage()
					+ run.sample().getVariation(MonteCarloParameter.WIND_SPEED) <= 0) {
				calm.add(run.sample().getRunNumber());
			}
		}

		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "monte-carlo");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("case", c.name());
		root.put("description", c.description());
		root.put("input", input);
		root.put("example", c.example());
		Map<String, Object> sim = AnalysisJson.object();
		sim.put("index", c.simulation());
		sim.put("name", simulation.getName());
		root.put("simulation", sim);
		Map<String, Object> flightOptions = AnalysisJson.object();
		flightOptions.put("timeStep", options.getTimeStep());
		flightOptions.put("windModel", options.getWindModelType().name());
		flightOptions.put("windAverage", options.getAverageWindModel().getAverage());
		flightOptions.put("windDirection", options.getAverageWindModel().getDirection());
		flightOptions.put("windStandardDeviation", options.getAverageWindModel().getStandardDeviation());
		flightOptions.put("windLevels", options.getMultiLevelWindModel().getLevels().size());
		root.put("flightOptions", flightOptions);
		root.put("settings", settingsOf(settings));
		root.put("nominal", runOf(result.getNominalResult()));
		List<Object> runs = AnalysisJson.array();
		for (MonteCarloRunResult run : result.getRunResults()) {
			runs.add(runOf(run));
		}
		root.put("runs", runs);
		root.put("landingBodies", landingBodiesOf(result));
		root.put("flightBranches", flightBranchesOf(result));
		root.put("dispersion", dispersionOf(result));
		root.put("metrics", metricsOf(result));
		root.put("csv", csvOf(result));

		int failures = 0;
		for (MonteCarloRunResult run : result.getRunResults()) {
			if (run.failureMessage() != null) {
				failures++;
			}
		}
		System.err.println("  runs=" + c.runCount() + " failed=" + failures + " bodies="
				+ result.getLandingBodies().size() + " branches=" + result.getFlightBranches().size()
				+ " smallest deployment or tumble margin after an apogee=" + smallestMargin + " s, calm runs="
				+ calm);
		return root;
	}

	/**
	 * Flies {@code run}'s trajectory once more as MonteCarloSimulationRunner.runTrajectory() flies it, checks that
	 * it gives {@code run}'s result, and refuses the case when a branch meets rule E or T (see the class comment).
	 * Returns the smallest time by which a deployment or a tumble follows its branch's APOGEE event.
	 */
	static double refuseLastBitDecisions(Case c, Simulation source, MonteCarloRunResult run) throws Exception {
		Method apply = MonteCarloSimulationRunner.class.getDeclaredMethod("applySampledOptions",
				SimulationOptions.class, MonteCarloSample.class);
		apply.setAccessible(true);
		Constructor<?> listener = Class
				.forName("info.openrocket.core.simulation.montecarlo.MonteCarloVariationListener")
				.getDeclaredConstructor(MonteCarloSample.class);
		listener.setAccessible(true);
		Simulation simulation = source.duplicateForIndependentSimulation();
		apply.invoke(null, simulation.getOptions(), run.sample());
		try {
			simulation.simulate((SimulationListener) listener.newInstance(run.sample()), InterruptListener.INSTANCE);
		} catch (SimulationException exception) {
			// A failed trajectory: its flight data are checked as they are.
		}
		FlightData data = simulation.getSimulatedData();
		String label = c.name() + ": run " + run.sample().getRunNumber();
		if (Double.doubleToRawLongBits(data.getMaxAltitude()) != Double.doubleToRawLongBits(run.maximumAltitude())
				|| Double.doubleToRawLongBits(data.getFlightTime()) != Double.doubleToRawLongBits(run.flightTime())
				|| !extracted("extractLandingPoints", data).equals(run.landingPoints())
				|| !extracted("extractBodyFailures", data).equals(run.bodyFailures())
				|| !extracted("extractBranchResults", data).equals(run.branchResults())) {
			throw new IllegalStateException(label + " flies otherwise a second time");
		}
		double smallest = Double.POSITIVE_INFINITY;
		for (int i = 0; i < data.getBranchCount(); i++) {
			FlightDataBranch branch = data.getBranch(i);
			FlightEvent apogee = branch.getFirstEvent(FlightEvent.Type.APOGEE);
			for (FlightEvent.Type type : new FlightEvent.Type[] { FlightEvent.Type.RECOVERY_DEVICE_DEPLOYMENT,
					FlightEvent.Type.TUMBLE }) {
				FlightEvent event = branch.getFirstEvent(type);
				if (event == null) {
					continue;
				}
				double margin = apogee == null ? Double.NEGATIVE_INFINITY : event.getTime() - apogee.getTime();
				if (!(margin >= DECISION_MARGIN)) {
					throw new IllegalStateException(label + ": the branch " + branch.getName() + " has its " + type
							+ " " + margin + " s after its APOGEE (rule " + (type == FlightEvent.Type.TUMBLE ? "T" : "E")
							+ ", a last-bit decision): choose another case");
				}
				smallest = Math.min(smallest, margin);
			}
		}
		return smallest;
	}

	/** MonteCarloSimulationRunner's package-private static {@code method}(FlightData), by reflection. */
	static Object extracted(String method, FlightData data) throws Exception {
		Method extract = MonteCarloSimulationRunner.class.getDeclaredMethod(method, FlightData.class);
		extract.setAccessible(true);
		return extract.invoke(null, data);
	}

	/**
	 * Refuses a case that meets OpenRocket bug 158: a motor of the simulation's configuration whose ignition the
	 * launch triggers (LAUNCH, or AUTOMATIC in the launch stage: IgnitionEvent.AUTOMATIC) after a delay, while the
	 * case varies the ignition timing. OpenRocket's variation listener shifts an IGNITION only after the lift-off
	 * (MonteCarloVariationListener.java:120-123), and the engine queues such an ignition while it handles the
	 * LAUNCH, before it; QtRocket shifts it (MonteCarloVariationListener::offsetOf()).
	 */
	static void refuseBug158(Case c, Simulation simulation, MonteCarloSettings settings) {
		if (settings.getUncertainty(MonteCarloParameter.IGNITION_DELAY).spread() == 0) {
			return;
		}
		FlightConfiguration configuration = simulation.getActiveConfiguration();
		for (MotorConfiguration motor : configuration.getActiveMotors()) {
			RocketComponent mount = (RocketComponent) motor.getMount();
			IgnitionEvent event = motor.getIgnitionEvent();
			boolean byLaunch = event == IgnitionEvent.LAUNCH
					|| (event == IgnitionEvent.AUTOMATIC && mount.getStage().isLaunchStage(configuration));
			if (byLaunch && motor.getIgnitionDelay() != 0) {
				throw new IllegalStateException(c.name() + ": the motor of " + mount.getName()
						+ " ignites at the launch after " + motor.getIgnitionDelay()
						+ " s, which OpenRocket bug 158 never shifts: choose another case");
			}
		}
	}

	// ---------------------------------------------------------------------------------------------- the records

	static Map<String, Object> settingsOf(MonteCarloSettings settings) {
		Map<String, Object> o = AnalysisJson.object();
		o.put("runCount", settings.getRunCount());
		o.put("seed", settings.getSeed());
		o.put("threadCount", settings.getThreadCount());
		List<Object> uncertainties = AnalysisJson.array();
		for (Map.Entry<MonteCarloParameter, UncertaintySpec> entry : settings.getUncertainties().entrySet()) {
			uncertainties.add(AnalysisJson.list(entry.getKey().name(), entry.getValue().distribution().name(),
					entry.getValue().spread()));
		}
		o.put("uncertainties", uncertainties);
		return o;
	}

	/** A trajectory: its sample, its outcome and what the analysis extracted of its flight. */
	static Map<String, Object> runOf(MonteCarloRunResult run) {
		MonteCarloSample sample = run.sample();
		Map<String, Object> o = AnalysisJson.object();
		o.put("run", sample.getRunNumber());
		o.put("simulationSeed", sample.getSimulationSeed());
		List<Object> variations = AnalysisJson.array();
		for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
			variations.add(sample.getVariation(parameter));
		}
		o.put("variations", variations);
		o.put("failure", run.failureMessage());
		o.put("maximumAltitude", run.maximumAltitude());
		o.put("flightTime", run.flightTime());
		List<Object> points = AnalysisJson.array();
		for (LandingPoint point : run.landingPoints()) {
			points.add(AnalysisJson.list(point.bodyId(), point.branchIndex(), point.branchName(), point.east(),
					point.north()));
		}
		o.put("landingPoints", points);
		List<Object> failures = AnalysisJson.array();
		for (LandingBodyFailure failure : run.bodyFailures()) {
			failures.add(AnalysisJson.list(failure.bodyId(), failure.branchIndex(), failure.branchName(),
					failure.message()));
		}
		o.put("bodyFailures", failures);
		List<Object> branches = AnalysisJson.array();
		for (MonteCarloBranchResult branch : run.branchResults()) {
			List<Object> metrics = AnalysisJson.array();
			for (MonteCarloMetric metric : MonteCarloMetric.values()) {
				Double value = branch.metrics().get(metric);
				metrics.add(value);
			}
			branches.add(AnalysisJson.list(branch.branchId(), branch.branchIndex(), branch.branchName(), metrics,
					branch.failureMessage()));
		}
		o.put("branches", branches);
		return o;
	}

	static List<Object> landingBodiesOf(MonteCarloResult result) {
		List<Object> list = AnalysisJson.array();
		for (LandingBody body : result.getLandingBodies()) {
			list.add(AnalysisJson.list(body.bodyId(), body.branchIndex(), body.branchName(),
					result.getLandingPoints(body.bodyId()).size(), result.getFailureCount(body.bodyId())));
		}
		return list;
	}

	static List<Object> flightBranchesOf(MonteCarloResult result) {
		List<Object> list = AnalysisJson.array();
		for (MonteCarloFlightBranch branch : result.getFlightBranches()) {
			list.add(AnalysisJson.list(branch.branchId(), branch.branchIndex(), branch.branchName()));
		}
		return list;
	}

	/** DispersionStatistics of every landing body that has a landing point. */
	static List<Object> dispersionOf(MonteCarloResult result) {
		List<Object> list = AnalysisJson.array();
		for (LandingBody body : result.getLandingBodies()) {
			List<LandingPoint> points = result.getLandingPoints(body.bodyId());
			if (points.isEmpty()) {
				continue;
			}
			DispersionStatistics s = DispersionStatistics.from(points);
			Map<String, Object> o = AnalysisJson.object();
			o.put("bodyId", body.bodyId());
			o.put("sampleCount", s.getSampleCount());
			o.put("meanEast", s.getMeanEast());
			o.put("meanNorth", s.getMeanNorth());
			o.put("covarianceEastEast", s.getCovarianceEastEast());
			o.put("covarianceNorthNorth", s.getCovarianceNorthNorth());
			o.put("covarianceEastNorth", s.getCovarianceEastNorth());
			o.put("meanRangeFromPad", s.getMeanRangeFromPad());
			o.put("meanBearing", s.getMeanBearing());
			o.put("majorAxisBearing", s.getMajorAxisBearing());
			List<Object> radii = AnalysisJson.array();
			for (double p : PROBABILITIES) {
				radii.add(AnalysisJson.list(p, s.getContainmentRadius(p)));
			}
			o.put("containmentRadii", radii);
			List<Object> ellipses = AnalysisJson.array();
			for (double sigma : SIGMAS) {
				DispersionStatistics.DispersionEllipse e = s.getEllipse(sigma);
				ellipses.add(AnalysisJson.list(sigma, e.centerEast(), e.centerNorth(), e.semiMajor(), e.semiMinor(),
						e.angle()));
			}
			o.put("ellipses", ellipses);
			list.add(o);
		}
		return list;
	}

	/** MetricStatistics of every flight branch and metric that has a value, and the counts of the others. */
	static List<Object> metricsOf(MonteCarloResult result) {
		List<Object> list = AnalysisJson.array();
		for (MonteCarloFlightBranch branch : result.getFlightBranches()) {
			for (MonteCarloMetric metric : MonteCarloMetric.values()) {
				List<Double> values = result.getMetricValues(branch.branchId(), metric);
				int missing = result.getMetricMissingCount(branch.branchId(), metric);
				if (values.isEmpty()) {
					list.add(AnalysisJson.list(branch.branchId(), metric.name(), 0, missing));
					continue;
				}
				MetricStatistics m = MetricStatistics.from(values);
				List<Object> quantiles = AnalysisJson.array();
				for (double p : QUANTILES) {
					quantiles.add(AnalysisJson.list(p, m.getQuantile(p)));
				}
				list.add(AnalysisJson.list(branch.branchId(), metric.name(), m.getSampleCount(), missing,
						m.getMinimum(), m.getMaximum(), m.getMean(), m.getMedian(), m.getStandardDeviation(),
						quantiles));
			}
		}
		return list;
	}

	/** The CSV export of the result (the package-private LandingDispersionCsvExporter.write(), by reflection). */
	static String csvOf(MonteCarloResult result) throws Exception {
		Class<?> exporter = Class.forName("info.openrocket.swing.gui.simulation.LandingDispersionCsvExporter");
		Method write = exporter.getDeclaredMethod("write", Writer.class, MonteCarloResult.class);
		write.setAccessible(true);
		StringWriter csv = new StringWriter();
		write.invoke(null, csv, result);
		// System.lineSeparator() (Linux: "\n", which QtRocket writes on every platform).
		return csv.toString();
	}

	// ---------------------------------------------------------------------------------------------- the manifest

	static Map<String, Object> manifest(String commit, String version, boolean dirty, List<Object> cases) {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "monte-carlo-manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-analysis/generate.sh monte-carlo (MonteCarloGoldens)");
		Map<String, Object> openrocket = AnalysisJson.object();
		openrocket.put("commit", commit);
		openrocket.put("version", version);
		openrocket.put("dirty", dirty);
		openrocket.put("javaVersion", System.getProperty("java.version"));
		root.put("openrocket", openrocket);
		root.put("timeStep", STABLE_TIME_STEP);
		root.put("parameters", parameterNames());
		root.put("metrics", metricNames());
		root.put("toolFixes", AnalysisJson.array());
		root.put("cases", cases);
		return root;
	}

	static List<Object> parameterNames() {
		List<Object> list = AnalysisJson.array();
		for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
			list.add(parameter.name());
		}
		return list;
	}

	static List<Object> metricNames() {
		List<Object> list = AnalysisJson.array();
		for (MonteCarloMetric metric : MonteCarloMetric.values()) {
			list.add(metric.name());
		}
		return list;
	}
}
