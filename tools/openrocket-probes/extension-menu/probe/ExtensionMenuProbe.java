package probe;

import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Point;
import java.awt.Window;
import java.io.File;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.List;
import java.util.Set;

import javax.swing.JButton;
import javax.swing.JDialog;
import javax.swing.JFrame;
import javax.swing.JMenu;
import javax.swing.JMenuItem;
import javax.swing.JPanel;
import javax.swing.JPopupMenu;
import javax.swing.MenuElement;
import javax.swing.SwingUtilities;
import javax.swing.Timer;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.simulation.extension.SimulationExtension;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.Config;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 3, part E5 (from the M7 extensions scout's ExtensionsProbe): the "Add extension" menu of
 * OpenRocket's simulation options tab (SimulationOptionsPanel, swing gui/simulation/, made by reflection over an
 * example's simulation and its document) and what its items and the extension panels' Configure buttons do, under
 * FlatLaf Light with SwingPreferences of a fresh store and the bundled motor database, on a virtual display (a
 * configurator's dialog is a JDialog; the popup is shown over the tab in a JFrame):
 * - "== menu <example>, <simulation>": the panel's extensionMenu, walked: MENU (a submenu, then its items indented
 *   by two spaces) and ITEM lines with their text, whether enabled, whether they have an icon and their tool tip;
 * - "== popup": where "Add extension" shows the menu, relative to the button (getLocationOnScreen()), and the
 *   button's height (the frame starts left of the virtual display, so that nothing moves the menu into it);
 * - "== add A simple model rocket, <simulation>": each item of the menu but "Copy extension"'s and the Scripts
 *   submenu's (the Java code and scripting extensions QtRocket leaves out), clicked in the menu's order on one
 *   panel: the modal dialog it opens (its title; Close clicked) or none, then the extension it added (its name,
 *   id and configuration) and the number of the simulation's extensions; then the menu after the adds;
 * - "== copy": "Copy extension" > "Roll control + air-start" > "Air-start (100 m, 50 m/s)" clicked on the panel of
 *   "Simulation extensions"' first simulation: the dialog, whether the copy is the same object, its name and
 *   configuration; then the menu after the copy;
 * - "== configure Simulation extensions, <simulation>": the Configure button (the first button of an extension's
 *   panel, where it has a configurator) of each extension of the third simulation clicked: the dialog's title.
 */
public class ExtensionMenuProbe {
	private static final String PANEL = "info.openrocket.swing.gui.simulation.SimulationOptionsPanel";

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
		OpenRocketDocument simple = load("A simple model rocket");
		menu("A simple model rocket", simple, simple.getSimulation(0));
		OpenRocketDocument extensions = load("Simulation extensions");
		for (Simulation simulation : extensions.getSimulations()) {
			menu("Simulation extensions", extensions, simulation);
		}
		OpenRocketDocument scripting = load("Simulation scripting");
		menu("Simulation scripting", scripting, scripting.getSimulation(0));
		popup();
		adds();
		copy();
		configure();
	}

	// ------------------------------------------------------------------------------------------- the menu

	static void menu(String example, OpenRocketDocument document, Simulation simulation) throws Exception {
		System.out.println("== menu " + example + ", " + simulation.getName());
		walkMenu(extensionMenu(panel(document, simulation)), "  ");
	}

	static void walkMenu(MenuElement menu, String indent) {
		for (MenuElement element : menu.getSubElements()) {
			if (element instanceof JMenu submenu) {
				System.out.println(indent + "MENU [" + submenu.getText() + "] enabled=" + submenu.isEnabled());
				walkMenu(submenu.getPopupMenu(), indent + "  ");
			} else if (element instanceof JMenuItem item) {
				System.out.println(indent + "ITEM [" + item.getText() + "] enabled=" + item.isEnabled() + " icon="
						+ (item.getIcon() != null) + " tip=" + item.getToolTipText());
			} else if (element instanceof JPopupMenu popup) {
				walkMenu(popup, indent);
			} else {
				System.out.println(indent + "OTHER " + element.getClass().getSimpleName());
			}
		}
	}

	static void popup() throws Exception {
		System.out.println("== popup");
		OpenRocketDocument document = load("A simple model rocket");
		JPanel panel = panel(document, document.getSimulation(0));
		JFrame frame = new JFrame();
		frame.add(panel);
		frame.pack();
		// The virtual display is 640 pixels wide: the frame starts left of it, so that the menu fits right of the
		// button and nothing moves it.
		frame.setLocation(-400, 0);
		frame.setVisible(true);
		JButton add = button(panel, "Add extension");
		add.doClick();
		JPopupMenu menu = extensionMenu(panel);
		Point button = add.getLocationOnScreen();
		Point shown = menu.getLocationOnScreen();
		System.out.println("  POPUP visible=" + menu.isVisible() + " at x=" + (shown.x - button.x) + " y="
				+ (shown.y - button.y) + " button height=" + add.getHeight());
		menu.setVisible(false);
		frame.dispose();
	}

	// -------------------------------------------------------------------------------------- the actions

	static void adds() throws Exception {
		OpenRocketDocument document = load("A simple model rocket");
		Simulation simulation = document.getSimulation(0);
		System.out.println("== add A simple model rocket, " + simulation.getName());
		JPanel panel = panel(document, simulation);
		JPopupMenu menu = extensionMenu(panel);
		List<String[]> items = new ArrayList<>();
		collectItems(menu, new ArrayList<>(), items);
		for (String[] path : items) {
			JMenuItem item = findItem(menu, path, 0);
			String dialog = whileModal(item::doClick);
			List<SimulationExtension> list = simulation.getSimulationExtensions();
			SimulationExtension added = list.get(list.size() - 1);
			System.out.println("  STEP add [" + String.join(" > ", path) + "] dialog=" + dialog + " | added name=["
					+ added.getName() + "] id=" + added.getId() + " config=" + config(added.getConfig())
					+ " extensions=" + list.size());
		}
		System.out.println("== menu after the adds: A simple model rocket, " + simulation.getName());
		walkMenu(menu, "  ");
	}

	/** The paths of the items of @p menu, but Copy extension's and the Scripts submenu's, in the menu's order. */
	static void collectItems(MenuElement menu, List<String> path, List<String[]> into) {
		for (MenuElement element : menu.getSubElements()) {
			if (element instanceof JMenu submenu) {
				if (submenu.getText().equals("Copy extension") || submenu.getText().equals("Scripts")) {
					continue;
				}
				List<String> inner = new ArrayList<>(path);
				inner.add(submenu.getText());
				collectItems(submenu.getPopupMenu(), inner, into);
			} else if (element instanceof JMenuItem item) {
				List<String> full = new ArrayList<>(path);
				full.add(item.getText());
				into.add(full.toArray(new String[0]));
			} else if (element instanceof JPopupMenu popup) {
				collectItems(popup, path, into);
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

	static void copy() throws Exception {
		System.out.println("== copy");
		OpenRocketDocument document = load("Simulation extensions");
		Simulation first = document.getSimulation(0);
		JPanel panel = panel(document, first);
		JPopupMenu menu = extensionMenu(panel);
		SimulationExtension source = document.getSimulation(2).getSimulationExtensions().get(1);
		JMenuItem copy = findItem(menu,
				new String[] { "Copy extension", "Roll control + air-start", "Air-start (100 m, 50 m/s)" }, 0);
		String dialog = whileModal(copy::doClick);
		SimulationExtension copied = first.getSimulationExtensions().get(0);
		System.out.println("  STEP copy [Copy extension > Roll control + air-start > Air-start (100 m, 50 m/s)] dialog="
				+ dialog + " | same object=" + (copied == source) + " name=[" + copied.getName() + "] id="
				+ copied.getId() + " config=" + config(copied.getConfig()) + " extensions="
				+ first.getSimulationExtensions().size());
		System.out.println("== menu after the copy: Simulation extensions, " + first.getName());
		walkMenu(menu, "  ");
	}

	static void configure() throws Exception {
		OpenRocketDocument document = load("Simulation extensions");
		Simulation simulation = document.getSimulation(2);
		System.out.println("== configure Simulation extensions, " + simulation.getName());
		JPanel panel = panel(document, simulation);
		Container list = (Container) field(panel, "currentExtensions");
		for (Component row : list.getComponents()) {
			List<JButton> buttons = all(row, JButton.class, new ArrayList<>());
			String name = all(row, javax.swing.JLabel.class, new ArrayList<>()).get(0).getText();
			String dialog = whileModal(buttons.get(0)::doClick);
			System.out.println("  STEP configure [" + name + "] buttons=" + buttons.size() + " dialog=" + dialog);
		}
	}

	// ---------------------------------------------------------------------------------------- the dialog

	interface ThrowingRunnable {
		void run() throws Exception;
	}

	/**
	 * Runs @p action; the modal dialog it shows, if any, is closed from a timer (its Close button): "[<title>]", or
	 * "none" when it shows none.
	 */
	static String whileModal(ThrowingRunnable action) throws Exception {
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
					title[0] = ((JDialog) window).getTitle();
					button(((JDialog) window).getContentPane(), "Close").doClick();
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
		return title[0] == null ? "none" : "[" + title[0] + "]";
	}

	// --------------------------------------------------------------------------------------- the objects

	static JPanel panel(OpenRocketDocument document, Simulation simulation) throws Exception {
		Constructor<?> constructor = Class.forName(PANEL).getDeclaredConstructor(OpenRocketDocument.class,
				Simulation.class);
		constructor.setAccessible(true);
		return (JPanel) constructor.newInstance(document, simulation);
	}

	static JPopupMenu extensionMenu(JPanel panel) throws Exception {
		return (JPopupMenu) field(panel, "extensionMenu");
	}

	static Object field(Object object, String name) throws Exception {
		Field field = Class.forName(PANEL).getDeclaredField(name);
		field.setAccessible(true);
		return field.get(object);
	}

	static JButton button(Component component, String text) {
		for (JButton button : all(component, JButton.class, new ArrayList<>())) {
			if (text.equals(button.getText())) {
				return button;
			}
		}
		throw new IllegalStateException("no button " + text);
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

	static OpenRocketDocument load(String example) throws Exception {
		File repo = new File(System.getProperty("qtrocket.repo"));
		return new GeneralRocketLoader(new File(repo, "data/examples/" + example + ".ork")).load();
	}

	static void bootstrap() throws Exception {
		File repo = new File(System.getProperty("qtrocket.repo"));
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase
				.readDatabase(new File(repo, "data/motors/initial_motors.db"))) {
			motors.addMotor(motor);
		}
		ComponentPresetDatabase presets = new ComponentPresetDatabase();
		Module overrides = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class).in(Scopes.SINGLETON);
				bind(ComponentPresetDao.class).toInstance(presets);
				bind(ThrustCurveMotorSetDatabase.class).toInstance(motors);
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(overrides),
				new PluginModule()));
	}
}
