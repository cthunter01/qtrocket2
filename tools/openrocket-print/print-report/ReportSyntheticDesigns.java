package printgoldens;

import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;
import java.util.function.Consumer;

import info.openrocket.core.database.motor.ThrustCurveMotorSet;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.EngineBlock;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.MotorMount;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.ParallelStage;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.ShockCord;
import info.openrocket.core.rocketcomponent.Streamer;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.FlightEvent;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.startup.Application;
import probe.DeterministicUuids;

/**
 * The family's synthetic designs (README.md, "The family print-report"): the cases OpenRocket's examples lack, those
 * of the seven fixes among them, built in OpenRocket's API. The generator saves each as an .ork file
 * (OpenRocketSaver's XML, with its simulations' data) and loads that file again, so that QtRocket's tests read the
 * same design from the same file.
 *
 * No flight is flown: a simulation's flight data is made by hand, a few rows of fixed values, and saved with the
 * simulation. Both programs compute the summary of a flight (the eight values of the report's flight table) from
 * the stored rows and events when they load it.
 */
final class ReportSyntheticDesigns {

	/** A synthetic design: its name (also its rocket's and its file's) and how it is built. */
	record Design(String name, String about, Consumer<OpenRocketDocument> builder) {
		/** A new document of the design, its UUIDs drawn from a sequence seeded by its name. */
		OpenRocketDocument build() {
			DeterministicUuids.reseed(name);
			OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
			doc.getRocket().setName(name);
			builder.accept(doc);
			return doc;
		}
	}

	private ReportSyntheticDesigns() {
	}

	/** The design report's designs, in the order of the family's cases. */
	static List<Design> reports() {
		List<Design> designs = new ArrayList<>();
		designs.add(new Design("report-no-data",
				"three configurations: one with flight data, one whose first simulation has none and whose second "
						+ "has, one without a simulation",
				ReportSyntheticDesigns::reportNoData));
		designs.add(new Design("report-inactive-stage",
				"two stages, the booster inactive in the selected configuration",
				ReportSyntheticDesigns::reportInactiveStage));
		designs.add(new Design("report-many-configurations",
				"twelve configurations with flight data: their tables run over several pages, and OpenRocket leaves a "
						+ "heading alone at a page's foot",
				ReportSyntheticDesigns::reportManyConfigurations));
		designs.add(new Design("report-no-motors",
				"a configuration without motors, selected (Mass (Empty)), beside one with a motor and flight data",
				ReportSyntheticDesigns::reportNoMotors));
		designs.add(new Design("report-empty", "one empty stage: no figure, 'Stability: 0 cal / NaN %'", doc -> {
		}));
		designs.add(new Design("report-slim", "3 m long and 24 mm wide: a figure 6 points high",
				ReportSyntheticDesigns::reportSlim));
		designs.add(new Design("report-wide",
				"fins of 1 m span on a rocket 0.3 m long: a figure taller than the page",
				ReportSyntheticDesigns::reportWide));
		designs.add(new Design("report-brackets",
				"configurations named 'Test [calm]', '[A8-3] windy' and '[A8-3] [calm]', and one with its default name",
				ReportSyntheticDesigns::reportBrackets));
		designs.add(new Design("report-parallel",
				"three parallel boosters around a sustainer, motors in both stages: the Total row",
				ReportSyntheticDesigns::reportParallel));
		designs.add(new Design("report-many-motors",
				"a configuration with a motor in each of 60 tubes, whose table is higher than a page of any paper but "
						+ "A3, between two of one motor",
				ReportSyntheticDesigns::reportManyMotors));
		return designs;
	}

	/** The parts detail's designs. */
	static List<Design> parts() {
		List<Design> designs = new ArrayList<>();
		designs.add(new Design("parts-every-kind",
				"every kind of component the parts detail has a row for, three levels deep, in a stage, a pod set and "
						+ "a booster, with names that wrap",
				ReportSyntheticDesigns::partsEveryKind));
		return designs;
	}

	// ---- the building blocks ----

	/** The motor of the bundled database with {@code designation} of Estes (the one with the smallest digest). */
	private static ThrustCurveMotor motor(String designation) {
		ThrustCurveMotorSetDatabase motors = Application.getInjector().getInstance(ThrustCurveMotorSetDatabase.class);
		List<ThrustCurveMotor> found = new ArrayList<>();
		for (ThrustCurveMotorSet set : motors.getMotorSets()) {
			for (ThrustCurveMotor candidate : set.getMotors()) {
				if (candidate.getManufacturer().getSimpleName().equals("Estes")
						&& candidate.getDesignation().equals(designation)) {
					found.add(candidate);
				}
			}
		}
		return found.stream().min(Comparator.comparing(ThrustCurveMotor::getDigest)).orElseThrow(
				() -> new IllegalStateException("No motor Estes " + designation + " in the motor database"));
	}

