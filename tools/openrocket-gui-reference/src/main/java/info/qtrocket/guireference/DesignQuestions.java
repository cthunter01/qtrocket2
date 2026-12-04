package info.qtrocket.guireference;

import java.awt.AWTEvent;
import java.awt.Color;
import java.awt.Component;
import java.awt.Toolkit;
import java.awt.Window;
import java.awt.event.AWTEventListener;
import java.awt.event.ComponentEvent;
import java.io.File;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Deque;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

import javax.swing.AbstractButton;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JColorChooser;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFileChooser;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JSpinner;
import javax.swing.JTextField;
import javax.swing.SwingUtilities;
import javax.swing.UIManager;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonNull;
import com.google.gson.JsonObject;
import com.google.gson.JsonPrimitive;

import info.openrocket.core.database.Databases;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.material.Material;
import info.openrocket.core.material.MaterialGroup;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.ExpressionParser;
import info.openrocket.core.util.InvalidExpressionException;
import info.openrocket.core.util.MathUtil;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.dialogs.CustomMaterialDialog;
import info.openrocket.swing.gui.dialogs.ScaleDialog;

/**
 * The modal dialogs of OpenRocket's Design tab that a step of a version 4 scenario (Milestone 5) answers from inside
 * their own modal loops, as a user answers them: the colour chooser of a colour button (JColorChooser), the scale
 * dialog (ScaleDialog: Edit &gt; Scale and Scale Fin), the custom material dialog (CustomMaterialDialog: a material
 * combo's "Add custom material" and the Materials page's New and Edit), the file choosers (Select file of a texture,
 * Save decal images), the export's selection dialog (ExportDecalSelectionDialog) and the questions and messages of
 * JOptionPane (OverwritePrompter, FileHelper.confirmWrite, the Materials page, View settings' Save as Default). The
 * display settings dialog and the Materials page are answered by {@link DesignTab}, through this class's machinery.
 * <p>
 * The technique of {@link SimulationQuestions} (version 3): before an operation, or inside an answer before the click
 * that opens a dialog, the answers of the dialogs it is to open are queued in their order; a modal dialog that shows
 * takes the next queued answer (an AWT listener of COMPONENT_SHOWN), which runs inside the dialog's modal loop once the
 * dialog's own queued work has run, and closes the dialog with its button. A dialog that opens with no answer queued
 * fails the step and is closed as it shows; an answer left over when its click is done fails it too; an answer that
 * fails closes its dialog, so that the operation goes on, and the failure is rethrown when the operation is over.
 * <p>
 * Each question is recorded as it opened, and the dialogs with fields also with what the answer left in them before
 * its button ("answered"), for state.json (README.md, "state.json", version 4). Where QtRocket fixes one of
 * OpenRocket's bugs of plan 12.4 that an answer reaches, the answer is refused (README.md, "QtRocket's fixes of
 * OpenRocket's bugs (version 4)") or, for bug 71, the fix is made in OpenRocket's dialog and recorded ("toolFixes").
 */
final class DesignQuestions {

	private static final Translator trans = Application.getTranslator();

	/** Something that answers a modal dialog from inside its modal loop. */
	interface DialogAnswer {
		void answer(JDialog dialog) throws Exception;
	}

	/** A queued answer, with its name for the messages. */
	record Pending(String name, DialogAnswer answer) {
	}

	/** The scopes of the scale dialog by their ids, in the order of its combo box (ScaleDialog.init()). */
	static final List<String> SCALE_SCOPES = List.of("rocket", "subselection", "selection");

	private final OpenRocketDocument document;
	/** The repository: the files a texture's file chooser chooses are relative to it. */
	private final Path repository;
	/** The directory the export's file chooser saves into (the run's), its answers' paths relative to it. */
	private final Path exportDirectory;
	private final List<JsonObject> asked = new ArrayList<>();
	private final List<JsonObject> toolFixes = new ArrayList<>();
	private final Deque<Pending> pending = new ArrayDeque<>();
	private final Set<Window> answeredDialogs = Collections.newSetFromMap(new IdentityHashMap<>());
	private Throwable failure;
	/** The scope the last scale dialog scaled with (null after its Cancel): the undo text of OpenRocket bug 68's fix. */
	private String scaledScope;

	DesignQuestions(OpenRocketDocument document, Path repository, Path exportDirectory) {
		this.document = document;
		this.repository = repository;
		this.exportDirectory = exportDirectory;
	}

	/** The questions of the last step, each as it opened (with what its answer left, "answered"). */
	List<JsonObject> asked() {
		return asked;
	}

	/** The fixes of QtRocket the tool made in OpenRocket's run during the last step. */
	List<JsonObject> toolFixes() {
		return toolFixes;
	}

	/** Before a step. */
	void clear() {
		asked.clear();
		toolFixes.clear();
		scaledScope = null;
	}

	/** Adds the marker of a fix the tool made in OpenRocket's run ("toolFixes" of the record). */
	void addToolFix(int bug, String text) {
		JsonObject fix = new JsonObject();
		if (bug > 0) {
			fix.addProperty("bug", bug);
		}
		fix.addProperty("fix", text);
		toolFixes.add(fix);
	}

	/** The scope id ("rocket", "subselection", "selection") the last scale dialog scaled with, null if it did not. */
	String scaledScope() {
		return scaledScope;
	}

	/** The directory the export saves into. */
	Path exportDirectory() {
		return exportDirectory;
	}

	// ------------------------------------------------------------------ the machinery

