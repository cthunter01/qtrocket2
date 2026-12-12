package probe;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.PrintStream;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.security.Provider;
import java.security.SecureRandomSpi;
import java.security.Security;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.Random;
import java.util.Set;
import java.util.UUID;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Key;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.aerodynamics.AerodynamicForces;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.logging.Warning;
import info.openrocket.core.models.gravity.GravityModelType;
import info.openrocket.core.models.wind.WindModelType;
import info.openrocket.core.motor.Manufacturer;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.BasicEventSimulationEngine;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.FlightEvent;
import info.openrocket.core.simulation.SimulationConditions;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.SimulationStatus;
import info.openrocket.core.simulation.SimulationStepperMethod;
import info.openrocket.core.simulation.exception.SimulationException;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.simulation.extension.SimulationExtensionProvider;
import info.openrocket.core.simulation.extension.example.AirStart;
import info.openrocket.core.simulation.extension.example.CSVSave;
import info.openrocket.core.simulation.extension.example.RollControl;
import info.openrocket.core.simulation.extension.example.StopSimulation;
import info.openrocket.core.simulation.listeners.AbstractSimulationListener;
import info.openrocket.core.simulation.listeners.SimulationListener;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.GeodeticComputationStrategy;
import info.openrocket.core.util.TestRockets;

/**
 * The flights of OpenRocket's example simulation extensions that QtRocket's extension_flight_tests.cpp compares its own
 * with (Milestone 7 run 2, part S2; decision O-M7-11): the rebuilt probe of tier 9a, whose ExtPins2.java and
 * ExtPins3.java (and the script gen_flight_pins.py that turned their output into ExtensionFlightPins.h) were lost,
 * written again from their predecessor ExtPins.java (the M1 tier-9 scout's) and from QtRocket's mirror of them,
 * tests/core/simulation/extension/example/ExtensionFlightSupport.cpp, which builds, runs and prints every scenario as
 * they did. Prints, in this order:
 * <ul>
 * <li>the seventeen scenarios of tier 9a (RollControl and AirStart on the Iso-Haisu, the Estes Alpha III and the
 * Beta) at a time step of 0.01 s, then at 0.05 s: the lines of ExtensionFlightPins.h. That header is frozen (see its
 * comment): the lost probe gave the components of the test rockets random ids, so its numbers were one sample of
 * OpenRocket's runs, which differ in their last bits with the ids (the order in which hash maps are summed). This
 * probe fixes the ids (a seeded UUID sequence per scenario, as the golden harness's DeterministicUuids), so that it
 * prints the same every time, and its sample agrees with the frozen one within the rules of
 * extension_flight_tests.cpp, not byte for byte.</li>
 * <li>the scenarios of Milestone 7 on the first simulation of the example "A simple model rocket" at the stable
 * step (seed 0 fixed, no turbulence, 0.01 s): StopSimulation by time (3 s) and by step (100), and DampingMoment, each
 * with what the extension printed to the standard output ("output" lines); then the file CSVSave writes for that
 * flight ("CSVSAVE"): its counts, its header and event lines and some of its rows, and per column the number of NaN
 * values, the sum of the others and of their magnitudes, and the largest magnitude. gen_flight_pins.py turns these
 * into SimpleRocketExtensionFlightPins.h.</li>
 * </ul>
 * CSVSave creates its file in the current directory of the process; the probe runs CSVSave's own listener but hands
 * it an in-memory stream in place of the file (its private field output, set by reflection, and the header written
 * as its startSimulation() writes it), so that nothing is written to the current directory.
 */
public final class ExtensionFlightsProbe {

	private static final String EXAMPLE = "data/examples/A simple model rocket.ork";
	private static final String EXAMPLE_FIN_SET = "Trapezoidal fin set";
	private static final String EXTENSION_PREFIX = "info.openrocket.core.simulation.extension.example.";

	/** The scenarios of tier 9a, in the order of ExtensionFlightPins.h. */
	private static final List<String> TIER_9A_SCENARIOS = List.of("haisu-plain", "haisu-roll", "haisu-roll-airstart",
			"haisu-airstart-250-20", "haisu-roll-custom", "haisu-roll-nojitter", "haisu-plain-nojitter",
			"haisu-roll-missing", "alpha-plain", "alpha-roll", "beta-plain-boostercant", "beta-roll-sustainer",
			"beta-plain-sustainercant", "beta-roll-booster", "haisu-airstart-tilted", "haisu-plain-windy",
			"haisu-roll-airstart-windy");

	/** The scenarios of Milestone 7, on the example, at 0.01 s only (the chaotic-flight rule). */
	private static final List<String> EXAMPLE_SCENARIOS = List.of("simple-stop-time", "simple-stop-step",
			"simple-damping");

