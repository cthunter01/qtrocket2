package info.qtrocket.guireference;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.awt.event.FocusEvent;
import java.awt.event.FocusListener;
import java.awt.event.KeyEvent;
import java.awt.event.KeyListener;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Collections;
import java.util.EnumSet;
import java.util.List;
import java.util.Set;

import javax.swing.Icon;
import javax.swing.ImageIcon;
import javax.swing.JButton;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JMenu;
import javax.swing.JMenuItem;
import javax.swing.JPanel;
import javax.swing.JPopupMenu;
import javax.swing.JSpinner;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.SpinnerModel;
import javax.swing.table.TableModel;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonNull;
import com.google.gson.JsonObject;
import com.google.gson.JsonPrimitive;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.simulation.customexpression.Functions;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Config;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.adaptors.IntegerModel;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.customexpression.CustomExpressionDialog;
import info.openrocket.swing.gui.customexpression.CustomExpressionPanel;
import info.openrocket.swing.gui.customexpression.ExpressionBuilderDialog;
import info.openrocket.swing.gui.customexpression.OperatorSelector;
import info.openrocket.swing.gui.customexpression.VariableSelector;
import info.openrocket.swing.gui.dialogs.optimization.GeneralOptimizationDialog;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.simulation.SimulationConfigDialog;
import info.openrocket.swing.gui.util.Icons;

/**
 * The analysis tools of a version 6 scenario (Milestone 7, plan section 14.6 "Interop", the user's U-M7-7): OpenRocket's
 * real dialogs of the Tools menu and of the simulation settings dialog's extensions, on the virtual display of version 2,
 * driven as a user drives them and answered from inside their modal loops as versions 3 to 5 answer theirs
 * ({@link DesignQuestions}' machinery for the Tools menu's dialogs, {@link SimulationQuestions}' inside the settings
 * dialog's answers). See README.md, "Version 6: the analysis tools".
 * <ul>
 * <li>Tools &gt; Custom expressions (BasicFrame.java:854: {@code new CustomExpressionDialog(document, frame)}, modeless)
 * stays open across the steps done in it: New expression and a row's Edit (the Expression Builder, DOCUMENT_MODAL, with
 * its Operator Selector and Variable Selector), a row's Delete, Up and Down, and Close. The dialog's owner is the design
 * view's frame, as the tool allocates the BasicFrame without its window.</li>
 * <li>The settings dialog's edits of the simulation extensions (SimulationOptionsPanel.java:443-471, :568-652,
 * :734-832): an item of the "Add extension" menu (an extension's own item or one of "Copy extension"), a row's
 * Configure and Delete, each configurator (AbstractSwingSimulationExtensionConfigurator: an APPLICATION_MODAL dialog
 * closed with its Close button) answered.</li>
 * <li>The Monte Carlo settings (MonteCarloSetup): the Flight simulations tab's Monte Carlo action on the selected
 * simulation, its setup dialog (LandingDispersionDialog, APPLICATION_MODAL) answered and closed without a run.</li>
 * <li>The component analysis' conditions (ComponentAnalysisConditions): Tools &gt; Component analysis, the General
 * tab's conditions typed with Worst off, and the dialog closed, in one step; the design view keeps the conditions.</li>
 * <li>Tools &gt; Rocket optimization (RocketOptimization): OpenRocket's modeless GeneralOptimizationDialog, open across
 * its steps (the settings, Start and the run to its end, Apply optimization, Close), a stability optimization only.</li>
 * </ul>
 * <p>
 * QtRocket's fixes of OpenRocket's bugs the steps meet (README.md, "QtRocket's fixes of OpenRocket's bugs (version
 * 6)"): bug 151 (a change of the custom expressions marks the design modified: the tool marks OpenRocket's document
 * unsaved after each step of the custom expressions dialog that changed the list, Java's dialog tells nobody) and bug
 * 136 (a change of a simulation's extensions is a change of the simulation: the tool calls Simulation.fireChangeEvent()
 * after each extension edit that changed the list, as QtRocket's notifyExtensionsChanged() tells the simulation's
 * listeners; Java's panel tells nobody) are made in OpenRocket's run and listed in the step's "toolFixes"; bug 148 (an
 * insertion of a selector followed by OK is lost) and the checks of bugs 144 to 147 and 153 are refused (the expression
 * would not be QtRocket's), and so are an undo or a redo after an edit of the extensions (bug 137: Session), the
 * settings dialog's Cancel after one (QtRocket's Cancel undoes it, OpenRocket's keeps it) and a multi-simulation OK
 * that replaces another simulation's extensions (SimulationQuestions). File &gt; Open's fix of bug 126 is Session's,
 * and so is Apply optimization's of bug 6 (the motor mounts' default ignitions kept: DefaultIgnitions).
 * <p>
 * The records' members of version 6 (README.md, "state.json", version 6): "customExpressions" (the document's, as the
 * saver writes them), "simulationExtensions" (each simulation's extensions, their ids and configurations as the saver
 * writes them), "landingDispersionSettings" (each simulation's Monte Carlo settings as the saver writes them),
 * "cpConditions" and "figureRotation" (what the component analysis leaves on the design view) in every record, and
 * "customExpressionsDialog" (its rows) or "optimizationDialog" (what it shows) while that dialog is open.
 * <p>
 * A kind of Scenario.Kind from CUSTOM_EXPRESSIONS on is an analysis kind (Scenario.ANALYSIS_KINDS) that {@link #run}
 * dispatches; a modeless dialog of the Tools menu that stays open across steps is a {@link ToolDialog}, whose steps
 * are the only ones while it is open and whose record member {@link #record} adds; {@link #check} checks each step's
 * record.
 * <p>
 * Every method runs on the event dispatch thread.
 */
final class AnalysisTools {

	private static final Translator trans = Application.getTranslator();

	/** The window name of the custom expressions dialog (the record's "open"). */
	static final String CUSTOM_EXPRESSIONS_WINDOW = "CustomExpressionDialog";

	/** The steps done in the open custom expressions dialog. */
	private static final Set<Scenario.Kind> CUSTOM_EXPRESSION_STEPS = EnumSet.of(Scenario.Kind.NEW_EXPRESSION,
			Scenario.Kind.EDIT_EXPRESSION, Scenario.Kind.DELETE_EXPRESSION, Scenario.Kind.MOVE_EXPRESSION,
			Scenario.Kind.CLOSE);

	/** The steps done in the open Rocket optimization dialog. */
	private static final Set<Scenario.Kind> OPTIMIZATION_STEPS = EnumSet.of(Scenario.Kind.OPTIMIZATION_SETUP,
			Scenario.Kind.START_OPTIMIZATION, Scenario.Kind.APPLY_OPTIMIZATION, Scenario.Kind.CLOSE);

	/** The steps that need an open dialog of the Tools menu (each one's own steps: {@link ToolDialog#steps()}). */
	private static final Set<Scenario.Kind> IN_DIALOG_STEPS;

	static {
		EnumSet<Scenario.Kind> steps = EnumSet.copyOf(CUSTOM_EXPRESSION_STEPS);
		steps.addAll(OPTIMIZATION_STEPS);
		IN_DIALOG_STEPS = Collections.unmodifiableSet(steps);
	}

	/** The member of a settings dialog's edit that is an edit of the simulation extensions (isExtensionEdit()). */
	private static final Set<String> EXTENSION_EDITS = Set.of("extensionMenu", "configureExtension", "deleteExtension");

	/**
	 * The field name of a configurator's text field: the Roll Control's fin set name (RollControlConfigurator.java:46,
	 * the local variable finSetName; QtRocket's object name), its configurators' only text field.
	 */
	private static final String FIN_SET_NAME = "finSetName";

	/**
	 * An open modeless dialog of the Tools menu: the record's window name, the dialog, the steps done in it (the others
	 * are refused while it is open) and the text of its button that the step close clicks.
	 */
	private record ToolDialog(String window, JDialog dialog, Set<Scenario.Kind> steps, String closeText) {
	}