	/** Runs @p operation on the event dispatch thread, its dialogs answered by @p answers in their order. */
	void operation(Runnable operation, List<Pending> answers) {
		if (!SwingUtilities.isEventDispatchThread()) {
			throw new IllegalStateException("an operation of the design tab runs on the event dispatch thread");
		}
		failure = null;
		pending.clear();
		answeredDialogs.clear();
		pending.addAll(answers);
		AWTEventListener listener = this::dialogShown;
		Toolkit.getDefaultToolkit().addAWTEventListener(listener, AWTEvent.COMPONENT_EVENT_MASK);
		try {
			operation.run();
			SimulationQuestions.flushQueue();
		} finally {
			Toolkit.getDefaultToolkit().removeAWTEventListener(listener);
		}
		if (failure != null) {
			Throwable f = failure;
			failure = null;
			throw new IllegalStateException("an answer of the step failed", f);
		}
		requireAllTaken("the operation");
	}

	/** Fails with the names of the queued answers no dialog took, and forgets them. */
	private void requireAllTaken(String what) {
		if (!pending.isEmpty()) {
			List<String> names = new ArrayList<>();
			pending.forEach(p -> names.add(p.name()));
			pending.clear();
			throw new IllegalStateException(what + " opened no dialog for " + names);
		}
	}

	/**
	 * A modal dialog shows: it takes the next queued answer, which runs inside its modal loop after what the dialog
	 * queued itself; with none queued, the step fails and the dialog is closed.
	 */
	private void dialogShown(AWTEvent event) {
		if (event.getID() != ComponentEvent.COMPONENT_SHOWN || !(event.getSource() instanceof JDialog dialog)
				|| !dialog.isModal() || answeredDialogs.contains(dialog)) {
			return;
		}
		answeredDialogs.add(dialog);
		Pending next = pending.poll();
		if (next == null) {
			fail(new IllegalStateException("a dialog opened that the step has no answer for: " + dialog.getTitle()
					+ messageOf(dialog)));
			close(dialog);
			return;
		}
		SwingUtilities.invokeLater(() -> answerInLoop(dialog, next));
	}

	/** The message of an option pane, for the failure of a dialog nobody answers. */
	private static String messageOf(JDialog dialog) {
		List<JOptionPane> panes = Questions.of(dialog, JOptionPane.class);
		if (panes.isEmpty()) {
			return "";
		}
		JsonArray texts = new JsonArray();
		messageParts(panes.get(0).getMessage(), texts, new ArrayList<>());
		return " " + texts;
	}

	private void answerInLoop(JDialog dialog, Pending answer) {
		try {
			answer.answer().answer(dialog);
			SimulationQuestions.flushQueue();
			if (dialog.isVisible()) {
				throw new IllegalStateException(answer.name() + " left the dialog '" + dialog.getTitle() + "' open");
			}
		} catch (Throwable t) {
			fail(new IllegalStateException(answer.name() + " failed", t));
			close(dialog);
		}
	}

	/** Closes a dialog an answer failed in or none took. */
	private static void close(JDialog dialog) {
		if (dialog.isVisible()) {
			dialog.setVisible(false);
		}
	}

	private void fail(Throwable t) {
		if (failure == null) {
			failure = t;
		} else if (failure != t) {
			failure.addSuppressed(t);
		}
	}

	/**
	 * A click on @p button inside an answer (or a step), the dialogs it opens answered by @p answers in their order:
	 * every one of them must open (a dialog that opens without one fails the step, see dialogShown()).
	 */
	void clickWith(AbstractButton button, List<Pending> answers) {
		if (!button.isEnabled()) {
			throw new IllegalStateException("the button " + buttonName(button) + " is disabled");
		}
		if (!button.isShowing()) {
			throw new IllegalStateException("the button " + buttonName(button) + " is not shown");
		}
		if (!pending.isEmpty()) {
			throw new IllegalStateException("answers are queued before a click: " + pending);
		}
		pending.addAll(answers);
		button.doClick(0);
		// What the click queued (a dialog opened later, DecalModel.promptForFileSelection()).
		SimulationQuestions.flushQueue();
		requireAllTaken("the click on " + buttonName(button));
	}

	private static String buttonName(AbstractButton button) {
		return button.getText() == null || button.getText().isEmpty() ? button.getToolTipText() : button.getText();
	}

	// ------------------------------------------------------------------ helpers

	/** A question's record: {"question": @p kind, "title": @p title} and the members of @p state. */
	static JsonObject question(String kind, String title, JsonObject state) {
		JsonObject question = new JsonObject();
		question.addProperty("question", kind);
		question.addProperty("title", title);
		state.entrySet().forEach(e -> question.add(e.getKey(), e.getValue()));
		return question;
	}

	/** A colour as [r, g, b, a]. */
	static JsonArray rgba(Color c) {
		JsonArray array = new JsonArray();
		if (c == null) {
			return array;
		}
		array.add(c.getRed());
		array.add(c.getGreen());
		array.add(c.getBlue());
		array.add(c.getAlpha());
		return array;
	}

	/** The opaque colour of an answer's "rgb": [r, g, b] (JColorChooser's swatches and fields give no alpha). */
	static Color rgb(JsonObject answer) {
		JsonArray array = answer.getAsJsonArray("rgb");
		if (array == null || array.size() != 3) {
			throw new IllegalArgumentException("a colour is \"rgb\": [r, g, b]");
		}
		int[] values = new int[3];
		for (int i = 0; i < 3; i++) {
			values[i] = array.get(i).getAsInt();
			if (values[i] < 0 || values[i] > 255) {
				throw new IllegalArgumentException("a colour's components are 0 to 255: " + array);
			}
		}
		return new Color(values[0], values[1], values[2]);
	}

