package info.qtrocket.guireference;

import java.awt.EventQueue;
import java.awt.SecondaryLoop;
import java.awt.Toolkit;
import java.awt.Window;
import java.beans.PropertyChangeListener;
import java.util.Enumeration;
import java.util.List;
import java.util.Set;

import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JSpinner;
import javax.swing.JTable;
import javax.swing.JToggleButton;
import javax.swing.JTree;
import javax.swing.table.TableModel;
import javax.swing.tree.DefaultMutableTreeNode;
import javax.swing.tree.TreePath;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.optimization.general.OptimizationException;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.dialogs.optimization.GeneralOptimizationDialog;

/**
 * The rocket optimizer of a version 6 scenario (Milestone 7, plan section 14.6 "Interop"): Tools &gt; Rocket
 * optimization (BasicFrame.java:832-845: {@code new GeneralOptimizationDialog(document, frame)}, modeless, over a
 * working copy of the design, OpenRocketDocument.copy()), its settings, a run to its end, Apply optimization and Close.
 * The run is OpenRocket's own (GeneralOptimizationDialog.startOptimization(): its OptimizationWorker thread and the
 * evaluation thread of its ParallelExecutorCache), waited for through the dialog's own state, never a sleep: the step
 * pumps the event queue (a secondary loop) until the worker's done() has run on the event dispatch thread and the
 * Start button, which done() disables for 750 ms (GeneralOptimizationDialog.java:748-756), is enabled again.
 * <p>
 * A scenario optimizes the stability only (its evaluations fly nothing): a flight goal's path is not reproducible
 * across the programs (plan section 14.6). Its path is deterministic (one evaluation thread, the optimizer's decisions
 * on the values), but for its count of evaluations, which depends on the threads' timing (OpenRocket's evaluation
 * thread evaluates the points the search queues ahead, or not; QtRocket evaluates lazily, by design): no record holds
 * the count ("Evaluations:"). The case must hold no near tie, which a record could not show (README.md, "Version 6").
 * <p>
 * OpenRocket bugs the steps avoid (README.md, "QtRocket's fixes of OpenRocket's bugs (version 6)"): the dialog is
 * never closed during a run (160) and no run is stopped (161); it is opened while the design is modified (162: the
 * step fails when the opening changed the design's saved state); the modifiers chosen are never clamped and change no
 * other value (163); no limit or range is changed after a run (164); no Reset (165), no Plot path (166, 169, 172);
 * no modifier with a negative current value (167: a current value of zero gets the range 0 to 0 in both).
 * <p>
 * Every method runs on the event dispatch thread.
 */
final class RocketOptimization {

	private static final Translator trans = Application.getTranslator();

	/** The window name of the dialog (the record's "open"). */
	static final String WINDOW = "GeneralOptimizationDialog";

	/** The goals by their ids (the scenario's) and the goal box's items, GeneralOptimizationDialog.GOAL_*. */
	private static final List<String> GOALS = List.of("maximize", "minimize", "seek");

	private RocketOptimization() {
	}

	/** The text of the dialog's Close button (GeneralOptimizationDialog.java:605: "btn.close"), for the step close. */
	static String closeText() {
		return trans.get("GeneralOptimizationDialog.btn.close");
	}

	/**
	 * Tools &gt; Rocket optimization: OpenRocket's dialog of @p document over @p owner, shown (modeless). The design's
	 * saved state must stay as it was (OpenRocket bug 162: OpenRocketDocument.copy() can mark the design modified,
	 * QtRocket's never does; open the dialog while the design is modified).
	 */
	static GeneralOptimizationDialog open(OpenRocketDocument document, Window owner) {
		boolean saved = document.isSaved();
		GeneralOptimizationDialog dialog;
		try {
			dialog = new GeneralOptimizationDialog(document, owner);
		} catch (InterruptedException e) {
			throw new IllegalStateException("the Rocket optimization dialog did not open (no simulation)", e);
		}
		dialog.setVisible(true);
		SimulationQuestions.flushQueue();
		if (!dialog.isVisible()) {
			throw new IllegalStateException("the Rocket optimization dialog did not open");
		}
		if (document.isSaved() != saved) {
			dialog.dispose();
			throw new IllegalStateException("bug 162: opening the Rocket optimization dialog marked the design modified"
					+ " (QtRocket's never does): open it while the design is modified");
		}
		return dialog;
	}

	// ------------------------------------------------------------------ the settings

