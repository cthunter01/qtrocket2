package info.qtrocket.guireference;

import java.awt.Component;
import java.awt.Point;
import java.awt.Toolkit;
import java.awt.event.InputEvent;
import java.awt.event.KeyEvent;
import java.awt.event.MouseEvent;
import java.math.BigDecimal;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.Callable;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.ExecutionException;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.TimeoutException;

import javax.swing.AbstractButton;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.tree.TreePath;
import javax.swing.tree.TreeSelectionModel;

import org.joml.Matrix4f;
import org.joml.Vector3f;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonPrimitive;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.configdialog.ComponentConfigDialog;
import info.openrocket.swing.gui.figure3d.RocketFigure3d;
import info.openrocket.swing.gui.figure3d.geometry.Vertex;
import info.openrocket.swing.gui.figure3d.math.DefaultRaycaster;
import info.openrocket.swing.gui.figure3d.scene.graph.Camera;
import info.openrocket.swing.gui.figure3d.scene.graph.SceneObject;
import info.openrocket.swing.gui.figure3d.scene.orchestration.Scene3DOrchestrator;
import info.openrocket.swing.gui.figure3d.scene.properties.Figure3DPreferences;
import info.openrocket.swing.gui.figure3d.scene.properties.ViewportDimensions;
import info.openrocket.swing.gui.figure3d.ui.GLScenePanel;
import info.openrocket.swing.gui.main.componenttree.ComponentTreeModel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.scalefigure.ScaleSelector;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.utils.CustomClickCountListener;

/**
 * OpenRocket's live 3D view in the design view of a version 5 scenario (Milestone 6): the RocketPanel of
 * {@link DesignTab} made without openrocket.3d.disable, so that its view combo offers the three 3D views and choosing
 * one makes OpenRocket's own 3D view (RocketFigure3d with its GLScenePanel: LWJGL on Xvfb's GLX, Mesa's llvmpipe),
 * and the steps of version 5 that act on it, each as a user does it (README.md, "Version 5"):
 * <ul>
 * <li>the view combo's entry chosen by its text (JComboBox.setSelectedItem, as a choice in its popup: RocketPanel's
 * ViewTypeComboBoxModel switches the view, go3D or go2D), and, for a 3D view, the wait until it is live;</li>
 * <li>a click on the 3D view: the point is found through OpenRocket's own camera and raycaster on the view's render
 * thread (clickPoint()), and the press, the release and the click of the left button, with the key held, are
 * dispatched to the canvas (GLScenePanel's mouse handler, which hands the click to the render thread's pick:
 * DefaultSceneInputProcessor.processClickInput, Scene.updateSelection, RocketFigure3d's selection bridge, RocketPanel's
 * click counter and handleComponentMouseClick on the event dispatch thread); a double click is two such clicks, the
 * second as soon as RocketPanel counted the first (CustomClickCountListener: 600 ms);</li>
 * <li>the zoom selector's level and its Zoom to fit button, the key F on the canvas (held for two frames: its
 * KeyboardHandler polls the keys once per frame), the pan toggle and the key Escape (RocketPanel's key binding
 * exitTransientRocketPanelMode of the window).</li>
 * </ul>
 * The 3D view runs its scene, its input and its camera on a render thread of its own ("figure3d-render", the frames of
 * SharedCanvasRenderScheduler), where the tool reads the camera and casts its rays too (Scene3DOrchestrator's GL tasks,
 * run at the start of a frame). A step that waits for the view runs on the tool's own thread (Scenario.OFF_EDT_KINDS)
 * and hands its Swing work to the event dispatch thread ({@link Edt}); the others run there as every step of version 4.
 * <p>
 * The record's member "designView" (README.md, "state.json", version 5): the view combo's entry and items, the ribbon,
 * the 3D view's size, the camera after a discrete action (a 3D view chosen, a zoom, F), the dialog a double click
 * opened, the design's 3D document preferences and the application's 3D preferences. No pixel, no text of the 3D
 * view's overlay and no colour it shows.
 */
final class DesignView3D {

	/** The longest wait for the 3D view: its first frame on llvmpipe, a frame, a pick (milliseconds). */
	private static final long WAIT_MILLIS = 120_000;
	/**
	 * How long a single click's step lasts at least, from its click (milliseconds): RocketPanel counts the 3D view's
	 * clicks by the wall clock (CustomClickCountListener, 600 ms), so that a click of the next step must come later.
	 */
	private static final long AFTER_CLICK_MILLIS = 1_000;
	/** RocketPanel's double click interval (CustomClickCountListener's default, RocketPanel.java:581). */
	private static final long DOUBLE_CLICK_MILLIS = 600;
	/** The window pixels around a click point that must pick the same as the point (left, right, above, below). */
	private static final int CLICK_MARGIN = 2;
	/** The cells of the grid over a component's projected bounds that clickPoint() tries after the centre. */
	private static final int COMPONENT_GRID = 16;
	/** The columns and rows of the grid over the 3D view where clickPoint() looks for a point that picks nothing. */
	private static final int EMPTY_COLUMNS = 16;
	private static final int EMPTY_ROWS = 9;

	/** The design's 3D document preferences (DocumentPreferences.PREF_3D_*: the eleven View settings stores). */
	static final List<String> DOCUMENT_KEYS = List.of(DocumentPreferences.PREF_3D_BACKGROUND_COLOR,
			DocumentPreferences.PREF_3D_TEXT_COLOR, DocumentPreferences.PREF_3D_RENDER_QUALITY,
			DocumentPreferences.PREF_3D_SHADOWS_ENABLED, DocumentPreferences.PREF_3D_AMBIENT_OCCLUSION_ENABLED,
			DocumentPreferences.PREF_3D_ROUGHNESS_BUMP_ENABLED, DocumentPreferences.PREF_3D_ORIGIN_AXES_VISIBLE,
			DocumentPreferences.PREF_3D_LIGHT_VISUALIZERS_VISIBLE,
			DocumentPreferences.PREF_3D_CAMERA_POINT_OF_INTEREST_VISIBLE, DocumentPreferences.PREF_3D_ROTATE_ROCKET_ON_DRAG,
			DocumentPreferences.PREF_3D_CARET_SCALE_WITH_VIEW);

