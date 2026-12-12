package analysis;

import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collection;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.BarrowmanCalculator;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.masscalc.MassCalculator;
import info.openrocket.core.models.wind.WindModelType;
import info.openrocket.core.optimization.general.Function;
import info.openrocket.core.optimization.general.FunctionOptimizer;
import info.openrocket.core.optimization.general.OptimizationController;
import info.openrocket.core.optimization.general.OptimizationException;
import info.openrocket.core.optimization.general.ParallelExecutorCache;
import info.openrocket.core.optimization.general.ParallelFunctionCache;
import info.openrocket.core.optimization.general.Point;
import info.openrocket.core.optimization.general.multidim.MultidirectionalSearchOptimizer;
import info.openrocket.core.optimization.general.multidim.SearchPattern;
import info.openrocket.core.optimization.general.onedim.GoldenSectionSearchOptimizer;
import info.openrocket.core.optimization.rocketoptimization.OptimizableParameter;
import info.openrocket.core.optimization.rocketoptimization.OptimizationGoal;
import info.openrocket.core.optimization.rocketoptimization.RocketOptimizationFunction;
import info.openrocket.core.optimization.rocketoptimization.SimulationDomain;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.optimization.rocketoptimization.domains.IdentitySimulationDomain;
import info.openrocket.core.optimization.rocketoptimization.domains.StabilityDomain;
import info.openrocket.core.optimization.rocketoptimization.goals.MaximizationGoal;
import info.openrocket.core.optimization.rocketoptimization.goals.MinimizationGoal;
import info.openrocket.core.optimization.rocketoptimization.goals.ValueSeekGoal;
import info.openrocket.core.optimization.rocketoptimization.parameters.MaximumAltitudeParameter;
import info.openrocket.core.optimization.rocketoptimization.parameters.StabilityParameter;
import info.openrocket.core.optimization.services.OptimizationServiceHelper;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.unit.Value;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.MathUtil;
import info.openrocket.core.util.Pair;
import probe.DeterministicUuids;

/**
 * The family optimizer of tools/openrocket-analysis (its README.md, "The family optimizer"): OpenRocket's rocket
 * optimizer run as its optimization dialog runs it, on example designs, recording the path and the lazy evaluation
 * list of every case.
 * <p>
 * A case is what a user sets up in the dialog (Tools > Rocket optimization): the design's copy
 * ({@code document.copy()}), one of its simulations, the modifiers chosen in the tree (each {@code initialize()}d on
 * that simulation, as startOptimization() does), the parameter, the goal and the required stability. The run is
 * OptimizationWorker's: a {@link RocketOptimizationFunction} over the simulation, a {@link ParallelExecutorCache} of
 * ONE thread, the {@link GoldenSectionSearchOptimizer} for one modifier and the {@link MultidirectionalSearchOptimizer}
 * for more, started at the modifiers' current scaled values, and a controller that stops once the step size is below
 * OptimizationWorker.STEP_SIZE_LIMIT (0.005; a case may stop earlier, after a number of steps). Without the dialog: the
 * dialog writes each step's point into the simulation the function copies (OpenRocket bug 163, whose fix gives
 * QtRocket's function a frozen base); here nothing changes that simulation, which is the path the fix gives.
 * <p>
 * OpenRocket's own count of evaluations depends on timing (its executor runs guesses the golden section search aborts
 * and points the multidirectional search queues after its last step, or not, as the threads go). The cache is wrapped
 * to record the LAZY evaluation list, as tools/openrocket-probes/optimizer-paths does: every point the optimizer
 * WAITS for that is inside [0, 1] and was not waited for before (by Point's own equals() and hashCode(), as the
 * cache's HashMap compares them), in the order of the waits, with its value and what the function's listener heard
 * of its evaluation. QtRocket's optimizers evaluate exactly these points, in this order.
 * <p>
 * Near ties: QtRocket's stability values differ from OpenRocket's in the last bits, and its flights at the stable step
 * within the stable-step tolerances, so a comparison of two values that close could go the other way and change the
 * path. Every case is replayed from its recorded values with the optimizer's own decisions (the golden section
 * search's region and guess order, the multidirectional search's sorts and acceptance), the replay checked to give the
 * recorded steps, and refused when a decision's two values lie within {@link #STABILITY_MARGIN} (a flight:
 * {@link #FLIGHT_MARGIN}) of each other, relative to their scale. The stability domain's decisions (in or out: a
 * last-bit difference of the stability there turns a value into (d + 1) 1e200) are checked too: a case is refused when
 * the stability of an evaluation in the lazy list lies within {@link #STABILITY_MARGIN} of a limit that is set,
 * relative to the larger magnitude of the two ({@link MarginRecordingDomain}).
 * <p>
 * The preferences are the goldens' (ServicesForTesting's, as AnalysisEnvironment sets them up) but for the default
 * Mach number, which StabilityParameter and StabilityDomain read: 0.3, a real installation's (its test preferences
 * answer 0).
 */
