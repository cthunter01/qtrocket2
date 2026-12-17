package probe;

import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Window;
import java.awt.event.FocusEvent;
import java.awt.event.FocusListener;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Set;
import java.util.function.Consumer;

import javax.swing.JButton;
import javax.swing.JComponent;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JRootPane;
import javax.swing.JSlider;
import javax.swing.JSpinner;
import javax.swing.JTextField;
import javax.swing.KeyStroke;
import javax.swing.SwingUtilities;
import javax.swing.Timer;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Key;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.simulation.extension.SimulationExtensionProvider;
import info.openrocket.core.simulation.extension.example.AirStart;
import info.openrocket.core.simulation.extension.example.RollControl;
import info.openrocket.core.simulation.extension.example.StopSimulation;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Config;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.swing.simulation.extension.AbstractSwingSimulationExtensionConfigurator;
import info.openrocket.swing.simulation.extension.SwingSimulationExtensionConfigurator;
import info.openrocket.swing.simulation.extension.example.AirStartConfigurator;
import info.openrocket.swing.simulation.extension.example.RollControlConfigurator;
import info.openrocket.swing.simulation.extension.example.StopSimulationConfigurator;

/**
 * Milestone 7 run 3, part E4 (from the M7 extensions scout's ExtensionsProbe): OpenRocket's three extension
 * configurators (swing simulation/extension/: AbstractSwingSimulationExtensionConfigurator and example/'s
 * AirStartConfigurator, RollControlConfigurator and StopSimulationConfigurator), made by the injector, under FlatLaf
 * Light with SwingPreferences of a fresh store, on a virtual display (configure()'s dialog is a JDialog):
 * - "== configurators": the injector's configurators, in its order, and the one findConfigurator() would find for
 *   each extension of each provider (the providers in the injector's order);
 * - "== panel <extension>": getConfigurationComponent() of a new extension (the provider's instance, its defaults),
 *   widget by widget: LABEL, SPINNER (the editor's text, the model's value, next and previous value), UNIT (the unit
 *   selector's unit), SLIDER (its range and value), TEXT (a text field);
 * - "== dialog <extension>": configure()'s dialog: its title, modality, default button, whether Escape closes it,
 *   whether it is resizable, its content; then Close;
 * - "== edits <extension>": the edits of the scout's probe through the spinners (in the displayed unit), the sliders
 *   and the fin set name's field, with the extension's configuration after each;
 * - "== slider ends RollControl": each Roll Control slider of a new extension moved to its ends, 1000 and then 0,
 *   and the value each set (OpenRocket bug 139: every slider spans 0..1000 in SI units);
 * - "== beyond StopSimulation": the panel of a Stop Simulation whose stored count lies outside its slider's range
 *   (OpenRocket bug 170: BasicSlider's model refuses it, and the configurator cannot be made).
 */
public class ExtensionConfiguratorsProbe {

	public static void main(String[] args) throws Exception {
		bootstrap();
		UITheme.Themes.LIGHT.applyTheme();
		int status = 0;
		try {
			SwingUtilities.invokeAndWait(() -> {
				try {
					run();
				} catch (Exception e) {
					throw new RuntimeException(e);
				}
			});
		} catch (Exception e) {
			e.printStackTrace();
			status = 1;
		}
		System.out.flush();
		System.exit(status);
	}

	static void run() throws Exception {
		configurators();
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		Simulation simulation = new Simulation(document, document.getRocket());
		for (Class<?> type : new Class<?>[] { AirStart.class, RollControl.class, StopSimulation.class }) {
			SimulationExtension extension = instance(type);
			System.out.println("== panel " + type.getSimpleName());
			walk(component(extension, simulation), "  ");
		}
		for (Class<?> type : new Class<?>[] { AirStart.class, RollControl.class, StopSimulation.class }) {
			SimulationExtension extension = instance(type);
			System.out.println("== dialog " + type.getSimpleName());
			whileModal(() -> configurator(extension).configure(extension, simulation, null),
					ExtensionConfiguratorsProbe::dialog);
			System.out.println("  config after Close " + config(extension.getConfig()));
		}
		airStartEdits(simulation);
		rollControlEdits(simulation);
		stopSimulationEdits(simulation);
		rollControlSliderEnds(simulation);
		beyond(simulation);
	}