	/** A new flight configuration of {@code rocket}. */
	private static FlightConfigurationId configuration(Rocket rocket) {
		return rocket.createFlightConfiguration(null).getFlightConfigurationID();
	}

	/** Puts the motor {@code designation} with {@code delay} into {@code mount} for {@code fcid}. */
	private static void load(MotorMount mount, FlightConfigurationId fcid, String designation, double delay) {
		MotorConfiguration config = new MotorConfiguration(mount, fcid);
		config.setMotor(motor(designation));
		config.setEjectionDelay(delay);
		mount.setMotorConfig(config, fcid);
	}

	/**
	 * A flight made by hand: nine rows and the events a flight has, every value a multiple of {@code scale}'s short
	 * decimal fractions, so that what the file stores is what was set.
	 */
	private static FlightData flight(double scale) {
		FlightDataBranch branch = new FlightDataBranch("Sustainer", FlightDataType.TYPE_TIME,
				FlightDataType.TYPE_ALTITUDE, FlightDataType.TYPE_VELOCITY_TOTAL,
				FlightDataType.TYPE_ACCELERATION_TOTAL, FlightDataType.TYPE_MACH_NUMBER);
		double[][] rows = {
				// time, altitude, velocity, acceleration, Mach number
				{ 0.0, 0.0, 0.0, 0.0, 0.0 },
				{ 0.25, 1.5, 12.5, 60.0, 0.0375 },
				{ 0.5, 6.25, 25.0, 40.0, 0.075 },
				{ 1.0, 20.5, 31.25, -12.0, 0.09375 },
				{ 2.0, 45.0, 17.5, -10.5, 0.0525 },
				{ 3.5, 60.25, 2.5, -9.75, 0.0075 },
				{ 4.0, 60.5, 0.5, -9.75, 0.0015 },
				{ 6.0, 52.0, 4.25, 1.5, 0.01275 },
				{ 18.0, 0.0, 4.5, 0.0, 0.0135 },
		};
		for (double[] row : rows) {
			branch.addPoint();
			branch.setValue(FlightDataType.TYPE_TIME, row[0]);
			branch.setValue(FlightDataType.TYPE_ALTITUDE, row[1] * scale);
			branch.setValue(FlightDataType.TYPE_VELOCITY_TOTAL, row[2] * scale);
			branch.setValue(FlightDataType.TYPE_ACCELERATION_TOTAL, row[3] * scale);
			branch.setValue(FlightDataType.TYPE_MACH_NUMBER, row[4] * scale);
		}
		branch.addEvent(new FlightEvent(FlightEvent.Type.LAUNCH, 0.0));
		branch.addEvent(new FlightEvent(FlightEvent.Type.IGNITION, 0.0));
		branch.addEvent(new FlightEvent(FlightEvent.Type.LIFTOFF, 0.0));
		branch.addEvent(new FlightEvent(FlightEvent.Type.LAUNCHROD, 0.25));
		branch.addEvent(new FlightEvent(FlightEvent.Type.BURNOUT, 0.5));
		branch.addEvent(new FlightEvent(FlightEvent.Type.EJECTION_CHARGE, 3.5));
		branch.addEvent(new FlightEvent(FlightEvent.Type.RECOVERY_DEVICE_DEPLOYMENT, 3.5));
		branch.addEvent(new FlightEvent(FlightEvent.Type.APOGEE, 4.0));
		branch.addEvent(new FlightEvent(FlightEvent.Type.GROUND_HIT, 18.0));
		branch.addEvent(new FlightEvent(FlightEvent.Type.SIMULATION_END, 18.0));
		branch.setOptimumAltitude(60.75 * scale);
		branch.setTimeToOptimumAltitude(4.25);
		return new FlightData(branch);
	}

	/** Adds a simulation of {@code fcid} named {@code name} to {@code doc}, with {@code data} or (null) without. */
	private static void simulate(OpenRocketDocument doc, FlightConfigurationId fcid, String name, FlightData data) {
		Simulation simulation = new Simulation(doc, doc.getRocket(),
				data == null ? Simulation.Status.NOT_SIMULATED : Simulation.Status.EXTERNAL, name,
				new SimulationOptions(), new ArrayList<>(), data);
		simulation.setFlightConfigurationId(fcid);
		doc.addSimulation(simulation);
	}

