package interchange;

import java.util.ArrayList;
import java.util.List;

import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.material.Material;
import info.openrocket.core.models.wind.MultiLevelPinkNoiseWindModel;
import info.openrocket.core.models.wind.PinkNoiseWindModel;
import info.openrocket.core.models.wind.WindModel.AltitudeReference;
import info.openrocket.core.models.wind.WindModelType;
import info.openrocket.core.motor.IgnitionEvent;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.motor.MotorConfiguration;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.ClusterConfiguration;
import info.openrocket.core.rocketcomponent.DeploymentConfiguration;
import info.openrocket.core.rocketcomponent.DeploymentConfiguration.DeployEvent;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.EngineBlock;
import info.openrocket.core.rocketcomponent.ExternalComponent.Finish;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.ParallelStage;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.RecoveryDevice;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.ShockCord;
import info.openrocket.core.rocketcomponent.StageSeparationConfiguration;
import info.openrocket.core.rocketcomponent.StageSeparationConfiguration.SeparationEvent;
import info.openrocket.core.rocketcomponent.Streamer;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import info.openrocket.core.rocketcomponent.position.RadiusMethod;
import info.openrocket.core.simulation.DefaultSimulationOptionFactory;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.core.util.ORColor;

/**
 * The synthetic designs of the family rocksim-export (README.md, "The family rocksim-export"): what the 16 examples
 * do not export, built with OpenRocket's API, saved as .ork and exported as OpenRocket loads them back. Each design
 * is for one part of the export: the airframe (stages, nose cones, transitions and body tubes, with the fields every
 * part has), what is attached to it, the pods and parallel stages, and the simulations.
 */
final class RockSimSyntheticDesigns {

	/** A design: its input name, what it is for and its document. */
	record Design(String name, String description, OpenRocketDocument document) {
	}

	private RockSimSyntheticDesigns() {
	}

	/** The designs, each built after DeterministicUuids was reseeded from its name by the caller. */
	static List<String> names() {
		return List.of("synthetic-airframe", "synthetic-attachments", "synthetic-pods-and-boosters",
				"synthetic-simulations");
	}

	/** The design named {@code name} (one of {@link #names()}). */
	static Design build(String name) {
		return switch (name) {
			case "synthetic-airframe" -> new Design(name,
					"a rocket with a mass override of its own and four stages (the file holds three), the second with a"
							+ " mass and a CG override and the third with a CG override, none of which covers the"
							+ " subcomponents; nose cones of all six shapes (one filled, one with a shoulder, one flipped),"
							+ " transitions with both shoulders, a body tube as a motor mount with an overhang; parts"
							+ " with a mass override, a CG override and both, a line colour, a paint of alpha 128, a"
							+ " material with RockSim's prefix, every finish, and names with XML's special characters,"
							+ " quotes and non-ASCII letters (a name set empty is the component's own in OpenRocket)",
					airframe());
			case "synthetic-attachments" -> new Design(name,
					"one stage: a bulkhead, a mass component and a parachute in the nose cone; a freeform fin set, an"
							+ " inner tube and a centering ring on a transition; in a body tube a motor mount with an"
							+ " engine block and a ring, a cluster of three with an engine block and a tube coupler that"
							+ " holds a mass component, the tube couplers of"
							+ " RockSimDocumentDTOTest.makeTubeCouplerRocket() with their children, a ring, a bulkhead,"
							+ " an engine block, launch lugs of one and of two instances, a rail button, a parachute"
							+ " with a line material of RockSim's prefix, a streamer, a shock cord, mass components at"
							+ " each axial method and one that holds a parachute and an inner tube with a mass component,"
							+ " and trapezoidal (tab, cant), elliptical, freeform and tube fin sets;"
							+ " a second body tube whose mass override covers its subcomponents",
					attachments());
			case "synthetic-pods-and-boosters" -> new Design(name,
					"two axial stages: on the sustainer's tube the three pod sets of"
							+ " RockSimDocumentDTOTest.makePodsRocket(), the pod of two holding a tube with a fin set, a"
							+ " nose cone and a flipped one, and on that tube a pod set of two (a nested split); a pod"
							+ " with a mass override; two parallel boosters, each a nose cone and a tube with an"
							+ " inner-tube motor mount, a cluster of two and a launch lug at its default angle",
					podsAndBoosters());
			case "synthetic-simulations" -> new Design(name,
					"two axial stages and two parallel boosters, a motor mount in each (the sustainer's a cluster of"
							+ " two), a parachute and a streamer; five flight configurations of motors of the bundled"
							+ " database and seven simulations that were never run: average wind (one launched into the"
							+ " wind, one with a rod direction), a multi-level wind of two levels above sea level and one"
							+ " of 26 levels above ground at a launch altitude of 350 m, a motor that never ignites, no"
							+ " motors, launch values off their defaults, every separation and ignition rule of"
							+ " SimulationResultsDTO and every event type of SimulationEventDTO",
					simulations());
			default -> throw new IllegalArgumentException("no synthetic design " + name);
		};
	}

	/** The characters of the code points {@code codePoints} (non-ASCII text without escapes in the source). */
	static String chars(int... codePoints) {
		return new String(codePoints, 0, codePoints.length);
	}

	// ------------------------------------------------------------------------------------------ the parts

	private static AxialStage stage(Rocket rocket, String name) {
		AxialStage stage = new AxialStage();
		stage.setName(name);
		rocket.addChild(stage);
		return stage;
	}

	private static NoseCone nose(String name, Transition.Shape shape, double parameter, double length, double radius) {
		NoseCone nose = new NoseCone(shape, length, radius);
		if (shape.usesParameter()) {
			nose.setShapeParameter(parameter);
		}
		nose.setThickness(0.002);
		nose.setName(name);
		return nose;
	}

	private static Transition transition(String name, Transition.Shape shape, double parameter, double length,
			double foreRadius, double aftRadius) {
		Transition transition = new Transition();
		transition.setShapeType(shape);
		if (shape.usesParameter()) {
			transition.setShapeParameter(parameter);
		}
		transition.setForeRadiusAutomatic(false);
		transition.setForeRadius(foreRadius);
		transition.setAftRadiusAutomatic(false);
		transition.setAftRadius(aftRadius);
		transition.setLength(length);
		transition.setThickness(0.0015);
		transition.setName(name);
		return transition;
	}

	private static BodyTube tube(String name, double length, double radius, double thickness) {
		BodyTube tube = new BodyTube(length, radius, thickness);
		tube.setName(name);
		return tube;
	}

	private static InnerTube innerTube(String name, double length, double outerRadius, double thickness) {
		InnerTube tube = new InnerTube();
		tube.setLength(length);
		tube.setOuterRadius(outerRadius);
		tube.setThickness(thickness);
		tube.setName(name);
		return tube;
	}