	// -------------------------------------------------------------------------------------- configurators

	static void configurators() {
		System.out.println("== configurators");
		Set<SwingSimulationExtensionConfigurator> configurators = Application.getInjector()
				.getInstance(new Key<Set<SwingSimulationExtensionConfigurator>>() {
				});
		for (SwingSimulationExtensionConfigurator configurator : configurators) {
			System.out.println("  CONFIGURATOR " + configurator.getClass().getSimpleName());
		}
		for (SimulationExtensionProvider provider : providers()) {
			for (String id : provider.getIds()) {
				SimulationExtension extension = provider.getInstance(id);
				String found = "none";
				for (SwingSimulationExtensionConfigurator configurator : configurators) {
					if (configurator.support(extension)) {
						found = configurator.getClass().getSimpleName();
						break;
					}
				}
				System.out.println("  EXTENSION " + id + " configurator=" + found);
			}
		}
	}

	// --------------------------------------------------------------------------------------------- edits

	static void airStartEdits(Simulation simulation) throws Exception {
		System.out.println("== edits AirStart");
		AirStart air = (AirStart) instance(AirStart.class);
		JPanel panel = component(air, simulation);
		List<JSpinner> spinners = all(panel, JSpinner.class, new ArrayList<>());
		List<JSlider> sliders = all(panel, JSlider.class, new ArrayList<>());
		spinners.get(0).setValue(250.0);
		spinners.get(1).setValue(0.005);
		System.out.println("  STEP altitude 250, velocity 0.005 | name=[" + air.getName() + "] config="
				+ config(air.getConfig()));
		spinners.get(1).setValue(-5.0);
		System.out.println("  STEP velocity -5 | name=[" + air.getName() + "] config=" + config(air.getConfig()));
		sliders.get(0).setValue(500);
		sliders.get(1).setValue(1000);
		System.out.println("  STEP sliders 500, 1000 | name=[" + air.getName() + "] config="
				+ config(air.getConfig()));
		spinners.get(0).setValue(5000.0);
		System.out.println("  STEP altitude 5000 | slider=" + sliders.get(0).getValue() + " name=[" + air.getName()
				+ "]");
		spinners.get(0).setValue(2000000.0);
		System.out.println("  STEP altitude 2000000 | launchAltitude=" + air.getLaunchAltitude() + " slider="
				+ sliders.get(0).getValue());
	}

	static void rollControlEdits(Simulation simulation) throws Exception {
		System.out.println("== edits RollControl");
		RollControl roll = (RollControl) instance(RollControl.class);
		JPanel panel = component(roll, simulation);
		List<JSpinner> spinners = all(panel, JSpinner.class, new ArrayList<>());
		List<JSlider> sliders = all(panel, JSlider.class, new ArrayList<>());
		sliders.get(3).setValue(1);
		System.out.println("  STEP max fin angle slider 0 -> 1 | maxFinAngle=" + roll.getMaxFinAngle());
		sliders.get(1).setValue(0);
		System.out.println("  STEP set point slider -> 0 | setPoint=" + roll.getSetPoint());
		spinners.get(1).setValue(-20.0);
		System.out.println("  STEP set point spinner -20 (display unit) | setPoint=" + roll.getSetPoint());
		spinners.get(4).setValue(0.5);
		System.out.println("  STEP KP spinner 0.5 | KP=" + roll.getKP());
		JTextField name = all(panel, JTextField.class, new ArrayList<>()).get(0);
		name.setText("CANARDS");
		System.out.println("  STEP typed CANARDS (no focus change) | controlFinName=" + roll.getControlFinName());
		for (FocusListener listener : name.getFocusListeners()) {
			if (listener.getClass().getName().contains("RollControlConfigurator")) {
				listener.focusLost(new FocusEvent(name, FocusEvent.FOCUS_LOST));
			}
		}
		System.out.println("  STEP focus lost | controlFinName=" + roll.getControlFinName() + " config="
				+ config(roll.getConfig()));
	}

