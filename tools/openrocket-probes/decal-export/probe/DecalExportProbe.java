package probe;

import java.awt.Component;
import java.awt.Window;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.InputStream;
import java.io.Reader;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Collection;
import java.util.HexFormat;
import java.util.Iterator;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

import javax.imageio.ImageIO;
import javax.imageio.ImageReader;
import javax.imageio.stream.ImageInputStream;
import javax.swing.Icon;
import javax.swing.JCheckBox;
import javax.swing.JFileChooser;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.SwingUtilities;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.DecalImage;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.main.ExportDecalAction;
import info.openrocket.swing.gui.main.ExportDecalSelectionDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.OverwritePrompter;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;
import info.openrocket.swing.gui.widgets.SaveFileChooser;

/**
 * Milestone 5 run 3, part P2 (plan 12.6's exit check E2: OpenDesignsExitGolden's decal lists and exports of the
 * examples; the M5 critic's C10: 12 of the 16 examples hold decal images): what OpenRocket's File > Save decal
 * images... (ExportDecalAction, swing gui/main/ExportDecalAction.java, with its ExportDecalSelectionDialog and
 * SaveFileChooser.configureForTargets()) lists and writes for each example design (data/examples, in the order of
 * tests/data/goldens/manifest.json and of QtRocket's exit suite), under xvfb with FlatLaf Light and SwingPreferences
 * of a fresh store. Each example is loaded with an empty motor database and no component presets (its decal images
 * depend on neither). For each example:
 * <ul>
 * <li>its decal images (OpenRocketDocument.getDecalList(), in its order: D lines): the name, the file name as the
 * dialog and the export use it (new File(name).getName()), the bytes' count and SHA-256, the image as ImageIO reads
 * it (the format name of its first reader, lower case, and its size), and whether the bytes are those of the
 * example's archive entry of that name;</li>
 * <li>the selection dialog (ExportDecalSelectionDialog over the list, made and packed, never shown: ROW lines): its
 * rows as its renderer writes them (the text and the tick), the selected row, the preview label (its icon's size or
 * its text) and the decals it would export (getSelectedDecals());</li>
 * <li>the file chooser of the export, as ExportDecalAction.openChooserDialog() configures it with the decals' file
 * names over a fresh default directory, &lt;tmp&gt;/&lt;the example's name&gt; (CHOOSER: its mode, dialog type and
 * selected file);</li>
 * <li>what accepting the chooser unchanged writes (ExportDecalAction.handleApproval(), package-private, called by
 * reflection with the configured chooser: for one decal the proposed file, for several the directory; an
 * OverwritePrompter that records a question and answers Cancel, set with setOverwritePrompt(): EXPORT), and the
 * directory's files afterwards (F lines: the name, the bytes' count and SHA-256, and whether they are the bytes of
 * the decal of that file name).</li>
 * </ul>
 * A design without decals prints "decals: 0" only (its menu item is disabled: BasicFrame.java:626). Paths are printed
 * from &lt;tmp&gt;. tests/gui/exit/open_designs_exit_tests.cpp (OpenDesignsExitGoldenDecals) pins what it prints by
 * hand in tests/gui/exit/OpenDesignsDecalPins.h.
 */
public final class DecalExportProbe {