	private static InnerTube motorMount(String name, double length, double outerRadius, double overhang) {
		InnerTube mount = innerTube(name, length, outerRadius, 0.0005);
		mount.setMotorMount(true);
		mount.setMotorOverhang(overhang);
		return mount;
	}

	private static void place(RocketComponent component, AxialMethod method, double offset) {
		component.setAxialMethod(method);
		component.setAxialOffset(offset);
	}

	/**
	 * The document of the finished tree {@code rocket}, with every stage active (the document enables the rocket's
	 * events, without which a flight configuration does not know a parallel stage).
	 */
	private static OpenRocketDocument documentOf(Rocket rocket) {
		OpenRocketDocument document = OpenRocketDocumentFactory.createDocumentFromRocket(rocket);
		rocket.getSelectedConfiguration().setAllStages();
		return document;
	}

	private static ClusterConfiguration clusterNamed(String name) {
		for (ClusterConfiguration cluster : ClusterConfiguration.CONFIGURATIONS) {
			if (cluster.getXMLName().equals(name)) {
				return cluster;
			}
		}
		throw new IllegalArgumentException("no cluster configuration " + name);
	}

	// ------------------------------------------------------------------------------------------ the airframe

	private static OpenRocketDocument airframe() {
		Rocket rocket = new Rocket();
		rocket.setName("Airframe: <four> stages & \"shapes\"");
		// The format has no place for an override of the rocket itself.
		rocket.setMassOverridden(true);
		rocket.setOverrideMass(1.1);

		// The first stage of the design, RockSim's Stage3: no override.
		AxialStage sustainer = stage(rocket, "Sustainer");
		NoseCone ogive = nose("Ogive nose, shoulder", Transition.Shape.OGIVE, 0, 0.12, 0.025);
		ogive.setShoulderLength(0.03);
		ogive.setShoulderRadius(0.0235);
		ogive.setShoulderThickness(0.002);
		ogive.setFinish(Finish.POLISHED);
		sustainer.addChild(ogive);
		BodyTube payload = tube("Payload tube, caf" + chars(0xe9), 0.2, 0.025, 0.001);
		payload.setFinish(Finish.SMOOTH);
		payload.setMassOverridden(true);
		payload.setOverrideMass(0.08);
		sustainer.addChild(payload);
		Transition conical = transition("Transition <fore & aft shoulders>", Transition.Shape.CONICAL, 0, 0.06, 0.025,
				0.033);
		conical.setForeShoulderLength(0.02);
		conical.setForeShoulderRadius(0.024);
		conical.setForeShoulderThickness(0.001);
		conical.setAftShoulderLength(0.025);
		conical.setAftShoulderRadius(0.032);
		conical.setAftShoulderThickness(0.0012);
		conical.setFinish(Finish.NORMAL);
		conical.setCGOverridden(true);
		conical.setOverrideCGX(0.03);
		sustainer.addChild(conical);
		BodyTube motorTube = tube("Motor tube 'mount'", 0.3, 0.033, 0.0015);
		motorTube.setMotorMount(true);
		motorTube.setMotorOverhang(0.003);
		motorTube.setFinish(Finish.UNFINISHED);
		motorTube.setMassOverridden(true);
		motorTube.setOverrideMass(0.12);
		motorTube.setCGOverridden(true);
		motorTube.setOverrideCGX(0.14);
		sustainer.addChild(motorTube);
		NoseCone parabolic = nose("Parabolic cone", Transition.Shape.PARABOLIC, 0.7, 0.07, 0.033);
		parabolic.setFinish(Finish.ROUGH);
		sustainer.addChild(parabolic);
		// OpenRocket gives a component whose name is set empty its kind's name: no component has an empty one.
		BodyTube unnamed = tube("", 0.1, 0.033, 0.001);
		unnamed.setFinish(Finish.ROUGHUNFINISHED);
		sustainer.addChild(unnamed);

		// RockSim's Stage2: a mass and a CG override.
		AxialStage second = stage(rocket, "Second");
		second.setMassOverridden(true);
		second.setOverrideMass(0.25);
		second.setCGOverridden(true);
		second.setOverrideCGX(0.11);
		NoseCone solid = nose("Solid cone " + chars(0x4e2d, 0x6587), Transition.Shape.CONICAL, 0, 0.08, 0.033);
		solid.setFilled(true);
		solid.setFinish(Finish.OPTIMUM);
		second.addChild(solid);
		BodyTube secondTube = tube("Second tube", 0.25, 0.033, 0.001);
		secondTube.setFinish(Finish.FINISHPOLISHED);
		secondTube.setColor(new ORColor(255, 128, 0, 64));
		second.addChild(secondTube);
		Transition power = transition("Power transition", Transition.Shape.POWER, 0.5, 0.07, 0.033, 0.04);
		power.setForeShoulderLength(0.015);
		power.setForeShoulderRadius(0.032);
		power.setForeShoulderThickness(0.001);
		power.setAftShoulderLength(0.02);
		power.setAftShoulderRadius(0.039);
		power.setAftShoulderThickness(0.001);
		power.setFinish(Finish.MIRROR);
		power.setAppearance(new Appearance(new ORColor(10, 200, 30, 128), 0.4));
		second.addChild(power);
		BodyTube secondAft = tube("Second aft tube", 0.15, 0.04, 0.002);
		secondAft.setMaterial(Material.newMaterial(Material.Type.BULK, "RS: Phenolic & paper", 950.0, true));
		second.addChild(secondAft);

		// RockSim's Stage1: a CG override.
		AxialStage third = stage(rocket, "Third");
		third.setCGOverridden(true);
		third.setOverrideCGX(0.07);
		NoseCone powerNose = nose("Power nose", Transition.Shape.POWER, 0.5, 0.1, 0.04);
		third.addChild(powerNose);
		BodyTube thirdTube = tube("Third tube", 0.2, 0.04, 0.002);
		thirdTube.setColor(new ORColor(20, 40, 60, 200));
		thirdTube.setAppearance(new Appearance(new ORColor(250, 240, 230), 0.1));
		third.addChild(thirdTube);
		NoseCone haack = nose("Haack cone", Transition.Shape.HAACK, 0.33, 0.09, 0.04);
		third.addChild(haack);
		Transition ogiveTransition = transition("Ogive transition", Transition.Shape.OGIVE, 0, 0.05, 0.04, 0.03);
		ogiveTransition.setForeShoulderLength(0.01);
		ogiveTransition.setForeShoulderRadius(0.038);
		ogiveTransition.setAftShoulderLength(0.012);
		ogiveTransition.setAftShoulderRadius(0.028);
		third.addChild(ogiveTransition);
		NoseCone tail = nose("Tail cone (flipped)", Transition.Shape.ELLIPSOID, 0, 0.05, 0.03);
		tail.setFlipped(true);
		tail.setShoulderLength(0.015);
		tail.setShoulderRadius(0.028);
		third.addChild(tail);

		// A fourth stage, which the file cannot hold.
		AxialStage fourth = stage(rocket, "Fourth");
		fourth.addChild(nose("Fourth nose", Transition.Shape.OGIVE, 0, 0.06, 0.03));
		fourth.addChild(tube("Fourth tube", 0.1, 0.03, 0.001));

		return documentOf(rocket);
	}