	private final OpenRocketDocument document;
	/** The owner of the Tools menu's dialogs: the design view's frame (the window's). */
	private final Window owner;
	/** The design view, whose conditions of the CP the component analysis sets. */
	private final RocketPanel rocketPanel;
	/** The Flight simulations tab, whose Monte Carlo action a step performs. */
	private final SimulationsTab simulationsTab;
	/** The machinery that answers the Tools menu's modal dialogs (the Expression Builder, the selectors). */
	private final DesignQuestions questions;
	private ToolDialog open = null;
	/** Whether a step of the run edited a simulation's extensions (bug 137: no undo or redo after one). */
	private boolean extensionsEdited = false;
	/** The custom expressions when the step began (bug 151's fix). */
	private JsonArray expressionsAtStepStart = new JsonArray();

	/**
	 * The analysis tools of the window of @p document, whose Tools menu's dialogs are owned by @p designTab's frame and
	 * whose Monte Carlo action is @p simulationsTab's; the files an answer names are relative to @p repository, a save
	 * chooser's below @p exportDirectory (DesignQuestions). The component analysis dialog a run before left (its static
	 * singleton and retained settings) is forgotten.
	 */
	AnalysisTools(OpenRocketDocument document, DesignTab designTab, SimulationsTab simulationsTab, Path repository,
			Path exportDirectory) {
		this.document = document;
		this.owner = designTab.window();
		this.rocketPanel = designTab.rocketPanel();
		this.simulationsTab = simulationsTab;
		this.questions = new DesignQuestions(document, repository, exportDirectory);
		ComponentAnalysisConditions.reset();
	}

	/** Closes the open dialog of the Tools menu (the window closes) and the component analysis dialog. */
	void dispose() {
		if (open != null) {
			open.dialog().dispose();
			open = null;
		}
		ComponentAnalysisConditions.reset();
	}

	/** Before a step. */
	void beginStep() {
		questions.clear();
		expressionsAtStepStart = customExpressions(document);
	}

	/** The questions the last step asked, each as it opened (with what its answer left, "answered"). */
	List<JsonObject> askedQuestions() {
		return questions.asked();
	}

	/** Where the last step's record shows one of QtRocket's fixes the tool made in OpenRocket's run. */
	List<JsonObject> toolFixes() {
		return questions.toolFixes();
	}

	/**
	 * Whether a step of the run edited a simulation's extensions: an undo or a redo after one is refused (OpenRocket bug
	 * 137: its undo shares the extension objects with the history, Simulation.loadFrom(), where QtRocket's clones them).
	 */
	boolean extensionsEdited() {
		return extensionsEdited;
	}

	/** The window name of the open dialog of the Tools menu (the record's "open"), null when none is open. */
	String openWindow() {
		return open == null ? null : open.window();
	}

	// ------------------------------------------------------------------ the steps

	/** A step of the analysis tools (Scenario.ANALYSIS_KINDS). */
	void run(Scenario.Step step) {
		Scenario.Kind kind = step.kind();
		if (open != null && !open.steps().contains(kind)) {
			throw new IllegalStateException("the step " + kind.name + " is no step of the open dialog " + open.window()
					+ " (" + open.steps() + ")");
		}
		if (open == null && IN_DIALOG_STEPS.contains(kind)) {
			throw new IllegalStateException("the step " + kind.name + " needs an open dialog of the Tools menu");
		}
		switch (kind) {
			case CUSTOM_EXPRESSIONS -> openCustomExpressions();
			case NEW_EXPRESSION -> newExpression(step.answer());
			case EDIT_EXPRESSION -> editExpression(step.row(), step.answer());
			case DELETE_EXPRESSION -> rowClick(step.row(), Icons.EDIT_DELETE, "Delete");
			case MOVE_EXPRESSION -> rowClick(step.row(), "up".equals(step.direction()) ? Icons.UP : Icons.DOWN,
					"up".equals(step.direction()) ? "Up" : "Down");
			case CLOSE -> close();
			case LANDING_DISPERSION -> landingDispersion(step.answer());
			case COMPONENT_ANALYSIS -> questions.asked().add(ComponentAnalysisConditions.run(document, rocketPanel,
					step.answer()));
			case ROCKET_OPTIMIZATION -> open = new ToolDialog(RocketOptimization.WINDOW, RocketOptimization.open(document,
					owner), OPTIMIZATION_STEPS, RocketOptimization.closeText());
			case OPTIMIZATION_SETUP -> RocketOptimization.setup(optimizationDialog(), step.edits());
			case START_OPTIMIZATION -> RocketOptimization.start(questions, optimizationDialog());
			case APPLY_OPTIMIZATION -> RocketOptimization.apply(optimizationDialog());
			default -> throw new IllegalStateException("no step of the analysis tools: " + kind.name);
		}
		if (CUSTOM_EXPRESSION_STEPS.contains(kind)) {
			fixUnsavedExpressions();
		}
	}

	/**
	 * Tools &gt; Custom expressions (BasicFrame.java:850-856): OpenRocket's modeless custom expressions dialog of the
	 * document, shown over the design view's frame.
	 */
	private void openCustomExpressions() {
		CustomExpressionDialog dialog = new CustomExpressionDialog(document, owner);
		dialog.setVisible(true);
		SimulationQuestions.flushQueue();
		if (!dialog.isVisible()) {
			throw new IllegalStateException("the custom expressions dialog did not open");
		}
		open = new ToolDialog(CUSTOM_EXPRESSIONS_WINDOW, dialog, CUSTOM_EXPRESSION_STEPS, trans.get("dlg.but.close"));
	}

	/**
	 * The Close button of the open dialog (its ToolDialog's closeText; CustomExpressionPanel.java:118-127: the dialog
	 * disposed).
	 */
	private void close() {
		JDialog dialog = open.dialog();
		JButton button = DesignQuestions.button(dialog, open.closeText());
		questions.operation(() -> questions.clickWith(button, List.of()), List.of());
		if (dialog.isVisible()) {
			throw new IllegalStateException("Close left the dialog " + open.window() + " open");
		}
		open = null;
	}

	/** The open Rocket optimization dialog (the step's kind is one of its steps). */
	private GeneralOptimizationDialog optimizationDialog() {
		return (GeneralOptimizationDialog) open.dialog();
	}

	/**
	 * The Flight simulations tab's Monte Carlo action on its selected simulation (SimulationPanel.landingDispersion():
	 * exactly one row selected, landingDispersionAction enabled), its setup dialog answered with @p answer
	 * (MonteCarloSetup) and closed without a run.
	 */
	private void landingDispersion(JsonObject answer) {
		Simulation simulation = simulationsTab.selectedSimulation();
		questions.operation(() -> simulationsTab.performAction("landingDispersionAction"), List.of(
				new DesignQuestions.Pending("the answer to the Monte Carlo dialog", d -> MonteCarloSetup.answer(questions,
						d, simulation, answer))));
	}

	/**
	 * QtRocket's fix of OpenRocket bug 151: a change of the custom expressions marks the design modified
	 * (OpenRocketDocument::setCustomExpressions() draws a new modification id), where OpenRocket's dialog changes the
	 * list getCustomExpressions() hands out and tells nobody (CustomExpressionPanel.java:108-109, :151-167,
	 * ExpressionBuilderDialog.java:83-144). After a step of the custom expressions dialog whose list differs from the
	 * one the step began with, a saved document is marked unsaved (setSaved(false): isSaved() false until the next
	 * save, as QtRocket's) and the step's record lists the fix.
	 */
	private void fixUnsavedExpressions() {
		if (customExpressions(document).equals(expressionsAtStepStart) || !document.isSaved()) {
			return;
		}
		document.setSaved(false);
		questions.addToolFix(151, "the design marked modified: the step changed the custom expressions (OpenRocket's"
				+ " dialog changes the document's list and tells nobody)");
	}

	// ------------------------------------------------------------------ the custom expressions dialog

	/** The custom expressions dialog's panel (CustomExpressionDialog.java:27-28). */
	private CustomExpressionPanel customExpressionPanel() {
		List<CustomExpressionPanel> panels = Questions.of(open.dialog(), CustomExpressionPanel.class);
		if (panels.size() != 1) {
			throw new IllegalStateException("the custom expressions dialog has " + panels.size() + " panels");
		}
		return panels.get(0);
	}

