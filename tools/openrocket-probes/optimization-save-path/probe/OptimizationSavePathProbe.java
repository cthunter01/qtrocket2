package probe;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.File;
import java.io.PrintStream;
import java.io.Reader;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JFileChooser;
import javax.swing.JFrame;
import javax.swing.JSpinner;
import javax.swing.SwingUtilities;

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.optimization.general.Point;
import info.openrocket.core.optimization.rocketoptimization.OptimizableParameter;
import info.openrocket.core.optimization.rocketoptimization.SimulationModifier;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.startup.ExceptionHandler;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.unit.Value;
import info.openrocket.core.util.Named;
import info.openrocket.core.util.TextUtil;
import info.openrocket.swing.gui.components.CsvOptionPanel;
import info.openrocket.swing.gui.components.FieldSeparatorComboBox;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.dialogs.optimization.FunctionEvaluationData;
import info.openrocket.swing.gui.dialogs.optimization.GeneralOptimizationDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 4, part Q3: the file OpenRocket's own Rocket optimization dialog (swing
 * gui/dialogs/optimization/GeneralOptimizationDialog, a JDialog, so under xvfb-run: needs-display) writes with "Save
 * path" (its private savePath(), GeneralOptimizationDialog.java:1144-1242), for the evaluation history of cases of
 * QtRocket's optimizer goldens (tests/data/goldens/analysis/optimizer/<case>.json, tools/openrocket-analysis' family
 * optimizer: OpenRocket's own runs of those cases as its dialog runs them).
 *
 * <p>For each case (CASES below) the example design is loaded (with the bundled motors), the dialog is made over it
 * (never shown), the case's simulation, parameter and goal are chosen in its combo boxes, its modifiers added
 * (addModifiers(), as "<- Add" adds them: the components found in the dialog's working copy by the golden's paths),
 * the stability boxes ticked as the case's domain has them (or as the probe's case says), and the golden's
 * evaluations put into the dialog's history (its LinkedHashMap evaluationHistory, in their order) as the dialog's
 * worker hands them over: each modifier's SI value in its unit group's default unit (RocketOptimizationFunction's
 * fireEvent()), the stability as StabilityDomain gives it (in calibers, or a length when both limits are absolute) and
 * the parameter's value in its unit group's default unit (RocketOptimizationFunction.evaluate()), each unit checked
 * against the golden's. Then "Save path" is clicked once per save of the case: its file chooser (SaveFileChooser with
 * the CsvOptionPanel of GeneralOptimizationDialog and its comment option "Include header line" as its accessory) is
 * answered as a user answers it, the panel's field separator, comment character, decimal places, exponential notation
 * and header line chosen, a file name without its extension chosen in a directory of the probe's own (Save path adds
 * ".csv") and the file approved; the probe prints what the panel showed (the options stored by the previous save:
 * they are removed from the preferences at the start of each case, so a case's first save shows the defaults), what
 * was chosen and the file's text, line by line ("CSV|" lines: a tab as \t, a backslash as \\, non-ASCII as \\uXXXX;
 * the file ends with a newline and holds no carriage return, which END confirms).
 *
 * <p>FRAGILE counts the numbers of a case's file whose text (TextUtil.doubleToString()) changes when the number moves
 * by a relative 1e-9 either way (the tolerance within which QtRocket's run reproduces the goldens), for the modifiers'
 * values, the stabilities and the parameter's values apart. A modifier's value is the point mapped onto the
 * modifier's range and divided by its unit's multiplier, + - * / alone, which QtRocket computes bit for bit as Java
 * does: a value of the multidirectional search may lie on a tie of the third decimal (2.4375 cm), and its text is
 * still QtRocket's. The stabilities and the parameter's values come from the aerodynamics, whose libm functions may
 * differ in their last bits: none of them is fragile in any case, so their texts do not depend on those bits.
 */
public final class OptimizationSavePathProbe {

	static final PrintStream out = new PrintStream(System.out, true, StandardCharsets.UTF_8);

	/** The relative move of FRAGILE. */
	static final double FRAGILE_RELATIVE = 1e-9;

	/**
	 * A save of a case: the name of the file (without its extension), the panel's field separator (the combo box's
	 * item: ",", ";", or SPACE and TAB for its third and fourth items, whose texts are translated), comment character,
	 * decimal places, exponential notation and whether the header line is included.
	 */
	record Save(String name, String separator, String comment, int decimals, boolean exponential, boolean header) {
	}

	/**
	 * A case: its name in the transcript, the golden case, whether the minimum and maximum stability boxes are ticked
	 * (null: as the golden's domain has them) and its saves, in their order.
	 */
	record Case(String name, String golden, Boolean minimum, Boolean maximum, List<Save> saves) {
	}

	static final List<Case> CASES = List.of(
			// The golden section search, one modifier, the minimum stability ticked: the header line or not, another
			// separator, and the decimal places and exponential notation that savePath() ignores.
			new Case("fin-height", "seek-2-cal-fin-height", null, null, List.of(
					new Save("fin-height-header", ",", "#", 3, true, true),
					new Save("fin-height-tab", "TAB", ";", 1, false, true),
					new Save("fin-height-no-header", ",", "#", 3, true, false))),
			// The same evaluations with neither stability box ticked: no stability column.
			new Case("fin-height-rows-alone", "seek-2-cal-fin-height", false, false, List.of(
					new Save("fin-height-rows-alone", ";", "%", 3, true, false))),
			// The multidirectional search, two modifiers, the minimum stability ticked.
			new Case("fin-height-nose-length", "seek-2-cal-fin-height-nose-length", null, null, List.of(
					new Save("fin-height-nose-length-header", ",", "#", 3, true, true),
					new Save("fin-height-nose-length-space", "SPACE", "%", 6, false, true),
					new Save("fin-height-nose-length-no-header", ";", "#", 3, true, false))),
			// The golden section search with both limits absolute (the stability a length) and evaluations outside
			// the domain (no value: "N/A").
			new Case("two-stage", "minimize-cm-two-stage", null, null, List.of(
					new Save("two-stage-header", ",", "#", 3, true, true))));

	static File repo;
	static File saves;

	static Object field(Object o, String name) throws Exception {
		Field f = GeneralOptimizationDialog.class.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(o);
	}

	static Object panelField(CsvOptionPanel panel, String name) throws Exception {
		Field f = CsvOptionPanel.class.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(panel);
	}

	static Object call(Object o, String name, Class<?>[] types, Object... args) throws Exception {
		Method m = GeneralOptimizationDialog.class.getDeclaredMethod(name, types);
		m.setAccessible(true);
		return m.invoke(o, args);
	}

	/** A text of the transcript: a tab as \t, a backslash as \\, a non-ASCII character as \\uXXXX. */
	static String escape(String text) {
		StringBuilder s = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c == '\t') {
				s.append("\\t");
			} else if (c == '\\') {
				s.append("\\\\");
			} else if (c < 0x20 || c > 0x7e) {
				s.append(String.format("\\u%04x", (int) c));
			} else {
				s.append(c);
			}
		}
		return s.toString();
	}

	static double number(JsonElement e) {
		return e.getAsDouble(); // "NaN" and "Infinity" are strings Double.parseDouble() reads
	}

	static JsonObject golden(String name) throws Exception {
		File file = new File(repo, "tests/data/goldens/analysis/optimizer/" + name + ".json");
		try (Reader r = Files.newBufferedReader(file.toPath(), StandardCharsets.UTF_8)) {
			return JsonParser.parseReader(r).getAsJsonObject();
		}
	}

	/** The component of {@code root}'s tree at the golden path {@code path} ("/0/1/4"). */
	static RocketComponent componentAt(RocketComponent root, String path) {
		RocketComponent c = root;
		for (String index : path.substring(1).split("/")) {
			if (!index.isEmpty()) {
				c = c.getChild(Integer.parseInt(index));
			}
		}
		return c;
	}

	/** The stability box {@code name} of {@code dialog} ticked or not as {@code ticked} says, as a click does. */
	static void tick(GeneralOptimizationDialog dialog, String name, boolean ticked) throws Exception {
		JCheckBox box = (JCheckBox) field(dialog, name);
		if (box.isSelected() != ticked) {
			box.doClick();
		}
	}

	/** Whether {@code d}'s text changes when it moves by FRAGILE_RELATIVE either way. */
	static boolean fragile(double d) {
		String text = TextUtil.doubleToString(d);
		return !TextUtil.doubleToString(d * (1 + FRAGILE_RELATIVE)).equals(text)
				|| !TextUtil.doubleToString(d * (1 - FRAGILE_RELATIVE)).equals(text);
	}

	/** Sets {@code dialog} up for {@code c} (see the class comment) and prints what it holds. */
	@SuppressWarnings("unchecked")
	static void setUp(GeneralOptimizationDialog dialog, Case c, JsonObject g) throws Exception {
		JsonObject simulation = g.getAsJsonObject("simulation");
		((JComboBox<?>) field(dialog, "simulationSelectionCombo")).setSelectedIndex(simulation.get("index").getAsInt());

		String parameterName = g.getAsJsonObject("parameter").get("name").getAsString();
		JComboBox<Named<OptimizableParameter>> parameters = (JComboBox<Named<OptimizableParameter>>) field(dialog,
				"optimizationParameterCombo");
		OptimizableParameter parameter = null;
		for (int i = 0; i < parameters.getItemCount(); i++) {
			if (parameters.getItemAt(i).get().getName().equals(parameterName)) {
				parameters.setSelectedIndex(i);
				parameter = parameters.getItemAt(i).get();
			}
		}
		if (parameter == null) {
			throw new IllegalStateException("no parameter " + parameterName);
		}
		String goal = g.getAsJsonObject("goal").get("kind").getAsString();
		((JComboBox<?>) field(dialog, "optimizationGoalCombo"))
				.setSelectedIndex(goal.equals("maximize") ? 0 : goal.equals("minimize") ? 1 : 2);
		Unit goalUnit = ((UnitSelector) field(dialog, "optimizationGoalUnitSelector")).getSelectedUnit();
		out.println("PARAMETER " + escape(parameter.getName()) + " unit=" + escape(goalUnit.getUnit()) + " goal="
				+ goal);

		// The modifiers, in the golden's order, as "<- Add" adds them.
		OpenRocketDocument copy = (OpenRocketDocument) field(dialog, "documentCopy");
		Map<Object, List<SimulationModifier>> available = (Map<Object, List<SimulationModifier>>) field(dialog,
				"simulationModifiers");
		List<SimulationModifier> chosen = new ArrayList<>();
		for (JsonElement e : g.getAsJsonArray("modifiers")) {
			JsonObject m = e.getAsJsonObject();
			RocketComponent component = componentAt(copy.getRocket(), m.get("path").getAsString());
			if (!component.getName().equals(m.get("component").getAsString())
					|| !component.getClass().getSimpleName().equals(m.get("componentClass").getAsString())) {
				throw new IllegalStateException("the component at " + m.get("path") + " is " + component.getName());
			}
			SimulationModifier found = null;
			for (Map.Entry<Object, List<SimulationModifier>> entry : available.entrySet()) {
				if (entry.getKey() == component) {
					for (SimulationModifier modifier : entry.getValue()) {
						if (modifier.getName().equals(m.get("name").getAsString())) {
							found = modifier;
						}
					}
				}
			}
			if (found == null) {
				throw new IllegalStateException("no modifier " + m.get("name") + " of " + component.getName());
			}
			chosen.add(found);
			out.println("MODIFIER " + escape(found.getRelatedObject().toString()) + ": " + escape(found.getName())
					+ " unit=" + escape(found.getUnitGroup().getDefaultUnit().getUnit()));
		}
		call(dialog, "addModifiers", new Class<?>[] { List.class }, chosen);

		// The stability boxes: as the golden's domain, or as the case says.
		JsonObject domain = g.getAsJsonObject("domain");
		boolean stability = domain.get("kind").getAsString().equals("stability");
		boolean minimum = c.minimum() != null ? c.minimum()
				: stability && !Double.isNaN(number(domain.get("minimum")));
		boolean maximum = c.maximum() != null ? c.maximum()
				: stability && !Double.isNaN(number(domain.get("maximum")));
		tick(dialog, "minimumStabilitySelected", minimum);
		tick(dialog, "maximumStabilitySelected", maximum);
		out.println("STABILITY minimum=" + minimum + " maximum=" + maximum);

		// The golden's evaluations into the history, as the worker hands them over.
		Map<Point, FunctionEvaluationData> history = (Map<Point, FunctionEvaluationData>) field(dialog,
				"evaluationHistory");
		int fragileModifiers = 0;
		int fragileStabilities = 0;
		int fragileValues = 0;
		for (JsonElement e : g.getAsJsonArray("evaluations")) {
			JsonArray evaluation = e.getAsJsonArray();
			JsonArray pointArray = evaluation.get(0).getAsJsonArray();
			double[] coordinates = new double[pointArray.size()];
			for (int i = 0; i < coordinates.length; i++) {
				coordinates[i] = number(pointArray.get(i));
			}
			JsonArray stateArray = evaluation.get(2).getAsJsonArray();
			Value[] state = new Value[stateArray.size()];
			for (int i = 0; i < state.length; i++) {
				state[i] = new Value(number(stateArray.get(i)), chosen.get(i).getUnitGroup().getDefaultUnit());
				fragileModifiers += fragile(state[i].getUnitValue()) ? 1 : 0;
			}
			Value reference = null;
			if (!evaluation.get(3).isJsonNull()) {
				JsonArray r = evaluation.get(3).getAsJsonArray();
				String unit = r.get(1).getAsString();
				// StabilityDomain: in calibers, or a length when both limits are absolute.
				reference = new Value(number(r.get(0)),
						unit.equals("cal") ? UnitGroup.UNITS_STABILITY_CALIBERS : UnitGroup.UNITS_LENGTH);
				if (!reference.getUnit().getUnit().equals(unit)) {
					throw new IllegalStateException("a stability in " + reference.getUnit() + ", not " + unit);
				}
				fragileStabilities += (minimum || maximum) && fragile(reference.getUnitValue()) ? 1 : 0;
			}
			Value value = null;
			if (!evaluation.get(4).isJsonNull()) {
				JsonArray v = evaluation.get(4).getAsJsonArray();
				value = new Value(number(v.get(0)), parameter.getUnitGroup().getDefaultUnit());
				if (!value.getUnit().getUnit().equals(v.get(1).getAsString())) {
					throw new IllegalStateException("a value in " + value.getUnit() + ", not " + v.get(1));
				}
				fragileValues += fragile(goalUnit.toUnit(value.getValue())) ? 1 : 0;
			}
			Point point = new Point(coordinates);
			history.put(point, new FunctionEvaluationData(point, state, reference, value, number(evaluation.get(1))));
		}
		call(dialog, "updateComponents", new Class<?>[0]);
		out.println("HISTORY evaluations=" + history.size() + " save-enabled="
				+ ((JButton) field(dialog, "saveButton")).isEnabled());
		out.println("FRAGILE modifiers=" + fragileModifiers + " stabilities=" + fragileStabilities + " values="
				+ fragileValues);
	}

	/** The showing file chooser of Save path, or null. */
	static JFileChooser findChooser() {
		for (Window w : Window.getWindows()) {
			if (w instanceof JDialog d && d.isShowing()) {
				JFileChooser chooser = findIn(d.getContentPane());
				if (chooser != null) {
					return chooser;
				}
			}
		}
		return null;
	}

	static JFileChooser findIn(Container c) {
		for (Component child : c.getComponents()) {
			if (child instanceof JFileChooser chooser) {
				return chooser;
			}
			if (child instanceof Container container) {
				JFileChooser found = findIn(container);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	static String options(CsvOptionPanel panel) {
		return "separator=\"" + escape(panel.getFieldSeparator()) + "\" comment=\"" + escape(panel.getCommentCharacter())
				+ "\" decimals=" + panel.getDecimalPlaces() + " exponential=" + panel.isExponentialNotation()
				+ " header=" + panel.getSelectionOption(0);
	}

	/** Clicks "Save path" of {@code dialog} and answers its file chooser with {@code save}; prints the file. */
	static void save(GeneralOptimizationDialog dialog, Save save) throws Exception {
		out.println("SAVE " + save.name());
		JButton button = (JButton) field(dialog, "saveButton");
		CountDownLatch clicked = new CountDownLatch(1);
		SwingUtilities.invokeLater(() -> {
			try {
				button.doClick();
			} finally {
				clicked.countDown();
			}
		});
		JFileChooser[] chooser = new JFileChooser[1];
		for (int i = 0; i < 1200 && chooser[0] == null; i++) {
			Thread.sleep(50);
			SwingUtilities.invokeAndWait(() -> chooser[0] = findChooser());
		}
		if (chooser[0] == null) {
			throw new IllegalStateException("Save path showed no file chooser");
		}
		SwingUtilities.invokeAndWait(() -> {
			try {
				CsvOptionPanel panel = (CsvOptionPanel) chooser[0].getAccessory();
				out.println("SHOWN " + options(panel));
				FieldSeparatorComboBox separator = (FieldSeparatorComboBox) panelField(panel, "fieldSeparator");
				switch (save.separator()) {
				case "SPACE" -> separator.setSelectedIndex(2);
				case "TAB" -> separator.setSelectedIndex(3);
				default -> separator.setSelectedItem(save.separator());
				}
				((JComboBox<?>) panelField(panel, "commentCharacter")).setSelectedItem(save.comment());
				((JSpinner) panelField(panel, "decimalPlacesSpinner")).setValue(save.decimals());
				((JCheckBox) panelField(panel, "exponentialNotationCheckbox")).setSelected(save.exponential());
				((JCheckBox[]) panelField(panel, "options"))[0].setSelected(save.header());
				out.println("CHOSEN " + options(panel));
				chooser[0].setCurrentDirectory(saves);
				chooser[0].setSelectedFile(new File(saves, save.name()));
				chooser[0].approveSelection();
			} catch (Exception e) {
				throw new IllegalStateException(e);
			}
		});
		if (!clicked.await(60, TimeUnit.SECONDS)) {
			throw new IllegalStateException("Save path did not end");
		}
		File file = new File(saves, save.name() + ".csv");
		String text = new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8);
		out.println("FILE " + file.getName());
		int lines = 0;
		int start = 0;
		while (start < text.length()) {
			int end = text.indexOf('\n', start);
			if (end < 0) {
				end = text.length();
			}
			out.println("CSV|" + escape(text.substring(start, end)));
			lines++;
			start = end + 1;
		}
		out.println("END " + save.name() + " lines=" + lines + " bytes=" + Files.size(file.toPath()) + " newline-at-end="
				+ text.endsWith("\n") + " carriage-returns=" + text.chars().filter(ch -> ch == '\r').count());
	}

	public static void main(String[] args) throws Exception {
		System.setProperty("openrocket.3d.disable", "true");
		repo = new File(System.getProperty("qtrocket.repo"));
		File tmp = new File(System.getProperty("java.io.tmpdir"));
		saves = new File(tmp, "saves");
		if (!saves.mkdirs() && !saves.isDirectory()) {
			throw new IllegalStateException("no directory " + saves);
		}
		// The bundled motors, read from a copy (as tools/openrocket-analysis' AnalysisEnvironment reads them).
		File motorsCopy = new File(tmp, "initial_motors.db");
		Files.copy(new File(repo, "data/motors/initial_motors.db").toPath(), motorsCopy.toPath(),
				StandardCopyOption.REPLACE_EXISTING);
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(motorsCopy)) {
			motors.addMotor(motor);
		}
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
		Application.setExceptionHandler(new ExceptionHandler() {
			@Override
			public void handleErrorCondition(String message) {
				out.println("HANDLER " + message);
			}

			@Override
			public void handleErrorCondition(String message, Throwable exception) {
				out.println("HANDLER " + message + " (" + exception + ")");
			}

			@Override
			public void handleErrorCondition(Throwable exception) {
				out.println("HANDLER " + exception);
			}

			@Override
			public void uncaughtException(Thread thread, Throwable throwable) {
				out.println("HANDLER uncaught " + throwable);
			}
		});
		UITheme.Themes.LIGHT.applyTheme();

		for (Case c : CASES) {
			// Each case starts without the options a save stores (CsvOptionPanel.storePreferences()), as each of
			// QtRocket's tests does.
			for (String key : new String[] { ApplicationPreferences.EXPORT_FIELD_SEPARATOR,
					ApplicationPreferences.EXPORT_DECIMAL_PLACES, ApplicationPreferences.EXPORT_EXPONENTIAL_NOTATION,
					ApplicationPreferences.EXPORT_COMMENT_CHARACTER, "csvOptions.GeneralOptimizationDialog.0" }) {
				Application.getPreferences().putString(key, null);
			}
			JsonObject g = golden(c.golden());
			String example = g.get("example").getAsString();
			out.println("CASE " + c.name() + " golden=" + c.golden() + " example=" + escape(example) + " optimizer="
					+ g.get("optimizer").getAsString());
			OpenRocketDocument document = new GeneralRocketLoader(new File(repo, "data/examples/" + example)).load();
			GeneralOptimizationDialog[] dialog = new GeneralOptimizationDialog[1];
			JFrame[] parent = new JFrame[1];
			SwingUtilities.invokeAndWait(() -> {
				try {
					parent[0] = new JFrame();
					parent[0].setSize(1300, 800);
					dialog[0] = new GeneralOptimizationDialog(document, parent[0]);
					setUp(dialog[0], c, g);
				} catch (Exception e) {
					throw new IllegalStateException(e);
				}
			});
			for (Save save : c.saves()) {
				save(dialog[0], save);
			}
			SwingUtilities.invokeAndWait(() -> {
				dialog[0].dispose();
				parent[0].dispose();
			});
		}
		System.exit(0);
	}
}
