package info.qtrocket.guireference;

import java.text.ParseException;
import java.util.List;
import java.util.Set;

import javax.swing.JButton;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFormattedTextField;
import javax.swing.JSpinner;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.table.TableModel;

import com.google.gson.JsonArray;
import com.google.gson.JsonNull;
import com.google.gson.JsonObject;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.openrocket.OpenRocketSaver;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.UncertaintySpec;
import info.openrocket.swing.gui.simulation.LandingDispersionDialog;

/**
 * The Monte Carlo settings of a version 6 scenario (Milestone 7, plan section 14.6 "Interop"): the Flight simulations
 * tab's Monte Carlo action on the selected simulation (SimulationPanel.landingDispersion(), SimulationPanel.java:610-619:
 * OpenRocket's LandingDispersionDialog, APPLICATION_MODAL, on its setup card), answered from inside its modal loop and
 * closed without a run. Close keeps the settings as Java's Close keeps them (LandingDispersionDialog.closeDialog():
 * the settings read, and stored into the simulation when they differ from those the dialog last stored,
 * persistSettings()). No analysis runs: no result, no progress card (not reproducible across the programs, U-M7-2).
 * <p>
 * The dialog's seed field starts with a random seed (ThreadLocalRandom) when the simulation holds no settings: the
 * answer then types one, and no record holds the seed the dialog opened with (the question's "seed" is left out until
 * the answer typed one, unless the dialog opened over the simulation's own settings).
 * <p>
 * Every method runs on the event dispatch thread.
 */
final class MonteCarloSetup {

	/** The distributions by the saver's names (OpenRocketSaver.enumToXMLName: "normal", "uniform", "lognormal"). */
	private static MonteCarloDistribution distribution(String name) {
		for (MonteCarloDistribution d : MonteCarloDistribution.values()) {
			if (OpenRocketSaver.enumToXMLName(d).equals(name)) {
				return d;
			}
		}
		throw new IllegalArgumentException("no distribution " + name + " (normal, uniform, lognormal)");
	}

	/** The parameter of the saver's name ("windspeed", "axialdrag", ...), the parameter table's row of the same index. */
	private static MonteCarloParameter parameter(String name) {
		for (MonteCarloParameter p : MonteCarloParameter.values()) {
			if (OpenRocketSaver.enumToXMLName(p).equals(name)) {
				return p;
			}
		}
		throw new IllegalArgumentException("no Monte Carlo parameter " + name);
	}

	private MonteCarloSetup() {
	}

	/**
	 * The setup dialog @p d of the simulation @p simulation: {"runs": the text typed into the "Dispersed runs" spinner
	 * and committed (its editor's focus loss), "seed": the text typed over the "Master seed" field (required while the
	 * field shows a random seed: the simulation holds no settings), "edits": [{"parameter": a row's parameter by the
	 * saver's name, "distribution": the distribution chosen in the row's Distribution cell (its editor's combo box,
	 * "normal", "uniform" or "lognormal": log-normal only on a relative parameter)} | {"parameter", "spread": the text
	 * typed into the row's Spread cell, in the row's unit}, ...], "button": "close"}, every member but "button"
	 * optional, applied in this order; each must change what the dialog shows. The question records the dialog as it
	 * opened and as the answer left it ("answered").
	 */
	static void answer(DesignQuestions questions, JDialog d, Simulation simulation, JsonObject answer) {
		if (!(d instanceof LandingDispersionDialog dialog)) {
			throw new IllegalStateException("not the Monte Carlo setup dialog: " + d.getTitle());
		}
		Questions.members(answer, Set.of("button"), Set.of("runs", "seed", "edits", "button"));
		boolean randomSeed = simulation.getLandingDispersionSettings() == null;
		if (randomSeed && !answer.has("seed")) {
			throw new IllegalArgumentException("the Monte Carlo dialog shows a random seed: the answer types one");
		}
		JsonObject question = DesignQuestions.question("landingDispersion", dialog.getTitle(),
				state(dialog, !randomSeed));
		questions.asked().add(question);
		if (answer.has("runs")) {
			runs(dialog, Questions.string(answer, "runs"));
			SimulationQuestions.flushQueue();
		}
		if (answer.has("seed")) {
			JTextField seed = (JTextField) Reflection.get(LandingDispersionDialog.class, dialog, "seedField");
			String text = Questions.string(answer, "seed");
			if (text.equals(seed.getText())) {
				throw new IllegalArgumentException("the seed field shows " + text + " already");
			}
			try {
				Integer.parseInt(text.trim());
			} catch (NumberFormatException e) {
				throw new IllegalArgumentException("a seed is an int (Integer.parseInt): " + text, e);
			}
			// The field's whole text selected and the seed typed over it, one character after the other.
			seed.selectAll();
			for (char c : text.toCharArray()) {
				seed.replaceSelection(String.valueOf(c));
			}
			SimulationQuestions.flushQueue();
		}
		if (answer.has("edits")) {
			JsonArray edits = answer.getAsJsonArray("edits");
			for (int i = 0; i < edits.size(); i++) {
				try {
					edit(dialog, edits.get(i).getAsJsonObject());
				} catch (RuntimeException e) {
					throw new IllegalStateException("edit " + i + " of the Monte Carlo dialog failed: " + edits.get(i), e);
				}
				SimulationQuestions.flushQueue();
			}
		}
		question.add("answered", state(dialog, true));
		if (!"close".equals(Questions.string(answer, "button"))) {
			throw new IllegalArgumentException("the Monte Carlo dialog is closed with close (Run starts an analysis,"
					+ " which no scenario records)");
		}
		JButton close = (JButton) Reflection.get(LandingDispersionDialog.class, dialog, "closeButton");
		if (!close.isShowing() || !close.isEnabled()) {
			throw new IllegalStateException("Close is not shown or disabled");
		}
		close.doClick(0);
	}

