package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.preferences.DocumentPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.components.ColorChooserButton;
import info.openrocket.swing.gui.dialogs.DisplaySettingsDialog;
import info.openrocket.swing.gui.figure3d.RocketFigure3d;
import info.openrocket.swing.gui.figure3d.scene.orchestration.Scene3DOrchestrator;
import info.openrocket.swing.gui.figure3d.scene.properties.Figure3DPreferences;
import info.openrocket.swing.gui.main.BasicFrame;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.File;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import javax.swing.AbstractButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JTabbedPane;
import javax.swing.ListCellRenderer;
import javax.swing.SwingUtilities;
import javax.swing.border.TitledBorder;

/**
 * OpenRocket's design view display settings (swing gui/dialogs/DisplaySettingsDialog.java) with a live 3D view, for
 * what run 3's S3 (the dialog's 3D rows, "3D Rendering" and the Advanced tab, OpenRocket bug 122) pins by hand
 * (Milestone 6, run 1, part N4, from the M6 settings scout's Live3DProbe). DisplaySettingsProbe, which runs first, sets
 * openrocket.3d.disable: its dialogs never have a live 3D view, so their 3D controls are disabled with the hint "Open a
 * 3D view to adjust live rendering settings." (DisplaySettingsDialog.java:373-378, 474-479). This probe sets nothing:
 * the 3D view is OpenRocket's own (LWJGL 3 on xvfb's GLX, Mesa's llvmpipe), and run.sh runs it after
 * DisplaySettingsProbe (in name order), appending to the same transcript, over the store that probe left, which it
 * clears first. The environment is DisplaySettingsProbe's (its bootstrap(): SwingPreferences of a fresh store, the
 * bundled motor database, FlatLaf Light, the design estimate off) over the example "A simple model rocket" in a real
 * BasicFrame, shown on xvfb's display (the 3D view's canvas needs a showing window). The dialogs are shown modally and
 * answered from a timer inside their event loops (DisplaySettingsProbe.whileModal()).
 * <p>
 * The dialog edits the 3D view's configuration through tasks the view runs on its render thread at its next frame
 * (Scene3DOrchestrator.enqueueGlTask()), and shows the configuration's values when it opens. So that what it shows does
 * not depend on when the render thread runs, the probe waits before each dialog until the view has run every task
 * queued (a task of its own at the end of the queue: drain()), with the view in 3D (a view in 2D renders no frame,
 * RocketFigure3d.stopRendering(), and its tasks wait). Nothing printed is read from the render thread: the controls, the document's preferences and the
 * application's are the dialog's own, read on the event thread.
 * <p>
 * It prints, after DisplaySettingsProbe's lines:
 * <ul>
 * <li>LIVE3D: the block's start; DESIGN: a window made; STEP: a step, each followed by STATE3D: the dialog's 3D
 * controls (when it is open: the level of detail as the combo box shows it, each check box's state, whether the
 * controls are enabled, the number of live hints), the document's 3D preferences as stored (each of the nine keys'
 * value and Java type, or none) and its four colours, the application's 3D defaults as Figure3DPreferences.load()
 * reads them (SwingPreferences' getters store the defaults they read, so the probe prints the values the view and the
 * dialog use, not the store) and its four colour defaults as stored, whether the window's 3D view is live (its scene
 * controller exists), the document's saved state and the window's title</li>
 * <li>DIALOG / WALK: the dialog with a live view (title, modality, default button), its widgets as DisplaySettingsProbe
 * walks them, but every tab's page walked (the Advanced tab's too, whose page Swing hides while General shows) and a
 * combo box with the text its renderer shows ("shown=[High quality]")</li>
 * <li>MESSAGE: an option pane Save as Default shows (DisplaySettingsProbe.message())</li>
 * </ul>
 * The scenarios: the window made and shown, its view switched to 3D Finished (the 3D view made) and back to the side
 * view (the view stays live: the controls are enabled in 2D, and the walk is made there); then in 3D, Save as Default
 * at the defaults (the four colours and the nine 3D values weighed, G6); each 3D control set in turn (the level of
 * detail Low, Normal, High and Low again; each check box clicked) and OK; the dialog reopened (it shows the values the
 * view now has), a box clicked and Cancel; Save as Default after a change (No, then Yes: the application's twelve 3D
 * keys and four colours) and Cancel, which removes the document's 3D values that equal the new defaults (OpenRocket
 * bug 122); and a second window over the example holding three 3D values (two equal to the application's defaults),
 * saved, its view made in 3D, the dialog opened and cancelled: Cancel removes the two values equal to the defaults and
 * leaves the design saved (OpenRocket bug 122, which QtRocket fixes: its Cancel puts back the stored values themselves).
 */
