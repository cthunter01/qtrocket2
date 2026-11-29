package probe;

import java.awt.Component;
import java.awt.Container;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

import javax.swing.AbstractButton;
import javax.swing.JCheckBox;
import javax.swing.JTabbedPane;
import javax.swing.SwingUtilities;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.AppearanceBuilder;
import info.openrocket.core.appearance.Decal;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.*;
import info.openrocket.core.startup.Application;
import info.openrocket.core.startup.ExceptionHandler;
import info.openrocket.core.util.ORColor;
import info.openrocket.swing.gui.configdialog.AppearancePanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;

/**
 * Milestone 5 run 2, part A1 (from the M5 appearance scout's AppearanceProbe): what OpenRocket's Appearance tab
 * (AppearancePanel, its "3D Appearance" part) does to the components it edits, headless (the panel is a JPanel; no
 * window is made), on OpenRocket's core with ServicesForTesting and SwingPreferences of a fresh store under FlatLaf
 * Light. Multi-component edits are made as ComponentConfigDialog makes them: the others are config listeners of the
 * main component. The appearance builders of the panel (its private fields ab and insideAb, with their config
 * listeners' builders) are read by reflection; the panel's setters are those of its fields' models (the builder's
 * setters) and its "Use default appearance" check boxes (doClick()). An appearance is printed as its paint (RGBA),
 * shine and opacityAffectsTexture, with its decal's image name, rotation, edge mode, center, offset and scale.
 * tests/gui/binding/AppearanceEditingTests.cpp pins what it prints by hand (binding/AppearanceEditing, with
 * OpenRocket bugs 59 and 60 fixed and the per-component edits of the user's decision U3).
 */
public final class AppearanceEditingProbe {