	/**
	 * The application's 3D preferences: the Graphics page's (GraphicsPreferencesPanel) and those View settings' Save as
	 * Default stores (Figure3DPreferences.save, the default 3D colours of SwingPreferences).
	 */
	static final List<String> APPLICATION_KEYS = List.of(ApplicationPreferences.OPENGL_ENABLED,
			ApplicationPreferences.OPENGL_RENDER_QUALITY, ApplicationPreferences.OPENGL_ENABLE_AA,
			ApplicationPreferences.OPENGL_ENABLE_MSAA, ApplicationPreferences.OPENGL_ENABLE_SHADOWS,
			ApplicationPreferences.OPENGL_ENABLE_AMBIENT_OCCLUSION,
			ApplicationPreferences.OPENGL_REDUCE_EFFECTS_DURING_INTERACTION,
			ApplicationPreferences.OPENGL_ENABLE_ROUGHNESS_BUMP, ApplicationPreferences.OPENGL_SHOW_ORIGIN_AXES,
			ApplicationPreferences.OPENGL_SHOW_LIGHT_VISUALIZERS,
			ApplicationPreferences.OPENGL_SHOW_CAMERA_POINT_OF_INTEREST,
			ApplicationPreferences.OPENGL_DRAG_ROTATION_SENSITIVITY, ApplicationPreferences.OPENGL_ROTATE_ROCKET_ON_DRAG,
			ApplicationPreferences.OPENGL_SCALE_CARETS_WITH_VIEW, SwingPreferences.DEFAULT_3D_BACKGROUND_COLOR,
			SwingPreferences.DEFAULT_3D_TEXT_COLOR);

	private final OpenRocketDocument document;
	private final RocketPanel rocketPanel;
	private final TreeSelectionModel treeSelection;
	private final DesignTab designTab;
	/** The camera after the step's discrete action, for its record (null for every other step). */
	private volatile JsonObject camera;
	/** The configuration dialog the step's double click opened, for its record (null for every other step). */
	private volatile JsonObject doubleClickDialog;
	/** The view combo's items of the window File &gt; New made in the step, for its record (null for other steps). */
	private JsonArray newWindowViews;

	/**
	 * The live 3D view of @p rocketPanel, the design view of @p designTab (over the component tree's selection
	 * @p treeSelection) of the window of @p document.
	 */
	DesignView3D(OpenRocketDocument document, RocketPanel rocketPanel, TreeSelectionModel treeSelection,
			DesignTab designTab) {
		this.document = document;
		this.rocketPanel = rocketPanel;
		this.treeSelection = treeSelection;
		this.designTab = designTab;
	}

	/** Before a step (on the event dispatch thread): its record holds what this step left. */
	void beginStep() {
		camera = null;
		doubleClickDialog = null;
		newWindowViews = null;
	}

	// ------------------------------------------------------------------ the steps on the tool's thread

	/** Runs a step of Scenario.OFF_EDT_KINDS on the tool's own thread (never the event dispatch thread). */
	void run(Scenario.Step step) throws Exception {
		if (javax.swing.SwingUtilities.isEventDispatchThread()) {
			throw new IllegalStateException("a step of the 3D view runs off the event dispatch thread");
		}
		switch (step.kind()) {
			case SELECT_VIEW -> selectView(step.item());
			case CLICK_3D -> click(step);
			case ZOOM_LEVEL -> zoomLevel(step.item());
			case ZOOM_TO_FIT -> zoomToFit();
			case KEY -> key(step.key());
			default -> throw new IllegalStateException("no step of the 3D view: " + step.kind().name);
		}
	}

	/**
	 * After every step of version 5 and after File &gt; Open (on the tool's thread): the design view's layout quiet
	 * (settleLayout), and while a 3D view shows, two of its frames (the GL work the step queued, a scene rebuild, the
	 * selection's outline, has run) and its viewport the size of its canvas, and the event dispatch thread's queue, so
	 * that the record and the next step see the view settled.
	 */
	void settle() throws Exception {
		settleLayout();
		Scene3DOrchestrator orchestrator = Edt.call(() -> is3dShown() ? figure3d().getSceneController() : null);
		if (orchestrator != null) {
			frames(orchestrator, "the end of the step");
			settleViewport(orchestrator);
		}
		Edt.flush();
		Edt.flush();
	}

	/** How many turns of the event queue the design view's layout must stay the same to be quiet (settleLayout). */
	private static final int QUIET_TURNS = 5;

	/**
	 * Waits (on the tool's thread) until the design view's layout is quiet: the layout its frame has pending done
	 * (JRootPane.validate(), the layout Swing's RepaintManager does at its next turn of the event queue: a component
	 * left invalid without a revalidate() would otherwise keep an earlier layout until the next one) and the 3D view's
	 * size the same over QUIET_TURNS turns of the event queue. RocketPanel's ribbon and footer are SingleRowScrollPanes,
	 * which show or hide their horizontal scroll bar through posted component events and a revalidate() (its 20 pixels
	 * are the 3D view's while hidden), so that the layout of a new window takes a few turns to settle.
	 */
	private void settleLayout() throws Exception {
		long end = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(WAIT_MILLIS);
		int[] last = null;
		int quiet = 0;
		while (quiet < QUIET_TURNS) {
			int[] now = Edt.call(() -> {
				designTab.window().getRootPane().validate();
				return new int[] { figure3d().getWidth(), figure3d().getHeight() };
			});
			Edt.flush();
			quiet = last != null && java.util.Arrays.equals(last, now) ? quiet + 1 : 0;
			last = now;
			if (System.nanoTime() > end) {
				throw new IllegalStateException("the design view's layout did not settle: " + java.util.Arrays.toString(
						now));
			}
		}
	}

	/**
	 * Waits (on the tool's thread) until the 3D view's viewport has the size of its canvas (a resize reaches the view
	 * at the start of a frame: GLScenePanel.handlePendingResize), with two frames after each look.
	 */
	private void settleViewport(Scene3DOrchestrator orchestrator) throws Exception {
		long end = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(WAIT_MILLIS);
		while (true) {
			int[] canvas = Edt.call(() -> {
				Component c = canvas();
				return new int[] { c.getWidth(), c.getHeight() };
			});
			int[] viewport = onGl(orchestrator, () -> new int[] { orchestrator.getViewport().getWindowWidth(),
					orchestrator.getViewport().getWindowHeight() }, "the viewport");
			if (canvas[0] == viewport[0] && canvas[1] == viewport[1] && canvas[0] > 0 && canvas[1] > 0) {
				return;
			}
			if (System.nanoTime() > end) {
				throw new IllegalStateException("the 3D view's viewport " + viewport[0] + "x" + viewport[1]
						+ " never took the canvas's size " + canvas[0] + "x" + canvas[1]);
			}
			frames(orchestrator, "the 3D view's layout");
			Edt.flush();
		}
	}

