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
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.GeneralRocketSaver;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.figureelements.Caret;
import info.openrocket.swing.gui.scalefigure.RocketFigure;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.scalefigure.ScaleScrollPane;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipFile;
import javax.imageio.ImageIO;
import javax.swing.JPanel;
import javax.swing.SwingUtilities;
import javax.swing.tree.DefaultTreeSelectionModel;

/**
 * The design view's image as OpenRocket's RocketPanel makes it (swing gui/scalefigure/RocketPanel.java:1907-2378): the
 * preview every .ork save embeds (BasicFrame.generatePreviewImage(), BasicFrame.java:2287-2304) and the capture's
 * picture (Milestone 5, run 1, part N4, from the M5 view scout's PreviewProbe; what run 2's F4 and run 3's P1 and P3
 * pin by hand), headless under FlatLaf Light with SwingPreferences of a fresh store, the bundled motor database, 3D off
 * and the design estimate off, over the example "A simple model rocket". Pixels are not printed (fonts differ across
 * platforms), but for the background of an image's corner, which no text covers.
 * <p>
 * It prints:
 * <ul>
 * <li>RENDERHEIGHT: the private resolveRenderHeight(minHeight, maxHeight) for the figure holder's heights (0: a panel
 * never laid out) and pairs of bounds: the height the 2D figure is fitted into</li>
 * <li>SCALE: the private scaleForPreview(source, targetWidth, minHeight, maxHeight) for opaque sources of the sizes
 * listed: the image it returns, whether it is the scaled image itself or a canvas that letterboxes it (the theme's
 * background around the scaled image, at the offset given), and the scaled image's size</li>
 * <li>PREVIEW: createPreviewPng() of each view and of the 3D view (null), of a panel never laid out and of the
 * scout's test bounds; SIZE: the preview and the capture (the private captureViewScreenshot()) with the figure
 * holder at the sizes listed (set directly: a laid-out holder's size depends on the desktop session's fonts)</li>
 * <li>VIEWTYPE: VIEW_TYPE.fromName() of the names the FilePreviewViewType preference may hold, and the view
 * generatePreviewImage() takes for it (SideView when fromName() gives null)</li>
 * <li>CARETS: the panel's CP and CG carets (updateExtras()) in each view at the rotations 0 and 1 rad, which every
 * preview and capture draws whatever their own view and rotation (OpenRocket bug 90: QtRocket draws the carets of the
 * image's own view at rotation 0, the lines with "rotation=0" of that view)</li>
 * <li>BACKGROUND: the colour of a preview's corner with the theme's background, an application default and a
 * document colour (the document's, else the application's, else the theme's)</li>
 * <li>SAVE: a save's archive entries with a preview set (their names and compression methods) and the storage
 * options' preview after the save; RELOAD: what OpenRocket reads back (it ignores preview.png)</li>
 * </ul>
 */
public class DesignViewImageProbe {