	/** A nose cone, a body tube that is a motor mount and three fins in {@code stage}; returns the tube. */
	private static BodyTube simpleRocket(AxialStage stage, double length, double radius) {
		NoseCone nose = new NoseCone(Transition.Shape.OGIVE, 0.07, radius);
		nose.setName("Nose cone");
		stage.addChild(nose);
		BodyTube tube = new BodyTube(length, radius);
		tube.setName("Body tube");
		tube.setMotorMount(true);
		stage.addChild(tube);
		TrapezoidFinSet fins = new TrapezoidFinSet(3, 0.05, 0.03, 0.02, 0.04);
		fins.setName("Fins");
		tube.addChild(fins);
		return tube;
	}

	// ---- the design report's designs ----

	private static void reportNoData(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube tube = simpleRocket(rocket.getStage(0), 0.3, 0.0125);
		FlightConfigurationId withData = configuration(rocket);
		load(tube, withData, "A8", 3);
		FlightConfigurationId secondHasData = configuration(rocket);
		load(tube, secondHasData, "B6", 4);
		FlightConfigurationId noSimulation = configuration(rocket);
		load(tube, noSimulation, "C6", 5);
		rocket.setSelectedConfiguration(withData);
		simulate(doc, withData, "With data", flight(1.0));
		simulate(doc, secondHasData, "Never run", null);
		simulate(doc, secondHasData, "Run", flight(2.0));
	}

	private static void reportInactiveStage(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube sustainer = simpleRocket(rocket.getStage(0), 0.3, 0.0125);
		AxialStage booster = new AxialStage();
		booster.setName("Booster");
		rocket.addChild(booster);
		BodyTube boosterTube = new BodyTube(0.1, 0.0125);
		boosterTube.setName("Booster tube");
		boosterTube.setMotorMount(true);
		booster.addChild(boosterTube);
		TrapezoidFinSet boosterFins = new TrapezoidFinSet(3, 0.06, 0.04, 0.02, 0.05);
		boosterFins.setName("Booster fins");
		boosterTube.addChild(boosterFins);
		FlightConfigurationId fcid = configuration(rocket);
		load(sustainer, fcid, "A8", 5);
		load(boosterTube, fcid, "B6", 0);
		rocket.setSelectedConfiguration(fcid);
		rocket.getSelectedConfiguration()._setStageActive(booster.getStageNumber(), false);
		simulate(doc, fcid, "Both stages", flight(3.0));
	}

	private static void reportManyConfigurations(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube tube = simpleRocket(rocket.getStage(0), 0.3, 0.0125);
		String[] motors = { "A8", "A8", "B4", "B4", "B6", "B6", "C6", "C6", "C6", "B6", "A8", "C6" };
		double[] delays = { 3, 5, 2, 4, 4, 6, 3, 5, 7, 2, 0, 0 };
		FlightConfigurationId first = null;
		for (int i = 0; i < motors.length; i++) {
			FlightConfigurationId fcid = configuration(rocket);
			load(tube, fcid, motors[i], delays[i]);
			simulate(doc, fcid, "Simulation " + (i + 1), flight(1.0 + 0.25 * i));
			if (first == null) {
				first = fcid;
			}
		}
		rocket.setSelectedConfiguration(first);
	}

	private static void reportNoMotors(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube tube = simpleRocket(rocket.getStage(0), 0.3, 0.0125);
		FlightConfigurationId withMotor = configuration(rocket);
		load(tube, withMotor, "B6", 4);
		FlightConfigurationId without = configuration(rocket);
		rocket.setSelectedConfiguration(without);
		simulate(doc, withMotor, "With a motor", flight(1.5));
	}

	private static void reportSlim(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		AxialStage stage = rocket.getStage(0);
		NoseCone nose = new NoseCone(Transition.Shape.OGIVE, 0.1, 0.012);
		nose.setName("Nose cone");
		stage.addChild(nose);
		BodyTube tube = new BodyTube(2.9, 0.012);
		tube.setName("Body tube");
		tube.setMotorMount(true);
		stage.addChild(tube);
		FlightConfigurationId fcid = configuration(rocket);
		load(tube, fcid, "C6", 3);
		rocket.setSelectedConfiguration(fcid);
		simulate(doc, fcid, "Slim", flight(0.5));
	}