	/**
	 * The view combo's entry @p item chosen (by its text: RocketPanel.VIEW_TYPE.toString(), "3D Figure"), as a user
	 * chooses it in its popup; for a 3D view, the wait until the view is live (its first frame, its viewport the size
	 * of the canvas) and its camera, for the record.
	 */
	private void selectView(String item) throws Exception {
		boolean to3d = Edt.call(() -> {
			JComboBox<?> combo = viewSelector();
			if (!combo.isEnabled() || !combo.isShowing()) {
				throw new IllegalStateException("the view combo is disabled or not shown");
			}
			int index = -1;
			for (int i = 0; i < combo.getItemCount(); i++) {
				if (String.valueOf(combo.getItemAt(i)).equals(item)
						&& combo.getItemAt(i) != RocketPanel.VIEW_TYPE.SEPARATOR) {
					index = i;
				}
			}
			if (index < 0) {
				throw new IllegalArgumentException("the view combo has no entry " + item + ": " + items(combo));
			}
			if (combo.getSelectedIndex() == index) {
				throw new IllegalStateException("the view combo shows " + item + " already: it would check nothing");
			}
			RocketPanel.VIEW_TYPE type = (RocketPanel.VIEW_TYPE) combo.getItemAt(index);
			combo.setSelectedItem(type);
			if (rocketPanel.getCurrentViewType() != type) {
				throw new IllegalStateException("the design view did not switch to " + item);
			}
			return type.is3d;
		});
		if (to3d) {
			Scene3DOrchestrator orchestrator = waitForLiveView();
			camera = cameraOf(orchestrator);
		}
	}

	/**
	 * A click (or a double click) on the 3D view at a point whose pick is the step's component (or nothing), with its
	 * key held; checked against QtRocket's rules for the tree's selection (OpenRocket bugs 119 and 120 fixed), which
	 * OpenRocket's must match, and for a double click the configuration dialog of the component, which the step's
	 * answer closes ({"button": "ok"}).
	 */
	private void click(Scenario.Step step) throws Exception {
		List<String> names = new ArrayList<>();
		if (step.target() != null) {
			step.target().forEach(element -> names.add(element.occurrence() == 1 ? element.name()
					: element.name() + " #" + element.occurrence()));
		}
		String name = step.target() == null ? "nothing" : String.join(" > ", names);
		RocketComponent target = Edt.call(() -> step.target() == null ? null
				: ComponentPaths.resolve(document.getRocket(), step.target()));
		Scene3DOrchestrator orchestrator = require3d("a click on the 3D view");
		frames(orchestrator, "before the click");
		Point point = clickPoint(orchestrator, target, name);
		boolean isDouble = step.doubleClick() != null;
		Set<RocketComponent> expected = Edt.call(() -> expectedSelection(target, step.with(), isDouble));
		CustomClickCountListener counter = Edt.call(this::clickCounter);
		if (counter.getClickCount() != 0) {
			throw new IllegalStateException("RocketPanel still counts an earlier click of the 3D view (600 ms)");
		}
		int modifiers = modifiers(step.with());
		long clicked = System.nanoTime();
		Edt.call(() -> {
			dispatchClick(canvas(), point, modifiers, 1);
			return null;
		});
		awaitClickCount(counter, 1, clicked, name);
		if (isDouble) {
			Edt.call(() -> {
				dispatchClick(canvas(), point, modifiers, 2);
				return null;
			});
			awaitClickCount(counter, 2, clicked, name);
			// The margin of the double click (in the log): RocketPanel counts it within 600 ms of the first click.
			System.err.println("click3D: the double click on " + name + " was counted "
					+ TimeUnit.NANOSECONDS.toMillis(System.nanoTime() - clicked) + " ms after its first click");
		}
		Edt.flush();
		frames(orchestrator, "after the click");
		Edt.flush();
		if (isDouble) {
			Edt.call(() -> {
				answerDoubleClickDialog(target, step.answer());
				return null;
			});
		}
		Edt.call(() -> {
			requireSelection(expected, name, step.with());
			return null;
		});
		// The next click of the scenario comes after RocketPanel's click counter has reset (600 ms after this click).
		while (System.nanoTime() - clicked < TimeUnit.MILLISECONDS.toNanos(AFTER_CLICK_MILLIS)
				|| counter.getClickCount() != 0) {
			Thread.sleep(10);
			if (System.nanoTime() - clicked > TimeUnit.MILLISECONDS.toNanos(WAIT_MILLIS)) {
				throw new IllegalStateException("RocketPanel's click counter did not reset");
			}
		}
	}

	/** The zoom selector's level @p item (its text: "150%") chosen, as a user chooses it in its popup; the camera. */
	private void zoomLevel(String item) throws Exception {
		Scene3DOrchestrator orchestrator = require3d("the zoom steps of version 5 (the 3D view's zoom)");
		Edt.call(() -> {
			JComboBox<String> combo = scaleSelector().getScaleSelectorCombo();
			if (!combo.isEnabled() || !combo.isShowing()) {
				throw new IllegalStateException("the zoom selector is disabled or not shown");
			}
			boolean listed = false;
			for (int i = 0; i < combo.getItemCount(); i++) {
				listed |= combo.getItemAt(i).equals(item);
			}
			if (!listed) {
				throw new IllegalArgumentException("the zoom selector has no level " + item + ": " + items(combo));
			}
			if (item.equals(combo.getSelectedItem())) {
				throw new IllegalStateException("the zoom selector shows " + item + " already: it would check nothing");
			}
			combo.setSelectedItem(item);
			return null;
		});
		afterCameraAction(orchestrator, null, "the zoom level " + item);
	}

	/**
	 * The zoom selector's Zoom to fit button (RocketFigure3d.zoomToFit: the default side view, fitted); the camera. It
	 * must change the camera or the zoom selector (else it checks nothing).
	 */
	private void zoomToFit() throws Exception {
		Scene3DOrchestrator orchestrator = require3d("the zoom steps of version 5 (the 3D view's zoom)");
		JsonObject before = viewState(orchestrator);
		Edt.call(() -> {
			AbstractButton fit = scaleSelector().getZoomFitButton();
			if (!fit.isEnabled() || !fit.isShowing()) {
				throw new IllegalStateException("Zoom to fit is disabled or not shown");
			}
			fit.doClick(0);
			return null;
		});
		afterCameraAction(orchestrator, before, "Zoom to fit");
	}

	/**
	 * The key @p key: F on the 3D view's canvas, pressed for two of its frames (GLScenePanel's KeyboardHandler polls
	 * the keys held once per frame, GLScenePanel.handleKeyboardEvents: Scene3DOrchestrator.focusOnRocket(), which keeps
	 * the angles), then released, and the camera; Escape in the design view, a key event of its window, which
	 * RocketPanel's binding exitTransientRocketPanelMode (WHEN_IN_FOCUSED_WINDOW, RocketPanel.java:498-526) handles:
	 * the pan mode off (the step needs it on: Escape would change nothing).
	 */
	private void key(String key) throws Exception {
		Scene3DOrchestrator orchestrator = require3d("the key " + key);
		if (key.equals("F")) {
			JsonObject before = viewState(orchestrator);
			Edt.call(() -> {
				Component canvas = canvas();
				canvas.dispatchEvent(new KeyEvent(canvas, KeyEvent.KEY_PRESSED, System.currentTimeMillis(), 0,
						KeyEvent.VK_F, 'f'));
				return null;
			});
			frames(orchestrator, "the key F held");
			Edt.call(() -> {
				Component canvas = canvas();
				canvas.dispatchEvent(new KeyEvent(canvas, KeyEvent.KEY_RELEASED, System.currentTimeMillis(), 0,
						KeyEvent.VK_F, 'f'));
				return null;
			});
			afterCameraAction(orchestrator, before, "the key F");
			return;
		}
		Edt.call(() -> {
			if (!panViewButton().isSelected()) {
				throw new IllegalStateException("Escape changes nothing while the pan mode is off");
			}
			JComponent target = figure3d();
			target.dispatchEvent(new KeyEvent(target, KeyEvent.KEY_PRESSED, System.currentTimeMillis(), 0,
					KeyEvent.VK_ESCAPE, KeyEvent.CHAR_UNDEFINED));
			target.dispatchEvent(new KeyEvent(target, KeyEvent.KEY_RELEASED, System.currentTimeMillis(), 0,
					KeyEvent.VK_ESCAPE, KeyEvent.CHAR_UNDEFINED));
			if (panViewButton().isSelected()) {
				throw new IllegalStateException("Escape did not reach RocketPanel's key binding: the pan mode is on");
			}
			return null;
		});
	}

