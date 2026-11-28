package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.ModID;
import info.openrocket.core.util.TestRockets;
import info.openrocket.swing.gui.configdialog.AppearancePanel;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.TreeSet;
import javax.swing.JFrame;
import javax.swing.JTabbedPane;
import javax.swing.SwingUtilities;

/**
 * OpenRocket's Appearance tab (swing gui/configdialog/AppearancePanel.java) of every massive component of the designs
 * it is given, for QtRocket's gui-pins family appearance-panel (Milestone 5, run 1, part N3; the exit check E2,
 * OpenDesignsExitGolden's Appearance tab): from the M5 tests-exit scout's AppearancePanelProbe, generalised to the 66
 * designs of the suite, seeded, with every field's state and the dialog's tabs.
 * <p>
 * The designs come from a list in designs.py's format (name, kind, file; tools/openrocket-gui-pins/open-designs):
 * generate.sh passes the 66 designs of QtRocket's exit suite OpenDesignsExitGolden. Each design is loaded as that suite
 * loads it (and left as OpenFileWorker leaves a document File > Open loads: its file set, saved), as the simulation-
 * dialog family's probe loads it: the bundled motor database (-Dprobe.motors), but for the test rockets' re-saves,
 * whose motors are TestRockets' seven synthetic ones, and the six component presets of the example designs (from the
 * bundled .orc files below the directory of the second argument). The preferences are one SwingPreferences
 * (Scopes.SINGLETON, as OpenRocket's GuiModule binds it) in generate.sh's fresh store; FlatLaf Light; WatchServiceImpl
 * (the decal editor's watcher, which AppearancePanel's EditDecalHelper takes); the translator records the keys it is
 * asked for (RecordingTranslator). Every design's UUIDs are seeded from its name (DeterministicUuids).
 * <p>
 * For each massive component of a design, in tree order (the design's own order: the rocket first, each component
 * before its children), the configuration dialog as the tree's Edit opens it (ComponentConfigDialog.showDialog(parent,
 * document, component, false): the dialog of its class, shown on xvfb's display, the first tab selected), its tabs,
 * the walk of its Appearance tab (SwingFacts' format, every widget with its state), whether the dialog changed the
 * rocket (its modification id), then the dialog disposed (each component in a task of its own on the event dispatch
 * thread, so that the closing's listeners have run before the next). Then a mixed multi-component edit, when the
 * design has massive components of two classes: the first massive component with the first massive component of
 * another class as its config listener, as RocketActions' Edit opens it (ComponentConfigDialog.showDialog(parent,
 * document, component): the base RocketComponentConfig, its tab index 1 selected).
 * <p>
 * Output: one line each, its fields separated by tabs.
 * <ul>
 * <li>D name kind file count (a design and its number of components; then its components and dialogs, up to END)</li>
 * <li>C index class name massive (a component in tree order)</li>
 * <li>P json (a dialog: {"component": tree index, "with": [tree indices], "title", "tabs": [titles], "selected",
 * "appearance": the Appearance tab's index, "changed": whether the rocket changed}; then its walk, up to ENDP)</li>
 * <li>E json (an entry of the Appearance tab's walk; "parent" indexes the dialog's entries)</li>
 * <li>ENDP, END</li>
 * </ul>
 * usage: AppearancePanelProbe DESIGNS COMPONENTS
 */
public class AppearancePanelProbe {

	/** The digests of the six component presets of the example designs (tests/core/rocket/preset/ExamplePresets.h). */
	static final Set<String> EXAMPLE_PRESET_DIGESTS = Set.of("e9c3e97d32e96762f65e051d74cb9fd7",
			"b595c8a31baaf325291d5c957f3940f8", "9a96b8806749e790db29bacfbc70eb1e", "18363dec5642206a109389ef48efcb32",
			"a59dec8e4034a2fee5955dbf4ff07f1c", "6f564a198c80de3af437608827fa1bc1");

	/** The generators of the motors of TestRockets, in the order of QtRocket's testRocketMotors(). */
	static final List<String> TEST_ROCKET_MOTORS = List.of("generateMotor_A8_18mm", "generateMotor_A10_13mm",
			"generateMotor_B4_18mm", "generateMotor_C6_18mm", "generateMotor_D21_18mm", "generateMotor_M1350_75mm",
			"generateMotor_G77_29mm");