	private static File repo;

	private ExtensionFlightsProbe() {
	}

	// ------------------------------------------------------------------------------------- deterministic ids

	/**
	 * Makes UUID.randomUUID() deterministic, as the golden harness's DeterministicUuids does: a SecureRandom provider
	 * inserted first, backed by a java.util.Random that reseed() restarts.
	 */
	static final class DeterministicUuids {
		private static final Object LOCK = new Object();
		private static Random random = new Random(0);

		static void install() {
			Provider provider = new Provider("QtRocketExtensionFlightsRandom", "1.0", "Deterministic ids") {
				private static final long serialVersionUID = 1L;
				{
					putService(new Service(this, "SecureRandom", "QtRocketExtensionFlightsRandom",
							Spi.class.getName(), null, null) {
						@Override
						public Object newInstance(Object constructorParameter) {
							return new Spi();
						}
					});
				}
			};
			if (Security.insertProviderAt(provider, 1) != 1) {
				throw new IllegalStateException("could not install the deterministic SecureRandom provider");
			}
			reseed("self-test");
			UUID first = UUID.randomUUID();
			reseed("self-test");
			if (!first.equals(UUID.randomUUID())) {
				throw new IllegalStateException("UUID.randomUUID() does not use the deterministic generator");
			}
		}

		static void reseed(String key) {
			long seed = 1125899906842597L;
			for (byte b : key.getBytes(StandardCharsets.UTF_8)) {
				seed = 31 * seed + b;
			}
			synchronized (LOCK) {
				random = new Random(seed);
			}
		}

		public static final class Spi extends SecureRandomSpi {
			private static final long serialVersionUID = 1L;

			@Override
			protected void engineSetSeed(byte[] seed) {
			}

			@Override
			protected void engineNextBytes(byte[] bytes) {
				synchronized (LOCK) {
					random.nextBytes(bytes);
				}
			}

			@Override
			protected byte[] engineGenerateSeed(int numBytes) {
				byte[] bytes = new byte[numBytes];
				engineNextBytes(bytes);
				return bytes;
			}
		}
	}

	// ------------------------------------------------------------------------------------------- scenarios

	/** One scenario: the rocket, its flight configuration, the extensions and how the flight is run. */
	static final class Scenario {
		String id;
		Rocket rocket;
		FlightConfigurationId fcid;
		double rodLength = 1.0;
		/** The fin set whose cant the probe watches, in the caller's rocket and in the simulated one. */
		String watchedFinSet;
		final List<SimulationExtension> extensions = new ArrayList<>();
		/** Whether the flight is run as the golden harness runs one, without the pitch/yaw jitter. */
		boolean jitterRemoved;
		/** The start time of the scenario's RollControl. */
		double startTime = 0.5;
		double rodAngle;
		double rodDirection;
		/** A steady wind, a launch site of its own, WGS84 and RK6 (ExtPins3). */
		boolean windy;
		/** For a scenario of the example: the loaded design, whose first simulation is flown. */
		OpenRocketDocument document;
	}

	static SimulationExtension extension(String className) {
		String id = EXTENSION_PREFIX + className;
		Set<SimulationExtensionProvider> providers = Application.getInjector()
				.getInstance(new Key<Set<SimulationExtensionProvider>>() {
				});
		SimulationExtension made = null;
		for (SimulationExtensionProvider provider : providers) {
			if (provider.getIds().contains(id)) {
				made = provider.getInstance(id);
			}
		}
		if (made == null) {
			throw new IllegalStateException("no provider of " + id);
		}
		return made;
	}

	static RollControl rollControl() {
		return (RollControl) extension("RollControl");
	}

	static AirStart airStart(double altitude, double velocity) {
		AirStart airStart = (AirStart) extension("AirStart");
		airStart.setLaunchAltitude(altitude);
		airStart.setLaunchVelocity(velocity);
		return airStart;
	}

	static FinSet finSetNamed(Rocket rocket, String name) {
		for (RocketComponent c : rocket) {
			if (c instanceof FinSet f && c.getName().equals(name)) {
				return f;
			}
		}
		throw new IllegalStateException("no fin set " + name);
	}

	static Motor motorM1350() {
		return new ThrustCurveMotor.Builder().setManufacturer(Manufacturer.getManufacturer("AeroTech"))
				.setDesignation("M1350").setDescription("Desc").setCaseInfo("SU 75/512").setMotorType(Motor.Type.SINGLE)
				.setStandardDelays(new double[] {}).setDiameter(0.075).setLength(0.622)
				.setTimePoints(new double[] { 0, 1, 2 }).setThrustPoints(new double[] { 0, 1357, 0 })
				.setCGPoints(new CoordinateIF[] { new Coordinate(0.311, 0, 0, 4.808),
						new Coordinate(0.311, 0, 0, 3.389), new Coordinate(0.311, 0, 0, 1.970) })
				.setDigest("digest M1350 test").build();
	}