	/**
	 * After a zoom or F: the GL work and the zoom state published to the zoom selector, then the camera; the camera or
	 * the zoom selector must differ from @p before (viewState(); null: not checked, a zoom level the selector did not
	 * show).
	 */
	private void afterCameraAction(Scene3DOrchestrator orchestrator, JsonObject before, String what) throws Exception {
		frames(orchestrator, "the camera's action");
		Edt.flush();
		frames(orchestrator, "the zoom state");
		Edt.flush();
		settleLayout();
		settleViewport(orchestrator);
		camera = cameraOf(orchestrator);
		if (before != null && before.equals(viewState(orchestrator))) {
			throw new IllegalStateException(what + " left the camera and the zoom selector as they were: it checks"
					+ " nothing");
		}
	}

	/** The camera and the zoom selector's text, to compare. */
	private JsonObject viewState(Scene3DOrchestrator orchestrator) throws Exception {
		JsonObject state = new JsonObject();
		state.add("camera", cameraOf(orchestrator));
		state.addProperty("zoom", Edt.call(() -> String.valueOf(scaleSelector().getScaleSelectorCombo()
				.getSelectedItem())));
		return state;
	}

	// ------------------------------------------------------------------ the steps on the event dispatch thread

	/** The pan toggle clicked into @p checked (enabled in a 3D view only: RocketPanel.updatePanViewButtonAvailability). */
	void panView(boolean checked) {
		AbstractButton pan = panViewButton();
		if (!pan.isEnabled() || !pan.isShowing()) {
			throw new IllegalStateException("the pan toggle is disabled (a 2D view) or not shown");
		}
		if (pan.isSelected() == checked) {
			throw new IllegalStateException("the pan toggle is " + (checked ? "on" : "off") + " already");
		}
		pan.doClick(0);
	}

	/**
	 * File &gt; New (BasicFrame.newAction): of the new window only its design view is made (a RocketPanel of a new
	 * document, as BasicFrame's constructor makes it, BasicFrame.java:258-259; RocketPanel reads "Enable 3D Graphics"
	 * when it is made, RocketFigure3d.is3dEnabled(), RocketPanel.java:335-336), its view combo's items read for the
	 * record, and the window closed (the design view's 3D view cleaned up; nothing was shown). BasicFrame's constructor
	 * builds OpenRocket's whole window, which the tool does not make (FlightConfigurationTab.WindowFrame).
	 */
	void newWindow() {
		OpenRocketDocument newDocument = OpenRocketDocumentFactory.createNewRocket();
		RocketPanel panel = new RocketPanel(newDocument, null);
		JComboBox<?> combo = (JComboBox<?>) Reflection.get(RocketPanel.class, panel, "viewSelector");
		newWindowViews = items(combo);
		panel.getFigure3d().cleanup();
	}

	// ------------------------------------------------------------------ the record

	/** The record's member "designView" of a version 5 step (on the event dispatch thread; README.md, "state.json"). */
	void record(JsonObject object) {
		JsonObject view = new JsonObject();
		JComboBox<?> combo = viewSelector();
		view.addProperty("view", String.valueOf(combo.getSelectedItem()));
		view.add("views", items(combo));
		JsonObject ribbon = new JsonObject();
		AbstractButton pan = panViewButton();
		JsonObject panView = new JsonObject();
		panView.addProperty("enabled", pan.isEnabled());
		panView.addProperty("selected", pan.isSelected());
		ribbon.add("panView", panView);
		JsonObject rotation = new JsonObject();
		rotation.addProperty("enabled", ((Component) Reflection.get(RocketPanel.class, rocketPanel,
				"rotationControl")).isEnabled());
		ribbon.add("rotation", rotation);
		AbstractButton calipersButton = (AbstractButton) Reflection.get(RocketPanel.class, rocketPanel,
				"showCalipersButton");
		JsonObject calipers = new JsonObject();
		calipers.addProperty("visible", calipersButton.isVisible());
		calipers.addProperty("enabled", calipersButton.isEnabled());
		calipers.addProperty("selected", calipersButton.isSelected());
		ribbon.add("calipers", calipers);
		ribbon.addProperty("zoom", String.valueOf(scaleSelector().getScaleSelectorCombo().getSelectedItem()));
		view.add("ribbon", ribbon);
		RocketFigure3d figure3d = figure3d();
		view.add("canvas", ints(figure3d.getWidth(), figure3d.getHeight()));
		if (camera != null) {
			view.add("camera", camera);
		}
		if (doubleClickDialog != null) {
			view.add("doubleClick", doubleClickDialog);
		}
		if (newWindowViews != null) {
			JsonObject newWindow = new JsonObject();
			newWindow.add("views", newWindowViews);
			view.add("newWindow", newWindow);
		}
		view.add("documentPreferences", documentPreferences(document.getDocumentPreferences()));
		view.add("applicationPreferences", applicationPreferences());
		object.add("designView", view);
	}

	/**
	 * The design's 3D document preferences (DOCUMENT_KEYS) as @p preferences holds them: a key's value as stored (a
	 * colour "r,g,b", the level of detail the RenderQuality's ordinal, a flag a boolean); a key not stored is left out.
	 */
	static JsonObject documentPreferences(DocumentPreferences preferences) {
		JsonObject values = new JsonObject();
		for (String key : DOCUMENT_KEYS) {
			DocumentPreferences.DocumentPreference preference = preferences.getPreferencesMap().get(key);
			if (preference != null) {
				values.add(key, primitive(preference.getValue()));
			}
		}
		return values;
	}

