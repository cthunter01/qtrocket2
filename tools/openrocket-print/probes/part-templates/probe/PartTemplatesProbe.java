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
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.ClusterConfiguration;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.print.AbstractPrintable;
import info.openrocket.swing.gui.print.PrintableCenteringRing;
import info.openrocket.swing.gui.print.PrintableFinSet;
import info.openrocket.swing.gui.print.PrintableNoseCone;
import info.openrocket.swing.gui.print.PrintableTransition;
import info.openrocket.swing.gui.print.components.Rule;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

/**
 * OpenRocket's nose cone, transition, centering ring and fin templates and the rule (Milestone 8 run 1, part P2), of
 * the designs the C++ tests use, before and after they are settled as the golden harness settles them
 * (AutomaticDimensions.settle()), in the notation of the print-templates scout's probe (../shared/RecordingGraphics;
 * 4 decimals, or Double.toString with -Dprobe.full): the rule at the top and at the bottom, six examples, the
 * transitions of three test designs and of two of OpenRocket's test rockets, and two synthetic nose cones at a print
 * offset (OpenRocket bugs 195 and 196). A centering ring's holes come in the order of their drawing calls' text, as
 * OpenRocket draws them in a HashSet's order, which follows identity hashes. tests/core/print/RuleTests.cpp,
 * PrintableNoseConeTests.cpp, PrintableTransitionTests.cpp and print_templates_examples_tests.cpp pin what it
 * prints.
 */
public class PartTemplatesProbe {

	/** The designs, relative to the repository. */
	static final String[] DESIGNS = {"data/examples/A simple model rocket.ork", "data/examples/Clustered motors.ork",
			"data/examples/Airstart timing.ork", "data/examples/Pods--airframes and winglets.ork",
			"data/examples/Two stage high power rocket.ork", "data/examples/Dual parachute deployment.ork",
			"tests/data/ork/v1.6-boosted-dart.ork", "tests/data/ork/v1.8-logo-rocket.ork",
			"tests/data/ork/v1.6-apocd.ork"};