	// ------------------------------------------------------------------------------------------ the attachments

	private static OpenRocketDocument attachments() {
		Rocket rocket = new Rocket();
		rocket.setName("Attachments");
		AxialStage stage = stage(rocket, "Stage");

		NoseCone nose = nose("Nose", Transition.Shape.OGIVE, 0, 0.15, 0.03);
		stage.addChild(nose);
		Bulkhead noseBulkhead = new Bulkhead();
		nose.addChild(noseBulkhead);
		noseBulkhead.setLength(0.003);
		noseBulkhead.setOuterRadiusAutomatic(false);
		noseBulkhead.setOuterRadius(0.02);
		place(noseBulkhead, AxialMethod.TOP, 0.11);
		noseBulkhead.setName("Nose bulkhead");
		MassComponent noseWeight = new MassComponent(0.03, 0.01, 0.025);
		nose.addChild(noseWeight);
		place(noseWeight, AxialMethod.TOP, 0.06);
		noseWeight.setName("Nose weight");
		Parachute noseChute = new Parachute();
		nose.addChild(noseChute);
		noseChute.setDiameter(0.25);
		place(noseChute, AxialMethod.BOTTOM, -0.01);
		noseChute.setName("Nose parachute");

		Transition shroud = transition("Shroud", Transition.Shape.CONICAL, 0, 0.08, 0.03, 0.04);
		stage.addChild(shroud);
		FreeformFinSet shroudFins = new FreeformFinSet();
		shroudFins.setFinCount(3);
		shroud.addChild(shroudFins);
		shroudFins.setPoints(new CoordinateIF[] { new Coordinate(0, 0), new Coordinate(0.02, 0.03),
				new Coordinate(0.05, 0.03), new Coordinate(0.06, 0.0075) });
		shroudFins.setThickness(0.002);
		place(shroudFins, AxialMethod.TOP, 0.01);
		shroudFins.setName("Shroud fins");
		InnerTube shroudTube = innerTube("Shroud inner tube", 0.07, 0.012, 0.0005);
		shroud.addChild(shroudTube);
		place(shroudTube, AxialMethod.TOP, 0.005);
		CenteringRing shroudRing = new CenteringRing();
		shroud.addChild(shroudRing);
		shroudRing.setLength(0.004);
		shroudRing.setOuterRadiusAutomatic(false);
		shroudRing.setOuterRadius(0.029);
		shroudRing.setInnerRadiusAutomatic(false);
		shroudRing.setInnerRadius(0.012);
		place(shroudRing, AxialMethod.TOP, 0.002);
		shroudRing.setName("Shroud ring");

		BodyTube body = tube("Airframe", 0.6, 0.04, 0.001);
		stage.addChild(body);
		attachMounts(body);
		attachCouplers(body);
		attachRingsAndLugs(body);
		attachRecoveryAndMasses(body);
		attachFins(body);

		// A mass override that covers the subcomponents: RockSim has no such override.
		BodyTube covered = tube("Tube with a covering mass override", 0.2, 0.04, 0.001);
		stage.addChild(covered);
		covered.setMassOverridden(true);
		covered.setOverrideMass(0.15);
		covered.setSubcomponentsOverriddenMass(true);
		Bulkhead coveredBulkhead = new Bulkhead();
		covered.addChild(coveredBulkhead);
		coveredBulkhead.setLength(0.005);
		place(coveredBulkhead, AxialMethod.TOP, 0.05);
		coveredBulkhead.setName("Covered bulkhead");
		MassComponent coveredMass = new MassComponent(0.04, 0.015, 0.06);
		covered.addChild(coveredMass);
		place(coveredMass, AxialMethod.TOP, 0.1);
		coveredMass.setName("Covered mass");

		return documentOf(rocket);
	}

	/** A motor mount with an engine block and a ring, and a cluster of three with an engine block and a coupler. */
	private static void attachMounts(BodyTube body) {
		InnerTube mount = motorMount("Motor mount", 0.15, 0.0125, 0.004);
		body.addChild(mount);
		place(mount, AxialMethod.BOTTOM, 0);
		EngineBlock mountBlock = new EngineBlock();
		mount.addChild(mountBlock);
		mountBlock.setLength(0.005);
		place(mountBlock, AxialMethod.TOP, 0.01);
		mountBlock.setName("Mount block");
		CenteringRing mountRing = new CenteringRing();
		mount.addChild(mountRing);
		mountRing.setLength(0.003);
		place(mountRing, AxialMethod.BOTTOM, -0.02);
		mountRing.setName("Ring in the mount");

		InnerTube cluster = motorMount("Cluster", 0.1, 0.0065, 0.002);
		body.addChild(cluster);
		cluster.setClusterConfiguration(clusterNamed("3-ring"));
		cluster.setClusterRotation(Math.PI / 6);
		place(cluster, AxialMethod.TOP, 0.25);
		EngineBlock clusterBlock = new EngineBlock();
		cluster.addChild(clusterBlock);
		clusterBlock.setLength(0.004);
		place(clusterBlock, AxialMethod.TOP, 0.005);
		clusterBlock.setName("Cluster block");
		TubeCoupler clusterCoupler = new TubeCoupler();
		cluster.addChild(clusterCoupler);
		clusterCoupler.setLength(0.04);
		place(clusterCoupler, AxialMethod.TOP, 0.03);
		clusterCoupler.setName("Cluster coupler");
		// The export moves it out of the coupler, to a place from the front of the cluster's tube.
		MassComponent couplerMass = new MassComponent(0.01, 0.004, 0.003);
		clusterCoupler.addChild(couplerMass);
		place(couplerMass, AxialMethod.TOP, 0.01);
		couplerMass.setName("Mass in the cluster coupler");
	}

