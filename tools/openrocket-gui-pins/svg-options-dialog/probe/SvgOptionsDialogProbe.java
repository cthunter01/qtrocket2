package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.svg.export.SVGExportOptions;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.export.SvgOptionsDialog;
import info.openrocket.swing.gui.main.componenttree.SelectableComponentTree;
import info.openrocket.swing.gui.main.componenttree.ToggleTreeSelectionModel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.awt.event.KeyEvent;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import javax.swing.JButton;
import javax.swing.JComponent;
import javax.swing.JFrame;
import javax.swing.JRootPane;
import javax.swing.JSplitPane;
import javax.swing.KeyStroke;
import javax.swing.SwingUtilities;
import javax.swing.tree.TreeModel;
import javax.swing.tree.TreePath;

/**
 * OpenRocket's SVG Export Options dialog (swing gui/export/SvgOptionsDialog.java, with its options
 * gui/components/SVGOptionPanel.java and its tree gui/main/componenttree/SelectableComponentTree.java) for QtRocket's
 * gui-pins family svg-options-dialog (Milestone 8, run 2, part G5): what the dialog shows over the example "A simple
 * model rocket", for QtRocket's dialogs/SvgOptionsDialog to be compared with.
 * <p>
 * The example is loaded and settled as QtRocket's goldens load it (the family optimizer's OptimizerEnvironment,
 * compiled with this probe), anew for each case, and the dialog is made over it as BasicFrame.exportSvgProfilesAction()
 * makes it (new SvgOptionsDialog(frame, document, components), then setFromPreferences(preferences): a JDialog, which
 * a headless AWT refuses, made but never shown, its owner a JFrame never shown). The cases are the two selections it
 * can open with, the design's first stage (a click on the stage in the window's tree before the item is chosen) and
 * none, each with the SVG preferences at their defaults (the eight keys removed from the store) and with the option
 * set "crosshair" of the SVG export goldens stored (tests/data/goldens/interchange/svg-export/manifest.json: every
 * option another than its default; the generator checks the values below against that file); and, with nothing
 * selected, two stores whose three numbers lie outside the bounds of their fields, all above ("above-bounds") and all
 * below them ("below-bounds"), the crosshair drawn so that its fields are enabled: what the fields then show and what
 * the dialog then answers. For each case:
 * <ol>
 * <li>the eight SVG preferences as the store answers them;</li>
 * <li>the dialog: its title, modality, whether it is resizable, its default button (none), whether Escape is bound
 * (it is not), its size after pack() and the 600-pixel rule, and its split pane's divider and resize weight;</li>
 * <li>its walk (SwingFacts' format, the keys asked for while it was made: RecordingTranslator): the options' rows
 * (each label, colour button, spinner with its editor's text, its model's value and unit, unit selector and check
 * box, with its tooltip, its enabled state and its MigLayout constraints), the tab, the tree and the buttons in
 * order;</li>
 * <li>the options it would answer (getExportOptions());</li>
 * <li>the tree's rows (every row is shown: ComponentTree expands the whole tree), each with whether the renderer
 * draws it enabled and whether the selection model lets it be selected (the two say "offered"), and the components
 * selected, in the order OK would answer them (getSelectedComponents()): as the dialog opens, after "Select All" and
 * after "Select None" (the buttons' doClick()).</li>
 * </ol>
 * and once, the texts of the message that OK shows with no component selected (JOptionPane.showMessageDialog(), which
 * the probe never opens: SVGOptionPanel.noSelection.title and .message as the translator gives them).
 * <p>
 * Everything runs on the event dispatch thread; the dialog is disposed after each case.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object (CanonicalJson's, but for the walk's entries). A
 * component is named by its golden path ("/" for the rocket, "/0/1/3": the child indices from the rocket down).
 * <ul>
 * <li>DESIGN {"file", "rocket": the rocket's name, "components": their count}</li>
 * <li>MESSAGE {"title", "message"}</li>
 * <li>CASE {"name", "preferences": "defaults", "crosshair", "above-bounds" or "below-bounds" (Stored's names),
 * "selection": [paths]}, then PREFERENCES, DIALOG, WALK (the entries up to ENDWALK {"entries": count}), OPTIONS, three
 * TREE records ("opened", "selectAll", "selectNone"), END {"name"}</li>
 * <li>PREFERENCES and OPTIONS {"strokeColor": [r, g, b], "strokeWidthMm", "drawCrosshair", "crosshairColor",
 * "crosshairSizeMm", "showLabels", "labelColor", "partSpacingM"}: every number Java's Double.toString()</li>
 * <li>DIALOG {"title", "modality", "resizable", "defaultButton": its text or null, "escape": whether the root pane
 * binds the key, "width", "height", "dividerLocation", "resizeWeight"}</li>
 * <li>E {an entry of the walk; "parent" indexes the entries of that walk}</li>
 * <li>TREE {"when", "rows": [{"path", "depth", "name", "class": the component's Java class, "enabled", "selectable",
 * "selected"}], "selected": [paths, in the order of getSelectedComponents()]}</li>
 * </ul>
 * usage: SvgOptionsDialogProbe REPOSITORY COMPONENTS
 */
