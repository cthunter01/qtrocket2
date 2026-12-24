package printgoldens;

import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.ClusterConfiguration;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import probe.DeterministicUuids;

/**
 * The family's synthetic designs (README.md, "The designs"): the cases OpenRocket's examples lack, the bugs' among
 * them, built in OpenRocket's API as the print-templates scout's probe (PrintTemplatesProbe of the Milestone 8
 * scouting) and part P3's probe built them. The generator saves each as an .ork file (OpenRocketSaver's XML) and loads
 * that file again, so that QtRocket's tests read the same design from the same file.
 */
final class SyntheticDesigns {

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

	private SyntheticDesigns() {
	}

	/** The designs, in the order of the family's files. */
	static List<Design> all() {
		List<Design> designs = new ArrayList<>();
		designs.add(new Design("edge-nosecones",
				"nose cones: a plain one, one whose shoulder is wider than the cone (bug 195) and a flipped one, a tail "
						+ "cone with a fore shoulder (bug 196); no fins (bug 194)",
				SyntheticDesigns::edgeNoseCones));
		designs.add(new Design("edge-transitions",
				"transitions: equal radii (size 0 x 35, nothing drawn), steep (theta >= 270), medium (180 <= theta < 270), "
						+ "a boattail and a pointed one; no fins (bug 194)",
				SyntheticDesigns::edgeTransitions));
		designs.add(new Design("edge-fins",
				"canted trapezoidal fins with a tab, a launch lug and a rail button on one tube, tube fins on another",
				SyntheticDesigns::edgeFins));
		designs.add(new Design("edge-rings",
				"centering rings: a clustered mount, a split cluster of two mounts, a single mount off the axis (bug 197) "
						+ "and a ring longer than the mount it encloses (bug 198); no fins (bug 194)",
				SyntheticDesigns::edgeRings));
		designs.add(new Design("fmg-three-tubes",
				"three finned tubes, the first wider than the second: the third guide's row (bug 193)",
				SyntheticDesigns::fmgThreeTubes));
		designs.add(new Design("fmg-attachments",
				"a tube with a lug alone, a pod's finned body inside a finned tube with a rail button, negatively canted "
						+ "fins, a single fin and fins on a transition (bug 192)",
				SyntheticDesigns::fmgAttachments));
		designs.add(new Design("big-parts",
				"a fin set and a fin marking guide too large for a page: their tiles",
				SyntheticDesigns::bigParts));
		return designs;
	}

	/** The scout's "edge-nosecones". */
	private static void edgeNoseCones(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		NoseCone plain = new NoseCone(Transition.Shape.OGIVE, 0.10, 0.02);
		plain.setName("plain");
		plain.setAftShoulderLength(0.03);
		plain.setAftShoulderRadius(0.019);
		stage.addChild(plain);
		BodyTube t1 = new BodyTube(0.2, 0.02);
		stage.addChild(t1);
		NoseCone wide = new NoseCone(Transition.Shape.CONICAL, 0.05, 0.02);
		wide.setName("wide shoulder");
		wide.setAftShoulderLength(0.02);
		wide.setAftShoulderRadius(0.03, false);
		stage.addChild(wide);
		NoseCone tail = new NoseCone(Transition.Shape.ELLIPSOID, 0.06, 0.02);
		tail.setName("tail cone");
		tail.setFlipped(true);
		tail.setShoulderLength(0.025);
		tail.setShoulderRadius(0.018);
		stage.addChild(tail);
	}

	/** The scout's "edge-transitions". */
	private static void edgeTransitions(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		double[][] cases = { { 0.02, 0.02, 0.05 }, { 0.01, 0.05, 0.005 }, { 0.01, 0.04, 0.03 }, { 0.02, 0.0125, 0.05 },
				{ 0.0, 0.03, 0.04 } };
		String[] names = { "equal radii", "steep", "medium", "normal boattail", "pointed" };
		for (int i = 0; i < cases.length; i++) {
			Transition t = new Transition();
			t.setName(names[i]);
			t.setForeRadiusAutomatic(false);
			t.setAftRadiusAutomatic(false);
			t.setShapeType(Transition.Shape.CONICAL);
			t.setForeRadius(cases[i][0]);
			t.setAftRadius(cases[i][1]);
			t.setLength(cases[i][2]);
			stage.addChild(t);
		}
	}

	/** The scout's "edge-fins". */
	private static void edgeFins(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		BodyTube tube = new BodyTube(0.3, 0.02);
		stage.addChild(new NoseCone(Transition.Shape.OGIVE, 0.1, 0.02));
		stage.addChild(tube);
		tube.setOuterRadiusAutomatic(false);
		tube.setOuterRadius(0.0125);
		TrapezoidFinSet fins = new TrapezoidFinSet(3, 0.06, 0.03, 0.02, 0.04);
		fins.setName("canted fins");
		fins.setCantAngle(Math.toRadians(5));
		fins.setBaseRotation(Math.toRadians(10));
		fins.setTabHeight(0.008);
		fins.setTabLength(0.04);
		tube.addChild(fins);
		LaunchLug lug = new LaunchLug();
		lug.setName("lug");
		lug.setAngleOffset(Math.toRadians(70));
		tube.addChild(lug);
		RailButton button = new RailButton();
		button.setName("button");
		button.setAngleOffset(Math.toRadians(200));
		tube.addChild(button);
		BodyTube tube2 = new BodyTube(0.3, 0.02);
		tube2.setName("second tube");
		stage.addChild(tube2);
		TubeFinSet tf = new TubeFinSet();
		tf.setName("tube fins");
		tf.setFinCount(4);
		tube2.addChild(tf);
	}

