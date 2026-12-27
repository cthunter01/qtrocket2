package analysis;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.models.wind.MultiLevelPinkNoiseWindModel;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.MonteCarloSimulationRunner;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.util.SwingPreferences;
import probe.DeterministicUuids;

/**
 * What the family monte-carlo-report of tools/openrocket-print (its README.md) takes from tools/openrocket-analysis'
 * family monte-carlo: this class sits in that tool's package to call MonteCarloGoldens' package-private helpers, and
 * is compiled with its sources (shared/ and monte-carlo/, read only).
 * <ul>
 * <li>{@link #bootstrap}: one set-up of OpenRocket for the flights and for the Swing report:
 * AnalysisEnvironment.bootstrap() (ServicesForTesting overridden by PluginModule, every preset of data/components,
 * the bundled motors), then an injector with the same presets and motors and with SwingPreferences as the
 * application's preferences, which the report's charts read their colours through.</li>
 * <li>{@link #flyGoldenCase}: a case of the family monte-carlo flown again. MonteCarloGoldens.run() returns the
 * JSON alone, so its set-up is repeated here line for line (refuseBug158() and the last-bit refusals too), the
 * Simulation and the result are kept, and the run stops unless what it writes of the result is the committed golden
 * file, byte for byte.</li>
 * <li>{@link #fly}: a simulation that is no example's flown the same way (the stable step, no turbulence, one
 * thread).</li>
 * <li>{@link #embedded}: a result in the monte-carlo goldens' case schema (the members MonteCarloGoldens.run()
 * writes), which QtRocket's parseGoldenMonteCarloCase() reads.</li>
 * </ul>
 * A result is handed on with an elapsed time of 0: the runner's is the wall clock's.
 */
public final class MonteCarloReportBridge {

	/** A simulation and its analysis. */
	public record Flown(Simulation simulation, MonteCarloResult result, Map<String, Object> embedded) {
	}

	private MonteCarloReportBridge() {
	}

	/** Sets OpenRocket's Application up (see the class comment), with a copy of the motors in {@code work}. */
	public static void bootstrap(Path repo, Path work) throws Exception {
		// The analysis goldens' own set-up first: it reads the presets and the motors under its injector.
		AnalysisEnvironment.bootstrap(repo, work);
		ComponentPresetDao presets = Application.getInjector().getInstance(ComponentPresetDao.class);
		ThrustCurveMotorSetDatabase motors = Application.getInjector().getInstance(ThrustCurveMotorSetDatabase.class);

		// Then the same with the Swing preferences, as tools/openrocket-print's PrintEnvironment binds them.
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}

	/** The names of the family monte-carlo's cases, in its manifest's order. */
	public static List<String> goldenCaseNames() {
		List<String> names = new ArrayList<>();
		for (MonteCarloGoldens.Case c : MonteCarloGoldens.cases()) {
			names.add(c.name());
		}
		return names;
	}

	/**
	 * Flies the case {@code name} of the family monte-carlo again (MonteCarloGoldens.run(), :224-245) and checks
	 * that it is the committed golden.
	 *
	 * @param exampleInputs the goldens' input of each example, by the example's file name
	 * @throws IllegalStateException if the flights are not those of
	 *                               tests/data/goldens/analysis/monte-carlo/{@code name}.json
	 */
	public static Flown flyGoldenCase(Path repo, String name, Map<String, String> exampleInputs) throws Exception {
		MonteCarloGoldens.Case c = MonteCarloGoldens.cases().stream().filter(x -> x.name().equals(name)).findFirst()
				.orElseThrow(() -> new IllegalStateException("the family monte-carlo has no case " + name));
		String input = exampleInputs.get(c.example());
		if (input == null) {
			throw new IllegalStateException("no input of the goldens' manifest is the example " + c.example());
		}
		DeterministicUuids.reseed(c.name());
		OpenRocketDocument document = new GeneralRocketLoader(repo.resolve("data/examples").resolve(c.example())
				.toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());
		Simulation simulation = document.getSimulations().get(c.simulation());
		Flown flown = fly(c, simulation, input, true);

		Path committed = repo.resolve("tests/data/goldens/analysis/monte-carlo").resolve(c.name() + ".json");
		String expected = Files.readString(committed, StandardCharsets.UTF_8);
		if (!AnalysisJson.text(flown.embedded()).equals(expected)) {
			throw new IllegalStateException(c.name() + ": the analysis flown here is not the committed golden "
					+ committed + " (run tools/openrocket-analysis/generate.sh --check monte-carlo)");
		}
		return flown;
	}