	static RocketPanel panel;
	static JPanel holder;
	static ScaleScrollPane scroll;

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
		int status = 0;
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					run();
				} catch (Exception e) {
					throw new RuntimeException(e);
				}
			});
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static Object field(Object o, Class<?> type, String name) throws Exception {
		Field f = type.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	static Object call(Object o, String name, Class<?>[] types, Object... args) throws Exception {
		Method m = RocketPanel.class.getDeclaredMethod(name, types);
		m.setAccessible(true);
		try {
			return m.invoke(o, args);
		} catch (InvocationTargetException e) {
			throw (Exception) e.getCause();
		}
	}

	static String size(BufferedImage image) {
		return image == null ? "null" : image.getWidth() + "x" + image.getHeight();
	}

	static String png(byte[] bytes) throws Exception {
		if (bytes == null) {
			return "null";
		}
		boolean signature = bytes.length > 8 && (bytes[0] & 0xff) == 0x89 && bytes[1] == 'P' && bytes[2] == 'N'
				&& bytes[3] == 'G';
		BufferedImage image = ImageIO.read(new ByteArrayInputStream(bytes));
		int transparent = 0;
		for (int y = 0; y < image.getHeight(); y++) {
			for (int x = 0; x < image.getWidth(); x++) {
				if ((image.getRGB(x, y) >>> 24) != 255) {
					transparent++;
				}
			}
		}
		return "png=" + signature + " " + size(image) + " alpha=" + image.getColorModel().hasAlpha()
				+ " transparentPixels=" + transparent;
	}

	static String hex(int argb) {
		return String.format("%08x", argb);
	}

	static void layoutTree(Component c) {
		if (c instanceof Container container) {
			container.doLayout();
			for (Component child : container.getComponents()) {
				layoutTree(child);
			}
		}
	}

	static void layOut(int width, int height) {
		panel.setSize(width, height);
		layoutTree(panel);
		scroll.componentResized(null);
		layoutTree(panel);
	}

	static void run() throws Exception {
		File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
		OpenRocketDocument doc = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
		panel = new RocketPanel(doc);
		panel.setSelectionModel(new DefaultTreeSelectionModel());
		holder = (JPanel) field(panel, RocketPanel.class, "figureHolder");
		scroll = (ScaleScrollPane) field(panel, RocketPanel.class, "scrollPane");
		System.out.println("THEME background=" + hex(UITheme.getColor(UITheme.Keys.BACKGROUND).getRGB()) + " text="
				+ hex(UITheme.getColor(UITheme.Keys.TEXT).getRGB()));

		renderHeights();
		scales();
		previews();
		viewTypes();
		carets();
		backgrounds(doc);
		save(doc);
	}

	static void renderHeights() throws Exception {
		int width = holder.getWidth();
		int[][] bounds = { { 600, 800 }, { 480, 720 }, { 0, 0 }, { 600, 0 }, { 0, 800 }, { -5, -5 } };
		for (int height : new int[] { 0, 1, 280, 480, 599, 600, 700, 780, 800, 801, 1180 }) {
			holder.setSize(width, height);
			StringBuilder line = new StringBuilder("RENDERHEIGHT holder=" + height);
			for (int[] b : bounds) {
				int r = (Integer) call(panel, "resolveRenderHeight", new Class<?>[] { int.class, int.class }, b[0],
						b[1]);
				line.append(" (").append(b[0]).append(',').append(b[1]).append(")=").append(r);
			}
			System.out.println(line);
		}
		holder.setSize(0, 0);
	}

	static void scales() throws Exception {
		int[][] sources = { { 1000, 600 }, { 1000, 700 }, { 1000, 800 }, { 500, 300 }, { 500, 200 }, { 2000, 1000 },
				{ 1000, 2000 }, { 300, 900 }, { 1200, 500 }, { 999, 601 }, { 1, 1 }, { 1001, 1 }, { 3000, 1 } };
		int[][] bounds = { { 1000, 600, 800 }, { 640, 480, 720 }, { 1000, 0, 0 }, { 1000, 600, 0 },
				{ 1000, 0, 800 } };
		int background = UITheme.getColor(UITheme.Keys.BACKGROUND).getRGB();
		for (int[] b : bounds) {
			for (int[] s : sources) {
				BufferedImage source = new BufferedImage(s[0], s[1], BufferedImage.TYPE_INT_ARGB);
				Graphics2D g = source.createGraphics();
				g.setColor(new Color(200, 0, 0));
				g.fillRect(0, 0, s[0], s[1]);
				g.dispose();
				BufferedImage out = (BufferedImage) call(panel, "scaleForPreview",
						new Class<?>[] { BufferedImage.class, int.class, int.class, int.class }, source, b[0], b[1],
						b[2]);
				// The scaled image: what differs from the canvas's background (letterboxed), else the whole image.
				int x0 = Integer.MAX_VALUE, y0 = Integer.MAX_VALUE, x1 = -1, y1 = -1;
				boolean letterboxed = (out.getRGB(0, 0) == background || out.getRGB(out.getWidth() - 1,
						out.getHeight() - 1) == background);
				for (int y = 0; y < out.getHeight(); y++) {
					for (int x = 0; x < out.getWidth(); x++) {
						if (out.getRGB(x, y) != background) {
							x0 = Math.min(x0, x);
							y0 = Math.min(y0, y);
							x1 = Math.max(x1, x);
							y1 = Math.max(y1, y);
						}
					}
				}
				String image = letterboxed
						? "letterbox scaled=" + (x1 - x0 + 1) + "x" + (y1 - y0 + 1) + " at (" + x0 + "," + y0 + ")"
						: "scaled image";
				System.out.println("SCALE source=" + s[0] + "x" + s[1] + " target=" + b[0] + " min=" + b[1] + " max="
						+ b[2] + " -> " + size(out) + " " + image);
			}
		}
	}

	static byte[] preview(RocketPanel.VIEW_TYPE view, int width, int min, int max) {
		return panel.createPreviewPng(view, width, min, max);
	}

	static void previews() throws Exception {
		System.out.println("PREVIEW unlaid holder=" + holder.getWidth() + "x" + holder.getHeight());
		for (RocketPanel.VIEW_TYPE view : new RocketPanel.VIEW_TYPE[] { RocketPanel.VIEW_TYPE.SideView,
				RocketPanel.VIEW_TYPE.TopView, RocketPanel.VIEW_TYPE.BackView, RocketPanel.VIEW_TYPE.Figure3D }) {
			System.out.println("PREVIEW unlaid " + view.name() + "(1000,600,800) " + png(preview(view, 1000, 600, 800)));
		}
		System.out.println("PREVIEW unlaid SideView(640,480,720) " + png(preview(RocketPanel.VIEW_TYPE.SideView, 640,
				480, 720)));
		// The holder's size set directly: a laid-out panel's holder depends on the fonts of the desktop session (the
		// ribbon's and the footer's heights), which the probes' runner does not fix.
		layOut(1000, 600);
		int[][] sizes = { { 922, 280 }, { 922, 480 }, { 1122, 780 }, { 722, 1180 }, { 1522, 880 }, { 300, 100 },
				{ 1000, 600 }, { 1000, 800 }, { 1000, 801 } };
		for (int[] s : sizes) {
			holder.setSize(s[0], s[1]);
			BufferedImage capture = (BufferedImage) call(panel, "captureViewScreenshot", new Class<?>[0]);
			System.out.println("SIZE holder=" + holder.getWidth() + "x" + holder.getHeight() + " preview "
					+ png(preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600, 800)) + " capture=" + size(capture));
		}
		layOut(1000, 600);
	}

	static void viewTypes() throws Exception {
		for (String name : new String[] { "SideView", "sideview", "SIDEVIEW", "TopView", "BackView", "Figure3D",
				"Unfinished", "Finished", "SEPARATOR", "", "Side view", null }) {
			RocketPanel.VIEW_TYPE view = RocketPanel.VIEW_TYPE.fromName(name);
			RocketPanel.VIEW_TYPE taken = view == null ? RocketPanel.VIEW_TYPE.SideView : view;
			System.out.println("VIEWTYPE " + (name == null ? "(none)" : "[" + name + "]") + " fromName="
					+ (view == null ? "null" : view.name()) + " preview view=" + taken.name() + " "
					+ png(preview(taken, 1000, 600, 800)));
		}
	}

	static String caret(Caret c) {
		return "(" + c.getX() + ", " + c.getY() + ")";
	}

	static void carets() throws Exception {
		RocketFigure figure = panel.getFigure();
		for (RocketPanel.VIEW_TYPE view : new RocketPanel.VIEW_TYPE[] { RocketPanel.VIEW_TYPE.SideView,
				RocketPanel.VIEW_TYPE.TopView, RocketPanel.VIEW_TYPE.BackView }) {
			panel.setViewType(view);
			for (double rotation : new double[] { 0, 1.0 }) {
				figure.setRotation(rotation);
				panel.updateExtras();
				System.out.println("CARETS live=" + view.name() + " rotation=" + rotation + " cp="
						+ caret(panel.getExtraCP()) + " cg=" + caret(panel.getExtraCG()));
			}
		}
		figure.setRotation(0);
		panel.setViewType(RocketPanel.VIEW_TYPE.SideView);
		panel.updateExtras();
	}

	static String corner(byte[] png) throws Exception {
		BufferedImage image = ImageIO.read(new ByteArrayInputStream(png));
		return hex(image.getRGB(0, 0));
	}

	static void backgrounds(OpenRocketDocument doc) throws Exception {
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		DocumentPreferences dp = doc.getDocumentPreferences();
		System.out.println("BACKGROUND theme corner=" + corner(preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600, 800)));
		prefs.setDefault2DBackgroundColor(new Color(255, 0, 0));
		System.out.println("BACKGROUND application default 255,0,0 corner="
				+ corner(preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600, 800)));
		dp.putColor(DocumentPreferences.PREF_2D_BACKGROUND_COLOR, new Color(10, 200, 30));
		System.out.println("BACKGROUND document 10,200,30 over the application default corner="
				+ corner(preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600, 800)) + " (without updateBackgroundColors())");
		dp.putColor(DocumentPreferences.PREF_2D_BACKGROUND_COLOR, null);
		prefs.setDefault2DBackgroundColor(null);
		System.out.println("BACKGROUND cleared corner=" + corner(preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600,
				800)));
	}

	static void save(OpenRocketDocument doc) throws Exception {
		StorageOptions options = doc.getDefaultStorageOptions();
		byte[] previewBytes = preview(RocketPanel.VIEW_TYPE.SideView, 1000, 600, 800);
		options.setPreviewImage(previewBytes);
		File out = File.createTempFile("save", ".ork");
		new GeneralRocketSaver().save(out, doc);
		List<String> names = new ArrayList<>();
		try (ZipFile zip = new ZipFile(out)) {
			zip.stream().forEach(e -> names.add(e.getName() + "(" + (e.getMethod() == 8 ? "DEFLATED" : "STORED") + ")"));
		}
		System.out.println("SAVE entries=" + names + " preview after the save="
				+ (options.getPreviewImage() == null ? "null" : "set"));
		OpenRocketDocument reloaded = new GeneralRocketLoader(out).load();
		System.out.println("RELOAD preview=" + (reloaded.getDefaultStorageOptions().getPreviewImage() == null ? "null"
				: "set") + " decals=" + reloaded.getDecalList().size());
		out.delete();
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