	/** The button of @p dialog whose text is @p text (exactly one), which must be enabled. */
	static JButton button(JDialog dialog, String text) {
		JButton found = null;
		for (JButton b : Questions.of(dialog, JButton.class)) {
			if (text.equals(b.getText())) {
				if (found != null) {
					throw new IllegalStateException("the dialog " + dialog.getTitle() + " has two buttons " + text);
				}
				found = b;
			}
		}
		if (found == null) {
			throw new IllegalStateException("the dialog " + dialog.getTitle() + " has no button " + text);
		}
		return found;
	}

	/** The spinner of @p dialog whose model is @p model's spinner model. */
	static JSpinner spinnerOf(JDialog dialog, DoubleModel model) {
		for (JSpinner s : Questions.of(dialog, JSpinner.class)) {
			if (s.getModel().getClass().getEnclosingClass() == DoubleModel.class && Questions.spinnerModel(s) == model) {
				return s;
			}
		}
		throw new IllegalStateException("the dialog " + dialog.getTitle() + " has no spinner of the model");
	}

	/** The unit selector of @p dialog over @p model, or null. */
	static UnitSelector unitSelectorOf(JDialog dialog, DoubleModel model) {
		for (UnitSelector s : Questions.of(dialog, UnitSelector.class)) {
			if (s.getModel() == model) {
				return s;
			}
		}
		return null;
	}

	/**
	 * {"text": t, "unit": u} typed into the spinner of @p model in @p dialog: u chosen in the model's unit selector
	 * first (or, without one, the unit the field shows), the text committed through the spinner model as its editor
	 * does. A value the field already shows is refused (it would check nothing). Returns the typed value in SI.
	 */
	static double type(JDialog dialog, DoubleModel model, JsonObject value, String name) {
		if (!value.isJsonObject()) {
			throw new IllegalArgumentException(name + ": a typed value is {\"text\": ..., \"unit\": ...}");
		}
		Questions.members(value, Set.of("text"), Set.of("text", "unit"));
		JSpinner spinner = spinnerOf(dialog, model);
		if (!spinner.isEnabled() || !spinner.isShowing()) {
			throw new IllegalStateException("the field " + name + " is disabled or not shown");
		}
		UnitSelector selector = unitSelectorOf(dialog, model);
		String unitName = Questions.string(value, "unit");
		if ("kg/cm³".equals(unitName)) {
			throw new IllegalStateException("bug 99: OpenRocket's kg/cm³ is 1,000,999 kg/m³ (QtRocket's"
					+ " 1,000,000)");
		}
		if (selector != null) {
			if (unitName == null) {
				throw new IllegalArgumentException("the field " + name + " has a unit selector: give the unit");
			}
			Unit unit = Questions.unit(model.getUnitGroup(), unitName);
			if (selector.getSelectedUnit() != unit) {
				selector.setSelectedUnit(unit);
			}
		} else if (unitName != null && !model.getCurrentUnit().getUnit().equals(unitName)) {
			throw new IllegalArgumentException("the field " + name + " shows " + model.getCurrentUnit().getUnit()
					+ ", not " + unitName + " (it has no unit selector)");
		}
		String text = Questions.string(value, "text");
		double typed;
		try {
			typed = model.getCurrentUnit().fromUnit(new ExpressionParser().parse(text));
		} catch (InvalidExpressionException e) {
			throw new IllegalArgumentException("the field " + name + " does not take '" + text + "'", e);
		}
		if (typed == model.getValue()) {
			throw new IllegalStateException("the field " + name + " shows that value already: it would check nothing");
		}
		spinner.getModel().setValue(text);
		return typed;
	}

	/** A check box set to @p checked by a click; it must be enabled, shown and in the other state. */
	static void check(JCheckBox box, boolean checked, String name) {
		if (!box.isEnabled() || !box.isShowing()) {
			throw new IllegalStateException("the check box " + name + " is disabled or not shown");
		}
		if (box.isSelected() == checked) {
			throw new IllegalStateException("the check box " + name + " is " + checked + " already");
		}
		box.doClick(0);
	}

	/** The texts and the check boxes of a JOptionPane's message (a string, an array of parts or a panel). */
	static void messageParts(Object message, JsonArray texts, List<JCheckBox> boxes) {
		if (message instanceof Object[] parts) {
			for (Object part : parts) {
				messageParts(part, texts, boxes);
			}
		} else if (message instanceof JCheckBox box) {
			boxes.add(box);
		} else if (message instanceof JLabel label) {
			texts.add(label.getText());
		} else if (message instanceof java.awt.Container container) {
			for (Component c : container.getComponents()) {
				messageParts(c, texts, boxes);
			}
		} else if (message != null) {
			texts.add(String.valueOf(message));
		}
	}

	/** The texts of an option pane's standard buttons by their answers' names. */
	static Map<String, String> optionButtons(String... names) {
		Map<String, String> buttons = new LinkedHashMap<>();
		for (String name : names) {
			buttons.put(name, UIManager.getString("OptionPane." + name + "ButtonText", java.util.Locale.getDefault()));
		}
		return buttons;
	}

	// ------------------------------------------------------------------ JOptionPane

	/**
	 * A question or message of JOptionPane, answered with {"button": one of @p buttons' names}; recorded as v3 records
	 * its confirmations: {"question": "confirm", "title", "message", "checkBoxes", "buttons"}.
	 */
	Pending confirm(String name, JsonObject answer, Map<String, String> buttons) {
		if (answer == null) {
			throw new IllegalArgumentException(name + ": the answer is missing");
		}
		return new Pending(name, d -> confirm(d, answer, buttons));
	}