public final class SvgOptionsDialogProbe {

	/** The example the dialog is made over. */
	static final String EXAMPLE = "A simple model rocket.ork";

	/** The eight SVG preferences (ApplicationPreferences.SVG_*). */
	static final List<String> SVG_KEYS = List.of(ApplicationPreferences.SVG_STROKE_COLOR,
			ApplicationPreferences.SVG_STROKE_WIDTH, ApplicationPreferences.SVG_DRAW_CROSSHAIR,
			ApplicationPreferences.SVG_CROSSHAIR_COLOR, ApplicationPreferences.SVG_CROSSHAIR_SIZE,
			ApplicationPreferences.SVG_SHOW_LABELS, ApplicationPreferences.SVG_LABEL_COLOR,
			ApplicationPreferences.SVG_PART_SPACING);

	/** What a case's store holds. */
	enum Stored {
		/** Nothing: every SVG preference at its default. */
		DEFAULTS("defaults"),
		/** The goldens' option set "crosshair". */
		CROSSHAIR("crosshair"),
		/** The defaults with the crosshair drawn and the three numbers above their fields' bounds. */
		ABOVE_BOUNDS("above-bounds"),
		/** The defaults with the crosshair drawn and the three numbers below their fields' bounds. */
		BELOW_BOUNDS("below-bounds");

		final String text;