	/**
	 * The rows of the custom expressions dialog (CustomExpressionPanel.updateExpressions(): a SingleExpression panel per
	 * expression, in the document's order), each its 13 components in the order the row adds them
	 * (CustomExpressionPanel.java:254-266).
	 */
	private List<Container> expressionRows() {
		JPanel rows = (JPanel) Reflection.get(CustomExpressionPanel.class, customExpressionPanel(),
				"expressionSelectorPanel");
		List<Container> out = new ArrayList<>();
		for (Component c : rows.getComponents()) {
			Container row = (Container) c;
			if (!row.getClass().getSimpleName().equals("SingleExpression") || row.getComponentCount() != 13) {
				throw new IllegalStateException("not a row of the custom expressions dialog: " + row.getClass());
			}
			out.add(row);
		}
		return out;
	}

	/** The row @p row of the custom expressions dialog. */
	private Container expressionRow(Integer row) {
		List<Container> rows = expressionRows();
		if (row == null || row < 0 || row >= rows.size()) {
			throw new IllegalArgumentException("the custom expressions dialog has no row " + row + " (" + rows.size()
					+ " rows)");
		}
		return rows.get(row);
	}

	/** The button of @p row whose icon is @p icon (Up, Down, Edit, Delete; SingleExpression's). */
	private static JButton rowButton(Container row, Icon icon, String name) {
		for (Component c : row.getComponents()) {
			if (c instanceof JButton b && b.getIcon() == icon) {
				return b;
			}
		}
		throw new IllegalStateException("the row has no button " + name);
	}

	/**
	 * A click on the button of the row @p row whose icon is @p icon: Delete (CustomExpressionPanel.java:224-235, the
	 * expression removed) or Up and Down (:194-219, the expression swapped with the one before or after it; hidden on
	 * the first and the last row).
	 */
	private void rowClick(Integer row, Icon icon, String name) {
		JButton button = rowButton(expressionRow(row), icon, name);
		if (!button.isVisible()) {
			throw new IllegalStateException("the button " + name + " of the row " + row + " is hidden");
		}
		questions.operation(() -> questions.clickWith(button, List.of()), List.of());
	}

	/** New expression (CustomExpressionPanel.java:74-85): the Expression Builder of a new expression answered. */
	private void newExpression(JsonObject answer) {
		JButton button = DesignQuestions.button(open.dialog(), trans.get("customExpressionPanel.but.NewExpression"));
		questions.operation(() -> questions.clickWith(button, List.of(new DesignQuestions.Pending(
				"the answer to the Expression Builder", d -> builder(d, answer, null, null)))), List.of());
	}

	/**
	 * Edit of the row @p row (CustomExpressionPanel.java:182-192): the Expression Builder of the row's expression (the
	 * document's own object, which Java's builder edits in place) answered.
	 */
	private void editExpression(Integer row, JsonObject answer) {
		JButton button = rowButton(expressionRow(row), Icons.EDIT_EDIT, "Edit");
		CustomExpression edited = document.getCustomExpressions().get(row);
		String name = edited.getName();
		String symbol = edited.getSymbol();
		questions.operation(() -> questions.clickWith(button, List.of(new DesignQuestions.Pending(
				"the answer to the Expression Builder", d -> builder(d, answer, name, symbol)))), List.of());
	}