	private void confirm(JDialog dialog, JsonObject answer, Map<String, String> buttons) {
		List<JOptionPane> panes = Questions.of(dialog, JOptionPane.class);
		if (panes.isEmpty()) {
			throw new IllegalStateException("not a question or message: " + dialog.getTitle());
		}
		JOptionPane pane = panes.get(0);
		Questions.members(answer, Set.of("button"), Set.of("button"));
		JsonObject question = new JsonObject();
		question.addProperty("question", "confirm");
		question.addProperty("title", dialog.getTitle());
		JsonArray message = new JsonArray();
		List<JCheckBox> boxes = new ArrayList<>();
		messageParts(pane.getMessage(), message, boxes);
		question.add("message", message);
		JsonArray boxTexts = new JsonArray();
		boxes.forEach(b -> boxTexts.add(b.getText()));
		question.add("checkBoxes", boxTexts);
		JsonArray buttonTexts = new JsonArray();
		for (JButton b : Questions.of(dialog, JButton.class)) {
			buttonTexts.add(b.getText());
		}
		question.add("buttons", buttonTexts);
		asked.add(question);
		String button = Questions.string(answer, "button");
		if (!buttons.containsKey(button)) {
			throw new IllegalArgumentException("the question's buttons are " + buttons.keySet() + ", not " + button);
		}
		Questions.click(dialog, buttons.get(button));
	}

	// ------------------------------------------------------------------ the colour chooser

	/**
	 * The colour chooser of a ColorChooserButton (JColorChooser.createDialog: "Select color", live updates of the
	 * button): {"rgb": [r, g, b] (optional: the colour chosen, opaque, as a swatch or the chooser's fields give it),
	 * "button": "ok" | "cancel"}. The question records the chooser's colour as it opened ([r, g, b, a]) and as the
	 * answer left it.
	 */
	Pending colorChooser(JsonObject answer) {
		if (answer == null) {
			throw new IllegalArgumentException("the colour chooser's answer is missing");
		}
		return new Pending("the answer to the colour chooser", d -> color(d, answer));
	}

	private void color(JDialog dialog, JsonObject answer) {
		List<JColorChooser> choosers = Questions.of(dialog, JColorChooser.class);
		if (choosers.size() != 1) {
			throw new IllegalStateException("not a colour chooser: " + dialog.getTitle());
		}
		Questions.members(answer, Set.of("button"), Set.of("rgb", "button"));
		JColorChooser chooser = choosers.get(0);
		JsonObject question = new JsonObject();
		question.addProperty("question", "color");
		question.addProperty("title", dialog.getTitle());
		question.add("color", rgba(chooser.getColor()));
		asked.add(question);
		if (answer.has("rgb")) {
			Color color = rgb(answer);
			if (color.equals(chooser.getColor())) {
				throw new IllegalStateException("the colour chooser shows " + answer.get("rgb") + " already");
			}
			chooser.setColor(color);
		}
		JsonObject answered = new JsonObject();
		answered.add("color", rgba(chooser.getColor()));
		question.add("answered", answered);
		String key = switch (Questions.string(answer, "button")) {
			case "ok" -> "ColorChooser.okText";
			case "cancel" -> "ColorChooser.cancelText";
			default -> throw new IllegalArgumentException("the colour chooser's buttons are ok and cancel");
		};
		Questions.click(dialog, UIManager.getString(key, java.util.Locale.getDefault()));
	}

	// ------------------------------------------------------------------ the scale dialog

	/**
	 * The scale dialog (ScaleDialog) over @p selection (the components it was given): {"scope": "rocket" |
	 * "subselection" | "selection" (the "Scale:" item), "multiplier": typed (the "Scaling to apply" field, with its
	 * unit selector), "from": typed, "to": typed (Scale from ... to, with their unit selectors), "scaleMass": the box
	 * "Update explicit mass values", "scaleOffsets": the box "Scale component offsets", "button": "scale" | "cancel"},
	 * every member but the button optional and applied in this order; each must change what the dialog shows.
	 * <p>
	 * OpenRocket bug 71 (the initial "Scale from" of none or several components is the last symmetric component's
	 * diameter): the fix is made in the dialog before it is recorded, "Scale from" and "to" set to the largest diameter
	 * (QtRocket's DesignScaling::initialSize()), and listed in toolFixes where it differs. Refused at Scale (QtRocket's
	 * result differs): a multiplier of 100 % (bug 69: OpenRocket marks the design modified), a trapezoidal fin set (bug
	 * 67: its tab) or a tube fin set (bug 72: not scaled) among the scaled components, and override masses or centres of
	 * gravity among them while "Update explicit mass values" is on and "Scale component offsets" off (bug 70).
	 */
	Pending scaleDialog(JsonObject answer, List<RocketComponent> selection) {
		if (answer == null) {
			throw new IllegalArgumentException("the scale dialog's answer is missing");
		}
		return new Pending("the answer to the scale dialog", d -> scale(d, answer, selection));
	}

