package info.qtrocket.guireference;

import java.awt.Component;
import java.util.ArrayList;
import java.util.List;
import java.util.Set;

import javax.swing.JButton;
import javax.swing.JSpinner;
import javax.swing.JToggleButton;
import javax.swing.SpinnerModel;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisDialog;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisGeneralPanel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;

/**
 * The component analysis' conditions of a version 6 scenario (Milestone 7, plan sections 14.3 and 14.6 "Interop"):
 * Tools &gt; Component analysis (BasicFrame.java:826: ComponentAnalysisDialog.showDialog(document, rocketpanel), the
 * application's one modeless dialog over the design view), its General tab's conditions set and the dialog closed, all
 * in one step. The General tab hands its conditions to the design view (CAParameters' listener, RocketPanel's
 * onThetaChanged() ... onRollRateChanged(): setCPTheta(), which also turns the figure to the wind direction, setCPAOA(),
 * setCPMach(), setCPRoll()) and keeps them there after the close (ComponentAnalysisGeneralPanel.java:546-560: the
 * dialog's windowClosed removes the listener, "keep the current analysis conditions in the design view"), which the
 * record's "cpConditions" and "figureRotation" hold.
 * <p>
 * The General tab opens with Worst on (ComponentAnalysisGeneralPanel.java:156-157), whose wind direction is the worst
 * CP's, last-bit noise for a design whose CP is the same in every direction (QtRocket's Worst opens 10 of the 16
 * examples at another direction than OpenRocket's): no record holds the wind direction while Worst is on (the question
 * leaves the field Theta out of the dialog as it opened), and the step's answer types the conditions before the dialog
 * closes. No plot, no export (bugs 127 to 135 meet neither).
 * <p>
 * Every method runs on the event dispatch thread.
 */
final class ComponentAnalysisConditions {

	private static final Translator trans = Application.getTranslator();

	/** The General tab's conditions by their DoubleModels' properties (CAParameters' setters), in the tab's order. */
	static final List<String> FIELDS = List.of("Theta", "AOA", "Mach", "RollRate");

	private ComponentAnalysisConditions() {
	}

	/**
	 * Tools &gt; Component analysis over @p rocketPanel, the dialog answered with @p answer and closed: {"edits":
	 * [{"worst": the Worst toggle clicked into that state} | {"field": a condition's property ("Theta" the wind
	 * direction, "AOA" the angle of attack, "Mach" the Mach number, "RollRate" the roll rate), "text": the text typed
	 * into its spinner and committed, "unit": the unit chosen in its unit selector first}, ...], "button": "close"},
	 * each edit changing what the dialog shows (a typed wind direction turns Worst off by itself: the slider's change
	 * listener, ComponentAnalysisGeneralPanel.java:164-170). The question records the General tab as the dialog opened
	 * and as the answer left it ("answered"), the wind direction only while Worst is off.
	 */
	static JsonObject run(OpenRocketDocument document, RocketPanel rocketPanel, JsonObject answer) {
		Questions.members(answer, Set.of("button"), Set.of("edits", "button"));
		if (Reflection.get(ComponentAnalysisDialog.class, null, "singletonDialog") != null) {
			throw new IllegalStateException("a component analysis dialog is open already");
		}
		ComponentAnalysisDialog.showDialog(document, rocketPanel);
		SimulationQuestions.flushQueue();
		ComponentAnalysisDialog dialog = (ComponentAnalysisDialog) Reflection.get(ComponentAnalysisDialog.class, null,
				"singletonDialog");
		if (dialog == null || !dialog.isVisible()) {
			throw new IllegalStateException("the component analysis dialog did not open");
		}
		try {
			ComponentAnalysisGeneralPanel general = generalPanel(dialog);
			JsonObject question = DesignQuestions.question("componentAnalysis", dialog.getTitle(), state(general));
			if (answer.has("edits")) {
				JsonArray edits = answer.getAsJsonArray("edits");
				for (int i = 0; i < edits.size(); i++) {
					try {
						edit(general, edits.get(i).getAsJsonObject());
					} catch (RuntimeException e) {
						throw new IllegalStateException("edit " + i + " of the component analysis dialog failed: "
								+ edits.get(i), e);
					}
					SimulationQuestions.flushQueue();
				}
			}
			question.add("answered", state(general));
			if (!"close".equals(Questions.string(answer, "button"))) {
				throw new IllegalArgumentException("the component analysis dialog is closed with close");
			}
			requireTypedConditions(general, rocketPanel, answer);
			// ComponentAnalysisDialog.java:76-82: Close disposes the dialog (its windowClosed handlers run next).
			closeButton(dialog).doClick(0);
			SimulationQuestions.flushQueue();
			if (dialog.isVisible() || Reflection.get(ComponentAnalysisDialog.class, null, "singletonDialog") != null) {
				throw new IllegalStateException("Close left the component analysis dialog open");
			}
			return question;
		} finally {
			if (dialog.isVisible()) {
				dialog.dispose();
				SimulationQuestions.flushQueue();
			}
		}
	}