	/**
	 * The run count typed into the spinner's editor and committed as its focus loss commits it (the formatter's
	 * bounds, MonteCarloSettings.MIN_RUN_COUNT to MAX_RUN_COUNT, refuse another count).
	 */
	private static void runs(LandingDispersionDialog dialog, String text) {
		JSpinner spinner = (JSpinner) Reflection.get(LandingDispersionDialog.class, dialog, "runCountSpinner");
		JFormattedTextField field = ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField();
		Object before = spinner.getValue();
		field.selectAll();
		for (char c : text.toCharArray()) {
			field.replaceSelection(String.valueOf(c));
		}
		try {
			field.commitEdit();
		} catch (ParseException e) {
			throw new IllegalArgumentException("the run count " + text + " is refused (" + MonteCarloSettings.MIN_RUN_COUNT
					+ " to " + MonteCarloSettings.MAX_RUN_COUNT + ")", e);
		}
		if (spinner.getValue().equals(before)) {
			throw new IllegalArgumentException("the run count shows " + before + " already");
		}
	}

	/** One edit of the parameter table (see answer()): a click on the cell, then its editor answered. */
	private static void edit(LandingDispersionDialog dialog, JsonObject edit) {
		Questions.members(edit, Set.of("parameter"), Set.of("parameter", "distribution", "spread"));
		if (edit.size() != 2) {
			throw new IllegalArgumentException("an edit of the parameter table has the parameter and exactly one of"
					+ " distribution and spread");
		}
		JTable table = (JTable) Reflection.get(LandingDispersionDialog.class, dialog, "parameterTable");
		int row = parameter(Questions.string(edit, "parameter")).ordinal();
		if (table.convertRowIndexToModel(row) != row) {
			throw new IllegalStateException("the parameter table is sorted");
		}
		TableModel model = table.getModel();
		if (edit.has("distribution")) {
			MonteCarloDistribution chosen = distribution(Questions.string(edit, "distribution"));
			if (model.getValueAt(row, 2) == chosen) {
				throw new IllegalArgumentException("the row shows " + chosen + " already");
			}
			int column = table.convertColumnIndexToView(2);
			if (!table.editCellAt(row, column)) {
				throw new IllegalStateException("the Distribution cell of the row " + row + " cannot be edited");
			}
			JComboBox<?> combo = (JComboBox<?>) table.getEditorComponent();
			// DistributionComboBox refuses a distribution its row cannot use (log-normal on an additive parameter).
			combo.setSelectedItem(chosen);
			if (table.isEditing()) {
				table.getCellEditor().stopCellEditing();
			}
			if (model.getValueAt(row, 2) != chosen) {
				throw new IllegalStateException("the row's Distribution refused " + chosen + " (log-normal is for a"
						+ " relative parameter only)");
			}
		} else {
			String text = Questions.string(edit, "spread");
			Object before = model.getValueAt(row, 3);
			int column = table.convertColumnIndexToView(3);
			if (!table.editCellAt(row, column)) {
				throw new IllegalStateException("the Spread cell of the row " + row + " cannot be edited");
			}
			// JTable's editor of a Double column (GenericEditor): the text typed over, the cell committed (Enter).
			JTextField field = (JTextField) table.getEditorComponent();
			field.selectAll();
			for (char c : text.toCharArray()) {
				field.replaceSelection(String.valueOf(c));
			}
			if (!table.getCellEditor().stopCellEditing()) {
				table.getCellEditor().cancelCellEditing();
				throw new IllegalArgumentException("the Spread cell refuses " + text);
			}
			Object after = model.getValueAt(row, 3);
			if (after.equals(before)) {
				throw new IllegalArgumentException("the row's Spread shows " + text + " already");
			}
			if (!(((Double) after) >= 0) || Double.isInfinite((Double) after)) {
				throw new IllegalArgumentException("a spread is finite and not negative: " + text + " (the dialog would"
						+ " refuse the settings)");
			}
		}
	}

