package probe;

import java.io.File;
import java.io.Reader;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeSet;

import javax.swing.Action;
import javax.swing.tree.DefaultTreeSelectionModel;
import javax.swing.tree.TreeSelectionModel;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.appearance.Appearance;
import info.openrocket.core.appearance.defaults.DefaultAppearance;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.ORColor;
import info.openrocket.swing.gui.main.DocumentSelectionModel;
import info.openrocket.swing.gui.main.RocketActions;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 5 run 3, part P2 (plan 12.6's exit check E2: OpenDesignsExitGolden's same-colour selections): what
 * OpenRocket's Edit > Select > Components of same color (RocketActions.SelectSameColorAction, swing
 * gui/main/RocketActions.java, the Edit menu's and the popup's Select item) selects for each massive component of
 * the 66 designs of QtRocket's exit suite OpenDesignsExitGolden, headless on OpenRocket's core with ServicesForTesting
 * and SwingPreferences of a fresh store.
 * <p>
 * The designs are the suite's, in its order (tools/openrocket-gui-pins/open-designs/designs.py's list, made here
 * from tests/data/goldens/manifest.json the same way): the sixteen examples (data/examples), their re-saves, the test
 * rockets' re-saves, the legacy and coverage re-saves, then the design OpenRocket's GUI built from scratch. Each is
 * loaded with an empty motor database and no component presets: what the action reads (the components'
 * appearances, and DefaultAppearance's of a component without one) depends on neither (the loads' warnings are not
 * printed).
 * <p>
 * RocketActions is allocated without its constructor (it needs a BasicFrame and a SimulationPanel), as
 * tools/openrocket-gui-pins/actions-rules' ActionsRulesProbe allocates it, with the design's document, its rocket and
 * a DocumentSelectionModel over a DefaultTreeSelectionModel in DISCONTIGUOUS_TREE_SELECTION mode (a JTree's, whose
 * order of selection paths the model keeps). For each massive component in tree order (the rocket's pre-order, the
 * Rocket first: index 0) the component alone is selected (DocumentSelectionModel.setSelectedComponent()), the
 * action's enabled rule is run (its clipboardChanged()), the action is performed, and the selection it leaves
 * (getSelectedComponents(), in its order) is printed as tree indices.
 * <p>
 * Output, for each design:
 * <ul>
 * <li>== name kind</li>
 * <li>C index class 'name' massive=bool own|default paint=r,g,b,a (every component in tree order: whether it has an
 * appearance of its own, and the paint the action compares: its own appearance's, else DefaultAppearance's; "null"
 * for none)</li>
 * <li>S index enabled=bool: the selection the action left, as tree indices in its order</li>
 * <li>G the groups: the distinct selections as sets, each in tree order, separated by " | ", in the order of their
 * first index</li>
 * <li>structure: whether every selection is its component followed by the rest of its group in tree order, and
 * every massive component in exactly one group (QtRocket's test rebuilds the selections from the groups)</li>
 * </ul>
 * tests/gui/exit/open_designs_exit_tests.cpp (OpenDesignsExitGolden.SelectsTheComponentsOfTheSameColorAsOpenRocket)
 * pins the G lines by hand in tests/gui/exit/OpenDesignsSameColorPins.h.
 */
public final class SameColorSelectionProbe {

	static Object unsafe;
	static RocketActions actions;
	static DefaultTreeSelectionModel treeSelection;
	static DocumentSelectionModel selection;

	public static void main(String[] args) throws Exception {
		Module swing = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
				// What the action reads depends on no motor and no preset: empty databases.
				bind(ComponentPresetDao.class).toInstance(new ComponentPresetDatabase());
				bind(ThrustCurveMotorSetDatabase.class).toInstance(new ThrustCurveMotorSetDatabase());
				bind(MotorDatabase.class).to(ThrustCurveMotorSetDatabase.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swing),
				new PluginModule()));
		Field field = Class.forName("sun.misc.Unsafe").getDeclaredField("theUnsafe");
		field.setAccessible(true);
		unsafe = field.get(null);

		Path repo = Path.of(System.getProperty("qtrocket.repo"));
		Map<String, String[]> designs = designs(repo);
		System.out.println("# designs: " + designs.size());
		for (Map.Entry<String, String[]> design : designs.entrySet()) {
			design(design.getKey(), design.getValue()[0], new File(design.getValue()[1]));
		}
		System.exit(0);
	}

	// ------------------------------------------------------------------------------------------ the designs

	static String testName(String text) {
		return text.replace('-', '_');
	}

	/** designs.py's list: name to {kind, file}, in its order. */
	static Map<String, String[]> designs(Path repo) throws Exception {
		Path goldens = repo.resolve("tests/data/goldens");
		JsonObject manifest;
		try (Reader reader = Files.newBufferedReader(goldens.resolve("manifest.json"), StandardCharsets.UTF_8)) {
			manifest = JsonParser.parseReader(reader).getAsJsonObject();
		}
		Map<String, String[]> designs = new LinkedHashMap<>();
		List<JsonObject> examples = new ArrayList<>();
		for (JsonElement input : manifest.getAsJsonArray("inputs")) {
			if (input.getAsJsonObject().get("kind").getAsString().equals("example")) {
				examples.add(input.getAsJsonObject());
			}
		}
		for (JsonObject example : examples) {
			designs.put(testName(example.get("name").getAsString()),
					new String[] {"example", repo.resolve(example.get("source").getAsString()).toString()});
		}
		for (JsonObject example : examples) {
			designs.put("resave_" + testName(example.get("name").getAsString()),
					new String[] {"example-resave", goldens.resolve(example.get("resave").getAsString()).toString()});
		}
		for (JsonElement input : manifest.getAsJsonArray("inputs")) {
			JsonObject rocket = input.getAsJsonObject();
			if (rocket.get("kind").getAsString().equals("testrocket")) {
				designs.put(testName(rocket.get("name").getAsString()),
						new String[] {"testrocket", goldens.resolve(rocket.get("resave").getAsString()).toString()});
			}
		}
		for (String kind : new String[] {"legacy", "coverage"}) {
			for (JsonElement input : manifest.getAsJsonObject("resaves").getAsJsonArray("inputs")) {
				JsonObject resave = input.getAsJsonObject();
				if (resave.get("kind").getAsString().equals(kind)) {
					designs.put(testName(resave.get("name").getAsString()),
							new String[] {kind, goldens.resolve(resave.get("resave").getAsString()).toString()});
				}
			}
		}
		designs.put("gui_from_scratch",
				new String[] {"gui", goldens.resolve("gui/from-scratch/rocket.ork").toString()});
		for (Map.Entry<String, String[]> design : designs.entrySet()) {
			if (!new File(design.getValue()[1]).isFile()) {
				throw new IllegalStateException("no file " + design.getValue()[1] + " for " + design.getKey());
			}
		}
		return designs;
	}

	// ------------------------------------------------------------------------------------------ the action

	@SuppressWarnings("unchecked")
	static <T> T allocate(Class<T> type) throws Exception {
		return (T) unsafe.getClass().getMethod("allocateInstance", Class.class).invoke(unsafe, type);
	}

	static void setField(Object object, Class<?> type, String name, Object value) throws Exception {
		Field field = type.getDeclaredField(name);
		field.setAccessible(true);
		field.set(object, value);
	}

	/** RocketActions' SelectSameColorAction of the probe's RocketActions. */
	static Action sameColorAction() throws Exception {
		Class<?> type = Class.forName("info.openrocket.swing.gui.main.RocketActions$SelectSameColorAction");
		Object action = allocate(type);
		for (Class<?> k = type; k != null && k.getName().startsWith("info.openrocket.swing.gui.main.RocketActions$");
				k = k.getSuperclass()) {
			setField(action, k, "this$0", actions);
		}
		return (Action) action;
	}

	static boolean enabled(Action action) throws Exception {
		Method rule = action.getClass().getDeclaredMethod("clipboardChanged");
		rule.setAccessible(true);
		rule.invoke(action);
		return action.isEnabled();
	}

	static String paintText(ORColor paint) {
		return paint == null ? "null"
				: paint.getRed() + "," + paint.getGreen() + "," + paint.getBlue() + "," + paint.getAlpha();
	}

	static void design(String name, String kind, File file) throws Exception {
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		Rocket rocket = document.getRocket();
		actions = allocate(RocketActions.class);
		treeSelection = new DefaultTreeSelectionModel();
		treeSelection.setSelectionMode(TreeSelectionModel.DISCONTIGUOUS_TREE_SELECTION);
		selection = new DocumentSelectionModel(document);
		selection.attachComponentTreeSelectionModel(treeSelection);
		setField(actions, RocketActions.class, "document", document);
		setField(actions, RocketActions.class, "rocket", rocket);
		setField(actions, RocketActions.class, "selectionModel", selection);

		System.out.println("== " + name + " " + kind);
		List<RocketComponent> components = new ArrayList<>();
		for (RocketComponent c : rocket) {
			components.add(c);
		}
		for (int i = 0; i < components.size(); i++) {
			RocketComponent c = components.get(i);
			Appearance own = c.getAppearance();
			Appearance compared = own == null ? DefaultAppearance.getDefaultAppearance(c) : own;
			System.out.println("C " + i + " " + c.getClass().getSimpleName() + " '" + c.getName() + "' massive="
					+ c.isMassive() + " " + (own == null ? "default" : "own") + " paint="
					+ paintText(compared == null ? null : compared.getPaint()));
		}
		Map<String, TreeSet<Integer>> groups = new LinkedHashMap<>();
		List<String> problems = new ArrayList<>();
		Action action = sameColorAction();
		for (int i = 0; i < components.size(); i++) {
			if (!components.get(i).isMassive()) {
				continue;
			}
			selection.setSelectedComponent(components.get(i));
			boolean enabled = enabled(action);
			action.actionPerformed(null);
			List<Integer> selected = new ArrayList<>();
			for (RocketComponent c : selection.getSelectedComponents()) {
				selected.add(components.indexOf(c));
			}
			StringBuilder line = new StringBuilder("S " + i + " enabled=" + enabled + ":");
			for (int index : selected) {
				line.append(' ').append(index);
			}
			System.out.println(line);
			TreeSet<Integer> group = new TreeSet<>(selected);
			groups.putIfAbsent(group.toString(), group);
			// The structure QtRocket's test rebuilds the selection from: the component, then the rest of its group.
			List<Integer> rebuilt = new ArrayList<>();
			rebuilt.add(i);
			for (int index : group) {
				if (index != i) {
					rebuilt.add(index);
				}
			}
			if (!rebuilt.equals(selected) || selected.size() != group.size()) {
				problems.add("selection of " + i + " is not its component followed by its group in tree order");
			}
		}
		List<TreeSet<Integer>> ordered = new ArrayList<>(groups.values());
		ordered.sort((a, b) -> Integer.compare(a.first(), b.first()));
		for (int i = 0; i < components.size(); i++) {
			if (!components.get(i).isMassive()) {
				continue;
			}
			int count = 0;
			for (TreeSet<Integer> group : ordered) {
				count += group.contains(i) ? 1 : 0;
			}
			if (count != 1) {
				problems.add("massive component " + i + " is in " + count + " groups");
			}
		}
		StringBuilder line = new StringBuilder("G");
		for (int g = 0; g < ordered.size(); g++) {
			line.append(g == 0 ? " " : " | ");
			StringBuilder group = new StringBuilder();
			for (int index : ordered.get(g)) {
				group.append(group.length() == 0 ? "" : " ").append(index);
			}
			line.append(group);
		}
		System.out.println(line);
		System.out.println("structure: " + (problems.isEmpty() ? "as QtRocket's test rebuilds it" : problems));
	}
}
