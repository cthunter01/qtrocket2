package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Config;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.Icons;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Window;
import java.io.File;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Set;
import java.util.function.Consumer;
import javax.swing.Icon;
import javax.swing.JButton;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JMenu;
import javax.swing.JMenuItem;
import javax.swing.JPanel;
import javax.swing.JPopupMenu;
import javax.swing.JRootPane;
import javax.swing.JSlider;
import javax.swing.JSpinner;
import javax.swing.JTextField;
import javax.swing.KeyStroke;
import javax.swing.MenuElement;
import javax.swing.SwingUtilities;
import javax.swing.Timer;

/**
 * OpenRocket's simulation options tab (swing gui/simulation/SimulationOptionsPanel: its list of the simulation's
 * extensions, each a SimulationExtensionPanel with its Configure, Help and Delete buttons, and the "Copy extension"
 * submenu of its "Add extension" menu) and its extension configurators (swing simulation/extension/: the dialog of
 * AbstractSwingSimulationExtensionConfigurator, AirStartConfigurator, RollControlConfigurator) over the example designs
 * whose simulations hold extensions, for QtRocket's gui-pins family simulation-extensions (Milestone 7, run 4, part T3)
 * and its exit SimulationExtensionsExitGolden (tests/gui/exit/simulation_extensions_exit_tests.cpp). What the probes of
 * tools/openrocket-probes pin already is not pinned again: the whole "Add extension" menu over four of the simulations
 * and what its items add (extension-menu), the configurators over new extensions (extension-configurators), the list's
 * walk and the help dialogs (simulation-options).
 * <p>
 * The examples "Simulation extensions" (Roll Control and Air-start) and "Simulation scripting" (JavaScript), loaded
 * from data/examples with GeneralRocketLoader as QtRocket's File &gt; Open loads them ("Airstart timing" holds no
 * extension: its air start is a cluster's ignition delay). For each of their simulations, the tab made over it as the
 * simulation settings dialog makes it (new SimulationOptionsPanel(document, simulation), never shown): the list's rows,
 * the "Copy extension" submenu, and the dialog of each Configure button but a script's (QtRocket runs no script and has
 * no configurator of one: the user's decision U-M7-1, O-M7-9), clicked and closed with Close as a user does.
 * <p>
 * Then the edits of the exit on a fresh load of "Simulation extensions", in three sessions (QtRocket makes each in a
 * settings dialog of its own, Edit of the simulation, then OK): the third simulation's Air-start configured (its launch
 * altitude typed as 250 m) and its Roll Control configured (its desired roll rate typed as -20 degrees per second); the
 * first simulation's "Copy extension" of the third simulation's Air-start (whose configurator opens and is closed); the
 * second simulation's Roll Control deleted. After each, every simulation's status and extensions, and the edited
 * simulation's rows and "Copy extension" submenu. OpenRocket bug 136: Java's statuses never change here; QtRocket's
 * generator records QtRocket's (gen_simulation_extensions_pins.py).
 * <p>
 * Under xvfb with FlatLaf Light (a configurator's dialog is a JDialog, shown modal: a timer answers it), in
 * shared/probe/DesignInjectors' environment (the bundled motors, the six presets of the example designs, one
 * SwingPreferences of a fresh store); 3D and the background flight off.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object.
 * <ul>
 * <li>FACTS {"maxCantRadians": FinSet.MAX_CANT_RADIANS, the largest cant of a fin set (QtRocket's fix of OpenRocket bug
 * 140 makes it the Max Fin Angle's maximum)}</li>
 * <li>DESIGN {"name", "file", "simulations": the number}</li>
 * <li>SIMULATION {"index", "name", "status", "extensions", "rows", "empty", "copyMenu"}: "extensions" the simulation's
 * extensions [{"id", "name", "config": [{"key", "type": the value's Java class, "value": its toString()}]}]; "rows" the
 * list's panels [{"name": the label's text, "buttons": ["CONFIGURE", "HELP", "DELETE"] by their icons}]; "empty" the
 * line shown without extensions (absent with some); "copyMenu" the "Copy extension" submenu walked as the probe
 * extension-menu walks a menu ("  MENU [<text>] enabled=<b>" with its items indented by two more spaces, "ITEM [<text>]
 * enabled=<b> icon=<b> tip=<tip>"), empty without one</li>
 * <li>CONFIGURATOR {"simulation", "row", "title", "modality", "defaultButton", "escape", "resizable", "walk",
 * "configAfterClose"}: the dialog of the row's Configure; "walk" its content pane's widgets in order: {"kind": "LABEL",
 * "text"}, {"kind": "SPINNER", "text": the editor's text, "value": the model's value (toString())} with, for a
 * DoubleModel's, "si" (its SI value), {"kind": "UNIT", "text": the unit}, {"kind": "SLIDER", "min", "max", "position"}
 * with, for a DoubleModel's slider, "si", "rangeMin" and "rangeMax" (the DoubleModel's own range, SI), {"kind": "TEXT",
 * "text"}, {"kind": "BUTTON", "text"}</li>
 * <li>STEP {"step", "session", "action": "configure", "copy" or "delete", "simulation", "row" (configure, delete),
 * "path" (copy), "field", "text", "unit" (configure: the spinner typed into, by the slider's or spinner's property, its
 * text and unit), "dialog": the title of the dialog it opened or null, "walk": a configure's dialog after the typing}</li>
 * <li>STATE {"step", "simulations": [{"index", "name", "status", "extensions"}], "rows", "empty", "copyMenu": the
 * edited simulation's tab after the step}</li>
 * <li>END {"name"}</li>
 * </ul>
 * Non-ASCII characters are \\uXXXX escapes (SwingFacts.Json).
 * <p>
 * usage: SimulationExtensionsProbe COMPONENTS EXAMPLES
 */
