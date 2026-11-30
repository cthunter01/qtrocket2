package probe;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Module;
import com.google.inject.Scopes;
import com.google.inject.util.Modules;
import info.openrocket.core.database.ComponentPresetDao;
import info.openrocket.core.database.ComponentPresetDatabase;
import info.openrocket.core.database.Database;
import info.openrocket.core.database.Databases;
import info.openrocket.core.database.motor.MotorDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSQLiteDatabase;
import info.openrocket.core.database.motor.ThrustCurveMotorSetDatabase;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.GeneralRocketSaver;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.material.Material;
import info.openrocket.core.material.MaterialGroup;
import info.openrocket.core.motor.ThrustCurveMotor;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.Parachute;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.startup.Application;
import info.openrocket.swing.gui.adaptors.DoubleModel;
import info.openrocket.swing.gui.adaptors.MaterialModel;
import info.openrocket.swing.gui.components.StyledLabel;
import info.openrocket.swing.gui.dialogs.CustomMaterialDialog;
import info.openrocket.swing.gui.dialogs.preferences.MaterialEditPanel;
import info.openrocket.swing.gui.main.BasicFrame;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.PreferencesExporter;
import info.openrocket.swing.gui.util.PreferencesImporter;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Dialog;
import java.awt.Window;
import java.io.File;
import java.io.FileOutputStream;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.Collections;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.prefs.Preferences;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JDialog;
import javax.swing.JLabel;
import javax.swing.JOptionPane;
import javax.swing.JSpinner;
import javax.swing.JTable;
import javax.swing.JTextField;
import javax.swing.RowSorter;
import javax.swing.SortOrder;
import javax.swing.SwingUtilities;
import javax.swing.Timer;

/**
 * OpenRocket's Materials preference page (swing gui/dialogs/preferences/MaterialEditPanel.java) and its custom material
 * dialog (gui/dialogs/CustomMaterialDialog.java), for QtRocket's gui-pins family materials (Milestone 5, run 1, part
 * N4; the parts M1 and M3 of run 2 pin their dialog and page against it): from the M5 materials scout's MaterialsProbe
 * and MaterialsFramesProbe, with real BasicFrames (made, never shown: the page's in-use checks walk
 * BasicFrame.getAllFrames()) under xvfb-run.
 * <p>
 * The environment is the other families': swing's ServicesForTesting with one SwingPreferences (Scopes.SINGLETON, as
 * OpenRocket's GuiModule binds it) in generate.sh's fresh store, FlatLaf Light, the bundled motor database
 * (-Dprobe.motors), no component presets, the design estimate off, and the translator that records the keys it is
 * asked for (RecordingTranslator: a dialog's keys are narrowed to those asked for while it was made). The UUIDs are
 * seeded (DeterministicUuids) from each table's, dialog's and scenario's id before its designs are built. Between them
 * the application's material databases are put back to the built-in materials (the instances of the start, with their
 * flags), the store's userMaterials node is cleared and every frame is closed.
 * <p>
 * Output, one record per line, its kind and a JSON object separated by a tab:
 * <ul>
 * <li>TABLE: the page's table over a design ("new": a new design; "document-materials": a design with a document
 * material and an application user material of each type): the setup, the columns (name and the class the row sorter
 * reads), every row (the material and the texts its cells' renderer shows, whether the renderer draws it grey), the
 * enabled states of New, Edit, Delete and Revert all with no selection, with each row selected alone and with two
 * rows selected (the lowest acts), and a sequence of header clicks (the row sorter's toggleSortOrder) with the sort
 * keys and the view's model rows after each, and the view rows the renderer draws in the wrong colour (OpenRocket bug
 * 77: it reads the material of the view row's index as a model row)</li>
 * <li>DIALOG: the custom material dialog as it opens from the page (New; Edit of a built-in, an application user and a
 * document material) and from a material combo box's "Add custom material" (MaterialModel.addCustomMaterial() of a
 * bulk, a surface and a line material), and after the type combo's Surface and Line: its head (title, modality, the
 * default button, the fields' values and minimums, OK's enabled state), then its walk (E lines, SwingFacts' format) up
 * to END</li>
 * <li>SCENARIO: an action of the page (New, Edit, Delete, Revert all), of a combo box or of the preferences dialog
 * (Cancel, Reset), with its setup, the dialogs it shows and how the probe answers them, and the state before and after
 * (OpenRocket's): the application's user materials, the store's userMaterials node, each design's components with their
 * materials and its document materials, saved state and undo, the page's rows of user and document materials and its
 * buttons. Where one of OpenRocket's bugs 73-85 changes the result, "qtRocket" holds the result QtRocket's fix gives,
 * computed here by the rule "rules" states (bug 75 is fixed by construction: QtRocket's materials are values)</li>
 * </ul>
 * Messages that list designs (OpenRocket's in-use messages, whose designs come from a HashMap keyed by documents with
 * the identity hash) have their design lines sorted; "lines" holds them.
 * <p>
 * usage: MaterialsProbe
 */
public class MaterialsProbe {

	static SwingPreferences prefs;

	/** The built-in materials of the three application databases as the start left them (instances, in order). */
	static final List<List<Material>> BUILTINS = new ArrayList<>();

