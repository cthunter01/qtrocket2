package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.OpenRocketDocumentFactory;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.document.StorageOptions;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.file.GeneralRocketSaver;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.simulation.FlightDataType;
import info.openrocket.core.simulation.customexpression.CustomExpression;
import info.openrocket.core.simulation.customexpression.CustomExpressionSimulationListener;
import info.openrocket.core.unit.FixedUnitGroup;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.swing.gui.components.UnitSelector;
import info.openrocket.swing.gui.customexpression.CustomExpressionDialog;
import info.openrocket.swing.gui.customexpression.CustomExpressionPanel;
import info.openrocket.swing.gui.customexpression.ExpressionBuilderDialog;
import info.openrocket.swing.gui.plot.PlotPanel;
import info.openrocket.swing.gui.plot.PlotTypeSelector;
import info.openrocket.swing.gui.simulation.SimulationExportPanel;
import info.openrocket.swing.gui.simulation.SimulationPlotPanel;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;
import info.openrocket.swing.gui.util.SwingPreferences;
import info.openrocket.core.startup.Application;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import javax.swing.Icon;
import javax.swing.JButton;
import javax.swing.JCheckBox;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JPanel;
import javax.swing.JScrollPane;
import javax.swing.JTextField;
import javax.swing.SwingUtilities;

/**
 * OpenRocket's Custom Expressions dialog (swing gui/customexpression/: CustomExpressionDialog over
 * CustomExpressionPanel, and ExpressionBuilderDialog) for QtRocket's gui-pins family custom-expressions (Milestone 7,
 * run 4, part T2): what the dialog shows over designs with custom expressions, for QtRocket's exit
 * CustomExpressionsExitGolden (tests/gui/exit/custom_expressions_exit_tests.cpp) to compare with. What the probe
 * expression-builder of tools/openrocket-probes pins already (the operators, the selectors, the builder of a new
 * expression and its LEDs as the fields are committed) is not pinned again.
 * <p>
 * Three designs, each made in OpenRocket, saved by OpenRocket (GeneralRocketSaver, without simulation data: an archive
 * whose entry rocket.ork the probe writes into OUTPUT as a plain .ork file, the reference's way, tools/
 * openrocket-gui-reference/README.md, "Determinism") and loaded again from that file (GeneralRocketLoader), as QtRocket's
 * File &gt; Open loads it; the dialog and the builders are made over the loaded design:
 * <ul>
 * <li>"builder-probe": the design of the probe expression-builder (OpenRocketDocumentFactory.createNewRocket() with the
 * expressions qtrProbeEk and qtrProbeOdd, the second in "furlongs", a unit no unit group knows);</li>
 * <li>"simple-model-rocket": the example "A simple model rocket" with five expressions: a plain one, an index, a range
 * in a function, one that uses another expression's symbol, and one in joules; its first simulation is then run with
 * the expressions' listener (as SimulationRunDialog's worker runs it), and the types of its flight are read as the plot
 * tab and the export tab of the simulation dialog list them;</li>
 * <li>"unparsable": a new rocket with an expression that does not parse, whose builder shows a red LED.</li>
 * </ul>
 * Every component id comes from DeterministicUuids, reseeded from the design's name, so every run writes the same
 * files. Under xvfb with FlatLaf Light, in shared/probe/DesignInjectors' environment (the bundled motors, the six
 * presets of the example designs, one SwingPreferences of a fresh store, MotorNameColumn false); the dialogs are made
 * (their owner a JFrame) and never shown.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object.
 * <ul>
 * <li>DESIGN {"name", "file": the plain .ork file's name, "entries": the saved archive's entries, "rocket": the
 * rocket's name, "simulations": the number of simulations}</li>
 * <li>EXPRESSION {"name", "symbol", "unit", "expression"}: the loaded design's expressions, in order</li>
 * <li>DIALOG {"title", "modality", "defaultClose", "rowsTip": the rows panel's tool tip, "buttons": [{"text", "tip"}]
 * of New expression, Import and Close}</li>
 * <li>ROW {"nameLabel", "name", "symbolLabel", "symbol", "unitLabel": the labels' texts as shown (the name and the
 * symbol with their spaces), "unit": the unit selector's text, "units": its unit group's units, "up", "down", "edit",
 * "delete": {"tip", "visible"}}</li>
 * <li>BUILDER {"row", "title", "modality", "labels": the labels' texts, "fields": the texts of the name, symbol, unit
 * and expression fields, "leds": {"name", "unit", "expression"}: "OK" or "Bad" (the icon's description), "ledTips",
 * "buttons": [{"text", "enabled"}]}: the builder of the row's expression (new ExpressionBuilderDialog(dialog, document,
 * expression), as the row's Edit makes it)</li>
 * <li>TYPES {"simulation", "branches", "types": [{"name", "symbol", "unit": the unit group's default unit, "units",
 * "group"}]}: the first branch's types after the run (FlightDataBranch.getTypes(): what both tabs list)</li>
 * <li>PLOT {"domain": the X axis box's items, "domainGroups": [{"group", "items"}] as its popup groups them,
 * "rowTypes": the first Y row's type box's items}: SimulationPlotPanel.create() of the simulation</li>
 * <li>EXPORT {"rows": [{"name", "selected", "unit"}]}: SimulationExportPanel.create() of the simulation</li>
 * <li>END {"name"}</li>
 * </ul>
 * Non-ASCII characters are \\uXXXX escapes (SwingFacts.Json).
 * <p>
 * usage: CustomExpressionsDialogProbe COMPONENTS EXAMPLES OUTPUT
 */