	/** The scout's "edge-rings" (QtRocket's tests build it as makeEdgeRingsDesign()). */
	private static void edgeRings(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		BodyTube tube = new BodyTube(0.3, 0.02);
		stage.addChild(new NoseCone(Transition.Shape.OGIVE, 0.1, 0.02));
		stage.addChild(tube);
		tube.setOuterRadiusAutomatic(false);
		tube.setOuterRadius(0.04);
		tube.setLength(0.6);
		InnerTube cluster = new InnerTube();
		cluster.setName("cluster mount");
		cluster.setOuterRadius(0.009);
		cluster.setInnerRadius(0.0085);
		cluster.setLength(0.1);
		cluster.setClusterConfiguration(ClusterConfiguration.CONFIGURATIONS[4]);
		cluster.setAxialMethod(AxialMethod.TOP);
		cluster.setAxialOffset(0.0);
		tube.addChild(cluster);
		CenteringRing r1 = new CenteringRing();
		r1.setName("cluster ring");
		r1.setAxialMethod(AxialMethod.TOP);
		r1.setAxialOffset(0.01);
		tube.addChild(r1);
		InnerTube a = new InnerTube();
		a.setName("mount A");
		a.setOuterRadius(0.012);
		a.setLength(0.1);
		a.setRadialPosition(0.02);
		a.setRadialDirection(0);
		a.setAxialMethod(AxialMethod.TOP);
		a.setAxialOffset(0.2);
		tube.addChild(a);
		InnerTube b = new InnerTube();
		b.setName("mount B");
		b.setOuterRadius(0.009);
		b.setLength(0.1);
		b.setRadialPosition(0.02);
		b.setRadialDirection(Math.PI);
		b.setAxialMethod(AxialMethod.TOP);
		b.setAxialOffset(0.2);
		tube.addChild(b);
		CenteringRing r2 = new CenteringRing();
		r2.setName("split ring");
		r2.setAxialMethod(AxialMethod.TOP);
		r2.setAxialOffset(0.25);
		tube.addChild(r2);
		InnerTube c = new InnerTube();
		c.setName("off-centre mount");
		c.setOuterRadius(0.012);
		c.setLength(0.1);
		c.setRadialPosition(0.015);
		c.setAxialMethod(AxialMethod.TOP);
		c.setAxialOffset(0.4);
		tube.addChild(c);
		CenteringRing r3 = new CenteringRing();
		r3.setName("off-centre ring");
		r3.setAxialMethod(AxialMethod.TOP);
		r3.setAxialOffset(0.45);
		tube.addChild(r3);
		CenteringRing r4 = new CenteringRing();
		r4.setName("long ring");
		r4.setLength(0.15);
		r4.setAxialMethod(AxialMethod.TOP);
		r4.setAxialOffset(0.38);
		tube.addChild(r4);
	}

	/** The scout's "fmg-three-tubes". */
	private static void fmgThreeTubes(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		double[] radii = { 0.05, 0.02, 0.035 };
		for (int i = 0; i < radii.length; i++) {
			BodyTube t = new BodyTube(0.3, radii[i]);
			t.setName("tube " + (i + 1));
			stage.addChild(t);
			TrapezoidFinSet f = new TrapezoidFinSet(3 + i, 0.05, 0.03, 0.02, 0.03);
			f.setName("fins " + (i + 1));
			t.addChild(f);
		}
	}

	/** Part P3's "fmg-attachments" (its probe P3Probe). */
	private static void fmgAttachments(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		stage.addChild(new NoseCone(Transition.Shape.OGIVE, 0.1, 0.02));
		BodyTube lugTube = new BodyTube(0.2, 0.02);
		lugTube.setName("lug tube");
		stage.addChild(lugTube);
		LaunchLug lug = new LaunchLug();
		lug.setName("lone lug");
		lug.setAngleOffset(Math.toRadians(-30));
		lugTube.addChild(lug);
		BodyTube main = new BodyTube(0.3, 0.03);
		main.setName("main tube");
		stage.addChild(main);
		PodSet pods = new PodSet();
		pods.setName("pods");
		pods.setInstanceCount(2);
		pods.setRadiusOffset(0.05);
		main.addChild(pods);
		BodyTube podBody = new BodyTube(0.1, 0.01);
		podBody.setName("pod body");
		pods.addChild(podBody);
		TrapezoidFinSet podFin = new TrapezoidFinSet(1, 0.03, 0.02, 0.01, 0.02);
		podFin.setName("single pod fin");
		podFin.setBaseRotation(Math.toRadians(45));
		podBody.addChild(podFin);
		TrapezoidFinSet mainFins = new TrapezoidFinSet(4, 0.08, 0.04, 0.03, 0.05);
		mainFins.setName("negative cant");
		mainFins.setCantAngle(Math.toRadians(-3));
		main.addChild(mainFins);
		RailButton button = new RailButton();
		button.setName("main button");
		button.setAngleOffset(Math.toRadians(45));
		main.addChild(button);
		Transition boattail = new Transition();
		boattail.setName("boattail");
		stage.addChild(boattail);
		FreeformFinSet tailFins = new FreeformFinSet();
		tailFins.setName("boattail fins");
		boattail.addChild(tailFins);
	}

	/** The scout's "big-parts". */
	private static void bigParts(OpenRocketDocument doc) {
		AxialStage stage = doc.getRocket().getStage(0);
		BodyTube tube = new BodyTube(0.3, 0.02);
		stage.addChild(new NoseCone(Transition.Shape.OGIVE, 0.1, 0.02));
		stage.addChild(tube);
		tube.setOuterRadiusAutomatic(false);
		tube.setOuterRadius(0.08);
		TrapezoidFinSet f = new TrapezoidFinSet(4, 0.5, 0.2, 0.25, 0.3);
		f.setName("big fins");
		tube.addChild(f);
	}
}