	/** The Iso-Haisu with an M1350 in its inner tube and its main fins canted by 0.02 rad. */
	static Scenario haisu(String id) {
		Rocket rocket = TestRockets.makeIsoHaisu();
		InnerTube inner = null;
		for (RocketComponent c : rocket) {
			if (c instanceof InnerTube t) {
				inner = t;
			}
			if (c instanceof FinSet f && !f.getName().equals("CONTROL")) {
				f.setCantAngle(0.02);
			}
		}
		FlightConfigurationId fcid = new FlightConfigurationId("11111111-2222-3333-4444-555555555555");
		rocket.createFlightConfiguration(fcid);
		inner.setMotorMount(true);
		MotorConfiguration mc = new MotorConfiguration(inner, fcid);
		mc.setMotor(motorM1350());
		inner.setMotorConfig(mc, fcid);
		rocket.setSelectedConfiguration(fcid);
		rocket.enableEvents();
		Scenario s = new Scenario();
		s.id = id;
		s.rocket = rocket;
		s.fcid = fcid;
		s.rodLength = 2.5;
		s.watchedFinSet = "CONTROL";
		return s;
	}

	/** The Estes Alpha III in TEST_FCID_2 (a C6 with an ejection delay of 3 s), its fins canted by 0.02 rad. */
	static Scenario alpha(String id) {
		Rocket rocket = TestRockets.makeEstesAlphaIII();
		finSetNamed(rocket, "3 Fin Set").setCantAngle(0.02);
		rocket.setSelectedConfiguration(TestRockets.TEST_FCID_2);
		Scenario s = new Scenario();
		s.id = id;
		s.rocket = rocket;
		s.fcid = TestRockets.TEST_FCID_2;
		s.rodLength = 1.0;
		s.watchedFinSet = "3 Fin Set";
		return s;
	}

	/** The two-stage Beta in TEST_FCID_1 with the fins of the booster or of the sustainer canted by 0.02 rad. */
	static Scenario beta(String id, boolean boosterFinsCanted, String watched) {
		Rocket rocket = TestRockets.makeBeta();
		finSetNamed(rocket, boosterFinsCanted ? "Booster Fins" : "3 Fin Set").setCantAngle(0.02);
		Scenario s = new Scenario();
		s.id = id;
		s.rocket = rocket;
		s.fcid = TestRockets.TEST_FCID_1;
		s.rodLength = 1.0;
		s.watchedFinSet = watched;
		return s;
	}

	static Scenario haisuScenario(String id) {
		Scenario s = haisu(id);
		if (id.equals("haisu-roll") || id.equals("haisu-roll-nojitter") || id.equals("haisu-roll-airstart")) {
			s.extensions.add(rollControl());
		}
		if (id.equals("haisu-roll-airstart")) {
			s.extensions.add(extension("AirStart"));
		}
		if (id.equals("haisu-airstart-250-20")) {
			s.extensions.add(airStart(250.0, 20.0));
		}
		if (id.equals("haisu-roll-custom")) {
			RollControl roll = rollControl();
			roll.setStartTime(0.25);
			roll.setSetPoint(1.0);
			roll.setFinRate(0.5);
			roll.setMaxFinAngle(0.05);
			roll.setKP(0.01);
			roll.setKI(0.1);
			s.extensions.add(roll);
			s.startTime = 0.25;
		}
		if (id.equals("haisu-roll-missing")) {
			RollControl roll = rollControl();
			roll.setControlFinName("NOPE");
			s.extensions.add(roll);
		}
		s.jitterRemoved = id.endsWith("-nojitter");
		return s;
	}

	/** The scenarios of ExtPins3: a tilted rod with an AirStart, and a steady wind with RK6, WGS84 and a site. */
	static Scenario reviewScenario(String id) {
		Scenario s = haisu(id);
		if (id.equals("haisu-airstart-tilted")) {
			s.rodAngle = 0.3;
			s.rodDirection = 1.0;
		} else {
			s.rodAngle = 0.1;
			s.rodDirection = 2.0;
			s.windy = true;
		}
		if (id.equals("haisu-roll-airstart-windy")) {
			s.extensions.add(rollControl());
		}
		if (!id.equals("haisu-plain-windy")) {
			s.extensions.add(airStart(250.0, 20.0));
		}
		return s;
	}