	@SuppressWarnings("unchecked")
	private void scale(JDialog d, JsonObject answer, List<RocketComponent> selection) {
		if (!(d instanceof ScaleDialog dialog)) {
			throw new IllegalStateException("not the scale dialog: " + d.getTitle());
		}
		Questions.members(answer, Set.of("button"),
				Set.of("scope", "multiplier", "from", "to", "scaleMass", "scaleOffsets", "button"));
		JComboBox<String> scope = (JComboBox<String>) Reflection.get(ScaleDialog.class, dialog, "selectionOption");
		JCheckBox mass = (JCheckBox) Reflection.get(ScaleDialog.class, dialog, "scaleMassValues");
		JCheckBox offsets = (JCheckBox) Reflection.get(ScaleDialog.class, dialog, "scaleOffsets");
		DoubleModel multiplier = (DoubleModel) Reflection.get(ScaleDialog.class, dialog, "multiplier");
		DoubleModel from = (DoubleModel) Reflection.get(ScaleDialog.class, dialog, "fromField");
		DoubleModel to = (DoubleModel) Reflection.get(ScaleDialog.class, dialog, "toField");

		// OpenRocket bug 71: QtRocket's initial size for none or several components, the largest diameter.
		if (selection.size() != 1) {
			double fixed = largestDiameter();
			if (fixed != from.getValue()) {
				from.setValue(fixed);
				addToolFix(71, "the scale dialog's Scale from and to start at the largest diameter of the rocket's"
						+ " symmetric components (OpenRocket: the last one's)");
			}
		}

		JsonObject question = question("scale", dialog.getTitle(),
				scaleState(dialog, scope, mass, offsets, multiplier, from, to));
		asked.add(question);

		if (answer.has("scope")) {
			String id = Questions.string(answer, "scope");
			int index = SCALE_SCOPES.indexOf(id);
			if (index < 0) {
				throw new IllegalArgumentException("a scope is one of " + SCALE_SCOPES + ", not " + id);
			}
			String text = scopeText(id);
			boolean offered = false;
			for (int i = 0; i < scope.getItemCount(); i++) {
				offered |= text.equals(scope.getItemAt(i));
			}
			if (!offered) {
				throw new IllegalStateException("the scale dialog offers no scope " + id);
			}
			if (text.equals(scope.getSelectedItem())) {
				throw new IllegalStateException("the scale dialog's scope is " + id + " already");
			}
			scope.setSelectedItem(text);
		}
		if (answer.has("multiplier")) {
			type(dialog, multiplier, answer.getAsJsonObject("multiplier"), "multiplier");
		}
		if (answer.has("from")) {
			type(dialog, from, answer.getAsJsonObject("from"), "from");
		}
		if (answer.has("to")) {
			type(dialog, to, answer.getAsJsonObject("to"), "to");
		}
		if (answer.has("scaleMass")) {
			check(mass, answer.get("scaleMass").getAsBoolean(), "scaleMass");
		}
		if (answer.has("scaleOffsets")) {
			check(offsets, answer.get("scaleOffsets").getAsBoolean(), "scaleOffsets");
		}
		JsonObject answered = scaleState(dialog, scope, mass, offsets, multiplier, from, to);
		question.add("answered", answered);

		switch (Questions.string(answer, "button")) {
			case "scale" -> {
				String chosen = scopeId((String) scope.getSelectedItem());
				requireScaleWithoutBug(chosen, selection, multiplier.getValue(), mass.isEnabled() && mass.isSelected(),
						offsets.isSelected());
				button(dialog, trans.get("ScaleDialog.button.scale")).doClick(0);
				scaledScope = chosen;
			}
			case "cancel" -> button(dialog, trans.get("button.cancel")).doClick(0);
			default -> throw new IllegalArgumentException("the scale dialog's buttons are scale and cancel");
		}
	}

	/** The scale dialog's state: its scopes, the scope, the values (SI) and the two boxes. */
	private static JsonObject scaleState(ScaleDialog dialog, JComboBox<String> scope, JCheckBox mass,
			JCheckBox offsets, DoubleModel multiplier, DoubleModel from, DoubleModel to) {
		JsonObject state = new JsonObject();
		JsonArray scopes = new JsonArray();
		for (int i = 0; i < scope.getItemCount(); i++) {
			scopes.add(scopeId(scope.getItemAt(i)));
		}
		state.add("scopes", scopes);
		state.addProperty("scope", scopeId((String) scope.getSelectedItem()));
		state.addProperty("multiplier", Double.toString(multiplier.getValue()));
		state.addProperty("from", Double.toString(from.getValue()));
		state.addProperty("to", Double.toString(to.getValue()));
		state.addProperty("massEnabled", mass.isEnabled());
		state.addProperty("scaleMass", mass.isSelected());
		state.addProperty("scaleOffsets", offsets.isSelected());
		return state;
	}

	private static String scopeText(String id) {
		return switch (id) {
			case "rocket" -> trans.get("ScaleDialog.lbl.scaleRocket");
			case "subselection" -> trans.get("ScaleDialog.lbl.scaleSubselection");
			case "selection" -> trans.get("ScaleDialog.lbl.scaleSelection");
			default -> throw new IllegalArgumentException("no scope " + id);
		};
	}

	private static String scopeId(String text) {
		for (String id : SCALE_SCOPES) {
			if (scopeText(id).equals(text)) {
				return id;
			}
		}
		throw new IllegalStateException("the scale dialog has an unknown scope " + text);
	}

	/** The undo text of a scale with the scope @p id (ScaleDialog.doScale()'s startUndo). */
	static String scaleUndoText(String id) {
		return switch (id) {
			case "rocket" -> trans.get("ScaleDialog.undo.scaleRocket");
			case "subselection" -> trans.get("ScaleDialog.undo.scaleComponents");
			case "selection" -> trans.get("ScaleDialog.undo.scaleComponent");
			default -> throw new IllegalArgumentException("no scope " + id);
		};
	}

	/**
	 * QtRocket's "Scale from" for none or several components (DesignScaling::initialSize(), OpenRocket bug 71 fixed):
	 * the largest diameter (twice the larger of the fore and aft radius) of the rocket's symmetric components, or the
	 * default size rounded in the default length unit when it is below 1 mm.
	 */
	private double largestDiameter() {
		double size = 0;
		for (RocketComponent c : document.getRocket()) {
			if (c instanceof SymmetricComponent s) {
				size = MathUtil.max(size, MathUtil.max(s.getForeRadius() * 2, s.getAftRadius() * 2));
			}
		}
		if (size < 0.001) {
			Unit unit = UnitGroup.UNITS_LENGTH.getDefaultUnit();
			size = unit.fromUnit(unit.round(unit.toUnit(0.1)));
		}
		return size;
	}