	/** The tube couplers of RockSimDocumentDTOTest.makeTubeCouplerRocket(), with its names. */
	private static void attachCouplers(BodyTube body) {
		TubeCoupler coupler = new TubeCoupler();
		coupler.setName("Tube coupler 1");
		body.addChild(coupler);
		coupler.setLength(0.12);
		place(coupler, AxialMethod.TOP, 0.03);
		TubeCoupler coupler3 = new TubeCoupler();
		coupler3.setName("Tube Coupler 3");
		body.addChild(coupler3);
		place(coupler3, AxialMethod.MIDDLE, 0.02);

		InnerTube innerTube = new InnerTube();
		innerTube.setName("Inner Tube");
		coupler.addChild(innerTube);
		place(innerTube, AxialMethod.TOP, 0.01);
		TubeCoupler coupler2 = new TubeCoupler();
		coupler2.setName("Tube Coupler 2");
		coupler.addChild(coupler2);
		place(coupler2, AxialMethod.BOTTOM, -0.005);
		CenteringRing centeringRing = new CenteringRing();
		centeringRing.setName("Centering Ring");
		coupler.addChild(centeringRing);
		place(centeringRing, AxialMethod.MIDDLE, 0);
		Bulkhead bulkhead = new Bulkhead();
		bulkhead.setName("Bulkhead");
		coupler.addChild(bulkhead);
		EngineBlock engineBlock = new EngineBlock();
		engineBlock.setName("Engine Block");
		coupler.addChild(engineBlock);
		place(engineBlock, AxialMethod.BOTTOM, 0);
		Parachute parachute = new Parachute();
		parachute.setName("Parachute 1");
		coupler.addChild(parachute);
		Streamer streamer = new Streamer();
		streamer.setName("Streamer");
		coupler.addChild(streamer);
		place(streamer, AxialMethod.TOP, 0.04);
		ShockCord shockCord = new ShockCord();
		shockCord.setName("Shock Cord");
		coupler.addChild(shockCord);
		place(shockCord, AxialMethod.BOTTOM, -0.01);
		MassComponent massComponent = new MassComponent();
		massComponent.setName("Mass Component");
		coupler.addChild(massComponent);
		place(massComponent, AxialMethod.MIDDLE, 0.01);

		Parachute parachute2 = new Parachute();
		parachute2.setName("Parachute 2");
		coupler3.addChild(parachute2);
	}

	/** A centering ring, a bulkhead, an engine block, launch lugs of one and of two instances and a rail button. */
	private static void attachRingsAndLugs(BodyTube body) {
		CenteringRing ring = new CenteringRing();
		body.addChild(ring);
		ring.setLength(0.006);
		ring.setInnerRadiusAutomatic(false);
		ring.setInnerRadius(0.0125);
		place(ring, AxialMethod.BOTTOM, -0.14);
		ring.setName("Fore ring");
		ring.setMaterial(Material.newMaterial(Material.Type.BULK, "RS: Aircraft plywood (\"birch\")", 725.0, true));
		Bulkhead bulkhead = new Bulkhead();
		body.addChild(bulkhead);
		bulkhead.setLength(0.004);
		place(bulkhead, AxialMethod.TOP, 0.02);
		bulkhead.setName("Airframe bulkhead");
		EngineBlock block = new EngineBlock();
		body.addChild(block);
		block.setLength(0.006);
		block.setThickness(0.004);
		place(block, AxialMethod.ABSOLUTE, 0.6);
		block.setName("Airframe block");

		LaunchLug lug = new LaunchLug();
		body.addChild(lug);
		lug.setLength(0.04);
		lug.setOuterRadius(0.0035);
		lug.setThickness(0.0003);
		lug.setAngleOffset(Math.PI / 4);
		place(lug, AxialMethod.TOP, 0.1);
		lug.setName("Lug");
		LaunchLug lugs = new LaunchLug();
		body.addChild(lugs);
		lugs.setLength(0.02);
		lugs.setOuterRadius(0.003);
		lugs.setThickness(0.0004);
		lugs.setInstanceCount(2);
		lugs.setInstanceSeparation(0.3);
		lugs.setAngleOffset(-Math.PI / 2);
		place(lugs, AxialMethod.MIDDLE, 0);
		lugs.setName("Two lugs");
		// The export has no place for a rail button.
		RailButton button = new RailButton();
		body.addChild(button);
		button.setInstanceCount(2);
		button.setInstanceSeparation(0.2);
		button.setName("Rail buttons");
	}

	/** A parachute, a streamer, a shock cord, mass components at each axial method and one with components inside. */
	private static void attachRecoveryAndMasses(BodyTube body) {
		Parachute chute = new Parachute();
		body.addChild(chute);
		chute.setDiameter(0.45);
		chute.setCD(0.75);
		chute.setLineCount(8);
		chute.setLineLength(0.5);
		chute.setLineMaterial(Material.newMaterial(Material.Type.LINE, "RS: Kevlar thread <138>", 0.00017, true));
		chute.setMaterial(Material.newMaterial(Material.Type.SURFACE, "RS: Ripstop nylon & silk", 0.045, true));
		place(chute, AxialMethod.TOP, 0.16);
		chute.setName("Main parachute");
		Streamer streamer = new Streamer();
		body.addChild(streamer);
		streamer.setStripLength(0.9);
		streamer.setStripWidth(0.045);
		streamer.setCD(0.4);
		place(streamer, AxialMethod.TOP, 0.21);
		streamer.setName("Streamer of 0.9 m");
		ShockCord cord = new ShockCord();
		body.addChild(cord);
		cord.setCordLength(1.25);
		cord.setMaterial(Material.newMaterial(Material.Type.LINE, "RS: Kevlar #100 & elastic", 0.00033, true));
		cord.setLength(0.03);
		cord.setRadius(0.012);
		place(cord, AxialMethod.BOTTOM, -0.2);
		cord.setName("Shock cord of 1.25 m");

		MassComponent top = new MassComponent(0.03, 0.012, 0.02);
		body.addChild(top);
		place(top, AxialMethod.TOP, 0.05);
		top.setRadialPosition(0.01);
		top.setRadialDirection(Math.PI / 3);
		top.setName("Mass from the top");
		MassComponent middle = new MassComponent(0.04, 0.012, 0.03);
		body.addChild(middle);
		place(middle, AxialMethod.MIDDLE, -0.02);
		middle.setName("Mass from the middle");
		MassComponent bottom = new MassComponent(0.05, 0.012, 0.04);
		body.addChild(bottom);
		place(bottom, AxialMethod.BOTTOM, -0.07);
		bottom.setName("Mass from the bottom");
		MassComponent absolute = new MassComponent(0.02, 0.012, 0.05);
		body.addChild(absolute);
		place(absolute, AxialMethod.ABSOLUTE, 0.5);
		absolute.setMassComponentType(MassComponent.MassComponentType.ALTIMETER);
		absolute.setName("Altimeter, absolute");

		// The export takes the mass component alone, without what is inside it.
		MassComponent box = new MassComponent(0.08, 0.02, 0.01);
		body.addChild(box);
		place(box, AxialMethod.TOP, 0.4);
		box.setName("Payload box");
		Parachute boxedChute = new Parachute();
		box.addChild(boxedChute);
		boxedChute.setName("Boxed parachute");
		InnerTube boxedTube = innerTube("Boxed tube", 0.05, 0.01, 0.0005);
		box.addChild(boxedTube);
		MassComponent battery = new MassComponent(0.03, 0.008, 0.015);
		boxedTube.addChild(battery);
		battery.setName("Boxed battery");
	}