	private static void reportWide(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		AxialStage stage = rocket.getStage(0);
		NoseCone nose = new NoseCone(Transition.Shape.OGIVE, 0.1, 0.0125);
		nose.setName("Nose cone");
		stage.addChild(nose);
		BodyTube tube = new BodyTube(0.2, 0.0125);
		tube.setName("Body tube");
		tube.setMotorMount(true);
		stage.addChild(tube);
		TrapezoidFinSet fins = new TrapezoidFinSet(4, 0.1, 0.05, 0.0, 1.0);
		fins.setName("Wide fins");
		tube.addChild(fins);
		FlightConfigurationId fcid = configuration(rocket);
		load(tube, fcid, "C6", 3);
		rocket.setSelectedConfiguration(fcid);
		simulate(doc, fcid, "Wide", flight(0.25));
	}

	private static void reportBrackets(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube tube = simpleRocket(rocket.getStage(0), 0.3, 0.0125);
		FlightConfigurationId calm = configuration(rocket);
		load(tube, calm, "A8", 3);
		rocket.getFlightConfiguration(calm).setName("Test [calm]");
		FlightConfigurationId windy = configuration(rocket);
		load(tube, windy, "A8", 3);
		rocket.getFlightConfiguration(windy).setName("[A8-3] windy");
		FlightConfigurationId pairs = configuration(rocket);
		load(tube, pairs, "A8", 3);
		rocket.getFlightConfiguration(pairs).setName("[A8-3] [calm]");
		FlightConfigurationId plain = configuration(rocket);
		load(tube, plain, "B6", 4);
		rocket.setSelectedConfiguration(calm);
		simulate(doc, calm, "Calm", flight(1.0));
		simulate(doc, windy, "Windy", flight(0.75));
		simulate(doc, pairs, "Two pairs", flight(1.25));
		simulate(doc, plain, "Default name", flight(2.0));
	}

	private static void reportManyMotors(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		AxialStage stage = rocket.getStage(0);
		BodyTube first = simpleRocket(stage, 0.1, 0.0125);
		List<BodyTube> tubes = new ArrayList<>(List.of(first));
		while (tubes.size() < 60) {
			BodyTube tube = new BodyTube(0.08, 0.0125);
			tube.setName("Tube " + (tubes.size() + 1));
			tube.setMotorMount(true);
			stage.addChild(tube);
			tubes.add(tube);
		}
		FlightConfigurationId before = configuration(rocket);
		load(first, before, "A8", 3);
		FlightConfigurationId many = configuration(rocket);
		String[] motors = { "A8", "B4", "B6", "C6" };
		double[] delays = { 5, 4, 6, 3 };
		for (int i = 0; i < tubes.size(); i++) {
			load(tubes.get(i), many, motors[i % motors.length], delays[i % delays.length]);
		}
		FlightConfigurationId after = configuration(rocket);
		load(first, after, "B6", 2);
		rocket.setSelectedConfiguration(before);
		simulate(doc, before, "One motor", flight(1.0));
		simulate(doc, many, "Sixty motors", flight(4.0));
		simulate(doc, after, "One motor again", flight(1.5));
	}

	private static void reportParallel(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		BodyTube core = simpleRocket(rocket.getStage(0), 0.4, 0.0125);
		ParallelStage boosters = new ParallelStage();
		boosters.setName("Boosters");
		boosters.setInstanceCount(3);
		boosters.setRadiusOffset(0.0);
		core.addChild(boosters);
		NoseCone boosterNose = new NoseCone(Transition.Shape.CONICAL, 0.05, 0.0125);
		boosterNose.setName("Booster nose");
		boosters.addChild(boosterNose);
		BodyTube boosterTube = new BodyTube(0.15, 0.0125);
		boosterTube.setName("Booster tube");
		boosterTube.setMotorMount(true);
		boosters.addChild(boosterTube);
		FlightConfigurationId fcid = configuration(rocket);
		load(core, fcid, "C6", 5);
		load(boosterTube, fcid, "B6", 0);
		rocket.setSelectedConfiguration(fcid);
		simulate(doc, fcid, "Core and boosters", flight(4.0));
	}

	// ---- the parts detail's design ----