	/**
	 * The application's 3D preferences (APPLICATION_KEYS) as OpenRocket reads them (the values its 3D view, the Graphics
	 * page and View settings use: Figure3DPreferences' getters, "Enable 3D Graphics" as RocketFigure3d.is3dEnabled()
	 * reads it, SwingPreferences' default 3D colours), by key: a flag a boolean, the default level of detail the
	 * RenderQuality's name, the drag sensitivity a float (f32), a default 3D colour "r,g,b" (left out while none is
	 * stored). Not the stored text: OpenRocket's getters store a missing key's default when they read it
	 * (SwingPreferences.getBoolean, getString), which changes no value.
	 */
	static JsonObject applicationPreferences() {
		SwingPreferences prefs = (SwingPreferences) Application.getPreferences();
		JsonObject values = new JsonObject();
		values.addProperty(ApplicationPreferences.OPENGL_ENABLED,
				prefs.getBoolean(ApplicationPreferences.OPENGL_ENABLED, true));
		values.addProperty(ApplicationPreferences.OPENGL_RENDER_QUALITY,
				Figure3DPreferences.getDefaultRenderQuality(prefs).name());
		values.addProperty(ApplicationPreferences.OPENGL_ENABLE_AA, Figure3DPreferences.isAntiAliasingEnabled(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_ENABLE_MSAA, Figure3DPreferences.isMSAAEnabled(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_ENABLE_SHADOWS, Figure3DPreferences.isShadowsEnabled(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_ENABLE_AMBIENT_OCCLUSION,
				Figure3DPreferences.isAmbientOcclusionEnabled(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_REDUCE_EFFECTS_DURING_INTERACTION,
				Figure3DPreferences.shouldReduceEffectsDuringInteraction(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_ENABLE_ROUGHNESS_BUMP,
				Figure3DPreferences.isRoughnessBumpEnabled(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_SHOW_ORIGIN_AXES, Figure3DPreferences.isOriginAxesVisible(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_SHOW_LIGHT_VISUALIZERS,
				Figure3DPreferences.areLightVisualizersVisible(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_SHOW_CAMERA_POINT_OF_INTEREST,
				Figure3DPreferences.isCameraPointOfInterestVisible(prefs));
		values.add(ApplicationPreferences.OPENGL_DRAG_ROTATION_SENSITIVITY,
				f32(Figure3DPreferences.getDragRotationSensitivity(prefs)));
		values.addProperty(ApplicationPreferences.OPENGL_ROTATE_ROCKET_ON_DRAG,
				Figure3DPreferences.isRotateRocketOnDrag(prefs));
		values.addProperty(ApplicationPreferences.OPENGL_SCALE_CARETS_WITH_VIEW,
				Figure3DPreferences.isCaretScaleWithView(prefs));
		addColor(values, SwingPreferences.DEFAULT_3D_BACKGROUND_COLOR, prefs.getDefault3DBackgroundColor());
		addColor(values, SwingPreferences.DEFAULT_3D_TEXT_COLOR, prefs.getDefault3DTextColor());
		if (!APPLICATION_KEYS.containsAll(values.keySet())) {
			throw new IllegalStateException("an application's 3D preference outside APPLICATION_KEYS");
		}
		return values;
	}

	private static void addColor(JsonObject values, String key, java.awt.Color color) {
		if (color != null) {
			values.addProperty(key, color.getRed() + "," + color.getGreen() + "," + color.getBlue());
		}
	}

	private static JsonElement primitive(Object value) {
		if (value instanceof Boolean b) {
			return new JsonPrimitive(b);
		}
		if (value instanceof Number n) {
			return new JsonPrimitive(n);
		}
		if (value instanceof String s) {
			return new JsonPrimitive(s);
		}
		throw new IllegalStateException("a 3D document preference of the type " + value.getClass());
	}

	// ------------------------------------------------------------------ the live view

	/** Whether the design view shows a 3D view (RocketPanel's current view type). */
	private boolean is3dShown() {
		return rocketPanel.getCurrentViewType().is3d;
	}

	/** The live 3D view's orchestrator for @p what, which needs a 3D view shown (on the tool's thread). */
	private Scene3DOrchestrator require3d(String what) throws Exception {
		Scene3DOrchestrator orchestrator = Edt.call(() -> {
			if (!is3dShown()) {
				throw new IllegalStateException(what + " needs a 3D view shown (selectView)");
			}
			return figure3d().getSceneController();
		});
		if (orchestrator == null) {
			throw new IllegalStateException("OpenRocket's 3D view is not live: " + Edt.call(
					() -> figure3d().getCanvasDebugState()));
		}
		return orchestrator;
	}

	/**
	 * Waits (on the tool's thread) until the 3D view just chosen is live: its canvas made and a frame completed (the
	 * first switch to 3D makes the canvas and its OpenGL context on the render thread), its viewport the size of the
	 * canvas (the layout settled), and two more frames with the event dispatch thread's queue after each.
	 */
	private Scene3DOrchestrator waitForLiveView() throws Exception {
		long end = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(WAIT_MILLIS);
		Scene3DOrchestrator orchestrator;
		while (true) {
			Object[] state = Edt.call(() -> new Object[] { figure3d().getSceneController(),
					figure3d().hasCompletedCanvasFrame(), figure3d().getCanvasDebugState() });
			if (state[0] != null && (Boolean) state[1]) {
				orchestrator = (Scene3DOrchestrator) state[0];
				break;
			}
			if ("3d-unavailable".equals(state[2]) || "3d-disabled".equals(state[2])) {
				throw new IllegalStateException("OpenRocket's 3D view did not start: " + state[2]);
			}
			if (System.nanoTime() > end) {
				throw new IllegalStateException("OpenRocket's 3D view ran no frame in " + WAIT_MILLIS
						+ " ms (no OpenGL 3.3 on Xvfb's display?): " + state[2]);
			}
			Thread.sleep(20);
		}
		frames(orchestrator, "the 3D view's layout");
		settleLayout();
		settleViewport(orchestrator);
		frames(orchestrator, "the live view");
		Edt.flush();
		frames(orchestrator, "the live view");
		Edt.flush();
		if (!glReported) {
			// The OpenGL the 3D view got (in the log, once per run): the virtual display's GLX, Mesa's llvmpipe.
			glReported = true;
			System.err.println("DesignView3D: OpenRocket's 3D view runs on OpenGL " + onGl(orchestrator,
					() -> org.lwjgl.opengl.GL11.glGetString(org.lwjgl.opengl.GL11.GL_VERSION) + " ("
							+ org.lwjgl.opengl.GL11.glGetString(org.lwjgl.opengl.GL11.GL_RENDERER) + ")", "the GL version"));
		}
		return orchestrator;
	}

	/** Whether the log names the OpenGL of this run's 3D view already. */
	private boolean glReported = false;

	/**
	 * Runs @p task on the 3D view's render thread at the start of its next frame (Scene3DOrchestrator.enqueueGlTask,
	 * which asks for the frame) and returns its result (on the tool's thread).
	 */
	private static <T> T onGl(Scene3DOrchestrator orchestrator, Callable<T> task, String what) throws Exception {
		CompletableFuture<T> result = new CompletableFuture<>();
		orchestrator.enqueueGlTask(() -> {
			try {
				result.complete(task.call());
			} catch (Throwable t) {
				result.completeExceptionally(t);
			}
		});
		try {
			return result.get(WAIT_MILLIS, TimeUnit.MILLISECONDS);
		} catch (TimeoutException e) {
			throw new IllegalStateException("the 3D view ran no frame in " + WAIT_MILLIS + " ms (" + what + ")", e);
		} catch (ExecutionException e) {
			throw new IllegalStateException("the work of " + what + " on the 3D view's render thread failed",
					e.getCause());
		}
	}

	/**
	 * Two frames of the 3D view (on the tool's thread): the GL work queued before the call runs at the start of the
	 * first (Scene3DOrchestrator.update), and the first's input (a click's pick, the keys held) and camera work are
	 * done when the second starts.
	 */
	private static void frames(Scene3DOrchestrator orchestrator, String what) throws Exception {
		onGl(orchestrator, () -> null, what);
		onGl(orchestrator, () -> null, what);
	}

	/**
	 * The camera as the figure3d-scene family records it (README.md, version 5): the viewport (window and framebuffer
	 * sizes), the angles, the distance, the field of view and the effective look-at, the zoom scale and whether the
	 * camera is fitted; every float in its shortest decimal (f32).
	 */
	private static JsonObject cameraOf(Scene3DOrchestrator orchestrator) throws Exception {
		return onGl(orchestrator, () -> {
			Camera c = orchestrator.getCameraController().getCamera();
			ViewportDimensions v = orchestrator.getViewport();
			JsonObject json = new JsonObject();
			json.add("viewport", ints(v.getWindowWidth(), v.getWindowHeight(), v.getFramebufferWidth(),
					v.getFramebufferHeight()));
			json.add("angleX", f32(c.getAngleX()));
			json.add("angleY", f32(c.getAngleY()));
			json.add("distance", f32(c.getDistance()));
			json.add("fov", f32(c.getFieldOfView()));
			Vector3f lookAt = new Vector3f(c.getEffectiveLookAt());
			JsonArray look = new JsonArray();
			look.add(f32(lookAt.x));
			look.add(f32(lookAt.y));
			look.add(f32(lookAt.z));
			json.add("lookAt", look);
			json.add("zoomScale", f32((float) orchestrator.getCameraController().getZoomScale()));
			json.addProperty("fitting", orchestrator.getCameraController().isZoomFitting());
			return json;
		}, "the camera");
	}

	/**
	 * A float as the shortest decimal that reads back as the same float both directly and through a double (the digits
	 * of the figure3d-scene family's tools/openrocket-gui-pins/shared/probe/CanonicalJson.f32), 0 for both zeros. Its
	 * notation is Gson's of a BigDecimal (BigDecimal.toString(): plain unless the adjusted exponent is below -6, as
	 * 1.2E-7), not CanonicalJson's (plain for the decimal exponents -4 to 6 only, d.ddde&lt;exp&gt; otherwise): the
	 * numbers read back alike, and the cameras of the committed scenario are all within the plain range of both.
	 */
	static JsonPrimitive f32(float value) {
		if (Float.isNaN(value) || Float.isInfinite(value)) {
			throw new IllegalArgumentException("not a finite float: " + value);
		}
		if (value == 0.0f) {
			return new JsonPrimitive(0);
		}
		for (int digits = 1; digits <= 17; digits++) {
			String text = String.format(Locale.ROOT, "%." + (digits - 1) + "e", (double) value);
			if (Float.parseFloat(text) == value && (float) Double.parseDouble(text) == value) {
				BigDecimal decimal = new BigDecimal(text).stripTrailingZeros();
				if (decimal.scale() < 0) {
					decimal = decimal.setScale(0);
				}
				return new JsonPrimitive(decimal);
			}
		}
		throw new IllegalStateException("no decimal of seventeen digits reads back as " + value);
	}

	// ------------------------------------------------------------------ the click

	/**
	 * The point of the 3D view (window pixels of its canvas) that a click on @p target (null: nothing) is made at, found
	 * on the render thread through OpenRocket's own camera and raycaster (DefaultRaycaster, set as
	 * DefaultSceneInputProcessor.processClickInput sets it), by this rule: for a component, its scene objects' world
	 * bounds projected into the view, then the first of the bounds' centre and the centres of a COMPONENT_GRID x
	 * COMPONENT_GRID grid over them (row by row) whose pick is the component there and CLICK_MARGIN pixels left of,
	 * right of, above and below it; for nothing, the first centre of an EMPTY_COLUMNS x EMPTY_ROWS grid over the view
	 * (row by row) where nothing is picked there and at the four margin points. The pick is
	 * DefaultRaycaster.getIntersectedObject() over the objects whose widened world bounds the ray meets (the scene's
	 * order kept: what it picks over every object, which a ray outside an object's bounds cannot meet). Fails when no
	 * point qualifies.
	 */
	private static Point clickPoint(Scene3DOrchestrator orchestrator, RocketComponent target, String name)
			throws Exception {
		return onGl(orchestrator, () -> {
			List<SceneObject> objects = orchestrator.getScene().getObjects();
			Camera c = orchestrator.getCameraController().getCamera();
			ViewportDimensions v = orchestrator.getViewport();
			Map<SceneObject, float[]> boxes = worldBoxes(objects);
			DefaultRaycaster ray = new DefaultRaycaster();
			int width = v.getWindowWidth();
			int height = v.getWindowHeight();
			List<Point> candidates = new ArrayList<>();
			if (target == null) {
				for (int r = 0; r < EMPTY_ROWS; r++) {
					for (int col = 0; col < EMPTY_COLUMNS; col++) {
						candidates.add(new Point((int) ((col + 0.5) * width / EMPTY_COLUMNS),
								(int) ((r + 0.5) * height / EMPTY_ROWS)));
					}
				}
			} else {
				float[] rect = null;
				for (SceneObject object : objects) {
					if (object.getRocketComponent() == target && object.isSelectable()) {
						rect = union(rect, projectedBounds(boxes.get(object), c, width, height));
					}
				}
				if (rect == null) {
					throw new IllegalStateException("the 3D view shows no part of " + name);
				}
				float left = Math.max(rect[0], CLICK_MARGIN);
				float top = Math.max(rect[1], CLICK_MARGIN);
				float right = Math.min(rect[2], width - 1 - CLICK_MARGIN);
				float bottom = Math.min(rect[3], height - 1 - CLICK_MARGIN);
				if (left >= right || top >= bottom) {
					throw new IllegalStateException(name + " lies outside the 3D view");
				}
				candidates.add(new Point(Math.round((left + right) / 2), Math.round((top + bottom) / 2)));
				for (int r = 0; r < COMPONENT_GRID; r++) {
					for (int col = 0; col < COMPONENT_GRID; col++) {
						candidates.add(new Point(Math.round(left + (col + 0.5f) * (right - left) / COMPONENT_GRID),
								Math.round(top + (r + 0.5f) * (bottom - top) / COMPONENT_GRID)));
					}
				}
			}
			for (Point p : candidates) {
				if (picksAround(objects, boxes, ray, c, v, p, target)) {
					return p;
				}
			}
			throw new IllegalStateException("no point of the 3D view picks " + name + " robustly");
		}, "the click point");
	}

	/** Whether the picks at @p p and at the four CLICK_MARGIN points around it are all @p target (null: nothing). */
	private static boolean picksAround(List<SceneObject> objects, Map<SceneObject, float[]> boxes, DefaultRaycaster ray,
			Camera camera, ViewportDimensions v, Point p, RocketComponent target) {
		int[][] offsets = { { 0, 0 }, { -CLICK_MARGIN, 0 }, { CLICK_MARGIN, 0 }, { 0, -CLICK_MARGIN },
				{ 0, CLICK_MARGIN } };
		for (int[] offset : offsets) {
			int x = p.x + offset[0];
			int y = p.y + offset[1];
			if (x < 0 || y < 0 || x >= v.getWindowWidth() || y >= v.getWindowHeight()) {
				return false;
			}
			ray.update(v.windowToFramebufferX(x), v.windowToFramebufferY(y), v.getFramebufferWidth(),
					v.getFramebufferHeight(), camera);
			SceneObject hit = ray.getIntersectedObject(candidates(objects, ray, boxes));
			if (target == null ? hit != null : hit == null || hit.getRocketComponent() != target) {
				return false;
			}
		}
		return true;
	}

	/** The world bounds of each scene object's mesh, widened by 1e-3 (1 + its largest coordinate). */
	private static Map<SceneObject, float[]> worldBoxes(List<SceneObject> objects) {
		Map<SceneObject, float[]> boxes = new IdentityHashMap<>();
		Vector3f p = new Vector3f();
		for (SceneObject object : objects) {
			float[] box = { Float.MAX_VALUE, Float.MAX_VALUE, Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE,
					-Float.MAX_VALUE };
			for (Vertex vertex : object.getMesh().getVertices()) {
				object.getModelMatrix().transformPosition(p.set(vertex.position));
				box[0] = Math.min(box[0], p.x);
				box[1] = Math.min(box[1], p.y);
				box[2] = Math.min(box[2], p.z);
				box[3] = Math.max(box[3], p.x);
				box[4] = Math.max(box[4], p.y);
				box[5] = Math.max(box[5], p.z);
			}
			float largest = 0;
			for (float value : box) {
				largest = Math.max(largest, Math.abs(value));
			}
			float margin = 1e-3f * (1 + largest);
			for (int i = 0; i < 3; i++) {
				box[i] -= margin;
				box[i + 3] += margin;
			}
			boxes.put(object, box);
		}
		return boxes;
	}

	/** The objects, in the scene's order, whose world bounds the raycaster's ray meets. */
	private static List<SceneObject> candidates(List<SceneObject> objects, DefaultRaycaster ray,
			Map<SceneObject, float[]> boxes) {
		Vector3f o = ray.getRayOrigin();
		Vector3f d = ray.getRayDirection();
		double[] origin = { o.x, o.y, o.z };
		double[] direction = { d.x, d.y, d.z };
		List<SceneObject> candidates = new ArrayList<>();
		for (SceneObject object : objects) {
			float[] box = boxes.get(object);
			double near = Double.NEGATIVE_INFINITY;
			double far = Double.POSITIVE_INFINITY;
			boolean meets = true;
			for (int i = 0; i < 3 && meets; i++) {
				if (Math.abs(direction[i]) < 1e-12) {
					meets = origin[i] >= box[i] && origin[i] <= box[i + 3];
				} else {
					double t1 = (box[i] - origin[i]) / direction[i];
					double t2 = (box[i + 3] - origin[i]) / direction[i];
					near = Math.max(near, Math.min(t1, t2));
					far = Math.min(far, Math.max(t1, t2));
				}
			}
			if (meets && far >= Math.max(near, 0.0)) {
				candidates.add(object);
			}
		}
		return candidates;
	}

	/** The window rectangle (left, top, right, bottom) the corners of @p box project to with @p camera. */
	private static float[] projectedBounds(float[] box, Camera camera, int width, int height) {
		Matrix4f viewProjection = new Matrix4f(camera.getProjectionMatrix()).mul(camera.getViewMatrix());
		float[] rect = null;
		Vector3f p = new Vector3f();
		for (int corner = 0; corner < 8; corner++) {
			p.set(box[(corner & 1) == 0 ? 0 : 3], box[(corner & 2) == 0 ? 1 : 4], box[(corner & 4) == 0 ? 2 : 5]);
			viewProjection.transformProject(p);
			float x = (p.x + 1) / 2 * width;
			float y = (1 - p.y) / 2 * height;
			rect = union(rect, new float[] { x, y, x, y });
		}
		return rect;
	}

	private static float[] union(float[] a, float[] b) {
		if (a == null) {
			return b;
		}
		return new float[] { Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[2], b[2]), Math.max(a[3], b[3]) };
	}

	/** The extended modifiers of a click with @p with held: Shift, or the menu shortcut key (Ctrl on Linux). */
	private static int modifiers(String with) {
		if (with == null) {
			return 0;
		}
		if (with.equals("shift")) {
			return InputEvent.SHIFT_DOWN_MASK;
		}
		int shortcut = Toolkit.getDefaultToolkit().getMenuShortcutKeyMaskEx();
		if (shortcut != InputEvent.CTRL_DOWN_MASK) {
			throw new IllegalStateException("the menu shortcut key of this toolkit is not Ctrl");
		}
		return shortcut;
	}

	/**
	 * A user's click of the left button at @p p on @p canvas with @p modifiers held, as AWT delivers it: the press, the
	 * release and the click, each with the click count @p clickCount (2 for the second click of a double click).
	 */
	private static void dispatchClick(Component canvas, Point p, int modifiers, int clickCount) {
		long when = System.currentTimeMillis();
		canvas.dispatchEvent(new MouseEvent(canvas, MouseEvent.MOUSE_PRESSED, when,
				modifiers | InputEvent.BUTTON1_DOWN_MASK, p.x, p.y, clickCount, false, MouseEvent.BUTTON1));
		canvas.dispatchEvent(new MouseEvent(canvas, MouseEvent.MOUSE_RELEASED, when, modifiers, p.x, p.y, clickCount,
				false, MouseEvent.BUTTON1));
		canvas.dispatchEvent(new MouseEvent(canvas, MouseEvent.MOUSE_CLICKED, when, modifiers, p.x, p.y, clickCount,
				false, MouseEvent.BUTTON1));
	}

	/**
	 * Waits until RocketPanel's click counter of the 3D view counts @p count (the click reached RocketPanel's click
	 * handling: RocketFigure3d's selection bridge called its listener after the render thread's pick), a double click's
	 * second within 600 ms of its first (@p clicked: the first's time).
	 */
	private static void awaitClickCount(CustomClickCountListener counter, int count, long clicked, String name)
			throws Exception {
		long end = System.nanoTime() + TimeUnit.MILLISECONDS.toNanos(WAIT_MILLIS);
		while (counter.getClickCount() != count) {
			if (count == 2 && System.nanoTime() - clicked > TimeUnit.MILLISECONDS.toNanos(DOUBLE_CLICK_MILLIS)) {
				throw new IllegalStateException("the double click on " + name + " took longer than RocketPanel's 600 ms"
						+ " (its 3D view's frames are too slow here): it was counted as two clicks");
			}
			if (System.nanoTime() > end) {
				throw new IllegalStateException("the click on " + name + " never reached RocketPanel (its click count"
						+ " is " + counter.getClickCount() + ", not " + count + ")");
			}
			Thread.sleep(1);
		}
	}

	/** RocketPanel's click counter of the 3D view (the selection listener it gives RocketFigure3d, :580-588). */
	private CustomClickCountListener clickCounter() {
		@SuppressWarnings("unchecked")
		List<RocketFigure3d.ComponentSelectionListener> listeners = (List<RocketFigure3d.ComponentSelectionListener>)
				Reflection.get(RocketFigure3d.class, figure3d(), "selectionListeners");
		if (listeners.size() != 1) {
			throw new IllegalStateException("the 3D view has " + listeners.size() + " selection listeners, not"
					+ " RocketPanel's alone");
		}
		Object listener = listeners.get(0);
		return (CustomClickCountListener) Reflection.get(listener.getClass(), listener, "clickCountListener");
	}

	/**
	 * QtRocket's rules for the tree's selection after a click on @p target (OpenRocket's RocketPanel rules with the
	 * clicked component alone, bugs 119 and 120 fixed: RocketPanel::sceneClicked): a plain click selects the component
	 * unless it is selected already (then the selection stays), on nothing clears the selection; with Shift or Ctrl it
	 * toggles the component in the selection; a double click selects the component alone.
	 */
	private Set<RocketComponent> expectedSelection(RocketComponent target, String with, boolean isDouble) {
		Set<RocketComponent> selected = selectedComponents();
		Set<RocketComponent> expected = new LinkedHashSet<>();
		if (target == null) {
			return expected;
		}
		if (isDouble) {
			expected.add(target);
		} else if (with == null) {
			if (selected.contains(target)) {
				expected.addAll(selected);
			} else {
				expected.add(target);
			}
		} else {
			expected.addAll(selected);
			if (!expected.remove(target)) {
				expected.add(target);
			}
		}
		return expected;
	}

	/**
	 * The tree's selection after the click must be QtRocket's (expectedSelection): OpenRocket hands its rules the scene's
	 * whole selection after Scene.updateSelection(), so that a Shift+click on a selected component of a
	 * multi-selection takes another component out of the tree (OpenRocket bug 119), the more so after a plain click on
	 * a component of a multi-selection reduced the scene's selection to it while the tree kept them all (bug 120). The
	 * scenario must avoid such a click: QtRocket's result could not be the reference.
	 */
	private void requireSelection(Set<RocketComponent> expected, String name, String with) {
		Set<RocketComponent> found = selectedComponents();
		if (!found.equals(expected)) {
			throw new IllegalStateException("the " + (with == null ? "" : with + "+") + "click on " + name
					+ " left the selection " + names(found) + " where QtRocket's rules give " + names(expected)
					+ " (OpenRocket bugs 119 and 120: plan the clicks around them)");
		}
	}

	private Set<RocketComponent> selectedComponents() {
		Set<RocketComponent> selected = new LinkedHashSet<>();
		TreePath[] paths = treeSelection.getSelectionPaths();
		if (paths != null) {
			for (TreePath path : paths) {
				selected.add((RocketComponent) path.getLastPathComponent());
			}
		}
		return selected;
	}

	private static List<String> names(Set<RocketComponent> components) {
		List<String> names = new ArrayList<>();
		components.forEach(c -> names.add(c.getName()));
		return names;
	}

	/**
	 * The configuration dialog a double click on @p target opened (RocketPanel.handleDoubleComponentClick:
	 * ComponentConfigDialog.showDialog over the design view's window, which adds the undo position "Modify ..."),
	 * recorded, then closed with @p answer ({"button": "ok"}: its OK button).
	 */
	private void answerDoubleClickDialog(RocketComponent target, JsonObject answer) {
		ComponentConfigDialog dialog = ComponentConfigDialog.getDialog();
		if (dialog == null || !dialog.isVisible() || dialog.getComponent() != target) {
			throw new IllegalStateException("the double click opened no configuration dialog of " + target.getName());
		}
		JsonObject opened = new JsonObject();
		opened.addProperty("window", DesignTab.panelOf(dialog));
		opened.add("component", ComponentPaths.json(target));
		doubleClickDialog = opened;
		Questions.members(answer, Set.of("button"), Set.of("button"));
		if (!"ok".equals(Questions.string(answer, "button"))) {
			throw new IllegalArgumentException("the configuration dialog a double click opens is closed with ok");
		}
		designTab.okConfigDialog(dialog);
		TreePath path = ComponentTreeModel.makeTreePath(target);
		if (treeSelection.getSelectionCount() != 1 || !path.equals(treeSelection.getSelectionPath())) {
			throw new IllegalStateException("the double click did not select " + target.getName() + " alone");
		}
	}

	// ------------------------------------------------------------------ OpenRocket's widgets

	private RocketFigure3d figure3d() {
		return rocketPanel.getFigure3d();
	}

	/** The 3D view's canvas (RocketFigure3d's GLScenePanel, made at the first switch to 3D). */
	private Component canvas() {
		GLScenePanel panel = (GLScenePanel) Reflection.get(RocketFigure3d.class, figure3d(), "glScenePanel");
		if (panel == null) {
			throw new IllegalStateException("the 3D view has no canvas");
		}
		return panel;
	}

	private JComboBox<?> viewSelector() {
		return (JComboBox<?>) Reflection.get(RocketPanel.class, rocketPanel, "viewSelector");
	}

	private AbstractButton panViewButton() {
		return (AbstractButton) Reflection.get(RocketPanel.class, rocketPanel, "panViewButton");
	}

	private ScaleSelector scaleSelector() {
		return (ScaleSelector) Reflection.get(RocketPanel.class, rocketPanel, "scaleSelector");
	}

	/** A combo box's items as their texts (the view combo's separator is RocketPanel's "__SEPARATOR__"). */
	private static JsonArray items(JComboBox<?> combo) {
		JsonArray items = new JsonArray();
		for (int i = 0; i < combo.getItemCount(); i++) {
			items.add(String.valueOf(combo.getItemAt(i)));
		}
		return items;
	}

	private static JsonArray ints(int... values) {
		JsonArray array = new JsonArray();
		for (int value : values) {
			array.add(value);
		}
		return array;
	}
}