		Stored(String text) {
			this.text = text;
		}
	}

	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	private SvgOptionsDialogProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			File example = new File(new File(args[0], "data/examples"), EXAMPLE);
			OptimizerEnvironment.bootstrap(new File(args[1]));
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				owner = new JFrame();
				design(example);
				message();
				for (Stored stored : new Stored[] { Stored.DEFAULTS, Stored.CROSSHAIR }) {
					for (boolean stage : new boolean[] { true, false }) {
						dialog(example, stored, stage);
					}
				}
				for (Stored stored : new Stored[] { Stored.ABOVE_BOUNDS, Stored.BELOW_BOUNDS }) {
					dialog(example, stored, false);
				}
			});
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

	// ------------------------------------------------------------------------------------ the records

	static void design(File example) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(example);
		Map<String, Object> design = CanonicalJson.object();
		design.put("file", example.getName());
		design.put("rocket", document.getRocket().getName());
		design.put("components", OptimizerEnvironment.components(document.getRocket()).size());
		OptimizerEnvironment.line("DESIGN", CanonicalJson.write(design));
	}

	/** The message of OK with no component selected, which the probe never opens (SvgOptionsDialog.java:122-128). */
	static void message() {
		Translator trans = Application.getTranslator();
		Map<String, Object> message = CanonicalJson.object();
		message.put("title", trans.get("SVGOptionPanel.noSelection.title"));
		message.put("message", trans.get("SVGOptionPanel.noSelection.message"));
		OptimizerEnvironment.line("MESSAGE", CanonicalJson.write(message));
	}

	/**
	 * The SVG preferences at their defaults (the eight keys removed: SwingPreferences.clearPreferences() would remove
	 * the node other instances hold), and what {@code stored} holds besides, stored through the setters: they take any
	 * number.
	 */
	static void store(ApplicationPreferences preferences, Stored stored) {
		for (String key : SVG_KEYS) {
			preferences.putString(key, null);
		}
		switch (stored) {
		case DEFAULTS -> {
		}
		case CROSSHAIR -> {
			preferences.setSVGStrokeColor(new Color(255, 0, 0));
			preferences.setSVGStrokeWidth(0.25);
			preferences.setSVGDrawCrosshair(true);
			preferences.setSVGCrosshairColor(new Color(0, 0, 255));
			preferences.setSVGCrosshairSize(5.0);
			preferences.setSVGShowLabels(true);
			preferences.setSVGLabelColor(new Color(0, 128, 0));
			preferences.setSVGPartSpacing(0.0);
		}
		// SVGOptionPanel's bounds: the stroke width 0.001 to 10 mm (:69), the crosshair's size 0.1 to 100 mm (:95), the
		// part spacing 0 to 1 m (:141).
		case ABOVE_BOUNDS -> {
			preferences.setSVGDrawCrosshair(true);
			preferences.setSVGStrokeWidth(20.0);
			preferences.setSVGCrosshairSize(200.0);
			preferences.setSVGPartSpacing(2.0);
		}
		case BELOW_BOUNDS -> {
			preferences.setSVGDrawCrosshair(true);
			preferences.setSVGStrokeWidth(0.0001);
			preferences.setSVGCrosshairSize(0.01);
			preferences.setSVGPartSpacing(-1.0);
		}
		}
	}

	static void dialog(File example, Stored stored, boolean stage) throws Exception {
		ApplicationPreferences preferences = Application.getPreferences();
		store(preferences, stored);
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(example);
		List<RocketComponent> selection = new ArrayList<>();
		if (stage) {
			selection.add(document.getRocket().getChild(0));
		}
		String name = stored.text + (stage ? "-stage-selected" : "-nothing-selected");
		Map<String, Object> start = CanonicalJson.object();
		start.put("name", name);
		start.put("preferences", stored.text);
		start.put("selection", paths(selection));
		OptimizerEnvironment.line("CASE", CanonicalJson.write(start));
		OptimizerEnvironment.line("PREFERENCES",
				CanonicalJson.write(options(preferences.getSVGStrokeColor(), preferences.getSVGStrokeWidth(),
						preferences.isSVGDrawCrosshair(), preferences.getSVGCrosshairColor(),
						preferences.getSVGCrosshairSize(), preferences.isSVGShowLabels(),
						preferences.getSVGLabelColor(), preferences.getSVGPartSpacing())));

		// As BasicFrame.exportSvgProfilesAction() makes it (BasicFrame.java:2034-2035).
		int mark = RecordingTranslator.INSTANCE.mark();
		SvgOptionsDialog dialog = new SvgOptionsDialog(owner, document, selection);
		dialog.setFromPreferences(preferences);
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);

		facts(dialog);
		walk(dialog);
		SVGExportOptions answer = dialog.getExportOptions();
		OptimizerEnvironment.line("OPTIONS",
				CanonicalJson.write(options(answer.getStrokeColor(), answer.getStrokeWidthMm(),
						answer.isDrawCrosshair(), answer.getCrosshairColor(), answer.getCrosshairSizeMm(),
						answer.isShowLabels(), answer.getLabelColor(), answer.getPartSpacingM())));
		Translator trans = Application.getTranslator();
		tree(dialog, "opened");
		button(dialog, trans.get("SVGOptionPanel.btn.selectAll")).doClick();
		tree(dialog, "selectAll");
		button(dialog, trans.get("SVGOptionPanel.btn.selectNone")).doClick();
		tree(dialog, "selectNone");
		Map<String, Object> end = CanonicalJson.object();
		end.put("name", name);
		OptimizerEnvironment.line("END", CanonicalJson.write(end));
		dialog.dispose();
		// The next case starts from the defaults again, and so does whatever runs after the probe's last case.
		store(preferences, Stored.DEFAULTS);
	}

	/** A double as Java's Double.toString() writes it. */
	static CanonicalJson.Num number(double value) {
		if (Double.isNaN(value) || Double.isInfinite(value)) {
			throw new IllegalStateException("not a finite number: " + value);
		}
		return new CanonicalJson.Num(Double.toString(value));
	}

	static List<Object> rgb(Color color) {
		return List.of(color.getRed(), color.getGreen(), color.getBlue());
	}

	static Map<String, Object> options(Color strokeColor, double strokeWidthMm, boolean drawCrosshair,
			Color crosshairColor, double crosshairSizeMm, boolean showLabels, Color labelColor, double partSpacingM) {
		Map<String, Object> options = CanonicalJson.object();
		options.put("strokeColor", rgb(strokeColor));
		options.put("strokeWidthMm", number(strokeWidthMm));
		options.put("drawCrosshair", drawCrosshair);
		options.put("crosshairColor", rgb(crosshairColor));
		options.put("crosshairSizeMm", number(crosshairSizeMm));
		options.put("showLabels", showLabels);
		options.put("labelColor", rgb(labelColor));
		options.put("partSpacingM", number(partSpacingM));
		return options;
	}

	/** The golden path of @p component: "/" for the rocket, else the child indices from the rocket down. */
	static String path(RocketComponent component) {
		int[] indices = OptimizerEnvironment.treePath(component);
		if (indices.length == 0) {
			return "/";
		}
		StringBuilder path = new StringBuilder();
		for (int index : indices) {
			path.append('/').append(index);
		}
		return path.toString();
	}

	static List<Object> paths(List<RocketComponent> components) {
		List<Object> paths = new ArrayList<>();
		for (RocketComponent component : components) {
			paths.add(path(component));
		}
		return paths;
	}

	/** The first component of the class @p type below @p root, depth first; an exception when there is none. */
	static <T> T find(Container root, Class<T> type) {
		T found = findOrNull(root, type);
		if (found == null) {
			throw new IllegalStateException("no " + type.getSimpleName() + " in the dialog");
		}
		return found;
	}

	static <T> T findOrNull(Container root, Class<T> type) {
		for (Component child : root.getComponents()) {
			if (type.isInstance(child)) {
				return type.cast(child);
			}
			if (child instanceof Container container) {
				T found = findOrNull(container, type);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	/** The buttons below @p root, depth first. */
	static void buttons(Container root, List<JButton> buttons) {
		for (Component child : root.getComponents()) {
			if (child instanceof JButton button) {
				buttons.add(button);
			} else if (child instanceof Container container) {
				buttons(container, buttons);
			}
		}
	}

	/** The dialog's one button with the text @p text. */
	static JButton button(SvgOptionsDialog dialog, String text) {
		List<JButton> all = new ArrayList<>();
		buttons(dialog.getContentPane(), all);
		JButton found = null;
		for (JButton button : all) {
			if (text.equals(button.getText())) {
				if (found != null) {
					throw new IllegalStateException("two buttons " + text);
				}
				found = button;
			}
		}
		if (found == null) {
			throw new IllegalStateException("no button " + text);
		}
		return found;
	}

	/** Whether @p root binds the Escape key in any of its three input maps. */
	static boolean bindsEscape(JRootPane root) {
		KeyStroke escape = KeyStroke.getKeyStroke(KeyEvent.VK_ESCAPE, 0);
		for (int condition : new int[] { JComponent.WHEN_FOCUSED, JComponent.WHEN_ANCESTOR_OF_FOCUSED_COMPONENT,
				JComponent.WHEN_IN_FOCUSED_WINDOW }) {
			if (root.getInputMap(condition).get(escape) != null) {
				return true;
			}
		}
		return root.getActionForKeyStroke(escape) != null;
	}

	static void facts(SvgOptionsDialog dialog) {
		JSplitPane split = find(dialog.getContentPane(), JSplitPane.class);
		JButton defaultButton = dialog.getRootPane().getDefaultButton();
		Map<String, Object> facts = CanonicalJson.object();
		facts.put("title", dialog.getTitle());
		facts.put("modality", dialog.getModalityType().name());
		facts.put("resizable", dialog.isResizable());
		facts.put("defaultButton", defaultButton == null ? null : defaultButton.getText());
		facts.put("escape", bindsEscape(dialog.getRootPane()));
		facts.put("width", dialog.getWidth());
		facts.put("height", dialog.getHeight());
		facts.put("dividerLocation", split.getDividerLocation());
		facts.put("resizeWeight", number(split.getResizeWeight()));
		OptimizerEnvironment.line("DIALOG", CanonicalJson.write(facts));
	}

	static void walk(SvgOptionsDialog dialog) {
		OptimizerEnvironment.line("WALK", "{}");
		int[] count = new int[1];
		SwingFacts.Options options = new SwingFacts.Options();
		// The rows of the options: each widget with its MigLayout constraints.
		options.cellContainers.add(dialog.getOptionsPanel());
		SwingFacts.Walk walk = new SwingFacts.Walk(entry -> {
			OptimizerEnvironment.line("E", entry);
			return count[0]++;
		}, options);
		walk.children(dialog.getContentPane(), -1);
		Map<String, Object> end = CanonicalJson.object();
		end.put("entries", count[0]);
		OptimizerEnvironment.line("ENDWALK", CanonicalJson.write(end));
	}

	static void tree(SvgOptionsDialog dialog, String when) {
		SelectableComponentTree tree = find(dialog.getContentPane(), SelectableComponentTree.class);
		ToggleTreeSelectionModel selection = (ToggleTreeSelectionModel) tree.getSelectionModel();
		TreeModel model = tree.getModel();
		List<Object> rows = new ArrayList<>();
		for (int r = 0; r < tree.getRowCount(); r++) {
			TreePath treePath = tree.getPathForRow(r);
			RocketComponent component = (RocketComponent) treePath.getLastPathComponent();
			boolean selected = tree.isRowSelected(r);
			Component rendered = tree.getCellRenderer().getTreeCellRendererComponent(tree, component, selected,
					tree.isExpanded(r), model.isLeaf(component), r, false);
			Map<String, Object> row = CanonicalJson.object();
			row.put("path", path(component));
			row.put("depth", treePath.getPathCount() - 1);
			row.put("name", component.getName());
			row.put("class", component.getClass().getName());
			row.put("enabled", rendered.isEnabled());
			row.put("selectable", selection.isPathEnabled(treePath));
			row.put("selected", selected);
			rows.add(row);
		}
		Map<String, Object> record = CanonicalJson.object();
		record.put("when", when);
		record.put("rows", rows);
		record.put("selected", paths(dialog.getSelectedComponents()));
		OptimizerEnvironment.line("TREE", CanonicalJson.write(record));
	}
}