public class Live3DProbe {

	static SwingPreferences prefs;
	static BasicFrame frame;
	static RocketPanel panel;
	static OpenRocketDocument doc;
	static DisplaySettingsDialog current;

	public static void main(String[] args) throws Exception {
		DisplaySettingsProbe.bootstrap();
		int status = 0;
		try {
			run();
		} catch (Throwable e) {
			e.printStackTrace();
			status = 1;
		} finally {
			SwingUtilities.invokeAndWait(() -> {
				closeWindow();
				for (Window window : Window.getWindows()) {
					window.dispose();
				}
			});
		}
		System.out.flush();
		System.exit(status);
	}

	static void onEdt(DisplaySettingsProbe.Body body) throws Exception {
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

	// ------------------------------------------------------------------------------------ the 3D view

	static final long WAIT_SECONDS = 120;

	/** Waits (off the event thread) until the window's 3D view is made and has rendered a frame, then drains it. */
	static void waitForLiveView() throws Exception {
		long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(WAIT_SECONDS);
		while (true) {
			boolean[] ready = { false };
			onEdt(() -> {
				RocketFigure3d figure3d = panel.getFigure3d();
				ready[0] = figure3d.getSceneController() != null && figure3d.getCanvasRenderCallCount() > 0;
			});
			if (ready[0]) {
				break;
			}
			if (System.nanoTime() > end) {
				throw new IllegalStateException("the 3D view was not made in " + WAIT_SECONDS
						+ " s (no OpenGL 3.3 on the display?)");
			}
			Thread.sleep(100);
		}
		drain();
	}

	/**
	 * Waits (off the event thread) until the 3D view has run every task queued for its render thread (a task of the
	 * probe's own, queued last, has run), then until the event thread has handled what those tasks posted.
	 */
	static void drain() throws Exception {
		Scene3DOrchestrator[] orchestrator = new Scene3DOrchestrator[1];
		onEdt(() -> orchestrator[0] = panel.getFigure3d().getSceneController());
		if (orchestrator[0] == null) {
			throw new IllegalStateException("no live 3D view to drain");
		}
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

	static void view(RocketPanel.VIEW_TYPE type) throws Exception {
		onEdt(() -> panel.setViewType(type));
	}

	// ------------------------------------------------------------------------------------ the state

	static final String[] DOC_3D_KEYS = { DocumentPreferences.PREF_3D_RENDER_QUALITY,
			DocumentPreferences.PREF_3D_SHADOWS_ENABLED, DocumentPreferences.PREF_3D_AMBIENT_OCCLUSION_ENABLED,
			DocumentPreferences.PREF_3D_ROUGHNESS_BUMP_ENABLED, DocumentPreferences.PREF_3D_ORIGIN_AXES_VISIBLE,
			DocumentPreferences.PREF_3D_LIGHT_VISUALIZERS_VISIBLE,
			DocumentPreferences.PREF_3D_CAMERA_POINT_OF_INTEREST_VISIBLE,
			DocumentPreferences.PREF_3D_ROTATE_ROCKET_ON_DRAG, DocumentPreferences.PREF_3D_CARET_SCALE_WITH_VIEW };

	/** The application's 3D keys, in the order of Figure3DPreferences.Values' components. */
	static final String[] APP_3D_KEYS = { ApplicationPreferences.OPENGL_RENDER_QUALITY,
			ApplicationPreferences.OPENGL_ENABLE_AA, ApplicationPreferences.OPENGL_ENABLE_MSAA,
			ApplicationPreferences.OPENGL_ENABLE_SHADOWS, ApplicationPreferences.OPENGL_ENABLE_AMBIENT_OCCLUSION,
			ApplicationPreferences.OPENGL_ENABLE_ROUGHNESS_BUMP, ApplicationPreferences.OPENGL_SHOW_ORIGIN_AXES,
			ApplicationPreferences.OPENGL_SHOW_LIGHT_VISUALIZERS,
			ApplicationPreferences.OPENGL_SHOW_CAMERA_POINT_OF_INTEREST, ApplicationPreferences.OPENGL_ROTATE_ROCKET_ON_DRAG,
			ApplicationPreferences.OPENGL_DRAG_ROTATION_SENSITIVITY, ApplicationPreferences.OPENGL_SCALE_CARETS_WITH_VIEW };

	/** The dialog's 3D controls (fields of DisplaySettingsDialog), the check boxes in the walk's order. */
	static final String[] CHECK_BOXES = { "renderShadowsCheckBox", "ambientOcclusionCheckBox", "roughnessCheckBox",
			"originAxesCheckBox", "lightVisualizersCheckBox", "cameraPointOfInterestCheckBox",
			"rotateRocketOnDragCheckBox", "scaleCaretsCheckBox" };

	static JComboBox<?> qualityCombo(DisplaySettingsDialog d) throws Exception {
		return (JComboBox<?>) DisplaySettingsProbe.field(d, DisplaySettingsDialog.class, "renderQualityCombo");
	}

	static JCheckBox checkBox(DisplaySettingsDialog d, String name) throws Exception {
		return (JCheckBox) DisplaySettingsProbe.field(d, DisplaySettingsDialog.class, name);
	}

	/** The text the combo box shows for @p item (its renderer: "High quality", not the enum's HIGH). */
	@SuppressWarnings({ "unchecked", "rawtypes" })
	static String shown(JComboBox<?> combo, Object item) {
		ListCellRenderer renderer = combo.getRenderer();
		Component c = renderer.getListCellRendererComponent(new JList<>(), item, -1, false, false);
		return c instanceof JLabel l ? l.getText() : String.valueOf(item);
	}

	static String controls(DisplaySettingsDialog d) throws Exception {
		JComboBox<?> quality = qualityCombo(d);
		StringBuilder sb = new StringBuilder("controls quality=[" + shown(quality, quality.getSelectedItem()) + "]");
		boolean enabled = quality.isEnabled();
		for (String name : CHECK_BOXES) {
			JCheckBox box = checkBox(d, name);
			sb.append(' ').append(name.replace("CheckBox", "")).append('=').append(box.isSelected());
			enabled &= box.isEnabled();
		}
		int hints = 0;
		String hint = DisplaySettingsProbe.tr("RocketPanel.dlg.displaySettings.rendering.liveHint");
		for (JLabel label : DisplaySettingsProbe.find(d.getContentPane(), JLabel.class)) {
			if (hint.equals(label.getText())) {
				hints++;
			}
		}
		return sb.append(" enabled=").append(enabled).append(" hints=").append(hints).toString();
	}

	static String document() {
		Map<String, DocumentPreferences.DocumentPreference> map = doc.getDocumentPreferences().getPreferencesMap();
		StringBuilder sb = new StringBuilder("document");
		for (String key : DOC_3D_KEYS) {
			DocumentPreferences.DocumentPreference p = map.get(key);
			sb.append(' ').append(key).append('=').append(p == null ? "none"
					: p.getValue() + " (" + p.getType().getSimpleName() + ")");
		}
		for (String key : DisplaySettingsProbe.DOC_KEYS) {
			String value = doc.getDocumentPreferences().getString(key, null);
			sb.append(' ').append(key).append('=').append(value == null ? "none" : value);
		}
		return sb.toString();
	}

	static String application() {
		Figure3DPreferences.Values v = Figure3DPreferences.load(prefs);
		Object[] values = { v.renderQuality(), v.antiAliasingEnabled(), v.msaaEnabled(), v.shadowsEnabled(),
				v.ambientOcclusionEnabled(), v.roughnessBumpEnabled(), v.originAxesVisible(), v.lightVisualizersVisible(),
				v.cameraPointOfInterestVisible(), v.rotateRocketOnDrag(), v.dragRotationSensitivity(),
				v.caretScaleWithView() };
		StringBuilder sb = new StringBuilder("application");
		for (int i = 0; i < APP_3D_KEYS.length; i++) {
			sb.append(' ').append(APP_3D_KEYS[i]).append('=').append(values[i]);
		}
		for (String key : DisplaySettingsProbe.APP_KEYS) {
			String value = prefs.getPreferences().get(key, null);
			sb.append(' ').append(key).append('=').append(value == null ? "none" : value);
		}
		return sb.toString();
	}

	static String window() {
		return "live=" + (panel.getFigure3d().getSceneController() != null) + " saved=" + doc.isSaved() + " title=["
				+ frame.getTitle() + "]";
	}

	static void state(String step, DisplaySettingsDialog d) throws Exception {
		System.out.println("STEP " + step);
		System.out.println("STATE3D " + (d != null ? controls(d) + " | " : "") + document() + " | " + application()
				+ " | " + window());
	}

	// ------------------------------------------------------------------------------------ the walk

	/** DisplaySettingsProbe.walk(), but a tab's page walked whether Swing shows it or not. */
	static void walk(Component c, String indent, boolean page) {
		if (!page && !c.isVisible()) {
			return;
		}
		String line = null;
		if (c instanceof ColorChooserButton b) {
			line = "COLOR " + DisplaySettingsProbe.hex(b.getSelectedColor()) + DisplaySettingsProbe.state(c);
		} else if (c instanceof JCheckBox b) {
			line = "CHECK " + b.getText() + " selected=" + b.isSelected() + DisplaySettingsProbe.state(c);
		} else if (c instanceof AbstractButton b) {
			line = "BUTTON " + DisplaySettingsProbe.clean(b.getText()) + (b.getIcon() != null ? " icon" : "")
					+ DisplaySettingsProbe.state(c);
		} else if (c instanceof JComboBox<?> b) {
			line = "COMBO selected=" + b.getSelectedItem() + " shown=[" + shown(b, b.getSelectedItem()) + "] items="
					+ b.getItemCount() + DisplaySettingsProbe.state(c);
		} else if (c instanceof JLabel l) {
			line = "LABEL " + DisplaySettingsProbe.clean(l.getText()) + (l.getIcon() != null ? " icon" : "")
					+ DisplaySettingsProbe.state(c);
		}
		if (line != null) {
			System.out.println("WALK " + indent + line);
			return;
		}
		if (c instanceof JTabbedPane tabs) {
			System.out.println("WALK " + indent + "TABS selected=" + tabs.getSelectedIndex());
			for (int i = 0; i < tabs.getTabCount(); i++) {
				System.out.println("WALK " + indent + "TAB " + tabs.getTitleAt(i)
						+ (tabs.isEnabledAt(i) ? "" : " disabled"));
				walk(tabs.getComponentAt(i), indent + "  ", true);
			}
			return;
		}
		if (c instanceof Container k) {
			String inner = indent;
			if (c instanceof JComponent j && j.getBorder() instanceof TitledBorder t) {
				System.out.println("WALK " + indent + "BORDER " + t.getTitle());
				inner = indent + "  ";
			}
			for (Component child : k.getComponents()) {
				walk(child, inner, false);
			}
		}
	}

	// ------------------------------------------------------------------------------------ the dialog

	/** The dialog over the window's panel, shown modally; @p steps run inside its event loop, then it closes. */
	static void withDialog(String name, DisplaySettingsProbe.Body... steps) throws Exception {
		// What the dialog shows when it opens is the 3D view's configuration: every change queued for it has run.
		drain();
		onEdt(() -> {
			System.out.println("DIALOG " + name);
			DisplaySettingsProbe.whileModal(() -> {
				DisplaySettingsDialog dialog = new DisplaySettingsDialog(frame, panel);
				current = dialog;
				dialog.setVisible(true);
				// What RocketPanel.showDisplaySettingsDialog() does after the dialog.
				panel.updateBackgroundColors();
				panel.updateTextColors();
				panel.updateFigures();
				current = null;
			}, w -> {
				for (DisplaySettingsProbe.Body step : steps) {
					step.run();
				}
			});
			state("after the dialog (RocketPanel.updateBackgroundColors(), updateTextColors(), updateFigures())",
					null);
		});
	}

	static DisplaySettingsProbe.Body opened() {
		return () -> state("opened", current);
	}

	static DisplaySettingsProbe.Body quality(int index) {
		return () -> {
			JComboBox<?> combo = qualityCombo(current);
			combo.setSelectedIndex(index);
			state("choose the level of detail " + shown(combo, combo.getItemAt(index)), current);
		};
	}

	static DisplaySettingsProbe.Body click(String name) {
		return () -> {
			JCheckBox box = checkBox(current, name);
			box.doClick();
			state("click '" + box.getText() + "'", current);
		};
	}

	static DisplaySettingsProbe.Body ok() {
		return () -> {
			DisplaySettingsProbe.button(current.getContentPane(), DisplaySettingsProbe.tr("button.ok")).doClick();
			state("click OK", null);
		};
	}

	static DisplaySettingsProbe.Body cancel() {
		return () -> {
			DisplaySettingsProbe.button(current.getContentPane(), DisplaySettingsProbe.tr("button.cancel")).doClick();
			state("click Cancel", null);
		};
	}

	static DisplaySettingsProbe.Body saveAsDefault(DisplaySettingsProbe.Answer... answers) {
		return () -> {
			DisplaySettingsProbe.whileModal(() -> DisplaySettingsProbe.button(current.getContentPane(),
					DisplaySettingsProbe.tr("RocketPanel.btn.saveAsDefault")).doClick(), answers);
			state("click Save as Default", current);
		};
	}

	// ------------------------------------------------------------------------------------ the scenarios

	static void closeWindow() {
		if (frame != null) {
			panel.getFigure3d().cleanup();
			BasicFrame.getAllFrames().remove(frame);
			frame.dispose();
			frame = null;
		}
	}

	/** A window over the example, shown, @p preferences put into its document first, the document saved. */
	static void open(String design, DisplaySettingsProbe.Body preferences) throws Exception {
		onEdt(() -> {
			closeWindow();
			File examples = new File(System.getProperty("qtrocket.repo"), "data/examples");
			File file = new File(examples, "A simple model rocket.ork");
			doc = new GeneralRocketLoader(file).load();
			doc.setFile(file);
			preferences.run();
			doc.setSaved(true);
			frame = new BasicFrame(doc);
			panel = frame.getRocketPanel();
			frame.setVisible(true);
			System.out.println("DESIGN " + design);
			state("the window made and shown", null);
		});
		view(RocketPanel.VIEW_TYPE.Finished);
		waitForLiveView();
		onEdt(() -> state("view 3D Finished: the 3D view made", null));
	}

	static void run() throws Exception {
		onEdt(() -> {
			GUIUtil.setUITheme(UITheme.Themes.LIGHT);
			prefs = (SwingPreferences) Application.getPreferences();
			// The store DisplaySettingsProbe left: cleared.
			prefs.clearPreferences();
			prefs.setComputeFlightInBackground(false);
			System.out.println("LIVE3D the 3D view enabled (no openrocket.3d.disable), a fresh store");
		});

		open("live 3D", () -> {
		});
		view(RocketPanel.VIEW_TYPE.SideView);
		onEdt(() -> {
			state("view Side view: the 3D view kept", null);
			DisplaySettingsProbe.whileModal(() -> new DisplaySettingsDialog(frame, panel).setVisible(true), w -> {
				DisplaySettingsDialog d = (DisplaySettingsDialog) w;
				System.out.println("DIALOG title=[" + d.getTitle() + "] modality=" + d.getModalityType() + " default="
						+ (d.getRootPane().getDefaultButton() == null ? "none"
								: d.getRootPane().getDefaultButton().getText())
						+ " live=" + (panel.getFigure3d().getSceneController() != null));
				walk(d.getContentPane(), "", false);
				DisplaySettingsProbe.button(d.getContentPane(), DisplaySettingsProbe.tr("button.cancel")).doClick();
			});
		});
		view(RocketPanel.VIEW_TYPE.Finished);
		onEdt(() -> state("view 3D Finished", null));

		withDialog("at the defaults", opened(), saveAsDefault(DisplaySettingsProbe.message("OK")), cancel());
		withDialog("each control", opened(), quality(0), quality(1), quality(2), quality(0),
				click("renderShadowsCheckBox"), click("ambientOcclusionCheckBox"), click("roughnessCheckBox"),
				click("originAxesCheckBox"), click("lightVisualizersCheckBox"), click("cameraPointOfInterestCheckBox"),
				click("rotateRocketOnDragCheckBox"), click("scaleCaretsCheckBox"), ok());
		withDialog("reopened", opened(), click("renderShadowsCheckBox"), cancel());
		withDialog("save as default after a change", opened(), saveAsDefault(DisplaySettingsProbe.message("No")),
				saveAsDefault(DisplaySettingsProbe.message("Yes"), DisplaySettingsProbe.message("OK")), cancel());

		// OpenRocket bug 122: a saved design whose 3D values include some equal to the application's defaults.
		onEdt(() -> {
			for (String key : APP_3D_KEYS) {
				prefs.getPreferences().remove(key);
			}
		});
		open("cancel on a saved design holding values equal to the defaults", () -> {
			DocumentPreferences p = doc.getDocumentPreferences();
			p.putBoolean(DocumentPreferences.PREF_3D_SHADOWS_ENABLED, false);
			p.putInt(DocumentPreferences.PREF_3D_RENDER_QUALITY, 2);
			p.putBoolean(DocumentPreferences.PREF_3D_ORIGIN_AXES_VISIBLE, true);
		});
		withDialog("opened and cancelled", opened(), cancel());
		onEdt(() -> {
			closeWindow();
			System.out.println("END LIVE3D");
		});
	}
}