	static final List<String> errors = new ArrayList<>();

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(WatchService.class).to(WatchServiceImpl.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swing),
				new PluginModule()));
		Application.setExceptionHandler(new ExceptionHandler() {
			@Override
			public void handleErrorCondition(String message) {
				errors.add("message: " + message);
			}

			@Override
			public void handleErrorCondition(String message, Throwable exception) {
				errors.add("message+exception: " + message + " / " + exception);
			}

			@Override
			public void handleErrorCondition(Throwable exception) {
				errors.add("exception: " + exception);
			}

			@Override
			public void uncaughtException(Thread t, Throwable e) {
				errors.add("uncaught: " + e);
			}
		});
		UITheme.Themes.LIGHT.applyTheme();

		seeding();
		multiEditSeeding();
		multiEditSetters();
		multiEditInsideSetter();
		multiEditUseDefault();
		multiEditUseDefaultOfTheMainsDefault();
		insideUseDefault();
		multiEditOpenFlags();
		System.out.println("errors reported: " + errors);
		System.exit(0);
	}

	// ------------------------------------------------------------------------------------------ helpers

	static String color(ORColor c) {
		return c == null ? "null" : c.getRed() + "," + c.getGreen() + "," + c.getBlue() + "," + c.getAlpha();
	}

	static String app(Appearance a) {
		if (a == null) {
			return "null";
		}
		StringBuilder sb = new StringBuilder("[paint=").append(color(a.getPaint()));
		sb.append(" shine=").append(a.getShine()).append(" oat=").append(a.isOpacityAffectsTexture());
		Decal d = a.getTexture();
		if (d != null) {
			sb.append(" decal='").append(d.getImage().getName()).append("' rot=").append(d.getRotation()).append(' ')
					.append(d.getEdgeMode().name()).append(" center=").append(d.getCenter().getX()).append(',')
					.append(d.getCenter().getY()).append(" offset=").append(d.getOffset().getX()).append(',')
					.append(d.getOffset().getY()).append(" scale=").append(d.getScale().getX()).append(',')
					.append(d.getScale().getY());
		}
		return sb.append(']').toString();
	}

	/** What the panel's fields show of builder b: its appearance, image and transformations. */
	static String fields(AppearanceBuilder b) {
		return app(b.getAppearance()) + " image=" + (b.getImage() == null ? "null" : "'" + b.getImage().getName() + "'")
				+ " scaleX=" + b.getScaleX() + " scaleY=" + b.getScaleY() + " offsetU=" + b.getOffsetU() + " offsetV="
				+ b.getOffsetV() + " rotation=" + b.getRotation() + " opacity=" + b.getOpacity() + " edge="
				+ b.getEdgeMode().name();
	}

	static Appearance painted(int red, int green, int blue) {
		AppearanceBuilder b = new AppearanceBuilder();
		b.setPaint(new ORColor(red, green, blue));
		return b.getAppearance();
	}

	static Appearance paintedWithShine(int red, int green, int blue, double shine) {
		AppearanceBuilder b = new AppearanceBuilder();
		b.setPaint(new ORColor(red, green, blue));
		b.setShine(shine);
		return b.getAppearance();
	}

	static InsideColorComponentHandler handler(RocketComponent c) {
		return ((InsideColorComponent) c).getInsideColorComponentHandler();
	}

	static String inside(RocketComponent c) {
		return c instanceof InsideColorComponent ? app(handler(c).getInsideAppearance()) : "-";
	}

	static String flags(RocketComponent c) {
		return "separate=" + handler(c).isSeparateInsideOutside() + " edgesInside=" + handler(c).isEdgesSameAsInside();
	}

	/** Each component's outside and inside appearance, the others first and the main one last. */
	static void components(String step, RocketComponent... cs) {
		System.out.println(step + ":");
		for (RocketComponent c : cs) {
			System.out.println("  " + c.getClass().getSimpleName() + " outside=" + app(c.getAppearance()) + " inside="
					+ inside(c));
		}
	}

	/** A document of a new rocket whose stage holds a body tube with the components that go into one. */
	static OpenRocketDocument docWith(RocketComponent... cs) {
		OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
		AxialStage stage = (AxialStage) doc.getRocket().getChild(0);
		BodyTube body = new BodyTube();
		stage.addChild(body);
		for (RocketComponent c : cs) {
			if (c instanceof ExternalComponent && !(c instanceof FinSet) && !(c instanceof LaunchLug)
					&& !(c instanceof RailButton) && !(c instanceof TubeFinSet)) {
				stage.addChild(c);
			} else {
				body.addChild(c);
			}
		}
		return doc;
	}

	/** The panel of main, with others as its config listeners (ComponentConfigDialog's multi-component edit). */
	static AppearancePanel panel(OpenRocketDocument doc, RocketComponent main, RocketComponent... others) {
		for (RocketComponent other : others) {
			main.addConfigListener(other);
		}
		return new AppearancePanel(doc, main, null, new ArrayList<>());
	}

	static void close(AppearancePanel p, RocketComponent main) {
		p.clearConfigListeners();
		p.invalidateMe();
		main.clearConfigListeners();
	}

	static Object field(AppearancePanel p, String name) throws ReflectiveOperationException {
		Field f = AppearancePanel.class.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(p);
	}

	static AppearanceBuilder builder(AppearancePanel p, String name) throws ReflectiveOperationException {
		return (AppearanceBuilder) field(p, name);
	}

	/** The builders of a section (ab or insideAb): the config listeners' and the panel's own. */
	static void builders(AppearancePanel p, String name) throws ReflectiveOperationException {
		AppearanceBuilder b = builder(p, name);
		for (Map.Entry<RocketComponent, AppearanceBuilder> e : b.getConfigListeners().entrySet()) {
			System.out.println("  " + name + " of " + e.getKey().getClass().getSimpleName() + ": "
					+ fields(e.getValue()));
		}
		System.out.println("  " + name + ": " + fields(b));
	}

	static List<Component> all(Container root) {
		List<Component> out = new ArrayList<>();
		for (Component c : root.getComponents()) {
			out.add(c);
			if (c instanceof Container) {
				out.addAll(all((Container) c));
			}
		}
		return out;
	}

	/** The "Use default appearance" check boxes: the outside section's, then the inside one's (its tab). */
	static List<AbstractButton> useDefaultBoxes(AppearancePanel p) {
		String text = Application.getTranslator().get("AppearanceCfg.lbl.Usedefault");
		List<AbstractButton> boxes = new ArrayList<>();
		for (Component c : all(p)) {
			if (c instanceof JCheckBox && text.equals(((JCheckBox) c).getText())) {
				boxes.add((AbstractButton) c);
			}
		}
		JTabbedPane tabs = null;
		for (Component c : all(p)) {
			if (c instanceof JTabbedPane) {
				tabs = (JTabbedPane) c;
			}
		}
		if (tabs != null && boxes.size() == 2) {
			Container insidePanel = (Container) tabs.getComponentAt(1);
			if (SwingUtilities.isDescendingFrom(boxes.get(0), insidePanel)) {
				boxes.add(boxes.remove(0));
			}
		}
		return boxes;
	}

	// ---------------------------------------------------------------------------------------- scenarios

	/** The builders of one component's panel: none, an outside appearance only, both. */
	static void seeding() throws Exception {
		System.out.println("== seeding");
		RocketComponent[] cs = { new BodyTube(), new TrapezoidFinSet(), new MassComponent() };
		for (RocketComponent c : cs) {
			OpenRocketDocument doc = docWith(c);
			AppearancePanel p = panel(doc, c);
			System.out.println(c.getClass().getSimpleName() + " without appearances:");
			builders(p, "ab");
			System.out.println("  previousUserSelectedAppearance: " + app((Appearance) field(p, "previousUserSelectedAppearance")));
			if (c instanceof InsideColorComponent) {
				builders(p, "insideAb");
				System.out.println("  previousUserSelectedInsideAppearance: "
						+ app((Appearance) field(p, "previousUserSelectedInsideAppearance")));
			}
			close(p, c);
		}
		BodyTube c = new BodyTube();
		OpenRocketDocument doc = docWith(c);
		c.setAppearance(paintedWithShine(9, 9, 9, 0.7));
		AppearancePanel p = panel(doc, c);
		System.out.println("BodyTube with an outside appearance (9,9,9 shine 0.7) only:");
		builders(p, "ab");
		builders(p, "insideAb");
		close(p, c);
	}

	/** The builders of a multi-component edit: a body tube without an appearance with two others. */
	static void multiEditSeeding() throws Exception {
		System.out.println("== multi-edit seeding");
		BodyTube main = new BodyTube();
		TrapezoidFinSet fins = new TrapezoidFinSet();
		LaunchLug lug = new LaunchLug();
		OpenRocketDocument doc = docWith(main, fins, lug);
		fins.setAppearance(painted(7, 7, 7));
		handler(lug).setInsideAppearance(painted(5, 5, 5));
		AppearancePanel p = panel(doc, main, fins, lug);
		builders(p, "ab");
		builders(p, "insideAb");
		components("after open", fins, lug, main);
		close(p, main);
	}

	/** The fields' setters in a multi-component edit (the builder's setters, as the fields' models call them). */
	static void multiEditSetters() throws Exception {
		System.out.println("== multi-edit setters");
		BodyTube main = new BodyTube();
		TrapezoidFinSet fins = new TrapezoidFinSet();
		LaunchLug lug = new LaunchLug();
		OpenRocketDocument doc = docWith(main, fins, lug);
		main.setAppearance(painted(9, 9, 9));
		fins.setAppearance(painted(7, 7, 7));
		AppearancePanel p = panel(doc, main, fins, lug);
		AppearanceBuilder ab = builder(p, "ab");
		ab.setShine(0.5);
		components("after setShine(0.5)", fins, lug, main);
		ab.setOpacity(0.5);
		components("after setOpacity(0.5)", fins, lug, main);
		ab.setPaint(new ORColor(1, 2, 3));
		components("after setPaint(1,2,3)", fins, lug, main);
		close(p, main);
	}

	/** The inside section's setter in a multi-component edit of InsideColorComponents with their own shines. */
	static void multiEditInsideSetter() throws Exception {
		System.out.println("== multi-edit inside setter");
		BodyTube main = new BodyTube();
		LaunchLug lug = new LaunchLug();
		OpenRocketDocument doc = docWith(main, lug);
		handler(main).setInsideAppearance(paintedWithShine(9, 9, 9, 0.3));
		handler(lug).setInsideAppearance(paintedWithShine(7, 7, 7, 0.8));
		handler(main).setSeparateInsideOutside(true);
		handler(lug).setSeparateInsideOutside(true);
		AppearancePanel p = panel(doc, main, lug);
		builder(p, "insideAb").setPaint(new ORColor(4, 5, 6));
		components("after the inside setPaint(4,5,6)", lug, main);
		builders(p, "insideAb");
		close(p, main);
	}

	/** "Use default appearance" ticked and unticked in a multi-component edit (OpenRocket bug 59). */
	static void multiEditUseDefault() throws Exception {
		System.out.println("== multi-edit Use default appearance");
		BodyTube main = new BodyTube();
		TrapezoidFinSet other = new TrapezoidFinSet();
		OpenRocketDocument doc = docWith(main, other);
		main.setAppearance(painted(9, 9, 9));
		other.setAppearance(painted(7, 7, 7));
		AppearancePanel p = panel(doc, main, other);
		AbstractButton useDefault = useDefaultBoxes(p).get(0);
		System.out.println("box before: " + useDefault.isSelected());
		useDefault.doClick();
		components("after ticking", other, main);
		builders(p, "ab");
		useDefault.doClick();
		components("after unticking", other, main);
		close(p, main);
	}

	/** The same where the main component uses its default and the other has its own appearance. */
	static void multiEditUseDefaultOfTheMainsDefault() throws Exception {
		System.out.println("== multi-edit Use default appearance, the main component without an appearance");
		BodyTube main = new BodyTube();
		TrapezoidFinSet other = new TrapezoidFinSet();
		OpenRocketDocument doc = docWith(main, other);
		other.setAppearance(painted(7, 7, 7));
		AppearancePanel p = panel(doc, main, other);
		AbstractButton useDefault = useDefaultBoxes(p).get(0);
		System.out.println("box before: " + useDefault.isSelected());
		useDefault.doClick();
		components("after unticking", other, main);
		useDefault.doClick();
		components("after ticking", other, main);
		close(p, main);
	}

	/** "Use default appearance" of the Inside tab (OpenRocket bug 60). */
	static void insideUseDefault() throws Exception {
		System.out.println("== Use default appearance on the Inside tab");
		BodyTube c = new BodyTube();
		OpenRocketDocument doc = docWith(c);
		c.setAppearance(painted(9, 9, 9));
		handler(c).setInsideAppearance(painted(7, 7, 7));
		handler(c).setSeparateInsideOutside(true);
		AppearancePanel p = panel(doc, c);
		List<AbstractButton> boxes = useDefaultBoxes(p);
		System.out.println("boxes: " + boxes.size());
		boxes.get(1).doClick();
		components("after ticking the inside box", c);
		System.out.println("  outside box selected: " + boxes.get(0).isSelected() + ", " + flags(c));
		boxes.get(1).doClick();
		components("after unticking it", c);
		close(p, c);
	}

	/** The inside flags of the others when a multi-component edit opens (AppearancePanel.java:546-547). */
	static void multiEditOpenFlags() throws Exception {
		System.out.println("== multi-edit inside flags on open");
		BodyTube main = new BodyTube();
		LaunchLug lug = new LaunchLug();
		TrapezoidFinSet fins = new TrapezoidFinSet();
		OpenRocketDocument doc = docWith(main, lug, fins);
		handler(main).setSeparateInsideOutside(true);
		handler(main).setEdgesSameAsInside(true);
		handler(fins).setEdgesSameAsInside(true);
		System.out.println("before: LaunchLug " + flags(lug) + "; TrapezoidFinSet " + flags(fins) + "; BodyTube "
				+ flags(main));
		AppearancePanel p = panel(doc, main, lug, fins);
		System.out.println("after open: LaunchLug " + flags(lug) + "; TrapezoidFinSet " + flags(fins) + "; BodyTube "
				+ flags(main));
		close(p, main);
		BodyTube main2 = new BodyTube();
		LaunchLug lug2 = new LaunchLug();
		OpenRocketDocument doc2 = docWith(main2, lug2);
		handler(lug2).setSeparateInsideOutside(true);
		handler(lug2).setEdgesSameAsInside(true);
		System.out.println("before: LaunchLug " + flags(lug2) + "; BodyTube " + flags(main2));
		AppearancePanel p2 = panel(doc2, main2, lug2);
		System.out.println("after open: LaunchLug " + flags(lug2) + "; BodyTube " + flags(main2));
		close(p2, main2);
	}
}
