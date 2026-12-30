package probe;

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
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.ExternalComponent;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.print.FinMarkingGuide;
import info.openrocket.swing.gui.print.FixedFinMarkingGuide;
import info.openrocket.swing.gui.util.SwingPreferences;
import printgoldens.PrintFixes;

import java.io.File;
import java.lang.reflect.Field;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * OpenRocket's fin marking guide (Milestone 8 run 1, part P3): OpenRocket's own FinMarkingGuide (JAVA) and the same
 * guide with QtRocket's fixes of OpenRocket bugs 192, 193 and 209 (FIXED: the family print-templates'
 * FixedFinMarkingGuide, the copy of FinMarkingGuide.java that ../print-templates/fixes.py edits, with the switches 192,
 * 193 and 209 on; its drawing code is Java's but for the cross of bug 209), of the 16 examples and three synthetic
 * designs, settled as the golden harness settles them, in the notation of the print-templates scout's probe
 * (../shared/RecordingGraphics; 4 decimals, or Double.toString with -Dprobe.full).
 * tests/core/print/FinMarkingGuidePins.h is made from what it prints (gen_pins.py).
 */
public class FinMarkingGuideProbe {

	/** The examples, relative to the repository. */
	static final String[] EXAMPLES = {"3D printable nose cone and fins", "A simple model rocket", "ARC payload rocket",
			"Airstart timing", "Chute release", "Clustered motors", "Deployable payload", "Dual parachute deployment",
			"Parallel booster staging", "Pods--airframes and winglets", "Pods--powered with recovery deployment",
			"Simulation extensions", "Simulation scripting", "Three stage low power rocket", "Tube fin rocket",
			"Two stage high power rocket"};

	public static void main(String[] args) throws Exception {
		bootstrap();
		PrintFixes.set(Set.of("192", "193", "209"));
		String repo = System.getProperty("qtrocket.repo");
		for (String example : EXAMPLES) {
			File file = new File(repo, "data/examples/" + example + ".ork");
			OpenRocketDocument doc = new GeneralRocketLoader(file).load();
			section(file.getName(), doc.getRocket());
		}
		synthetic();
		System.out.flush();
		System.exit(0);
	}

	static void p(String s) {
		System.out.println(s);
	}

	static Object field(Object o, Class<?> c, String name) throws Exception {
		Field f = c.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	/** AutomaticDimensions.settle() of the golden harness. */
	static int settle(Rocket rocket) {
		List<Object> previous = snapshot(rocket);
		for (int pass = 0; pass < 20; pass++) {
			List<Object> current = snapshot(rocket);
			if (current.equals(previous)) {
				return pass;
			}
			previous = current;
		}
		throw new IllegalStateException("not settled");
	}

	static List<Object> snapshot(Rocket rocket) {
		List<Object> values = new ArrayList<>();
		java.util.Iterator<RocketComponent> it = rocket.iterator(true);
		while (it.hasNext()) {
			RocketComponent c = it.next();
			if (c instanceof BodyTube tube) {
				values.add(tube.getOuterRadius());
				values.add(tube.getInnerRadius());
			}
			if (c instanceof SymmetricComponent s) {
				values.add(s.getForeRadius());
				values.add(s.getAftRadius());
				values.add(s.usesPreviousCompAutomatic());
				values.add(s.usesNextCompAutomatic());
			}
			if (c instanceof RingComponent ring) {
				values.add(ring.getOuterRadius());
				values.add(ring.getInnerRadius());
			}
			if (c instanceof MassObject m) {
				values.add(m.getRadius());
				values.add(m.getLength());
			}
		}
		return values;
	}

	@SuppressWarnings("unchecked")
	static void guides(String label, Object guide, Class<?> c) throws Exception {
		Map<BodyTube, List<ExternalComponent>> items = (Map<BodyTube, List<ExternalComponent>>) field(guide, c,
				"markingGuideItems");
		for (Map.Entry<BodyTube, List<ExternalComponent>> e : items.entrySet()) {
			StringBuilder b = new StringBuilder();
			for (ExternalComponent x : e.getValue()) {
				String k = x instanceof FinSet ? "F" : x instanceof TubeFinSet ? "T" : x instanceof LaunchLug ? "L" : "B";
				b.append(" | ").append(k).append(':').append(x.getName());
			}
			p(label + " tube \"" + e.getKey().getName() + "\" r=" + e.getKey().getOuterRadius() + b);
		}
	}

	static void section(String name, Rocket rocket) throws Exception {
		int passes = settle(rocket);
		p("==== " + name + " (settle passes " + passes + ")");
		FinMarkingGuide java = new FinMarkingGuide(rocket);
		p("JAVA size=" + java.getWidth() + "x" + java.getHeight());
		guides("JAVA", java, FinMarkingGuide.class);
		List<String> rec = new ArrayList<>();
		java.paintComponent(new RecordingGraphics(rec));
		for (String s : rec) {
			p("  " + s);
		}
		FixedFinMarkingGuide fixed = new FixedFinMarkingGuide(rocket);
		p("FIXED size=" + fixed.getWidth() + "x" + fixed.getHeight());
		guides("FIXED", fixed, FixedFinMarkingGuide.class);
		rec.clear();
		fixed.paintComponent(new RecordingGraphics(rec));
		for (String s : rec) {
			p("  " + s);
		}
	}

	static OpenRocketDocument newDoc(String name) {
		OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
		doc.getRocket().setName(name);
		return doc;
	}

	static void synthetic() throws Exception {
		// The print-templates scout's "edge-fins": canted trapezoidal fins with a tab, a lug and a rail button, and
		// tube fins on a second tube.
		{
			OpenRocketDocument doc = newDoc("edge-fins");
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
			p("edge-fins lug angle=" + lug.getAngleOffset() + " button angle=" + button.getAngleOffset()
					+ " fins base=" + fins.getBaseRotation() + " cant=" + fins.getCantAngle() + " length="
					+ fins.getLength() + " tf base=" + tf.getBaseRotation());
			section("edge-fins", doc.getRocket());
		}
		// The scout's "fmg-three-tubes": three finned tubes, the first wider than the second.
		{
			OpenRocketDocument doc = newDoc("fmg-three-tubes");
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
			section("fmg-three-tubes", doc.getRocket());
		}
		// P3's "fmg-attachments": fins on a transition (no body tube above them), a tube with a lug alone, a pod's
		// finned body inside a finned tube, negatively canted fins, a single fin.
		{
			OpenRocketDocument doc = newDoc("fmg-attachments");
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
			info.openrocket.core.rocketcomponent.FreeformFinSet tailFins = new info.openrocket.core.rocketcomponent.FreeformFinSet();
			tailFins.setName("boattail fins");
			boattail.addChild(tailFins);
			p("fmg-attachments lug angle=" + lug.getAngleOffset() + " button=" + button.getAngleOffset()
					+ " podFin base=" + podFin.getBaseRotation() + " cant=" + mainFins.getCantAngle());
			section("fmg-attachments", doc.getRocket());
		}
	}

	static void bootstrap() throws Exception {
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