	/**
	 * What the setup dialog shows: "runs" (the run count spinner's value), "seed" (the seed field's text; left out with
	 * @p withSeed false: a random seed) and "rows" (per row of the parameter table, the parameters' order:
	 * {"parameter": its saver's name, "distribution": the saver's name of its distribution, "spread": the row's spread
	 * in its unit as Java 17's Double.toString writes it, "unit": the Unit column's text}).
	 */
	private static JsonObject state(LandingDispersionDialog dialog, boolean withSeed) {
		JsonObject state = new JsonObject();
		JSpinner spinner = (JSpinner) Reflection.get(LandingDispersionDialog.class, dialog, "runCountSpinner");
		state.addProperty("runs", ((Number) spinner.getValue()).intValue());
		if (withSeed) {
			state.addProperty("seed", ((JTextField) Reflection.get(LandingDispersionDialog.class, dialog, "seedField"))
					.getText());
		}
		JTable table = (JTable) Reflection.get(LandingDispersionDialog.class, dialog, "parameterTable");
		TableModel model = table.getModel();
		MonteCarloParameter[] parameters = MonteCarloParameter.values();
		List<?> parameterRows = (List<?>) Reflection.get(LandingDispersionDialog.class, dialog, "parameterRows");
		if (model.getRowCount() != parameters.length || parameterRows.size() != parameters.length) {
			throw new IllegalStateException("the parameter table has " + model.getRowCount() + " rows");
		}
		for (int r = 0; r < parameters.length; r++) {
			Object row = parameterRows.get(r);
			if (Reflection.get(row.getClass(), row, "parameter") != parameters[r]) {
				throw new IllegalStateException("the parameter table's row " + r + " is not the parameter "
						+ parameters[r] + " (the tool names a row by its parameter)");
			}
		}
		JsonArray rows = new JsonArray();
		for (int r = 0; r < model.getRowCount(); r++) {
			JsonObject row = new JsonObject();
			row.addProperty("parameter", OpenRocketSaver.enumToXMLName(parameters[r]));
			row.addProperty("distribution", OpenRocketSaver.enumToXMLName((MonteCarloDistribution) model.getValueAt(r,
					2)));
			row.addProperty("spread", Double.toString((Double) model.getValueAt(r, 3)));
			row.addProperty("unit", String.valueOf(model.getValueAt(r, 4)));
			rows.add(row);
		}
		state.add("rows", rows);
		return state;
	}

	/**
	 * Every simulation's Monte Carlo settings as OpenRocket's saver writes them (OpenRocketSaver
	 * .saveLandingDispersionSettings: &lt;landingdispersion runs seed&gt; with an &lt;uncertainty parameter
	 * distribution spread&gt; per parameter that has one, in the parameters' order; the thread count is not saved):
	 * per simulation in the document's order, null (no settings) or {"runs", "seed", "uncertainties": [{"parameter",
	 * "distribution": the saver's names, "spread": Java 17's Double.toString in SI units}]}.
	 */
	static JsonArray settings(OpenRocketDocument document) {
		JsonArray array = new JsonArray();
		for (Simulation s : document.getSimulations()) {
			MonteCarloSettings settings = s.getLandingDispersionSettings();
			if (settings == null) {
				array.add(JsonNull.INSTANCE);
				continue;
			}
			JsonObject object = new JsonObject();
			object.addProperty("runs", settings.getRunCount());
			object.addProperty("seed", settings.getSeed());
			JsonArray uncertainties = new JsonArray();
			for (MonteCarloParameter parameter : MonteCarloParameter.values()) {
				UncertaintySpec uncertainty = settings.getUncertainties().get(parameter);
				if (uncertainty == null) {
					continue;
				}
				JsonObject u = new JsonObject();
				u.addProperty("parameter", OpenRocketSaver.enumToXMLName(parameter));
				u.addProperty("distribution", OpenRocketSaver.enumToXMLName(uncertainty.distribution()));
				u.addProperty("spread", Double.toString(uncertainty.spread()));
				uncertainties.add(u);
			}
			object.add("uncertainties", uncertainties);
			array.add(object);
		}
		return array;
	}
}