	/** Trapezoidal (a tab, a cant), elliptical, freeform and tube fin sets. */
	private static void attachFins(BodyTube body) {
		TrapezoidFinSet trapezoid = new TrapezoidFinSet(3, 0.08, 0.04, 0.03, 0.06);
		body.addChild(trapezoid);
		place(trapezoid, AxialMethod.BOTTOM, -0.01);
		trapezoid.setThickness(0.003);
		trapezoid.setCrossSection(FinSet.CrossSection.AIRFOIL);
		trapezoid.setCantAngle(Math.toRadians(2));
		trapezoid.setBaseRotation(Math.PI / 6);
		trapezoid.setTabHeight(0.01);
		trapezoid.setTabLength(0.04);
		trapezoid.setTabOffsetMethod(AxialMethod.MIDDLE);
		trapezoid.setTabOffset(0.005);
		trapezoid.setName("Trapezoidal fins, tab & cant");
		EllipticalFinSet elliptical = new EllipticalFinSet();
		elliptical.setFinCount(4);
		body.addChild(elliptical);
		elliptical.setLength(0.055);
		elliptical.setHeight(0.042);
		elliptical.setThickness(0.0025);
		elliptical.setCrossSection(FinSet.CrossSection.ROUNDED);
		place(elliptical, AxialMethod.TOP, 0.3);
		elliptical.setName("Elliptical fins");
		FreeformFinSet freeform = new FreeformFinSet();
		freeform.setFinCount(2);
		body.addChild(freeform);
		freeform.setPoints(new CoordinateIF[] { new Coordinate(0, 0), new Coordinate(0.02, 0.04),
				new Coordinate(0.05, 0.045), new Coordinate(0.07, 0) });
		freeform.setCrossSection(FinSet.CrossSection.SQUARE);
		place(freeform, AxialMethod.MIDDLE, 0.05);
		freeform.setTabHeight(0.008);
		freeform.setTabLength(0.02);
		freeform.setTabOffsetMethod(AxialMethod.TOP);
		freeform.setTabOffset(0.01);
		freeform.setName("Freeform fins");
		TubeFinSet tubeFins = new TubeFinSet();
		body.addChild(tubeFins);
		tubeFins.setFinCount(6);
		tubeFins.setLength(0.05);
		tubeFins.setOuterRadiusAutomatic(false);
		tubeFins.setOuterRadius(0.008);
		tubeFins.setThickness(0.0005);
		tubeFins.setBaseRotation(Math.PI / 12);
		place(tubeFins, AxialMethod.BOTTOM, -0.1);
		tubeFins.setName("Tube fins");
	}

	// ------------------------------------------------------------------------------------------ the pods

	private static OpenRocketDocument podsAndBoosters() {
		Rocket rocket = new Rocket();
		rocket.setName("Pods & boosters");
		AxialStage sustainer = stage(rocket, "Sustainer");
		sustainer.addChild(nose("Nose Cone", Transition.Shape.OGIVE, 0, 0.1, 0.025));
		BodyTube body = tube("Body Tube", 0.5, 0.025, 0.001);
		sustainer.addChild(body);

		// The three pod sets of RockSimDocumentDTOTest.makePodsRocket(), with its names and parameters.
		PodSet pod1 = new PodSet();
		pod1.setName("Pod 1");
		body.addChild(pod1);
		PodSet pod2 = new PodSet();
		pod2.setName("Pod 2");
		body.addChild(pod2);
		PodSet pod3 = new PodSet();
		pod3.setName("Pod 3");
		body.addChild(pod3);

		pod1.addChild(nose("Nose Cone 1", Transition.Shape.CONICAL, 0, 0.04, 0.008));

		// The pod of two: a nose cone, a tube with a fin set and a pod set of its own, and a flipped nose cone.
		pod2.addChild(nose("Nose Cone 2", Transition.Shape.ELLIPSOID, 0, 0.03, 0.01));
		BodyTube tube2 = tube("Body Tube 2", 0.12, 0.01, 0.0005);
		pod2.addChild(tube2);
		TrapezoidFinSet podFins = new TrapezoidFinSet(2, 0.03, 0.015, 0.01, 0.02);
		tube2.addChild(podFins);
		place(podFins, AxialMethod.BOTTOM, 0);
		podFins.setName("Pod fins");
		NoseCone podTail = nose("Pod tail (flipped)", Transition.Shape.CONICAL, 0, 0.02, 0.01);
		podTail.setFlipped(true);
		pod2.addChild(podTail);
		PodSet nested = new PodSet();
		nested.setName("Nested pods");
		tube2.addChild(nested);
		nested.addChild(nose("Nested nose", Transition.Shape.OGIVE, 0, 0.015, 0.004));
		nested.addChild(tube("Nested tube", 0.05, 0.004, 0.0003));
		nested.setInstanceCount(2);
		nested.setAxialMethod(AxialMethod.TOP);
		nested.setAxialOffset(0.03);
		nested.setRadiusMethod(RadiusMethod.SURFACE);
		nested.setRadiusOffset(0);
		nested.setAngleOffset(Math.PI / 2);

		pod1.setInstanceCount(1);
		pod2.setInstanceCount(2);
		pod3.setInstanceCount(3);

		pod1.setAxialMethod(AxialMethod.ABSOLUTE);
		pod1.setAxialOffset(0.01);
		pod2.setAxialMethod(AxialMethod.TOP);
		pod2.setAxialOffset(0.02);
		pod3.setAxialMethod(AxialMethod.BOTTOM);
		pod3.setAxialOffset(0.03);

		pod1.setRadiusMethod(RadiusMethod.RELATIVE);
		pod1.setRadiusOffset(0.015);
		pod2.setRadiusMethod(RadiusMethod.FREE);
		pod2.setRadiusOffset(0.025);
		pod3.setRadiusMethod(RadiusMethod.RELATIVE);
		pod3.setRadiusOffset(0.035);

		pod1.setAngleOffset(Math.PI);
		pod2.setAngleOffset(-Math.PI / 2);
		pod3.setAngleOffset(Math.PI / 3);

		// A pod with a mass override.
		PodSet heavy = new PodSet();
		heavy.setName("Heavy pod");
		body.addChild(heavy);
		heavy.addChild(nose("Heavy nose", Transition.Shape.OGIVE, 0, 0.03, 0.009));
		heavy.addChild(tube("Heavy tube", 0.08, 0.009, 0.0005));
		heavy.setInstanceCount(1);
		heavy.setAxialMethod(AxialMethod.MIDDLE);
		heavy.setAxialOffset(0.04);
		heavy.setRadiusMethod(RadiusMethod.SURFACE);
		heavy.setRadiusOffset(0.002);
		heavy.setAngleOffset(Math.PI / 4);
		heavy.setMassOverridden(true);
		heavy.setOverrideMass(0.06);

		// Two parallel boosters: a nose cone and a tube with an inner-tube motor mount, a cluster of two and a launch
		// lug at its default angle, half a turn, which with the boosters' angle is more than that.
		ParallelStage boosters = new ParallelStage();
		boosters.setName("Boosters");
		body.addChild(boosters);
		boosters.addChild(nose("Booster nose", Transition.Shape.OGIVE, 0, 0.05, 0.0125));
		BodyTube boosterBody = tube("Booster body", 0.2, 0.0125, 0.0005);
		boosters.addChild(boosterBody);
		InnerTube boosterMount = motorMount("Booster mount", 0.07, 0.0095, 0.002);
		boosterBody.addChild(boosterMount);
		place(boosterMount, AxialMethod.BOTTOM, 0);
		InnerTube boosterCluster = innerTube("Booster cluster", 0.06, 0.005, 0.0004);
		boosterBody.addChild(boosterCluster);
		boosterCluster.setClusterConfiguration(clusterNamed("double"));
		place(boosterCluster, AxialMethod.TOP, 0.02);
		LaunchLug boosterLug = new LaunchLug();
		boosterBody.addChild(boosterLug);
		place(boosterLug, AxialMethod.TOP, 0.05);
		boosterLug.setName("Booster lug");
		boosters.setInstanceCount(2);
		boosters.setAxialMethod(AxialMethod.BOTTOM);
		boosters.setAxialOffset(0.01);
		boosters.setRadiusMethod(RadiusMethod.SURFACE);
		boosters.setRadiusOffset(0);
		boosters.setAngleOffset(Math.PI / 2);

		AxialStage lower = stage(rocket, "Lower stage");
		BodyTube lowerBody = tube("Lower body", 0.25, 0.025, 0.001);
		lower.addChild(lowerBody);
		TrapezoidFinSet lowerFins = new TrapezoidFinSet(4, 0.07, 0.035, 0.03, 0.05);
		lowerBody.addChild(lowerFins);
		place(lowerFins, AxialMethod.BOTTOM, 0);
		lowerFins.setName("Lower fins");

		return documentOf(rocket);
	}