	/**
	 * Flies the analysis of {@code simulation} as the family monte-carlo flies a case: the stable options (a time
	 * step of 0.01 s, no turbulence), the case's settings on one thread, OpenRocket bug 158 refused.
	 *
	 * @param c                the case: its name, description, index of the simulation, run count, seed and
	 *                         uncertainties
	 * @param input            the goldens' input the simulation's design is ("" for a design that is none)
	 * @param refuseDecisions  whether a trajectory with a last-bit decision is refused (MonteCarloGoldens' rules E
	 *                         and T: what QtRocket could fly otherwise when it replays the samples)
	 */
	static Flown fly(MonteCarloGoldens.Case c, Simulation simulation, String input, boolean refuseDecisions)
			throws Exception {
		SimulationOptions options = simulation.getOptions();
		options.setTimeStep(MonteCarloGoldens.STABLE_TIME_STEP);
		options.getAverageWindModel().setStandardDeviation(0);
		for (MultiLevelPinkNoiseWindModel.LevelWindModel level : options.getMultiLevelWindModel().getLevels()) {
			level.setStandardDeviation(0);
		}

		MonteCarloSettings.Builder builder = MonteCarloSettings.builder().runCount(c.runCount()).seed(c.seed())
				.threadCount(1);
		for (MonteCarloGoldens.Uncertainty u : c.uncertainties()) {
			builder.uncertainty(u.parameter(), u.distribution(), u.spread());
		}
		MonteCarloSettings settings = builder.build();
		MonteCarloGoldens.refuseBug158(c, simulation, settings);

		MonteCarloResult flown = new MonteCarloSimulationRunner().run(simulation, settings);
		if (flown.getRunResults().size() != c.runCount()) {
			throw new IllegalStateException(c.name() + ": " + flown.getRunResults().size() + " runs");
		}
		for (int i = 0; i < c.runCount(); i++) {
			if (flown.getRunResults().get(i).sample().getRunNumber() != i + 1) {
				throw new IllegalStateException(c.name() + ": the run at " + i + " is not the run " + (i + 1));
			}
		}
		if (refuseDecisions) {
			MonteCarloGoldens.refuseLastBitDecisions(c, simulation, flown.getNominalResult());
			for (MonteCarloRunResult run : flown.getRunResults()) {
				MonteCarloGoldens.refuseLastBitDecisions(c, simulation, run);
			}
		}
		// The runner's elapsed time is the wall clock's: the report prints the result with 0.
		MonteCarloResult result = new MonteCarloResult(flown.getSettings(), flown.getNominalResult(),
				flown.getRunResults(), 0);
		return new Flown(simulation, result, embedded(c.name(), c.description(), input, c.example(), c.simulation(),
				simulation, result));
	}

	/**
	 * Flies the analysis of a simulation that is no example's, with one uncertainty, as {@link #flyGoldenCase} flies
	 * a case (the stable options, one thread, bug 158 refused); {@code name} and {@code description} are what the
	 * result is called in its schema. The last-bit decisions are not refused: nothing replays these trajectories in
	 * QtRocket, which prints the report of the result as the file holds it (the simulation of OpenRocket's
	 * MonteCarloReportTest deploys its parachute 0.46 s before its apogee, rule E).
	 */
	public static Flown fly(String name, String description, Simulation simulation, int runCount, int seed,
			MonteCarloParameter parameter, MonteCarloDistribution distribution, double spread) throws Exception {
		return fly(new MonteCarloGoldens.Case(name, description, "", 0, runCount, seed,
				List.of(new MonteCarloGoldens.Uncertainty(parameter, distribution, spread))), simulation, "", false);
	}

	/**
	 * {@code result} in the monte-carlo goldens' case schema: the members MonteCarloGoldens.run() writes (:268-298),
	 * in its order, with {@code simulation}'s name and options.
	 */
	public static Map<String, Object> embedded(String name, String description, String input, String example,
			int simulationIndex, Simulation simulation, MonteCarloResult result) throws Exception {
		SimulationOptions options = simulation.getOptions();
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "monte-carlo");
		root.put("schemaVersion", MonteCarloGoldens.SCHEMA_VERSION);
		root.put("case", name);
		root.put("description", description);
		root.put("input", input);
		root.put("example", example);
		Map<String, Object> sim = AnalysisJson.object();
		sim.put("index", simulationIndex);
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
		root.put("settings", MonteCarloGoldens.settingsOf(result.getSettings()));
		root.put("nominal", MonteCarloGoldens.runOf(result.getNominalResult()));
		List<Object> runs = AnalysisJson.array();
		for (MonteCarloRunResult run : result.getRunResults()) {
			runs.add(MonteCarloGoldens.runOf(run));
		}
		root.put("runs", runs);
		root.put("landingBodies", MonteCarloGoldens.landingBodiesOf(result));
		root.put("flightBranches", MonteCarloGoldens.flightBranchesOf(result));
		root.put("dispersion", MonteCarloGoldens.dispersionOf(result));
		root.put("metrics", MonteCarloGoldens.metricsOf(result));
		root.put("csv", MonteCarloGoldens.csvOf(result));
		return root;
	}

}
