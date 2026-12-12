package probe;

import java.io.File;
import java.io.PrintStream;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.Collection;
import java.util.StringJoiner;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.optimization.general.Point;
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
import info.openrocket.core.optimization.rocketoptimization.parameters.StabilityParameter;
import info.openrocket.core.optimization.services.OptimizationServiceHelper;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.unit.Value;
import info.openrocket.core.util.Pair;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 2, part O2: what OpenRocket's rocket optimization layer (core optimization/rocketoptimization)
 * computes without a flight, on OpenRocket's own classes, headless: the names and unit groups of the nine optimizable
 * parameters (in DefaultOptimizableParameterService's order), the two StabilityParameters and StabilityDomains with
 * several limits at points of "A simple model rocket" (its fin set's height and nose cone's length modified through
 * the modifiers of DefaultSimulationModifierService, on a new evaluation copy for each point, as
 * RocketOptimizationFunction.newSimulationInstance() makes it), the same on four other examples as they load (their
 * pods, boosters and stages: StabilityDomain takes the diameter over getActiveComponents(), StabilityParameter over
 * getActiveInstances()), and evaluations of a RocketOptimizationFunction with a listener (inside and outside the
 * domain, every goal). The document is copied first, as the optimization dialog does (document.copy()). A double
 * prints as Double.toString, a Value as its SI value and its unit. tests/core/optimization/StabilityParameterTests.cpp,
 * StabilityDomainTests.cpp and RocketOptimizationFunctionTests.cpp pin what it prints by hand (expected.txt; see
 * ../README.md).
 */
public final class RocketOptimizationProbe {

	private static PrintStream out;

	private RocketOptimizationProbe() {
	}

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		out = new PrintStream(System.out, false, StandardCharsets.UTF_8);
		out.println("java " + System.getProperty("java.version"));
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		parameters(load(new File(examples, "A simple model rocket.ork")));
		simpleModelRocket(load(new File(examples, "A simple model rocket.ork")));
		for (String design : new String[] { "Pods--airframes and winglets.ork", "Parallel booster staging.ork",
				"Clustered motors.ork", "Two stage high power rocket.ork" }) {
			design(design, load(new File(examples, design)));
		}
		functions(load(new File(examples, "A simple model rocket.ork")));
		out.flush();
		System.exit(0);
	}

	// --- helpers ----------------------------------------------------------------------------------------------------

	private static String d(double value) {
		return Double.toString(value);
	}

	private static String v(Value value) {
		return value == null ? "null" : d(value.getValue()) + " " + value.getUnit().getUnit();
	}

	private static String p(Point point) {
		StringJoiner joiner = new StringJoiner(", ", "(", ")");
		for (int i = 0; i < point.dim(); i++) {
			joiner.add(d(point.get(i)));
		}
		return joiner.toString();
	}

	private static String unitGroupName(UnitGroup group) throws Exception {
		for (Field field : UnitGroup.class.getFields()) {
			if (field.getType() == UnitGroup.class && field.get(null) == group) {
				return field.getName();
			}
		}
		return "?";
	}

	private static OpenRocketDocument load(File file) throws Exception {
		return new GeneralRocketLoader(file).load().copy();
	}

	private static SimulationModifier modifier(OpenRocketDocument document, String component, String name) {
		Collection<SimulationModifier> all = OptimizationServiceHelper.getSimulationModifiers(document);
		for (SimulationModifier m : all) {
			if (((RocketComponent) m.getRelatedObject()).getName().equals(component) && m.getName().equals(name)) {
				return m;
			}
		}
		throw new IllegalArgumentException("no modifier " + component + ": " + name);
	}

	/** RocketOptimizationFunction.newSimulationInstance(). */
	private static Simulation copyOf(Simulation simulation) {
		return simulation.duplicateSimulation(simulation.getRocket().copyWithOriginalID());
	}

	private static void domain(String name, SimulationDomain domain, Simulation simulation) {
		Pair<Double, Value> distance = domain.getDistanceToDomain(simulation);
		out.println("  DOMAIN " + name + " distance=" + d(distance.getU()) + " reference=" + v(distance.getV()));
	}

	private static void stability(Simulation simulation) throws Exception {
		out.println("  PARAM relative=" + d(new StabilityParameter(false).computeValue(simulation)) + " absolute="
				+ d(new StabilityParameter(true).computeValue(simulation)));
		domain("min 1 cal", new StabilityDomain(1, false, Double.NaN, false), simulation);
		domain("max 3 cal", new StabilityDomain(Double.NaN, false, 3, false), simulation);
		domain("min 0.02 m max 0.08 m", new StabilityDomain(0.02, true, 0.08, true), simulation);
		domain("min 1 cal max 0.08 m", new StabilityDomain(1, false, 0.08, true), simulation);
		domain("min 0.02 m max 3 cal", new StabilityDomain(0.02, true, 3, false), simulation);
		domain("min 4 cal max 5 cal", new StabilityDomain(4, false, 5, false), simulation);
		domain("none relative", new StabilityDomain(Double.NaN, false, Double.NaN, false), simulation);
		domain("none absolute", new StabilityDomain(Double.NaN, true, Double.NaN, true), simulation);
		domain("identity", new IdentitySimulationDomain(), simulation);
	}

	// --- parts ------------------------------------------------------------------------------------------------------

	/** The parameters of DefaultOptimizableParameterService, in its order. */
	private static void parameters(OpenRocketDocument document) throws Exception {
		out.println("== PARAMETERS");
		for (OptimizableParameter parameter : OptimizationServiceHelper.getOptimizableParameters(document)) {
			out.println("PARAM " + parameter.getClass().getSimpleName() + " | " + parameter.getName() + " | "
					+ unitGroupName(parameter.getUnitGroup()) + " | " + parameter.getUnitGroup().getDefaultUnit().getUnit());
		}
	}

	/** The stability of "A simple model rocket" at points of its fin set's height and nose cone's length. */
	private static void simpleModelRocket(OpenRocketDocument document) throws Exception {
		Simulation simulation = document.getSimulations().get(0);
		out.println("== STABILITY A simple model rocket.ork simulation '" + simulation.getName() + "' mach="
				+ d(Application.getPreferences().getDefaultMach()));
		SimulationModifier[] modifiers = { modifier(document, "Trapezoidal fin set", "Height"),
				modifier(document, "Nose cone", "Length") };
		for (SimulationModifier m : modifiers) {
			out.println("MODIFIER " + ((RocketComponent) m.getRelatedObject()).getName() + ": " + m.getName() + " min="
					+ d(m.getMinValue()) + " max=" + d(m.getMaxValue()) + " current=" + d(m.getCurrentSIValue(simulation))
					+ " scaled=" + d(m.getCurrentScaledValue(simulation)));
		}
		double[][] points = { { 1.0 / 3.0, 1.0 / 3.0 }, { 0.0, 0.0 }, { 1.0, 1.0 }, { 0.0, 1.0 }, { 1.0, 0.0 },
				{ 0.08333333333333337, 0.3333333333333333 }, { 0.5, 0.25 }, { -0.25, 0.5 } };
		for (double[] point : points) {
			Simulation copy = copyOf(simulation);
			StringJoiner state = new StringJoiner(", ", "[", "]");
			for (int i = 0; i < modifiers.length; i++) {
				modifiers[i].modify(copy, point[i]);
				state.add(d(modifiers[i].getCurrentSIValue(copy)));
			}
			out.println("POINT " + p(new Point(point)) + " state=" + state);
			stability(copy);
		}
	}

	/** The stability of another example as it loads (its first simulation). */
	private static void design(String name, OpenRocketDocument document) throws Exception {
		Simulation simulation = document.getSimulations().get(0);
		out.println("== STABILITY " + name + " simulation '" + simulation.getName() + "'");
		stability(copyOf(simulation));
	}

	/** Evaluations of RocketOptimizationFunction with a listener. */
	private static void functions(OpenRocketDocument document) throws Exception {
		Simulation simulation = document.getSimulations().get(0);
		SimulationModifier height = modifier(document, "Trapezoidal fin set", "Height");
		SimulationModifier length = modifier(document, "Nose cone", "Length");
		function("seek 2 cal, min 1 cal", simulation, new StabilityParameter(false), new ValueSeekGoal(2.0),
				new StabilityDomain(1, false, Double.NaN, false), new SimulationModifier[] { height },
				new double[][] { { 0.0 }, { 0.5 }, { 1.0 }, { 0.07893370497854901 } });
		function("maximize absolute, identity", simulation, new StabilityParameter(true), new MaximizationGoal(),
				new IdentitySimulationDomain(), new SimulationModifier[] { height, length },
				new double[][] { { 0.25, 0.75 }, { 1.0, 0.0 } });
		function("minimize relative, min 0.02 m max 0.08 m", simulation, new StabilityParameter(false),
				new MinimizationGoal(), new StabilityDomain(0.02, true, 0.08, true),
				new SimulationModifier[] { height, length }, new double[][] { { 0.5, 0.5 }, { 0.0, 0.0 }, { 1.0, 1.0 } });
		function("seek 3 cal, min 4 cal max 5 cal", simulation, new StabilityParameter(false), new ValueSeekGoal(3.0),
				new StabilityDomain(4, false, 5, false), new SimulationModifier[] { height },
				new double[][] { { 0.0 }, { 1.0 } });
	}

	private static void function(String name, Simulation simulation, OptimizableParameter parameter,
			OptimizationGoal goal, SimulationDomain domain, SimulationModifier[] modifiers, double[][] points)
			throws Exception {
		out.println("== FUNCTION " + name + " parameter '" + parameter.getName() + "'");
		RocketOptimizationFunction function = new RocketOptimizationFunction(simulation, parameter, goal, domain,
				modifiers);
		function.addRocketOptimizationListener((point, state, domainReference, parameterValue, goalValue) -> {
			StringJoiner values = new StringJoiner(", ", "[", "]");
			for (Value value : state) {
				values.add(v(value));
			}
			out.println("  EVAL " + p(point) + " state=" + values + " domain=" + v(domainReference) + " parameter="
					+ v(parameterValue) + " goal=" + d(goalValue));
		});
		for (double[] point : points) {
			out.println("  VALUE " + p(new Point(point)) + " = " + d(function.evaluate(new Point(point))));
		}
	}

	// --- services ---------------------------------------------------------------------------------------------------

	private static void bootstrap() throws Exception {
		Path bundledDb = Path.of(System.getProperty("qtrocket.repo"), "data", "motors", "initial_motors.db");
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			motors.addMotor(motor);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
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
}