	static void stopSimulationEdits(Simulation simulation) throws Exception {
		System.out.println("== edits StopSimulation");
		StopSimulation stop = (StopSimulation) instance(StopSimulation.class);
		int[] events = { 0 };
		stop.addChangeListener(event -> events[0]++);
		JPanel panel = component(stop, simulation);
		List<JSpinner> spinners = all(panel, JSpinner.class, new ArrayList<>());
		List<JSlider> sliders = all(panel, JSlider.class, new ArrayList<>());
		spinners.get(0).setValue(0);
		spinners.get(2).setValue(3);
		System.out.println("  STEP report rate 0, stop time 3 | config=" + config(stop.getConfig())
				+ " extension change events=" + events[0]);
		sliders.get(1).setValue(25000);
		System.out.println("  STEP stop step slider 25000 | stopStep=" + stop.getStopStep() + " spinner=["
				+ text(spinners.get(1)) + "]");
		spinners.get(1).setValue(60000);
		System.out.println("  STEP stop step spinner 60000 | stopStep=" + stop.getStopStep() + " slider="
				+ sliders.get(1).getValue());
	}

	static void rollControlSliderEnds(Simulation simulation) throws Exception {
		System.out.println("== slider ends RollControl");
		String[] rows = { "StartTime", "SetPoint", "FinRate", "MaxFinAngle", "KP", "KI" };
		for (int index = 0; index < rows.length; index++) {
			RollControl roll = (RollControl) instance(RollControl.class);
			JSlider slider = all(component(roll, simulation), JSlider.class, new ArrayList<>()).get(index);
			Method getter = RollControl.class.getMethod("get" + rows[index]);
			// To the far end first: a slider set to the position it shows fires nothing.
			slider.setValue(1000);
			Object atEnd = getter.invoke(roll);
			slider.setValue(0);
			Object atZero = getter.invoke(roll);
			System.out.println("  SLIDER " + rows[index] + " at 1000: " + atEnd + " at 0: " + atZero);
		}
	}

	static void beyond(Simulation simulation) throws Exception {
		System.out.println("== beyond StopSimulation");
		String[] keys = { "reportRate", "stopStep", "stopTime" };
		int[] values = { 1001, 60000, -1 };
		for (int index = 0; index < keys.length; index++) {
			StopSimulation stop = (StopSimulation) instance(StopSimulation.class);
			Config config = stop.getConfig();
			config.put(keys[index], values[index]);
			stop.setConfig(config);
			try {
				JPanel panel = component(stop, simulation);
				List<JSlider> sliders = all(panel, JSlider.class, new ArrayList<>());
				System.out.println("  " + keys[index] + "=" + values[index] + ": made, slider at "
						+ sliders.get(index).getValue());
			} catch (Exception e) {
				System.out.println("  " + keys[index] + "=" + values[index] + ": " + e.getClass().getSimpleName()
						+ ": " + e.getMessage());
			}
		}
	}

	// ---------------------------------------------------------------------------------------- the dialog

	static void dialog(Window window) {
		JDialog dialog = (JDialog) window;
		JRootPane root = dialog.getRootPane();
		Object escape = root.getInputMap(JComponent.WHEN_IN_FOCUSED_WINDOW).get(KeyStroke.getKeyStroke("ESCAPE"));
		System.out.println("  DIALOG title=[" + esc(dialog.getTitle()) + "] modality=" + dialog.getModalityType()
				+ " default=" + (root.getDefaultButton() != null ? root.getDefaultButton().getText() : "none")
				+ " escape=" + (escape != null) + " resizable=" + dialog.isResizable());
		walk(dialog.getContentPane(), "    ");
		for (JButton button : all(dialog.getContentPane(), JButton.class, new ArrayList<>())) {
			if ("Close".equals(button.getText())) {
				button.doClick();
			}
		}
		System.out.println("  DIALOG closed: visible=" + dialog.isVisible());
	}

	interface ThrowingRunnable {
		void run() throws Exception;
	}