	/**
	 * The settings of the open dialog @p dialog: each edit with exactly one member, in order, each changing what the
	 * dialog shows:
	 * <ul>
	 * <li>{"addModifier": {"component": a component path, "modifier": the modifier's name as the tree shows it
	 * ("Length")}}: the modifier's node of the "Available parameters" tree clicked (below its component's node, in the
	 * group "Optimization parameters" of a component with children: SimulationModifierTree.populateTree()) and
	 * "Add" clicked;</li>
	 * <li>{"range": {"row": a row of the "Parameters to optimize" table, "column": "min" or "max", "text": the text
	 * typed into the cell's spinner (DoubleCellEditor), in the row's unit}}: the cell edited and committed;</li>
	 * <li>{"simulation": the item of the "Optimize simulation:" box}, {"parameter": the item of the "Optimized value:"
	 * box}: chosen by their texts;</li>
	 * <li>{"goal": "maximize", "minimize" or "seek"}: the "Optimization goal:" box's item;</li>
	 * <li>{"seek": {"text", "unit"}}: the sought value, typed after the unit chosen (shown for the goal seek);</li>
	 * <li>{"minimumStability": {"checked": the box clicked into that state}} or {"minimumStability": {"text",
	 * "unit"}}: the spinner typed after the unit chosen (enabled while the box is ticked); "maximumStability"
	 * likewise.</li>
	 * </ul>
	 */
	static void setup(GeneralOptimizationDialog dialog, JsonArray edits) {
		for (int i = 0; i < edits.size(); i++) {
			JsonObject edit = edits.get(i).getAsJsonObject();
			try {
				if (edit.size() != 1) {
					throw new IllegalArgumentException("an edit of the Rocket optimization dialog has exactly one member");
				}
				String key = edit.keySet().iterator().next();
				JsonElement value = edit.get(key);
				if (Set.of("range", "minimumStability", "maximumStability").contains(key)
						&& !((List<?>) Reflection.get(GeneralOptimizationDialog.class, dialog, "optimizationPath"))
								.isEmpty()) {
					throw new IllegalStateException("bug 164: a change of a range or a stability limit after a run (QtRocket"
							+ " clears the run's results, OpenRocket keeps them)");
				}
				switch (key) {
					case "addModifier" -> addModifier(dialog, value.getAsJsonObject());
					case "range" -> range(dialog, value.getAsJsonObject());
					case "simulation" -> chooseItem(field(dialog, "simulationSelectionCombo", JComboBox.class),
							value.getAsString(), "Optimize simulation:");
					case "parameter" -> chooseItem(field(dialog, "optimizationParameterCombo", JComboBox.class),
							value.getAsString(), "Optimized value:");
					case "goal" -> goal(dialog, value.getAsString());
					case "seek" -> typeNumber(field(dialog, "optimizationGoalSpinner", JSpinner.class),
							value.getAsJsonObject(), "the sought value");
					case "minimumStability", "maximumStability" -> stability(dialog, key, value.getAsJsonObject());
					default -> throw new IllegalArgumentException("an edit of the Rocket optimization dialog the tool"
							+ " does not know: " + key);
				}
			} catch (RuntimeException e) {
				throw new IllegalStateException("edit " + i + " of the Rocket optimization dialog failed: " + edit, e);
			}
			SimulationQuestions.flushQueue();
		}
	}

	/** The private field @p name of the dialog. */
	private static <T> T field(GeneralOptimizationDialog dialog, String name, Class<T> type) {
		return type.cast(Reflection.get(GeneralOptimizationDialog.class, dialog, name));
	}

	/** The dialog's selected simulation (of the working copy: getSelectedSimulation()). */
	private static Simulation selectedSimulation(GeneralOptimizationDialog dialog) {
		return (Simulation) Reflection.invoke(dialog, "getSelectedSimulation");
	}

	@SuppressWarnings("unchecked")
	private static List<SimulationModifier> chosen(GeneralOptimizationDialog dialog) {
		return (List<SimulationModifier>) Reflection.get(GeneralOptimizationDialog.class, dialog, "selectedModifiers");
	}