	// ------------------------------------------------------------------------------------------ the simulations

	/** A motor of the bundled database by its manufacturer and designation: of its thrust curves the first digest. */
	private static ThrustCurveMotor motor(String manufacturer, String designation) {
		ThrustCurveMotor found = null;
		MotorDatabase database = Application.getInjector().getInstance(MotorDatabase.class);
		for (Motor candidate : database.findMotors(null, null, manufacturer, designation, Double.NaN, Double.NaN)) {
			if (candidate instanceof ThrustCurveMotor motor && motor.getDesignation().equals(designation)
					&& (found == null || motor.getDigest().compareTo(found.getDigest()) < 0)) {
				found = motor;
			}
		}
		if (found == null) {
			throw new IllegalStateException("no motor " + manufacturer + " " + designation + " in the database");
		}
		return found;
	}

	private static void configureMotor(InnerTube mount, FlightConfigurationId id, ThrustCurveMotor motor,
			double ejectionDelay, IgnitionEvent ignitionEvent, double ignitionDelay) {
		MotorConfiguration configuration = new MotorConfiguration(mount, id);
		configuration.setMotor(motor);
		configuration.setEjectionDelay(ejectionDelay);
		configuration.setIgnitionDelay(ignitionDelay);
		configuration.setIgnitionEvent(ignitionEvent);
		mount.setMotorConfig(configuration, id);
	}

	private static void configureSeparation(AxialStage stage, FlightConfigurationId id, SeparationEvent event,
			double delay) {
		StageSeparationConfiguration configuration = new StageSeparationConfiguration();
		configuration.setSeparationEvent(event);
		configuration.setSeparationDelay(delay);
		stage.getSeparationConfigurations().set(id, configuration);
	}

	private static void configureDeployment(RecoveryDevice device, FlightConfigurationId id, DeployEvent event,
			double delay, double altitude) {
		DeploymentConfiguration configuration = new DeploymentConfiguration();
		configuration.setDeployEvent(event);
		configuration.setDeployDelay(delay);
		configuration.setDeployAltitude(altitude);
		device.getDeploymentConfigurations().set(id, configuration);
	}

	private static FlightConfigurationId configuration(Rocket rocket, String name) {
		FlightConfigurationId id = new FlightConfigurationId();
		rocket.createFlightConfiguration(id).setAllStages();
		rocket.getFlightConfiguration(id).setName(name);
		return id;
	}

	/**
	 * The conditions of a new simulation in an installed OpenRocket (tools/openrocket-goldens'
	 * GoldenDumper.applicationDefaultOptions()): those of DefaultSimulationOptionFactory over the preferences'
	 * defaults, the other defaults a new simulation reads, and the multi-level wind model's first level, which the
	 * model takes from the preferences that were current when its class was loaded (here the test preferences').
	 */
	private static SimulationOptions installedOptions() {
		InstalledPreferences defaults = new InstalledPreferences();
		SimulationOptions options = new DefaultSimulationOptionFactory(defaults).getDefault();
		options.setTimeStep(defaults.getTimeStep());
		options.setMaxSimulationTime(defaults.getMaxSimulationTime());
		options.setGeodeticComputation(defaults.getGeodeticComputation());
		options.setGravityModelType(defaults.getGravityModel());
		options.setConstantGravity(defaults.getConstantGravityValue());
		PinkNoiseWindModel averageWind = defaults.getAverageWindModel();
		MultiLevelPinkNoiseWindModel multiLevel = options.getMultiLevelWindModel();
		multiLevel.clearLevels();
		multiLevel.addWindLevel(0, averageWind.getAverage(), averageWind.getDirection(),
				averageWind.getStandardDeviation());
		return options;
	}

	/** A new simulation of the flight configuration {@code id}, with an installed OpenRocket's conditions. */
	private static Simulation simulation(OpenRocketDocument document, String name, FlightConfigurationId id) {
		Simulation simulation = new Simulation(document, document.getRocket());
		simulation.getOptions().copyConditionsFrom(installedOptions());
		simulation.setName(name);
		simulation.setFlightConfigurationId(id);
		document.addSimulation(simulation);
		return simulation;
	}