	static Scenario smallRocketScenario(String id) {
		switch (id) {
		case "alpha-plain":
			return alpha(id);
		case "alpha-roll": {
			Scenario s = alpha(id);
			RollControl roll = rollControl();
			roll.setControlFinName("3 Fin Set");
			s.extensions.add(roll);
			return s;
		}
		case "beta-plain-boostercant":
			return beta(id, true, "3 Fin Set");
		case "beta-roll-sustainer": {
			Scenario s = beta(id, true, "3 Fin Set");
			RollControl roll = rollControl();
			roll.setControlFinName("3 Fin Set");
			s.extensions.add(roll);
			return s;
		}
		case "beta-plain-sustainercant":
			return beta(id, false, "Booster Fins");
		case "beta-roll-booster": {
			Scenario s = beta(id, false, "Booster Fins");
			RollControl roll = rollControl();
			roll.setControlFinName("Booster Fins");
			s.extensions.add(roll);
			return s;
		}
		default:
			throw new IllegalStateException("no scenario " + id);
		}
	}

	/** The example "A simple model rocket" as a file of the repository, loaded as OpenRocket loads it. */
	static OpenRocketDocument loadExample() throws Exception {
		return new GeneralRocketLoader(new File(repo, EXAMPLE)).load();
	}

	/** The scenarios of Milestone 7 on the first simulation of the example. */
	static Scenario exampleScenario(String id) throws Exception {
		Scenario s = new Scenario();
		s.id = id;
		s.document = loadExample();
		s.rocket = s.document.getRocket();
		s.watchedFinSet = EXAMPLE_FIN_SET;
		switch (id) {
		case "simple-stop-time": {
			StopSimulation stop = (StopSimulation) extension("StopSimulation");
			stop.setStopTime(3);
			s.extensions.add(stop);
			break;
		}
		case "simple-stop-step": {
			StopSimulation stop = (StopSimulation) extension("StopSimulation");
			stop.setStopStep(100);
			stop.setStopTime(1000);
			s.extensions.add(stop);
			break;
		}
		case "simple-damping":
			s.extensions.add(extension("DampingMoment"));
			break;
		default:
			throw new IllegalStateException("no scenario " + id);
		}
		return s;
	}

	static Scenario makeScenario(String id) throws Exception {
		if (id.equals("haisu-airstart-tilted") || id.equals("haisu-plain-windy")
				|| id.equals("haisu-roll-airstart-windy")) {
			return reviewScenario(id);
		}
		if (id.startsWith("haisu-")) {
			return haisuScenario(id);
		}
		if (id.startsWith("simple-")) {
			return exampleScenario(id);
		}
		return smallRocketScenario(id);
	}

	// ---------------------------------------------------------------------------------------------- the run

	static void setWindyOptions(SimulationOptions o) {
		o.getAverageWindModel().setAverage(3.0);
		o.getAverageWindModel().setStandardDeviation(0.0);
		o.getAverageWindModel().setDirection(0.7);
		o.setLaunchAltitude(350);
		o.setLaunchLatitude(28.61);
		o.setLaunchLongitude(-80.6);
		o.setGeodeticComputation(GeodeticComputationStrategy.WGS84);
		o.setISAAtmosphere(false);
		o.setLaunchTemperature(293.15);
		o.setLaunchPressure(97000);
		o.setSimulationStepperMethodChoice(SimulationStepperMethod.RK6);
	}

	static void setProbeOptions(SimulationOptions o, Scenario s, double timeStep) {
		o.setLaunchRodLength(s.rodLength);
		o.setLaunchIntoWind(false);
		o.setLaunchRodAngle(s.rodAngle);
		o.setLaunchRodDirection(s.rodDirection);
		o.setWindModelType(WindModelType.AVERAGE);
		o.getAverageWindModel().setAverage(0);
		o.getAverageWindModel().setStandardDeviation(0);
		o.getAverageWindModel().setDirection(0);
		o.setLaunchAltitude(0);
		o.setLaunchLatitude(45);
		o.setLaunchLongitude(0);
		o.setGeodeticComputation(GeodeticComputationStrategy.FLAT);
		o.setISAAtmosphere(true);
		o.setTimeStep(timeStep);
		o.setMaxSimulationTime(1200);
		o.setRandomSeed(0);
		o.setRandomSeedFixed(true);
		o.setGravityModelType(GravityModelType.WGS);
		o.setSimulationStepperMethodChoice(SimulationStepperMethod.RK4);
		if (s.windy) {
			setWindyOptions(o);
		}
	}