	/** Refuses a Scale whose result in QtRocket differs from OpenRocket's (bugs 67, 69, 70 and 72). */
	private void requireScaleWithoutBug(String scope, List<RocketComponent> selection, double multiplier,
			boolean scaleMass, boolean scaleOffsets) {
		if (MathUtil.equals(multiplier, 1.0)) {
			throw new IllegalStateException("bug 69: OpenRocket's scale by 100 % marks the design modified (QtRocket's"
					+ " does nothing)");
		}
		List<RocketComponent> scaled = new ArrayList<>();
		switch (scope) {
			case "rocket" -> document.getRocket().forEach(scaled::add);
			case "subselection" -> {
				for (RocketComponent c : selection) {
					c.forEach(k -> {
						if (!scaled.contains(k)) {
							scaled.add(k);
						}
					});
				}
			}
			default -> scaled.addAll(selection);
		}
		for (RocketComponent c : scaled) {
			if (c instanceof TrapezoidFinSet) {
				throw new IllegalStateException("bug 67: OpenRocket's scale moves the tab of the trapezoidal fin set "
						+ c.getName());
			}
			if (c instanceof TubeFinSet) {
				throw new IllegalStateException("bug 72: OpenRocket does not scale the tube fin set " + c.getName());
			}
			if (scaleMass && !scaleOffsets && (c.isMassOverridden() || c.isCGOverridden())) {
				throw new IllegalStateException("bug 70: OpenRocket scales the overrides of " + c.getName()
						+ " only with the offsets");
			}
		}
	}

	// ------------------------------------------------------------------ the custom material dialog

	/**
	 * The custom material dialog (CustomMaterialDialog): {"name": the name field's text, "type": "BULK" | "SURFACE" |
	 * "LINE" (only where the dialog has the type box), "density": typed, "shearModulus": typed, "group": the group's
	 * database name ("Custom", "Plastics", ...), "addToDatabase": the box "Add material to database", "button": "ok" |
	 * "cancel"}, every member but the button optional and applied in this order; each must change what the dialog
	 * shows. Refused at OK (QtRocket's result differs): an empty name (bug 78: OpenRocket accepts it), a shear modulus
	 * below OpenRocket's minimum (bug 79) and a material equal to one of the application's (bug 75: OpenRocket flags
	 * the shared instance).
	 */
	Pending customMaterial(JsonObject answer) {
		if (answer == null) {
			throw new IllegalArgumentException("the custom material dialog's answer is missing");
		}
		return new Pending("the answer to the custom material dialog", d -> customMaterial(d, answer));
	}

	@SuppressWarnings("unchecked")
	private void customMaterial(JDialog d, JsonObject answer) {
		if (!(d instanceof CustomMaterialDialog dialog)) {
			throw new IllegalStateException("not the custom material dialog: " + d.getTitle());
		}
		Questions.members(answer, Set.of("button"),
				Set.of("name", "type", "density", "shearModulus", "group", "addToDatabase", "button"));
		JsonObject heading = new JsonObject();
		JsonArray labels = new JsonArray();
		for (JLabel label : Questions.of(dialog, JLabel.class)) {
			if (label.getText() != null && label.getText().startsWith("<html>")) {
				labels.add(label.getText());
			}
		}
		heading.add("headings", labels);
		customMaterialState(dialog).entrySet().forEach(e -> heading.add(e.getKey(), e.getValue()));
		JsonObject question = question("customMaterial", dialog.getTitle(), heading);
		asked.add(question);

		JTextField name = (JTextField) Reflection.get(CustomMaterialDialog.class, dialog, "nameField");
		JComboBox<Material.Type> typeBox = (JComboBox<Material.Type>) Reflection.get(CustomMaterialDialog.class, dialog,
				"typeBox");
		if (answer.has("name")) {
			String text = Questions.string(answer, "name");
			if (text.equals(name.getText())) {
				throw new IllegalStateException("the name field shows " + text + " already");
			}
			name.setText(text);
		}
		if (answer.has("type")) {
			if (typeBox == null) {
				throw new IllegalStateException("the dialog has no type box (the type is the material's)");
			}
			Material.Type type = Material.Type.valueOf(Questions.string(answer, "type"));
			if (type == Material.Type.CUSTOM || typeBox.getSelectedItem() == type) {
				throw new IllegalStateException("the type box offers no " + type + " or shows it already");
			}
			typeBox.setSelectedItem(type);
		}
		if (answer.has("density")) {
			DoubleModel density = (DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "density");
			type(dialog, density, answer.getAsJsonObject("density"), "density");
		}
		if (answer.has("shearModulus")) {
			DoubleModel shear = (DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "shearModulus");
			double minimum = (Double) Reflection.get(DoubleModel.class, shear, "minValue");
			double typed = type(dialog, shear, answer.getAsJsonObject("shearModulus"), "shearModulus");
			if (typed < minimum) {
				throw new IllegalStateException("bug 79: OpenRocket's shear modulus field takes nothing below "
						+ minimum + " Pa (QtRocket's takes 0)");
			}
		}
		if (answer.has("group")) {
			JComboBox<MaterialGroup> groupBox = (JComboBox<MaterialGroup>) Reflection.get(CustomMaterialDialog.class,
					dialog, "groupBox");
			String group = Questions.string(answer, "group");
			MaterialGroup found = null;
			for (int i = 0; i < groupBox.getItemCount(); i++) {
				if (groupBox.getItemAt(i).getDatabaseString().equals(group)) {
					found = groupBox.getItemAt(i);
				}
			}
			if (found == null || groupBox.getSelectedItem() == found) {
				throw new IllegalStateException("the group box offers no " + group + " or shows it already");
			}
			groupBox.setSelectedItem(found);
		}
		if (answer.has("addToDatabase")) {
			JCheckBox add = (JCheckBox) Reflection.get(CustomMaterialDialog.class, dialog, "addBox");
			if (add == null) {
				throw new IllegalStateException("the dialog has no box \"Add material to database\"");
			}
			check(add, answer.get("addToDatabase").getAsBoolean(), "addToDatabase");
		}
		question.add("answered", customMaterialState(dialog));
		switch (Questions.string(answer, "button")) {
			case "ok" -> {
				requireCustomMaterialWithoutBug(dialog, name.getText().trim());
				button(dialog, trans.get("dlg.but.ok")).doClick(0);
			}
			case "cancel" -> button(dialog, trans.get("dlg.but.cancel")).doClick(0);
			default -> throw new IllegalArgumentException("the custom material dialog's buttons are ok and cancel");
		}
	}