	/**
	 * The stages are the sustainer (number 0), its two parallel boosters (1) and the lower stage (2): for the export
	 * the stage below the sustainer is the boosters' and the one below the boosters the lower stage. Every rule of
	 * SimulationResultsDTO.getRockSimEjectionDelay() and getRockSimIgnitionDelay() is met by one motor of one of the
	 * configurations A to D (the comments name the rules by their separation and ignition events).
	 */
	private static OpenRocketDocument simulations() {
		Rocket rocket = new Rocket();
		rocket.setName("Simulations");
		AxialStage sustainer = stage(rocket, "Sustainer");
		sustainer.addChild(nose("Nose", Transition.Shape.OGIVE, 0, 0.15, 0.033));
		BodyTube sustainerBody = tube("Sustainer body", 0.5, 0.033, 0.001);
		sustainer.addChild(sustainerBody);
		InnerTube sustainerMount = motorMount("Sustainer mount", 0.1, 0.0125, 0.005);
		sustainerBody.addChild(sustainerMount);
		sustainerMount.setClusterConfiguration(clusterNamed("double"));
		place(sustainerMount, AxialMethod.BOTTOM, 0);
		Parachute main = new Parachute();
		sustainerBody.addChild(main);
		main.setDiameter(0.6);
		place(main, AxialMethod.TOP, 0.05);
		main.setName("Main");
		Streamer drogue = new Streamer();
		sustainerBody.addChild(drogue);
		drogue.setStripLength(0.6);
		drogue.setStripWidth(0.05);
		place(drogue, AxialMethod.TOP, 0.12);
		drogue.setName("Drogue");

		ParallelStage boosters = new ParallelStage();
		boosters.setName("Boosters");
		sustainerBody.addChild(boosters);
		boosters.addChild(nose("Booster nose", Transition.Shape.OGIVE, 0, 0.05, 0.0125));
		BodyTube boosterBody = tube("Booster body", 0.2, 0.0125, 0.0005);
		boosters.addChild(boosterBody);
		InnerTube boosterMount = motorMount("Booster mount", 0.07, 0.0095, 0.002);
		boosterBody.addChild(boosterMount);
		place(boosterMount, AxialMethod.BOTTOM, 0);
		boosters.setInstanceCount(2);
		boosters.setAxialMethod(AxialMethod.BOTTOM);
		boosters.setAxialOffset(0);
		boosters.setRadiusMethod(RadiusMethod.SURFACE);
		boosters.setRadiusOffset(0);
		boosters.setAngleOffset(Math.PI / 2);

		AxialStage lower = stage(rocket, "Lower stage");
		BodyTube lowerBody = tube("Lower body", 0.25, 0.033, 0.001);
		lower.addChild(lowerBody);
		InnerTube lowerMount = motorMount("Lower mount", 0.13, 0.0155, 0.008);
		lowerBody.addChild(lowerMount);
		place(lowerMount, AxialMethod.BOTTOM, 0);

		OpenRocketDocument document = documentOf(rocket);

		ThrustCurveMotor d12 = motor("Estes", "D12");
		ThrustCurveMotor e12 = motor("Estes", "E12");
		ThrustCurveMotor f85 = motor("Cesaroni", "74F85-15A");
		ThrustCurveMotor c6 = motor("Estes", "C6");
		ThrustCurveMotor b6 = motor("Estes", "B6");
		ThrustCurveMotor d21 = motor("AeroTech", "D21T");
		ThrustCurveMotor f52 = motor("AeroTech", "F52T");
		ThrustCurveMotor g80 = motor("AeroTech", "G80T");
		ThrustCurveMotor g126 = motor("Cesaroni", "116G126-13A");

		// A: the boosters separate at burnout, the lower stage at the upper stage's ignition.
		FlightConfigurationId a = configuration(rocket, "A: burnout & upper ignition");
		// Sustainer: its own ejection delay, plugged; ignition at burnout after a separation at burnout.
		configureMotor(sustainerMount, a, d12, Motor.PLUGGED_DELAY, IgnitionEvent.BURNOUT, 1.25);
		// Boosters: separation at burnout; the stage below separates at upper ignition.
		configureMotor(boosterMount, a, c6, 3.0, IgnitionEvent.AUTOMATIC, 0.3);
		// Lower stage: separation at upper ignition; no stage below.
		configureMotor(lowerMount, a, f52, 4.0, IgnitionEvent.LAUNCH, 0.0);
		configureSeparation(boosters, a, SeparationEvent.BURNOUT, 0.5);
		configureSeparation(lower, a, SeparationEvent.UPPER_IGNITION, 0.25);
		configureDeployment(main, a, DeployEvent.ALTITUDE, 0.0, 250.0);
		configureDeployment(drogue, a, DeployEvent.APOGEE, 2.0, 0.0);

		// B: the boosters separate at their ejection charge, the lower stage at burnout.
		FlightConfigurationId b = configuration(rocket, "B: ejection & burnout");
		// Sustainer: an ejection delay; ignition at the ejection charge after a separation at ejection.
		configureMotor(sustainerMount, b, e12, 6.0, IgnitionEvent.EJECTION_CHARGE, 3.0);
		// Boosters: separation at ejection with a delay; ignition at burnout sooner than the separation below.
		configureMotor(boosterMount, b, b6, 4.0, IgnitionEvent.BURNOUT, 0.5);
		// Lower stage: separation at burnout; its own ignition delay.
		configureMotor(lowerMount, b, g80, 7.0, IgnitionEvent.AUTOMATIC, 0.2);
		configureSeparation(boosters, b, SeparationEvent.EJECTION, 1.0);
		configureSeparation(lower, b, SeparationEvent.BURNOUT, 2.0);
		configureDeployment(main, b, DeployEvent.APOGEE, 0.0, 0.0);
		configureDeployment(drogue, b, DeployEvent.EJECTION, 1.0, 0.0);

		// C: the boosters separate at their ejection charge, the lower stage never.
		FlightConfigurationId c = configuration(rocket, "C: ejection (plugged) & never");
		// Sustainer: automatic ignition sooner than the separation at ejection.
		configureMotor(sustainerMount, c, f85, 8.0, IgnitionEvent.AUTOMATIC, 0.2);
		// Boosters: separation at ejection, but plugged; the stage below never separates.
		configureMotor(boosterMount, c, d21, Motor.PLUGGED_DELAY, IgnitionEvent.LAUNCH, 0.0);
		// Lower stage: it never separates.
		configureMotor(lowerMount, c, g126, 6.0, IgnitionEvent.LAUNCH, 0.0);
		configureSeparation(boosters, c, SeparationEvent.EJECTION, 0.5);
		configureSeparation(lower, c, SeparationEvent.NEVER, 0.0);
		configureDeployment(main, c, DeployEvent.LAUNCH, 1.5, 0.0);
		configureDeployment(drogue, c, DeployEvent.NEVER, 0.0, 0.0);

		// D: the boosters separate at launch, the lower stage at its ejection charge; the sustainer never ignites.
		FlightConfigurationId d = configuration(rocket, "D: launch & ejection, a motor that never ignites");
		configureMotor(sustainerMount, d, d12, 5.0, IgnitionEvent.NEVER, 0.0);
		// Boosters: a separation RockSim cannot hold; automatic ignition later than the separation at ejection.
		configureMotor(boosterMount, d, c6, 5.0, IgnitionEvent.AUTOMATIC, 1.5);
		// Lower stage: separation at ejection without a delay.
		configureMotor(lowerMount, d, f52, 0.0, IgnitionEvent.AUTOMATIC, 0.0);
		configureSeparation(boosters, d, SeparationEvent.LAUNCH, 0.0);
		configureSeparation(lower, d, SeparationEvent.EJECTION, 0.0);
		configureDeployment(main, d, DeployEvent.LOWER_STAGE_SEPARATION, 0.0, 0.0);
		configureDeployment(drogue, d, DeployEvent.ALTITUDE, 0.5, 150.0);

		// E: no motors, and the recovery devices' default deployment.
		FlightConfigurationId e = configuration(rocket, "E: no motors");
		rocket.setSelectedConfiguration(a);

		// A new simulation's conditions: it launches into the wind.
		Simulation defaults = simulation(document, "Defaults", a);
		if (!defaults.getOptions().getLaunchIntoWind()) {
			throw new IllegalStateException("a new simulation does not launch into the wind");
		}

		// Average wind, launched into the wind, with every launch value off its default.
		Simulation average = simulation(document, "Average wind, into the wind", b);
		SimulationOptions averageOptions = average.getOptions();
		averageOptions.setLaunchIntoWind(true);
		averageOptions.setLaunchRodLength(3.048);
		averageOptions.setLaunchRodAngle(Math.toRadians(5.0));
		averageOptions.setLaunchAltitude(350.0);
		averageOptions.setISAAtmosphere(false);
		averageOptions.setLaunchTemperature(285.15);
		averageOptions.setLaunchPressure(95000.0);
		averageOptions.setLaunchRelativeHumidity(0.65);
		averageOptions.setLaunchLatitude(50.9);
		averageOptions.setLaunchLongitude(4.4);
		averageOptions.getAverageWindModel().setAverage(7.5);
		averageOptions.getAverageWindModel().setStandardDeviation(1.2);
		averageOptions.getAverageWindModel().setDirection(Math.toRadians(210.0));
		averageOptions.setMaxSimulationTime(600.0);

		// Average wind with a rod direction of its own.
		Simulation rod = simulation(document, "Average wind & a rod direction <123>", c);
		SimulationOptions rodOptions = rod.getOptions();
		rodOptions.setLaunchIntoWind(false);
		rodOptions.setLaunchRodDirection(Math.toRadians(123.0));
		rodOptions.setLaunchRodAngle(Math.toRadians(-3.0));
		rodOptions.getAverageWindModel().setAverage(0.0);
		rodOptions.setLaunchLatitude(-33.5);
		rodOptions.setLaunchLongitude(-70.25);

		// A multi-level wind of two levels above sea level.
		Simulation twoLevels = simulation(document, "Multi-level wind, two levels above sea level", a);
		SimulationOptions twoOptions = twoLevels.getOptions();
		twoOptions.setLaunchAltitude(100.0);
		twoOptions.setLaunchIntoWind(false);
		twoOptions.setLaunchRodDirection(Math.toRadians(10.0));
		twoOptions.setWindModelType(WindModelType.MULTI_LEVEL);
		MultiLevelPinkNoiseWindModel twoWind = twoOptions.getMultiLevelWindModel();
		twoWind.clearLevels();
		twoWind.setAltitudeReference(AltitudeReference.MSL);
		twoWind.addWindLevel(0.0, 3.0, Math.toRadians(45.0), 0.3);
		twoWind.addWindLevel(1000.0, 9.0, Math.toRadians(270.0), 0.9);

		// A multi-level wind of 26 levels above ground, at a launch altitude of 350 m: the file holds 25.
		Simulation manyLevels = simulation(document, "Multi-level wind, 26 levels above ground", d);
		SimulationOptions manyOptions = manyLevels.getOptions();
		manyOptions.setLaunchAltitude(350.0);
		manyOptions.setLaunchIntoWind(false);
		manyOptions.setWindModelType(WindModelType.MULTI_LEVEL);
		MultiLevelPinkNoiseWindModel manyWind = manyOptions.getMultiLevelWindModel();
		manyWind.clearLevels();
		manyWind.setAltitudeReference(AltitudeReference.AGL);
		for (int level = 0; level < 26; level++) {
			manyWind.addWindLevel(level * 200.0, 2.0 + level * 0.25, Math.toRadians((level * 15) % 360),
					0.1 + level * 0.05);
		}

		simulation(document, "A motor that never ignites", d);
		simulation(document, "No motors", e);
		return document;
	}