	/** See setup(): the tree's node of the modifier clicked, then Add (GeneralOptimizationDialog.java:262-276). */
	private static void addModifier(GeneralOptimizationDialog dialog, JsonObject edit) {
		Questions.members(edit, Set.of("component", "modifier"), Set.of("component", "modifier"));
		OpenRocketDocument copy = field(dialog, "documentCopy", OpenRocketDocument.class);
		RocketComponent component = ComponentPaths.resolve(copy.getRocket(),
				Scenario.path(edit.getAsJsonArray("component")));
		String name = Questions.string(edit, "modifier");
		JTree tree = field(dialog, "availableModifierTree", JTree.class);
		DefaultMutableTreeNode found = null;
		DefaultMutableTreeNode root = (DefaultMutableTreeNode) tree.getModel().getRoot();
		for (Enumeration<?> e = root.preorderEnumeration(); e.hasMoreElements();) {
			DefaultMutableTreeNode node = (DefaultMutableTreeNode) e.nextElement();
			if (node.getUserObject() instanceof SimulationModifier m && m.getRelatedObject() == component
					&& m.getName().equals(name)) {
				if (found != null) {
					throw new IllegalStateException("the tree has two modifiers " + name + " of " + component.getName());
				}
				found = node;
			}
		}
		if (found == null) {
			throw new IllegalArgumentException("the tree has no modifier " + name + " of " + component.getName());
		}
		SimulationModifier modifier = (SimulationModifier) found.getUserObject();
		if (chosen(dialog).contains(modifier)) {
			throw new IllegalArgumentException("the modifier " + name + " of " + component.getName()
					+ " is chosen already");
		}
		try {
			if (modifier.getCurrentSIValue(selectedSimulation(dialog)) < 0) {
				throw new IllegalStateException("bug 167: the current value of " + name + " of " + component.getName()
						+ " is negative (OpenRocket's range is the one value twice it, QtRocket's twice it to half of it)");
			}
		} catch (OptimizationException e) {
			throw new IllegalStateException("the modifier " + name + " reads no current value", e);
		}
		// A click on the node (the tree's selection), then Add.
		tree.setSelectionPath(new TreePath(found.getPath()));
		SimulationQuestions.flushQueue();
		JButton add = field(dialog, "addButton", JButton.class);
		if (!add.isShowing() || !add.isEnabled()) {
			throw new IllegalStateException("Add is not shown or disabled with the modifier selected");
		}
		add.doClick(0);
		if (!chosen(dialog).contains(modifier)) {
			throw new IllegalStateException("Add did not choose the modifier " + name);
		}
	}

	/**
	 * See setup(): the Minimum or Maximum cell of a row of the table edited as a double click and typing do it
	 * (JTable.editCellAt: its DoubleCellEditor's spinner), the text committed through the spinner's model, then the
	 * cell's edit stopped (Enter: DoubleCellEditor.stopCellEditing(), the table model's setValueAt(), the modifier's
	 * setMinValue() or setMaxValue() in SI units).
	 */
	private static void range(GeneralOptimizationDialog dialog, JsonObject edit) {
		Questions.members(edit, Set.of("row", "column", "text"), Set.of("row", "column", "text"));
		JTable table = field(dialog, "selectedModifierTable", JTable.class);
		int row = edit.get("row").getAsInt();
		if (row < 0 || row >= table.getRowCount()) {
			throw new IllegalArgumentException("the table has no row " + row + " (" + table.getRowCount() + " rows)");
		}
		int modelColumn = switch (Questions.string(edit, "column")) {
			case "min" -> 2;
			case "max" -> 3;
			default -> throw new IllegalArgumentException("a range's column is min or max");
		};
		TableModel model = table.getModel();
		int modelRow = table.convertRowIndexToModel(row);
		Object before = model.getValueAt(modelRow, modelColumn);
		if (!table.editCellAt(row, table.convertColumnIndexToView(modelColumn))) {
			throw new IllegalStateException("the cell cannot be edited");
		}
		JSpinner spinner = (JSpinner) table.getEditorComponent();
		spinner.getModel().setValue(Questions.string(edit, "text"));
		if (!table.getCellEditor().stopCellEditing()) {
			throw new IllegalStateException("the cell refused " + Questions.string(edit, "text"));
		}
		if (model.getValueAt(modelRow, modelColumn).equals(before)) {
			throw new IllegalArgumentException("the cell shows " + Questions.string(edit, "text") + " already");
		}
	}

	/** The item of @p combo whose text is @p text chosen (exactly one), which must change the box's item. */
	private static void chooseItem(JComboBox<?> combo, String text, String label) {
		if (!combo.isShowing() || !combo.isEnabled()) {
			throw new IllegalStateException("the box " + label + " is not shown or disabled");
		}
		int found = -1;
		for (int i = 0; i < combo.getItemCount(); i++) {
			if (String.valueOf(combo.getItemAt(i)).equals(text)) {
				if (found >= 0) {
					throw new IllegalStateException("the box " + label + " has two items " + text);
				}
				found = i;
			}
		}
		if (found < 0) {
			throw new IllegalArgumentException("the box " + label + " has no item " + text);
		}
		if (combo.getSelectedIndex() == found) {
			throw new IllegalArgumentException("the box " + label + " shows " + text + " already");
		}
		combo.setSelectedIndex(found);
	}

