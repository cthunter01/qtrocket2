package probe;

import java.awt.Color;
import java.awt.Component;
import java.awt.image.BufferedImage;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;

import javax.imageio.ImageIO;
import javax.swing.JCheckBox;
import javax.swing.JComponent;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JSpinner;
import javax.swing.JTextField;
import javax.swing.SpinnerNumberModel;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import net.miginfocom.swing.MigLayout;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.core.startup.ExceptionHandler;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.configdialog.TextureCreationDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.util.TextureCreationService;
import info.openrocket.swing.gui.util.TextureCreationService.TextureGenerationException;
import info.openrocket.swing.gui.util.TextureCreationService.TextureGenerationResult;

/**
 * Milestone 5 run 2, part A5: OpenRocket's Create texture of the Appearance tab, headless on OpenRocket's core with
 * ServicesForTesting and SwingPreferences of a fresh store under FlatLaf Light: what TextureCreationService
 * (swing gui/util/TextureCreationService.java) makes for components of every supported class (the image's size,
 * with the unrounded sizes in pixels, and the size in metres) and the messages of its refusals; the opaque pixels
 * of fin outlines (counted only: QtRocket's rasterizer is not Java's, and its tests check Java's relations alone);
 * TextureCreationDialog's (swing gui/configdialog/TextureCreationDialog.java) private slugifyFileName() and
 * defaultFileName() by reflection; the dialog's panel (never shown: JOptionPane needs a display) walked by
 * reflection over fresh and stored preferences, and with the outline box clicked; a texture written and read back;
 * and the texts of the keys. tests/gui/util/TextureCreationServiceTests.cpp and
 * tests/gui/dialogs/TextureCreationDialogTests.cpp pin what it prints by hand.
 */
public final class TextureCreationProbe {