public final class OptimizerGoldens {

	static final int SCHEMA_VERSION = 1;

	/** The default Mach number of a real installation (ApplicationPreferences.getDefaultMach()). */
	static final double DIALOG_MACH = 0.3;

	/** OptimizationWorker.STEP_SIZE_LIMIT: the dialog's controller stops once the step size is below it. */
	static final double STEP_SIZE_LIMIT = 0.005;

	/** The stable flight of a flight goal: tools/openrocket-goldens' SimulationDumper.STABLE_TIME_STEP. */
	static final double STABLE_TIME_STEP = 0.01;

	/** The fixed random seed of a flight goal (SimulationDumper.RANDOM_SEED). */
	static final int RANDOM_SEED = 0;

	/**
	 * The smallest relative difference of two values the optimizer compares in a case without a flight: 100 times the
	 * values' tolerance in the C++ comparison (a relative 1e-9).
	 */
	static final double STABILITY_MARGIN = 1e-7;

	/**
	 * The same in a case with flights: 100 times the stable-step tolerance of a summary value (a relative 1e-6,
	 * tests/core/goldens/GoldenStableSimulations.h).
	 */
	static final double FLIGHT_MARGIN = 1e-4;

	/** The parameters the cases optimize. */
	enum Parameter {
		/** StabilityParameter(false): "Stability (cal)". */
		STABILITY_RELATIVE("stability-relative"),
		/** StabilityParameter(true): "Stability (cm)". */
		STABILITY_ABSOLUTE("stability-absolute"),
		/** MaximumAltitudeParameter: "Apogee altitude", a flight. */
		APOGEE_ALTITUDE("apogee-altitude");

		final String id;

		Parameter(String id) {
			this.id = id;
		}
	}

	/** The required stability of the dialog: NaN for a limit not ticked. */
	record Limits(double minimum, boolean minAbsolute, double maximum, boolean maxAbsolute) {
	}

	/** A modifier chosen in the tree: the {@code nth} (from 0) of the component's name and the modifier's name. */
	record Choice(String component, int nth, String name) {
	}

	/**
	 * A case: its name and description, the example's file name, the simulation's index, the parameter, the goal
	 * ("maximize", "minimize" or "seek" with {@code seek}), the required stability (null: none, the identity domain),
	 * whether the simulation flies at the stable step without wind, the number of steps after which the controller
	 * stops (0: none) and the modifiers.
	 */
	record Case(String name, String description, String example, int simulation, Parameter parameter, String goal,
			double seek, Limits domain, boolean stableFlight, int maxSteps, List<Choice> modifiers) {
	}

	private static final double NONE = Double.NaN;

	/** The cases, in the order of the manifest. */
	static List<Case> cases() {
		List<Case> list = new ArrayList<>();
		list.add(new Case("seek-2-cal-fin-height",
				"A simple model rocket: the fin height for a stability of 2 cal, at least 1 cal"
						+ " (the golden section search)",
				"A simple model rocket.ork", 0, Parameter.STABILITY_RELATIVE, "seek", 2.0,
				new Limits(1.0, false, NONE, false), false, 0,
				List.of(new Choice("Trapezoidal fin set", 0, "Height"))));
		list.add(new Case("seek-2-cal-fin-height-nose-length",
				"A simple model rocket: the fin height and the nose cone length for a stability of 2 cal,"
						+ " at least 1 cal",
				"A simple model rocket.ork", 0, Parameter.STABILITY_RELATIVE, "seek", 2.0,
				new Limits(1.0, false, NONE, false), false, 0,
				List.of(new Choice("Trapezoidal fin set", 0, "Height"), new Choice("Nose cone", 0, "Length"))));
		list.add(new Case("maximize-cal-fins-tube-3d",
				"A simple model rocket: the most stability (cal) from the fins' root chord and sweep and the"
						+ " body tube's length, at most 4 cal",
				"A simple model rocket.ork", 0, Parameter.STABILITY_RELATIVE, "maximize", NONE,
				new Limits(NONE, false, 4.0, false), false, 0,
				List.of(new Choice("Trapezoidal fin set", 0, "Root chord"),
						new Choice("Trapezoidal fin set", 0, "Sweep"), new Choice("Body tube", 0, "Length"))));
		list.add(new Case("minimize-cm-two-stage",
				"Two stage high power rocket: the least stability (cm) from the sustainer's fin height,"
						+ " within 20 to 50 cm",
				"Two stage high power rocket.ork", 0, Parameter.STABILITY_ABSOLUTE, "minimize", NONE,
				new Limits(0.2, true, 0.5, true), false, 0,
				List.of(new Choice("Trapezoidal Fin Set", 0, "Height"))));
		list.add(new Case("maximize-cal-pods",
				"Pods--airframes and winglets: the most stability (cal) from the vertical stabilizer's height and the"
						+ " airframe's length, without a required stability",
				"Pods--airframes and winglets.ork", 0, Parameter.STABILITY_RELATIVE, "maximize", NONE, null, false, 0,
				List.of(new Choice("Vertical stabilizer", 0, "Height"), new Choice("Airframe", 0, "Length"))));
		list.add(new Case("seek-15-cm-boosters",
				"Parallel booster staging: the booster fins' height, the boosters' length and the nose cone's"
						+ " length for a stability of 15 cm, at least 2 cal and at most 20 cm",
				"Parallel booster staging.ork", 0, Parameter.STABILITY_ABSOLUTE, "seek", 0.15,
				new Limits(2.0, false, 0.2, true), false, 0,
				List.of(new Choice("Trapezoidal Fin Set", 0, "Height"), new Choice("Booster Body Tube", 0, "Length"),
						new Choice("Nose Cone", 0, "Length"))));
		list.add(new Case("minimize-cal-clustered",
				"Clustered motors: the least stability (cal) from the nose cone length, at least 2 cal",
				"Clustered motors.ork", 0, Parameter.STABILITY_RELATIVE, "minimize", NONE,
				new Limits(2.0, false, NONE, false), false, 0,
				List.of(new Choice("Nose cone", 0, "Length"))));
		list.add(new Case("maximize-apogee-nose-tube",
				"A simple model rocket: the highest apogee from the nose cone and body tube lengths, at least 1 cal,"
						+ " flown at 0.01 s without wind (the first 10 steps)",
				"A simple model rocket.ork", 0, Parameter.APOGEE_ALTITUDE, "maximize", NONE,
				new Limits(1.0, false, NONE, false), true, 10,
				List.of(new Choice("Nose cone", 0, "Length"), new Choice("Body tube", 0, "Length"))));
		return list;
	}