	/** The goal box's text of the goal @p id (GeneralOptimizationDialog.GOAL_MAXIMIZE, GOAL_MINIMIZE, GOAL_SEEK). */
	private static String goalText(String id) {
		return (String) Reflection.get(GeneralOptimizationDialog.class, null, "GOAL_" + id.toUpperCase(java.util.Locale.ROOT));
	}

	private static void goal(GeneralOptimizationDialog dialog, String id) {
		if (!GOALS.contains(id)) {
			throw new IllegalArgumentException("the goals are " + GOALS + ", not " + id);
		}
		chooseItem(field(dialog, "optimizationGoalCombo", JComboBox.class), goalText(id), "Optimization goal:");
	}

	/** The id of the goal box's item. */
	private static String goalId(GeneralOptimizationDialog dialog) {
		Object item = field(dialog, "optimizationGoalCombo", JComboBox.class).getSelectedItem();
		for (String id : GOALS) {
			if (goalText(id).equals(item)) {
				return id;
			}
		}
		throw new IllegalStateException("an unknown goal " + item);
	}

	/**
	 * A spinner of a DoubleModel typed: {"text", "unit"}: the unit chosen in its unit selector, the text committed
	 * through its model (ExpressionParser, in the unit), changing its value within its bounds.
	 */
	private static void typeNumber(JSpinner spinner, JsonObject edit, String what) {
		Questions.members(edit, Set.of("text", "unit"), Set.of("text", "unit"));
		if (!spinner.isShowing() || !spinner.isEnabled()) {
			throw new IllegalStateException(what + " is not shown or disabled");
		}
		DoubleModel model = Questions.spinnerModel(spinner);
		SimulationQuestions.chooseUnit(spinner, model, Questions.string(edit, "unit"));
		String text = Questions.string(edit, "text");
		double typed = SimulationQuestions.parse(model.getCurrentUnit(), text);
		double min = (Double) Reflection.get(DoubleModel.class, model, "minValue");
		double max = (Double) Reflection.get(DoubleModel.class, model, "maxValue");
		if (typed == model.getValue()) {
			throw new IllegalArgumentException(what + " shows that value already");
		}
		if (!(typed >= min && typed <= max)) {
			throw new IllegalArgumentException(what + " takes " + min + " to " + max + " (SI), not " + typed);
		}
		spinner.getModel().setValue(text);
		if (model.getValue() != typed) {
			throw new IllegalStateException(what + " took " + model.getValue() + ", not " + typed);
		}
	}

	/** See setup(): "minimumStability" or "maximumStability", the box or the spinner. */
	private static void stability(GeneralOptimizationDialog dialog, String key, JsonObject edit) {
		String prefix = key.equals("minimumStability") ? "minimumStability" : "maximumStability";
		if (edit.has("checked")) {
			Questions.members(edit, Set.of("checked"), Set.of("checked"));
			JCheckBox box = field(dialog, prefix + "Selected", JCheckBox.class);
			boolean wanted = edit.get("checked").getAsBoolean();
			if (box.isSelected() == wanted) {
				throw new IllegalArgumentException("the box of the " + prefix + " is " + (wanted ? "" : "not ")
						+ "ticked already");
			}
			if (!box.isShowing() || !box.isEnabled()) {
				throw new IllegalStateException("the box of the " + prefix + " is not shown or disabled");
			}
			box.doClick(0);
			return;
		}
		typeNumber(field(dialog, prefix + "Spinner", JSpinner.class), edit, "the " + prefix);
	}

	// ------------------------------------------------------------------ the run, Apply