	static final List<String> errors = new ArrayList<>();
	static final double DPI = 300d;

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
				bind(ThrustCurveMotorSetDatabase.class).toInstance(new ThrustCurveMotorSetDatabase());
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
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
				errors.add("message+exception: " + message + " / " + exception.getClass().getSimpleName());
			}

			@Override
			public void handleErrorCondition(Throwable exception) {
				errors.add("exception: " + exception.getClass().getSimpleName());
			}

			@Override
			public void uncaughtException(Thread t, Throwable e) {
				errors.add("uncaught: " + e);
			}
		});
		UITheme.Themes.LIGHT.applyTheme();

		dimensions();
		refusals();
		outlines();
		slugs();
		defaultFileNames();
		dialogs();
		written();
		texts();
		System.out.println("errors reported: " + errors);
		System.exit(0);
	}

	// ------------------------------------------------------------------------------------------ helpers

	static String hex(double d) {
		return Double.toString(d) + " (" + Double.toHexString(d) + ")";
	}

	static void size(String what, RocketComponent c, boolean inside, double dpi) {
		try {
			TextureGenerationResult r = new TextureCreationService().generateTextureImage(c, inside, dpi, false);
			double scale = dpi / 0.0254d;
			System.out.println(what + ": " + r.getImage().getWidth() + " x " + r.getImage().getHeight()
					+ " px; metres " + hex(r.getWidthMeters()) + " x " + hex(r.getHeightMeters()) + "; dpi "
					+ r.getDpi() + "; unrounded " + (r.getWidthMeters() * scale) + " x "
					+ (r.getHeightMeters() * scale) + "; type " + r.getImage().getType());
		} catch (TextureGenerationException e) {
			System.out.println(what + ": TextureGenerationException: " + e.getMessage());
		}
	}

	static TrapezoidFinSet junitFins() {
		TrapezoidFinSet finSet = new TrapezoidFinSet();
		finSet.setHeight(0.15);
		finSet.setRootChord(0.2);
		finSet.setTipChord(0.12);
		finSet.setSweep(0.05);
		return finSet;
	}

	static int opaque(BufferedImage image) {
		int count = 0;
		for (int x = 0; x < image.getWidth(); x++) {
			for (int y = 0; y < image.getHeight(); y++) {
				if ((image.getRGB(x, y) >>> 24) != 0) {
					count++;
				}
			}
		}
		return count;
	}

	static String firstOpaque(BufferedImage image) {
		for (int x = 0; x < image.getWidth(); x++) {
			for (int y = 0; y < image.getHeight(); y++) {
				int pixel = image.getRGB(x, y);
				if ((pixel >>> 24) != 0) {
					return "(" + x + "," + y + ") " + Integer.toHexString(pixel);
				}
			}
		}
		return "none";
	}

	static boolean mirrored(BufferedImage a, BufferedImage b) {
		if (a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight()) {
			return false;
		}
		for (int x = 0; x < a.getWidth(); x++) {
			for (int y = 0; y < a.getHeight(); y++) {
				if (a.getRGB(x, y) != b.getRGB(a.getWidth() - 1 - x, y)) {
					return false;
				}
			}
		}
		return true;
	}

	static String escaped(String text) {
		StringBuilder sb = new StringBuilder("'");
		for (char ch : text.toCharArray()) {
			if (ch < 0x20 || ch > 0x7e) {
				sb.append(String.format("\\u%04X", (int) ch));
			} else {
				sb.append(ch);
			}
		}
		return sb.append("'").toString();
	}

	static Object field(Object target, String name) throws Exception {
		Field f = target.getClass().getDeclaredField(name);
		f.setAccessible(true);
		return f.get(target);
	}

	static String color(Color c) {
		return c == null ? "null" : c.getRed() + "," + c.getGreen() + "," + c.getBlue() + "," + c.getAlpha();
	}

	// ------------------------------------------------------------------------------------------ sections

	static void dimensions() {
		System.out.println("== dimensions");
		// The JUnit test's body tubes.
		BodyTube tube = new BodyTube();
		tube.setLength(0.5);
		tube.setOuterRadius(0.05);
		size("body tube 0.5/0.05 outside", tube, false, DPI);
		BodyTube inner = new BodyTube();
		inner.setLength(0.4);
		inner.setOuterRadius(0.06);
		inner.setThickness(0.005);
		size("body tube 0.4/0.06/0.005 inside", inner, true, DPI);
		size("body tube 0.4/0.06/0.005 outside", inner, false, DPI);
		BodyTube small = new BodyTube();
		small.setLength(0.3);
		small.setOuterRadius(0.0124);
		small.setThickness(0.0005);
		for (double dpi : new double[] { 10, 72, 96, 150, 600 }) {
			size("body tube 0.3/0.0124/0.0005 outside at " + dpi, small, false, dpi);
			size("body tube 0.3/0.0124/0.0005 inside at " + dpi, small, true, dpi);
		}
		size("body tube 0.3/0.0124/0.0005 outside at 15.5", small, false, 15.5);

		NoseCone nose = new NoseCone();
		nose.setShapeType(Transition.Shape.OGIVE);
		nose.setLength(0.15);
		nose.setAftRadiusAutomatic(false);
		nose.setAftRadius(0.025);
		nose.setThickness(0.002);
		size("nose cone ogive 0.15/0.025/0.002 outside", nose, false, 100);
		size("nose cone ogive 0.15/0.025/0.002 inside", nose, true, 100);
		nose.setFilled(true);
		size("nose cone ogive filled inside", nose, true, 100);

		Transition transition = new Transition();
		transition.setShapeType(Transition.Shape.CONICAL);
		transition.setLength(0.06);
		transition.setForeRadiusAutomatic(false);
		transition.setAftRadiusAutomatic(false);
		transition.setForeRadius(0.03);
		transition.setAftRadius(0.02);
		transition.setThickness(0.003);
		size("transition conical 0.06 fore 0.03 aft 0.02 outside", transition, false, 200);
		size("transition conical 0.06 fore 0.03 aft 0.02 inside", transition, true, 200);
		Transition haack = new Transition();
		haack.setShapeType(Transition.Shape.HAACK);
		haack.setShapeParameter(0.333);
		haack.setLength(0.08);
		haack.setForeRadiusAutomatic(false);
		haack.setAftRadiusAutomatic(false);
		haack.setForeRadius(0.015);
		haack.setAftRadius(0.035);
		size("transition haack 0.333 0.08 fore 0.015 aft 0.035 outside", haack, false, 300);

		InnerTube innerTube = new InnerTube();
		innerTube.setLength(0.07);
		innerTube.setOuterRadius(0.012);
		innerTube.setThickness(0.0005);
		size("inner tube 0.07/0.012 outside", innerTube, false, DPI);
		size("inner tube 0.07/0.012 inside", innerTube, true, DPI);

		TubeCoupler coupler = new TubeCoupler();
		coupler.setLength(0.06);
		coupler.setOuterRadiusAutomatic(false);
		coupler.setOuterRadius(0.024);
		coupler.setThickness(0.001);
		size("tube coupler 0.06/0.024 outside", coupler, false, 120);
		size("tube coupler 0.06/0.024 inside", coupler, true, 120);

		size("trapezoid fin set (JUnit) outside", junitFins(), false, DPI);
		size("trapezoid fin set (JUnit) inside", junitFins(), true, DPI);
		TrapezoidFinSet pointed = new TrapezoidFinSet();
		pointed.setHeight(0.05);
		pointed.setRootChord(0.07);
		pointed.setTipChord(0);
		pointed.setSweep(0.07);
		size("trapezoid fin set without a tip chord", pointed, false, DPI);

		EllipticalFinSet elliptical = new EllipticalFinSet();
		elliptical.setLength(0.08);
		elliptical.setHeight(0.05);
		size("elliptical fin set 0.08/0.05", elliptical, false, DPI);

		FreeformFinSet freeform = new FreeformFinSet();
		freeform.setPoints(new CoordinateIF[] { new Coordinate(0, 0), new Coordinate(0.03, 0.06),
				new Coordinate(0.09, 0.06), new Coordinate(0.12, 0) });
		size("freeform fin set (0,0) (0.03,0.06) (0.09,0.06) (0.12,0)", freeform, false, 250);
		FreeformFinSet swept = new FreeformFinSet();
		swept.setPoints(new CoordinateIF[] { new Coordinate(0, 0), new Coordinate(0.08, 0.05),
				new Coordinate(0.1, 0.05), new Coordinate(0.06, 0) });
		size("freeform fin set (0,0) (0.08,0.05) (0.1,0.05) (0.06,0)", swept, false, 250);

		// A fin set on a body tube of a rocket: its root points are the body's.
		Rocket rocket = new Rocket();
		AxialStage stage = new AxialStage();
		rocket.addChild(stage);
		BodyTube body = new BodyTube();
		body.setLength(0.3);
		body.setOuterRadius(0.02);
		stage.addChild(body);
		TrapezoidFinSet mounted = junitFins();
		mounted.setCantAngle(0.1);
		body.addChild(mounted);
		StringBuilder points = new StringBuilder("fin set on a body tube, canted: points");
		for (CoordinateIF p : mounted.getFinPoints()) {
			points.append(" (").append(p.getX()).append(",").append(p.getY()).append(")");
		}
		System.out.println(points);
		size("fin set on a body tube, canted", mounted, false, DPI);
	}

	static void refusals() {
		System.out.println("== refusals");
		BodyTube tube = new BodyTube();
		tube.setLength(0.5);
		tube.setOuterRadius(0.05);
		size("dpi 0", tube, false, 0);
		size("dpi -10", tube, false, -10);
		BodyTube zeroLength = new BodyTube();
		zeroLength.setLength(0);
		zeroLength.setOuterRadius(0.05);
		size("body tube of length 0", zeroLength, false, DPI);
		BodyTube zeroRadius = new BodyTube();
		zeroRadius.setLength(0.3);
		zeroRadius.setOuterRadius(0);
		size("body tube of radius 0", zeroRadius, false, DPI);
		BodyTube filled = new BodyTube();
		filled.setLength(0.3);
		filled.setOuterRadius(0.02);
		filled.setFilled(true);
		size("filled body tube inside", filled, true, DPI);
		size("filled body tube outside", filled, false, DPI);
		InnerTube zeroInner = new InnerTube();
		zeroInner.setLength(0);
		zeroInner.setOuterRadius(0.01);
		size("inner tube of length 0", zeroInner, false, DPI);
		InnerTube zeroInnerRadius = new InnerTube();
		zeroInnerRadius.setLength(0.05);
		zeroInnerRadius.setOuterRadius(0);
		size("inner tube of radius 0", zeroInnerRadius, false, DPI);
		TrapezoidFinSet flat = new TrapezoidFinSet();
		flat.setHeight(0);
		flat.setRootChord(0.05);
		flat.setTipChord(0.03);
		flat.setSweep(0.01);
		size("trapezoid fin set of height 0", flat, false, DPI);
		size("parachute", new Parachute(), false, DPI);
		size("launch lug", new LaunchLug(), false, DPI);
		size("mass component", new MassComponent(), false, DPI);
		size("tube fin set", new TubeFinSet(), false, DPI);
		for (RocketComponent c : new RocketComponent[] { new BodyTube(), new NoseCone(), new Transition(),
				new InnerTube(), new TubeCoupler(), new TrapezoidFinSet(), new EllipticalFinSet(), new FreeformFinSet(),
				new Parachute(), new LaunchLug(), new TubeFinSet(), new MassComponent() }) {
			System.out.println("isComponentSupported(" + c.getClass().getSimpleName() + ") = "
					+ TextureCreationService.isComponentSupported(c));
		}
	}

	static void outlines() throws Exception {
		System.out.println("== outlines");
		TextureCreationService service = new TextureCreationService();
		BufferedImage none = service.generateTextureImage(junitFins(), false, DPI, false).getImage();
		System.out.println("outline off: opaque " + opaque(none));
		for (float width : new float[] { -1f, 0f, 1f, 2f, 5f, 50f }) {
			BufferedImage image = service.generateTextureImage(junitFins(), false, DPI, true, width).getImage();
			System.out.println("outline width " + width + ": opaque " + opaque(image) + ", first " + firstOpaque(image));
		}
		BufferedImage normal = service.generateTextureImage(junitFins(), false, DPI, true, 2f, false).getImage();
		BufferedImage mirror = service.generateTextureImage(junitFins(), false, DPI, true, 2f, true).getImage();
		System.out.println("mirrored is the left-right reflection: " + mirrored(normal, mirror) + "; same: "
				+ mirrored(normal, normal));
		BufferedImage colored = service.generateTextureImage(junitFins(), false, DPI, true, 2f, false,
				new Color(120, 10, 180, 255)).getImage();
		System.out.println("custom colour 120,10,180,255: first " + firstOpaque(colored));
		BufferedImage translucent = service.generateTextureImage(junitFins(), false, DPI, true, 2f, false,
				new Color(120, 10, 180, 100)).getImage();
		System.out.println("custom colour 120,10,180,100: first " + firstOpaque(translucent));
		BufferedImage nullColor = service.generateTextureImage(junitFins(), false, DPI, true, 2f, false, null)
				.getImage();
		System.out.println("null colour: first " + firstOpaque(nullColor));
		// A rectangle fin: every edge on the image's border, so the outline (its outer half) is outside.
		TrapezoidFinSet rectangle = new TrapezoidFinSet();
		rectangle.setHeight(0.05);
		rectangle.setRootChord(0.08);
		rectangle.setTipChord(0.08);
		rectangle.setSweep(0);
		BufferedImage rect = service.generateTextureImage(rectangle, false, DPI, true, 3f).getImage();
		System.out.println("rectangular fin " + rect.getWidth() + " x " + rect.getHeight() + ": opaque " + opaque(rect));
		BodyTube tube = new BodyTube();
		tube.setLength(0.1);
		tube.setOuterRadius(0.01);
		BufferedImage blank = service.generateTextureImage(tube, false, DPI, true, 5f).getImage();
		System.out.println("body tube with the outline asked: opaque " + opaque(blank));
	}

	static String slug(String text) throws Exception {
		TextureCreationDialog dialog = new TextureCreationDialog(null, new BodyTube());
		Method m = TextureCreationDialog.class.getDeclaredMethod("slugifyFileName", String.class);
		m.setAccessible(true);
		return (String) m.invoke(dialog, text);
	}

	static void slugs() throws Exception {
		System.out.println("== slugs");
		String[] names = { "Body tube", "Nose cone", "Trapezoidal fin set", "  Leading and trailing  ",
				"--Dashes--", "fin_set#2 (left)", "A.B.C", "UPPER lower 123", "\u00dcn\u00efc\u00f6d\u00e9 F\u00efn",
				"Stra\u00dfe", "\u00c5NGSTR\u00d6M", "\u212a\u212b", "\u0130stanbul", "\ufb01n", "\uff21\uff22",
				"\u65e5\u672c\u8a9e", "\u65e5\u672c\u8a9e 2", "\u00e6\u00f8", "\u00c7a\u00e7\u00e3o", "e\u0301\u0302",
				"\u1e9e", "\u0391\u03b2\u03b3", "Tab\tand\nnewline", "", " ", "-", "\ud83d\ude80 rocket \ud83d\ude80" };
		for (String name : names) {
			System.out.println(escaped(name) + " -> " + escaped(slug(name)));
		}
	}

	static String defaultFileName(RocketComponent c) throws Exception {
		TextureCreationDialog dialog = new TextureCreationDialog(null, c);
		return ((JTextField) field(dialog, "fileNameField")).getText();
	}

	static void defaultFileNames() throws Exception {
		System.out.println("== default file names");
		for (RocketComponent c : new RocketComponent[] { new BodyTube(), new NoseCone(), new Transition(),
				new InnerTube(), new TubeCoupler(), new TrapezoidFinSet(), new EllipticalFinSet(),
				new FreeformFinSet() }) {
			System.out.println(c.getClass().getSimpleName() + " " + escaped(c.getName()) + " -> "
					+ escaped(defaultFileName(c)));
		}
		for (String name : new String[] { "My Tube!", "\u65e5\u672c\u8a9e", "\u0001", "  ", "\u00c9tage 1" }) {
			BodyTube tube = new BodyTube();
			tube.setName(name);
			System.out.println("body tube named " + escaped(name) + " (getName " + escaped(tube.getName()) + ") -> "
					+ escaped(defaultFileName(tube)));
		}
	}

	static String walkLine(JPanel panel, Component c) {
		Object constraint = ((MigLayout) panel.getLayout()).getComponentConstraints(c);
		String common = " enabled=" + c.isEnabled() + " constraint='" + constraint + "' tooltip="
				+ (c instanceof JComponent ? escaped(String.valueOf(((JComponent) c).getToolTipText())) : "-");
		if (c instanceof JLabel) {
			return "LABEL '" + ((JLabel) c).getText() + "'" + common;
		}
		if (c instanceof JSpinner) {
			JSpinner spinner = (JSpinner) c;
			SpinnerNumberModel model = (SpinnerNumberModel) spinner.getModel();
			JTextField text = ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField();
			return "SPINNER value=" + model.getValue() + " (" + model.getValue().getClass().getSimpleName() + ") min="
					+ model.getMinimum() + " max=" + model.getMaximum() + " step=" + model.getStepSize() + " text='"
					+ text.getText() + "'" + common;
		}
		if (c instanceof JCheckBox) {
			return "CHECK '" + ((JCheckBox) c).getText() + "' selected=" + ((JCheckBox) c).isSelected() + common;
		}
		if (c instanceof ColorChooserButton) {
			return "COLORBUTTON " + color(((ColorChooserButton) c).getSelectedColor()) + common;
		}
		if (c instanceof JTextField) {
			return "FIELD '" + ((JTextField) c).getText() + "' columns=" + ((JTextField) c).getColumns() + common;
		}
		return "OTHER " + c.getClass().getName() + common;
	}

	static void walk(String what, TextureCreationDialog dialog) throws Exception {
		System.out.println(what + ":");
		JPanel panel = (JPanel) field(dialog, "dialogPanel");
		System.out.println("  layout '" + ((MigLayout) panel.getLayout()).getLayoutConstraints() + "' columns '"
				+ ((MigLayout) panel.getLayout()).getColumnConstraints() + "'");
		for (Component c : panel.getComponents()) {
			System.out.println("  " + walkLine(panel, c));
		}
	}

	static void dialogs() throws Exception {
		System.out.println("== dialogs");
		ApplicationPreferences prefs = Application.getPreferences();
		BodyTube tube = new BodyTube();
		walk("body tube, fresh preferences", new TextureCreationDialog(null, tube));
		TrapezoidFinSet fins = new TrapezoidFinSet();
		TextureCreationDialog finDialog = new TextureCreationDialog(null, fins);
		walk("trapezoid fin set, fresh preferences", finDialog);
		((JCheckBox) field(finDialog, "outlineCheckbox")).doClick();
		walk("trapezoid fin set, the outline box clicked", finDialog);
		((JCheckBox) field(finDialog, "outlineCheckbox")).doClick();
		walk("trapezoid fin set, the outline box clicked again", finDialog);

		prefs.setTextureGenerationDPI(150);
		prefs.setTextureGenerationDrawOutline(false);
		prefs.setTextureGenerationOutlinePx(3);
		prefs.setTextureGenerationResetTransforms(false);
		prefs.setTextureGenerationOutlineColor(new Color(10, 20, 30, 40));
		System.out.println("stored colour 10,20,30,40 reads back " + color(prefs.getTextureGenerationOutlineColor()));
		walk("elliptical fin set, stored preferences", new TextureCreationDialog(null, new EllipticalFinSet()));
		walk("nose cone, stored preferences", new TextureCreationDialog(null, new NoseCone()));

		prefs.setTextureGenerationDPI(155.5);
		walk("body tube, stored resolution 155.5", new TextureCreationDialog(null, tube));
		prefs.setTextureGenerationOutlinePx(-4);
		System.out.println("stored outline width -4 reads back " + prefs.getTextureGenerationOutlinePx());
		for (double dpi : new double[] { 5000, 5, 0 }) {
			prefs.setTextureGenerationDPI(dpi);
			try {
				new TextureCreationDialog(null, tube);
				System.out.println("stored resolution " + dpi + ": made");
			} catch (RuntimeException e) {
				System.out.println("stored resolution " + dpi + ": " + e.getClass().getSimpleName() + ": "
						+ e.getMessage());
			}
		}
		prefs.setTextureGenerationDPI(300);
		prefs.putInt(ApplicationPreferences.TEXTURE_GENERATION_OUTLINE_PX, 60);
		try {
			new TextureCreationDialog(null, fins);
			System.out.println("stored outline width 60: made");
		} catch (RuntimeException e) {
			System.out.println("stored outline width 60: " + e.getClass().getSimpleName() + ": " + e.getMessage());
		}
		try {
			new TextureCreationDialog(null, tube);
			System.out.println("stored outline width 60, a body tube: made");
		} catch (RuntimeException e) {
			System.out.println("stored outline width 60, a body tube: " + e.getClass().getSimpleName() + ": "
					+ e.getMessage());
		}
		prefs.putInt(ApplicationPreferences.TEXTURE_GENERATION_OUTLINE_PX, 1);
	}

	static void written() throws Exception {
		System.out.println("== written");
		Path dir = Files.createTempDirectory("OR_texture_");
		Path file = dir.resolve("sub").resolve("fins.png");
		TextureCreationService service = new TextureCreationService();
		TextureGenerationResult result = service.generateTextureImage(junitFins(), false, 30, true, 2f);
		service.writeTexture(file.toFile(), result);
		BufferedImage read = ImageIO.read(file.toFile());
		System.out.println("written into a missing directory: exists " + Files.exists(file) + "; read back "
				+ read.getWidth() + " x " + read.getHeight() + ", alpha " + read.getColorModel().hasAlpha()
				+ ", opaque " + opaque(read) + " of " + opaque(result.getImage()));
		System.out.println("directory name starts with OR_texture_: " + dir.getFileName().toString().startsWith("OR_texture_"));
	}

	static void texts() {
		System.out.println("== texts");
		Translator trans = Application.getTranslator();
		for (String key : new String[] { "AppearanceCfg.but.createTexture",
				"AppearanceCfg.but.createTexture.ttip.unsupported", "AppearanceCfg.createTexture.dialog.title",
				"AppearanceCfg.createTexture.lbl.dpi", "AppearanceCfg.createTexture.lbl.ttip.dpi",
				"AppearanceCfg.createTexture.lbl.filename", "AppearanceCfg.createTexture.lbl.outline",
				"AppearanceCfg.createTexture.lbl.ttip.outline", "AppearanceCfg.createTexture.lbl.outlineWidth",
				"AppearanceCfg.createTexture.lbl.ttip.outlineWidth", "AppearanceCfg.createTexture.lbl.resetTransforms",
				"AppearanceCfg.createTexture.lbl.ttip.resetTransforms", "AppearanceCfg.createTexture.lbl.outlineColor",
				"AppearanceCfg.createTexture.lbl.ttip.outlineColor", "AppearanceCfg.createTexture.msg.invalidDpi",
				"AppearanceCfg.createTexture.msg.generateFailed", "AppearanceCfg.createTexture.msg.writeFailed",
				"AppearanceCfg.createTexture.msg.invalidFilename" }) {
			System.out.println(key + " = " + escaped(trans.get(key)));
		}
		// AppearancePanel.handleCreateTexture() calls get(base, text) with the exception's message.
		System.out.println("get(generateFailed, message) = "
				+ escaped(trans.get("AppearanceCfg.createTexture.msg.generateFailed", "Some message.")));
		System.out.println("get(writeFailed, message) = "
				+ escaped(trans.get("AppearanceCfg.createTexture.msg.writeFailed", "Some message.")));
	}
}