	/**
	 * The design view keeps the conditions the dialog last handed it: the step leaves none of the Worst toggle's (its
	 * wind direction is last-bit noise, see the class comment). Before Close, Worst must be off and the answer must have
	 * typed the wind direction, and the design view's four conditions must be the General tab's exactly (RocketPanel's
	 * setters ignore a value within MathUtil.EPSILON of the one they hold, so that a typed wind direction that close to
	 * the worst one would leave the worst one).
	 */
	private static void requireTypedConditions(ComponentAnalysisGeneralPanel general, RocketPanel rocketPanel,
			JsonObject answer) {
		if (worstToggle(general).isSelected()) {
			throw new IllegalStateException("Worst is on at Close: the design view would keep the worst wind"
					+ " direction, last-bit noise (turn Worst off and type the wind direction)");
		}
		boolean thetaTyped = false;
		if (answer.has("edits")) {
			for (JsonElement edit : answer.getAsJsonArray("edits")) {
				thetaTyped |= "Theta".equals(Questions.string(edit.getAsJsonObject(), "field"));
			}
		}
		if (!thetaTyped) {
			throw new IllegalStateException("the wind direction was not typed: the design view would keep the worst"
					+ " one, last-bit noise");
		}
		double[] panel = { rocketPanel.getCPTheta(), rocketPanel.getCPAOA(), rocketPanel.getCPMach(),
				rocketPanel.getCPRoll() };
		for (int i = 0; i < FIELDS.size(); i++) {
			double value = Questions.spinnerModel(spinner(general, FIELDS.get(i))).getValue();
			if (Double.doubleToLongBits(panel[i]) != Double.doubleToLongBits(value)
					&& !(Double.isNaN(panel[i]) && value == initialValue(FIELDS.get(i)))) {
				throw new IllegalStateException("the design view's " + FIELDS.get(i) + " is " + panel[i] + ", the"
						+ " dialog's " + value);
			}
		}
		if (rocketPanel.getFigure().getRotation() != rocketPanel.getCPTheta()) {
			throw new IllegalStateException("the figure's rotation " + rocketPanel.getFigure().getRotation()
					+ " is not the wind direction " + rocketPanel.getCPTheta());
		}
	}

	/**
	 * The value a condition the answer did not change shows (CAParameters' constructor: the angle of attack and the roll
	 * rate 0, the preferences' Mach number), which the design view then still holds as NaN (no change reached it).
	 */
	private static double initialValue(String field) {
		return switch (field) {
			case "Mach" -> Application.getPreferences().getDefaultMach();
			case "AOA", "RollRate" -> 0.0;
			default -> Double.NaN;
		};
	}

	/** The dialog's Close button (ComponentAnalysisDialog.java:76: "dlg.but.close"), exactly one, shown and enabled. */
	private static JButton closeButton(ComponentAnalysisDialog dialog) {
		JButton found = null;
		for (Component c : Questions.all(dialog.getContentPane())) {
			if (c instanceof JButton b && trans.get("dlg.but.close").equals(b.getText())) {
				if (found != null) {
					throw new IllegalStateException("the component analysis dialog has two buttons Close");
				}
				found = b;
			}
		}
		if (found == null || !found.isShowing() || !found.isEnabled()) {
			throw new IllegalStateException("the component analysis dialog's Close is not shown or disabled");
		}
		return found;
	}

	/** The dialog's General tab (ComponentAnalysisDialog.java:47-50). */
	private static ComponentAnalysisGeneralPanel generalPanel(ComponentAnalysisDialog dialog) {
		List<ComponentAnalysisGeneralPanel> panels = new ArrayList<>();
		for (Component c : Questions.all(dialog.getContentPane())) {
			if (c instanceof ComponentAnalysisGeneralPanel p) {
				panels.add(p);
			}
		}
		if (panels.size() != 1) {
			throw new IllegalStateException("the component analysis dialog has " + panels.size() + " General tabs");
		}
		return panels.get(0);
	}