public final class SimulationExtensionsProbe {
	private static final String PANEL = "info.openrocket.swing.gui.simulation.SimulationOptionsPanel";
	private static final String[] DESIGNS = { "Simulation extensions", "Simulation scripting" };
	private static final String EDITED = "Simulation extensions";

	private SimulationExtensionsProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			System.setOut(new java.io.PrintStream(new java.io.FileOutputStream(java.io.FileDescriptor.out), true,
					StandardCharsets.UTF_8));
			System.setProperty("openrocket.3d.disable", "true");
			DesignInjectors.bootstrap(new File(args[0]), "simulation-extensions");
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
			});
			File examples = new File(args[1]);
			line("FACTS", new SwingFacts.Json().put("maxCantRadians", FinSet.MAX_CANT_RADIANS));
			for (String design : DESIGNS) {
				onEdt(() -> design(examples, design));
			}
			onEdt(() -> edits(examples));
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

	static void line(String kind, Object json) {
		System.out.println(kind + "\t" + json);
	}

	/** The JSON object @p json with the member @p key holding @p value (JSON text) added last. */
	static String withMember(String json, String key, String value) {
		return json.substring(0, json.length() - 1) + (json.equals("{}") ? "" : ", ") + "\"" + key + "\": " + value
				+ "}";
	}

	static OpenRocketDocument load(File examples, String name) throws Exception {
		DeterministicUuids.reseed(name);
		return new GeneralRocketLoader(new File(examples, name + ".ork")).load();
	}

	// ------------------------------------------------------------------------------------------- the designs

	static void design(File examples, String name) throws Exception {
		OpenRocketDocument document = load(examples, name);
		line("DESIGN", new SwingFacts.Json().put("name", name).put("file", name + ".ork").put("simulations",
				document.getSimulations().size()));
		for (int index = 0; index < document.getSimulations().size(); index++) {
			Simulation simulation = document.getSimulation(index);
			JPanel panel = panel(document, simulation);
			line("SIMULATION", tab(withMember(new SwingFacts.Json().put("index", index)
					.put("name", simulation.getName()).put("status", simulation.getStatus().name()).toString(),
					"extensions", extensions(simulation)), panel));
			List<Container> rows = rows(panel);
			for (int row = 0; row < rows.size(); row++) {
				SimulationExtension extension = simulation.getSimulationExtensions().get(row);
				if (extension.getId().endsWith(".ScriptingExtension") || extension.getId().endsWith(".JavaCode")) {
					continue;
				}
				JButton configure = buttonOf(rows.get(row), Icons.CONFIGURE);
				if (configure == null) {
					continue;
				}
				String json = new SwingFacts.Json().put("simulation", index).put("row", row).toString();
				whileModal(configure::doClick, window -> {
					String dialog = dialogFacts(json, (JDialog) window);
					clickClose((JDialog) window);
					line("CONFIGURATOR", withMember(dialog, "configAfterClose", config(extension.getConfig())));
				});
			}
		}
		line("END", new SwingFacts.Json().put("name", name));
	}

	/** @p json with the members "rows", "empty" (unless the panel lists extensions) and "copyMenu" of @p panel. */
	static String tab(String json, JPanel panel) throws Exception {
		Container list = (Container) field(panel, "currentExtensions");
		StringBuilder rows = new StringBuilder("[");
		String empty = null;
		int count = 0;
		for (Component child : list.getComponents()) {
			if (child.getClass().getSimpleName().equals("SimulationExtensionPanel")) {
				Container row = (Container) child;
				List<String> buttons = new ArrayList<>();
				for (JButton button : all(row, JButton.class, new ArrayList<>())) {
					buttons.add(buttonKind(button.getIcon()));
				}
				JLabel label = all(row, JLabel.class, new ArrayList<>()).get(0);
				rows.append(count++ > 0 ? ", " : "")
						.append(new SwingFacts.Json().put("name", label.getText()).putStrings("buttons", buttons));
			} else if (child instanceof JLabel label) {
				empty = label.getText();
			} else {
				throw new IllegalStateException("not an extension's panel: " + child.getClass());
			}
		}
		String result = withMember(json, "rows", rows + "]");
		if (empty != null) {
			result = withMember(result, "empty", new SwingFacts.Json().put("text", empty).toString());
		}
		return withMember(result, "copyMenu", jsonStrings(copyMenu(panel)));
	}

	static String buttonKind(Icon icon) {
		if (icon == Icons.CONFIGURE) {
			return "CONFIGURE";
		}
		if (icon == Icons.HELP) {
			return "HELP";
		}
		if (icon == Icons.EDIT_DELETE) {
			return "DELETE";
		}
		throw new IllegalStateException("a button of an unknown icon: " + icon);
	}

	/** The panels of the extensions of @p panel's list, in order. */
	static List<Container> rows(JPanel panel) throws Exception {
		Container list = (Container) field(panel, "currentExtensions");
		List<Container> rows = new ArrayList<>();
		for (Component child : list.getComponents()) {
			if (child.getClass().getSimpleName().equals("SimulationExtensionPanel")) {
				rows.add((Container) child);
			}
		}
		return rows;
	}

	static JButton buttonOf(Container row, Icon icon) {
		for (JButton button : all(row, JButton.class, new ArrayList<>())) {
			if (button.getIcon() == icon) {
				return button;
			}
		}
		return null;
	}

	/** The "Copy extension" submenu of @p panel's "Add extension" menu, walked; empty without one. */
	static List<String> copyMenu(JPanel panel) throws Exception {
		JPopupMenu menu = (JPopupMenu) field(panel, "extensionMenu");
		List<String> lines = new ArrayList<>();
		for (MenuElement element : menu.getSubElements()) {
			if (element instanceof JMenu submenu && submenu.getText().equals("Copy extension")) {
				lines.add("  MENU [" + submenu.getText() + "] enabled=" + submenu.isEnabled());
				walkMenu(submenu.getPopupMenu(), "    ", lines);
			}
		}
		return lines;
	}

	static void walkMenu(MenuElement menu, String indent, List<String> lines) {
		for (MenuElement element : menu.getSubElements()) {
			if (element instanceof JMenu submenu) {
				lines.add(indent + "MENU [" + submenu.getText() + "] enabled=" + submenu.isEnabled());
				walkMenu(submenu.getPopupMenu(), indent + "  ", lines);
			} else if (element instanceof JMenuItem item) {
				lines.add(indent + "ITEM [" + item.getText() + "] enabled=" + item.isEnabled() + " icon="
						+ (item.getIcon() != null) + " tip=" + item.getToolTipText());
			} else if (element instanceof JPopupMenu popup) {
				walkMenu(popup, indent, lines);
			} else {
				lines.add(indent + "OTHER " + element.getClass().getSimpleName());
			}
		}
	}

	static JMenuItem findItem(MenuElement menu, String[] path, int depth) {
		for (MenuElement element : menu.getSubElements()) {
			if (element instanceof JMenu submenu && depth < path.length - 1 && submenu.getText().equals(path[depth])) {
				return findItem(submenu.getPopupMenu(), path, depth + 1);
			} else if (!(element instanceof JMenu) && element instanceof JMenuItem item && depth == path.length - 1
					&& item.getText().equals(path[depth])) {
				return item;
			} else if (element instanceof JPopupMenu popup) {
				JMenuItem found = findItem(popup, path, depth);
				if (found != null) {
					return found;
				}
			}
		}
		throw new IllegalStateException("no item " + String.join(" > ", path));
	}

	// ---------------------------------------------------------------------------------------- the dialog

	/** @p json with the dialog's facts and walk. */
	static String dialogFacts(String json, JDialog dialog) {
		JRootPane root = dialog.getRootPane();
		Object escape = root.getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW).get(KeyStroke.getKeyStroke("ESCAPE"));
		String facts = withMember(json, "title", jsonString(dialog.getTitle()));
		facts = withMember(facts, "modality", jsonString(dialog.getModalityType().toString()));
		facts = withMember(facts, "defaultButton",
				root.getDefaultButton() != null ? jsonString(root.getDefaultButton().getText()) : "null");
		facts = withMember(facts, "escape", Boolean.toString(escape != null));
		facts = withMember(facts, "resizable", Boolean.toString(dialog.isResizable()));
		return withMember(facts, "walk", walk(dialog.getContentPane()));
	}

	static String walk(Container content) {
		List<String> entries = new ArrayList<>();
		walk(content, entries);
		return "[" + String.join(", ", entries) + "]";
	}

	static void walk(Component component, List<String> entries) {
		if (component instanceof UnitSelector unit) {
			entries.add(new SwingFacts.Json().put("kind", "UNIT").put("text", unit.getSelectedUnit().getUnit())
					.toString());
		} else if (component instanceof JLabel label) {
			entries.add(new SwingFacts.Json().put("kind", "LABEL").put("text", label.getText()).toString());
		} else if (component instanceof JSpinner spinner) {
			SwingFacts.Json entry = new SwingFacts.Json().put("kind", "SPINNER")
					.put("text", ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField().getText())
					.put("value", String.valueOf(spinner.getValue()));
			DoubleModel model = SwingFacts.doubleModel(spinner);
			if (model != null) {
				entry.put("si", model.getValue());
			}
			entries.add(entry.toString());
		} else if (component instanceof JSlider slider) {
			SwingFacts.Json entry = new SwingFacts.Json().put("kind", "SLIDER").put("min", slider.getMinimum())
					.put("max", slider.getMaximum()).put("position", slider.getValue());
			DoubleModel model = SwingFacts.doubleModel(slider);
			if (model != null) {
				entry.put("si", model.getValue()).put("rangeMin", (Double) SwingFacts.field(model, "minValue"))
						.put("rangeMax", (Double) SwingFacts.field(model, "maxValue"));
			}
			entries.add(entry.toString());
		} else if (component instanceof JTextField field) {
			entries.add(new SwingFacts.Json().put("kind", "TEXT").put("text", field.getText()).toString());
		} else if (component instanceof JButton button) {
			entries.add(new SwingFacts.Json().put("kind", "BUTTON").put("text", button.getText()).toString());
		} else if (component instanceof Container container) {
			for (Component child : container.getComponents()) {
				walk(child, entries);
			}
		}
	}

	static void clickClose(JDialog dialog) {
		for (JButton button : all(dialog.getContentPane(), JButton.class, new ArrayList<>())) {
			if ("Close".equals(button.getText())) {
				button.doClick();
				return;
			}
		}
		throw new IllegalStateException("no Close in " + dialog.getTitle());
	}

	interface ThrowingRunnable {
		void run() throws Exception;
	}

	/**
	 * Runs @p action, which may show a modal dialog, and hands that dialog to @p answer from a timer; the dialog's title,
	 * or null when none showed.
	 */
	static String whileModal(ThrowingRunnable action, Consumer<Window> answer) throws Exception {
		Set<Window> answered = Collections.newSetFromMap(new IdentityHashMap<>());
		String[] title = { null };
		Timer timer = new Timer(50, null);
		timer.addActionListener(event -> {
			if (title[0] != null) {
				return;
			}
			for (Window window : Window.getWindows()) {
				if (!answered.contains(window) && window.isShowing() && window instanceof Dialog dialog
						&& dialog.isModal()) {
					answered.add(window);
					title[0] = dialog.getTitle();
					answer.accept(window);
					return;
				}
			}
		});
		timer.start();
		try {
			action.run();
		} finally {
			timer.stop();
		}
		return title[0];
	}

	// ------------------------------------------------------------------------------------------- the edits

	static void edits(File examples) throws Exception {
		OpenRocketDocument document = load(examples, EDITED);
		line("DESIGN", new SwingFacts.Json().put("name", EDITED + " (edits)").put("file", EDITED + ".ork")
				.put("simulations", document.getSimulations().size()));
		int step = 0;
		// Session 1: the third simulation's Air-start, then its Roll Control.
		Simulation third = document.getSimulation(2);
		JPanel panel = panel(document, third);
		configure(step++, 1, document, 2, panel, 1, "LaunchAltitude", 0, 250.0, "250", "m");
		configure(step++, 1, document, 2, panel, 0, "SetPoint", 1, -20.0, "-20", "\u00B0/s");
		// Session 2: the first simulation's copy of the third's Air-start.
		Simulation first = document.getSimulation(0);
		panel = panel(document, first);
		String[] path = { "Copy extension", third.getName(), third.getSimulationExtensions().get(1).getName() };
		JMenuItem item = findItem((JPopupMenu) field(panel, "extensionMenu"), path, 0);
		String dialog = whileModal(item::doClick, window -> clickClose((JDialog) window));
		line("STEP", withMember(withMember(new SwingFacts.Json().put("step", step).put("session", 2)
				.put("action", "copy").put("simulation", 0).toString(), "path", jsonStrings(List.of(path))), "dialog",
				dialog == null ? "null" : jsonString(dialog)));
		state(step++, document, panel);
		// Session 3: the second simulation's Roll Control deleted.
		panel = panel(document, document.getSimulation(1));
		buttonOf(rows(panel).get(0), Icons.EDIT_DELETE).doClick();
		line("STEP", withMember(new SwingFacts.Json().put("step", step).put("session", 3).put("action", "delete")
				.put("simulation", 1).put("row", 0).toString(), "dialog", "null"));
		state(step, document, panel);
		line("END", new SwingFacts.Json().put("name", EDITED + " (edits)"));
	}

	/**
	 * The step @p step of the session @p session: the Configure of the row @p row of @p panel (the simulation
	 * @p simulation's tab), in whose dialog the spinner @p spinner, of the property @p field, is set to @p value (in the
	 * shown unit @p unit, @p text as typed), then Close.
	 */
	static void configure(int step, int session, OpenRocketDocument document, int simulation, JPanel panel, int row,
			String field, int spinner, double value, String text, String unit) throws Exception {
		JButton configure = buttonOf(rows(panel).get(row), Icons.CONFIGURE);
		String[] walk = { null };
		String dialog = whileModal(configure::doClick, window -> {
			JDialog shown = (JDialog) window;
			JSpinner typed = all(shown.getContentPane(), JSpinner.class, new ArrayList<>()).get(spinner);
			if (!(SwingFacts.doubleModel(typed) != null && unit.equals(SwingFacts.doubleModel(typed).getCurrentUnit()
					.getUnit()))) {
				throw new IllegalStateException("the spinner " + spinner + " is not in " + unit);
			}
			typed.setValue(value);
			walk[0] = walk(shown.getContentPane());
			clickClose(shown);
		});
		String json = new SwingFacts.Json().put("step", step).put("session", session).put("action", "configure")
				.put("simulation", simulation).put("row", row).put("field", field).put("text", text).put("unit", unit)
				.toString();
		json = withMember(json, "dialog", dialog == null ? "null" : jsonString(dialog));
		line("STEP", withMember(json, "walk", walk[0] == null ? "null" : walk[0]));
		state(step, document, panel);
	}

	/** The state after the step @p step: every simulation of @p document, and the edited simulation's @p panel. */
	static void state(int step, OpenRocketDocument document, JPanel panel) throws Exception {
		StringBuilder simulations = new StringBuilder("[");
		for (int index = 0; index < document.getSimulations().size(); index++) {
			Simulation simulation = document.getSimulation(index);
			simulations.append(index > 0 ? ", " : "")
					.append(withMember(new SwingFacts.Json().put("index", index).put("name", simulation.getName())
							.put("status", simulation.getStatus().name()).toString(), "extensions",
							extensions(simulation)));
		}
		line("STATE", tab(withMember(new SwingFacts.Json().put("step", step).toString(), "simulations",
				simulations + "]"), panel));
	}

	// ------------------------------------------------------------------------------------------- helpers

	static String extensions(Simulation simulation) {
		StringBuilder out = new StringBuilder("[");
		int count = 0;
		for (SimulationExtension extension : simulation.getSimulationExtensions()) {
			out.append(count++ > 0 ? ", " : "").append(withMember(new SwingFacts.Json().put("id", extension.getId())
					.put("name", extension.getName()).toString(), "config", config(extension.getConfig())));
		}
		return out + "]";
	}

	static String config(Config config) {
		StringBuilder out = new StringBuilder("[");
		int count = 0;
		for (String key : config.keySet()) {
			Object value = config.get(key, null);
			out.append(count++ > 0 ? ", " : "").append(new SwingFacts.Json().put("key", key)
					.put("type", value == null ? "null" : value.getClass().getSimpleName())
					.put("value", String.valueOf(value)));
		}
		return out + "]";
	}

	static String jsonString(String text) {
		StringBuilder out = new StringBuilder();
		SwingFacts.Json.string(out, text);
		return out.toString();
	}

	static String jsonStrings(List<String> texts) {
		List<String> quoted = new ArrayList<>();
		for (String text : texts) {
			quoted.add(jsonString(text));
		}
		return "[" + String.join(", ", quoted) + "]";
	}

	static JPanel panel(OpenRocketDocument document, Simulation simulation) throws Exception {
		Constructor<?> constructor = Class.forName(PANEL).getDeclaredConstructor(OpenRocketDocument.class,
				Simulation.class);
		constructor.setAccessible(true);
		return (JPanel) constructor.newInstance(document, simulation);
	}

	static Object field(Object object, String name) throws Exception {
		Field field = Class.forName(PANEL).getDeclaredField(name);
		field.setAccessible(true);
		return field.get(object);
	}

	@SuppressWarnings("unchecked")
	static <T> List<T> all(Component component, Class<T> type, List<T> into) {
		if (type.isInstance(component)) {
			into.add((T) component);
		} else if (component instanceof Container container) {
			for (Component child : container.getComponents()) {
				all(child, type, into);
			}
		}
		return into;
	}
}
