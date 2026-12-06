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
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.material.Material;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preset.ComponentPreset;
import info.openrocket.core.preset.xml.OpenRocketComponentLoader;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.EllipticalFinSet;
import info.openrocket.core.rocketcomponent.EngineBlock;
import info.openrocket.core.rocketcomponent.FreeformFinSet;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.MassComponent;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.ParallelStage;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.PodSet;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.ShockCord;
import info.openrocket.core.rocketcomponent.Streamer;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeCoupler;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.configdialog.TextureCreationDialog;
import info.openrocket.swing.gui.dialogs.AboutDialog;
import info.openrocket.swing.gui.dialogs.CustomMaterialDialog;
import info.openrocket.swing.gui.dialogs.DisplaySettingsDialog;
import info.openrocket.swing.gui.dialogs.EditDecalDialog;
import info.openrocket.swing.gui.dialogs.LicenseDialog;
import info.openrocket.swing.gui.dialogs.ScaleDialog;
import info.openrocket.swing.gui.dialogs.preferences.PreferencesDialog;
import info.openrocket.swing.gui.figure3d.scene.orchestration.Scene3DOrchestrator;
import info.openrocket.swing.gui.main.BasicFrame;
import info.openrocket.swing.gui.main.ExportDecalSelectionDialog;
import info.openrocket.swing.gui.main.componenttree.ComponentTreeModel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.gui.watcher.WatchService;
import info.openrocket.swing.gui.watcher.WatchServiceImpl;

import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Window;
import java.awt.event.ActionEvent;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.TreeSet;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import javax.swing.AbstractButton;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JMenuBar;
import javax.swing.JPanel;
import javax.swing.JPopupMenu;
import javax.swing.JTabbedPane;
import javax.swing.MenuSelectionManager;
import javax.swing.SwingUtilities;
import javax.swing.event.PopupMenuEvent;
import javax.swing.event.PopupMenuListener;
import javax.swing.tree.TreePath;
import javax.swing.tree.TreeSelectionModel;

/**
 * The inventory of OpenRocket's Design tab (swing gui/main/BasicFrame.java and what it reaches), for QtRocket's
 * gui-pins family design-tab (Milestone 5, run 1, part N3; the exit check E1, DesignTabChecklistGolden): from the M5
 * tests-exit scout's DesignTabInventoryProbe, extended by the critic's G3 (the configuration dialog's header, the
 * Rocket's dialog, an example with decals, a massive selection's popup) and by the dialogs Milestone 5 ports.
 * <p>
 * The window is a real BasicFrame (shown only for the caliper popup, last, which RocketPanel shows below its button;
 * its dialogs are made and walked without being shown, but for the configuration dialogs, which ComponentConfigDialog
 * shows, and the capture dialog, which RocketPanel shows modally; the probe runs under xvfb-run, so nothing reaches a
 * desktop) over two designs: "new", OpenRocket's new design with
 * one component of every kind (the scout's: a nose cone, a body tube and a transition in the sustainer, the other 17
 * kinds in the body tube), and "decals", the example "A simple model rocket" (its body tube holds a decal, so File >
 * Save decal images... is enabled). The environment is the other families': swing's ServicesForTesting with one
 * SwingPreferences (Scopes.SINGLETON, as OpenRocket's GuiModule binds it) in generate.sh's fresh store, FlatLaf Light,
 * the bundled motor database (-Dprobe.motors), the six component presets of the example designs (from the bundled .orc
 * files below the directory of the second argument), WatchServiceImpl (the decal editor's watcher) and the translator
 * that records the keys it is asked for (RecordingTranslator: a surface's keys are narrowed to those asked for while
 * it was made, SwingFacts.window). The UUIDs are seeded (DeterministicUuids) from the design's name before each design
 * is built or loaded.
 * <p>
 * Output: one line each, its fields separated by tabs.
 * <ul>
 * <li>SURFACE json: a surface ({"id", "kind", "design", "selection", "title", "component", ...}), then its entries up
 * to END. The kinds: menubar (the window's menus), popup (the component tree's popup menu, as it becomes visible),
 * design-panel (the component tree's buttons and the "Add new component" buttons), rocket-panel (the design view's
 * ribbon, rotation control and footer; the ribbon's cells in "cell"), calipers (the ribbon's caliper panel with the
 * calipers on), caliper-popup (the position popup of caliper 1), config-dialog (a component's configuration dialog:
 * the header, the tabs, the bottom row; the Appearance tab's page in full, the other pages in summary: only the
 * widgets that hold a menu or extra entries, SwingFacts.Options.summaryPage), preferences (the preferences dialog's
 * tabs with the UI, Materials and Graphics pages), dialog (a dialog the tab reaches)</li>
 * <li>E json: an entry of the surface (SwingFacts' format; "parent" indexes the surface's entries)</li>
 * <li>END</li>
 * </ul>
 * Milestone 6 (run 1, part N4) added, last, the surfaces OpenRocket's 3D views change, never with
 * openrocket.3d.disable: the design view of a window made while the Graphics page's "Enable 3D Graphics" is off
 * ("new/rocket-panel-3d-disabled", disabled3DSurface()), and, in a window of the design "new" shown on xvfb's display
 * whose view combo is switched to "3D Figure" (OpenRocket's own 3D view: LWJGL on xvfb's GLX, Mesa's llvmpipe; the
 * probe waits until it is made, live3DSurfaces()), the design view in 3D ("new/rocket-panel-3d"), with the pan mode on
 * ("new/rocket-panel-3d-pan") and View settings with the live view ("new/dialog/display-settings-3d"). While the 3D
 * view exists the keys its overlay asks for whenever the view's render thread has it repainted are left out of the
 * surfaces' records (withoutOverlayKeys()). The other surfaces show nothing a live 3D view changes (as RocketPanel.go3D() and
 * DisplaySettingsDialog read: the calipers' panel and popup exist in 2D alone).
 * <p>
 * usage: DesignTabInventoryProbe EXAMPLES COMPONENTS
 */