	/**
	 * Start optimization (the toggle's action: GeneralOptimizationDialog.startOptimization()) and the run to its end:
	 * the event queue pumped until the worker's done() has run and the Start button is enabled again (see the class
	 * comment). A modal dialog that opens meanwhile (the message of a failed run) fails the step (@p questions'
	 * machinery).
	 */
	static void start(DesignQuestions questions, GeneralOptimizationDialog dialog) {
		JToggleButton start = field(dialog, "startButton", JToggleButton.class);
		if (!start.isShowing() || !start.isEnabled() || start.isSelected()) {
			throw new IllegalStateException("Start optimization is not shown, disabled or a run is going on");
		}
		if (chosen(dialog).isEmpty()) {
			throw new IllegalStateException("no parameter is chosen: Start would show its message");
		}
		requireIndependentModifiers(selectedSimulation(dialog), chosen(dialog));
		questions.operation(() -> {
			start.doClick(0);
			if (Reflection.get(GeneralOptimizationDialog.class, dialog, "worker") == null) {
				throw new IllegalStateException("Start started no run");
			}
			waitForTheEnd(start);
		}, List.of());
		if ((Boolean) Reflection.get(GeneralOptimizationDialog.class, dialog, "running")
				|| Reflection.get(GeneralOptimizationDialog.class, dialog, "worker") != null) {
			throw new IllegalStateException("the run is still going on");
		}
	}

	/**
	 * OpenRocket bug 163: the dialog writes each step's point into the simulation its evaluations copy while they copy
	 * it (GeneralOptimizationDialog.java:770-805), so that an evaluation can start from a design a step has changed,
	 * where QtRocket's evaluations start from the design as it was at Start. Both give the same path only when the
	 * modifiers are never clamped and change no other value: a point written over another one gives the design the
	 * point alone gives. The tool checks this on copies of @p simulation's rocket (never the dialog's own objects):
	 * for the corner points of the unit cube (every scaled value 0, every one 1) written first and each of the corners,
	 * the middle and the current values written over them, the design's tree lines must be those of the second point
	 * written alone; else the step is refused.
	 */
	private static void requireIndependentModifiers(Simulation simulation, List<SimulationModifier> modifiers) {
		int n = modifiers.size();
		double[] zeros = new double[n];
		double[] ones = new double[n];
		double[] middle = new double[n];
		double[] current = new double[n];
		try {
			for (int i = 0; i < n; i++) {
				ones[i] = 1.0;
				middle[i] = 0.5;
				current[i] = modifiers.get(i).getCurrentScaledValue(simulation);
			}
			for (double[] first : List.of(zeros, ones)) {
				for (double[] second : List.of(zeros, ones, middle, current)) {
					Simulation over = probeCopy(simulation);
					write(over, modifiers, first);
					write(over, modifiers, second);
					Simulation alone = probeCopy(simulation);
					write(alone, modifiers, second);
					if (!RocketState.treeLines(over.getRocket()).equals(RocketState.treeLines(alone.getRocket()))) {
						throw new IllegalStateException("bug 163: a chosen modifier is clamped or changes another value"
								+ " (a point written over another one does not give the design the point alone gives):"
								+ " choose others");
					}
				}
			}
		} catch (OptimizationException e) {
			throw new IllegalStateException("a chosen modifier could not be read or written", e);
		}
	}

	/** A copy of @p simulation's rocket in a simulation of no document (no listener of the design hears it). */
	private static Simulation probeCopy(Simulation simulation) {
		return new Simulation(simulation.getRocket().copyWithOriginalID());
	}

	private static void write(Simulation simulation, List<SimulationModifier> modifiers, double[] point)
			throws OptimizationException {
		for (int i = 0; i < point.length; i++) {
			modifiers.get(i).modify(simulation, point[i]);
		}
	}

	/**
	 * Pumps the event queue (a secondary loop) until @p start, which the worker's done() disables, is enabled again by
	 * its timer: everything the run published to the event dispatch thread has then been handled.
	 */
	private static void waitForTheEnd(JToggleButton start) {
		EventQueue queue = Toolkit.getDefaultToolkit().getSystemEventQueue();
		SecondaryLoop loop = queue.createSecondaryLoop();
		boolean[] disabled = { false };
		PropertyChangeListener listener = e -> {
			if (Boolean.FALSE.equals(e.getNewValue())) {
				disabled[0] = true;
			} else if (disabled[0] && Boolean.TRUE.equals(e.getNewValue())) {
				loop.exit();
			}
		};
		start.addPropertyChangeListener("enabled", listener);
		try {
			if (!loop.enter()) {
				throw new IllegalStateException("the event queue could not be pumped while the run goes on");
			}
		} finally {
			start.removePropertyChangeListener("enabled", listener);
		}
	}

