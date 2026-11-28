package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.logging.ErrorSet;
import info.openrocket.core.logging.WarningSet;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.ComponentChangeListener;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.MathUtil;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.dialogs.ScaleDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.awt.event.KeyEvent;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import javax.swing.AbstractButton;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JSlider;
import javax.swing.JSpinner;
import javax.swing.KeyStroke;
import javax.swing.SwingUtilities;

/**
 * OpenRocket's scale dialog (swing gui/dialogs/ScaleDialog.java) on loaded designs, for QtRocket's scale-dialog pins
 * (Milestone 5: the core's ComponentScalerGolden and the GUI's dialog tests).
 * <p>
 * The cases come from cases.txt (the first argument; its head says what a line holds): a design of the repository (the
 * second argument), the components selected when the dialog opens, whether the dialog is Scale Fin's (onlySelection),
 * and the steps a user takes in it. Each design is loaded as QtRocket's GUI tests load it (DesignInjectors: the bundled
 * motors, or TestRockets' seven for a test rocket's re-save, and the six presets of the example designs from the
 * bundled .orc files below the third argument), left as OpenFileWorker leaves a document File > Open loads (its file
 * set, saved), its UUIDs seeded from the case's id (DeterministicUuids), and settled as the golden harness settles a
 * design (tools/openrocket-goldens' AutomaticDimensions): OpenRocket computes automatic dimensions lazily and keeps
 * them, and its window paints the figure and the overlay before a user can open the dialog, which refreshes them (the
 * open-designs family's parts-library probe says more). FlatLaf Light.
 * <p>
 * For each case, on the event dispatch thread: the save of the settled design (OpenRocketSaver, no simulation data:
 * the "before" text), the fin sets' tabs, and for a selection of other than one component the diameter of every
 * symmetric component as the dialog's initial size reads them; then the dialog (never shown: a JDialog, which a
 * headless AWT refuses to make, so the probe runs under xvfb-run), its title and window options, its walk and its
 * state; each step as a user takes it (a choice in the "Scale:" combo, a click on a check box, text typed into a
 * spinner and committed, the slider moved) and the state after it; then Scale or Cancel (doClick()), the events the
 * rocket fired, the document's undo state, the lines of the save that the scale changed (placed as QtRocket's
 * GoldenResaves.h placedLineChanges() places them), the fin sets' tabs again, and what the document's Undo gives back.
 * <p>
 * Output: one line each, its fields separated by tabs; a text has its backslashes, newlines and tabs escaped as \\, \n
 * and \t, and a missing one (Java's null) is &lt;null&gt;; every double Double.toHexString; a component is its path
 * (the names from the stage down, each '\', '/' and '#' escaped with a backslash, a later child of its name with
 * "#&lt;occurrence&gt;", joined by '/'; the rocket the empty path):
 * <ul>
 * <li>CASE id kind file onlySelection steps (a case; then its lines, up to END)</li>
 * <li>SELECT path (each selected component, in the selection's order)</li>
 * <li>FIN before|after path length tabOffset tabOffsetMethod tabFrontEdge tabTrailingEdge tabHeight tabLength
 * thickness (each fin set, in tree order)</li>
 * <li>SYM path diameter (each symmetric component in tree order, the rocket's iterator: max(2 fore radius, 2 aft
 * radius), as the dialog's initial size reads them for no or several selected components; not for one)</li>
 * <li>FIXED size (the initial "Scale from" of QtRocket's fix of OpenRocket bug 71: for no or several selected
 * components the largest of the SYM diameters, where OpenRocket takes the last one; for one, OpenRocket's; below 1 mm
 * the dialog's fallback, 10 cm rounded in the default length unit)</li>
 * <li>UNDO before|after position descriptions next stored clean saved undoAvailable undoDescription redoAvailable
 * redoDescription (the document's undo state before the dialog is made and after Scale or Cancel: the private undo
 * fields, read by reflection, then isUndoAvailable(), getUndoDescription(), isRedoAvailable() and
 * getRedoDescription())</li>
 * <li>TITLE title modality defaultCloseOperation defaultButton escape (the dialog: getTitle(), its ModalityType, the
 * default close operation, the root pane's default button's text, the action key the root pane binds to Escape)</li>
 * <li>W line (the walk of the content pane: LABEL (a UnitSelector is a label), COMBO, SPINNER, SLIDER, CHECK, BUTTON,
 * each with " disabled" and " tip=..." as they apply, in the format of the simulation-dialog family's walk)</li>
 * <li>STATE initial|&lt;step&gt; options selected from to multiplier fromText toText multiplierText fromUnit toUnit
 * multiplierUnit slider massEnabled massSelected offsetsEnabled offsetsSelected (the dialog's state: the combo's
 * items, joined by "|", and its selection; the three values in SI units and as their spinners and unit selectors show
 * them; the slider's value (0 to 1000); the two check boxes)</li>
 * <li>STEP index step (a step, as cases.txt gives it; its STATE follows; the last step, scale or cancel, has none)</li>
 * <li>EVENT type source (each change event the rocket fired from Scale's or Cancel's click until it returned:
 * ComponentChangeEvent.getType() and the source's name)</li>
 * <li>CHANGE sign line text (each line of the save that differs after the click: "-" for a line of the "before" text
 * and "+" for one of the "after" text, with its number from 1, the line without its indentation)</li>
 * <li>UNDONE count (with an undo available after the click: how many lines of the save after the document's undo
 * differ from the "before" text), then UNDONE-CHANGE sign line text for each of them (as CHANGE)</li>
 * <li>END</li>
 * </ul>
 * usage: ScaleDialogProbe CASES REPOSITORY COMPONENTS
 */