	/** The databases BUILTINS holds, BULK, SURFACE, LINE. */
	static List<Database<Material>> databases() {
		return List.of(Databases.BULK_MATERIAL, Databases.SURFACE_MATERIAL, Databases.LINE_MATERIAL);
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			bootstrap();
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				prefs = (SwingPreferences) Application.getPreferences();
				prefs.setComputeFlightInBackground(false);
				for (Database<Material> db : databases()) {
					BUILTINS.add(new ArrayList<>(db));
				}
				tables();
				dialogs();
				scenarios();
			});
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

	static IllegalStateException fail(String message) {
		return new IllegalStateException(message);
	}

	// ------------------------------------------------------------------------------------ the environment

	/** Puts the application back as the start left it: no frame, the built-in materials only, no stored ones. */
	static void reset(String seed) throws Exception {
		for (BasicFrame frame : new ArrayList<>(BasicFrame.getAllFrames())) {
			BasicFrame.getAllFrames().remove(frame);
			frame.dispose();
		}
		List<Database<Material>> dbs = databases();
		for (int i = 0; i < dbs.size(); i++) {
			Database<Material> db = dbs.get(i);
			List<Material> builtins = BUILTINS.get(i);
			for (Iterator<Material> it = db.iterator(); it.hasNext();) {
				Material m = it.next();
				if (!containsSame(builtins, m)) {
					it.remove();
				}
			}
			for (Material m : builtins) {
				m.setDocumentMaterial(false);
				if (!containsSame(db, m)) {
					db.add(m);
				}
			}
			List<Material> now = new ArrayList<>(db);
			if (now.size() != builtins.size()) {
				throw fail("the database of " + builtins.get(0).getType() + " is not back to its built-in materials");
			}
			for (int j = 0; j < now.size(); j++) {
				if (now.get(j) != builtins.get(j)) {
					throw fail("the database of " + builtins.get(0).getType() + " is in another order");
				}
			}
		}
		prefs.getNode("userMaterials").clear();
		DeterministicUuids.reseed("materials " + seed);
	}

	static boolean containsSame(Iterable<Material> materials, Material m) {
		for (Material x : materials) {
			if (x == m) {
				return true;
			}
		}
		return false;
	}

	/** A frame over @p doc (made, never shown). */
	static BasicFrame frame(OpenRocketDocument doc) {
		return new BasicFrame(doc);
	}

	// ------------------------------------------------------------------------------------ designs

	/** A new design with a nose cone "Nose" and a body tube "Tube" in its sustainer. */
	static OpenRocketDocument newDesign() {
		OpenRocketDocument doc = OpenRocketDocumentFactory.createNewRocket();
		AxialStage stage = doc.getRocket().getStage(0);
		NoseCone nose = new NoseCone();
		nose.setName("Nose");
		stage.addChild(nose);
		BodyTube tube = new BodyTube();
		tube.setName("Tube");
		stage.addChild(tube);
		return doc;
	}

	static NoseCone nose(OpenRocketDocument doc) {
		return (NoseCone) doc.getRocket().getStage(0).getChild(0);
	}

	static BodyTube tube(OpenRocketDocument doc) {
		return (BodyTube) doc.getRocket().getStage(0).getChild(1);
	}

	static Material material(Material.Type type, String name, double density, double shear, MaterialGroup group,
			boolean document) {
		return Material.newMaterial(type, name, density, shear, group, true, document);
	}

	/** Saves @p doc into the probe's temporary directory as @p name and opens it again (doc.getFile() is the file). */
	static OpenRocketDocument reload(OpenRocketDocument doc, String name, List<String> warnings) throws Exception {
		File file = new File(System.getProperty("java.io.tmpdir"), name);
		new GeneralRocketSaver().save(file, doc);
		GeneralRocketLoader loader = new GeneralRocketLoader(file);
		OpenRocketDocument loaded = loader.load();
		loaded.setFile(file);
		loaded.setSaved(true);
		if (warnings != null) {
			for (Object w : loader.getWarnings()) {
				warnings.add(String.valueOf(w));
			}
		}
		return loaded;
	}

	// ------------------------------------------------------------------------------------ JSON

	static SwingFacts.Json mat(Material m) {
		return new SwingFacts.Json().put("type", m.getType().name()).put("name", m.getName())
				.put("density", m.getDensity()).put("shear", m.getInPlaneShearModulus())
				.put("group", m.getGroup().getDatabaseString()).put("userDefined", m.isUserDefined())
				.put("documentMaterial", m.isDocumentMaterial());
	}

	/** A component's material: its value and whether it is user-defined (the flag of a document material follows the instance in OpenRocket). */
	static SwingFacts.Json componentMat(Material m) {
		return new SwingFacts.Json().put("type", m.getType().name()).put("name", m.getName())
				.put("density", m.getDensity()).put("shear", m.getInPlaneShearModulus())
				.put("group", m.getGroup().getDatabaseString()).put("userDefined", m.isUserDefined());
	}

	static String array(List<?> values) {
		StringBuilder sb = new StringBuilder("[");
		for (int i = 0; i < values.size(); i++) {
			sb.append(i > 0 ? ", " : "").append(values.get(i));
		}
		return sb.append(']').toString();
	}

	/** A JSON value written as is (an array or object of Json values). */
	static final class Raw {
		final String text;

		Raw(String text) {
			this.text = text;
		}

		@Override
		public String toString() {
			return text;
		}
	}

	/** A JSON object with raw members (arrays of objects), written in the order they are put. */
	static final class Obj {
		private final StringBuilder sb = new StringBuilder("{");
		private boolean first = true;

		Obj raw(String key, Object value) {
			if (value == null) {
				return this;
			}
			if (!first) {
				sb.append(", ");
			}
			first = false;
			StringBuilder k = new StringBuilder();
			SwingFacts.Json.string(k, key);
			sb.append(k).append(": ").append(value);
			return this;
		}

		Obj str(String key, String value) {
			if (value == null) {
				return this;
			}
			StringBuilder v = new StringBuilder();
			SwingFacts.Json.string(v, value);
			return raw(key, v);
		}

		Obj bool(String key, boolean value) {
			return raw(key, value);
		}

		/** A double as Java 17's Double.toString() writes it (a string for NaN and the infinities). */
		Obj num(String key, double value) {
			if (Double.isNaN(value) || Double.isInfinite(value)) {
				return str(key, Double.toString(value));
			}
			return raw(key, Double.toString(value));
		}

		Obj integer(String key, long value) {
			return raw(key, value);
		}

		Obj strings(String key, List<String> values) {
			List<String> quoted = new ArrayList<>();
			for (String s : values) {
				StringBuilder v = new StringBuilder();
				SwingFacts.Json.string(v, s);
				quoted.add(v.toString());
			}
			return raw(key, array(quoted));
		}

		Obj ints(String key, List<Integer> values) {
			return raw(key, array(values));
		}

		@Override
		public String toString() {
			return sb + "}";
		}
	}

	// ------------------------------------------------------------------------------------ the page

	static JTable table(MaterialEditPanel panel) {
		return (JTable) SwingFacts.field(panel, "table");
	}

	@SuppressWarnings("unchecked")
	static List<Material> rows(MaterialEditPanel panel) {
		return (List<Material>) SwingFacts.field(panel, "materialRows");
	}

	static JButton button(MaterialEditPanel panel, String field) {
		return (JButton) SwingFacts.field(panel, field);
	}

	static Obj buttons(MaterialEditPanel panel) {
		return new Obj().bool("new", button(panel, "addButton").isEnabled())
				.bool("edit", button(panel, "editButton").isEnabled())
				.bool("delete", button(panel, "deleteButton").isEnabled())
				.bool("revertAll", button(panel, "revertButton").isEnabled());
	}

	/** The texts the renderer shows in a view row, and whether it draws the row grey. */
	static List<String> cellTexts(JTable table, int view) {
		List<String> texts = new ArrayList<>();
		for (int c = 0; c < table.getColumnCount(); c++) {
			Component r = table.prepareRenderer(table.getCellRenderer(view, c), view, c);
			texts.add(((JLabel) r).getText());
		}
		return texts;
	}

	static boolean drawnGrey(JTable table, int view) {
		Component r = table.prepareRenderer(table.getCellRenderer(view, 0), view, 0);
		return Color.GRAY.equals(r.getForeground());
	}

	/** Selects the row of the material instance @p m (by the view row of its model row). */
	static void select(MaterialEditPanel panel, Material m) {
		List<Material> rows = rows(panel);
		JTable table = table(panel);
		for (int i = 0; i < rows.size(); i++) {
			if (rows.get(i) == m) {
				int view = table.convertRowIndexToView(i);
				table.setRowSelectionInterval(view, view);
				return;
			}
		}
		throw fail("no row of " + m);
	}

	/** The rows of user-defined and document materials, with their model indices and texts. */
	static String userRows(MaterialEditPanel panel) {
		JTable table = table(panel);
		List<Material> rows = rows(panel);
		List<Object> out = new ArrayList<>();
		for (int i = 0; i < rows.size(); i++) {
			Material m = rows.get(i);
			if (m.isUserDefined() || m.isDocumentMaterial()) {
				out.add(new Obj().integer("model", i).raw("material", mat(m))
						.strings("texts", cellTexts(table, table.convertRowIndexToView(i))));
			}
		}
		return array(out);
	}

	static Obj page(MaterialEditPanel panel) {
		return new Obj().integer("rowCount", rows(panel).size()).raw("userRows", userRows(panel))
				.raw("buttons", buttons(panel)).bool("selection", table(panel).getSelectedRow() >= 0);
	}

	// ------------------------------------------------------------------------------------ the state

	static String application() {
		List<Object> out = new ArrayList<>();
		for (Database<Material> db : databases()) {
			for (Material m : db) {
				if (m.isUserDefined() || m.isDocumentMaterial()) {
					out.add(mat(m));
				}
			}
		}
		return array(out);
	}

	static List<String> missingBuiltins() {
		List<String> out = new ArrayList<>();
		List<Database<Material>> dbs = databases();
		for (int i = 0; i < dbs.size(); i++) {
			for (Material m : BUILTINS.get(i)) {
				if (!containsSame(dbs.get(i), m)) {
					out.add(m.getType().name() + " " + m.getName());
				}
			}
		}
		return out;
	}

	static List<String> stored() throws Exception {
		Preferences node = prefs.getNode("userMaterials");
		List<String> out = new ArrayList<>();
		for (String key : node.keys()) {
			out.add(key + "=" + node.get(key, null));
		}
		Collections.sort(out);
		return out;
	}

	/** The material slots of a component: Material, LineMaterial, FilletMaterial, as the component has them. */
	static Obj slots(RocketComponent c) throws Exception {
		Obj slots = new Obj();
		boolean any = false;
		for (String slot : new String[] { "Material", "LineMaterial", "FilletMaterial" }) {
			Method getter;
			try {
				getter = c.getClass().getMethod("get" + slot);
			} catch (NoSuchMethodException e) {
				continue;
			}
			if (getter.getReturnType() != Material.class) {
				continue;
			}
			Material m = (Material) getter.invoke(c);
			if (m != null) {
				slots.raw(slot, componentMat(m));
				any = true;
			}
		}
		return any ? slots : null;
	}

	static Obj design(String name, OpenRocketDocument doc) throws Exception {
		List<Object> components = new ArrayList<>();
		for (RocketComponent c : doc.getRocket()) {
			Obj s = slots(c);
			if (s != null) {
				components.add(new Obj().str("name", c.getName()).str("class", c.getClass().getSimpleName())
						.raw("materials", s));
			}
		}
		List<Object> documentMaterials = new ArrayList<>();
		for (Material m : doc.getDocumentPreferences().getAllMaterials()) {
			documentMaterials.add(mat(m));
		}
		return new Obj().str("name", name).str("file", doc.getFile() == null ? null : doc.getFile().getName())
				.raw("components", array(components)).raw("documentMaterials", array(documentMaterials))
				.bool("saved", doc.isSaved()).bool("undoAvailable", doc.isUndoAvailable())
				.str("undoDescription", doc.isUndoAvailable() ? doc.getUndoDescription() : null);
	}

	/** A scenario's state: the application, the store, the designs and (when given) the page. */
	static Obj state(Map<String, OpenRocketDocument> designs, MaterialEditPanel panel) throws Exception {
		List<Object> ds = new ArrayList<>();
		for (Map.Entry<String, OpenRocketDocument> e : designs.entrySet()) {
			ds.add(design(e.getKey(), e.getValue()));
		}
		Obj o = new Obj().raw("application", application()).strings("missingBuiltins", missingBuiltins())
				.strings("preferences", stored()).raw("designs", array(ds));
		if (panel != null) {
			o.raw("page", page(panel));
		}
		return o;
	}

	// ------------------------------------------------------------------------------------ modal dialogs

	/** An answer to a modal dialog: what it shows (a JSON object) after it acted on it. */
	interface Answer {
		Object answer(Window dialog) throws Exception;
	}

	/**
	 * Runs @p action, which shows modal dialogs one after the other, and answers them in turn with @p answers from a
	 * timer inside the dialogs' event loops (as tools/openrocket-probes' SimulationOptionsProbe); the dialogs' records.
	 */
	static List<Object> whileModal(Body action, Answer... answers) throws Exception {
		int[] next = { 0 };
		List<Object> records = new ArrayList<>();
		Exception[] thrown = new Exception[1];
		// The dialogs already showing (an enclosing whileModal()'s) are not this call's.
		Set<Window> seen = Collections.newSetFromMap(new IdentityHashMap<>());
		for (Window w : Window.getWindows()) {
			if (w.isShowing()) {
				seen.add(w);
			}
		}
		Timer timer = new Timer(50, null);
		timer.addActionListener(e -> {
			for (Window w : Window.getWindows()) {
				if (!seen.contains(w) && w.isShowing() && w instanceof Dialog d && d.isModal()) {
					seen.add(w);
					if (next[0] >= answers.length) {
						thrown[0] = fail("an unexpected dialog: " + d.getTitle());
						w.dispose();
						return;
					}
					try {
						records.add(answers[next[0]++].answer(w));
					} catch (Exception ex) {
						thrown[0] = ex;
						w.dispose();
					}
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
		if (thrown[0] != null) {
			throw thrown[0];
		}
		if (next[0] != answers.length) {
			throw fail(next[0] + " of " + answers.length + " dialogs shown");
		}
		return records;
	}

	static <T extends Component> T find(Container c, Class<T> type, String text) {
		for (Component child : c.getComponents()) {
			if (type.isInstance(child)
					&& (text == null || child instanceof javax.swing.AbstractButton b && text.equals(b.getText()))) {
				return type.cast(child);
			}
			if (child instanceof Container k) {
				T found = find(k, type, text);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	static void click(Window w, String text) {
		JButton b = find(w, JButton.class, text);
		if (b == null) {
			throw fail("no button " + text + " in " + ((Dialog) w).getTitle());
		}
		b.doClick();
	}

	/** What the custom material dialog shows. */
	static Obj customDialog(CustomMaterialDialog d) {
		Obj o = new Obj().str("title", d.getTitle()).str("modality", d.getModalityType().name());
		// The heading and the note come before the name's label (CustomMaterialDialog.java:86-92).
		JLabel heading = null;
		StyledLabel note = null;
		String nameCaption = Application.getTranslator().get("custmatdlg.lbl.Materialname");
		for (Component c : d.getContentPane().getComponents()) {
			if (c instanceof JLabel l && nameCaption.equals(l.getText())) {
				break;
			}
			if (c instanceof StyledLabel s) {
				note = s;
			} else if (c instanceof JLabel l && l.getText() != null && l.getText().startsWith("<html><b>")) {
				heading = l;
			}
		}
		o.str("heading", heading == null ? null : heading.getText());
		o.str("note", note == null ? null : note.getText());
		o.str("name", ((JTextField) SwingFacts.field(d, "nameField")).getText());
		Object typeBox = SwingFacts.field(d, "typeBox");
		if (typeBox instanceof JComboBox<?> box) {
			o.str("typeCombo", String.valueOf(box.getSelectedItem()));
			List<String> items = new ArrayList<>();
			for (int i = 0; i < box.getItemCount(); i++) {
				items.add(String.valueOf(box.getItemAt(i)));
			}
			o.strings("typeItems", items);
		} else {
			o.str("typeLabel", typeLabel(d));
		}
		spinner(o, "density", d, "density", "densitySpinner");
		spinner(o, "shear", d, "shearModulus", "shearModulusSpinner");
		o.str("group", String.valueOf(((JComboBox<?>) SwingFacts.field(d, "groupBox")).getSelectedItem()));
		Object add = SwingFacts.field(d, "addBox");
		if (add instanceof JCheckBox box) {
			o.bool("add", box.isSelected());
		}
		o.str("defaultButton", d.getRootPane().getDefaultButton() == null ? null
				: d.getRootPane().getDefaultButton().getText());
		JButton ok = find(d, JButton.class, Application.getTranslator().get("dlg.but.ok"));
		o.bool("okEnabled", ok != null && ok.isEnabled());
		return o;
	}

	/** The type label of a dialog over a material: the label after "Material type:". */
	static String typeLabel(CustomMaterialDialog d) {
		Component[] cs = d.getContentPane().getComponents();
		String caption = Application.getTranslator().get("custmatdlg.lbl.Materialtype");
		for (int i = 0; i + 1 < cs.length; i++) {
			if (cs[i] instanceof JLabel l && caption.equals(l.getText()) && cs[i + 1] instanceof JLabel t) {
				return t.getText();
			}
		}
		return null;
	}

	static void spinner(Obj o, String key, CustomMaterialDialog d, String model, String spinnerField) {
		DoubleModel m = (DoubleModel) SwingFacts.field(d, model);
		JSpinner s = (JSpinner) SwingFacts.field(d, spinnerField);
		String text = ((JSpinner.DefaultEditor) s.getEditor()).getTextField().getText();
		o.raw(key, new Obj().num("value", m.getValue()).str("text", text).str("unit", m.getCurrentUnit().getUnit())
				.num("minimum", (Double) SwingFacts.field(m, "minValue"))
				.num("maximum", (Double) SwingFacts.field(m, "maxValue")));
	}

	/** The answer a test gives the custom material dialog: the fields set, then OK or Cancel. */
	static final class Fill implements Answer {
		String name;
		Material.Type type;
		Double density;
		Double shear;
		MaterialGroup group;
		Boolean add;
		String button = "OK";

		Fill name(String v) {
			name = v;
			return this;
		}

		Fill type(Material.Type v) {
			type = v;
			return this;
		}

		Fill density(double v) {
			density = v;
			return this;
		}

		Fill shear(double v) {
			shear = v;
			return this;
		}

		Fill group(MaterialGroup v) {
			group = v;
			return this;
		}

		Fill add(boolean v) {
			add = v;
			return this;
		}

		Fill cancel() {
			button = "Cancel";
			return this;
		}

		Obj given() {
			Obj o = new Obj().str("name", name).str("type", type == null ? null : type.name());
			if (density != null) {
				o.num("density", density);
			}
			if (shear != null) {
				o.num("shear", shear);
			}
			o.str("group", group == null ? null : group.getDatabaseString());
			if (add != null) {
				o.bool("add", add);
			}
			return o.str("button", button);
		}

		@Override
		public Object answer(Window w) throws Exception {
			CustomMaterialDialog d = (CustomMaterialDialog) w;
			Obj shown = customDialog(d);
			if (type != null) {
				@SuppressWarnings("unchecked")
				JComboBox<Material.Type> box = (JComboBox<Material.Type>) SwingFacts.field(d, "typeBox");
				box.setSelectedItem(type);
			}
			if (name != null) {
				((JTextField) SwingFacts.field(d, "nameField")).setText(name);
			}
			if (density != null) {
				((DoubleModel) SwingFacts.field(d, "density")).setValue(density);
			}
			if (shear != null) {
				((DoubleModel) SwingFacts.field(d, "shearModulus")).setValue(shear);
			}
			if (group != null) {
				((JComboBox<?>) SwingFacts.field(d, "groupBox")).setSelectedItem(group);
			}
			if (add != null) {
				((JCheckBox) SwingFacts.field(d, "addBox")).setSelected(add);
			}
			Obj filled = customDialog(d);
			click(w, Application.getTranslator().get(button.equals("OK") ? "dlg.but.ok" : "dlg.but.cancel"));
			return new Obj().str("dialog", "custom-material").raw("shown", shown).raw("given", given())
					.raw("filled", filled);
		}
	}

	/** An option pane's title, kind, message (its design lines sorted) and buttons; then presses @p button. */
	static Answer pane(String button) {
		return w -> {
			JDialog d = (JDialog) w;
			JOptionPane p = find(d, JOptionPane.class, null);
			if (p == null) {
				throw fail("no option pane in " + d.getTitle());
			}
			Obj o = new Obj().str("dialog", "message").str("title", d.getTitle())
					.str("messageType", messageType(p.getMessageType()));
			messageWithLines(o, String.valueOf(p.getMessage()));
			List<String> buttons = new ArrayList<>();
			collectButtons(p, buttons);
			o.strings("buttons", buttons).str("pressed", button);
			click(w, button);
			return o;
		};
	}

	static void collectButtons(Container c, List<String> out) {
		for (Component child : c.getComponents()) {
			if (child instanceof JButton b) {
				out.add(b.getText());
			} else if (child instanceof Container k) {
				collectButtons(k, out);
			}
		}
	}

	static String messageType(int type) {
		return switch (type) {
		case JOptionPane.ERROR_MESSAGE -> "ERROR";
		case JOptionPane.INFORMATION_MESSAGE -> "INFORMATION";
		case JOptionPane.WARNING_MESSAGE -> "WARNING";
		case JOptionPane.QUESTION_MESSAGE -> "QUESTION";
		default -> "PLAIN";
		};
	}

	/** The in-use messages' templates (MaterialEditPanel.java:418, 427). */
	static final String[] LIST_TEMPLATES = { "matedtpan.dlg.RemoveUsedMaterial.Document.msg",
			"matedtpan.dlg.RemoveUsedMaterial.Application.msg" };

	/**
	 * Puts "message" (with the design lines of an in-use message sorted: OpenRocket orders them by a HashMap of
	 * documents) and, for an in-use message, "template" (its key) and "lines" (each "&lt;file&gt;: names&lt;br&gt;").
	 */
	static void messageWithLines(Obj o, String message) {
		for (String key : LIST_TEMPLATES) {
			String template = Application.getTranslator().get(key);
			int at = template.indexOf("%s");
			String prefix = template.substring(0, at);
			String suffix = template.substring(at + 2);
			if (message.startsWith(prefix) && message.endsWith(suffix)) {
				String middle = message.substring(prefix.length(), message.length() - suffix.length());
				List<String> lines = new ArrayList<>();
				for (String line : middle.split("(?<=<br>)")) {
					if (!line.isEmpty()) {
						lines.add(line);
					}
				}
				if (!String.join("", lines).equals(middle)) {
					throw fail("cannot split the lines of " + message);
				}
				Collections.sort(lines);
				o.str("message", prefix + String.join("", lines) + suffix).str("template", key).strings("lines", lines);
				return;
			}
		}
		o.str("message", message);
	}

	/** The message QtRocket's fix shows: @p key's template with @p lines (sorted, as messageWithLines()). */
	static Obj fixedMessage(String titleKey, String key, List<String> lines) {
		List<String> sorted = new ArrayList<>(lines);
		Collections.sort(sorted);
		Obj o = new Obj().str("dialog", "message").str("title", Application.getTranslator().get(titleKey))
				.str("messageType", "WARNING");
		o.str("message", String.format(Application.getTranslator().get(key), String.join("", sorted)));
		return o.str("template", key).strings("lines", sorted).strings("buttons", List.of("OK")).str("pressed", "OK");
	}

	// ------------------------------------------------------------------------------------ the tables

	static void tables() throws Exception {
		reset("table new");
		OpenRocketDocument fresh = newDesign();
		frame(fresh);
		table("new", "the page of a new design (a nose cone and a body tube): the built-in materials only", fresh,
				new Obj().raw("application", "[]").raw("documentMaterials", "[]"),
				new int[] { 0, 0, 2, 1, 4, 5, 3 });

		reset("table document-materials");
		OpenRocketDocument doc = newDesign();
		frame(doc);
		List<Material> app = List.of(material(Material.Type.BULK, "Aaa user", 100, 0, MaterialGroup.CUSTOM, false),
				material(Material.Type.BULK, "Zeta user", 2650, 7.5e9, MaterialGroup.METALS, false),
				material(Material.Type.BULK, "balsa (light)", 120, 1e8, MaterialGroup.WOODS, false),
				material(Material.Type.SURFACE, "Ripstop user", 0.05, 0, MaterialGroup.FABRICS, false),
				material(Material.Type.LINE, "Cord user", 0.002, 0, MaterialGroup.OTHER, false));
		List<Material> docs = List.of(material(Material.Type.BULK, "Doc bulk", 640, 2e9, MaterialGroup.CUSTOM, true),
				material(Material.Type.SURFACE, "Doc surface", 0.03, 0, MaterialGroup.PLASTICS, true),
				material(Material.Type.LINE, "Aab doc line", 0.001, 0, MaterialGroup.CUSTOM, true));
		for (Material m : app) {
			Databases.addMaterial(m);
		}
		for (Material m : docs) {
			doc.getDocumentPreferences().addMaterial(m);
		}
		List<Object> a = new ArrayList<>();
		for (Material m : app) {
			a.add(mat(m));
		}
		List<Object> d = new ArrayList<>();
		for (Material m : docs) {
			d.add(mat(m));
		}
		table("document-materials",
				"a new design with three document materials and five application user materials of the three types",
				doc, new Obj().raw("application", array(a)).raw("documentMaterials", array(d)),
				new int[] { 0, 0, 2, 2, 1, 5, 3, 4, 0 });
	}

	static void table(String id, String description, OpenRocketDocument doc, Obj setup, int[] clicks)
			throws Exception {
		MaterialEditPanel panel = new MaterialEditPanel(doc);
		JTable table = table(panel);
		List<Material> rows = rows(panel);
		List<String> columns = new ArrayList<>();
		List<String> classes = new ArrayList<>();
		for (int c = 0; c < table.getColumnCount(); c++) {
			columns.add(table.getColumnName(c));
			classes.add(table.getModel().getColumnClass(c).getSimpleName());
		}
		List<Object> rowRecords = new ArrayList<>();
		for (int r = 0; r < rows.size(); r++) {
			rowRecords.add(new Obj().raw("material", mat(rows.get(r))).strings("texts", cellTexts(table, r))
					.bool("grey", drawnGrey(table, r)));
		}
		Obj states = new Obj().raw("none", buttons(panel));
		List<Object> single = new ArrayList<>();
		for (int r = 0; r < rows.size(); r++) {
			table.setRowSelectionInterval(r, r);
			single.add(buttons(panel));
		}
		states.raw("rows", array(single));
		table.setRowSelectionInterval(3, 3);
		table.addRowSelectionInterval(1, 1);
		int acting = table.getSelectedRow();
		states.raw("multiple", new Obj().ints("selected", List.of(1, 3)).integer("acting", acting)
				.raw("buttons", buttons(panel)));
		table.clearSelection();

		List<Object> sorts = new ArrayList<>();
		RowSorter<?> sorter = table.getRowSorter();
		List<Integer> clicked = new ArrayList<>();
		for (int column : clicks) {
			sorter.toggleSortOrder(column);
			clicked.add(column);
			List<Object> keys = new ArrayList<>();
			for (RowSorter.SortKey key : sorter.getSortKeys()) {
				StringBuilder order = new StringBuilder();
				SwingFacts.Json.string(order, key.getSortOrder() == SortOrder.ASCENDING ? "ASCENDING"
						: key.getSortOrder() == SortOrder.DESCENDING ? "DESCENDING" : "UNSORTED");
				keys.add("[" + key.getColumn() + ", " + order + "]");
			}
			List<Integer> order = new ArrayList<>();
			List<Integer> wrong = new ArrayList<>();
			for (int v = 0; v < table.getRowCount(); v++) {
				int model = table.convertRowIndexToModel(v);
				order.add(model);
				if (drawnGrey(table, v) == rows.get(model).isUserDefined()) {
					wrong.add(v);
				}
			}
			sorts.add(new Obj().ints("clicks", new ArrayList<>(clicked)).raw("keys", array(keys)).ints("order", order)
					.ints("wrongColour", wrong));
		}
		sorter.setSortKeys(null);

		System.out.println("TABLE\t" + new Obj().str("id", id).str("description", description).raw("setup", setup)
				.strings("columns", columns).strings("columnClasses", classes).raw("rows", array(rowRecords))
				.raw("states", states).raw("sorts", array(sorts)));
	}

	// ------------------------------------------------------------------------------------ the dialogs

	static int mark;

	static int entryCount;

	static final SwingFacts.Sink SINK = entry -> {
		System.out.println("E\t" + entry);
		return entryCount++;
	};

	/** Walks the custom material dialog @p w as it shows, as the DIALOG @p id opened from @p from; then Cancel. */
	static Answer walkDialog(String id, String from, Body steps) {
		return w -> {
			CustomMaterialDialog d = (CustomMaterialDialog) w;
			if (steps != null) {
				currentDialog = d;
				steps.run();
			}
			SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
			SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
			Obj head = new Obj().str("id", id).str("from", from).raw("shown", customDialog(d));
			System.out.println("DIALOG\t" + head);
			entryCount = 0;
			new SwingFacts.Walk(SINK, new SwingFacts.Options()).component(d.getContentPane(), -1);
			System.out.println("END");
			click(w, Application.getTranslator().get("dlg.but.cancel"));
			return head;
		};
	}

	static CustomMaterialDialog currentDialog;

	static void dialogs() throws Exception {
		reset("dialogs");
		OpenRocketDocument doc = newDesign();
		BasicFrame frame = frame(doc);
		Material user = material(Material.Type.BULK, "UserMat9", 333, 0, MaterialGroup.METALS, false);
		Databases.addMaterial(user);
		Material docMat = material(Material.Type.BULK, "DocMat9", 444, 1.5e9, MaterialGroup.METALS, true);
		doc.getDocumentPreferences().addMaterial(docMat);
		Material birch = null;
		for (Material m : Databases.BULK_MATERIAL) {
			if (m.getName().equals("Birch")) {
				birch = m;
			}
		}
		MaterialEditPanel panel = new MaterialEditPanel(doc);

		pageDialog(panel, null, "addButton", "page-new", "the page's New", null);
		pageDialog(panel, null, "addButton", "page-new-surface", "the page's New, then Surface in the type combo",
				() -> typeBox().setSelectedItem(Material.Type.SURFACE));
		pageDialog(panel, null, "addButton", "page-new-line", "the page's New, then Line in the type combo",
				() -> typeBox().setSelectedItem(Material.Type.LINE));
		pageDialog(panel, birch, "editButton", "page-edit-builtin", "the page's Edit of the built-in Birch", null);
		pageDialog(panel, user, "editButton", "page-edit-application",
				"the page's Edit of the application user material UserMat9", null);
		pageDialog(panel, docMat, "editButton", "page-edit-document",
				"the page's Edit of the document material DocMat9", null);

		Parachute chute = new Parachute();
		tube(doc).addChild(chute);
		comboDialog(new MaterialModel(frame.getRocketPanel(), doc, tube(doc), Material.Type.BULK), "combo-bulk",
				"the body tube's material combo box's Add custom material (Cardboard selected)");
		comboDialog(new MaterialModel(frame.getRocketPanel(), doc, chute, Material.Type.SURFACE), "combo-surface",
				"the parachute's canopy material combo box's Add custom material");
		comboDialog(new MaterialModel(frame.getRocketPanel(), doc, chute, Material.Type.LINE, "LineMaterial"),
				"combo-line", "the parachute's shroud line material combo box's Add custom material");
	}

	@SuppressWarnings("unchecked")
	static JComboBox<Material.Type> typeBox() {
		return (JComboBox<Material.Type>) SwingFacts.field(currentDialog, "typeBox");
	}

	static void pageDialog(MaterialEditPanel panel, Material selected, String button, String id, String from,
			Body steps) throws Exception {
		if (selected != null) {
			select(panel, selected);
		} else {
			table(panel).clearSelection();
		}
		mark = RecordingTranslator.INSTANCE.mark();
		whileModal(() -> button(panel, button).doClick(), walkDialog(id, from, steps));
		table(panel).clearSelection();
	}

	static void comboDialog(MaterialModel model, String id, String from) throws Exception {
		mark = RecordingTranslator.INSTANCE.mark();
		whileModal(model::addCustomMaterial, walkDialog(id, from, null));
	}

	// ------------------------------------------------------------------------------------ the scenarios

	/** A scenario's record: its id, what it does, its setup, the state before, the steps, the state after. */
	static final class Scenario {
		final Obj o = new Obj();
		final List<Object> steps = new ArrayList<>();
		final List<Integer> bugs = new ArrayList<>();
		final List<String> rules = new ArrayList<>();

		Scenario(String id, String description) {
			o.str("id", id).str("description", description);
		}

		void step(String action, String target, List<Object> dialogs) {
			steps.add(new Obj().str("action", action).str("target", target).raw("dialogs", array(dialogs)));
		}

		void bug(int bug, String rule) {
			bugs.add(bug);
			rules.add("bug " + bug + ": " + rule);
		}

		void print(Obj before, Obj after, Obj fixed) {
			o.raw("before", before).raw("steps", array(steps)).raw("openRocket", after);
			if (!bugs.isEmpty()) {
				o.ints("bugs", bugs).strings("rules", rules).raw("qtRocket", fixed);
			}
			System.out.println("SCENARIO\t" + o);
		}
	}

	static Map<String, OpenRocketDocument> designs(Object... nameAndDoc) {
		Map<String, OpenRocketDocument> m = new java.util.LinkedHashMap<>();
		for (int i = 0; i < nameAndDoc.length; i += 2) {
			m.put((String) nameAndDoc[i], (OpenRocketDocument) nameAndDoc[i + 1]);
		}
		return m;
	}

	static Obj setupOf(Map<String, OpenRocketDocument> designs, String page) {
		return new Obj().strings("designs", new ArrayList<>(designs.keySet())).str("page", page);
	}

	static Material appMaterial(Material.Type type, String name) {
		for (Material m : Databases.getDatabase(type)) {
			if (m.getName().equals(name)) {
				return m;
			}
		}
		throw fail("no application material " + name);
	}

	static Material docMaterial(OpenRocketDocument doc, String name) {
		for (Material m : doc.getDocumentPreferences().getAllMaterials()) {
			if (m.getName().equals(name)) {
				for (Material x : doc.getDocumentPreferences().getDatabase(m.getType())) {
					if (x.equals(m)) {
						return x;
					}
				}
			}
		}
		throw fail("no document material " + name);
	}

	static void scenarios() throws Exception {
		newApplicationMaterial();
		newDocumentMaterial();
		newEqualToBuiltin();
		newShearZero();
		editDocumentMaterial();
		editDocumentMaterialReloaded();
		editDocumentMaterialAdd();
		editApplicationMaterial();
		editBuiltin(false);
		editBuiltin(true);
		deleteUnused();
		deleteApplicationUnused();
		deleteDocumentMaterialInUse();
		deleteApplicationMaterialInUse();
		deleteApplicationMaterialFillet();
		revertAll(false);
		revertAll(true);
		revertAllApplicationOnly();
		comboAddCustomMaterial();
		comboEmptyName();
		refreshKeepsSortKeys();
		preferencesCancel();
		preferencesReset();
	}

	/** Bug 85's rule: the page marks the design modified only when its components or document materials changed. */
	static final String RULE_85 = "the page marks the current design modified only when its components or its "
			+ "document materials changed (QtRocket fires no change for an application-only change)";

	static void newApplicationMaterial() throws Exception {
		reset("new-application-material");
		Scenario s = new Scenario("new-application-material",
				"New: an application material (Add material to application database ticked) on the page of a saved design");
		OpenRocketDocument a = newDesign();
		frame(a);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().name("UserMat").density(700).group(MaterialGroup.WOODS)));
		Obj after = state(ds, panel);
		s.bug(85, RULE_85);
		a.setSaved(true);
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void newDocumentMaterial() throws Exception {
		reset("new-document-material");
		Scenario s = new Scenario("new-document-material",
				"New: a document material (Add material to application database unticked), a line material through the type combo");
		OpenRocketDocument a = newDesign();
		frame(a);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().type(Material.Type.LINE).name(" DocLine ").density(0.004).group(MaterialGroup.NYLONS)
						.add(false)));
		s.print(before, state(ds, panel), null);
	}

	static void newEqualToBuiltin() throws Exception {
		reset("new-equal-to-builtin");
		Scenario s = new Scenario("new-equal-to-builtin",
				"New: a document material equal to the built-in Balsa (findMaterial returns the application's instance)");
		OpenRocketDocument a = newDesign();
		frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		Material balsa = appMaterial(Material.Type.BULK, "Balsa");
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().name("balsa").density(balsa.getDensity()).shear(balsa.getInPlaneShearModulus())
						.group(MaterialGroup.WOODS).add(false)));
		Obj after = state(ds, panel);
		// The fix: the application's Balsa stays an application material, the document holds a copy.
		s.bug(75, "a new material equal to an application material is a copy: the application's stays an "
				+ "application material, the document gets the copy as a document material (QtRocket's materials are "
				+ "values: fixed by construction)");
		balsa.setDocumentMaterial(false);
		Material copy = Material.newMaterial(balsa.getType(), balsa.getName(), balsa.getDensity(),
				balsa.getInPlaneShearModulus(), balsa.getGroup(), balsa.isUserDefined(), true);
		a.getDocumentPreferences().removeMaterial(balsa);
		a.getDocumentPreferences().addMaterial(copy);
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void newShearZero() throws Exception {
		reset("new-shear-zero");
		Scenario s = new Scenario("new-shear-zero",
				"New: an application material whose shear modulus is set to 0 (the field's minimum is 1 Pa)");
		OpenRocketDocument a = newDesign();
		frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().name("ShearZero").density(500).shear(0)));
		Obj after = state(ds, panel);
		s.bug(79, "the shear modulus field's minimum is 0: a shear modulus of 0 stays 0");
		Material made = appMaterial(Material.Type.BULK, "ShearZero");
		Databases.removeMaterial(made);
		Databases.addMaterial(Material.newMaterial(Material.Type.BULK, "ShearZero", 500, 0, MaterialGroup.CUSTOM, true,
				false));
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	/** A design whose nose and tube hold one document material instance MyMat (500 kg/m3). */
	static OpenRocketDocument sharedDocumentMaterialDesign() {
		OpenRocketDocument doc = newDesign();
		Material myMat = material(Material.Type.BULK, "MyMat", 500, 0, MaterialGroup.CUSTOM, true);
		nose(doc).setMaterial(myMat);
		tube(doc).setMaterial(myMat);
		return doc;
	}

	static void editDocumentMaterial() throws Exception {
		reset("edit-document-material");
		Scenario s = new Scenario("edit-document-material",
				"Edit of a document material two components use (one instance), then an undo of an earlier step");
		OpenRocketDocument a = sharedDocumentMaterialDesign();
		frame(a);
		// An undo step before the edit: its snapshot holds the old material.
		a.addUndoPosition("Change nose length");
		nose(a).setLength(0.2);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, docMaterial(a, "MyMat"));
		s.step("Edit", "MyMat", whileModal(() -> button(panel, "editButton").doClick(), new Fill().density(600)));
		Obj after = state(ds, panel);
		a.undo();
		s.o.raw("afterUndo", state(ds, null));
		s.print(before, after, null);
	}

	static void editDocumentMaterialReloaded() throws Exception {
		reset("edit-document-material-reloaded");
		Scenario s = new Scenario("edit-document-material-reloaded",
				"Edit of a document material two components use, in the design saved and opened again (two instances)");
		OpenRocketDocument a = reload(sharedDocumentMaterialDesign(), "shared-document-material.ork", null);
		frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		Material edited = docMaterial(a, "MyMat");
		select(panel, edited);
		s.step("Edit", "MyMat", whileModal(() -> button(panel, "editButton").doClick(), new Fill().density(600)));
		Obj after = state(ds, panel);
		s.bug(73, "an edit of a document material reaches every component of the design whose material equals it "
				+ "(Material::operator==), not only those holding the document's instance");
		for (RocketComponent c : a.getRocket()) {
			if (c instanceof NoseCone || c instanceof BodyTube) {
				Material m = ((info.openrocket.core.rocketcomponent.ExternalComponent) c).getMaterial();
				if (m != edited && m.getName().equals("MyMat")) {
					m.loadFrom(edited);
				}
			}
		}
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void editDocumentMaterialAdd() throws Exception {
		reset("edit-document-material-add");
		Scenario s = new Scenario("edit-document-material-add",
				"Edit of a document material the tube uses, with Add material to application database ticked");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material docMat = material(Material.Type.BULK, "DocMat10", 555, 0, MaterialGroup.CUSTOM, true);
		tube(a).setMaterial(docMat);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, docMaterial(a, "DocMat10"));
		s.step("Edit", "DocMat10", whileModal(() -> button(panel, "editButton").doClick(),
				new Fill().density(556).add(true)));
		s.print(before, state(ds, panel), null);
	}

	static void editApplicationMaterial() throws Exception {
		reset("edit-application-material");
		Scenario s = new Scenario("edit-application-material",
				"Edit of an application user material the tube of design 1 and the nose of design 2 use (the page of design 1)");
		OpenRocketDocument d1 = newDesign();
		OpenRocketDocument d2 = newDesign();
		frame(d1);
		frame(d2);
		Material user = material(Material.Type.BULK, "SharedUser", 720, 0, MaterialGroup.WOODS, false);
		Databases.addMaterial(user);
		tube(d1).setMaterial(user);
		nose(d2).setMaterial(user);
		Map<String, OpenRocketDocument> ds = designs("1", d1, "2", d2);
		s.o.raw("setup", setupOf(ds, "1"));
		MaterialEditPanel panel = new MaterialEditPanel(d1);
		Obj before = state(ds, panel);
		select(panel, user);
		s.step("Edit", "SharedUser", whileModal(() -> button(panel, "editButton").doClick(), new Fill().density(730)));
		s.print(before, state(ds, panel), null);
	}

	static void editBuiltin(boolean changed) throws Exception {
		String id = changed ? "edit-builtin-changed" : "edit-builtin-unchanged";
		reset(id);
		Scenario s = new Scenario(id, changed
				? "Edit of the built-in Aluminum the tube uses, its density changed to 2800 kg/m3, in a saved design"
				: "Edit of the built-in Aluminum the tube uses, OK without a change, in a saved design");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material aluminum = appMaterial(Material.Type.BULK, "Aluminum");
		tube(a).setMaterial(aluminum);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, aluminum);
		Fill fill = new Fill();
		if (changed) {
			fill.density(2800);
		}
		s.step("Edit", "Aluminum", whileModal(() -> button(panel, "editButton").doClick(), fill));
		Obj after = state(ds, panel);
		s.bug(74, "Edit of a built-in material leaves the built-in in the application and converts nothing; the "
				+ "dialog's material is added to the application (findMaterial, run before any removal, finds the "
				+ "built-in itself when nothing was changed, and the database refuses an equal one)");
		// The fix: the built-in back as it was, no design converts it, the edited one only when it differs (an
		// unchanged one is refused as equal to the built-in: removed first, so that the database takes the built-in).
		if (!changed) {
			for (Material m : new ArrayList<>(Databases.BULK_MATERIAL)) {
				if (m.isUserDefined() && m.getName().equals("Aluminum")) {
					Databases.removeMaterial(m);
				}
			}
		}
		aluminum.setDocumentMaterial(false);
		if (!containsSame(Databases.BULK_MATERIAL, aluminum) && !Databases.BULK_MATERIAL.add(aluminum)) {
			throw fail("the built-in Aluminum cannot be put back");
		}
		for (Iterator<Material> it = a.getDocumentPreferences().getBulkMaterials().iterator(); it.hasNext();) {
			if (it.next() == aluminum) {
				it.remove();
			}
		}
		// The design, whose components and document materials the fixed Edit leaves as they were, stays saved.
		s.bug(85, RULE_85);
		a.setSaved(true);
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void deleteUnused() throws Exception {
		reset("delete-unused");
		Scenario s = new Scenario("delete-unused",
				"Delete of an application user material and of a document material no component uses");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material user = material(Material.Type.SURFACE, "UnusedUser", 0.07, 0, MaterialGroup.FABRICS, false);
		Databases.addMaterial(user);
		Material docMat = material(Material.Type.BULK, "UnusedDoc", 800, 0, MaterialGroup.CUSTOM, true);
		a.getDocumentPreferences().addMaterial(docMat);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, user);
		s.step("Delete", "UnusedUser", whileModal(() -> button(panel, "deleteButton").doClick()));
		select(panel, docMat);
		s.step("Delete", "UnusedDoc", whileModal(() -> button(panel, "deleteButton").doClick()));
		s.print(before, state(ds, panel), null);
	}

	static void deleteApplicationUnused() throws Exception {
		reset("delete-application-unused");
		Scenario s = new Scenario("delete-application-unused",
				"Delete of an application user material no design uses, on the page of a saved design");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material user = material(Material.Type.BULK, "UnusedApp", 720, 0, MaterialGroup.WOODS, false);
		Databases.addMaterial(user);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, user);
		s.step("Delete", "UnusedApp", whileModal(() -> button(panel, "deleteButton").doClick()));
		Obj after = state(ds, panel);
		s.bug(85, RULE_85);
		a.setSaved(true);
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static final String RULE_84 = "the in-use messages escape the names of components and files for their HTML";

	static String escaped(String s) {
		return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;");
	}

	static void deleteDocumentMaterialInUse() throws Exception {
		reset("delete-document-material-in-use");
		Scenario s = new Scenario("delete-document-material-in-use",
				"Delete of a document material the tube uses (named with HTML characters), in a design saved to a file");
		OpenRocketDocument built = newDesign();
		tube(built).setName("Tube <A&B>");
		tube(built).setMaterial(material(Material.Type.BULK, "Doc1Mat", 640, 0, MaterialGroup.CUSTOM, true));
		OpenRocketDocument a = reload(built, "in-use.ork", null);
		frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, docMaterial(a, "Doc1Mat"));
		List<Object> dialogs = whileModal(() -> button(panel, "deleteButton").doClick(), pane("OK"));
		s.step("Delete", "Doc1Mat", dialogs);
		Obj after = state(ds, panel);
		s.bug(84, RULE_84);
		s.o.raw("qtRocketDialogs", array(List.of(fixedMessage("matedtpan.dlg.RemoveUsedMaterial.Document.title",
				"matedtpan.dlg.RemoveUsedMaterial.Document.msg",
				List.of("in-use.ork: " + escaped("Tube <A&B>") + "<br>")))));
		// The refused Delete changes neither the components nor the document materials, so with bug 85's fix the
		// design opened from its file stays as it was: saved, with nothing to undo (OpenRocket's MASS_CHANGE made
		// it modified and undoable). clearUndo() takes the undo history back to the design as it is, which the
		// Delete left unchanged.
		s.bug(85, RULE_85);
		a.clearUndo();
		a.setSaved(true);
		s.print(before, after, state(ds, panel));
	}

	static void deleteApplicationMaterialInUse() throws Exception {
		reset("delete-application-material-in-use");
		Scenario s = new Scenario("delete-application-material-in-use",
				"Delete of an application user material the tube of design 1 and the nose of design 2 use (the page of design 2)");
		OpenRocketDocument d1 = newDesign();
		OpenRocketDocument d2 = newDesign();
		frame(d1);
		frame(d2);
		Material user = material(Material.Type.BULK, "SharedUser2", 725, 0, MaterialGroup.WOODS, false);
		Databases.addMaterial(user);
		tube(d1).setMaterial(user);
		nose(d2).setMaterial(user);
		Map<String, OpenRocketDocument> ds = designs("1", d1, "2", d2);
		s.o.raw("setup", setupOf(ds, "2"));
		MaterialEditPanel panel = new MaterialEditPanel(d2);
		Obj before = state(ds, panel);
		select(panel, user);
		s.step("Delete", "SharedUser2", whileModal(() -> button(panel, "deleteButton").doClick(), pane("OK")));
		Obj after = state(ds, panel);
		s.bug(76, "Delete of an application material in use makes it a document material of every design that uses "
				+ "it, as Edit does, not only of the current one");
		Material copy = Material.newMaterial(user.getType(), user.getName(), user.getDensity(),
				user.getInPlaneShearModulus(), user.getGroup(), user.isUserDefined(), true);
		d1.getDocumentPreferences().addMaterial(copy);
		s.print(before, after, state(ds, new MaterialEditPanel(d2)));
	}

	static void deleteApplicationMaterialFillet() throws Exception {
		reset("delete-application-material-fillet");
		Scenario s = new Scenario("delete-application-material-fillet",
				"Delete of an application user material only a fin set's fillet uses");
		OpenRocketDocument a = newDesign();
		frame(a);
		TrapezoidFinSet fins = new TrapezoidFinSet();
		tube(a).addChild(fins);
		Material fillet = material(Material.Type.BULK, "FilletUser", 1100, 0, MaterialGroup.PLASTICS, false);
		Databases.addMaterial(fillet);
		fins.setFilletMaterial(fillet);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		select(panel, fillet);
		s.step("Delete", "FilletUser", whileModal(() -> button(panel, "deleteButton").doClick()));
		Obj after = state(ds, panel);
		s.bug(80, "a fin set's fillet material counts as in use: Delete warns and converts it as for any other "
				+ "component");
		s.o.raw("qtRocketDialogs", array(List.of(fixedMessage("matedtpan.dlg.RemoveUsedMaterial.Application.title",
				"matedtpan.dlg.RemoveUsedMaterial.Application.msg",
				List.of("&lt;Unsaved&gt;: " + escaped(fins.getName()) + "<br>")))));
		a.getDocumentPreferences().addMaterial(Material.newMaterial(fillet.getType(), fillet.getName(),
				fillet.getDensity(), fillet.getInPlaneShearModulus(), fillet.getGroup(), true, true));
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void revertAll(boolean yes) throws Exception {
		String id = yes ? "revert-all" : "revert-all-no";
		reset(id);
		Scenario s = new Scenario(id, yes
				? "Revert all, answered Yes, with user materials in use and unused, in the application and the document"
				: "Revert all, answered No, on the page of a saved design");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material docUsed = material(Material.Type.BULK, "DocMat6", 650, 0, MaterialGroup.CUSTOM, true);
		tube(a).setMaterial(docUsed);
		Material docUnused = material(Material.Type.SURFACE, "UnusedDoc6", 0.02, 0, MaterialGroup.CUSTOM, true);
		a.getDocumentPreferences().addMaterial(docUnused);
		Material appUsed = material(Material.Type.BULK, "UserMat6", 610, 0, MaterialGroup.WOODS, false);
		Databases.addMaterial(appUsed);
		nose(a).setMaterial(appUsed);
		Material appUnused = material(Material.Type.LINE, "Unused6", 0.003, 0, MaterialGroup.OTHER, false);
		Databases.addMaterial(appUnused);
		if (!yes) {
			// No changes nothing and fires no change: the saved design stays saved.
			a.setSaved(true);
		}
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		s.step("Revert all", null,
				whileModal(() -> button(panel, "revertButton").doClick(), pane(yes ? "Yes" : "No")));
		Obj after = state(ds, panel);
		if (!yes) {
			s.print(before, after, null);
			return;
		}
		s.bug(81, "Revert all applies Delete's rules without their messages: an application material in use becomes "
				+ "a document material of every design that uses it, a document material in use stays, the others "
				+ "go");
		a.getDocumentPreferences().addMaterial(docUsed);
		a.getDocumentPreferences().addMaterial(Material.newMaterial(appUsed.getType(), appUsed.getName(),
				appUsed.getDensity(), appUsed.getInPlaneShearModulus(), appUsed.getGroup(), true, true));
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void revertAllApplicationOnly() throws Exception {
		reset("revert-all-application-only");
		Scenario s = new Scenario("revert-all-application-only",
				"Revert all, answered Yes, with an application user material no design uses and no document material, "
						+ "on the page of a saved design");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material appUnused = material(Material.Type.SURFACE, "UnusedApp7", 0.05, 0, MaterialGroup.FABRICS, false);
		Databases.addMaterial(appUnused);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		Obj before = state(ds, panel);
		s.step("Revert all", null, whileModal(() -> button(panel, "revertButton").doClick(), pane("Yes")));
		Obj after = state(ds, panel);
		s.bug(85, RULE_85);
		a.setSaved(true);
		s.print(before, after, state(ds, new MaterialEditPanel(a)));
	}

	static void comboAddCustomMaterial() throws Exception {
		reset("combo-add-custom-material");
		Scenario s = new Scenario("combo-add-custom-material",
				"A material combo box's Add custom material: the tube's (Add unticked), the parachute's shroud line's "
						+ "(Add ticked) and its canopy's (Cancel)");
		OpenRocketDocument a = newDesign();
		BasicFrame frame = frame(a);
		Parachute chute = new Parachute();
		tube(a).addChild(chute);
		a.setSaved(true);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, null));
		Obj before = state(ds, null);
		MaterialModel tubeModel = new MaterialModel(frame.getRocketPanel(), a, tube(a), Material.Type.BULK);
		s.step("Add custom material", "Tube Material", whileModal(tubeModel::addCustomMaterial,
				new Fill().name("Combo bulk").density(900).shear(1.2e9).group(MaterialGroup.PLASTICS)));
		MaterialModel lineModel = new MaterialModel(frame.getRocketPanel(), a, chute, Material.Type.LINE,
				"LineMaterial");
		s.step("Add custom material", "Parachute LineMaterial", whileModal(lineModel::addCustomMaterial,
				new Fill().name("Probe cord").density(0.005).add(true)));
		MaterialModel canopyModel = new MaterialModel(frame.getRocketPanel(), a, chute, Material.Type.SURFACE);
		s.step("Add custom material", "Parachute Material", whileModal(canopyModel::addCustomMaterial,
				new Fill().name("Never").density(0.1).cancel()));
		s.print(before, state(ds, null), null);
	}

	static void comboEmptyName() throws Exception {
		reset("combo-empty-name");
		Scenario s = new Scenario("combo-empty-name",
				"A material combo box's Add custom material with an empty name, OK; the design saved and opened again");
		OpenRocketDocument a = newDesign();
		BasicFrame frame = frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, null));
		Obj before = state(ds, null);
		MaterialModel tubeModel = new MaterialModel(frame.getRocketPanel(), a, tube(a), Material.Type.BULK);
		s.step("Add custom material", "Tube Material", whileModal(tubeModel::addCustomMaterial,
				new Fill().name("  ").density(900)));
		Obj after = state(ds, null);
		List<String> warnings = new ArrayList<>();
		OpenRocketDocument reopened = reload(a, "empty-name.ork", warnings);
		s.o.raw("reopened", new Obj().strings("warnings", warnings).raw("state", state(designs("A", reopened), null)));
		s.bug(78, "the dialog's OK is disabled while the trimmed name is empty: the material cannot be made, nothing "
				+ "changes (qtRocket is the state before)");
		s.o.raw("qtRocketDialog", new Obj().str("name", "  ").bool("okEnabled", false));
		s.print(before, after, before);
	}

	static void refreshKeepsSortKeys() throws Exception {
		reset("refresh-keeps-sort-keys");
		Scenario s = new Scenario("refresh-keeps-sort-keys",
				"New with the table sorted by Material (descending) and a row selected: the refresh keeps the sort keys "
						+ "and clears the selection");
		OpenRocketDocument a = newDesign();
		frame(a);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		MaterialEditPanel panel = new MaterialEditPanel(a);
		JTable table = table(panel);
		table.getRowSorter().toggleSortOrder(0);
		table.getRowSorter().toggleSortOrder(0);
		table.setRowSelectionInterval(5, 5);
		Obj before = state(ds, panel);
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().name("Sorted user").density(300)));
		List<Object> keys = new ArrayList<>();
		for (RowSorter.SortKey key : table.getRowSorter().getSortKeys()) {
			keys.add("[" + key.getColumn() + ", \"" + key.getSortOrder().name() + "\"]");
		}
		List<Integer> order = new ArrayList<>();
		for (int v = 0; v < table.getRowCount(); v++) {
			order.add(table.convertRowIndexToModel(v));
		}
		s.o.raw("sortAfter", new Obj().raw("keys", array(keys)).ints("order", order)
				.integer("selectedRow", table.getSelectedRow()));
		s.print(before, state(ds, panel), null);
	}

	static void preferencesCancel() throws Exception {
		reset("preferences-cancel");
		Scenario s = new Scenario("preferences-cancel",
				"The preferences dialog's Cancel after the page deleted the application user material Before and added "
						+ "During (PreferencesDialog imports the store's snapshot of its opening)");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material keep = material(Material.Type.BULK, "Before", 100, 0, MaterialGroup.CUSTOM, false);
		Databases.addMaterial(keep);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		Obj before = state(ds, null);
		File snapshot = File.createTempFile("snapshot", ".xml");
		try (FileOutputStream out = new FileOutputStream(snapshot)) {
			PreferencesExporter.exportPreferencesToFile(prefs.getPreferences(), out, false);
		}
		MaterialEditPanel panel = new MaterialEditPanel(a);
		select(panel, keep);
		s.step("Delete", "Before", whileModal(() -> button(panel, "deleteButton").doClick()));
		s.step("New", null, whileModal(() -> button(panel, "addButton").doClick(),
				new Fill().name("During").density(200)));
		s.o.raw("beforeCancel", state(ds, null));
		Preferences node = prefs.getNode("userMaterials");
		Map<String, String> atCancel = new java.util.TreeMap<>();
		for (String key : node.keys()) {
			atCancel.put(key, node.get(key, null));
		}
		PreferencesImporter.importPreferences(snapshot);
		snapshot.delete();
		s.step("Cancel", "the preferences dialog", List.of());
		Obj after = state(ds, null);
		s.bug(82, "material changes take effect at once and survive the preferences dialog's Cancel: Cancel restores "
				+ "the other preferences and leaves the userMaterials node as it is at Cancel");
		node.clear();
		for (Map.Entry<String, String> e : atCancel.entrySet()) {
			node.put(e.getKey(), e.getValue());
		}
		s.print(before, after, state(ds, null));
	}

	static void preferencesReset() throws Exception {
		reset("preferences-reset");
		Scenario s = new Scenario("preferences-reset",
				"Reset all preferences (SwingPreferences.clearPreferences()) with an application user material");
		OpenRocketDocument a = newDesign();
		frame(a);
		Material user = material(Material.Type.BULK, "ResetUser", 150, 0, MaterialGroup.CUSTOM, false);
		Databases.addMaterial(user);
		Map<String, OpenRocketDocument> ds = designs("A", a);
		s.o.raw("setup", setupOf(ds, "A"));
		Obj before = state(ds, new MaterialEditPanel(a));
		prefs.clearPreferences();
		s.step("Reset all preferences", null, List.of());
		Obj after = state(ds, new MaterialEditPanel(a));
		s.bug(83, "Reset all preferences also takes the user-defined materials out of the application's databases "
				+ "(the components keep their copies; nothing is converted)");
		Databases.removeMaterial(user);
		Obj fixed = state(ds, new MaterialEditPanel(a));
		s.print(before, after, fixed);
		// clearPreferences() removed the units node and the rest: what the next scenarios read is the defaults.
		prefs.setComputeFlightInBackground(false);
	}

	// ------------------------------------------------------------------------------------ set-up

	static void bootstrap() throws Exception {
		// Before anything makes a UUID.
		DeterministicUuids.install();
		DeterministicUuids.reseed("materials");
		Path bundledDb = Path.of(System.getProperty("probe.motors"));
		Path dbCopy = Files.createTempFile("probe-motors", ".db");
		Files.copy(bundledDb, dbCopy, StandardCopyOption.REPLACE_EXISTING);
		dbCopy.toFile().deleteOnExit();
		ThrustCurveMotorSetDatabase motors = new ThrustCurveMotorSetDatabase();
		for (ThrustCurveMotor motor : ThrustCurveMotorSQLiteDatabase.readDatabase(dbCopy.toFile())) {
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
				bind(Translator.class).toInstance(RecordingTranslator.INSTANCE);
			}
		};
		Injector injector = Guice.createInjector(
				Modules.override(new info.openrocket.swing.ServicesForTesting()).with(overrides), new PluginModule());
		Application.setInjector(injector);
		// Databases' static initialiser: the built-in materials, then the store's (none in the fresh store).
		Databases.fakeMethod();
	}
}