	public static void main(String[] args) throws Exception {
		bootstrap();
		String repo = System.getProperty("qtrocket.repo");
		p("== RULE");
		for (Rule.Orientation o : Rule.Orientation.values()) {
			Rule r = new Rule(o);
			List<String> rec = new ArrayList<>();
			r.paintComponent(new RecordingGraphics(rec));
			p("Rule " + o + " size=" + r.getWidth() + "x" + r.getHeight() + " calls=" + rec.size());
			for (String s : rec) {
				p("  " + s);
			}
			r.setPrintOffset(256, 221);
			rec.clear();
			r.paintComponent(new RecordingGraphics(rec));
			p("Rule " + o + " at 256,221: first " + rec.get(0) + " | last " + rec.get(rec.size() - 1));
		}
		for (String f : DESIGNS) {
			File file = new File(repo, f);
			OpenRocketDocument doc = new GeneralRocketLoader(file).load();
			section(file.getName(), doc.getRocket());
		}
		section("testrocket makeFalcon9Heavy", TestRockets.makeFalcon9Heavy());
		section("testrocket makeBeta", TestRockets.makeBeta());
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

	static void collect(List<RocketComponent> children, List<RocketComponent> out, Class<?> kind, boolean noseCones) {
		for (RocketComponent c : children) {
			if (kind == Transition.class) {
				if (c instanceof NoseCone) {
					if (noseCones) {
						out.add(c);
					}
					continue;
				} else if (c instanceof Transition && !noseCones) {
					out.add(c);
					continue;
				}
			} else if (kind.isInstance(c)) {
				out.add(c);
				continue;
			}
			if (c.getChildCount() > 0) {
				collect(c.getChildren(), out, kind, noseCones);
			}
		}
	}

	@SuppressWarnings("unchecked")
	static List<InnerTube> findMotorMount(CenteringRing ring) throws Exception {
		Method m = info.openrocket.swing.gui.print.visitor.CenteringRingStrategy.class.getDeclaredMethod("findMotorMount",
				CenteringRing.class);
		m.setAccessible(true);
		Object strategy = new info.openrocket.swing.gui.print.visitor.CenteringRingStrategy(null, null, null, null);
		return (List<InnerTube>) m.invoke(strategy, ring);
	}

	static void dump(String kind, RocketComponent c, AbstractPrintable<?> pr, int offsetX, int offsetY) throws Exception {
		p(kind + " \"" + c.getName() + "\" size=" + pr.getWidth() + "x" + pr.getHeight()
				+ (offsetX != 0 || offsetY != 0 ? " at " + offsetX + "," + offsetY : ""));
		if (pr instanceof PrintableTransition) {
			p("  theta=" + field(pr, PrintableTransition.class, "theta") + " center="
					+ field(pr, PrintableTransition.class, "circleCenterX") + ","
					+ field(pr, PrintableTransition.class, "circleCenterY") + " tick3X="
					+ field(pr, PrintableTransition.class, "tick3X") + " tick4X="
					+ field(pr, PrintableTransition.class, "tick4X"));
		} else if (pr instanceof PrintableNoseCone) {
			p("  xOffset=" + field(pr, PrintableNoseCone.class, "xOffset"));
		} else if (pr instanceof PrintableFinSet) {
			p("  minX=" + field(pr, PrintableFinSet.class, "minX") + " minY=" + field(pr, PrintableFinSet.class, "minY"));
		}
		pr.setPrintOffset(offsetX, offsetY);
		List<String> rec = new ArrayList<>();
		pr.paintComponent(new RecordingGraphics(rec));
		if (pr instanceof PrintableCenteringRing) {
			rec = inHoleOrder(rec);
		}
		for (String s : rec) {
			p("  " + s);
		}
	}

	/**
	 * A centering ring's calls with its holes' in the order of their text: the disc's fill and outline, then per hole
	 * a fill, an outline and the cross's two lines (PrintableCenteringRing.draw()).
	 */
	static List<String> inHoleOrder(List<String> calls) {
		if (calls.size() < 2 || (calls.size() - 2) % 4 != 0) {
			throw new IllegalStateException("not a centering ring's calls: " + calls);
		}
		List<List<String>> holes = new ArrayList<>();
		for (int i = 2; i < calls.size(); i += 4) {
			holes.add(calls.subList(i, i + 4));
		}
		holes.sort((a, b) -> String.join("\n", a).compareTo(String.join("\n", b)));
		List<String> sorted = new ArrayList<>(calls.subList(0, 2));
		for (List<String> hole : holes) {
			sorted.addAll(hole);
		}
		return sorted;
	}

	static void templates(Rocket rocket) throws Exception {
		List<RocketComponent> cones = new ArrayList<>();
		collect(rocket.getChildren(), cones, Transition.class, true);
		for (RocketComponent t : cones) {
			dump("NOSECONE", t, new PrintableNoseCone((NoseCone) t), 0, 0);
		}
		List<RocketComponent> trans = new ArrayList<>();
		collect(rocket.getChildren(), trans, Transition.class, false);
		for (RocketComponent t : trans) {
			dump("TRANSITION", t, new PrintableTransition((Transition) t), 0, 0);
		}
		List<RocketComponent> rings = new ArrayList<>();
		collect(rocket.getChildren(), rings, CenteringRing.class, false);
		for (RocketComponent r : rings) {
			List<InnerTube> mounts = findMotorMount((CenteringRing) r);
			List<String> names = new ArrayList<>();
			for (InnerTube it : mounts) {
				names.add(it.getName());
			}
			p("RING \"" + r.getName() + "\" mounts=" + names);
			dump("RING", r, PrintableCenteringRing.create((CenteringRing) r, mounts), 0, 0);
		}
		List<RocketComponent> fins = new ArrayList<>();
		collect(rocket.getChildren(), fins, FinSet.class, false);
		for (RocketComponent f : fins) {
			dump("FINSET", f, new PrintableFinSet((FinSet) f), 0, 0);
		}
	}

	static void section(String name, Rocket rocket) throws Exception {
		p("");
		p("==== " + name + " UNSETTLED");
		templates(rocket);
		int passes = settle(rocket);
		p("==== " + name + " SETTLED passes=" + passes);
		templates(rocket);
	}

	static void synthetic() throws Exception {
		OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
		AxialStage stage = doc.getRocket().getStage(0);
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
		p("");
		p("==== synthetic nose cones at an offset");
		dump("NOSECONE", wide, new PrintableNoseCone(wide), 218, 21);
		dump("NOSECONE", tail, new PrintableNoseCone(tail), 21, 435);
		p("tail fore radius=" + tail.getForeRadius() + " aft=" + tail.getAftRadius() + " foreShoulderR="
				+ tail.getForeShoulderRadius() + " foreShoulderL=" + tail.getForeShoulderLength());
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