	/**
	 * Apply optimization (GeneralOptimizationDialog.applyDesign(): the working copy's rocket of the selected simulation
	 * copied into the design, under the undo position "Apply optimization"). Its copy gives the design's motor mounts new
	 * default ignitions (OpenRocket bug 6): Session gives them back their defaults after the step (DefaultIgnitions),
	 * as QtRocket's copies keep them, and the record lists the fix.
	 */
	static void apply(GeneralOptimizationDialog dialog) {
		JButton apply = DesignQuestions.button(dialog, trans.get("GeneralOptimizationDialog.btn.apply"));
		if (!apply.isShowing() || !apply.isEnabled()) {
			throw new IllegalStateException("Apply optimization is not shown or disabled");
		}
		apply.doClick(0);
	}

	// ------------------------------------------------------------------ the record

	/**
	 * What the dialog shows (the record's "optimizationDialog" while it is open):
	 * <ul>
	 * <li>"title";</li>
	 * <li>"modifiers": the table's rows, each {"parameter": its Parameter cell ("Nose Cone: Length"), "current",
	 * "min", "max": the table model's values in the row's unit (Current: the modifier's value in the selected
	 * simulation of the working copy) as Java 17's Double.toString writes them, "unit": the row's unit};</li>
	 * <li>"simulation", "parameter": the boxes' items; "goal": "maximize", "minimize" or "seek"; "seek" (while its
	 * spinner shows): {"value": SI, "unit"};</li>
	 * <li>"minimumStability", "maximumStability": {"checked", "value": SI (m), "unit"};</li>
	 * <li>"bestValue", "stepCount", "stepSize": the labels' texts (not the count of evaluations: see the class
	 * comment);</li>
	 * <li>"start": {"text", "selected"}; "plotPath", "savePath": their buttons enabled.</li>
	 * </ul>
	 */
	static JsonObject state(JDialog d) {
		GeneralOptimizationDialog dialog = (GeneralOptimizationDialog) d;
		JsonObject state = new JsonObject();
		state.addProperty("title", dialog.getTitle());
		JsonArray modifiers = new JsonArray();
		JTable table = field(dialog, "selectedModifierTable", JTable.class);
		TableModel model = table.getModel();
		List<SimulationModifier> chosen = chosen(dialog);
		for (int r = 0; r < model.getRowCount(); r++) {
			JsonObject row = new JsonObject();
			row.addProperty("parameter", String.valueOf(model.getValueAt(r, 0)));
			row.addProperty("current", Double.toString((Double) model.getValueAt(r, 1)));
			row.addProperty("min", Double.toString((Double) model.getValueAt(r, 2)));
			row.addProperty("max", Double.toString((Double) model.getValueAt(r, 3)));
			row.addProperty("unit", chosen.get(r).getUnitGroup().getDefaultUnit().getUnit());
			modifiers.add(row);
		}
		state.add("modifiers", modifiers);
		state.addProperty("simulation", String.valueOf(field(dialog, "simulationSelectionCombo", JComboBox.class)
				.getSelectedItem()));
		state.addProperty("parameter", String.valueOf(field(dialog, "optimizationParameterCombo", JComboBox.class)
				.getSelectedItem()));
		state.addProperty("goal", goalId(dialog));
		if (field(dialog, "optimizationGoalSpinner", JSpinner.class).isVisible()) {
			DoubleModel seek = field(dialog, "optimizationSeekValue", DoubleModel.class);
			JsonObject s = new JsonObject();
			s.addProperty("value", Double.toString(seek.getValue()));
			s.addProperty("unit", seek.getCurrentUnit().getUnit());
			state.add("seek", s);
		}
		for (String prefix : List.of("minimumStability", "maximumStability")) {
			DoubleModel value = field(dialog, prefix, DoubleModel.class);
			JsonObject s = new JsonObject();
			s.addProperty("checked", field(dialog, prefix + "Selected", JCheckBox.class).isSelected());
			s.addProperty("value", Double.toString(value.getValue()));
			s.addProperty("unit", value.getCurrentUnit().getUnit());
			state.add(prefix, s);
		}
		state.addProperty("bestValue", field(dialog, "bestValueLabel", JLabel.class).getText());
		state.addProperty("stepCount", field(dialog, "stepCountLabel", JLabel.class).getText());
		state.addProperty("stepSize", field(dialog, "stepSizeLabel", JLabel.class).getText());
		JToggleButton start = field(dialog, "startButton", JToggleButton.class);
		JsonObject s = new JsonObject();
		s.addProperty("text", start.getText());
		s.addProperty("selected", start.isSelected());
		state.add("start", s);
		state.addProperty("plotPath", field(dialog, "plotButton", JButton.class).isEnabled());
		state.addProperty("savePath", field(dialog, "saveButton", JButton.class).isEnabled());
		return state;
	}
}