	/** Refuses an OK whose material QtRocket makes otherwise (bugs 75 and 78). */
	@SuppressWarnings("unchecked")
	private static void requireCustomMaterialWithoutBug(CustomMaterialDialog dialog, String name) {
		if (name.isEmpty()) {
			throw new IllegalStateException("bug 78: OpenRocket takes a material without a name (QtRocket's OK is"
					+ " disabled)");
		}
		JComboBox<Material.Type> typeBox = (JComboBox<Material.Type>) Reflection.get(CustomMaterialDialog.class, dialog,
				"typeBox");
		Material original = (Material) Reflection.get(CustomMaterialDialog.class, dialog, "originalMaterial");
		Material.Type type = typeBox != null ? (Material.Type) typeBox.getSelectedItem() : original.getType();
		double density = ((DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "density")).getValue();
		DoubleModel shearModel = (DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "shearModulus");
		double shear = shearModel != null ? shearModel.getValue() : 0.0;
		String localized = trans.get("material", name);
		for (Material m : Databases.getDatabase(type)) {
			if (m.getName().equalsIgnoreCase(localized) && MathUtil.equals(m.getDensity(), density)
					&& MathUtil.equals(m.getInPlaneShearModulus(), shear)) {
				throw new IllegalStateException("bug 75: the material equals the application's " + m.getName()
						+ ", whose shared instance OpenRocket's dialog flags");
			}
		}
	}

	/** The custom material dialog's fields. */
	@SuppressWarnings("unchecked")
	private static JsonObject customMaterialState(CustomMaterialDialog dialog) {
		JsonObject state = new JsonObject();
		state.addProperty("name", ((JTextField) Reflection.get(CustomMaterialDialog.class, dialog, "nameField"))
				.getText());
		JComboBox<Material.Type> typeBox = (JComboBox<Material.Type>) Reflection.get(CustomMaterialDialog.class, dialog,
				"typeBox");
		Material original = (Material) Reflection.get(CustomMaterialDialog.class, dialog, "originalMaterial");
		if (typeBox != null) {
			state.addProperty("type", ((Material.Type) typeBox.getSelectedItem()).name());
			JsonArray types = new JsonArray();
			for (int i = 0; i < typeBox.getItemCount(); i++) {
				types.add(typeBox.getItemAt(i).name());
			}
			state.add("types", types);
		} else {
			state.addProperty("type", original.getType().name());
		}
		DoubleModel density = (DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "density");
		state.addProperty("density", Double.toString(density.getValue()));
		state.addProperty("densityUnit", density.getCurrentUnit().getUnit());
		DoubleModel shear = (DoubleModel) Reflection.get(CustomMaterialDialog.class, dialog, "shearModulus");
		state.addProperty("shearModulus", Double.toString(shear.getValue()));
		state.addProperty("shearModulusUnit", shear.getCurrentUnit().getUnit());
		JComboBox<MaterialGroup> groupBox = (JComboBox<MaterialGroup>) Reflection.get(CustomMaterialDialog.class,
				dialog, "groupBox");
		state.addProperty("group", ((MaterialGroup) groupBox.getSelectedItem()).getDatabaseString());
		JCheckBox add = (JCheckBox) Reflection.get(CustomMaterialDialog.class, dialog, "addBox");
		state.add("addToDatabase", add == null ? JsonNull.INSTANCE : new JsonPrimitive(add.isSelected()));
		return state;
	}

	// ------------------------------------------------------------------ the file choosers

	/**
	 * The file chooser of a texture's Select file (DecalModel.promptForFileSelection()): {"file": a path relative to
	 * the repository, "button": "open"} (the file selected and approved) or {"button": "cancel"}; recorded as v3
	 * records its file choosers ({"question": "openFile", "title", "file"}).
	 */
	Pending openFile(JsonObject answer) {
		if (answer == null) {
			throw new IllegalArgumentException("the file chooser's answer is missing");
		}
		return new Pending("the answer to the file chooser", d -> openFile(d, answer));
	}

	private void openFile(JDialog dialog, JsonObject answer) {
		JFileChooser chooser = chooser(dialog);
		JsonObject question = new JsonObject();
		question.addProperty("question", "openFile");
		question.addProperty("title", dialog.getTitle());
		asked.add(question);
		switch (Questions.string(answer, "button")) {
			case "cancel" -> {
				Questions.members(answer, Set.of("button"), Set.of("button"));
				chooser.cancelSelection();
			}
			case "open" -> {
				Questions.members(answer, Set.of("button", "file"), Set.of("button", "file"));
				Path file = repositoryFile(Questions.string(answer, "file"));
				question.addProperty("file", Questions.string(answer, "file"));
				if (chooser.getFileFilter() != null && !chooser.getFileFilter().accept(file.toFile())) {
					throw new IllegalStateException("the chooser's filter " + chooser.getFileFilter().getDescription()
							+ " does not show " + file.getFileName());
				}
				chooser.setSelectedFile(file.toFile());
				chooser.approveSelection();
			}
			default -> throw new IllegalArgumentException("a file chooser's buttons are open and cancel");
		}
	}