	/** One edit of the General tab (see run()). */
	private static void edit(ComponentAnalysisGeneralPanel general, JsonObject edit) {
		if (edit.has("worst")) {
			Questions.members(edit, Set.of("worst"), Set.of("worst"));
			JToggleButton worst = worstToggle(general);
			boolean wanted = edit.get("worst").getAsBoolean();
			if (worst.isSelected() == wanted) {
				throw new IllegalArgumentException("Worst is " + (wanted ? "on" : "off") + " already");
			}
			if (!worst.isShowing() || !worst.isEnabled()) {
				throw new IllegalStateException("Worst is not shown or disabled");
			}
			worst.doClick(0);
			return;
		}
		Questions.members(edit, Set.of("field", "text"), Set.of("field", "text", "unit"));
		String field = Questions.string(edit, "field");
		JSpinner spinner = spinner(general, field);
		if (!spinner.isShowing() || !spinner.isEnabled()) {
			throw new IllegalStateException("the field " + field + " is not shown or disabled");
		}
		DoubleModel model = Questions.spinnerModel(spinner);
		SimulationQuestions.chooseUnit(spinner, model, Questions.string(edit, "unit"));
		String text = Questions.string(edit, "text");
		double typed = SimulationQuestions.parse(model.getCurrentUnit(), text);
		double min = (Double) Reflection.get(DoubleModel.class, model, "minValue");
		double max = (Double) Reflection.get(DoubleModel.class, model, "maxValue");
		if (typed == model.getValue()) {
			throw new IllegalArgumentException("the field " + field + " shows that value already");
		}
		if (!(typed >= min && typed <= max)) {
			throw new IllegalArgumentException("the field " + field + " takes " + min + " to " + max + " (SI), not "
					+ typed);
		}
		// The spinner's editor commits the typed text through its model (ExpressionParser in the shown unit).
		spinner.getModel().setValue(text);
		if (model.getValue() != typed) {
			throw new IllegalStateException("the field " + field + " took " + model.getValue() + ", not " + typed);
		}
	}

	private static JToggleButton worstToggle(ComponentAnalysisGeneralPanel general) {
		return (JToggleButton) Reflection.get(ComponentAnalysisGeneralPanel.class, general, "worstToggle");
	}

	/** The property of a spinner of the General tab (its DoubleModel's valueName), null for another spinner. */
	private static String property(JSpinner spinner) {
		SpinnerModel model = spinner.getModel();
		if (model.getClass().getEnclosingClass() != DoubleModel.class) {
			return null;
		}
		return (String) Reflection.get(DoubleModel.class, Questions.spinnerModel(spinner), "valueName");
	}

	/** The General tab's spinner of the condition @p field (exactly one). */
	private static JSpinner spinner(ComponentAnalysisGeneralPanel general, String field) {
		if (!FIELDS.contains(field)) {
			throw new IllegalArgumentException("the General tab has no condition " + field + " (" + FIELDS + ")");
		}
		JSpinner found = null;
		for (Component c : Questions.all(general)) {
			if (c instanceof JSpinner s && field.equals(property(s))) {
				if (found != null) {
					throw new IllegalStateException("the General tab has two fields " + field);
				}
				found = s;
			}
		}
		if (found == null) {
			throw new IllegalStateException("the General tab has no field " + field);
		}
		return found;
	}

	/**
	 * What the General tab shows of the conditions: "worst" (the Worst toggle) and "fields" (in the tab's order, each
	 * {"field": its property, "value": its model's value in SI units as Java 17's Double.toString writes it, "unit":
	 * its unit selector's unit}; the wind direction left out while Worst is on: see the class comment).
	 */
	private static JsonObject state(ComponentAnalysisGeneralPanel general) {
		JsonObject state = new JsonObject();
		boolean worst = worstToggle(general).isSelected();
		state.addProperty("worst", worst);
		JsonArray fields = new JsonArray();
		for (String field : FIELDS) {
			if (worst && field.equals("Theta")) {
				continue;
			}
			DoubleModel model = Questions.spinnerModel(spinner(general, field));
			JsonObject f = new JsonObject();
			f.addProperty("field", field);
			f.addProperty("value", Double.toString(model.getValue()));
			f.addProperty("unit", model.getCurrentUnit().getUnit());
			fields.add(f);
		}
		state.add("fields", fields);
		return state;
	}

	/**
	 * The design view's conditions of its CP (the record's "cpConditions": RocketPanel.getCPAOA(), getCPTheta(),
	 * getCPMach(), getCPRoll(), SI, Java 17's Double.toString, "NaN" for the default a condition has until the
	 * component analysis sets it: the angle of attack 0, the worst wind direction, the preferences' Mach number, the
	 * roll rate 0).
	 */
	static JsonObject cpConditions(RocketPanel rocketPanel) {
		JsonObject conditions = new JsonObject();
		conditions.addProperty("aoa", Double.toString(rocketPanel.getCPAOA()));
		conditions.addProperty("theta", Double.toString(rocketPanel.getCPTheta()));
		conditions.addProperty("mach", Double.toString(rocketPanel.getCPMach()));
		conditions.addProperty("rollRate", Double.toString(rocketPanel.getCPRoll()));
		return conditions;
	}

	/** The design view's figure's rotation (the record's "figureRotation": RocketFigure.getRotation(), radians). */
	static String figureRotation(RocketPanel rocketPanel) {
		return Double.toString(rocketPanel.getFigure().getRotation());
	}

	/** Forgets the component analysis dialog a run left (its static singleton and retained settings). */
	static void reset() {
		ComponentAnalysisDialog.hideDialog();
	}
}