	// ------------------------------------------------------------------------------------------ the checks

	/** What a simulation of a design is for: its name, flight configuration and the kind of its conditions. */
	private static String describe(Simulation simulation) {
		SimulationOptions options = simulation.getOptions();
		MultiLevelPinkNoiseWindModel wind = options.getMultiLevelWindModel();
		return "'" + simulation.getName() + "' of " + simulation.getFlightConfigurationId().toFullKey() + ", "
				+ simulation.getStatus() + ", " + options.getWindModelType() + ", into the wind "
				+ options.getLaunchIntoWind() + ", " + wind.getLevels().size() + " levels " + wind.getAltitudeReference();
	}

	/** The tree of {@code rocket}: a line per component in tree order, its depth, class and name. */
	static List<String> treeOf(Rocket rocket) {
		List<String> lines = new ArrayList<>();
		for (RocketComponent component : rocket) {
			int depth = 0;
			for (RocketComponent c = component.getParent(); c != null; c = c.getParent()) {
				depth++;
			}
			lines.add(depth + " " + component.getClass().getSimpleName() + " " + component.getName());
		}
		return lines;
	}

	/**
	 * Checks that OpenRocket loaded {@code loaded} back from the .ork of {@code built} with what the design named
	 * {@code name} is for: the same tree, and the same simulations of the same flight configurations.
	 */
	static void checkLoaded(String name, OpenRocketDocument built, OpenRocketDocument loaded) {
		List<String> builtTree = treeOf(built.getRocket());
		List<String> loadedTree = treeOf(loaded.getRocket());
		if (!builtTree.equals(loadedTree)) {
			throw new IllegalStateException(name + ": the design loaded back has another tree: " + loadedTree
					+ ", not " + builtTree);
		}
		if (built.getSimulationCount() != loaded.getSimulationCount() || built.getRocket()
				.getFlightConfigurationCount() != loaded.getRocket().getFlightConfigurationCount()) {
			throw new IllegalStateException(name + ": the design loaded back has other simulations or flight"
					+ " configurations");
		}
		for (int i = 0; i < built.getSimulationCount(); i++) {
			String before = describe(built.getSimulation(i));
			String after = describe(loaded.getSimulation(i));
			if (!before.equals(after)) {
				throw new IllegalStateException(name + ": the simulation " + before + " was loaded back as " + after);
			}
		}
		if (name.equals("synthetic-simulations")) {
			List<Integer> numbers = new ArrayList<>();
			for (RocketComponent component : loaded.getRocket()) {
				if (component instanceof AxialStage stage) {
					numbers.add(stage.getStageNumber());
				}
			}
			if (!numbers.equals(List.of(0, 1, 2)) || loaded.getSimulationCount() < 6
					|| loaded.getRocket().getFlightConfigurationCount() < 3) {
				throw new IllegalStateException(name + ": not the stages, simulations and configurations it is for");
			}
		}
	}
}