	/**
	 * The Expression Builder (ExpressionBuilderDialog): {"name", "symbol", "unit": the texts typed over the fields and
	 * committed as the dialog commits them (the field's focus loss: its FocusListener, ExpressionBuilderDialog.java:83-
	 * 144), "expression": [{"text": the field's whole text replaced by the typed one} | {"type": text typed at the
	 * caret} | {"operator": the operator's text, Insert Operator, the Operator Selector's row of that operator selected
	 * and Insert} | {"variable": the symbol, Insert Variable, the Variable Selector's row of that symbol and Insert}, ...],
	 * "button": "ok" | "cancel"}, every member but "button" optional, applied in this order. A typed character is
	 * committed as the dialog commits the expression field, at its key release (its KeyListener). @p editedName and
	 * @p editedSymbol are the edited expression's name and symbol (null for a new expression), for the refusals at OK.
	 */
	private void builder(JDialog d, JsonObject answer, String editedName, String editedSymbol) {
		if (!(d instanceof ExpressionBuilderDialog builder)) {
			throw new IllegalStateException("not the Expression Builder: " + d.getTitle());
		}
		Questions.members(answer, Set.of("button"), Set.of("name", "symbol", "unit", "expression", "button"));
		JsonObject question = DesignQuestions.question("expressionBuilder", builder.getTitle(), builderState(builder));
		questions.asked().add(question);
		List<JTextField> fields = builderFields(builder);
		String[] members = { "name", "symbol", "unit" };
		for (int i = 0; i < members.length; i++) {
			if (answer.has(members[i])) {
				String text = Questions.string(answer, members[i]);
				if (text.equals(fields.get(i).getText())) {
					throw new IllegalArgumentException("the " + members[i] + " field shows '" + text + "' already");
				}
				fields.get(i).selectAll();
				typeText(fields.get(i), text, false);
				commitByFocusLoss(fields.get(i));
				SimulationQuestions.flushQueue();
			}
		}
		if (answer.has("expression")) {
			JsonArray edits = answer.getAsJsonArray("expression");
			for (int i = 0; i < edits.size(); i++) {
				try {
					expressionEdit(builder, fields.get(3), edits.get(i).getAsJsonObject());
				} catch (RuntimeException e) {
					throw new IllegalStateException("edit " + i + " of the expression failed: " + edits.get(i), e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", builderState(builder));
		switch (Questions.string(answer, "button")) {
			case "ok" -> {
				// A disabled OK first (the checks refuse the expression), then what QtRocket's builder would take
				// otherwise.
				if (!((JButton) Reflection.get(ExpressionBuilderDialog.class, builder, "okButton")).isEnabled()) {
					throw new IllegalStateException("the button OK is disabled: a LED is red " + builderState(builder));
				}
				requireQtRocketsExpression(builder, fields, editedName, editedSymbol);
				Questions.click(builder, trans.get("dlg.but.ok"));
			}
			case "cancel" -> Questions.click(builder, trans.get("dlg.but.cancel"));
			default -> throw new IllegalArgumentException("the Expression Builder's buttons are ok and cancel");
		}
	}

	/** The builder's text fields, in the order of its rows: the name, the symbol, the unit and the expression. */
	private static List<JTextField> builderFields(ExpressionBuilderDialog builder) {
		List<JTextField> fields = Questions.of(builder, JTextField.class);
		if (fields.size() != 4) {
			throw new IllegalStateException("the Expression Builder has " + fields.size() + " text fields, not 4");
		}
		return fields;
	}

	/**
	 * One edit of the expression field: {"text": ...} (all its text selected and the text typed over it), {"type":
	 * ...} (typed at the caret), {"operator": ...} or {"variable": ...} (Insert Operator or Insert Variable, the
	 * selector answered: OperatorSelector.java:157-163 and VariableSelector.java:142-147 paste the row's text into the
	 * expression at its caret, ExpressionBuilderDialog.pasteIntoExpression()).
	 */
	private void expressionEdit(ExpressionBuilderDialog builder, JTextField field, JsonObject edit) {
		if (edit.size() != 1) {
			throw new IllegalArgumentException("an edit of the expression has exactly one of text, type, operator and"
					+ " variable");
		}
		if (edit.has("text")) {
			String text = Questions.string(edit, "text");
			if (text.equals(field.getText())) {
				throw new IllegalArgumentException("the expression field shows '" + text + "' already");
			}
			field.selectAll();
			typeText(field, text, true);
		} else if (edit.has("type")) {
			String text = Questions.string(edit, "type");
			if (text.isEmpty()) {
				throw new IllegalArgumentException("nothing to type");
			}
			typeText(field, text, true);
		} else if (edit.has("operator")) {
			String operator = Questions.string(edit, "operator");
			JButton insert = DesignQuestions.button(builder, trans.get("ExpressionBuilderDialog.InsertOperator"));
			questions.clickWith(insert, List.of(new DesignQuestions.Pending("the answer to the Operator Selector",
					d -> selector(d, "operatorSelector", operator))));
		} else if (edit.has("variable")) {
			String variable = Questions.string(edit, "variable");
			JButton insert = DesignQuestions.button(builder, trans.get("ExpressionBuilderDialog.InsertVariable"));
			questions.clickWith(insert, List.of(new DesignQuestions.Pending("the answer to the Variable Selector",
					d -> selector(d, "variableSelector", variable))));
		} else {
			throw new IllegalArgumentException("an edit of the expression the tool does not know: " + edit);
		}
	}

	/**
	 * Types @p text into @p field at its caret, one character after the other (replaceSelection, a document event
	 * each, as a user types); with @p keyReleased each character's key release goes to the field's own key listener,
	 * which commits the expression field (ExpressionBuilderDialog.java:101-113: the field's text set into the
	 * expression and the LEDs updated). A key release carries no time (when 0): nothing of the dialog reads it.
	 */
	private static void typeText(JTextField field, String text, boolean keyReleased) {
		for (char c : text.toCharArray()) {
			field.replaceSelection(String.valueOf(c));
			if (keyReleased) {
				KeyEvent release = new KeyEvent(field, KeyEvent.KEY_RELEASED, 0L, 0, KeyEvent.VK_UNDEFINED, c);
				for (KeyListener listener : field.getKeyListeners()) {
					if (isOpenRockets(listener)) {
						listener.keyReleased(release);
					}
				}
			}
		}
	}

	/**
	 * Commits @p field as its focus loss does (the focus moved on, as Tab or Enter moves it): the FocusListeners of
	 * OpenRocket's own code get focusLost (Swing's own listeners of the caret and the look and feel are left alone).
	 * The virtual display's focus is not relied on: a dialog of a display without a window manager may not get it.
	 */
	private static void commitByFocusLoss(JTextField field) {
		FocusEvent lost = new FocusEvent(field, FocusEvent.FOCUS_LOST);
		int committed = 0;
		for (FocusListener listener : field.getFocusListeners()) {
			if (isOpenRockets(listener)) {
				listener.focusLost(lost);
				committed++;
			}
		}
		if (committed == 0) {
			throw new IllegalStateException("the field has no focus listener of OpenRocket's that commits it");
		}
	}

	/** Whether @p listener is OpenRocket's own (its class in OpenRocket's packages: a dialog's anonymous listener). */
	private static boolean isOpenRockets(Object listener) {
		return listener.getClass().getName().startsWith("info.openrocket.");
	}

	/**
	 * What the Expression Builder shows: "fields" (the texts of the name, symbol, unit and expression fields), "leds"
	 * (the three LEDs by their icons' descriptions, "OK" or "Bad": ExpressionBuilderDialog.java:42-43) and "ok" (the OK
	 * button enabled).
	 */
	private static JsonObject builderState(ExpressionBuilderDialog builder) {
		JsonObject state = new JsonObject();
		List<JTextField> fields = builderFields(builder);
		JsonObject texts = new JsonObject();
		texts.addProperty("name", fields.get(0).getText());
		texts.addProperty("symbol", fields.get(1).getText());
		texts.addProperty("unit", fields.get(2).getText());
		texts.addProperty("expression", fields.get(3).getText());
		state.add("fields", texts);
		JsonObject leds = new JsonObject();
		leds.addProperty("name", led(builder, "nameCheck"));
		leds.addProperty("unit", led(builder, "unitCheck"));
		leds.addProperty("expression", led(builder, "expressionCheck"));
		state.add("leds", leds);
		state.addProperty("ok", ((JButton) Reflection.get(ExpressionBuilderDialog.class, builder, "okButton"))
				.isEnabled());
		return state;
	}

	/** The LED @p field of the builder by its icon's description: "OK" (green) or "Bad" (red). */
	private static String led(ExpressionBuilderDialog builder, String field) {
		JLabel label = (JLabel) Reflection.get(ExpressionBuilderDialog.class, builder, field);
		if (!(label.getIcon() instanceof ImageIcon icon)) {
			throw new IllegalStateException("the LED " + field + " has no image icon");
		}
		return icon.getDescription();
	}

	/**
	 * The refusals of the builder's OK where OpenRocket's result could not be QtRocket's reference:
	 * <ul>
	 * <li>bug 148: the expression the dialog keeps is not the field's text (an insertion of a selector not followed by a
	 * typed character: Java's pasteIntoExpression() changes only the field, and only a key release puts the field's
	 * text into the expression; QtRocket's builder keeps the insertion); likewise a name, symbol or unit field not
	 * committed;</li>
	 * <li>bug 144: a symbol another flight data type of the document has (Java's check leaves out every type of the
	 * symbol, so it never refuses one; QtRocket's refuses it);</li>
	 * <li>bug 145: a name another type has, ignoring case (Java's getAllNames() is always empty);</li>
	 * <li>bug 146: a symbol named like a function, ignoring case (Functions.AVAILABLE_OPERATORS);</li>
	 * <li>bug 147: a symbol of other than the ASCII letters and '_' (Java takes some that its engine does not read as
	 * one name; the tool takes the plain names only);</li>
	 * <li>bug 153: a name or a unit with '&amp;', '&lt;' or '&gt;' (Java's saver writes them unescaped).</li>
	 * </ul>
	 * The other types are those of the document (OpenRocketDocument.getFlightDataTypes()) but, for an edited expression,
	 * the ones of its symbol @p editedSymbol before the edit.
	 */
	private void requireQtRocketsExpression(ExpressionBuilderDialog builder, List<JTextField> fields, String editedName,
			String editedSymbol) {
		CustomExpression expression = (CustomExpression) Reflection.get(ExpressionBuilderDialog.class, builder,
				"expression");
		String[] kept = { expression.getName(), expression.getSymbol(), expression.getUnit(),
				expression.getExpressionString() };
		String[] names = { "name", "symbol", "unit", "expression" };
		for (int i = 0; i < kept.length; i++) {
			if (!fields.get(i).getText().equals(kept[i])) {
				throw new IllegalStateException("bug 148: OK would keep the " + names[i] + " '" + kept[i]
						+ "', not the field's '" + fields.get(i).getText() + "' (type after an insertion, QtRocket's builder"
						+ " keeps what the field shows)");
			}
		}
		String name = expression.getName();
		String symbol = expression.getSymbol().trim();
		for (FlightDataType type : document.getFlightDataTypes()) {
			if (editedSymbol != null && type.getSymbol().equals(editedSymbol)) {
				continue;
			}
			if (type.getSymbol().equals(symbol)) {
				throw new IllegalStateException("bug 144: the symbol " + symbol + " is the type " + type.getName()
						+ "'s (OpenRocket's check takes it, QtRocket's refuses it)");
			}
			if (type.getName().equalsIgnoreCase(name) && !(editedName != null && type.getName().equals(editedName))) {
				throw new IllegalStateException("bug 145: the name " + name + " is the type " + type.getName()
						+ "'s (OpenRocket's check takes it, QtRocket's refuses it)");
			}
		}
		for (String operator : Functions.AVAILABLE_OPERATORS.keySet()) {
			int bracket = operator.indexOf('(');
			if (bracket > 0 && operator.substring(0, bracket).trim().equalsIgnoreCase(symbol)) {
				throw new IllegalStateException("bug 146: the symbol " + symbol + " is named like the function "
						+ operator);
			}
		}
		for (char c : symbol.toCharArray()) {
			if (!(c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) {
				throw new IllegalStateException("bug 147: the symbol " + symbol + " holds '" + c + "' (the scenario's"
						+ " symbols are plain names of ASCII letters and '_')");
			}
		}
		for (String text : List.of(name, expression.getUnit(), expression.getExpressionString())) {
			if (text.contains("&") || text.contains("<") || text.contains(">")) {
				throw new IllegalStateException("bug 153: '" + text + "' holds a character OpenRocket's saver writes"
						+ " unescaped");
			}
		}
	}

	/**
	 * The Operator Selector or the Variable Selector (@p kind "operatorSelector" or "variableSelector"), answered by
	 * a click on the row whose inserted text is @p text (the operator's text, OperatorSelector.java:157-163, column 0;
	 * the variable's symbol, VariableSelector.java:142-147, column 1: exactly one row; the table is never sorted) and
	 * Insert. The question records what the selector shows as it opened and as the click left it: "rows" (the table's
	 * row count), "selected" (the inserted text of the selected row, null for none) and "insertEnabled".
	 */
	private void selector(JDialog d, String kind, String text) {
		boolean operator = kind.equals("operatorSelector");
		if (operator ? !(d instanceof OperatorSelector) : !(d instanceof VariableSelector)) {
			throw new IllegalStateException("not the " + kind + ": " + d.getTitle());
		}
		JTable table = (JTable) Reflection.get(d.getClass(), d, "table");
		int column = operator ? 0 : 1;
		JButton insert = DesignQuestions.button(d, trans.get(operator ? "ExpressionBuilderDialog.InsertOperator"
				: "ExpressionBuilderDialog.InsertVariable"));
		JsonObject question = DesignQuestions.question(kind, d.getTitle(), selectorState(table, column, insert));
		questions.asked().add(question);
		TableModel model = table.getModel();
		int found = -1;
		for (int r = 0; r < model.getRowCount(); r++) {
			if (text.equals(String.valueOf(model.getValueAt(r, column)))) {
				if (found >= 0) {
					throw new IllegalStateException("the " + kind + " has two rows of " + text);
				}
				found = r;
			}
		}
		if (found < 0) {
			throw new IllegalArgumentException("the " + kind + " has no row of " + text);
		}
		// BasicTableUI's mouse handler: a plain click on the row's cell.
		table.changeSelection(table.convertRowIndexToView(found), column, false, false);
		SimulationQuestions.flushQueue();
		question.add("answered", selectorState(table, column, insert));
		if (!insert.isEnabled()) {
			throw new IllegalStateException("Insert is disabled with the row of " + text + " selected");
		}
		insert.doClick(0);
	}

	private static JsonObject selectorState(JTable table, int column, JButton insert) {
		JsonObject state = new JsonObject();
		state.addProperty("rows", table.getModel().getRowCount());
		int selected = table.getSelectedRow();
		state.add("selected", selected < 0 ? JsonNull.INSTANCE
				: new JsonPrimitive(String.valueOf(table.getModel().getValueAt(
						table.convertRowIndexToModel(selected), column))));
		state.addProperty("insertEnabled", insert.isEnabled());
		return state;
	}

	// ------------------------------------------------------------------ the simulation extensions

	/** Whether the settings dialog's edit @p edit is one of the simulation extensions (extensionEdit()). */
	static boolean isExtensionEdit(JsonObject edit) {
		for (String key : edit.keySet()) {
			if (EXTENSION_EDITS.contains(key)) {
				return true;
			}
		}
		return false;
	}

	/**
	 * An edit of the settings dialog @p dialog of the simulation @p sim that is one of its extensions, in the simulation
	 * options tab (brought into view: its tab selected), each with exactly one member:
	 * <ul>
	 * <li>{"extensionMenu": {"path": [the texts of the "Add extension" menu's submenus and item, from its top],
	 * "configurator": the configurator's answer}}: "Add extension" clicked and the item chosen
	 * (SimulationOptionsPanel.java:575-597: a new extension of a provider's item; :619-641: a clone of a simulation's
	 * extension, "Copy extension", then the simulation's name, then the extension's name), its configurator, which opens
	 * for an extension that has one, answered ("configurator": exactly when one opens);</li>
	 * <li>{"configureExtension": {"row": n, "configurator": ...}}: the Configure button of the extensions' row n
	 * (:772-783), its configurator answered;</li>
	 * <li>{"deleteExtension": {"row": n}}: the Delete button of the row n (:812-826).</li>
	 * </ul>
	 * The edit must change the simulation's extensions (an extension added or removed, or its configuration changed).
	 * QtRocket's fix of OpenRocket bug 136: Simulation.fireChangeEvent() then tells the simulation's listeners (the
	 * document: the design modified; the settings dialog: its title's "* "; the simulations table), as QtRocket's
	 * Simulation::notifyExtensionsChanged() after a real change does; the step's record lists the fix.
	 * @p machinery answers the configurator from inside its modal loop.
	 */
	void extensionEdit(SimulationQuestions machinery, SimulationConfigDialog dialog, Simulation sim, JsonObject edit) {
		if (edit.size() != 1) {
			throw new IllegalArgumentException("an edit of the extensions has exactly one member: " + edit);
		}
		JPanel panel = optionsPanel(dialog);
		List<String> before = extensionLines(sim);
		List<SimulationExtension> objectsBefore = new ArrayList<>(sim.getSimulationExtensions());
		String what;
		if (edit.has("extensionMenu")) {
			JsonObject menu = edit.getAsJsonObject("extensionMenu");
			Questions.members(menu, Set.of("path"), Set.of("path", "configurator"));
			List<String> path = new ArrayList<>();
			for (JsonElement e : menu.getAsJsonArray("path")) {
				path.add(e.getAsString());
			}
			JButton add = onlyButton(panel, trans.get("simedtdlg.SimExt.add"));
			SimulationQuestions.bringIntoView(dialog, add);
			if (!add.isShowing() || !add.isEnabled()) {
				throw new IllegalStateException("Add extension is not shown or disabled");
			}
			JMenuItem item = menuItem((JPopupMenu) Reflection.get(panel.getClass(), panel, "extensionMenu"), path);
			// Add extension's click shows the menu (SimulationOptionsPanel.java:456-460); the item's click hides it and
			// runs the item's action (BasicMenuItemUI). The tool does not show the menu: the item's action alone.
			machinery.activateWith("the item " + path + " of Add extension", () -> item.doClick(0),
					configuratorAnswers(machinery, menu));
			what = "the item " + path + " of Add extension";
		} else if (edit.has("configureExtension")) {
			JsonObject configure = edit.getAsJsonObject("configureExtension");
			Questions.members(configure, Set.of("row", "configurator"), Set.of("row", "configurator"));
			JButton button = rowButton(extensionRow(panel, configure.get("row").getAsInt()), Icons.CONFIGURE,
					"Configure");
			SimulationQuestions.bringIntoView(dialog, button);
			machinery.clickWith(button, configuratorAnswers(machinery, configure));
			what = "Configure of the extension " + configure.get("row").getAsInt();
		} else if (edit.has("deleteExtension")) {
			JsonObject delete = edit.getAsJsonObject("deleteExtension");
			Questions.members(delete, Set.of("row"), Set.of("row"));
			JButton button = rowButton(extensionRow(panel, delete.get("row").getAsInt()), Icons.EDIT_DELETE, "Delete");
			SimulationQuestions.bringIntoView(dialog, button);
			machinery.clickWith(button, List.of());
			what = "Delete of the extension " + delete.get("row").getAsInt();
		} else {
			throw new IllegalArgumentException("an edit of the extensions the tool does not know: " + edit);
		}
		SimulationQuestions.flushQueue();
		boolean sameObjects = objectsBefore.size() == sim.getSimulationExtensions().size();
		for (int i = 0; sameObjects && i < objectsBefore.size(); i++) {
			sameObjects = objectsBefore.get(i) == sim.getSimulationExtensions().get(i);
		}
		if (sameObjects && before.equals(extensionLines(sim))) {
			throw new IllegalStateException(what + " left the simulation's extensions as they were: it checks nothing");
		}
		extensionsEdited = true;
		Reflection.invoke(sim, "fireChangeEvent");
		machinery.addToolFix(136, "the simulation told of the change of its extensions (" + what + "), as QtRocket's"
				+ " notifyExtensionsChanged() does: OpenRocket's panel tells nobody");
	}

	/** The answer to the configurator of @p edit's member "configurator", none without it. */
	private List<SimulationQuestions.Pending> configuratorAnswers(SimulationQuestions machinery, JsonObject edit) {
		if (!edit.has("configurator")) {
			return List.of();
		}
		JsonObject answer = edit.getAsJsonObject("configurator");
		return List.of(new SimulationQuestions.Pending("the answer to the configurator",
				d -> configurator(machinery, d, answer)));
	}

	/**
	 * A configurator's dialog (AbstractSwingSimulationExtensionConfigurator.configure(): its title the extension's name,
	 * the configuration component, Close): {"edits": [{"field": a number row's property (its DoubleModel's or
	 * IntegerModel's valueName: "LaunchAltitude", "StopTime", ...) or "finSetName" (the Roll Control's text field),
	 * "text": the text typed, "unit": the unit chosen in a DoubleModel's unit selector first}, ...], "button":
	 * "close"}. A number is typed as its spinner's editor commits it (a DoubleModel's spinner model's setValue(String),
	 * OpenRocket's ExpressionParser; an IntegerModel's the integer), a value the field shows or one outside the row's
	 * bounds refused (the models would clamp it); the text field is committed as its focus loss commits it
	 * (RollControlConfigurator.java:49-58). The question records "fields" as the dialog opened and as the edits left it.
	 */
	private void configurator(SimulationQuestions machinery, JDialog d, JsonObject answer) {
		Questions.members(answer, Set.of("button"), Set.of("edits", "button"));
		JsonObject question = DesignQuestions.question("configurator", d.getTitle(), configuratorState(d));
		machinery.asked().add(question);
		if (answer.has("edits")) {
			JsonArray edits = answer.getAsJsonArray("edits");
			for (int i = 0; i < edits.size(); i++) {
				try {
					configuratorEdit(d, edits.get(i).getAsJsonObject());
				} catch (RuntimeException e) {
					throw new IllegalStateException("edit " + i + " of the configurator failed: " + edits.get(i), e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", configuratorState(d));
		if (!"close".equals(Questions.string(answer, "button"))) {
			throw new IllegalArgumentException("a configurator is closed with close");
		}
		Questions.click(d, trans.get("button.close"));
	}

	/** One edit of a configurator (see configurator()). */
	private static void configuratorEdit(JDialog d, JsonObject edit) {
		String field = Questions.string(edit, "field");
		if (FIN_SET_NAME.equals(field)) {
			Questions.members(edit, Set.of("field", "text"), Set.of("field", "text"));
			JTextField text = finSetNameField(d);
			String typed = Questions.string(edit, "text");
			if (typed.equals(text.getText())) {
				throw new IllegalArgumentException("the field " + field + " shows '" + typed + "' already");
			}
			text.selectAll();
			typeText(text, typed, false);
			commitByFocusLoss(text);
			return;
		}
		JSpinner spinner = configuratorSpinner(d, field);
		if (!spinner.isEnabled()) {
			throw new IllegalStateException("the field " + field + " is disabled");
		}
		SpinnerModel spinnerModel = spinner.getModel();
		if (spinnerModel.getClass().getEnclosingClass() == DoubleModel.class) {
			Questions.members(edit, Set.of("field", "text"), Set.of("field", "text", "unit"));
			DoubleModel model = Questions.spinnerModel(spinner);
			SimulationQuestions.chooseUnit(spinner, model, Questions.string(edit, "unit"));
			double typed = SimulationQuestions.parse(model.getCurrentUnit(), Questions.string(edit, "text"));
			double min = (Double) Reflection.get(DoubleModel.class, model, "minValue");
			double max = (Double) Reflection.get(DoubleModel.class, model, "maxValue");
			if (typed == model.getValue()) {
				throw new IllegalStateException("the field " + field + " shows that value already");
			}
			if (!(typed >= min && typed <= max)) {
				throw new IllegalArgumentException("the field " + field + " takes " + min + " to " + max + " (SI), not "
						+ typed);
			}
			spinnerModel.setValue(Questions.string(edit, "text"));
		} else {
			Questions.members(edit, Set.of("field", "text"), Set.of("field", "text"));
			IntegerModel model = integerModel(spinner);
			int typed;
			try {
				typed = Integer.parseInt(Questions.string(edit, "text").trim());
			} catch (NumberFormatException e) {
				throw new IllegalArgumentException("the field " + field + " takes an integer", e);
			}
			int min = (Integer) Reflection.get(IntegerModel.class, model, "minValue");
			int max = (Integer) Reflection.get(IntegerModel.class, model, "maxValue");
			if (typed == model.getValue()) {
				throw new IllegalStateException("the field " + field + " shows that value already");
			}
			if (typed < min || typed > max) {
				throw new IllegalArgumentException("the field " + field + " takes " + min + " to " + max + ", not "
						+ typed);
			}
			spinnerModel.setValue(Integer.valueOf(typed));
		}
	}

	/** The IntegerModel of a spinner made with an IntegerModel's spinner model (an inner class of IntegerModel). */
	private static IntegerModel integerModel(JSpinner spinner) {
		SpinnerModel model = spinner.getModel();
		if (model.getClass().getEnclosingClass() != IntegerModel.class) {
			throw new IllegalStateException("the spinner has neither a DoubleModel nor an IntegerModel");
		}
		return (IntegerModel) Reflection.get(model.getClass(), model, "this$0");
	}

	/** The property of a configurator's spinner: its DoubleModel's or IntegerModel's valueName. */
	private static String spinnerProperty(JSpinner spinner) {
		SpinnerModel model = spinner.getModel();
		if (model.getClass().getEnclosingClass() == DoubleModel.class) {
			return (String) Reflection.get(DoubleModel.class, Questions.spinnerModel(spinner), "valueName");
		}
		return (String) Reflection.get(IntegerModel.class, integerModel(spinner), "valueName");
	}

	/** The spinner of the property @p field in the configurator @p d (exactly one). */
	private static JSpinner configuratorSpinner(JDialog d, String field) {
		JSpinner found = null;
		for (JSpinner spinner : Questions.of(d, JSpinner.class)) {
			if (field.equals(spinnerProperty(spinner))) {
				if (found != null) {
					throw new IllegalStateException("the configurator has two fields " + field);
				}
				found = spinner;
			}
		}
		if (found == null) {
			throw new IllegalArgumentException("the configurator has no field " + field);
		}
		return found;
	}

	/** The configurator's text field (the Roll Control's fin set name): its only one. */
	private static JTextField finSetNameField(JDialog d) {
		List<JTextField> fields = Questions.of(d, JTextField.class);
		if (fields.size() != 1) {
			throw new IllegalArgumentException("the configurator has " + fields.size() + " text fields, not the fin set"
					+ " name alone");
		}
		return fields.get(0);
	}

	/**
	 * What a configurator shows: "fields", in the order of the dialog, each number row {"field": its property, "value":
	 * the model's value as Java 17's Double.toString writes it (SI) or the integer, "unit": the unit a DoubleModel's
	 * spinner shows} and the text field {"field": "finSetName", "text"}.
	 */
	private static JsonObject configuratorState(JDialog d) {
		JsonArray fields = new JsonArray();
		for (Component c : Questions.all(d.getContentPane())) {
			JsonObject field = new JsonObject();
			if (c instanceof JSpinner spinner) {
				field.addProperty("field", spinnerProperty(spinner));
				if (spinner.getModel().getClass().getEnclosingClass() == DoubleModel.class) {
					DoubleModel model = Questions.spinnerModel(spinner);
					field.addProperty("value", Double.toString(model.getValue()));
					field.addProperty("unit", model.getCurrentUnit().getUnit());
				} else {
					field.addProperty("value", Integer.toString(integerModel(spinner).getValue()));
				}
			} else if (c instanceof JTextField text) {
				field.addProperty("field", FIN_SET_NAME);
				field.addProperty("text", text.getText());
			} else {
				continue;
			}
			fields.add(field);
		}
		JsonObject state = new JsonObject();
		state.add("fields", fields);
		return state;
	}

	/** The simulation options tab of the settings dialog (SimulationOptionsPanel, package-private in OpenRocket). */
	private static JPanel optionsPanel(SimulationConfigDialog dialog) {
		return (JPanel) Reflection.get(SimulationConfigDialog.class, dialog, "simulationOptionsTab");
	}

	/** The button of @p text in @p panel (exactly one). */
	private static JButton onlyButton(Container panel, String text) {
		JButton found = null;
		for (Component c : Questions.all(panel)) {
			if (c instanceof JButton b && text.equals(b.getText())) {
				if (found != null) {
					throw new IllegalStateException("two buttons " + text);
				}
				found = b;
			}
		}
		if (found == null) {
			throw new IllegalStateException("no button " + text);
		}
		return found;
	}

	/**
	 * The item of the "Add extension" menu @p menu at @p path: the texts of its submenus from the top (each exactly one
	 * enabled JMenu of that text) and of the item (exactly one enabled JMenuItem of that text that is no submenu).
	 */
	private static JMenuItem menuItem(JPopupMenu menu, List<String> path) {
		if (path.isEmpty()) {
			throw new IllegalArgumentException("an item of Add extension needs its path");
		}
		Component[] level = menu.getComponents();
		for (int i = 0; i < path.size(); i++) {
			boolean last = i == path.size() - 1;
			JMenuItem found = null;
			for (Component c : level) {
				if (c instanceof JMenuItem item && (c instanceof JMenu) != last && path.get(i).equals(item.getText())) {
					if (found != null) {
						throw new IllegalStateException("Add extension has two " + (last ? "items " : "submenus ")
								+ path.get(i) + " (" + path + ")");
					}
					found = item;
				}
			}
			if (found == null) {
				throw new IllegalArgumentException("Add extension has no " + (last ? "item " : "submenu ") + path.get(i)
						+ " (" + path + ")");
			}
			if (!found.isEnabled()) {
				throw new IllegalStateException("the " + (last ? "item " : "submenu ") + path.get(i) + " is disabled");
			}
			if (last) {
				return found;
			}
			level = ((JMenu) found).getMenuComponents();
		}
		throw new IllegalStateException("unreachable");
	}

	/**
	 * The rows of the simulation options tab's extensions (SimulationOptionsPanel.updateCurrentExtensions(): a
	 * SimulationExtensionPanel per extension in the list currentExtensions, or the line "No simulation extensions
	 * defined").
	 */
	private static List<Container> extensionRows(JPanel panel) {
		JPanel current = (JPanel) Reflection.get(panel.getClass(), panel, "currentExtensions");
		List<Container> rows = new ArrayList<>();
		for (Component c : current.getComponents()) {
			if (c.getClass().getSimpleName().equals("SimulationExtensionPanel")) {
				rows.add((Container) c);
			}
		}
		return rows;
	}

	private static Container extensionRow(JPanel panel, int row) {
		List<Container> rows = extensionRows(panel);
		if (row < 0 || row >= rows.size()) {
			throw new IllegalArgumentException("the simulation has no extension row " + row + " (" + rows.size()
					+ " rows)");
		}
		return rows.get(row);
	}

	/**
	 * What the simulation options tab of the settings dialog @p dialog shows of the extensions (the settings question's
	 * member "extensions" in version 6): "rows" (each row's name, the extension's getName(), and its buttons by their
	 * icons: "configure", "help", "delete"), "empty" (the line shown without extensions, null with some) and "copyMenu"
	 * (the "Copy extension" submenu: per simulation that has extensions {"simulation": the submenu's text, "extensions":
	 * its items' texts}; null when the menu has none).
	 */
	static JsonObject extensionsState(SimulationConfigDialog dialog) {
		JPanel panel = optionsPanel(dialog);
		JsonObject state = new JsonObject();
		JsonArray rows = new JsonArray();
		for (Container row : extensionRows(panel)) {
			JsonObject r = new JsonObject();
			String name = null;
			JsonArray buttons = new JsonArray();
			for (Component c : Questions.all(row)) {
				if (c instanceof JButton b) {
					buttons.add(b.getIcon() == Icons.CONFIGURE ? "configure" : b.getIcon() == Icons.HELP ? "help"
							: b.getIcon() == Icons.EDIT_DELETE ? "delete" : "?");
				} else if (c instanceof JLabel l && name == null) {
					name = l.getText();
				}
			}
			r.addProperty("name", name);
			r.add("buttons", buttons);
			rows.add(r);
		}
		state.add("rows", rows);
		JPanel current = (JPanel) Reflection.get(panel.getClass(), panel, "currentExtensions");
		String empty = null;
		if (rows.isEmpty()) {
			for (Component c : current.getComponents()) {
				if (c instanceof JLabel l) {
					empty = l.getText();
				}
			}
		}
		state.add("empty", empty == null ? JsonNull.INSTANCE : new JsonPrimitive(empty));
		JsonElement copyMenu = JsonNull.INSTANCE;
		JPopupMenu menu = (JPopupMenu) Reflection.get(panel.getClass(), panel, "extensionMenu");
		for (Component c : menu.getComponents()) {
			if (c instanceof JMenu m && trans.get("simedtdlg.SimExt.copyExtension").equals(m.getText())) {
				JsonArray simulations = new JsonArray();
				for (Component s : m.getMenuComponents()) {
					JMenu simulation = (JMenu) s;
					JsonObject entry = new JsonObject();
					entry.addProperty("simulation", simulation.getText());
					JsonArray items = new JsonArray();
					for (Component i : simulation.getMenuComponents()) {
						items.add(((JMenuItem) i).getText());
					}
					entry.add("extensions", items);
					simulations.add(entry);
				}
				copyMenu = simulations;
			}
		}
		state.add("copyMenu", copyMenu);
		return state;
	}

	// ------------------------------------------------------------------ the record

	/**
	 * Version 6's members of a step's record: "customExpressions", "simulationExtensions", "landingDispersionSettings"
	 * (MonteCarloSetup.settings()), "cpConditions" and "figureRotation" (ComponentAnalysisConditions) in every record;
	 * "customExpressionsDialog" while that dialog is open: {"title", "rows": [{"name", "symbol": the labels' texts as
	 * shown (with their spaces), "unit": the unit selector's text, "up", "down": the Up and Down buttons shown}]}; and
	 * "optimizationDialog" while that dialog is open (RocketOptimization.state()).
	 */
	void record(JsonObject object) {
		object.add("customExpressions", customExpressions(document));
		object.add("simulationExtensions", simulationExtensions(document));
		object.add("landingDispersionSettings", MonteCarloSetup.settings(document));
		object.add("cpConditions", ComponentAnalysisConditions.cpConditions(rocketPanel));
		object.addProperty("figureRotation", ComponentAnalysisConditions.figureRotation(rocketPanel));
		if (open != null && open.window().equals(RocketOptimization.WINDOW)) {
			object.add("optimizationDialog", RocketOptimization.state(open.dialog()));
		}
		if (open != null && open.window().equals(CUSTOM_EXPRESSIONS_WINDOW)) {
			JsonObject state = new JsonObject();
			state.addProperty("title", open.dialog().getTitle());
			JsonArray rows = new JsonArray();
			for (Container row : expressionRows()) {
				JsonObject r = new JsonObject();
				r.addProperty("name", ((JLabel) row.getComponent(1)).getText());
				r.addProperty("symbol", ((JLabel) row.getComponent(4)).getText());
				r.addProperty("unit", ((UnitSelector) row.getComponent(7)).getText());
				r.addProperty("up", rowButton(row, Icons.UP, "Up").isVisible());
				r.addProperty("down", rowButton(row, Icons.DOWN, "Down").isVisible());
				rows.add(r);
			}
			state.add("rows", rows);
			object.add("customExpressionsDialog", state);
		}
	}

	/**
	 * The document's custom expressions as OpenRocket's saver writes them (OpenRocketSaver.saveCustomDatatypes:
	 * &lt;name&gt;, &lt;symbol&gt;, &lt;unit&gt;, &lt;expression&gt;, in the document's order; the texts as they are,
	 * the saver escapes none of them).
	 */
	static JsonArray customExpressions(OpenRocketDocument document) {
		JsonArray array = new JsonArray();
		for (CustomExpression e : document.getCustomExpressions()) {
			JsonObject expression = new JsonObject();
			expression.addProperty("name", e.getName());
			expression.addProperty("symbol", e.getSymbol());
			expression.addProperty("unit", e.getUnit());
			expression.addProperty("expression", e.getExpressionString());
			array.add(expression);
		}
		return array;
	}

	/** The extensions of @p simulation as a record holds them (see simulationExtensions()). */
	static JsonArray extensionsOf(Simulation simulation) {
		JsonArray extensions = new JsonArray();
		for (SimulationExtension e : simulation.getSimulationExtensions()) {
			JsonObject extension = new JsonObject();
			extension.addProperty("id", e.getId());
			extension.add("config", configEntries(e.getConfig()));
			extensions.add(extension);
		}
		return extensions;
	}

	/**
	 * Every simulation's extensions as OpenRocket's saver writes them (OpenRocketSaver.java:456-468: &lt;extension
	 * extensionid&gt; with an &lt;entry&gt; per key of its Config, in the Config's order, writeEntry without explicit
	 * number types): per simulation in the document's order, [{"id", "config": [{"key", "type": "boolean", "number",
	 * "string" or "list", "value": the text the saver writes (unescaped), or for a list its entries [{"type",
	 * "value"}]}]}].
	 */
	static JsonArray simulationExtensions(OpenRocketDocument document) {
		JsonArray array = new JsonArray();
		for (Simulation s : document.getSimulations()) {
			array.add(extensionsOf(s));
		}
		return array;
	}

	private static JsonArray configEntries(Config config) {
		JsonArray entries = new JsonArray();
		if (config == null) {
			return entries;
		}
		for (String key : config.keySet()) {
			JsonObject entry = configEntry(config.get(key, null));
			if (entry == null) {
				continue;
			}
			JsonObject keyed = new JsonObject();
			keyed.addProperty("key", key);
			entry.entrySet().forEach(e -> keyed.add(e.getKey(), e.getValue()));
			entries.add(keyed);
		}
		return entries;
	}

	/** An entry as OpenRocketSaver.writeEntry (:602-645) writes @p value (without explicit number types); null: none. */
	private static JsonObject configEntry(Object value) {
		if (value == null) {
			return null;
		}
		JsonObject entry = new JsonObject();
		if (value instanceof Boolean) {
			entry.addProperty("type", "boolean");
			entry.addProperty("value", value.toString());
		} else if (value instanceof Number) {
			entry.addProperty("type", "number");
			entry.addProperty("value", value.toString());
		} else if (value instanceof String) {
			entry.addProperty("type", "string");
			entry.addProperty("value", (String) value);
		} else if (value instanceof List<?> list) {
			entry.addProperty("type", "list");
			JsonArray items = new JsonArray();
			for (Object o : list) {
				JsonObject item = configEntry(o);
				if (item != null) {
					items.add(item);
				}
			}
			entry.add("value", items);
		} else {
			throw new IllegalStateException("a configuration value of the type " + value.getClass() + ", which"
					+ " OpenRocket's saver does not write");
		}
		return entry;
	}

	/** The lines of @p sim's extensions (id and configuration), for an edit's check. */
	private static List<String> extensionLines(Simulation sim) {
		List<String> lines = new ArrayList<>();
		for (SimulationExtension e : sim.getSimulationExtensions()) {
			lines.add(e.getId() + " " + configEntries(e.getConfig()));
		}
		return lines;
	}

	// ------------------------------------------------------------------ the checks

	/**
	 * The checks of a step of the analysis tools (README.md, "The checks (version 6)"): Tools &gt; Custom expressions and
	 * Close change no custom expression; New expression and Edit with OK change the custom expressions, with Cancel
	 * they leave them as they were (bug 150's restored expression too); Delete, Up and Down change them; the Monte Carlo
	 * step changes its simulation's Monte Carlo settings, the component analysis the design view's conditions of the CP,
	 * the optimization dialog's settings and Start what the dialog shows, Apply optimization the component tree. No step
	 * of the analysis tools changes the simulations (their extensions included), and each changes nothing else of what
	 * the record holds of the design: the component tree (but Apply optimization), the custom expressions (but the steps
	 * of their dialog), the Monte Carlo settings (but the Monte Carlo step) and the CP's conditions (but the component
	 * analysis).
	 */
	static void check(Scenario.Step step, JsonObject previous, JsonObject current, String name) {
		boolean treeChanged = changed(previous, current, "treeSha256");
		boolean simulationsChanged = changed(previous, current, "simulations")
				|| changed(previous, current, "simulationExtensions");
		boolean expressionsChanged = changed(previous, current, "customExpressions");
		boolean settingsChanged = changed(previous, current, "landingDispersionSettings");
		boolean conditionsChanged = changed(previous, current, "cpConditions")
				|| changed(previous, current, "figureRotation");
		boolean optimizationChanged = changed(previous, current, "optimizationDialog");
		boolean cancelled = step.answer() != null && "cancel".equals(Questions.string(step.answer(), "button"));
		Scenario.Kind kind = step.kind();
		switch (kind) {
			case CUSTOM_EXPRESSIONS, CLOSE -> {
				if (expressionsChanged) {
					throw new IllegalStateException(name + " changed the custom expressions");
				}
			}
			case NEW_EXPRESSION, EDIT_EXPRESSION -> {
				if (cancelled && expressionsChanged) {
					throw new IllegalStateException(name + ": the Expression Builder's Cancel changed the custom"
							+ " expressions (bug 150: QtRocket's Cancel keeps nothing of the edit)");
				}
				if (!cancelled && !expressionsChanged) {
					throw new IllegalStateException(name + " left the custom expressions as they were: it checks"
							+ " nothing (an expression equal to one of the list is not added)");
				}
			}
			case DELETE_EXPRESSION, MOVE_EXPRESSION -> {
				if (!expressionsChanged) {
					throw new IllegalStateException(name + " left the custom expressions as they were");
				}
			}
			case LANDING_DISPERSION -> {
				if (!settingsChanged) {
					throw new IllegalStateException(name + " left the simulation's Monte Carlo settings as they were: it"
							+ " checks nothing");
				}
			}
			case COMPONENT_ANALYSIS -> {
				if (!conditionsChanged) {
					throw new IllegalStateException(name + " left the design view's conditions of the CP as they were:"
							+ " it checks nothing");
				}
			}
			case ROCKET_OPTIMIZATION -> {
				// The dialog opens: what it shows is the record's "optimizationDialog".
			}
			case OPTIMIZATION_SETUP, START_OPTIMIZATION -> {
				if (!optimizationChanged) {
					throw new IllegalStateException(name + " left the Rocket optimization dialog as it was: it checks"
							+ " nothing");
				}
			}
			case APPLY_OPTIMIZATION -> {
				if (!treeChanged) {
					throw new IllegalStateException(name + " left the design as it was: it checks nothing");
				}
			}
			default -> throw new IllegalStateException(name + " is no step the analysis tools check");
		}
		if (treeChanged && kind != Scenario.Kind.APPLY_OPTIMIZATION) {
			throw new IllegalStateException(name + " changed the component tree");
		}
		if (simulationsChanged) {
			throw new IllegalStateException(name + " changed the simulations");
		}
		if (expressionsChanged && !CUSTOM_EXPRESSION_STEPS.contains(kind)) {
			throw new IllegalStateException(name + " changed the custom expressions");
		}
		if (settingsChanged && kind != Scenario.Kind.LANDING_DISPERSION) {
			throw new IllegalStateException(name + " changed the Monte Carlo settings");
		}
		if (conditionsChanged && kind != Scenario.Kind.COMPONENT_ANALYSIS) {
			throw new IllegalStateException(name + " changed the design view's conditions of the CP");
		}
	}

	/** Whether the member @p key of the records differs (absent and present differ). */
	private static boolean changed(JsonObject previous, JsonObject current, String key) {
		return !java.util.Objects.equals(previous.get(key), current.get(key));
	}
}