	// ---------------------------------------------------------------------------------------------- main

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Path repo = Path.of(args[0]);
		Path out = Path.of(args[1]);
		Path work = Path.of(args[2]);
		AnalysisEnvironment.bootstrap(repo, work);
		useDialogMach();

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

	/** Test preferences that answer the default Mach number of a real installation (see the class comment). */
	public static final class DialogPreferences extends ServicesForTesting.PreferencesForTesting {
		@Override
		public double getDouble(String key, double defaultValue) {
			if (key.equals(ApplicationPreferences.DEFAULT_MACH_NUMBER)) {
				return DIALOG_MACH;
			}
			return super.getDouble(key, defaultValue);
		}
	}

	/** Binds {@link DialogPreferences} over AnalysisEnvironment's injector, keeping its databases. */
	static void useDialogMach() {
		ComponentPresetDao presets = Application.getInjector().getInstance(ComponentPresetDao.class);
		ThrustCurveMotorSetDatabase motors = Application.getInjector().getInstance(ThrustCurveMotorSetDatabase.class);
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(DialogPreferences.class);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
		if (Application.getPreferences().getDefaultMach() != DIALOG_MACH) {
			throw new IllegalStateException(
					"the default Mach number is " + Application.getPreferences().getDefaultMach());
		}
	}

	// ---------------------------------------------------------------------------------------------- one case

	/** What the function's listener heard of one evaluation. */
	record Heard(double[] point, double[] state, Value domainReference, Value parameterValue, double goalValue) {
	}