	private static void partsEveryKind(OpenRocketDocument doc) {
		Rocket rocket = doc.getRocket();
		AxialStage stage = rocket.getStage(0);

		NoseCone nose = new NoseCone(Transition.Shape.OGIVE, 0.1, 0.025);
		nose.setName("Nose cone with a name long enough to be wrapped in its cell");
		nose.setAftShoulderLength(0.02);
		nose.setAftShoulderRadius(0.024);
		stage.addChild(nose);
		MassComponent noseWeight = new MassComponent(0.02, 0.01, 0.015);
		noseWeight.setName("Nose weight");
		nose.addChild(noseWeight);

		BodyTube payload = new BodyTube(0.2, 0.025, 0.001);
		payload.setName("Payload bay");
		stage.addChild(payload);
		Parachute parachute = new Parachute();
		parachute.setName("Main parachute");
		payload.addChild(parachute);
		Streamer streamer = new Streamer();
		streamer.setName("Streamer");
		payload.addChild(streamer);
		ShockCord cord = new ShockCord();
		cord.setName("Shock cord");
		payload.addChild(cord);
		Bulkhead bulkhead = new Bulkhead();
		bulkhead.setName("Bulkhead");
		payload.addChild(bulkhead);
		TubeCoupler coupler = new TubeCoupler();
		coupler.setName("Coupler");
		payload.addChild(coupler);
		MassComponent altimeter = new MassComponent(0.03, 0.01, 0.012);
		altimeter.setName("Altimeter");
		coupler.addChild(altimeter);

		Transition transition = new Transition();
		transition.setName("Transition");
		transition.setForeRadiusAutomatic(false);
		transition.setForeRadius(0.025);
		transition.setAftRadiusAutomatic(false);
		transition.setAftRadius(0.02);
		transition.setLength(0.05);
		stage.addChild(transition);

		BodyTube body = new BodyTube(0.3, 0.02, 0.001);
		body.setName("Body tube");
		stage.addChild(body);
		TrapezoidFinSet trapezoid = new TrapezoidFinSet(3, 0.08, 0.04, 0.03, 0.05);
		trapezoid.setName("Trapezoidal fins");
		body.addChild(trapezoid);
		EllipticalFinSet elliptical = new EllipticalFinSet();
		elliptical.setName("Elliptical fins");
		body.addChild(elliptical);
		FreeformFinSet freeform = new FreeformFinSet();
		freeform.setName("Freeform fins");
		body.addChild(freeform);
		TubeFinSet tubeFins = new TubeFinSet();
		tubeFins.setName("Tube fins");
		body.addChild(tubeFins);
		LaunchLug lug = new LaunchLug();
		lug.setName("Launch lug");
		body.addChild(lug);
		RailButton button = new RailButton();
		button.setName("Rail button");
		body.addChild(button);
		InnerTube mount = new InnerTube();
		mount.setName("Motor mount with a long name, too long for one line of the name cell");
		mount.setOuterRadius(0.0095);
		mount.setInnerRadius(0.009);
		mount.setLength(0.08);
		mount.setMotorMount(true);
		body.addChild(mount);
		EngineBlock block = new EngineBlock();
		block.setName("Engine block");
		mount.addChild(block);
		MassComponent ballast = new MassComponent(0.01, 0.004, 0.005);
		ballast.setName("Ballast");
		mount.addChild(ballast);
		CenteringRing ring = new CenteringRing();
		ring.setName("Centering ring");
		body.addChild(ring);

		PodSet pods = new PodSet();
		pods.setName("Pods");
		pods.setInstanceCount(2);
		pods.setRadiusOffset(0.03);
		body.addChild(pods);
		BodyTube podBody = new BodyTube(0.1, 0.008, 0.0005);
		podBody.setName("Pod body");
		pods.addChild(podBody);
		TrapezoidFinSet podFins = new TrapezoidFinSet(2, 0.03, 0.02, 0.01, 0.02);
		podFins.setName("Pod fins");
		podBody.addChild(podFins);

		ParallelStage boosters = new ParallelStage();
		boosters.setName("Boosters");
		boosters.setInstanceCount(2);
		boosters.setRadiusOffset(0.0);
		body.addChild(boosters);
		NoseCone boosterNose = new NoseCone(Transition.Shape.CONICAL, 0.05, 0.012);
		boosterNose.setName("Booster nose");
		boosters.addChild(boosterNose);
		BodyTube boosterTube = new BodyTube(0.15, 0.012, 0.0005);
		boosterTube.setName("Booster tube");
		boosters.addChild(boosterTube);

		AxialStage lower = new AxialStage();
		lower.setName("Lower stage");
		rocket.addChild(lower);
		BodyTube lowerTube = new BodyTube(0.1, 0.02, 0.001);
		lowerTube.setName("Lower tube");
		lower.addChild(lowerTube);
		TrapezoidFinSet lowerFins = new TrapezoidFinSet(4, 0.06, 0.03, 0.02, 0.04);
		lowerFins.setName("Lower fins");
		lowerTube.addChild(lowerFins);
	}
}
