package probe;

import info.openrocket.core.aerodynamics.AerodynamicForces;
import info.openrocket.core.aerodynamics.FlightConditions;
import info.openrocket.core.componentanalysis.CAParameters;
import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.motor.Motor;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.MassObject;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.startup.Application;
import info.openrocket.core.util.CoordinateIF;
import info.openrocket.swing.gui.components.StageSelector;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisDialog;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisGeneralPanel;
import info.openrocket.swing.gui.dialogs.componentanalysis.ComponentAnalysisPlotExportPanel;
import info.openrocket.swing.gui.scalefigure.RocketPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;

import java.awt.Color;
import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import javax.swing.AbstractButton;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JComponent;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JPanel;
import javax.swing.JSpinner;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.JTextArea;
import javax.swing.JToggleButton;
import javax.swing.ListCellRenderer;
import javax.swing.ListModel;
import javax.swing.SwingUtilities;
import javax.swing.border.Border;
import javax.swing.border.CompoundBorder;
import javax.swing.table.JTableHeader;
import javax.swing.table.TableModel;
import javax.swing.tree.DefaultTreeSelectionModel;

/**
 * OpenRocket's component analysis dialog (swing gui/dialogs/componentanalysis/: ComponentAnalysisDialog,
 * ComponentAnalysisGeneralPanel, ComponentAnalysisPlotExportPanel, CAPlotPanel, CAExportPanel) for QtRocket's gui-pins
 * family component-analysis (Milestone 7, run 4, part T1): what the dialog shows over each of OpenRocket's example
 * designs, for QtRocket's exit ComponentAnalysisExitGolden (tests/gui/exit/component_analysis_exit_tests.cpp) to compare
 * with, at the three sets of conditions of the core's component analysis goldens (tools/openrocket-analysis, family
 * component-analysis: GoldenComponentAnalysis.h), whose numbers the generator checks the dialog's against, bit for bit.
 * <p>
 * Each design (a line of designs.py's list: its name, kind and file; the examples only) is loaded and settled as
 * QtRocket's goldens load it (DesignInjectors: the bundled motor database, the six component presets of the example
 * designs, SwingPreferences of a fresh store, FlatLaf Light; tools/openrocket-goldens' AutomaticDimensions.settle()),
 * shown in a RocketPanel (its figure's rotation 0; 3D off; no flight in the background) of a JFrame that is never shown,
 * and the dialog is made over it as Tools &gt; Component analysis makes it (new ComponentAnalysisDialog(document,
 * rocketPanel): its owner the frame, never shown). Then, on the event dispatch thread:
 * <ol>
 * <li>"worst": the dialog as it opens (the Worst toggle on: the worst wind direction of the design's selected
 * configuration);</li>
 * <li>"fixed": 30, 5, 0.8 and 60 typed into the General tab's spinners in their default units (degrees, degrees, the
 * Mach number, degrees per second), each committed as Enter commits it (the editor's text field's commitEdit(): the
 * spinner model parses the text); typing the wind direction turns Worst off;</li>
 * <li>the Plot / Export tab as it opens (nothing chosen in it);</li>
 * <li>"supersonic": 45, 10, 1.5 and 120 typed the same way.</li>
 * </ol>
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object.
 * <ul>
 * <li>DESIGN {"name", "file", "rocket": the rocket's name}</li>
 * <li>DIALOG {"title", "tabs", "close", "ok", "okVisible", "labels": the General tab's labels, "analysisTabs",
 * "analysisTips", "tables": [{"headers", "headerTips"}] of Stability, Drag characteristics and Roll dynamics}</li>
 * <li>SET {"set": "worst", "fixed" or "supersonic"}, then GENERAL {"rows": [{"name": the DoubleModel's property,
 * "text": its spinner's text, "unit": its unit selector's text, "value": the model's value in SI units}], "worst": the
 * toggle's state, "warnings": the warning list's texts, "stages": [{"text", "selected", "enabled"}], "configuration":
 * the configuration box's text as its renderer shows it, "referenceLength", "referenceArea": the two value labels'
 * texts, "analysisTab": the selected table, "parameters": {"theta", "aoa", "mach", "rollRate"} (CAParameters, SI),
 * "conditions": {"theta", "refLength", "refArea"} (the panel's FlightConditions)}, then for each table TABLE {"table":
 * "stability", "drag" or "roll", "rows"}, its rows ROW {"texts": the cells as their renderers show them, "depth": the
 * Component cell's hierarchy depth, "icon": whether that cell has an icon, "bold": the columns drawn in bold,
 * "background": for the drag table, each cell's background [r, g, b] (null where it is the table's own), "striped": the
 * columns drawn striped, "raw": the row's numbers as the panel's lists hold them (stability: "name", "motor", "each",
 * "all", "cg", "cp", "cna"; drag: "name", "pressure", "base", "friction", "each", "total"; roll: "name", "forcing",
 * "damping", "total"), which the generator checks against the goldens}, then ENDTABLE</li>
 * <li>PLOTEXPORT {"xAxis": {"items", "selected", "tip"}, "range": [{"text", "unit", "tip"}] of Minimum, Maximum and Step
 * size, "tabs": the inner tabs, "presets": the plot tab's presets as its box's renderer shows them, "preset": the
 * selected one, "plotRows": [{"type": the row's type as its box shows it, "unit", "axis", "components"}],
 * "exportRows": [{"name", "selected", "unit", "components"}], "exportCount": the export's count label}</li>
 * <li>END {"name"}</li>
 * </ul>
 * Doubles are Java's Double.toString(); non-ASCII characters are \\uXXXX escapes (SwingFacts.Json).
 * <p>
 * usage: ComponentAnalysisDialogProbe COMPONENTS DESIGNS (designs.py's output)
 */