	static Map<String, Object> run(Path repo, Case c, String input) throws Exception {
		DeterministicUuids.reseed(c.name());
		OpenRocketDocument document = new GeneralRocketLoader(repo.resolve("data/examples").resolve(c.example())
				.toFile()).load();
		AnalysisEnvironment.settle(document.getRocket());
		OpenRocketDocument copy = document.copy();
		Simulation simulation = copy.getSimulations().get(c.simulation());
		if (c.stableFlight()) {
			SimulationOptions options = simulation.getOptions();
			options.setTimeStep(STABLE_TIME_STEP);
			options.setWindModelType(WindModelType.AVERAGE);
			options.getAverageWindModel().setAverage(0);
			options.getAverageWindModel().setStandardDeviation(0);
			options.setRandomSeed(RANDOM_SEED);
			options.setRandomSeedFixed(true);
		}

		List<SimulationModifier> all = new ArrayList<>(OptimizationServiceHelper.getSimulationModifiers(copy));
		SimulationModifier[] modifiers = new SimulationModifier[c.modifiers().size()];
		for (int i = 0; i < modifiers.length; i++) {
			modifiers[i] = find(all, c.modifiers().get(i));
		}
		for (SimulationModifier m : modifiers) {
			m.initialize(simulation);
		}
		List<Object> modifierList = AnalysisJson.array();
		double[] initial = new double[modifiers.length];
		for (int i = 0; i < modifiers.length; i++) {
			SimulationModifier m = modifiers[i];
			if (!(m.getMinValue() < m.getMaxValue())) {
				// OpenRocket bug 167 (QtRocket's fix: a negative value's range is not singular) and a value of zero.
				throw new IllegalStateException(c.name() + ": the range of " + m.getName() + " is singular");
			}
			RocketComponent component = (RocketComponent) m.getRelatedObject();
			initial[i] = m.getCurrentScaledValue(simulation);
			Map<String, Object> o = AnalysisJson.object();
			o.put("path", AnalysisEnvironment.pathOf(component));
			o.put("component", component.getName());
			o.put("componentClass", component.getClass().getSimpleName());
			o.put("name", m.getName());
			o.put("unitGroup", unitGroupName(m.getUnitGroup()));
			o.put("min", m.getMinValue());
			o.put("max", m.getMaxValue());
			o.put("current", m.getCurrentSIValue(simulation));
			o.put("scaled", initial[i]);
			modifierList.add(o);
		}

		OptimizableParameter parameter = switch (c.parameter()) {
			case STABILITY_RELATIVE -> new StabilityParameter(false);
			case STABILITY_ABSOLUTE -> new StabilityParameter(true);
			case APOGEE_ALTITUDE -> new MaximumAltitudeParameter();
		};
		OptimizationGoal goal = switch (c.goal()) {
			case "maximize" -> new MaximizationGoal();
			case "minimize" -> new MinimizationGoal();
			case "seek" -> new ValueSeekGoal(c.seek());
			default -> throw new IllegalArgumentException(c.goal());
		};
		MarginRecordingDomain recordingDomain = c.domain() == null ? null : new MarginRecordingDomain(c.domain());
		SimulationDomain domain = recordingDomain == null ? new IdentitySimulationDomain() : recordingDomain;

		RocketOptimizationFunction function = new RocketOptimizationFunction(simulation, parameter, goal, domain,
				modifiers);
		List<Heard> heard = Collections.synchronizedList(new ArrayList<>());
		Map<List<Long>, Double> domainMargins = Collections.synchronizedMap(new HashMap<>());
		function.addRocketOptimizationListener((point, state, domainReference, parameterValue, goalValue) -> {
			double[] values = new double[state.length];
			for (int i = 0; i < state.length; i++) {
				values[i] = state[i].getValue();
			}
			heard.add(new Heard(point.asArray(), values, domainReference, parameterValue, goalValue));
			if (recordingDomain != null) {
				// The evaluation's domain margin, computed on this thread right before (one evaluation thread).
				domainMargins.putIfAbsent(bits(point.asArray()), recordingDomain.lastMargin());
			}
		});

		LazyRecordingCache cache = new LazyRecordingCache();
		cache.setFunction(function);
		FunctionOptimizer optimizer = modifiers.length == 1 ? new GoldenSectionSearchOptimizer(cache)
				: new MultidirectionalSearchOptimizer(cache);
		List<double[][]> steps = new ArrayList<>();
		List<double[]> stepValues = new ArrayList<>();
		OptimizationController controller = (oldPoint, oldValue, newPoint, newValue, stepSize) -> {
			steps.add(new double[][] { oldPoint.asArray(), newPoint.asArray() });
			stepValues.add(new double[] { oldValue, newValue, stepSize });
			// OptimizationWorker.stepTaken(): "stepSize < STEP_SIZE_LIMIT" ends the optimization (a NaN goes on).
			return !(stepSize < STEP_SIZE_LIMIT) && (c.maxSteps() == 0 || steps.size() < c.maxSteps());
		};
		optimizer.optimize(new Point(initial), controller);
		cache.shutDown();

		// The lazy evaluation list with what the listener heard of each point's evaluation.
		List<Point> lazy = cache.lazy();
		Map<List<Long>, Heard> heardByPoint = new HashMap<>();
		synchronized (heard) {
			for (Heard h : heard) {
				Heard first = heardByPoint.putIfAbsent(bits(h.point()), h);
				if (first != null && !sameHeard(first, h)) {
					throw new IllegalStateException(c.name() + ": two evaluations of " + new Point(h.point())
							+ " differ");
				}
			}
		}
		List<Object> evaluations = AnalysisJson.array();
		Map<Point, Double> values = new HashMap<>();
		for (Point point : lazy) {
			double value = cache.getValue(point);
			values.put(point, value);
			Heard h = heardByPoint.get(bits(point.asArray()));
			if (h == null) {
				throw new IllegalStateException(c.name() + ": the listener heard nothing of " + point);
			}
			if (Double.doubleToRawLongBits(h.goalValue()) != Double.doubleToRawLongBits(value)) {
				throw new IllegalStateException(c.name() + ": the listener heard another value of " + point);
			}
			evaluations.add(AnalysisJson.list(doubles(point.asArray()), value, doubles(h.state()),
					valueOf(h.domainReference()), valueOf(h.parameterValue())));
		}

		double scale = c.goal().equals("seek") ? Math.abs(c.seek()) : 0.0;
		Replay replay = modifiers.length == 1 ? replayGoldenSection(values, steps, scale)
				: replayMultidirectional(values, new Point(initial), steps, scale);
		double limit = c.parameter() == Parameter.APOGEE_ALTITUDE ? FLIGHT_MARGIN : STABILITY_MARGIN;
		System.err.println("  steps=" + steps.size() + " evaluations=" + lazy.size() + " smallest margin "
				+ replay.margin + " at step " + replay.marginStep + " (" + replay.marginValues + ")");
		if (!(replay.margin >= limit)) {
			throw new IllegalStateException(c.name() + ": a near tie, a margin of " + replay.margin + " at step "
					+ replay.marginStep + " (" + replay.marginValues + "): choose another case");
		}
		if (recordingDomain != null) {
			// The domain's decisions: how close each evaluation of the lazy list lies to a limit that is set.
			double domainMargin = Double.POSITIVE_INFINITY;
			for (Point point : lazy) {
				Double m = domainMargins.get(bits(point.asArray()));
				if (m == null) {
					throw new IllegalStateException(c.name() + ": no domain margin of " + point);
				}
				domainMargin = Math.min(domainMargin, m);
			}
			System.err.println("  smallest domain margin " + domainMargin);
			if (!(domainMargin >= STABILITY_MARGIN)) {
				throw new IllegalStateException(c.name() + ": an evaluation within " + domainMargin
						+ " of a limit of the required stability: choose another case");
			}
		}

		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "optimizer");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("case", c.name());
		root.put("description", c.description());
		root.put("input", input);
		root.put("example", c.example());
		Map<String, Object> sim = AnalysisJson.object();
		sim.put("index", c.simulation());
		sim.put("name", simulation.getName());
		root.put("simulation", sim);
		if (c.stableFlight()) {
			Map<String, Object> options = AnalysisJson.object();
			options.put("timeStep", STABLE_TIME_STEP);
			options.put("windModel", "AVERAGE");
			options.put("windAverage", 0.0);
			options.put("windStandardDeviation", 0.0);
			options.put("randomSeed", RANDOM_SEED);
			options.put("randomSeedFixed", true);
			root.put("flightOptions", options);
		} else {
			root.put("flightOptions", null);
		}
		Map<String, Object> p = AnalysisJson.object();
		p.put("id", c.parameter().id);
		p.put("name", parameter.getName());
		p.put("unitGroup", unitGroupName(parameter.getUnitGroup()));
		root.put("parameter", p);
		Map<String, Object> g = AnalysisJson.object();
		g.put("kind", c.goal());
		g.put("value", c.goal().equals("seek") ? (Object) c.seek() : null);
		root.put("goal", g);
		Map<String, Object> d = AnalysisJson.object();
		if (c.domain() == null) {
			d.put("kind", "identity");
		} else {
			d.put("kind", "stability");
			d.put("minimum", c.domain().minimum());
			d.put("minAbsolute", c.domain().minAbsolute());
			d.put("maximum", c.domain().maximum());
			d.put("maxAbsolute", c.domain().maxAbsolute());
		}
		root.put("domain", d);
		root.put("optimizer", modifiers.length == 1 ? "golden-section" : "multidirectional");
		root.put("maxSteps", c.maxSteps() == 0 ? null : (Object) c.maxSteps());
		root.put("modifiers", modifierList);
		root.put("initial", doubles(initial));
		List<Object> stepList = AnalysisJson.array();
		for (int i = 0; i < steps.size(); i++) {
			stepList.add(AnalysisJson.list(doubles(steps.get(i)[0]), stepValues.get(i)[0], doubles(steps.get(i)[1]),
					stepValues.get(i)[1], stepValues.get(i)[2]));
		}
		root.put("steps", stepList);
		root.put("evaluations", evaluations);
		Map<String, Object> result = AnalysisJson.object();
		result.put("optimum", doubles(optimizer.getOptimumPoint().asArray()));
		result.put("value", optimizer.getOptimumValue());
		result.put("steps", steps.size());
		result.put("evaluations", lazy.size());
		root.put("result", result);
		Map<String, Object> margin = AnalysisJson.object();
		margin.put("smallest", replay.margin);
		margin.put("step", replay.marginStep);
		margin.put("limit", limit);
		root.put("margin", margin);
		return root;
	}

	/** The {@code choice.nth()}-th modifier of {@code all} (in the service's order) of its component name and name. */
	static SimulationModifier find(List<SimulationModifier> all, Choice choice) {
		int n = 0;
		for (SimulationModifier m : all) {
			if (((RocketComponent) m.getRelatedObject()).getName().equals(choice.component())
					&& m.getName().equals(choice.name())) {
				if (n == choice.nth()) {
					return m;
				}
				n++;
			}
		}
		throw new IllegalArgumentException("no modifier " + choice);
	}

	static boolean sameHeard(Heard a, Heard b) {
		return bits(a.state()).equals(bits(b.state()))
				&& Double.doubleToRawLongBits(a.goalValue()) == Double.doubleToRawLongBits(b.goalValue())
				&& String.valueOf(valueOf(a.domainReference())).equals(String.valueOf(valueOf(b.domainReference())))
				&& String.valueOf(valueOf(a.parameterValue())).equals(String.valueOf(valueOf(b.parameterValue())));
	}

	static List<Long> bits(double[] values) {
		List<Long> list = new ArrayList<>(values.length);
		for (double v : values) {
			list.add(Double.doubleToRawLongBits(v));
		}
		return list;
	}

	static List<Object> doubles(double[] values) {
		List<Object> list = AnalysisJson.array();
		for (double v : values) {
			list.add(v);
		}
		return list;
	}

	/** A Value as [its SI value, its unit], or null. */
	static Object valueOf(Value value) {
		return value == null ? null : AnalysisJson.list(value.getValue(), value.getUnit().getUnit());
	}

	/** The name of {@code group}'s UnitGroup field without "UNITS_" (as tools/openrocket-gui-pins' optimizer). */
	static String unitGroupName(UnitGroup group) throws IllegalAccessException {
		for (java.lang.reflect.Field field : UnitGroup.class.getFields()) {
			if (field.getType() == UnitGroup.class && field.get(null) == group
					&& field.getName().startsWith("UNITS_")) {
				return field.getName().substring("UNITS_".length());
			}
		}
		throw new IllegalArgumentException("an unknown unit group");
	}

	/**
	 * The case's {@link StabilityDomain}, which also computes how close each evaluation's stability lies to the limits
	 * that are set: the domain's in-or-out decisions are near ties of their own. The stability is computed as
	 * StabilityDomain.getDistanceToDomain() computes it (StabilityDomain.java:65-98: the worst CP at the default Mach,
	 * AOA 0, roll 0, minus the launch CG; relative to the largest diameter of the active symmetric components), and a
	 * limit's margin is |limit - stability| relative to the larger magnitude of the two (the absolute or the relative
	 * stability, as the limit is). Every limit that is set counts, even one Java does not reach because an earlier
	 * one decided. A NaN stability (no CP or CG weight) gives no margin. The executor has ONE evaluation thread, so the
	 * function's listener reads the margin of the evaluation it hears right after the domain computed it on that
	 * thread ({@link #lastMargin()}).
	 */
	static final class MarginRecordingDomain implements SimulationDomain {
		private final Limits limits;
		private final StabilityDomain domain;
		private final ThreadLocal<Double> last = new ThreadLocal<>();

		MarginRecordingDomain(Limits limits) {
			this.limits = limits;
			this.domain = new StabilityDomain(limits.minimum(), limits.minAbsolute(), limits.maximum(),
					limits.maxAbsolute());
		}

		@Override
		public Pair<Double, Value> getDistanceToDomain(Simulation simulation) {
			Pair<Double, Value> distance = domain.getDistanceToDomain(simulation);
			last.set(margin(simulation));
			return distance;
		}

		/** The margin of the last evaluation on this thread. */
		double lastMargin() {
			Double margin = last.get();
			if (margin == null) {
				throw new IllegalStateException("no domain decision on this thread");
			}
			return margin;
		}

		private double margin(Simulation simulation) {
			FlightConfiguration configuration = simulation.getActiveConfiguration();
			FlightConditions conditions = new FlightConditions(configuration);
			conditions.setMach(Application.getPreferences().getDefaultMach());
			conditions.setAOA(0);
			conditions.setRollRate(0);
			CoordinateIF cp = new BarrowmanCalculator().getWorstCP(configuration, conditions, null);
			CoordinateIF cg = MassCalculator.calculateLaunch(configuration).getCM();
			double cpx = cp.getWeight() > 0.000001 ? cp.getX() : Double.NaN;
			double cgx = cg.getWeight() > 0.000001 ? cg.getX() : Double.NaN;
			double absolute = cpx - cgx;
			double diameter = 0;
			for (RocketComponent component : configuration.getActiveComponents()) {
				if (component instanceof SymmetricComponent symmetric) {
					diameter = MathUtil.max(diameter, symmetric.getForeRadius() * 2, symmetric.getAftRadius() * 2);
				}
			}
			double relative = absolute / diameter;
			double margin = Double.POSITIVE_INFINITY;
			if (!Double.isNaN(limits.minimum())) {
				margin = Math.min(margin, limitMargin(limits.minimum(), limits.minAbsolute() ? absolute : relative));
			}
			if (!Double.isNaN(limits.maximum())) {
				margin = Math.min(margin, limitMargin(limits.maximum(), limits.maxAbsolute() ? absolute : relative));
			}
			return margin;
		}

		private static double limitMargin(double limit, double stability) {
			if (Double.isNaN(stability)) {
				return Double.POSITIVE_INFINITY;
			}
			return Math.abs(limit - stability) / Math.max(Math.abs(limit), Math.abs(stability));
		}
	}

	// ---------------------------------------------------------------------------------------------- the replays

	/** What a replay found: the smallest margin of a decision, at which step (from 1) and between which values. */
	static final class Replay {
		double margin = Double.POSITIVE_INFINITY;
		int marginStep;
		String marginValues = "";
		int step;
		final double scale;

		Replay(double scale) {
			this.scale = scale;
		}

		/**
		 * Records the comparison of {@code x} and {@code y}: their difference relative to the larger magnitude of the
		 * two (or of the scale of a seek goal's values, the sought value's: |v - g| keeps the error of v). Two
		 * Double.MAX_VALUEs (points outside the unit cube, a NaN goal or distance) are the same in both
		 * implementations.
		 */
		void compare(double x, double y) {
			if (x == Double.MAX_VALUE && y == Double.MAX_VALUE) {
				return;
			}
			double m = Math.abs(x - y) / Math.max(scale, Math.max(Math.abs(x), Math.abs(y)));
			if (m < margin) {
				margin = m;
				marginStep = step;
				marginValues = x + " and " + y;
			}
		}
	}

	/** The cache's value of {@code point}: Double.MAX_VALUE outside the unit cube (ParallelExecutorCache). */
	static double valueAt(Map<Point, Double> values, Point point) {
		for (int i = 0; i < point.dim(); i++) {
			double d = point.get(i);
			if (!(d >= 0.0 && d <= 1.0)) {
				return Double.MAX_VALUE;
			}
		}
		Double value = values.get(point);
		if (value == null) {
			throw new IllegalStateException("the replay reads " + point + ", which was not evaluated");
		}
		return value;
	}

	private static final double ALPHA = (2.23606797749979 - 1) / 2.0;

	private static Point section1(Point a, Point b) {
		double va = a.get(0);
		double vb = b.get(0);
		return new Point(va + (1 - ALPHA) * (vb - va));
	}

	private static Point section2(Point a, Point b) {
		double va = a.get(0);
		double vb = b.get(0);
		return new Point(va + ALPHA * (vb - va));
	}

	/** GoldenSectionSearchOptimizer.optimize() over the recorded values. */
	static Replay replayGoldenSection(Map<Point, Double> values, List<double[][]> steps, double scale) {
		Replay replay = new Replay(scale);
		Point a = new Point(0.0);
		Point d = new Point(1.0);
		Point b = section1(a, d);
		Point c = section2(a, d);
		for (double[][] step : steps) {
			replay.step++;
			double fa = valueAt(values, a);
			double fd = valueAt(values, d);
			Point guessAC = section1(a, c);
			Point guessBD = section2(b, d);
			if (!Double.isNaN(fd)) {
				replay.compare(fa, fd);
			}
			double fb = valueAt(values, b);
			double fc = valueAt(values, c);
			double min = MathUtil.min(fa, fb, fc, fd);
			for (double f : new double[] { fa, fb, fc, fd }) {
				if (f != min && !Double.isNaN(f)) {
					replay.compare(min, f);
				}
			}
			Point current;
			if (min == fa) {
				current = a;
			} else if (min == fb) {
				current = b;
			} else if (min == fc) {
				current = c;
			} else {
				current = d;
			}
			if (min == fa || min == fb) {
				d = c;
				c = b;
				b = guessAC;
			} else {
				a = b;
				b = c;
				c = guessBD;
			}
			check(current, step[1], replay.step);
		}
		return replay;
	}

	/** MultidirectionalSearchOptimizer.optimize() over the recorded values (no expansion, no coordinate search). */
	static Replay replayMultidirectional(Map<Point, Double> values, Point initial, List<double[][]> steps,
			double scale) {
		Replay replay = new Replay(scale);
		double stepSize = 0.5;
		List<Point> simplex = new ArrayList<>();
		simplex.add(initial);
		for (Point p : SearchPattern.square(initial.dim())) {
			simplex.add(initial.add(p.mul(stepSize)));
		}
		boolean simplexComputed = false;
		for (double[][] step : steps) {
			replay.step++;
			if (!simplexComputed) {
				sort(values, simplex, replay);
				simplexComputed = true;
			}
			Point current = simplex.get(0);
			double currentValue = valueAt(values, current);
			List<Point> reflection = new ArrayList<>();
			for (int i = 1; i < simplex.size(); i++) {
				reflection.add(current.mul(2).sub(simplex.get(i)));
			}
			boolean accept = false;
			for (Point r : reflection) {
				double v = valueAt(values, r);
				replay.compare(v, currentValue);
				if (v < currentValue) {
					accept = true;
				}
			}
			if (accept) {
				simplex.clear();
				simplex.add(current);
				simplex.addAll(reflection);
				sort(values, simplex, replay);
			} else {
				for (int i = 1; i < simplex.size(); i++) {
					simplex.set(i, simplex.get(i).add(current).mul(0.5));
				}
				stepSize /= 2;
				simplexComputed = false;
			}
			check(simplex.get(0), step[1], replay.step);
		}
		return replay;
	}

	/** The simplex sorted as FunctionCacheComparator sorts it, every pair's margin recorded. */
	static void sort(Map<Point, Double> values, List<Point> simplex, Replay replay) {
		for (int i = 0; i < simplex.size(); i++) {
			for (int j = i + 1; j < simplex.size(); j++) {
				replay.compare(valueAt(values, simplex.get(i)), valueAt(values, simplex.get(j)));
			}
		}
		simplex.sort((p1, p2) -> Double.compare(valueAt(values, p1), valueAt(values, p2)));
	}

	/** Refuses a replay whose step {@code step} did not end at the recorded point. */
	static void check(Point replayed, double[] recorded, int step) {
		if (!bits(replayed.asArray()).equals(bits(recorded))) {
			throw new IllegalStateException("the replay's step " + step + " ends at " + replayed + ", not "
					+ new Point(recorded));
		}
	}

	// ---------------------------------------------------------------------------------------------- the cache

	/**
	 * The cache the optimizers get: OpenRocket's ParallelExecutorCache of one thread (OptimizationWorker's), wrapped to
	 * record the lazy evaluation list (tools/openrocket-probes/optimizer-paths' LazyRecordingCache).
	 */
	static final class LazyRecordingCache implements ParallelFunctionCache {
		private final ParallelExecutorCache delegate = new ParallelExecutorCache(1);
		private final Map<Point, Boolean> waited = new HashMap<>();
		private final List<Point> lazy = new ArrayList<>();

		List<Point> lazy() {
			return lazy;
		}

		void shutDown() throws InterruptedException {
			delegate.getExecutor().shutdownNow();
			if (!delegate.getExecutor().awaitTermination(600, TimeUnit.SECONDS)) {
				throw new IllegalStateException("the evaluation thread did not end");
			}
		}

		private static boolean inRange(Point point) {
			for (int i = 0; i < point.dim(); i++) {
				double d = point.get(i);
				if (!(d >= 0.0 && d <= 1.0)) {
					return false;
				}
			}
			return true;
		}

		@Override
		public void compute(Collection<Point> points) {
			delegate.compute(points);
		}

		@Override
		public void compute(Point point) {
			delegate.compute(point);
		}

		@Override
		public void waitFor(Collection<Point> points) throws InterruptedException, OptimizationException {
			for (Point point : points) {
				waitFor(point);
			}
		}

		@Override
		public void waitFor(Point point) throws InterruptedException, OptimizationException {
			delegate.waitFor(point);
			if (inRange(point) && !waited.containsKey(point)) {
				waited.put(point, Boolean.TRUE);
				lazy.add(point);
			}
		}

		@Override
		public List<Point> abort(Collection<Point> points) {
			return delegate.abort(points);
		}

		@Override
		public boolean abort(Point point) {
			return delegate.abort(point);
		}

		@Override
		public void abortAll() {
			delegate.abortAll();
		}

		@Override
		public double getValue(Point point) {
			return delegate.getValue(point);
		}

		@Override
		public void clearCache() {
			delegate.clearCache();
		}

		@Override
		public Function getFunction() {
			return delegate.getFunction();
		}

		@Override
		public void setFunction(Function function) {
			delegate.setFunction(function);
		}
	}

	// ---------------------------------------------------------------------------------------------- the manifest

	static Map<String, Object> manifest(String commit, String version, boolean dirty, List<Object> cases) {
		Map<String, Object> root = AnalysisJson.object();
		root.put("schema", "optimizer-manifest");
		root.put("schemaVersion", SCHEMA_VERSION);
		root.put("generator", "tools/openrocket-analysis/generate.sh optimizer (OptimizerGoldens)");
		Map<String, Object> openrocket = AnalysisJson.object();
		openrocket.put("commit", commit);
		openrocket.put("version", version);
		openrocket.put("dirty", dirty);
		openrocket.put("javaVersion", System.getProperty("java.version"));
		root.put("openrocket", openrocket);
		root.put("mach", DIALOG_MACH);
		root.put("stepSizeLimit", STEP_SIZE_LIMIT);
		Map<String, Object> margins = AnalysisJson.object();
		margins.put("stability", STABILITY_MARGIN);
		margins.put("flight", FLIGHT_MARGIN);
		root.put("margins", margins);
		root.put("toolFixes", AnalysisJson.array());
		root.put("cases", cases);
		return root;
	}
}