	static Path tmp;
	static final List<String> overwriteQuestions = new ArrayList<>();

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(WatchService.class).to(WatchServiceImpl.class);
				// The decal images depend on no motor and no preset: empty databases.
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
				bind(ThrustCurveMotorSetDatabase.class).toInstance(new ThrustCurveMotorSetDatabase());
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swing),
				new PluginModule()));
		tmp = Files.createTempDirectory("decal-export");
		Path repo = Path.of(System.getProperty("qtrocket.repo"));
		int status = 0;
		try {
			Method setPrompt = ExportDecalAction.class.getDeclaredMethod("setOverwritePrompt",
					OverwritePrompter.Prompt.class);
			setPrompt.setAccessible(true);
			setPrompt.invoke(null, (OverwritePrompter.Prompt) (parent, target) -> {
				overwriteQuestions.add(path(target.getPath()));
				return OverwritePrompter.Choice.CANCEL;
			});
			SwingUtilities.invokeAndWait(() -> GUIUtil.setUITheme(UITheme.Themes.LIGHT));
			for (String[] example : examples(repo)) {
				SwingUtilities.invokeAndWait(() -> {
					try {
						example(example[0], Path.of(example[1]));
					} catch (Exception e) {
						throw new RuntimeException(e);
					}
				});
			}
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		} finally {
			SwingUtilities.invokeAndWait(() -> {
				for (Window window : Window.getWindows()) {
					window.dispose();
				}
			});
		}
		System.out.flush();
		System.exit(status);
	}

	/** The examples of the manifest, in its order: {test name, file}. */
	static List<String[]> examples(Path repo) throws Exception {
		JsonObject manifest;
		try (Reader reader = Files.newBufferedReader(repo.resolve("tests/data/goldens/manifest.json"),
				StandardCharsets.UTF_8)) {
			manifest = JsonParser.parseReader(reader).getAsJsonObject();
		}
		List<String[]> examples = new ArrayList<>();
		for (JsonElement input : manifest.getAsJsonArray("inputs")) {
			JsonObject example = input.getAsJsonObject();
			if (example.get("kind").getAsString().equals("example")) {
				examples.add(new String[] {example.get("name").getAsString().replace('-', '_'),
						repo.resolve(example.get("source").getAsString()).toString()});
			}
		}
		return examples;
	}

	// ------------------------------------------------------------------------------------------ helpers

	static String path(String text) {
		return text.replace(tmp.toString(), "<tmp>");
	}

	static String sha256(byte[] bytes) throws Exception {
		return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes));
	}

	static byte[] bytesOf(DecalImage decal) throws Exception {
		try (InputStream in = decal.getBytes()) {
			return in.readAllBytes();
		}
	}

	static String imageText(byte[] bytes) throws Exception {
		try (ImageInputStream in = ImageIO.createImageInputStream(new ByteArrayInputStream(bytes))) {
			Iterator<ImageReader> readers = ImageIO.getImageReaders(in);
			if (!readers.hasNext()) {
				return "none";
			}
			ImageReader reader = readers.next();
			try {
				reader.setInput(in);
				return reader.getFormatName().toLowerCase(Locale.ROOT) + " " + reader.getWidth(0) + "x"
						+ reader.getHeight(0);
			} finally {
				reader.dispose();
			}
		}
	}

	static String archiveText(Path file, String name, byte[] bytes) throws Exception {
		try (ZipFile zip = new ZipFile(file.toFile())) {
			ZipEntry entry = zip.getEntry(name);
			if (entry == null) {
				return "missing";
			}
			try (InputStream in = zip.getInputStream(entry)) {
				return java.util.Arrays.equals(in.readAllBytes(), bytes) ? "same" : "different";
			}
		}
	}

	static Object field(Object object, String name) throws Exception {
		Field field = object.getClass().getDeclaredField(name);
		field.setAccessible(true);
		return field.get(object);
	}

	static String icon(Icon icon) {
		return icon == null ? "null" : icon.getIconWidth() + "x" + icon.getIconHeight();
	}

	// ------------------------------------------------------------------------------------------ an example

	static void example(String name, Path file) throws Exception {
		OpenRocketDocument document = new GeneralRocketLoader(file.toFile()).load();
		Collection<DecalImage> decals = document.getDecalList();
		System.out.println("== " + name);
		System.out.println("decals: " + decals.size());
		if (decals.isEmpty()) {
			return;
		}
		List<DecalImage> list = new ArrayList<>(decals);
		for (int i = 0; i < list.size(); i++) {
			DecalImage decal = list.get(i);
			byte[] bytes = bytesOf(decal);
			System.out.println("D " + i + " name='" + decal.getName() + "' file='" + new File(decal.getName()).getName()
					+ "' bytes=" + bytes.length + " sha256=" + sha256(bytes) + " image=" + imageText(bytes)
					+ " archive=" + archiveText(file, decal.getName(), bytes));
		}
		dialog(decals);
		export(name, list);
	}

	@SuppressWarnings("unchecked")
	static void dialog(Collection<DecalImage> decals) throws Exception {
		ExportDecalSelectionDialog dialog = new ExportDecalSelectionDialog(null, decals);
		try {
			JList<DecalImage> list = (JList<DecalImage>) field(dialog, "decalList");
			for (int i = 0; i < list.getModel().getSize(); i++) {
				DecalImage value = list.getModel().getElementAt(i);
				Component rendered = list.getCellRenderer().getListCellRendererComponent(list, value, i,
						list.isSelectedIndex(i), false);
				JCheckBox box = (JCheckBox) rendered;
				System.out.println("ROW " + i + " '" + box.getText() + "' ticked=" + box.isSelected());
			}
			JLabel preview = (JLabel) field(dialog, "previewLabel");
			System.out.println("selected row: " + list.getSelectedIndex() + ", preview: icon=" + icon(preview.getIcon())
					+ " text=" + (preview.getText() == null ? "null" : "'" + preview.getText() + "'"));
			List<String> selected = new ArrayList<>();
			for (DecalImage decal : dialog.getSelectedDecals()) {
				selected.add(decal.getName());
			}
			System.out.println("selected decals: " + selected + ", approved=" + dialog.isApproved());
		} finally {
			dialog.dispose();
		}
	}

	static void export(String name, List<DecalImage> decals) throws Exception {
		Path directory = Files.createDirectories(tmp.resolve(name));
		// ExportDecalAction.openChooserDialog(): the decals' file names, the default directory.
		List<String> names = new ArrayList<>();
		for (DecalImage decal : decals) {
			names.add(new File(decal.getName()).getName());
		}
		SaveFileChooser chooser = new SaveFileChooser();
		SaveFileChooser.SelectionMode mode = chooser.configureForTargets(names, directory.toFile());
		System.out.println("CHOOSER mode=" + mode + " dialogType="
				+ (chooser.getDialogType() == JFileChooser.SAVE_DIALOG ? "SAVE" : "OPEN") + " selected="
				+ (chooser.getSelectedFile() == null ? "null" : path(chooser.getSelectedFile().getPath())));
		Method approval = ExportDecalAction.class.getDeclaredMethod("handleApproval", Window.class,
				JFileChooser.class, List.class);
		approval.setAccessible(true);
		overwriteQuestions.clear();
		Object result = approval.invoke(null, null, chooser, new ArrayList<>(decals));
		System.out.println("EXPORT result=" + result + " overwrite questions=" + overwriteQuestions);
		List<Path> files = new ArrayList<>();
		try (var stream = Files.list(directory)) {
			stream.sorted().forEach(files::add);
		}
		for (Path written : files) {
			byte[] bytes = Files.readAllBytes(written);
			String decalOf = "none";
			for (int i = 0; i < decals.size(); i++) {
				if (new File(decals.get(i).getName()).getName().equals(written.getFileName().toString())) {
					decalOf = i + (java.util.Arrays.equals(bytesOf(decals.get(i)), bytes) ? " same" : " different");
				}
			}
			System.out.println("F '" + written.getFileName() + "' bytes=" + bytes.length + " sha256=" + sha256(bytes)
					+ " decal=" + decalOf);
		}
	}
}