public class ScaleDialogProbe {

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			DesignInjectors.bootstrap(new File(args[2]), "scale-dialog");
			File repository = new File(args[1]);
			List<String> cases = Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8);
			onEdt(() -> GUIUtil.setUITheme(UITheme.Themes.LIGHT));
			for (String c : cases) {
				if (c.isBlank() || c.startsWith("#")) {
					continue;
				}
				String[] fields = c.split("\t", -1);
				if (fields.length != 6) {
					throw new IllegalStateException("not a case: " + c);
				}
				onEdt(() -> runCase(fields, repository));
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

	/** Runs @p body on the event dispatch thread, rethrowing what it throws. */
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

	static String hex(double value) {
		return Double.toHexString(value);
	}

	static Object field(Object o, String name) throws Exception {
		Class<?> c = o.getClass();
		while (c != null) {
			try {
				Field f = c.getDeclaredField(name);
				f.setAccessible(true);
				return f.get(o);
			} catch (NoSuchFieldException e) {
				c = c.getSuperclass();
			}
		}
		throw new NoSuchFieldException(name);
	}

	// ------------------------------------------------------------------------------------ components

	/** The component @p spec names: "name" or "name#k", the k-th of that name in tree order, the rocket included. */
	static RocketComponent find(Rocket rocket, String spec) {
		String name = spec;
		int k = 1;
		int hash = spec.lastIndexOf('#');
		if (hash >= 0) {
			name = spec.substring(0, hash);
			k = Integer.parseInt(spec.substring(hash + 1));
		}
		int seen = 0;
		Iterator<RocketComponent> it = rocket.iterator(true);
		while (it.hasNext()) {
			RocketComponent c = it.next();
			if (c.getName().equals(name) && ++seen == k) {
				return c;
			}
		}
		throw new IllegalArgumentException("no component " + spec);
	}

	/** The path of @p component (see the class comment). */
	static String path(RocketComponent component) {
		List<String> elements = new ArrayList<>();
		for (RocketComponent c = component; c.getParent() != null; c = c.getParent()) {
			int occurrence = 0;
			for (RocketComponent sibling : c.getParent().getChildren()) {
				if (sibling.getName().equals(c.getName())) {
					occurrence++;
				}
				if (sibling == c) {
					break;
				}
			}
			String name = c.getName().replace("\\", "\\\\").replace("/", "\\/").replace("#", "\\#");
			elements.add(0, occurrence == 1 ? name : name + "#" + occurrence);
		}
		return esc(String.join("/", elements));
	}

	static void fins(String when, Rocket rocket) {
		for (RocketComponent c : rocket) {
			if (c instanceof FinSet f) {
				line("FIN", when, path(f), hex(f.getLength()), hex(f.getTabOffset()), f.getTabOffsetMethod().name(),
						hex(f.getTabFrontEdge()), hex(f.getTabTrailingEdge()), hex(f.getTabHeight()),
						hex(f.getTabLength()), hex(f.getThickness()));
			}
		}
	}

	// ------------------------------------------------------------ settling (tools/openrocket-goldens)

	static void settle(Rocket rocket) {
		List<RocketComponent> comps = new ArrayList<>();
		for (RocketComponent c : rocket) {
			comps.add(c);
		}
		List<Object> previous = snapshot(comps);
		for (int pass = 0; pass < 20; pass++) {
			List<Object> current = snapshot(comps);
			if (current.equals(previous)) {
				return;
			}
			previous = current;
		}
		throw new IllegalStateException("did not settle: " + rocket.getName());
	}

	static List<Object> snapshot(List<RocketComponent> comps) {
		List<Object> values = new ArrayList<>();
		for (RocketComponent c : comps) {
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

	// ------------------------------------------------------------------------------------ the document

	static String saveXml(OpenRocketDocument doc) throws Exception {
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(false);
		WarningSet warnings = new WarningSet();
		ErrorSet errors = new ErrorSet();
		ByteArrayOutputStream out = new ByteArrayOutputStream(1 << 16);
		new OpenRocketSaver().save(out, doc, options, warnings, errors);
		if (!errors.isEmpty()) {
			throw new IllegalStateException("the save reports errors: " + errors);
		}
		return out.toString(StandardCharsets.UTF_8);
	}

	@SuppressWarnings("unchecked")
	static void undo(String when, OpenRocketDocument doc) throws Exception {
		StringBuilder descriptions = new StringBuilder();
		List<String> list = (List<String>) field(doc, "undoDescription");
		for (int i = 0; i < list.size(); i++) {
			descriptions.append(i > 0 ? "|" : "").append(esc(list.get(i)));
		}
		Method clean = OpenRocketDocument.class.getDeclaredMethod("isCleanState");
		clean.setAccessible(true);
		line("UNDO", when, field(doc, "undoPosition"), descriptions, esc((String) field(doc, "nextDescription")),
				esc((String) field(doc, "storedDescription")), clean.invoke(doc), doc.isSaved(),
				doc.isUndoAvailable(), esc(doc.getUndoDescription()), doc.isRedoAvailable(),
				esc(doc.getRedoDescription()));
	}

	/** The lines of @p text, each without its '\n' (a text that ends with '\n' has no empty line after it). */
	static List<String> lines(String text) {
		List<String> out = new ArrayList<>(List.of(text.split("\n", -1)));
		if (!out.isEmpty() && out.get(out.size() - 1).isEmpty()) {
			out.remove(out.size() - 1);
		}
		return out;
	}

	/**
	 * The lines that differ between @p before and @p after, placed as QtRocket's placedLineChanges() of
	 * tests/core/goldens/GoldenResaves.h places them: the lines both texts start and end with set aside, then a
	 * longest common subsequence of the lines between, a removed line before an added one where both would do; each
	 * as {sign, number from 1, the line without its indentation (the spaces in front, as lineChanges() writes it)}.
	 */
	static List<String[]> changes(String before, String after) {
		List<String> a = lines(before);
		List<String> b = lines(after);
		int start = 0;
		while (start < a.size() && start < b.size() && a.get(start).equals(b.get(start))) {
			++start;
		}
		int endA = a.size();
		int endB = b.size();
		while (endA > start && endB > start && a.get(endA - 1).equals(b.get(endB - 1))) {
			--endA;
			--endB;
		}
		int n = endA - start;
		int m = endB - start;
		if ((long) (n + 1) * (m + 1) > 25_000_000L) {
			throw new IllegalStateException("texts too long to compare: " + a.size() + " and " + b.size() + " lines");
		}
		int[][] common = new int[n + 1][m + 1];
		for (int i = n - 1; i >= 0; i--) {
			for (int j = m - 1; j >= 0; j--) {
				common[i][j] = a.get(start + i).equals(b.get(start + j)) ? common[i + 1][j + 1] + 1
						: Math.max(common[i + 1][j], common[i][j + 1]);
			}
		}
		List<String[]> out = new ArrayList<>();
		int i = 0;
		int j = 0;
		while (i < n || j < m) {
			if (i < n && j < m && a.get(start + i).equals(b.get(start + j))) {
				++i;
				++j;
			} else if (j == m || (i < n && common[i + 1][j] >= common[i][j + 1])) {
				out.add(new String[] { "-", Integer.toString(start + i + 1), a.get(start + i).stripLeading() });
				++i;
			} else {
				out.add(new String[] { "+", Integer.toString(start + j + 1), b.get(start + j).stripLeading() });
				++j;
			}
		}
		return out;
	}

	// ------------------------------------------------------------------------------------ the walk

	static String clean(String s) {
		return s == null ? "" : s.replace("\n", "\\n").replace("\t", "\\t");
	}

	static String state(Component c) {
		String en = c.isEnabled() ? "" : " disabled";
		String tip = c instanceof JComponent jc && jc.getToolTipText() != null ? " tip=" + clean(jc.getToolTipText()) : "";
		return en + tip;
	}

	static String spinnerText(JSpinner spinner) {
		return ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField().getText();
	}

	/** The line of @p c, or null for a container the walk enters. */
	static String describe(Component c) {
		if (c instanceof JSpinner sp) {
			return "SPINNER " + clean(spinnerText(sp));
		}
		if (c instanceof JComboBox<?> cb) {
			StringBuilder items = new StringBuilder();
			for (int i = 0; i < cb.getItemCount(); i++) {
				items.append(i > 0 ? "|" : "").append(cb.getItemAt(i));
			}
			return "COMBO selected=" + clean(String.valueOf(cb.getSelectedItem())) + " items=" + clean(items.toString())
					+ (cb.isEditable() ? " editable" : "");
		}
		if (c instanceof JCheckBox cb) {
			return "CHECK " + cb.getText() + " selected=" + cb.isSelected();
		}
		if (c instanceof AbstractButton b) {
			return "BUTTON " + clean(b.getText()) + (b.getIcon() != null ? " icon" : "");
		}
		if (c instanceof JSlider s) {
			return "SLIDER " + s.getMinimum() + ".." + s.getMaximum() + " at " + s.getValue();
		}
		if (c instanceof JLabel l) {
			return "LABEL " + clean(l.getText()) + (l.getIcon() != null ? " icon" : "");
		}
		return null;
	}

	static void walk(Component c) {
		if (!c.isVisible()) {
			return;
		}
		String line = describe(c);
		if (line != null) {
			line("W", esc(line + state(c)));
			return;
		}
		if (c instanceof Container k) {
			for (Component child : k.getComponents()) {
				walk(child);
			}
		}
	}

	static <T> List<T> find(Component c, Class<T> type) {
		List<T> found = new ArrayList<>();
		if (type.isInstance(c)) {
			found.add(type.cast(c));
		}
		if (c instanceof Container k && !(c instanceof JSpinner) && !(c instanceof JComboBox)) {
			for (Component child : k.getComponents()) {
				found.addAll(find(child, type));
			}
		}
		return found;
	}

	// ------------------------------------------------------------------------------------ the dialog

	/** The widgets of a ScaleDialog the steps use and the state shows. */
	static final class Widgets {
		JComboBox<?> scope;
		JCheckBox mass;
		JCheckBox offsets;
		JSpinner multiplier;
		JSpinner from;
		JSpinner to;
		UnitSelector multiplierUnit;
		UnitSelector fromUnit;
		UnitSelector toUnit;
		JSlider slider;
		JButton scale;
		JButton cancel;
		info.openrocket.swing.gui.adaptors.DoubleModel multiplierModel;
		info.openrocket.swing.gui.adaptors.DoubleModel fromModel;
		info.openrocket.swing.gui.adaptors.DoubleModel toModel;
	}

	static Widgets widgets(ScaleDialog dialog) throws Exception {
		Widgets w = new Widgets();
		Container content = dialog.getContentPane();
		w.scope = (JComboBox<?>) field(dialog, "selectionOption");
		w.mass = (JCheckBox) field(dialog, "scaleMassValues");
		w.offsets = (JCheckBox) field(dialog, "scaleOffsets");
		List<JSpinner> spinners = find(content, JSpinner.class);
		List<UnitSelector> units = find(content, UnitSelector.class);
		List<JSlider> sliders = find(content, JSlider.class);
		List<JButton> buttons = find(content, JButton.class);
		if (spinners.size() != 3 || units.size() != 3 || sliders.size() != 1 || buttons.size() != 2) {
			throw new IllegalStateException("not the scale dialog's widgets: " + spinners.size() + " spinners, "
					+ units.size() + " unit selectors, " + sliders.size() + " sliders, " + buttons.size() + " buttons");
		}
		w.multiplier = spinners.get(0);
		w.from = spinners.get(1);
		w.to = spinners.get(2);
		w.multiplierUnit = units.get(0);
		w.fromUnit = units.get(1);
		w.toUnit = units.get(2);
		w.slider = sliders.get(0);
		w.scale = buttons.get(0);
		w.cancel = buttons.get(1);
		w.multiplierModel = (info.openrocket.swing.gui.adaptors.DoubleModel) field(dialog, "multiplier");
		w.fromModel = (info.openrocket.swing.gui.adaptors.DoubleModel) field(dialog, "fromField");
		w.toModel = (info.openrocket.swing.gui.adaptors.DoubleModel) field(dialog, "toField");
		if (!"Scale".equals(w.scale.getText()) || !"Cancel".equals(w.cancel.getText())) {
			throw new IllegalStateException("not the buttons Scale and Cancel: " + w.scale.getText() + ", "
					+ w.cancel.getText());
		}
		return w;
	}

	static void state(String phase, Widgets w) {
		StringBuilder options = new StringBuilder();
		for (int i = 0; i < w.scope.getItemCount(); i++) {
			options.append(i > 0 ? "|" : "").append(w.scope.getItemAt(i));
		}
		line("STATE", phase, esc(options.toString()), esc(String.valueOf(w.scope.getSelectedItem())),
				hex(w.fromModel.getValue()), hex(w.toModel.getValue()), hex(w.multiplierModel.getValue()),
				esc(spinnerText(w.from)), esc(spinnerText(w.to)), esc(spinnerText(w.multiplier)),
				esc(w.fromUnit.getSelectedUnit().getUnit()), esc(w.toUnit.getSelectedUnit().getUnit()),
				esc(w.multiplierUnit.getSelectedUnit().getUnit()), w.slider.getValue(), w.mass.isEnabled(),
				w.mass.isSelected(), w.offsets.isEnabled(), w.offsets.isSelected());
	}

	static String closeOperation(int operation) {
		return switch (operation) {
			case JDialog.DO_NOTHING_ON_CLOSE -> "DO_NOTHING_ON_CLOSE";
			case JDialog.HIDE_ON_CLOSE -> "HIDE_ON_CLOSE";
			case JDialog.DISPOSE_ON_CLOSE -> "DISPOSE_ON_CLOSE";
			default -> Integer.toString(operation);
		};
	}

	/**
	 * Takes the step @p step (not scale or cancel) in the dialog as a user takes it. A step a user cannot take (a
	 * choice the combo does not offer, a click on a disabled check box) fails the probe.
	 */
	static void step(String step, Widgets w) {
		int equals = step.indexOf('=');
		if (equals < 0) {
			throw new IllegalArgumentException("not a step: " + step);
		}
		String key = step.substring(0, equals);
		String value = step.substring(equals + 1);
		switch (key) {
			case "scope" -> {
				boolean offered = false;
				for (int i = 0; i < w.scope.getItemCount(); i++) {
					offered |= value.equals(w.scope.getItemAt(i));
				}
				if (!offered) {
					throw new IllegalArgumentException("the combo does not offer " + value);
				}
				w.scope.setSelectedItem(value);
			}
			case "mass", "offsets" -> {
				JCheckBox box = key.equals("mass") ? w.mass : w.offsets;
				if (!box.isEnabled()) {
					throw new IllegalArgumentException("the check box " + box.getText() + " is disabled");
				}
				if (!value.equals("0") && !value.equals("1")) {
					throw new IllegalArgumentException("not 0 or 1: " + step);
				}
				// A click, when the box is not as the step wants it.
				if (box.isSelected() != value.equals("1")) {
					box.doClick();
				}
			}
			// The text committed by the spinner's editor, which hands it to the model as a String.
			case "multiplier" -> w.multiplier.getModel().setValue(value);
			case "from" -> w.from.getModel().setValue(value);
			case "to" -> w.to.getModel().setValue(value);
			case "slider" -> w.slider.setValue(Integer.parseInt(value));
			default -> throw new IllegalArgumentException("not a step: " + step);
		}
	}

	// ------------------------------------------------------------------------------------ a case

	static void runCase(String[] fields, File repository) throws Exception {
		String id = fields[0];
		String kind = fields[1];
		File file = new File(repository, fields[2]);
		String selectionSpec = fields[3];
		boolean onlySelection = switch (fields[4]) {
			case "0" -> false;
			case "1" -> true;
			default -> throw new IllegalArgumentException(id + ": onlySelection is not 0 or 1");
		};
		String[] steps = fields[5].split(";", -1);
		String last = steps[steps.length - 1];
		if (!last.equals("scale") && !last.equals("cancel")) {
			throw new IllegalArgumentException(id + ": the last step is not scale or cancel");
		}

		Application.setInjector(DesignInjectors.forKind(kind));
		DeterministicUuids.reseed(id);
		OpenRocketDocument doc = new GeneralRocketLoader(file).load();
		// As OpenFileWorker leaves a document File > Open loads.
		doc.setFile(file);
		doc.setSaved(true);
		Rocket rocket = doc.getRocket();
		settle(rocket);
		line("CASE", id, kind, esc(fields[2]), onlySelection, esc(fields[5]));

		List<RocketComponent> selection = new ArrayList<>();
		if (!selectionSpec.equals("-")) {
			for (String spec : selectionSpec.split("\\|")) {
				selection.add(find(rocket, spec));
			}
		}
		for (RocketComponent c : selection) {
			line("SELECT", path(c));
		}

		String before = saveXml(doc);
		fins("before", rocket);

		// QtRocket's initial size (OpenRocket bug 71): the largest diameter where the dialog takes the last.
		double fixed = 0;
		double lastDiameter = 0;
		if (selection.size() != 1) {
			for (RocketComponent c : rocket) {
				if (c instanceof SymmetricComponent s) {
					double diameter = MathUtil.max(s.getForeRadius() * 2, s.getAftRadius() * 2);
					line("SYM", path(c), hex(diameter));
					lastDiameter = diameter;
					fixed = MathUtil.max(fixed, diameter);
				}
			}
			Unit unit = UnitGroup.UNITS_LENGTH.getDefaultUnit();
			double fallback = unit.fromUnit(unit.round(unit.toUnit(0.1)));
			if (fixed < 0.001) {
				fixed = fallback;
			}
			if (lastDiameter < 0.001) {
				lastDiameter = fallback;
			}
		}

		undo("before", doc);
		ScaleDialog dialog = new ScaleDialog(doc, selection, null, onlySelection);
		Widgets w = widgets(dialog);
		if (selection.size() == 1) {
			fixed = w.fromModel.getValue();
		} else if (Double.compare(lastDiameter, w.fromModel.getValue()) != 0) {
			throw new IllegalStateException(id + ": the dialog's initial size " + w.fromModel.getValue()
					+ " is not the last diameter " + lastDiameter);
		}
		line("FIXED", hex(fixed));
		line("TITLE", esc(dialog.getTitle()), dialog.getModalityType().name(),
				closeOperation(dialog.getDefaultCloseOperation()),
				esc(dialog.getRootPane().getDefaultButton() == null ? null
						: dialog.getRootPane().getDefaultButton().getText()),
				esc(String.valueOf(dialog.getRootPane().getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW)
						.get(KeyStroke.getKeyStroke(KeyEvent.VK_ESCAPE, 0)))));
		walk(dialog.getContentPane());
		state("initial", w);

		for (int i = 0; i + 1 < steps.length; i++) {
			line("STEP", i, esc(steps[i]));
			step(steps[i], w);
			state(Integer.toString(i), w);
		}

		List<String> events = new ArrayList<>();
		ComponentChangeListener listener = e -> events.add(e.getType() + "\t"
				+ esc(e.getSource() == null ? null : e.getSource().getName()));
		rocket.addComponentChangeListener(listener);
		(last.equals("scale") ? w.scale : w.cancel).doClick();
		rocket.removeComponentChangeListener(listener);
		for (String event : events) {
			line("EVENT", event);
		}
		undo("after", doc);

		String after = saveXml(doc);
		for (String[] change : changes(before, after)) {
			line("CHANGE", change[0], change[1], esc(change[2]));
		}
		fins("after", rocket);
		dialog.dispose();
		if (doc.isUndoAvailable()) {
			doc.undo();
			List<String[]> undone = changes(before, saveXml(doc));
			line("UNDONE", undone.size());
			for (String[] change : undone) {
				line("UNDONE-CHANGE", change[0], change[1], esc(change[2]));
			}
		}
		line("END");
	}
}