	/**
	 * The save chooser of Save decal images (SaveFileChooser.configureForTargets(): one decal, a file; several, a
	 * directory), over the run's export directory (an empty directory beside the run's saves, which a user opens in the
	 * chooser first): {"file": a file name, typed, "button": "save"} (the file in the export directory), {"directory":
	 * "." (the export directory itself) or the name of a directory in it, "button": "open"} (the directory, which must
	 * exist: SaveFileChooser.approveSelection() refuses another) or {"button": "cancel"}. The question records the mode
	 * ("file" or "directory") and, for a file, the name the chooser proposes.
	 */
	Pending saveChooser(JsonObject answer) {
		if (answer == null) {
			throw new IllegalArgumentException("the save chooser's answer is missing");
		}
		return new Pending("the answer to the save chooser", d -> saveChooser(d, answer));
	}

	private void saveChooser(JDialog dialog, JsonObject answer) {
		JFileChooser chooser = chooser(dialog);
		boolean directories = chooser.getFileSelectionMode() == JFileChooser.DIRECTORIES_ONLY;
		JsonObject question = new JsonObject();
		question.addProperty("question", "saveFile");
		question.addProperty("title", dialog.getTitle());
		question.addProperty("mode", directories ? "directory" : "file");
		if (!directories) {
			question.addProperty("proposed", chooser.getSelectedFile() == null ? null
					: chooser.getSelectedFile().getName());
		}
		asked.add(question);
		switch (Questions.string(answer, "button")) {
			case "cancel" -> {
				Questions.members(answer, Set.of("button"), Set.of("button"));
				chooser.cancelSelection();
			}
			case "save" -> {
				if (directories) {
					throw new IllegalArgumentException("the chooser asks for a directory: {\"directory\", \"button\":"
							+ " \"open\"}");
				}
				Questions.members(answer, Set.of("button", "file"), Set.of("button", "file"));
				String name = Questions.string(answer, "file");
				if (name.isEmpty() || name.contains("/") || name.contains("\\") || name.equals(".")
						|| name.equals("..")) {
					throw new IllegalArgumentException("the save chooser's file is a name in the export directory: "
							+ name);
				}
				question.addProperty("file", name);
				// The export directory opened in the chooser, the name typed into its field, Save clicked.
				chooser.setCurrentDirectory(exportDirectory.toFile());
				chooser.setSelectedFile(new File(chooser.getCurrentDirectory(), name));
				chooser.approveSelection();
			}
			case "open" -> {
				if (!directories) {
					throw new IllegalArgumentException("the chooser asks for a file: {\"file\", \"button\": \"save\"}");
				}
				Questions.members(answer, Set.of("button", "directory"), Set.of("button", "directory"));
				String name = Questions.string(answer, "directory");
				File directory;
				if (name.equals(".")) {
					// The export directory itself, selected in its parent.
					chooser.setCurrentDirectory(exportDirectory.toFile().getParentFile());
					directory = new File(chooser.getCurrentDirectory(), exportDirectory.toFile().getName());
				} else {
					if (name.isEmpty() || name.contains("/") || name.contains("\\") || name.equals("..")) {
						throw new IllegalArgumentException("the save chooser's directory is \".\" (the export"
								+ " directory) or a directory's name in it: " + name);
					}
					chooser.setCurrentDirectory(exportDirectory.toFile());
					directory = new File(chooser.getCurrentDirectory(), name);
				}
				if (!directory.isDirectory()) {
					throw new IllegalArgumentException("the chooser shows no directory " + name + " (a user picks an"
							+ " existing one)");
				}
				question.addProperty("directory", name);
				chooser.setSelectedFile(directory);
				chooser.approveSelection();
			}
			default -> throw new IllegalArgumentException("the save chooser's buttons are save (open) and cancel");
		}
	}

	private static JFileChooser chooser(JDialog dialog) {
		List<JFileChooser> choosers = Questions.of(dialog, JFileChooser.class);
		if (choosers.size() != 1) {
			throw new IllegalStateException("not a file chooser: " + dialog.getTitle());
		}
		return choosers.get(0);
	}

	/** The file @p name names, a relative path below the repository that exists. */
	private Path repositoryFile(String name) {
		Path relative = Path.of(name);
		if (relative.isAbsolute() || relative.normalize().startsWith("..") || !relative.normalize().equals(relative)) {
			throw new IllegalArgumentException("a file of an answer is a relative path below the repository: " + name);
		}
		Path file = repository.resolve(relative).toAbsolutePath().normalize();
		if (!Files.isRegularFile(file)) {
			throw new IllegalArgumentException("no file " + name + " in the repository");
		}
		return file;
	}

	/** The relative path of @p file below the export directory, with '/' separators. */
	String exportName(File file) {
		Path relative = exportDirectory.toAbsolutePath().normalize().relativize(file.toPath().toAbsolutePath().normalize());
		List<String> parts = new ArrayList<>();
		relative.forEach(p -> parts.add(p.toString()));
		return String.join("/", parts);
	}

	/** The repository the texture files are relative to. */
	Path repository() {
		return repository;
	}

	/** Reads a JSON member that may be null. */
	static String optionalString(JsonObject object, String key) {
		JsonElement element = object.get(key);
		return element == null || element.isJsonNull() ? null : element.getAsString();
	}
}