	/** The options of the example at the stable step, as flyStableSimpleRocket() (StableExtensionFlight.h) sets them. */
	static void setStableExampleOptions(SimulationOptions o, double timeStep) {
		o.setRandomSeedFixed(true);
		o.setRandomSeed(0);
		o.getAverageWindModel().setStandardDeviation(0);
		o.setTimeStep(timeStep);
	}

	/** The cant of the (last) fin set named {@code name} in the caller's rocket, or NaN. */
	static double cantOf(Rocket rocket, String name) {
		double cant = Double.NaN;
		for (RocketComponent c : rocket.getSelectedConfiguration().getAllComponents()) {
			if (c instanceof FinSet f && c.getName().equals(name)) {
				cant = f.getCantAngle();
			}
		}
		return cant;
	}

	/** What the spy and its clones share. */
	static final class SpyHolder {
		FinSet finset;
		int steps;
		double cantStart = Double.NaN;
		double cantLast = Double.NaN;
		double cantMaxAbs = 0;
		double cantEnd = Double.NaN;
		int ends;
	}

	/** Watches the cant of the fin set of a name in the simulated rocket, after the extensions' listeners. */
	static final class Spy extends AbstractSimulationListener {
		private final SpyHolder holder;
		private final String name;

		Spy(SpyHolder holder, String name) {
			this.holder = holder;
			this.name = name;
		}

		@Override
		public void startSimulation(SimulationStatus status) {
			for (RocketComponent c : status.getConfiguration().getActiveComponents()) {
				if (c instanceof FinSet f && c.getName().equals(name)) {
					holder.finset = f;
					break;
				}
			}
			if (holder.finset != null) {
				holder.cantStart = holder.finset.getCantAngle();
			}
		}

		@Override
		public void postStep(SimulationStatus status) {
			if (holder.finset == null) {
				return;
			}
			holder.steps++;
			holder.cantLast = holder.finset.getCantAngle();
			holder.cantMaxAbs = Math.max(holder.cantMaxAbs, Math.abs(holder.cantLast));
		}

		@Override
		public void endSimulation(SimulationStatus status, SimulationException exception) {
			holder.ends++;
			if (holder.finset != null) {
				holder.cantEnd = holder.finset.getCantAngle();
			}
		}
	}

	/** What a run gives. */
	static final class RunResult {
		String result = "ok";
		FlightData data;
		Long jitterReplacements;
	}

	static RunResult simulateDirectly(Simulation sim, SimulationListener... listeners) {
		RunResult run = new RunResult();
		try {
			sim.simulate(listeners);
		} catch (SimulationException e) {
			run.result = "error:" + e.getMessage();
		}
		run.data = sim.getSimulatedData();
		return run;
	}

	/** As the golden harness runs a simulation (SimulationDumper.dump()): without the pitch/yaw jitter. */
	static RunResult simulateWithoutJitter(Simulation sim, SimulationListener... listeners) {
		RunResult run = new RunResult();
		SimulationConditions conditions = sim.getOptions().toSimulationConditions();
		conditions.setSimulation(sim);
		JitterRemoval jitterRemoval = new JitterRemoval();
		conditions.getSimulationListenerList().add(jitterRemoval.forcesListener());
		BasicEventSimulationEngine engine = new BasicEventSimulationEngine();
		try {
			for (SimulationExtension extension : sim.getSimulationExtensions()) {
				extension.initialize(conditions);
			}
			conditions.getSimulationListenerList().addAll(Arrays.asList(listeners));
			conditions.getSimulationListenerList().add(jitterRemoval.conditionsListener());
			engine.simulate(conditions);
		} catch (SimulationException e) {
			run.result = "error:" + e.getMessage();
		}
		jitterRemoval.checkNoFailure();
		run.data = engine.getFlightData();
		run.jitterReplacements = jitterRemoval.replacements();
		return run;
	}