	/** Runs @p action, which shows a modal dialog, and hands the dialog to @p answer from a timer. */
	static void whileModal(ThrowingRunnable action, Consumer<Window> answer) throws Exception {
		Set<Window> answered = Collections.newSetFromMap(new IdentityHashMap<>());
		boolean[] done = { false };
		Timer timer = new Timer(50, null);
		timer.addActionListener(event -> {
			if (done[0]) {
				return;
			}
			for (Window window : Window.getWindows()) {
				if (!answered.contains(window) && window.isShowing() && window instanceof Dialog dialog
						&& dialog.isModal()) {
					answered.add(window);
					done[0] = true;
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
		if (!done[0]) {
			System.out.println("  (no modal dialog)");
		}
	}

	// --------------------------------------------------------------------------------------------- walks

	static void walk(Component component, String indent) {
		if (component instanceof UnitSelector unit) {
			System.out.println(indent + "UNIT [" + esc(unit.getSelectedUnit().getUnit()) + "]");
		} else if (component instanceof JLabel label) {
			System.out.println(indent + "LABEL [" + esc(label.getText()) + "]");
		} else if (component instanceof JSpinner spinner) {
			System.out.println(indent + "SPINNER text=[" + text(spinner) + "] value=" + spinner.getValue() + " next="
					+ spinner.getModel().getNextValue() + " previous=" + spinner.getModel().getPreviousValue());
		} else if (component instanceof JSlider slider) {
			System.out.println(indent + "SLIDER " + slider.getMinimum() + ".." + slider.getMaximum() + " at "
					+ slider.getValue());
		} else if (component instanceof JTextField field) {
			System.out.println(indent + "TEXT [" + esc(field.getText()) + "]");
		} else if (component instanceof JButton button) {
			System.out.println(indent + "BUTTON [" + esc(button.getText()) + "]");
		} else if (component instanceof Container container) {
			for (Component child : container.getComponents()) {
				walk(child, indent);
			}
		}
	}

	static String text(JSpinner spinner) {
		return esc(((JSpinner.DefaultEditor) spinner.getEditor()).getTextField().getText());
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

	static String config(Config config) {
		StringBuilder out = new StringBuilder("{");
		for (String key : config.keySet()) {
			Object value = config.get(key, null);
			out.append(' ').append(key).append('=').append(value).append(" (")
					.append(value == null ? "null" : value.getClass().getSimpleName()).append(')');
		}
		return out.append(" }").toString();
	}

	/** @p text with a Java escape for any character outside printable ASCII. */
	static String esc(String text) {
		StringBuilder out = new StringBuilder();
		for (char c : text.toCharArray()) {
			if (c < 0x20 || c > 0x7e) {
				out.append(String.format("\\u%04X", (int) c));
			} else {
				out.append(c);
			}
		}
		return out.toString();
	}

	// --------------------------------------------------------------------------------------- the objects

	static Set<SimulationExtensionProvider> providers() {
		return Application.getInjector().getInstance(new Key<Set<SimulationExtensionProvider>>() {
		});
	}

	static SimulationExtension instance(Class<?> type) {
		for (SimulationExtensionProvider provider : providers()) {
			for (String id : provider.getIds()) {
				if (id.equals(type.getCanonicalName())) {
					return provider.getInstance(id);
				}
			}
		}
		throw new IllegalStateException("no provider of " + type);
	}

	static SwingSimulationExtensionConfigurator configurator(SimulationExtension extension) {
		for (Class<? extends SwingSimulationExtensionConfigurator> type : List.of(AirStartConfigurator.class,
				RollControlConfigurator.class, StopSimulationConfigurator.class)) {
			SwingSimulationExtensionConfigurator configurator = Application.getInjector().getInstance(type);
			if (configurator.support(extension)) {
				return configurator;
			}
		}
		throw new IllegalStateException("no configurator of " + extension.getId());
	}

	/** getConfigurationComponent() of @p extension's configurator, in a new panel as configure() makes it. */
	static JPanel component(SimulationExtension extension, Simulation simulation) throws Exception {
		JPanel sub = new JPanel(new net.miginfocom.swing.MigLayout("fill, ins 0"));
		Method method = AbstractSwingSimulationExtensionConfigurator.class.getDeclaredMethod(
				"getConfigurationComponent", SimulationExtension.class, Simulation.class, JPanel.class);
		method.setAccessible(true);
		try {
			return (JPanel) method.invoke(configurator(extension), extension, simulation, sub);
		} catch (InvocationTargetException e) {
			throw (Exception) e.getCause();
		}
	}

	static void bootstrap() {
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
