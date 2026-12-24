package interchange;

import java.util.List;

import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.ClusterConfiguration;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.EngineBlock;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;

/**
 * The synthetic designs of the family svg-export (README.md, "The family svg-export"): what the 16 examples do not
 * draw, built with OpenRocket's API, saved as .ork and exported as OpenRocket loads them back. Their sheets hold
 * numbers that come from libm (Math.pow, acos and sin of the POWER and HAACK profiles, the elliptical fin's sin and
 * cos), which another platform's libm may round otherwise in the last bit: QtRocket compares them by their structure
 * and each number within 0.001 (O-M8-4).
 */
final class SyntheticDesigns {

	/** A design: its input name, what it is for and its rocket. */
	record Design(String name, String description, Rocket rocket) {
	}

	private SyntheticDesigns() {
	}

	/** The designs, each built after DeterministicUuids was reseeded from its name by the caller. */
	static List<String> names() {
		return List.of("synthetic-profiles", "synthetic-fins-and-rings");
	}

	/** The design named {@code name} (one of {@link #names()}). */
	static Design build(String name) {
		return switch (name) {
			case "synthetic-profiles" -> new Design(name,
					"the profiles of every shape that libm computes (POWER, PARABOLIC, HAACK, an ellipsoid that is not"
							+ " clipped), a transition of constant radius, fore and aft shoulders, a tail cone with its"
							+ " shoulder (OpenRocket bug 188) and labels with XML's special characters and non-ASCII ones",
					profiles());
			case "synthetic-fins-and-rings" -> new Design(name,
					"fin tabs behind and ahead of their fins (OpenRocket bug 187), an elliptical fin set (sin and"
							+ " cos), tube fins, a launch lug, two rail buttons, a clustered inner tube with an engine"
							+ " block, rings, a bulkhead, a coupler, and the parts that are not drawn",
					finsAndRings());
			default -> throw new IllegalArgumentException("no synthetic design " + name);
		};
	}

	/** The characters of the code points {@code codePoints} (non-ASCII text without escapes in the source). */
	static String chars(int... codePoints) {
		return new String(codePoints, 0, codePoints.length);
	}

	private static Rocket profiles() {
		Rocket rocket = new Rocket();
		rocket.setName("Profiles");
		AxialStage stage = new AxialStage();
		stage.setName("Sustainer");
		rocket.addChild(stage);

		NoseCone nose = new NoseCone(Transition.Shape.POWER, 0.12, 0.025);
		nose.setShapeParameter(0.5);
		nose.setShoulderLength(0.03);
		nose.setShoulderRadius(0.024);
		nose.setName("Power " + chars(0xbd) + " nose <cone> & \"tip\"");
		stage.addChild(nose);

		BodyTube upper = new BodyTube(0.2, 0.025, 0.0005);
		upper.setName("Upper tube 'A'");
		stage.addChild(upper);

		Transition haack = new Transition();
		haack.setShapeType(Transition.Shape.HAACK);
		haack.setShapeParameter(1.0 / 3.0);
		haack.setForeRadiusAutomatic(false);
		haack.setForeRadius(0.025);
		haack.setAftRadiusAutomatic(false);
		haack.setAftRadius(0.035);
		haack.setLength(0.08);
		haack.setForeShoulderLength(0.02);
		haack.setForeShoulderRadius(0.0245);
		haack.setAftShoulderLength(0.025);
		haack.setAftShoulderRadius(0.0345);
		haack.setName("Haack transition " + chars(0x1f680));
		stage.addChild(haack);

		BodyTube lower = new BodyTube(0.15, 0.035, 0.0008);
		lower.setName("Lower tube " + chars(0xe9, 0x2013) + " \ttab");
		stage.addChild(lower);

		Transition parabolic = new Transition();
		parabolic.setShapeType(Transition.Shape.PARABOLIC);
		parabolic.setShapeParameter(0.75);
		parabolic.setForeRadiusAutomatic(false);
		parabolic.setForeRadius(0.035);
		parabolic.setAftRadiusAutomatic(false);
		parabolic.setAftRadius(0.02);
		parabolic.setLength(0.06);
		parabolic.setForeShoulderLength(0.015);
		parabolic.setForeShoulderRadius(0.034);
		parabolic.setName("Parabolic boat tail");
		stage.addChild(parabolic);

		Transition straight = new Transition();
		straight.setShapeType(Transition.Shape.CONICAL);
		straight.setForeRadiusAutomatic(false);
		straight.setForeRadius(0.02);
		straight.setAftRadiusAutomatic(false);
		straight.setAftRadius(0.02);
		straight.setLength(0.04);
		straight.setName("Transition of constant radius");
		stage.addChild(straight);

		Transition ellipsoid = new Transition();
		ellipsoid.setShapeType(Transition.Shape.ELLIPSOID);
		ellipsoid.setClipped(false);
		ellipsoid.setForeRadiusAutomatic(false);
		ellipsoid.setForeRadius(0.02);
		ellipsoid.setAftRadiusAutomatic(false);
		ellipsoid.setAftRadius(0.03);
		ellipsoid.setLength(0.05);
		ellipsoid.setName("Ellipsoid, not clipped");
		stage.addChild(ellipsoid);

		BodyTube aft = new BodyTube(0.1, 0.03, 0.0005);
		aft.setName("Aft tube");
		stage.addChild(aft);

		NoseCone tail = new NoseCone(Transition.Shape.HAACK, 0.06, 0.03);
		tail.setShapeParameter(0);
		tail.setFlipped(true);
		tail.setShoulderLength(0.02);
		tail.setShoulderRadius(0.029);
		tail.setName("Tail cone");
		stage.addChild(tail);
		return rocket;
	}