public final class CustomExpressionsDialogProbe {

	private CustomExpressionsDialogProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			System.setOut(new java.io.PrintStream(new java.io.FileOutputStream(java.io.FileDescriptor.out), true,
					StandardCharsets.UTF_8));
			System.setProperty("openrocket.3d.disable", "true");
			DesignInjectors.bootstrap(new File(args[0]), "custom-expressions");
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				((SwingPreferences) Application.getPreferences()).setComputeFlightInBackground(false);
			});
			File examples = new File(args[1]);
			File output = new File(args[2]);
			onEdt(() -> builderProbe(output));
			onEdt(() -> simpleModelRocket(examples, output));
			onEdt(() -> unparsable(output));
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
		return json.substring(0, json.length() - 1) + ", \"" + key + "\": " + value + "}";
	}

	// ------------------------------------------------------------------------------------------- the designs

	static void builderProbe(File output) throws Exception {
		DeterministicUuids.reseed("builder-probe");
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		document.addCustomExpression(new CustomExpression(document, "Builder probe energy", "qtrProbeEk", "J",
				".5*m*Vt^2"));
		document.addCustomExpression(new CustomExpression(document, "Builder probe odd", "qtrProbeOdd", "furlongs",
				"h"));
		OpenRocketDocument loaded = saveAndLoad("builder-probe", document, output);
		walk(loaded);
		line("END", new SwingFacts.Json().put("name", "builder-probe"));
	}

	static void simpleModelRocket(File examples, File output) throws Exception {
		DeterministicUuids.reseed("simple-model-rocket");
		OpenRocketDocument document = new GeneralRocketLoader(new File(examples, "A simple model rocket.ork")).load();
		String[][] expressions = { { "Exit altitude", "qtrExitH", "m", "h" },
				{ "Exit altitude at one second", "qtrExitH1", "m", "h[1]" },
				{ "Exit mean altitude", "qtrExitMeanH", "m", "mean(h[0:t])" },
				{ "Exit doubled altitude", "qtrExitTwiceH", "m", "qtrExitH*2" },
				{ "Exit kinetic energy", "qtrExitEk", "J", ".5*m*Vt^2" } };
		for (String[] e : expressions) {
			document.addCustomExpression(new CustomExpression(document, e[0], e[1], e[2], e[3]));
		}
		OpenRocketDocument loaded = saveAndLoad("simple-model-rocket", document, output);
		walk(loaded);
		run(loaded);
		line("END", new SwingFacts.Json().put("name", "simple-model-rocket"));
	}

	static void unparsable(File output) throws Exception {
		DeterministicUuids.reseed("unparsable");
		OpenRocketDocument document = OpenRocketDocumentFactory.createNewRocket();
		document.addCustomExpression(new CustomExpression(document, "Exit unparsable", "qtrExitBad", "m", "h)("));
		OpenRocketDocument loaded = saveAndLoad("unparsable", document, output);
		walk(loaded);
		line("END", new SwingFacts.Json().put("name", "unparsable"));
	}

	/**
	 * Saves @p document as OpenRocket's Save as saves it, without simulation data, writes the archive's rocket.ork into
	 * @p output as NAME.ork, and loads that file.
	 */
	static OpenRocketDocument saveAndLoad(String name, OpenRocketDocument document, File output) throws Exception {
		File archive = File.createTempFile("custom-expressions", ".ork");
		archive.deleteOnExit();
		StorageOptions options = new StorageOptions();
		options.setSaveSimulationData(false);
		new GeneralRocketSaver().save(archive, document, options);
		List<String> entries = new ArrayList<>();
		byte[] rocket = null;
		try (ZipInputStream zip = new ZipInputStream(new FileInputStream(archive))) {
			for (ZipEntry entry = zip.getNextEntry(); entry != null; entry = zip.getNextEntry()) {
				entries.add(entry.getName());
				if (entry.getName().equals("rocket.ork")) {
					rocket = readAll(zip);
				} else if (entry.getName().startsWith("decals/")) {
					// The design's decal images, next to the plain file as its loaders read them (the
					// reference's decals/ directory).
					File decal = new File(output, entry.getName());
					decal.getParentFile().mkdirs();
					Files.write(decal.toPath(), readAll(zip));
				}
			}
		}
		if (rocket == null) {
			throw new IllegalStateException(name + ": no rocket.ork in the archive");
		}
		File file = new File(output, name + ".ork");
		Files.write(file.toPath(), rocket);
		OpenRocketDocument loaded = new GeneralRocketLoader(file).load();
		line("DESIGN", new SwingFacts.Json().put("name", name).put("file", file.getName()).putStrings("entries",
				entries).put("rocket", loaded.getRocket().getName()).put("simulations", loaded.getSimulations().size()));
		for (CustomExpression e : loaded.getCustomExpressions()) {
			line("EXPRESSION", new SwingFacts.Json().put("name", e.getName()).put("symbol", e.getSymbol())
					.put("unit", e.getUnit()).put("expression", e.getExpressionString()));
		}
		return loaded;
	}

	static byte[] readAll(InputStream in) throws Exception {
		ByteArrayOutputStream bytes = new ByteArrayOutputStream();
		byte[] buffer = new byte[8192];
		for (int n = in.read(buffer); n > 0; n = in.read(buffer)) {
			bytes.write(buffer, 0, n);
		}
		return bytes.toByteArray();
	}

	// ------------------------------------------------------------------------------------------- the dialog

	static void walk(OpenRocketDocument document) throws Exception {
		JFrame frame = new JFrame();
		CustomExpressionDialog dialog = new CustomExpressionDialog(document, frame);
		CustomExpressionPanel panel = find(dialog, CustomExpressionPanel.class).get(0);
		JPanel rows = (JPanel) SwingFacts.field(panel, "expressionSelectorPanel");
		List<JButton> buttons = new ArrayList<>();
		for (Component c : panel.getComponents()) {
			if (c instanceof JButton) {
				buttons.add((JButton) c);
			}
		}
		if (buttons.size() != 3 || !(panel.getComponent(0) instanceof JScrollPane)) {
			throw new IllegalStateException("not the panel of three buttons below the rows");
		}
		SwingFacts.Json dialogJson = new SwingFacts.Json().put("title", dialog.getTitle())
				.put("modality", dialog.getModalityType().toString()).put("defaultClose",
						dialog.getDefaultCloseOperation()).put("rowsTip", rows.getToolTipText());
		StringBuilder buttonsJson = new StringBuilder("[");
		for (int i = 0; i < buttons.size(); i++) {
			buttonsJson.append(i > 0 ? ", " : "").append(new SwingFacts.Json().put("text", buttons.get(i).getText())
					.put("tip", buttons.get(i).getToolTipText()));
		}
		line("DIALOG", withMember(dialogJson.toString(), "buttons", buttonsJson + "]"));
		List<CustomExpression> expressions = document.getCustomExpressions();
		if (rows.getComponentCount() != expressions.size()) {
			throw new IllegalStateException(rows.getComponentCount() + " rows for " + expressions.size()
					+ " expressions");
		}
		for (int i = 0; i < rows.getComponentCount(); i++) {
			row((Container) rows.getComponent(i));
		}
		for (int i = 0; i < expressions.size(); i++) {
			builder(i, dialog, document, expressions.get(i));
		}
		dialog.dispose();
		frame.dispose();
	}

	/** A row (CustomExpressionPanel's SingleExpression): its components in the order the panel adds them. */
	static void row(Container row) {
		if (!row.getClass().getSimpleName().equals("SingleExpression") || row.getComponentCount() != 13) {
			throw new IllegalStateException("not a row: " + row.getClass() + " of " + row.getComponentCount());
		}
		UnitSelector unit = (UnitSelector) row.getComponent(7);
		List<String> units = unitsOf(unit.getUnitGroup());
		line("ROW", new SwingFacts.Json().put("nameLabel", text(row, 0)).put("name", text(row, 1))
				.put("symbolLabel", text(row, 3)).put("symbol", text(row, 4)).put("unitLabel", text(row, 6))
				.put("unit", unit.getText()).putStrings("units", units).put("up", button(row, 9))
				.put("down", button(row, 10)).put("edit", button(row, 11)).put("delete", button(row, 12)));
	}

	static String text(Container row, int index) {
		return ((JLabel) row.getComponent(index)).getText();
	}

	static SwingFacts.Json button(Container row, int index) {
		JButton button = (JButton) row.getComponent(index);
		return new SwingFacts.Json().put("tip", button.getToolTipText()).put("visible", button.isVisible());
	}

	/** The builder of the row @p row's expression, as the row's Edit makes it; disposed, never shown. */
	static void builder(int row, CustomExpressionDialog dialog, OpenRocketDocument document,
			CustomExpression expression) throws Exception {
		ExpressionBuilderDialog builder = new ExpressionBuilderDialog(dialog, document, expression);
		List<String> labels = new ArrayList<>();
		List<String> fields = new ArrayList<>();
		List<String> buttons = new ArrayList<>();
		StringBuilder buttonsJson = new StringBuilder("[");
		for (Component c : all(builder.getContentPane())) {
			if (c instanceof JLabel && ((JLabel) c).getIcon() == null) {
				labels.add(((JLabel) c).getText());
			} else if (c instanceof JTextField) {
				fields.add(((JTextField) c).getText());
			} else if (c instanceof JButton) {
				JButton b = (JButton) c;
				buttonsJson.append(buttons.isEmpty() ? "" : ", ")
						.append(new SwingFacts.Json().put("text", b.getText()).put("enabled", b.isEnabled()));
				buttons.add(b.getText());
			}
		}
		JLabel name = (JLabel) SwingFacts.field(builder, "nameCheck");
		JLabel unit = (JLabel) SwingFacts.field(builder, "unitCheck");
		JLabel check = (JLabel) SwingFacts.field(builder, "expressionCheck");
		SwingFacts.Json leds = new SwingFacts.Json().put("name", iconName(name.getIcon()))
				.put("unit", iconName(unit.getIcon())).put("expression", iconName(check.getIcon()));
		String json = new SwingFacts.Json().put("row", row).put("title", builder.getTitle())
				.put("modality", builder.getModalityType().toString()).putStrings("labels", labels)
				.putStrings("fields", fields).put("leds", leds)
				.putStrings("ledTips", List.of(name.getToolTipText(), unit.getToolTipText(), check.getToolTipText()))
				.toString();
		line("BUILDER", withMember(json, "buttons", buttonsJson + "]"));
		builder.dispose();
	}

	static String iconName(Icon icon) {
		return icon == null ? "-" : icon.toString();
	}

	// ------------------------------------------------------------------------------------------- the run

	/** The first simulation run with the expressions' listener, then its types as the plot and export tabs list them. */
	static void run(OpenRocketDocument document) throws Exception {
		Simulation simulation = document.getSimulations().get(0);
		simulation.simulate(new CustomExpressionSimulationListener(document.getCustomExpressions()));
		FlightData data = simulation.getSimulatedData();
		FlightDataBranch branch = data.getBranch(0);
		StringBuilder types = new StringBuilder("[");
		FlightDataType[] all = branch.getTypes();
		for (int i = 0; i < all.length; i++) {
			FlightDataType type = all[i];
			List<String> units = unitsOf(type.getUnitGroup());
			types.append(i > 0 ? ", " : "").append(new SwingFacts.Json().put("name", type.getName())
					.put("symbol", type.getSymbol()).put("unit", type.getUnitGroup().getDefaultUnit().getUnit())
					.putStrings("units", units).put("group", type.getGroup().getName()));
		}
		line("TYPES", withMember(new SwingFacts.Json().put("simulation", simulation.getName())
				.put("branches", data.getBranchCount()).toString(), "types", types + "]"));

		SimulationPlotPanel plot = SimulationPlotPanel.create(simulation);
		JFrame frame = new JFrame();
		frame.add(plot);
		JComboBox<?> domain = (JComboBox<?>) field(plot, PlotPanel.class, "domainTypeSelector");
		List<PlotTypeSelector> rows = find(plot, PlotTypeSelector.class);
		JComboBox<?> rowTypes = (JComboBox<?>) field(rows.get(0), PlotTypeSelector.class, "typeSelector");
		StringBuilder groups = new StringBuilder("[");
		@SuppressWarnings("unchecked")
		Map<Object, List<Object>> map = (Map<Object, List<Object>>) SwingFacts.field(domain, "itemGroupMap");
		boolean first = true;
		for (Map.Entry<Object, List<Object>> entry : map.entrySet()) {
			List<String> items = new ArrayList<>();
			for (Object item : entry.getValue()) {
				items.add(item.toString());
			}
			groups.append(first ? "" : ", ").append(new SwingFacts.Json().put("group", entry.getKey().toString())
					.putStrings("items", items));
			first = false;
		}
		line("PLOT", withMember(new SwingFacts.Json().putStrings("domain", items(domain))
				.putStrings("rowTypes", items(rowTypes)).toString(), "domainGroups", groups + "]"));
		frame.dispose();

		SimulationExportPanel export = SimulationExportPanel.create(simulation);
		@SuppressWarnings("unchecked")
		List<Object> dataRows = (List<Object>) SwingFacts.field(export, "dataTypeRows");
		StringBuilder exportRows = new StringBuilder("[");
		for (int i = 0; i < dataRows.size(); i++) {
			Object r = dataRows.get(i);
			exportRows.append(i > 0 ? ", " : "").append(new SwingFacts.Json()
					.put("name", ((JLabel) SwingFacts.field(r, "nameLabel")).getText())
					.put("selected", ((JCheckBox) SwingFacts.field(r, "exportCheckBox")).isSelected())
					.put("unit", ((UnitSelector) SwingFacts.field(r, "unitSelector")).getText()));
		}
		line("EXPORT", "{\"rows\": " + exportRows + "]}");
	}

	static List<String> items(JComboBox<?> box) {
		List<String> items = new ArrayList<>();
		for (int i = 0; i < box.getItemCount(); i++) {
			items.add(String.valueOf(box.getItemAt(i)));
		}
		return items;
	}

	// ------------------------------------------------------------------------------------------- helpers

	/**
	 * The units of @p group, in its order; a FixedUnitGroup's one unit (its getUnitCount() is 1, but it holds no unit
	 * for getUnit(0): getDefaultUnit() makes it).
	 */
	static List<String> unitsOf(UnitGroup group) {
		List<String> units = new ArrayList<>();
		if (group instanceof FixedUnitGroup) {
			units.add(group.getDefaultUnit().getUnit());
			return units;
		}
		for (int i = 0; i < group.getUnitCount(); i++) {
			units.add(group.getUnit(i).getUnit());
		}
		return units;
	}

	static Object field(Object owner, Class<?> declaring, String name) throws Exception {
		Field f = declaring.getDeclaredField(name);
		f.setAccessible(true);
		return f.get(owner);
	}

	static List<Component> all(Container container) {
		List<Component> components = new ArrayList<>();
		for (Component child : container.getComponents()) {
			components.add(child);
			if (child instanceof Container) {
				components.addAll(all((Container) child));
			}
		}
		return components;
	}

	static <T> List<T> find(Container container, Class<T> type) {
		List<T> found = new ArrayList<>();
		for (Component c : all(container)) {
			if (type.isInstance(c)) {
				found.add(type.cast(c));
			}
		}
		return found;
	}

}