	/** The text of a symbol: every character outside printable ASCII as a backslash, 'u' and four hex digits. */
	static String escape(String text) {
		StringBuilder result = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c >= 0x20 && c < 0x7F) {
				result.append(c);
			} else {
				result.append(String.format("\\u%04X", (int) c));
			}
		}
		return result.toString();
	}

	static String columnLine(FlightDataBranch branch, FlightDataType type, String label) {
		List<Double> values = branch.get(type);
		if (values == null) {
			return "    column " + label + " absent";
		}
		int nan = 0;
		int first = -1;
		for (int i = 0; i < values.size(); i++) {
			if (values.get(i).isNaN()) {
				nan++;
			} else if (first < 0) {
				first = i;
			}
		}
		StringBuilder line = new StringBuilder("    column " + label + " min=" + branch.getMinimum(type) + " max="
				+ branch.getMaximum(type) + " last=" + values.get(values.size() - 1) + " nan=" + nan + " first="
				+ first);
		for (int k : new int[] { 150, 300, 600 }) {
			line.append(" at" + k + "=" + (values.size() > k ? String.valueOf((double) values.get(k)) : "none"));
		}
		line.append(" symbol=" + escape(type.getSymbol()));
		return line.toString();
	}

	static String finCantRowsLine(List<Double> time, List<Double> cant, double startTime) {
		int late = 0;
		int early = 0;
		for (int i = 0; i < cant.size(); i++) {
			boolean nan = cant.get(i).isNaN();
			if (nan && time.get(i) >= startTime) {
				late++;
			}
			if (!nan && time.get(i) < startTime) {
				early++;
			}
		}
		return "    finCantRows nanAtOrAfterStart=" + late + " valueBeforeStart=" + early;
	}

	static void addBranchLines(List<String> lines, FlightData data, int b, double startTime) {
		FlightDataBranch br = data.getBranch(b);
		lines.add("  branch " + b + " rows=" + br.getLength() + " types=" + br.getTypes().length
				+ " optimumAltitude=" + br.getOptimumAltitude() + " timeToOptimumAltitude="
				+ br.getTimeToOptimumAltitude() + " name=" + br.getName());
		for (FlightEvent e : br.getEvents()) {
			lines.add("    event " + e.getType().name() + " t=" + e.getTime());
		}
		if (br.getLength() == 0) {
			return;
		}
		lines.add(columnLine(br, FlightDataType.TYPE_TIME, "time"));
		lines.add(columnLine(br, FlightDataType.TYPE_ALTITUDE, "altitude"));
		lines.add(columnLine(br, FlightDataType.TYPE_VELOCITY_TOTAL, "velocity"));
		lines.add(columnLine(br, FlightDataType.TYPE_ROLL_RATE, "rollRate"));
		for (FlightDataType t : br.getTypes()) {
			if (t.getName().equals("Control fin cant")) {
				lines.add(columnLine(br, t, "finCant"));
				lines.add(finCantRowsLine(br.get(FlightDataType.TYPE_TIME), br.get(t), startTime));
			}
		}
	}

	static void addDataLines(List<String> lines, FlightData data, double startTime) {
		lines.add("  summary maxAltitude=" + data.getMaxAltitude() + " maxVelocity=" + data.getMaxVelocity()
				+ " maxAcceleration=" + data.getMaxAcceleration() + " maxMach=" + data.getMaxMachNumber()
				+ " timeToApogee=" + data.getTimeToApogee() + " flightTime=" + data.getFlightTime()
				+ " groundHitVelocity=" + data.getGroundHitVelocity() + " launchRodVelocity="
				+ data.getLaunchRodVelocity() + " deploymentVelocity=" + data.getDeploymentVelocity()
				+ " optimumDelay=" + data.getOptimumDelay());
		for (Warning w : data.getWarningSet()) {
			lines.add("  warning " + w.getPriority().getExportLabel() + " " + w);
		}
		for (int b = 0; b < data.getBranchCount(); b++) {
			addBranchLines(lines, data, b, startTime);
		}
	}

	/** The lines {@code text} holds, without their line ends. */
	static List<String> linesOf(String text) {
		List<String> lines = new ArrayList<>();
		text.lines().forEach(lines::add);
		return lines;
	}

	/** Runs {@code s} with the time step {@code timeStep} and returns its lines, the "SCENARIO" line first. */
	static List<String> runScenario(Scenario s, double timeStep) {
		Simulation sim;
		Rocket rocket;
		if (s.document != null) {
			sim = s.document.getSimulation(0);
			rocket = s.document.getRocket();
			setStableExampleOptions(sim.getOptions(), timeStep);
		} else {
			rocket = s.rocket;
			OpenRocketDocument doc = OpenRocketDocumentFactory.createDocumentFromRocket(rocket);
			sim = new Simulation(doc, rocket);
			sim.setFlightConfigurationId(s.fcid);
			setProbeOptions(sim.getOptions(), s, timeStep);
		}
		sim.getSimulationExtensions().addAll(s.extensions);

		double cantBefore = cantOf(rocket, s.watchedFinSet);

		List<String> lines = new ArrayList<>();
		lines.add("SCENARIO " + s.id + " dt=" + timeStep);
		List<String> names = new ArrayList<>();
		for (SimulationExtension extension : sim.getSimulationExtensions()) {
			names.add(extension.getName());
		}
		lines.add("  extensions=" + String.join("|", names));

		SpyHolder holder = new SpyHolder();
		Spy spy = new Spy(holder, s.watchedFinSet);
		PrintStream saved = System.out;
		ByteArrayOutputStream printed = new ByteArrayOutputStream();
		RunResult run;
		System.setOut(new PrintStream(printed, true, StandardCharsets.UTF_8));
		try {
			run = s.jitterRemoved ? simulateWithoutJitter(sim, spy) : simulateDirectly(sim, spy);
		} finally {
			System.setOut(saved);
		}
		if (run.jitterReplacements != null) {
			lines.add("  jitterReplacements=" + run.jitterReplacements);
		}
		lines.add("  result=" + run.result);
		for (String line : linesOf(printed.toString(StandardCharsets.UTF_8))) {
			lines.add("  output " + line);
		}
		lines.add("  caller cantBefore=" + cantBefore + " cantAfter=" + cantOf(rocket, s.watchedFinSet));
		lines.add("  spy steps=" + holder.steps + " cantStart=" + holder.cantStart + " cantLast=" + holder.cantLast
				+ " cantMaxAbs=" + holder.cantMaxAbs + " cantEnd=" + holder.cantEnd + " ends=" + holder.ends);
		if (run.data == null) {
			lines.add("  nodata");
			return lines;
		}
		addDataLines(lines, run.data, s.startTime);
		return lines;
	}

	// ---------------------------------------------------------------------------------------------- CSVSave

	/**
	 * CSVSave's own listener with an in-memory stream in place of its file: startSimulation() hands the extension the
	 * stream and writes the header as CSVSave's startSimulation() does (its file is the one thing it is spared), and
	 * every other hook is the listener's.
	 */
	static final class InMemoryCsvSave extends AbstractSimulationListener {
		private final AbstractSimulationListener listener;
		private final CSVSave extension;
		private final ByteArrayOutputStream bytes;

		InMemoryCsvSave(CSVSave extension, ByteArrayOutputStream bytes) throws SimulationException {
			SimulationConditions scratch = new SimulationConditions();
			extension.initialize(scratch);
			this.listener = (AbstractSimulationListener) scratch.getSimulationListenerList().get(0);
			this.extension = extension;
			this.bytes = bytes;
		}

		@Override
		public void startSimulation(SimulationStatus status) {
			try {
				PrintStream stream = new PrintStream(bytes, true, StandardCharsets.UTF_8);
				Field output = CSVSave.class.getDeclaredField("output");
				output.setAccessible(true);
				output.set(extension, stream);
				Object[] types = Class.forName(CSVSave.class.getName() + "$Types").getEnumConstants();
				StringBuilder header = new StringBuilder("# " + types[0].toString());
				for (int i = 1; i < types.length; i++) {
					header.append("," + types[i].toString());
				}
				stream.println(header);
				stream.flush();
			} catch (ReflectiveOperationException e) {
				throw new IllegalStateException(e);
			}
		}

		@Override
		public boolean handleFlightEvent(SimulationStatus status, FlightEvent event) throws SimulationException {
			return listener.handleFlightEvent(status, event);
		}

		@Override
		public void postStep(SimulationStatus status) throws SimulationException {
			listener.postStep(status);
		}

		@Override
		public void endSimulation(SimulationStatus status, SimulationException exception) {
			listener.endSimulation(status, exception);
		}
	}

	/** Whether the line {@code index} of the file is one the probe prints in full. */
	static boolean printedInFull(List<String> lines, int index) {
		int last = lines.size() - 1;
		return lines.get(index).startsWith("#") || index <= 3 || index >= last - 2 || index % 50 == 0
				|| lines.get(index - 1).startsWith("# Event");
	}

	static void csvSave() throws Exception {
		OpenRocketDocument document = loadExample();
		Simulation sim = document.getSimulation(0);
		setStableExampleOptions(sim.getOptions(), 0.01);
		CSVSave extension = (CSVSave) extension("CSVSave");
		ByteArrayOutputStream bytes = new ByteArrayOutputStream();
		sim.simulate(new InMemoryCsvSave(extension, bytes));
		List<String> lines = linesOf(bytes.toString(StandardCharsets.UTF_8));
		int events = 0;
		int rows = 0;
		for (String line : lines) {
			if (line.startsWith("# Event ")) {
				events++;
			} else if (!line.startsWith("#")) {
				rows++;
			}
		}
		String[] names = lines.get(0).substring(2).split(",");
		System.out.println("CSVSAVE simple-csvsave dt=0.01 lines=" + lines.size() + " events=" + events + " rows="
				+ rows + " columns=" + names.length);
		for (int i = 0; i < lines.size(); i++) {
			if (printedInFull(lines, i)) {
				System.out.println("  line " + i + " " + lines.get(i));
			}
		}
		for (int c = 0; c < names.length; c++) {
			int nan = 0;
			double sum = 0;
			double magnitudes = 0;
			double largest = 0;
			for (String line : lines) {
				if (line.startsWith("#")) {
					continue;
				}
				double value = Double.parseDouble(line.split(",")[c]);
				if (Double.isNaN(value)) {
					nan++;
				} else {
					sum += value;
					magnitudes += Math.abs(value);
					largest = Math.max(largest, Math.abs(value));
				}
			}
			System.out.println("  sums " + names[c] + " nan=" + nan + " sum=" + sum + " magnitudes=" + magnitudes
					+ " largest=" + largest);
		}
	}

	// ------------------------------------------------------------------------------------------- the harness

	/** The golden harness's JitterRemoval (tools/openrocket-goldens), as the scenarios "-nojitter" use it. */
	static final class JitterRemoval {
		private static final String JITTER_CLASS = "info.openrocket.core.simulation.AbstractRKSimulationStepper";
		private static final String JITTER_METHOD = "calculateForces";
		private static final StackWalker WALKER = StackWalker.getInstance();

		static {
			try {
				Method[] methods = Class.forName(JITTER_CLASS).getDeclaredMethods();
				if (Arrays.stream(methods).noneMatch(m -> m.getName().equals(JITTER_METHOD))) {
					throw new IllegalStateException(JITTER_CLASS + "." + JITTER_METHOD + " not found");
				}
			} catch (ClassNotFoundException e) {
				throw new IllegalStateException(e);
			}
		}

		private static final class Holder {
			private FlightConditions conditions;
			private long replacements;
			private String failure;
		}

		private final Holder holder = new Holder();

		AbstractSimulationListener forcesListener() {
			return new ForcesListener(holder);
		}

		AbstractSimulationListener conditionsListener() {
			return new ConditionsListener(holder);
		}

		long replacements() {
			return holder.replacements;
		}

		void checkNoFailure() {
			if (holder.failure != null) {
				throw new IllegalStateException("jitter removal failure: " + holder.failure);
			}
		}

		private static boolean calledFromJitteringMethod() {
			return WALKER.walk(frames -> frames.anyMatch(
					f -> JITTER_METHOD.equals(f.getMethodName()) && JITTER_CLASS.equals(f.getClassName())));
		}

		private static final class ConditionsListener extends AbstractSimulationListener {
			private final Holder holder;

			ConditionsListener(Holder holder) {
				this.holder = holder;
			}

			@Override
			public boolean isSystemListener() {
				return true;
			}

			@Override
			public FlightConditions postFlightConditions(SimulationStatus status, FlightConditions flightConditions) {
				holder.conditions = flightConditions.clone();
				return null;
			}
		}

		private static final class ForcesListener extends AbstractSimulationListener {
			private final Holder holder;

			ForcesListener(Holder holder) {
				this.holder = holder;
			}

			@Override
			public boolean isSystemListener() {
				return true;
			}

			@Override
			public AerodynamicForces postAerodynamicCalculation(SimulationStatus status, AerodynamicForces forces) {
				if (!calledFromJitteringMethod()) {
					return null;
				}
				FlightConditions conditions = holder.conditions;
				if (conditions == null) {
					holder.failure = "no flight conditions captured before the aerodynamic calculation at t = "
							+ status.getSimulationTime() + " s";
					throw new IllegalStateException(holder.failure);
				}
				holder.conditions = null;
				holder.replacements++;
				return status.getSimulationConditions().getAerodynamicCalculator()
						.getAerodynamicForces(status.getConfiguration(), conditions, null);
			}
		}
	}

	// ------------------------------------------------------------------------------------------------- main

	static void printScenario(String id, double timeStep) throws Exception {
		DeterministicUuids.reseed(id + " " + timeStep);
		for (String line : runScenario(makeScenario(id), timeStep)) {
			System.out.println(line);
		}
	}

	public static void main(String[] args) throws Exception {
		DeterministicUuids.install();
		Locale.setDefault(Locale.US);
		repo = new File(System.getProperty("qtrocket.repo"));
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase
				.readDatabase(new File(repo, "data/motors/initial_motors.db"))) {
			motors.addMotor(motor);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(
				Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides), new PluginModule()));

		for (double timeStep : new double[] { 0.01, 0.05 }) {
			for (String id : TIER_9A_SCENARIOS) {
				printScenario(id, timeStep);
			}
		}
		for (String id : EXAMPLE_SCENARIOS) {
			printScenario(id, 0.01);
		}
		DeterministicUuids.reseed("simple-csvsave");
		csvSave();
		// The thread pools of the motor database and of the loader would keep the JVM alive.
		System.out.flush();
		System.exit(0);
	}
}