public class DesignTabInventoryProbe {

	/** The digests of the six component presets of the example designs (tests/core/rocket/preset/ExamplePresets.h). */
	static final Set<String> EXAMPLE_PRESET_DIGESTS = Set.of("e9c3e97d32e96762f65e051d74cb9fd7",
			"b595c8a31baaf325291d5c957f3940f8", "9a96b8806749e790db29bacfbc70eb1e", "18363dec5642206a109389ef48efcb32",
			"a59dec8e4034a2fee5955dbf4ff07f1c", "6f564a198c80de3af437608827fa1bc1");

	/** The example with a decal. */
	static final String DECAL_EXAMPLE = "A simple model rocket.ork";

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			bootstrap(new File(args[1]));
			File examples = new File(args[0]);
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				newDesign();
				decalDesign(new File(examples, DECAL_EXAMPLE));
			});
			// Milestone 6 (last, so that what the translator is asked for meanwhile reaches no earlier surface): the
			// design view with 3D disabled, then the surfaces a live 3D view changes.
			onEdt(DesignTabInventoryProbe::disabled3DSurface);
			live3DSurfaces();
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

	// ------------------------------------------------------------------------------------ output

	/** The entries of the current surface. */
	static int entryCount;

	/**
	 * Where the translator's record of the current surface starts (RecordingTranslator.mark()): before the window or
	 * the dialog that is walked was made.
	 */
	static int mark;

	static void surface(SwingFacts.Json surface) {
		System.out.println("SURFACE\t" + surface);
		entryCount = 0;
		SwingFacts.window = withoutOverlayKeys(RecordingTranslator.INSTANCE.since(mark));
		SwingFacts.asked = withoutOverlayKeys(RecordingTranslator.INSTANCE.since(0));
	}

	/**
	 * Whether the keys the 3D view's overlay asks the translator for are left out of the surfaces' records (while a
	 * live 3D view exists: live3DSurfaces()). The overlay (the 3D view's own RocketInfo, RocketFigure3d.java:131-133,
	 * and the HUD's hints) asks for them while it paints, on the event thread, whenever the view's render thread posts
	 * a repaint (HudOverlay.requestRepaint()): no walked widget shows such a text, and keeping them would make a text's
	 * keys (the footer's "Flight configuration:", also RocketInfo.FlightConfig) depend on when the render thread ran.
	 */
	static boolean withoutOverlay;

	static Set<String> withoutOverlayKeys(Set<String> keys) {
		if (withoutOverlay) {
			keys.removeIf(key -> key.startsWith("RocketInfo.") || key.startsWith("RocketFigure3d."));
		}
		return keys;
	}

	/** Starts the translator's record of the surfaces of what is made next. */
	static int mark() {
		mark = RecordingTranslator.INSTANCE.mark();
		return mark;
	}

	static void end() {
		System.out.println("END");
	}

	static final SwingFacts.Sink SINK = entry -> {
		System.out.println("E\t" + entry);
		return entryCount++;
	};

	static SwingFacts.Json surfaceOf(String id, String kind, String design, String selection) {
		return new SwingFacts.Json().put("id", id).put("kind", kind).put("design", design).put("selection", selection);
	}

	static SwingFacts.Walk walk() {
		return new SwingFacts.Walk(SINK, new SwingFacts.Options());
	}

	// ------------------------------------------------------------------------------------ the window

	static TreeSelectionModel selectionModel(BasicFrame frame) {
		return (TreeSelectionModel) SwingFacts.field(frame, "componentSelectionModel");
	}

	static void select(BasicFrame frame, RocketComponent... components) {
		TreePath[] paths = new TreePath[components.length];
		for (int i = 0; i < components.length; i++) {
			paths[i] = ComponentTreeModel.makeTreePath(components[i]);
		}
		selectionModel(frame).setSelectionPaths(paths);
	}

	/** The window's menus, popup and design panel with @p selection selected. */
	static void windowSurfaces(BasicFrame frame, String design, String selection) {
		JMenuBar bar = frame.getJMenuBar();
		surface(surfaceOf(design + "/" + selection + "/menubar", "menubar", design, selection));
		SwingFacts.Walk walk = walk();
		for (int i = 0; i < bar.getMenuCount(); i++) {
			walk.component(bar.getMenu(i), -1);
		}
		end();

		JPopupMenu popup = (JPopupMenu) SwingFacts.field(frame, "popupMenu");
		// As the popup becomes visible: its listener shows "Disable"/"Enable" for stages only.
		for (PopupMenuListener listener : popup.getPopupMenuListeners()) {
			listener.popupMenuWillBecomeVisible(new PopupMenuEvent(popup));
		}
		surface(surfaceOf(design + "/" + selection + "/popup", "popup", design, selection));
		walk().popup(popup, -1);
		end();

		surface(surfaceOf(design + "/" + selection + "/design-panel", "design-panel", design, selection));
		walk().component((Component) SwingFacts.field(frame, "designPanel"), -1);
		end();
	}

	/** The design view's ribbon (with the cells), rotation control and footer as the surface @p surface. */
	static void rocketPanelSurface(RocketPanel panel, SwingFacts.Json surface) {
		JPanel ribbon = (JPanel) SwingFacts.field(panel, "ribbon");
		SwingFacts.Options options = new SwingFacts.Options();
		options.cellContainers.add(ribbon);
		// The figure, its rulers and the 3D view hold no widget of their own.
		options.skip = c -> c == SwingFacts.field(panel, "figureHolder");
		surface(surface);
		new SwingFacts.Walk(SINK, options).children(panel, -1);
		end();
	}

	/** The design view: its ribbon (with the cells), rotation control and footer, the calipers' panel and popup. */
	static void rocketPanelSurfaces(BasicFrame frame, String design) throws Exception {
		RocketPanel panel = frame.getRocketPanel();
		rocketPanelSurface(panel, surfaceOf(design + "/rocket-panel", "rocket-panel", design, null));

		// The calipers on: the ribbon's caliper panel shows.
		AbstractButton calipers = (AbstractButton) SwingFacts.field(panel, "showCalipersButton");
		calipers.doClick();
		JPanel caliperPanel = (JPanel) SwingFacts.field(panel, "caliperRibbonPanel");
		surface(surfaceOf(design + "/calipers", "calipers", design, null));
		walk().component(caliperPanel, -1);
		end();
		calipers.doClick();
	}

	/**
	 * The caliper position popup of caliper 1: RocketPanel shows it below the diamond button, which must be showing,
	 * so the window is shown (on xvfb's display) for it, last.
	 */
	static void caliperPopupSurface(BasicFrame frame, String design) throws Exception {
		RocketPanel panel = frame.getRocketPanel();
		frame.setVisible(true);
		AbstractButton calipers = (AbstractButton) SwingFacts.field(panel, "showCalipersButton");
		calipers.doClick();
		JPanel caliperPanel = (JPanel) SwingFacts.field(panel, "caliperRibbonPanel");
		AbstractButton diamond = null;
		for (Component c : find(caliperPanel, AbstractButton.class)) {
			if (SwingFacts.message("RocketPanel.popup.CaliperDiamond1.ttip").equals(((AbstractButton) c).getToolTipText())) {
				diamond = (AbstractButton) c;
			}
		}
		if (diamond == null) {
			throw new IllegalStateException("no caliper 1 button");
		}
		mark();
		diamond.doClick();
		JPopupMenu popup = null;
		for (javax.swing.MenuElement e : MenuSelectionManager.defaultManager().getSelectedPath()) {
			if (e instanceof JPopupMenu p) {
				popup = p;
			}
		}
		if (popup == null) {
			// A popup that is not part of a menu selection: find it among the window's popups.
			for (Window w : Window.getWindows()) {
				for (Component c : find(w, JPopupMenu.class)) {
					if (c.isShowing()) {
						popup = (JPopupMenu) c;
					}
				}
			}
		}
		if (popup == null) {
			throw new IllegalStateException("the caliper position popup did not show");
		}
		surface(surfaceOf(design + "/caliper-popup", "caliper-popup", design, null));
		walk().popup(popup, -1);
		end();
		popup.setVisible(false);
		calipers.doClick();
		frame.setVisible(false);
	}

	static List<Component> find(Container root, Class<?> type) {
		List<Component> found = new ArrayList<>();
		for (Component c : root.getComponents()) {
			if (type.isInstance(c)) {
				found.add(c);
			}
			if (c instanceof Container k) {
				found.addAll(find(k, type));
			}
		}
		return found;
	}

	// ------------------------------------------------------------------------------------ the dialogs

	static void dialogSurface(String id, String design, Window dialog, SwingFacts.Json extra) {
		SwingFacts.Json s = surfaceOf(id, "dialog", design, null);
		if (dialog instanceof Dialog d) {
			s.put("title", d.getTitle());
			s.put("modal", d.isModal());
		}
		if (extra != null) {
			s.put("opened", extra);
		}
		surface(s);
		walk().component(((javax.swing.RootPaneContainer) dialog).getContentPane(), -1);
		end();
		dialog.dispose();
	}

	/** The configuration dialog of @p component (and the components of @p others with it, as Edit opens them). */
	static void configSurface(BasicFrame frame, OpenRocketDocument doc, String design, String id,
			RocketComponent component, RocketComponent... others) throws Exception {
		// No previous tab: every dialog opens as it opens first.
		Field previous = ComponentConfigDialog.class.getDeclaredField("previousSelectedTab");
		previous.setAccessible(true);
		previous.set(null, null);
		mark();
		if (others.length == 0) {
			ComponentConfigDialog.showDialog(frame, doc, component, false);
		} else {
			RocketComponent[] all = new RocketComponent[others.length + 1];
			all[0] = component;
			System.arraycopy(others, 0, all, 1, others.length);
			select(frame, all);
			frame.getRocketActions().getEditAction().actionPerformed(new ActionEvent(frame, 0, "edit"));
		}
		ComponentConfigDialog dialog = ComponentConfigDialog.getDialog();
		SwingFacts.Json s = surfaceOf(design + "/config/" + id, "config-dialog", design, null);
		s.put("component", component.getClass().getSimpleName());
		if (others.length > 0) {
			List<String> classes = new ArrayList<>();
			for (RocketComponent other : others) {
				classes.add(other.getClass().getSimpleName());
			}
			s.putStrings("with", classes);
		}
		s.put("title", dialog.getTitle());
		s.put("modal", dialog.isModal());
		surface(s);
		SwingFacts.Options options = new SwingFacts.Options();
		String appearance = Application.getTranslator().get("RocketCompCfg.tab.Appearance");
		options.summaryPage = (tabs, i) -> !appearance.equals(tabs.getTitleAt(i));
		new SwingFacts.Walk(SINK, options).component(dialog.getContentPane(), -1);
		end();
		ComponentConfigDialog.disposeDialog();
	}

	// ------------------------------------------------------------------------------------ the designs

	/**
	 * The design "new": OpenRocket's new design whose sustainer holds a nose cone, a body tube and a transition, and the
	 * body tube the other 17 kinds, the UUIDs seeded from @p seed.
	 */
	record NewDesign(OpenRocketDocument doc, Rocket rocket, AxialStage stage, NoseCone nose, BodyTube body,
			Transition transition, List<RocketComponent> inner) {
	}

	static NewDesign makeNewDesign(String seed) {
		DeterministicUuids.reseed(seed);
		OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
		Rocket rocket = doc.getRocket();
		AxialStage stage = (AxialStage) rocket.getChild(0);
		NoseCone nose = new NoseCone();
		stage.addChild(nose);
		BodyTube body = new BodyTube();
		stage.addChild(body);
		Transition transition = new Transition();
		stage.addChild(transition);
		List<RocketComponent> inner = List.of(new TrapezoidFinSet(), new EllipticalFinSet(), new FreeformFinSet(),
				new TubeFinSet(), new LaunchLug(), new RailButton(), new InnerTube(), new TubeCoupler(),
				new CenteringRing(), new Bulkhead(), new EngineBlock(), new Parachute(), new Streamer(),
				new ShockCord(), new MassComponent(), new ParallelStage(), new PodSet());
		for (RocketComponent c : inner) {
			body.addChild(c);
		}
		return new NewDesign(doc, rocket, stage, nose, body, transition, inner);
	}

	static void newDesign() throws Exception {
		NewDesign made = makeNewDesign("design-tab new");
		OpenRocketDocument doc = made.doc();
		Rocket rocket = made.rocket();
		AxialStage stage = made.stage();
		NoseCone nose = made.nose();
		BodyTube body = made.body();
		Transition transition = made.transition();
		List<RocketComponent> inner = made.inner();
		int frameMark = mark();
		BasicFrame frame = new BasicFrame(doc);
		String design = "new";

		// The window as BasicFrame selects at its start (the sustainer), then with a massive component, two of
		// different classes, and the rocket.
		// The window's surfaces: what the translator was asked for since the window was made.
		windowSurfaces(frame, design, "stage");
		select(frame, body);
		windowSurfaces(frame, design, "body-tube");
		select(frame, nose, body);
		windowSurfaces(frame, design, "nose-cone+body-tube");
		select(frame, rocket);
		windowSurfaces(frame, design, "rocket");
		select(frame, stage);
		rocketPanelSurfaces(frame, design);

		// Every kind's configuration dialog, the Rocket's (File > Properties) first, then a mixed selection's.
		List<RocketComponent> all = new ArrayList<>();
		all.add(rocket);
		all.add(stage);
		all.add(nose);
		all.add(body);
		all.add(transition);
		all.addAll(inner);
		for (RocketComponent c : all) {
			configSurface(frame, doc, design, c.getClass().getSimpleName(), c);
		}
		configSurface(frame, doc, design, "NoseCone+BodyTube", nose, body);
		select(frame, stage);

		// The preferences: the tabs, with the pages Milestone 5 ports.
		preferencesSurface(frame, design);

		// The dialogs the tab reaches.
		mark();
		dialogSurface(design + "/dialog/scale", design, new ScaleDialog(doc, new ArrayList<>(List.of(body)), frame),
				new SwingFacts.Json().put("from", "Edit > Scale...").put("selection", "BodyTube"));
		FreeformFinSet freeform = (FreeformFinSet) inner.get(2);
		mark();
		dialogSurface(design + "/dialog/scale-fin", design,
				new ScaleDialog(doc, new ArrayList<>(List.of(freeform)), frame, true),
				new SwingFacts.Json().put("from", "Point Actions > Scale Fin").put("selection", "FreeformFinSet"));
		// As MaterialModel.addCustomMaterial() makes it for the body tube's material.
		Material material = body.getMaterial();
		mark();
		dialogSurface(design + "/dialog/custom-material", design,
				new CustomMaterialDialog(frame, material, true, false, true,
						Application.getTranslator().get("MaterialModel.title.Defcustmat")),
				new SwingFacts.Json().put("from", "the material combo's Add custom material").put("selection",
						"BodyTube"));
		mark();
		dialogSurface(design + "/dialog/display-settings", design,
				new DisplaySettingsDialog(frame, frame.getRocketPanel()),
				new SwingFacts.Json().put("from", "View settings"));
		captureSurface(frame, design);
		mark();
		dialogSurface(design + "/dialog/edit-decal", design, new EditDecalDialog(frame, true, 1),
				new SwingFacts.Json().put("from", "the Appearance tab's Edit").put("usage", 1));
		mark();
		dialogSurface(design + "/dialog/edit-decal-shared", design, new EditDecalDialog(frame, true, 2),
				new SwingFacts.Json().put("from", "the Appearance tab's Edit").put("usage", 2));
		textureSurface(frame, design, "texture-body-tube", body);
		textureSurface(frame, design, "texture-fin-set", inner.get(0));
		mark();
		dialogSurface(design + "/dialog/about", design, new AboutDialog(frame),
				new SwingFacts.Json().put("from", "Help > About"));
		mark();
		dialogSurface(design + "/dialog/license", design, new LicenseDialog(frame),
				new SwingFacts.Json().put("from", "Help > License"));

		caliperPopupSurface(frame, design);
		frame.dispose();
	}

	static void decalDesign(File file) throws Exception {
		DeterministicUuids.reseed("design-tab decals");
		OpenRocketDocument doc = new GeneralRocketLoader(file).load();
		doc.setFile(file);
		doc.setSaved(true);
		int frameMark = mark();
		BasicFrame frame = new BasicFrame(doc);
		String design = "decals";
		JMenuBar bar = frame.getJMenuBar();
		surface(surfaceOf(design + "/stage/menubar", "menubar", design, "stage"));
		SwingFacts.Walk walk = walk();
		for (int i = 0; i < bar.getMenuCount(); i++) {
			walk.component(bar.getMenu(i), -1);
		}
		end();
		// The body tube, which holds the decal.
		BodyTube body = null;
		for (RocketComponent c : doc.getRocket()) {
			if (c instanceof BodyTube b && body == null) {
				body = b;
			}
		}
		select(frame, body);
		mark = frameMark;
		JPopupMenu popup = (JPopupMenu) SwingFacts.field(frame, "popupMenu");
		for (PopupMenuListener listener : popup.getPopupMenuListeners()) {
			listener.popupMenuWillBecomeVisible(new PopupMenuEvent(popup));
		}
		surface(surfaceOf(design + "/body-tube/popup", "popup", design, "body-tube"));
		walk().popup(popup, -1);
		end();
		configSurface(frame, doc, design, "BodyTube", body);
		mark();
		dialogSurface(design + "/dialog/export-decals", design, new ExportDecalSelectionDialog(frame, doc.getDecalList()),
				new SwingFacts.Json().put("from", "File > Save decal images..."));
		frame.dispose();
	}

	// ------------------------------------------------------------------------------------ the 3D view (Milestone 6)

	static final long WAIT_SECONDS = 120;

	/**
	 * Waits (off the event thread) until @p panel's 3D view is made (its scene controller exists) and has rendered a
	 * frame, then until it has run every task queued for its render thread and the event thread has handled what the
	 * view posted while it was made (its zoom state, which the ribbon's zoom combo shows).
	 */
	static void waitForLiveView(RocketPanel panel) throws Exception {
		long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(WAIT_SECONDS);
		while (true) {
			boolean[] ready = { false };
			onEdt(() -> ready[0] = panel.getFigure3d().getSceneController() != null
					&& panel.getFigure3d().getCanvasRenderCallCount() > 0);
			if (ready[0]) {
				break;
			}
			if (System.nanoTime() > end) {
				throw new IllegalStateException("the 3D view was not made in " + WAIT_SECONDS
						+ " s (no OpenGL 3.3 on xvfb's display?)");
			}
			Thread.sleep(100);
		}
		Scene3DOrchestrator[] orchestrator = new Scene3DOrchestrator[1];
		onEdt(() -> orchestrator[0] = panel.getFigure3d().getSceneController());
		CountDownLatch done = new CountDownLatch(1);
		orchestrator[0].enqueueGlTask(done::countDown);
		if (!done.await(WAIT_SECONDS, TimeUnit.SECONDS)) {
			throw new IllegalStateException("the 3D view ran no frame in " + WAIT_SECONDS + " s");
		}
		onEdt(() -> {
		});
		onEdt(() -> {
		});
	}

	/**
	 * What a live 3D view changes (Milestone 6, run 1, part N4), never with openrocket.3d.disable: a window of the
	 * design "new" (made again, seeded) shown on xvfb's display, its view switched to "3D Figure" through the view combo
	 * and its 3D view made (OpenRocket's own: LWJGL on xvfb's GLX, Mesa's llvmpipe). The surfaces: the design view in 3D
	 * (the pan toggle enabled with its tooltip, the rotation control disabled, the calipers' toggle disabled), with the
	 * pan mode on (the toggle's and the footer's texts), and View settings with the live view (the "3D Rendering" box's
	 * and the Advanced tab's controls enabled, without the hint "Open a 3D view to adjust live rendering settings.").
	 */
	static void live3DSurfaces() throws Exception {
		BasicFrame[] frame = new BasicFrame[1];
		withoutOverlay = true;
		onEdt(() -> {
			NewDesign made = makeNewDesign("design-tab live 3D");
			mark();
			frame[0] = new BasicFrame(made.doc());
			frame[0].setVisible(true);
			JComboBox<?> views = (JComboBox<?>) SwingFacts.field(frame[0].getRocketPanel(), "viewSelector");
			views.setSelectedItem(RocketPanel.VIEW_TYPE.Figure3D);
		});
		RocketPanel panel = frame[0].getRocketPanel();
		waitForLiveView(panel);
		onEdt(() -> {
			String view = RocketPanel.VIEW_TYPE.Figure3D.toString();
			rocketPanelSurface(panel, surfaceOf("new/rocket-panel-3d", "rocket-panel", "new", null).put("opened",
					new SwingFacts.Json().put("view", view)));
			AbstractButton pan = (AbstractButton) SwingFacts.field(panel, "panViewButton");
			pan.doClick();
			rocketPanelSurface(panel, surfaceOf("new/rocket-panel-3d-pan", "rocket-panel", "new", null).put("opened",
					new SwingFacts.Json().put("view", view).put("panMode", true)));
			pan.doClick();
			mark();
			dialogSurface("new/dialog/display-settings-3d", "new", new DisplaySettingsDialog(frame[0], panel),
					new SwingFacts.Json().put("from", "View settings").put("view", view));
			panel.getFigure3d().cleanup();
			frame[0].dispose();
		});
	}

	/**
	 * The design view of a window made while the Graphics page's "Enable 3D Graphics" is off (the application's
	 * OpenGLIsEnabled false, as a user leaves it; not openrocket.3d.disable): its view combo offers the three 2D views
	 * alone (RocketPanel.VIEW_TYPE.getAvailableViewTypes(false)), for the test of the combo's items (O-M6-24). The window
	 * is made, never shown; the preference is put back.
	 */
	static void disabled3DSurface() throws Exception {
		ApplicationPreferences preferences = Application.getPreferences();
		preferences.putBoolean(ApplicationPreferences.OPENGL_ENABLED, false);
		NewDesign made = makeNewDesign("design-tab 3D disabled");
		mark();
		BasicFrame frame = new BasicFrame(made.doc());
		rocketPanelSurface(frame.getRocketPanel(), surfaceOf("new/rocket-panel-3d-disabled", "rocket-panel", "new",
				null).put("opened", new SwingFacts.Json().put("enable3D", false)));
		frame.dispose();
		preferences.putBoolean(ApplicationPreferences.OPENGL_ENABLED, true);
	}

	static void preferencesSurface(BasicFrame frame, String design) throws Exception {
		Constructor<PreferencesDialog> ctor = PreferencesDialog.class.getDeclaredConstructor(BasicFrame.class, int.class);
		ctor.setAccessible(true);
		mark();
		PreferencesDialog prefs = ctor.newInstance(frame, PreferencesDialog.TAB_GENERAL);
		SwingFacts.Json s = surfaceOf(design + "/preferences", "preferences", design, null);
		s.put("title", prefs.getTitle());
		s.put("modal", prefs.isModal());
		surface(s);
		JTabbedPane top = (JTabbedPane) find(prefs.getContentPane(), JTabbedPane.class).get(0);
		SwingFacts.Options options = new SwingFacts.Options();
		// The pages of Milestone 5 (UI, Materials, Graphics); the others are pinned by the preferences family.
		Set<String> walked = Set.of(Application.getTranslator().get("pref.dlg.tab.UI"),
				Application.getTranslator().get("pref.dlg.tab.Materials"),
				Application.getTranslator().get("pref.dlg.tab.Graphics"));
		options.skip = c -> {
			if (c.getParent() == top) {
				int index = top.indexOfComponent(c);
				return index >= 0 && !walked.contains(top.getTitleAt(index));
			}
			return false;
		};
		new SwingFacts.Walk(SINK, options).component(prefs.getContentPane(), -1);
		end();
		prefs.dispose();
	}

	/** The capture dialog, which RocketPanel shows modally: walked and closed from inside its modal loop. */
	static void captureSurface(BasicFrame frame, String design) throws Exception {
		Exception[] failed = new Exception[1];
		boolean[] walked = new boolean[1];
		Runnable[] attempt = new Runnable[1];
		int[] tries = new int[1];
		String title = Application.getTranslator().get("RocketPanel.dlg.captureDesignView.title");
		attempt[0] = () -> {
			for (Window w : Window.getWindows()) {
				if (w instanceof JDialog d && d.isVisible() && title.equals(d.getTitle())) {
					try {
						dialogSurface(design + "/dialog/capture", design, d,
								new SwingFacts.Json().put("from", "Capture"));
					} catch (Exception e) {
						failed[0] = e;
					}
					walked[0] = true;
					return;
				}
			}
			if (++tries[0] > 100) {
				failed[0] = new IllegalStateException("the capture dialog did not show");
				return;
			}
			SwingUtilities.invokeLater(attempt[0]);
		};
		SwingUtilities.invokeLater(attempt[0]);
		AbstractButton capture = null;
		for (Component c : find(frame.getRocketPanel(), AbstractButton.class)) {
			if (Application.getTranslator().get("RocketPanel.btn.captureDesignView")
					.equals(((AbstractButton) c).getText())) {
				capture = (AbstractButton) c;
			}
		}
		if (capture == null) {
			throw new IllegalStateException("no Capture button");
		}
		mark();
		capture.doClick();
		if (failed[0] != null) {
			throw failed[0];
		}
		if (!walked[0]) {
			throw new IllegalStateException("the capture dialog was not walked");
		}
	}

	/** The Create texture dialog's panel (TextureCreationDialog shows it in a JOptionPane). */
	static void textureSurface(BasicFrame frame, String design, String id, RocketComponent component) {
		mark();
		TextureCreationDialog dialog = new TextureCreationDialog(frame, component);
		SwingFacts.Json s = surfaceOf(design + "/dialog/" + id, "dialog", design, null);
		s.put("title", Application.getTranslator().get("AppearanceCfg.createTexture.dialog.title"));
		s.put("opened", new SwingFacts.Json().put("from", "the Appearance tab's Create texture").put("selection",
				component.getClass().getSimpleName()));
		surface(s);
		walk().component((Component) SwingFacts.field(dialog, "dialogPanel"), -1);
		end();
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

	static void bootstrap(File components) throws Exception {
		// Before anything makes a UUID.
		DeterministicUuids.install();
		DeterministicUuids.reseed("design-tab");
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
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
				bind(WatchService.class).to(WatchServiceImpl.class).in(Scopes.SINGLETON);
				bind(Translator.class).toInstance(RecordingTranslator.INSTANCE);
			}
		};
		Injector injector = Guice.createInjector(
				Modules.override(new info.openrocket.swing.ServicesForTesting()).with(overrides), new PluginModule());
		Application.setInjector(injector);
		addExamplePresets(presets, components);
	}
}