public final class ComponentAnalysisDialogProbe {

	/** The conditions typed into the General tab after the dialog opened: wind direction, angle, Mach, roll rate. */
	static final String[][] TYPED = { { "fixed", "30", "5", "0.8", "60" }, { "supersonic", "45", "10", "1.5", "120" } };

	private ComponentAnalysisDialogProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			System.setOut(new java.io.PrintStream(new java.io.FileOutputStream(java.io.FileDescriptor.out), true,
					StandardCharsets.UTF_8));
			System.setProperty("openrocket.3d.disable", "true");
			DesignInjectors.bootstrap(new File(args[0]), "component-analysis");
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
			});
			List<String[]> designs = new ArrayList<>();
			try (BufferedReader reader = new BufferedReader(new FileReader(args[1], StandardCharsets.UTF_8))) {
				for (String line = reader.readLine(); line != null; line = reader.readLine()) {
					String[] fields = line.split("\t");
					if (fields.length == 3 && fields[1].equals("example")) {
						designs.add(fields);
					}
				}
			}
			if (designs.size() != 16) {
				throw new IllegalStateException("expected the 16 examples, found " + designs.size());
			}
			for (String[] design : designs) {
				onEdt(() -> design(design[0], new File(design[2])));
			}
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

	// ------------------------------------------------------------------------------------ a design

	static void design(String name, File file) throws Exception {
		DeterministicUuids.reseed(file.getName());
		OpenRocketDocument document = new GeneralRocketLoader(file).load();
		settle(document.getRocket());
		JFrame frame = new JFrame();
		RocketPanel rocketPanel = new RocketPanel(document);
		rocketPanel.setSelectionModel(new DefaultTreeSelectionModel());
		frame.add(rocketPanel);
		if (rocketPanel.getFigure().getRotation() != 0) {
			throw new IllegalStateException(name + ": the figure's rotation is not 0");
		}
		ComponentAnalysisDialog dialog = new ComponentAnalysisDialog(document, rocketPanel);
		ComponentAnalysisGeneralPanel general = find(dialog, ComponentAnalysisGeneralPanel.class);
		ComponentAnalysisPlotExportPanel plotExport = find(dialog, ComponentAnalysisPlotExportPanel.class);
		line("DESIGN", new SwingFacts.Json().put("name", name).put("file", file.getName())
				.put("rocket", document.getRocket().getName()));
		dialogFacts(dialog, general);

		set("worst", general);
		for (String[] typed : TYPED) {
			List<JSpinner> spinners = children(general, JSpinner.class);
			for (int i = 0; i < 4; i++) {
				type(spinners.get(i), typed[i + 1]);
			}
			if (((JToggleButton) SwingFacts.field(general, "worstToggle")).isSelected()) {
				throw new IllegalStateException(name + ": Worst is on after typing the " + typed[0] + " conditions");
			}
			set(typed[0], general);
			if (typed[0].equals("fixed")) {
				plotExport(plotExport);
			}
		}
		line("END", new SwingFacts.Json().put("name", name));
		dialog.dispose();
		frame.dispose();
	}

	/** Types @p text into @p spinner's editor and commits it as Enter does (SpinnerEditor's key listener). */
	static void type(JSpinner spinner, String text) throws Exception {
		JSpinner.DefaultEditor editor = (JSpinner.DefaultEditor) spinner.getEditor();
		editor.getTextField().setText(text);
		editor.getTextField().commitEdit();
	}

	/** The first component of class @p type below @p root (depth first). */
	static <T> T find(Container root, Class<T> type) {
		for (Component child : root.getComponents()) {
			if (type.isInstance(child)) {
				return type.cast(child);
			}
			if (child instanceof Container inner) {
				T found = find(inner, type);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	/** Every component of class @p type below @p root, depth first, in their containers' order. */
	static <T> List<T> children(Container root, Class<T> type) {
		List<T> found = new ArrayList<>();
		collect(root, type, found);
		return found;
	}

	private static <T> void collect(Container root, Class<T> type, List<T> found) {
		for (Component child : root.getComponents()) {
			if (type.isInstance(child)) {
				found.add(type.cast(child));
			}
			if (child instanceof Container inner) {
				collect(inner, type, found);
			}
		}
	}

	static String text(JSpinner spinner) {
		return ((JSpinner.DefaultEditor) spinner.getEditor()).getTextField().getText();
	}

	static List<String> tabTitles(JTabbedPane tabs) {
		List<String> titles = new ArrayList<>();
		for (int i = 0; i < tabs.getTabCount(); i++) {
			titles.add(tabs.getTitleAt(i));
		}
		return titles;
	}

	static List<String> tabTips(JTabbedPane tabs) {
		List<String> tips = new ArrayList<>();
		for (int i = 0; i < tabs.getTabCount(); i++) {
			tips.add(tabs.getToolTipTextAt(i));
		}
		return tips;
	}

	/** The text @p box's renderer shows for @p value. */
	@SuppressWarnings({ "unchecked", "rawtypes" })
	static String rendered(JComboBox box, Object value, int index) {
		ListCellRenderer renderer = box.getRenderer();
		Component c = renderer.getListCellRendererComponent(new JList(), value, index, false, false);
		return c instanceof JLabel label ? label.getText() : String.valueOf(value);
	}

	@SuppressWarnings("rawtypes")
	static List<String> items(JComboBox box) {
		List<String> items = new ArrayList<>();
		for (int i = 0; i < box.getItemCount(); i++) {
			items.add(rendered(box, box.getItemAt(i), i));
		}
		return items;
	}

	// ------------------------------------------------------------------------------------ the dialog

	static void dialogFacts(ComponentAnalysisDialog dialog, ComponentAnalysisGeneralPanel general) {
		// The dialog's panel: the tabs, Close and the Plot / Export tab's OK button.
		JPanel panel = (JPanel) dialog.getContentPane().getComponent(0);
		JTabbedPane tabs = null;
		List<JButton> buttons = new ArrayList<>();
		for (Component c : panel.getComponents()) {
			if (c instanceof JTabbedPane t) {
				tabs = t;
			} else if (c instanceof JButton b) {
				buttons.add(b);
			}
		}
		if (tabs == null || buttons.size() != 2) {
			throw new IllegalStateException("the dialog's panel: " + buttons.size() + " buttons");
		}
		List<String> labels = new ArrayList<>();
		for (Component c : general.getComponents()) {
			if (c instanceof JLabel label && !(c instanceof UnitSelector)) {
				labels.add(label.getText());
			}
		}
		JTabbedPane analysis = (JTabbedPane) SwingFacts.field(general, "analysisTabbedPane");
		SwingFacts.Json json = new SwingFacts.Json().put("title", dialog.getTitle()).putStrings("tabs", tabTitles(tabs))
				.put("close", buttons.get(0).getText()).put("ok", buttons.get(1).getText())
				.put("okVisible", buttons.get(1).isVisible())
				.putStrings("labels", labels).putStrings("analysisTabs", tabTitles(analysis))
				.putStrings("analysisTips", tabTips(analysis));
		StringBuilder tables = new StringBuilder("[");
		List<JTable> all = children(analysis, JTable.class);
		for (int t = 0; t < all.size(); t++) {
			JTable table = all.get(t);
			List<String> headers = new ArrayList<>();
			List<String> tips = new ArrayList<>();
			JTableHeader header = table.getTableHeader();
			for (int c = 0; c < table.getColumnCount(); c++) {
				headers.add(table.getColumnName(c));
				java.awt.Rectangle rect = header.getHeaderRect(c);
				java.awt.event.MouseEvent event = new java.awt.event.MouseEvent(header, 0, 0, 0,
						rect.x + rect.width / 2, rect.y + rect.height / 2, 0, false);
				tips.add(header.getToolTipText(event));
			}
			tables.append(t > 0 ? ", " : "")
					.append(new SwingFacts.Json().putStrings("headers", headers).putStrings("headerTips", tips));
		}
		tables.append("]");
		line("DIALOG", json.toString().substring(0, json.toString().length() - 1) + ", \"tables\": " + tables + "}");
	}

	// ------------------------------------------------------------------------------------ the General tab

	static void set(String set, ComponentAnalysisGeneralPanel general) throws Exception {
		line("SET", new SwingFacts.Json().put("set", set));
		List<JSpinner> spinners = children(general, JSpinner.class);
		List<UnitSelector> units = children(general, UnitSelector.class);
		String[] models = { "theta", "aoa", "mach", "roll" };
		String[] names = { "Theta", "AOA", "Mach", "RollRate" };
		StringBuilder rows = new StringBuilder("[");
		for (int i = 0; i < 4; i++) {
			info.openrocket.swing.gui.adaptors.DoubleModel model =
					(info.openrocket.swing.gui.adaptors.DoubleModel) SwingFacts.field(general, models[i]);
			rows.append(i > 0 ? ", " : "").append(new SwingFacts.Json().put("name", names[i])
					.put("text", text(spinners.get(i))).put("unit", units.get(i).getText())
					.put("value", model.getValue()));
		}
		rows.append("]");
		@SuppressWarnings("unchecked")
		ListModel<Object> warningModel = ((JList<Object>) SwingFacts.field(general, "warningList")).getModel();
		List<String> warnings = new ArrayList<>();
		for (int i = 0; i < warningModel.getSize(); i++) {
			warnings.add(String.valueOf(warningModel.getElementAt(i)));
		}
		StringBuilder stages = new StringBuilder("[");
		StageSelector stageSelector = find(general, StageSelector.class);
		List<JToggleButton> toggles = children(stageSelector, JToggleButton.class);
		for (int i = 0; i < toggles.size(); i++) {
			JToggleButton b = toggles.get(i);
			stages.append(i > 0 ? ", " : "").append(new SwingFacts.Json().put("text", b.getText())
					.put("selected", b.isSelected()).put("enabled", b.isEnabled()));
		}
		stages.append("]");
		JComboBox<?> configurations = find(general, info.openrocket.swing.gui.components.ConfigurationComboBox.class);
		CAParameters parameters = general.getParameters();
		FlightConditions conditions = (FlightConditions) SwingFacts.field(general, "conditions");
		JTabbedPane analysis = (JTabbedPane) SwingFacts.field(general, "analysisTabbedPane");
		SwingFacts.Json json = new SwingFacts.Json()
				.put("worst", ((JToggleButton) SwingFacts.field(general, "worstToggle")).isSelected())
				.putStrings("warnings", warnings)
				.put("configuration", rendered(configurations, configurations.getSelectedItem(), -1))
				.put("referenceLength", units.get(4).getText()).put("referenceArea", units.get(5).getText())
				.put("analysisTab", analysis.getSelectedIndex())
				.put("parameters", new SwingFacts.Json().put("theta", parameters.getTheta())
						.put("aoa", parameters.getAOA()).put("mach", parameters.getMach())
						.put("rollRate", parameters.getRollRate()))
				.put("conditions", new SwingFacts.Json().put("theta", conditions.getTheta())
						.put("refLength", conditions.getRefLength()).put("refArea", conditions.getRefArea()));
		if (units.size() != 6) {
			throw new IllegalStateException("the General tab has " + units.size() + " unit selectors");
		}
		String text = json.toString();
		line("GENERAL", "{\"rows\": " + rows + ", \"stages\": " + stages + ", " + text.substring(1));

		List<JTable> tables = children(analysis, JTable.class);
		String[] tableNames = { "stability", "drag", "roll" };
		for (int t = 0; t < tables.size(); t++) {
			table(tableNames[t], tables.get(t), general);
		}
	}

	static void table(String name, JTable table, ComponentAnalysisGeneralPanel general) throws Exception {
		TableModel model = table.getModel();
		line("TABLE", new SwingFacts.Json().put("table", name).put("rows", table.getRowCount()));
		Method depthOf = findMethod(model.getClass(), "getHierarchyDepthForRow");
		depthOf.setAccessible(true);
		List<?> data = (List<?>) SwingFacts.field(general,
				name.equals("stability") ? "stabData" : name.equals("drag") ? "dragData" : "rollData");
		if (data.size() != table.getRowCount()) {
			throw new IllegalStateException(name + ": " + data.size() + " rows of data, " + table.getRowCount()
					+ " in the table");
		}
		Color tableBackground = table.getBackground();
		for (int r = 0; r < table.getRowCount(); r++) {
			List<String> texts = new ArrayList<>();
			List<Integer> bold = new ArrayList<>();
			List<Integer> striped = new ArrayList<>();
			StringBuilder backgrounds = new StringBuilder("[");
			boolean icon = false;
			for (int c = 0; c < table.getColumnCount(); c++) {
				Object value = table.getValueAt(r, c);
				Component rendered = table.getCellRenderer(r, c).getTableCellRendererComponent(table, value, false,
						false, r, c);
				JLabel label = (JLabel) rendered;
				texts.add(label.getText());
				if (label.getFont().isBold()) {
					bold.add(c);
				}
				if (label.getUI().getClass().getSimpleName().equals("StripedLabelUI")) {
					striped.add(c);
				}
				if (c == 0) {
					icon = label.getIcon() != null;
					int expected = (Integer) depthOf.invoke(model, r) * 12;
					Border border = label.getBorder();
					int inset = border instanceof CompoundBorder compound
							? compound.getInsideBorder().getBorderInsets(label).left
							: -1;
					if (inset != expected) {
						throw new IllegalStateException(name + " row " + r + ": indent " + inset + ", depth "
								+ depthOf.invoke(model, r));
					}
				}
				Color background = label.getBackground();
				backgrounds.append(c > 0 ? ", " : "");
				if (background.equals(tableBackground) || !name.equals("drag")) {
					backgrounds.append("null");
				} else {
					backgrounds.append("[").append(background.getRed()).append(", ").append(background.getGreen())
							.append(", ").append(background.getBlue()).append("]");
				}
			}
			backgrounds.append("]");
			SwingFacts.Json json = new SwingFacts.Json().putStrings("texts", texts)
					.put("depth", (Integer) depthOf.invoke(model, r)).put("icon", icon)
					.putInts("bold", bold.stream().mapToInt(Integer::intValue).toArray())
					.putInts("striped", striped.stream().mapToInt(Integer::intValue).toArray())
					.put("raw", raw(name, data.get(r)));
			String text = json.toString();
			if (name.equals("drag")) {
				text = text.substring(0, text.length() - 1) + ", \"background\": " + backgrounds + "}";
			}
			line("ROW", text);
		}
		line("ENDTABLE", new SwingFacts.Json().put("table", name));
	}

	static Method findMethod(Class<?> c, String name) {
		for (Class<?> k = c; k != null; k = k.getSuperclass()) {
			for (Method m : k.getDeclaredMethods()) {
				if (m.getName().equals(name) && m.getParameterCount() == 1) {
					return m;
				}
			}
		}
		throw new IllegalStateException("no method " + name + " in " + c);
	}

	/** A row's numbers as the panel's lists hold them. */
	static SwingFacts.Json raw(String table, Object row) throws Exception {
		if (table.equals("stability")) {
			CoordinateIF cm = (CoordinateIF) SwingFacts.field(row, "cm");
			Object source = SwingFacts.field(row, "source");
			return new SwingFacts.Json().put("name", (String) SwingFacts.field(row, "name"))
					.put("motor", source instanceof Motor).put("each", (Double) SwingFacts.field(row, "eachMass"))
					.put("all", cm.getWeight()).put("cg", cm.getX()).put("cp", (Double) SwingFacts.field(row, "cpx"))
					.put("cna", (Double) SwingFacts.field(row, "cna"));
		}
		AerodynamicForces forces = (AerodynamicForces) row;
		RocketComponent c = forces.getComponent();
		String name = c instanceof Rocket ? "Total (Rocket)" : c.toString();
		if (table.equals("drag")) {
			return new SwingFacts.Json().put("name", name).put("pressure", forces.getPressureCD())
					.put("base", forces.getBaseCD()).put("friction", forces.getFrictionCD())
					.put("each", forces.getCD()).put("total", forces.getCDTotal());
		}
		return new SwingFacts.Json().put("name", name).put("forcing", forces.getCrollForce())
				.put("damping", forces.getCrollDamp()).put("total", forces.getCroll());
	}

	// ------------------------------------------------------------------------------------ the Plot / Export tab

	@SuppressWarnings("rawtypes")
	static void plotExport(ComponentAnalysisPlotExportPanel panel) throws Exception {
		JComboBox xAxis = (JComboBox) SwingFacts.field(panel, "parameterSelector");
		List<JSpinner> spinners = new ArrayList<>();
		List<UnitSelector> units = new ArrayList<>();
		JPanel top = (JPanel) xAxis.getParent();
		collect(top, JSpinner.class, spinners);
		collect(top, UnitSelector.class, units);
		if (spinners.size() != 3 || units.size() != 3) {
			throw new IllegalStateException("the X axis box: " + spinners.size() + " spinners");
		}
		StringBuilder range = new StringBuilder("[");
		for (int i = 0; i < 3; i++) {
			range.append(i > 0 ? ", " : "").append(new SwingFacts.Json().put("text", text(spinners.get(i)))
					.put("unit", units.get(i).getText()).put("tip", spinners.get(i).getToolTipText()));
		}
		range.append("]");
		JTabbedPane tabs = (JTabbedPane) SwingFacts.field(panel, "tabbedPane");

		// The plot tab: its presets and its rows (CAPlotTypeSelectors).
		Object plotTab = SwingFacts.field(panel, "plotTab");
		JComboBox presets = (JComboBox) SwingFacts.field(plotTab, "configurationSelector");
		JPanel typeSelectors = (JPanel) SwingFacts.field(plotTab, "typeSelectorPanel");
		StringBuilder plotRows = new StringBuilder("[");
		int n = 0;
		for (Component c : typeSelectors.getComponents()) {
			JComboBox type = (JComboBox) SwingFacts.field(c, "typeSelector");
			UnitSelector unit = (UnitSelector) SwingFacts.field(c, "unitSelector");
			JComboBox axis = (JComboBox) SwingFacts.field(c, "axisSelector");
			JTextArea components = (JTextArea) SwingFacts.field(c, "selectedComponentsLabel");
			Method display = findMethod(c.getClass(), "getDisplayString");
			display.setAccessible(true);
			plotRows.append(n++ > 0 ? ", " : "").append(new SwingFacts.Json()
					.put("type", (String) display.invoke(c, type.getSelectedItem())).put("unit", unit.getText())
					.put("axis", String.valueOf(axis.getSelectedItem())).put("components", components.getText()));
		}
		plotRows.append("]");

		// The export tab: its rows (CSVExportPanel's DataTypeRows) and the CAExportPanel's components.
		Object exportTab = SwingFacts.field(panel, "exportTab");
		List<?> dataTypeRows = (List<?>) SwingFacts.field(exportTab, "dataTypeRows");
		List<?> componentLabels = (List<?>) SwingFacts.field(exportTab, "selectedComponentsLabels");
		StringBuilder exportRows = new StringBuilder("[");
		for (int i = 0; i < dataTypeRows.size(); i++) {
			Object row = dataTypeRows.get(i);
			exportRows.append(i > 0 ? ", " : "").append(new SwingFacts.Json()
					.put("name", ((JLabel) SwingFacts.field(row, "nameLabel")).getText())
					.put("selected", ((JCheckBox) SwingFacts.field(row, "exportCheckBox")).isSelected())
					.put("unit", ((UnitSelector) SwingFacts.field(row, "unitSelector")).getText())
					.put("components", ((JTextArea) componentLabels.get(i)).getText()));
		}
		exportRows.append("]");

		SwingFacts.Json json = new SwingFacts.Json()
				.put("xAxis", new SwingFacts.Json().putStrings("items", items(xAxis))
						.put("selected", xAxis.getSelectedIndex()).put("tip", xAxis.getToolTipText()))
				.putStrings("tabs", tabTitles(tabs)).put("tab", tabs.getSelectedIndex())
				.putStrings("presets", items(presets)).put("preset", presets.getSelectedIndex())
				.put("exportCount", ((JLabel) SwingFacts.field(exportTab, "selectedCountLabel")).getText());
		String text = json.toString();
		line("PLOTEXPORT", "{\"range\": " + range + ", \"plotRows\": " + plotRows + ", \"exportRows\": " + exportRows
				+ ", " + text.substring(1));
	}

	// ------------------------------------------------------------------------------------ settling

	/** tools/openrocket-goldens' AutomaticDimensions.settle(). */
	static void settle(Rocket rocket) {
		List<RocketComponent> components = new ArrayList<>();
		for (RocketComponent c : rocket) {
			components.add(c);
		}
		List<Object> previous = settledValues(components);
		for (int pass = 0; pass < 20; pass++) {
			List<Object> current = settledValues(components);
			if (current.equals(previous)) {
				return;
			}
			previous = current;
		}
		throw new IllegalStateException("did not settle: " + rocket.getName());
	}

	static List<Object> settledValues(List<RocketComponent> components) {
		List<Object> values = new ArrayList<>();
		for (RocketComponent c : components) {
			if (c instanceof BodyTube tube) {
				values.add(tube.getOuterRadius());
				values.add(tube.getInnerRadius());
			}
			if (c instanceof SymmetricComponent s) {
				values.add(s.getForeRadius());
				values.add(s.getAftRadius());
				values.add(s.usesPreviousCompAutomatic());
				values.add(s.usesNextCompAutomatic());
			}
			if (c instanceof RingComponent ring) {
				values.add(ring.getOuterRadius());
				values.add(ring.getInnerRadius());
			}
			if (c instanceof MassObject m) {
				values.add(m.getRadius());
				values.add(m.getLength());
			}
		}
		return values;
	}
}