	static Injector designInjector;
	static Injector testRocketInjector;
	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			bootstrap(new File(args[1]));
			List<String> designs = Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8);
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				owner = new JFrame();
			});
			for (String design : designs) {
				String[] fields = design.split("\t");
				if (fields.length != 3) {
					throw new IllegalStateException("not a design: " + design);
				}
				design(fields[0], fields[1], new File(fields[2]));
			}
		} catch (Throwable e) {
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

	interface Body {
		void run() throws Exception;
	}

	static void onEdt(Body body) throws Exception {
		Exception[] thrown = new Exception[1];
		SwingUtilities.invokeAndWait(() -> {
			try {
				body.run();
			} catch (Exception e) {
				thrown[0] = e;
			}
		});
		if (thrown[0] != null) {
			throw thrown[0];
		}
	}

	static void line(Object... fields) {
		StringBuilder sb = new StringBuilder();
		for (int i = 0; i < fields.length; i++) {
			if (i > 0) {
				sb.append('\t');
			}
			sb.append(fields[i]);
		}
		System.out.println(sb);
	}

	static String esc(String s) {
		if (s == null) {
			return "<null>";
		}
		return s.replace("\\", "\\\\").replace("\n", "\\n").replace("\t", "\\t");
	}

	// ------------------------------------------------------------------------------------ the designs

	static List<RocketComponent> treeOrder(OpenRocketDocument doc) {
		List<RocketComponent> order = new ArrayList<>();
		for (RocketComponent c : doc.getRocket()) {
			order.add(c);
		}
		return order;
	}

	static void design(String name, String kind, File file) throws Exception {
		OpenRocketDocument[] doc = new OpenRocketDocument[1];
		List<RocketComponent> order = new ArrayList<>();
		onEdt(() -> {
			Application.setInjector(kind.equals("testrocket") ? testRocketInjector : designInjector);
			DeterministicUuids.reseed(name);
			doc[0] = new GeneralRocketLoader(file).load();
			// As OpenFileWorker leaves a document File > Open loads.
			doc[0].setFile(file);
			doc[0].setSaved(true);
			order.addAll(treeOrder(doc[0]));
			line("D", name, kind, esc(file.getName()), order.size());
			for (int i = 0; i < order.size(); i++) {
				RocketComponent c = order.get(i);
				line("C", i, c.getClass().getSimpleName(), esc(c.getName()), c.isMassive());
			}
		});
		RocketComponent first = null;
		RocketComponent other = null;
		for (RocketComponent c : order) {
			if (!c.isMassive()) {
				continue;
			}
			final RocketComponent component = c;
			onEdt(() -> dialog(doc[0], order, component, null));
			if (first == null) {
				first = c;
			} else if (other == null && c.getClass() != first.getClass()) {
				other = c;
			}
		}
		if (other != null) {
			final RocketComponent main = first;
			final RocketComponent listener = other;
			onEdt(() -> dialog(doc[0], order, main, listener));
		}
		onEdt(() -> line("END"));
	}

	/**
	 * The configuration dialog of @p component (with @p listener as its config listener, as a multi-component edit
	 * opens it, when not null): its tabs and its Appearance tab's walk.
	 */
	static void dialog(OpenRocketDocument doc, List<RocketComponent> order, RocketComponent component,
			RocketComponent listener) throws Exception {
		Field previous = ComponentConfigDialog.class.getDeclaredField("previousSelectedTab");
		previous.setAccessible(true);
		previous.set(null, null);
		ModID before = doc.getRocket().getModID();
		int mark = RecordingTranslator.INSTANCE.mark();
		if (listener == null) {
			ComponentConfigDialog.showDialog(owner, doc, component, false);
		} else {
			// As RocketActions' EditAction.editComponents() opens a selection of two.
			component.clearConfigListeners();
			listener.clearConfigListeners();
			component.addConfigListener(listener);
			ComponentConfigDialog.showDialog(owner, doc, component);
		}
		ComponentConfigDialog dialog = ComponentConfigDialog.getDialog();
		Object configurator = SwingFacts.field(dialog, "configurator");
		JTabbedPane tabs = (JTabbedPane) SwingFacts.field(configurator, "tabbedPane");
		List<String> titles = new ArrayList<>();
		int appearance = -1;
		for (int i = 0; i < tabs.getTabCount(); i++) {
			titles.add(tabs.getTitleAt(i));
			if (tabs.getComponentAt(i) instanceof AppearancePanel) {
				appearance = i;
			}
		}
		SwingFacts.Json head = new SwingFacts.Json().put("component", order.indexOf(component));
		if (listener != null) {
			head.putInts("with", order.indexOf(listener));
		}
		head.put("title", dialog.getTitle()).putStrings("tabs", titles).put("selected", tabs.getSelectedIndex())
				.put("appearance", appearance).put("changed", !doc.getRocket().getModID().equals(before));
		line("P", head);
		if (appearance < 0) {
			throw new IllegalStateException(component.getName() + ": no Appearance tab");
		}
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
		int[] count = new int[1];
		SwingFacts.Walk walk = new SwingFacts.Walk(entry -> {
			line("E", entry);
			return count[0]++;
		}, new SwingFacts.Options());
		walk.page(tabs.getComponentAt(appearance), -1);
		line("ENDP");
		ComponentConfigDialog.disposeDialog();
	}

	// ------------------------------------------------------------------------------------ set-up

	/** The .orc files below @p directory, depth first, each directory in name order (DirectoryIterator's walk). */
	static void collectOrcFiles(File directory, List<File> files) {
		File[] children = directory.listFiles();
		if (children == null) {
			throw new IllegalStateException("not a directory: " + directory);
		}
		Arrays.sort(children, (a, b) -> a.getName().compareTo(b.getName()));
		for (File child : children) {
			if (child.getName().startsWith(".")) {
				continue;
			}
			if (child.isDirectory()) {
				collectOrcFiles(child, files);
			} else if (child.getName().toLowerCase(Locale.ROOT).endsWith(".orc")) {
				files.add(child);
			}
		}
	}

	/** Adds to @p presets the six presets of the example designs, from the bundled .orc files below @p components. */
	static void addExamplePresets(ComponentPresetDatabase presets, File components) throws Exception {
		List<File> files = new ArrayList<>();
		collectOrcFiles(components, files);
		Set<String> found = new TreeSet<>();
		int count = 0;
		for (File file : files) {
			try (InputStream in = new FileInputStream(file)) {
				for (ComponentPreset preset : new OpenRocketComponentLoader().load(in, file.getName())) {
					if (EXAMPLE_PRESET_DIGESTS.contains(preset.getDigest())) {
						presets.add(preset);
						found.add(preset.getDigest());
						++count;
					}
				}
			}
		}
		if (count != EXAMPLE_PRESET_DIGESTS.size() || !found.equals(EXAMPLE_PRESET_DIGESTS)) {
			throw new IllegalStateException("the bundled presets hold " + count
					+ " presets of the example designs' digests, not each of the six once: " + found);
		}
	}

	static Injector injector(ThrustCurveMotorSetDatabase motors, ComponentPresetDatabase presets,
			SwingPreferences preferences) {
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				// One instance, as OpenRocket's GuiModule binds it (Scopes.SINGLETON); the test rockets' injector is
				// given the instance of the designs' one.
				if (preferences == null) {
					bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				} else {
					bind(ApplicationPreferences.class).toInstance(preferences);
				}
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
				bind(WatchService.class).to(WatchServiceImpl.class).in(Scopes.SINGLETON);
				bind(Translator.class).toInstance(RecordingTranslator.INSTANCE);
			}
		};
		return Guice.createInjector(Modules.override(new info.openrocket.swing.ServicesForTesting()).with(overrides),
				new PluginModule());
	}

	static void bootstrap(File components) throws Exception {
		// Before anything makes a UUID: each design gets the same UUIDs on every run.
		DeterministicUuids.install();
		DeterministicUuids.reseed("appearance-panel");
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase bundled = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
			bundled.addMotor(motor);
		}
		ThrustCurveMotorSetDatabase synthetic = new ThrustCurveMotorSetDatabase();
		for (String generator : TEST_ROCKET_MOTORS) {
			Method method = TestRockets.class.getDeclaredMethod(generator);
			method.setAccessible(true);
			synthetic.addMotor((ThrustCurveMotor) method.invoke(null));
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		designInjector = injector(bundled, presets, null);
		Application.setInjector(designInjector);
		testRocketInjector = injector(synthetic, presets, (SwingPreferences) Application.getPreferences());
		addExamplePresets(presets, components);
	}
}