	private static Rocket finsAndRings() {
		Rocket rocket = new Rocket();
		rocket.setName("Fins & rings");
		AxialStage stage = new AxialStage();
		stage.setName("Stage");
		rocket.addChild(stage);

		NoseCone nose = new NoseCone(Transition.Shape.OGIVE, 0.15, 0.03);
		nose.setName("Ogive");
		stage.addChild(nose);

		BodyTube body = new BodyTube(0.45, 0.03, 0.001);
		body.setName("Airframe");
		stage.addChild(body);

		// A tab behind its fin: the trailing edge of the root at 0.06 m, the tab from 0.08 m to 0.1 m.
		TrapezoidFinSet behind = new TrapezoidFinSet(3, 0.06, 0.03, 0.025, 0.05);
		body.addChild(behind);
		behind.setAxialMethod(AxialMethod.BOTTOM);
		behind.setAxialOffset(0);
		behind.setTabHeight(0.01);
		behind.setTabLength(0.02);
		behind.setTabOffsetMethod(AxialMethod.TOP);
		behind.setTabOffset(0.08);
		behind.setName("Fins, tab behind");

		// A tab ahead of its fin: from -0.03 m to -0.01 m of the root's leading edge.
		FreeformFinSet ahead = new FreeformFinSet();
		ahead.setFinCount(2);
		body.addChild(ahead);
		ahead.setPoints(new CoordinateIF[] { new Coordinate(0, 0), new Coordinate(0.02, 0.04),
				new Coordinate(0.05, 0.045), new Coordinate(0.07, 0) });
		ahead.setAxialMethod(AxialMethod.TOP);
		ahead.setAxialOffset(0.1);
		ahead.setTabHeight(0.008);
		ahead.setTabLength(0.02);
		ahead.setTabOffsetMethod(AxialMethod.TOP);
		ahead.setTabOffset(-0.03);
		ahead.setName("Freeform fins, tab ahead");

		EllipticalFinSet elliptical = new EllipticalFinSet();
		elliptical.setFinCount(4);
		body.addChild(elliptical);
		elliptical.setLength(0.055);
		elliptical.setHeight(0.042);
		elliptical.setAxialMethod(AxialMethod.TOP);
		elliptical.setAxialOffset(0.2);
		elliptical.setTabHeight(0.006);
		elliptical.setTabLength(0.03);
		elliptical.setTabOffsetMethod(AxialMethod.MIDDLE);
		elliptical.setTabOffset(0);
		elliptical.setName("Elliptical fins");

		TubeFinSet tubeFins = new TubeFinSet();
		body.addChild(tubeFins);
		tubeFins.setFinCount(6);
		tubeFins.setLength(0.05);
		tubeFins.setOuterRadiusAutomatic(false);
		tubeFins.setOuterRadius(0.008);
		tubeFins.setThickness(0.0005);
		tubeFins.setName("Tube fins");

		LaunchLug lug = new LaunchLug();
		body.addChild(lug);
		lug.setLength(0.04);
		lug.setOuterRadius(0.0035);
		lug.setThickness(0.0003);
		lug.setName("Lug");

		RailButton button = new RailButton();
		body.addChild(button);
		button.setName("Rail button");
		RailButton large = new RailButton(0.0112, 0.0081, 0.0095, 0.0018, 0.0012);
		body.addChild(large);
		large.setName("Rail button, 1515");

		InnerTube mount = new InnerTube();
		body.addChild(mount);
		mount.setLength(0.1);
		mount.setOuterRadius(0.012);
		mount.setInnerRadius(0.0115);
		mount.setClusterConfiguration(clusterNamed("3-ring"));
		mount.setAxialMethod(AxialMethod.BOTTOM);
		mount.setAxialOffset(0);
		mount.setName("Cluster mount");

		EngineBlock block = new EngineBlock();
		mount.addChild(block);
		block.setLength(0.005);
		block.setName("Engine block");

		CenteringRing fore = new CenteringRing();
		body.addChild(fore);
		fore.setLength(0.006);
		fore.setAxialMethod(AxialMethod.BOTTOM);
		fore.setAxialOffset(-0.09);
		fore.setName("Fore ring");
		CenteringRing aftRing = new CenteringRing();
		body.addChild(aftRing);
		aftRing.setLength(0.006);
		aftRing.setAxialMethod(AxialMethod.BOTTOM);
		aftRing.setAxialOffset(0);
		aftRing.setName("Aft ring");

		Bulkhead bulkhead = new Bulkhead();
		body.addChild(bulkhead);
		bulkhead.setLength(0.004);
		bulkhead.setAxialMethod(AxialMethod.TOP);
		bulkhead.setAxialOffset(0.02);
		bulkhead.setName("Bulkhead");

		TubeCoupler coupler = new TubeCoupler();
		body.addChild(coupler);
		coupler.setLength(0.04);
		coupler.setAxialMethod(AxialMethod.TOP);
		coupler.setAxialOffset(0.12);
		coupler.setName("Coupler");

		MassComponent mass = new MassComponent();
		body.addChild(mass);
		mass.setName("Payload (not drawn)");
		Parachute chute = new Parachute();
		body.addChild(chute);
		chute.setName("Parachute (not drawn)");
		return rocket;
	}

	private static ClusterConfiguration clusterNamed(String name) {
		for (ClusterConfiguration cluster : ClusterConfiguration.CONFIGURATIONS) {
			if (cluster.getXMLName().equals(name)) {
				return cluster;
			}
		}
		throw new IllegalArgumentException("no cluster configuration " + name);
	}

	/** Checks what the design named {@code name} is for, as OpenRocket loaded it back from its .ork. */
	static void checkLoaded(String name, Rocket rocket) {
		if (name.equals("synthetic-fins-and-rings")) {
			int beyond = 0;
			for (RocketComponent c : rocket) {
				if (c instanceof FinSet fins && fins.isTabBeyondFin()) {
					beyond++;
				}
			}
			if (beyond != 2) {
				throw new IllegalStateException(name + ": " + beyond + " fin sets with a tab beyond the fin, not 2");
			}
		}
	}
}
