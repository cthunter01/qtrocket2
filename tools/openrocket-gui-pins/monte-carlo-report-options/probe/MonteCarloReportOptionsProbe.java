package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.swing.gui.dialogs.MonteCarloReportOptionsAccess;
import info.openrocket.swing.gui.simulation.LandingDispersionAnalysisCache;
import info.openrocket.swing.gui.simulation.LandingDispersionDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import javax.swing.JButton;
import javax.swing.JFrame;
import javax.swing.JPanel;
import javax.swing.JTable;
import javax.swing.SwingUtilities;
import javax.swing.Timer;
import javax.swing.table.TableColumn;

/**
 * OpenRocket's choice of the simulations of the Monte Carlo report (swing gui/dialogs/MonteCarloReportOptionsPanel.java,
 * which PrintDialog.prepareMonteCarloReport() shows) for QtRocket's gui-pins family monte-carlo-report-options
 * (Milestone 8, run 3, part D4): what its table shows over a design whose simulations are configured in every way the
 * panel tells apart, and after what a user does with it, for QtRocket's dialogs/print/ (MonteCarloReportTableModel,
 * MonteCarloReportOptionsDialog) to be compared with.
 * <p>
 * The design is the example "A simple model rocket", loaded and settled as QtRocket's goldens load it (the family
 * optimizer's OptimizerEnvironment, compiled with this probe). By OpenRocket's API its five simulations get:
 * <ol>
 * <li>settings of 40 runs, with their result in LandingDispersionAnalysisCache ("Cached");</li>
 * <li>settings of 1500 runs, with the result of settings of 1000 in the cache ("Must be run");</li>
 * <li>settings of 25 runs and no result ("Must be run");</li>
 * <li>nothing ("Not configured");</li>
 * <li>nothing.</li>
 * </ol>
 * A result is made by hand of two runs: nothing is flown.
 * <p>
 * The panel is made, never shown; its owner is a JFrame never shown. The setup dialog a tick or Configure opens
 * (LandingDispersionDialog) is shown, on the virtual display, and modal: a javax.swing.Timer finds it by its class, gives
 * the simulation the step's settings through the API as the dialog's saveSettings() does, or none, and disposes it.
 * dispose() asks and saves nothing; closing the window would save the dialog's own changed settings (closeDialog()).
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object (CanonicalJson's).
 * <ul>
 * <li>DESIGN {"file", "rocket": its name, "simulations": [{"name", "runs": the run count of its settings or null,
 * "cachedRuns": that of the result in the cache or null}]}</li>
 * <li>PANEL {"preferredSize": [width, height], "columns": [{"name", "preferredWidth", "maxWidth": null for
 * Integer.MAX_VALUE, "class": getColumnClass()}], "configure": the button's text}</li>
 * <li>STATE {"action": "open", or the step before it: "untick" and "tick" (JTable.setValueAt() of the row's first
 * cell), "select" (setRowSelectionInterval()), "configure" (the button's doClick()) and "refresh" (refreshStatuses(),
 * after the row's settings were cleared through the API), "row": the row of the step or null, "setup": null, or for a
 * step that opened the setup dialog {"simulation": the name of the simulation it was opened for, "runs": the run count
 * of the settings it left or null for none}, "rows": per row its cells [{"value", "class": the value's class or null}],
 * "configureEnabled", "selectedRow": or null, "chosen": getSelectedSimulations()'s names}</li>
 * </ul>
 * usage: MonteCarloReportOptionsProbe REPOSITORY COMPONENTS
 */
public final class MonteCarloReportOptionsProbe {

	static final String DESIGN = "A simple model rocket.ork";
	static final int SEED = 20_261_228;

	/** How often the timer looks for the setup dialog, and after how many looks the probe gives up. */
	static final int LOOK_MILLIS = 50;
	static final int LOOKS = 1200;

	private JPanel panel;
	private JTable table;
	private JButton configure;
	private List<Simulation> simulations;

	private MonteCarloReportOptionsProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			OptimizerEnvironment.bootstrap(new File(args[1]));
			Exception[] thrown = new Exception[1];
			SwingUtilities.invokeAndWait(() -> {
				try {
					GUIUtil.setUITheme(UITheme.Themes.LIGHT);
					new MonteCarloReportOptionsProbe().run(new File(args[0], "data/examples/" + DESIGN));
				} catch (Exception e) {
					thrown[0] = e;
				}
			});
			if (thrown[0] != null) {
				throw thrown[0];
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

	static void line(String kind, Map<String, Object> value) {
		OptimizerEnvironment.line(kind, CanonicalJson.write(value));
	}

	// ------------------------------------------------------------------------------------ the design

	static MonteCarloSettings settings(int runs) {
		return MonteCarloSettings.builder().runCount(runs).seed(SEED).threadCount(1).build();
	}

	/** A result of @p settings made by hand: the nominal run and two others, without a landing point. */
	static MonteCarloResult result(MonteCarloSettings settings) {
		List<MonteCarloRunResult> runs = List.of(new MonteCarloRunResult(null, List.of(), 101.0, 21.0, null),
				new MonteCarloRunResult(null, List.of(), 99.0, 19.0, null));
		return new MonteCarloResult(settings, new MonteCarloRunResult(null, List.of(), 100.0, 20.0, null), runs, 0);
	}

	static Integer runsOf(MonteCarloSettings settings) {
		return settings == null ? null : settings.getRunCount();
	}

	private void run(File file) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(file);
		simulations = document.getSimulations();
		if (simulations.size() != 5) {
			throw new IllegalStateException(simulations.size() + " simulations");
		}
		for (Simulation simulation : simulations) {
			if (simulation.getLandingDispersionSettings() != null) {
				throw new IllegalStateException(simulation.getName() + " is configured already");
			}
		}
		simulations.get(0).setLandingDispersionSettings(settings(40));
		LandingDispersionAnalysisCache.put(simulations.get(0), result(settings(40)));
		simulations.get(1).setLandingDispersionSettings(settings(1500));
		LandingDispersionAnalysisCache.put(simulations.get(1), result(settings(1000)));
		simulations.get(2).setLandingDispersionSettings(settings(25));
		design(file, document);

		JFrame owner = new JFrame();
		panel = MonteCarloReportOptionsAccess.make(owner, document);
		table = only(panel, JTable.class);
		configure = only(panel, JButton.class);
		// As showDialog() does before the JOptionPane.
		MonteCarloReportOptionsAccess.refreshStatuses(panel);
		panel();
		state("open", null, null);
		steps();
	}

	private void design(File file, OpenRocketDocument document) {
		List<Object> list = new ArrayList<>();
		for (Simulation simulation : simulations) {
			MonteCarloResult cached = LandingDispersionAnalysisCache.get(simulation);
			Map<String, Object> entry = CanonicalJson.object();
			entry.put("name", simulation.getName());
			entry.put("runs", runsOf(simulation.getLandingDispersionSettings()));
			entry.put("cachedRuns", cached == null ? null : runsOf(cached.getSettings()));
			list.add(entry);
		}
		Map<String, Object> design = CanonicalJson.object();
		design.put("file", file.getName());
		design.put("rocket", document.getRocket().getName());
		design.put("simulations", list);
		line("DESIGN", design);
	}

	// ------------------------------------------------------------------------------------ the panel

	/** The components of the class @p type below @p root, depth first. */
	static <T> void collect(Container root, Class<T> type, List<T> found) {
		for (Component child : root.getComponents()) {
			if (type.isInstance(child)) {
				found.add(type.cast(child));
			} else if (child instanceof Container container) {
				collect(container, type, found);
			}
		}
	}

	/** The one component of the class @p type below @p root, a scroll bar's own buttons left out. */
	static <T> T only(Container root, Class<T> type) {
		List<T> found = new ArrayList<>();
		collect(root, type, found);
		found.removeIf(component -> ((Component) component).getParent() instanceof javax.swing.JScrollBar);
		if (found.size() != 1) {
			throw new IllegalStateException(found.size() + " " + type.getSimpleName() + " in the panel");
		}
		return found.get(0);
	}

	private void panel() {
		List<Object> columns = new ArrayList<>();
		for (int c = 0; c < table.getColumnCount(); c++) {
			TableColumn column = table.getColumnModel().getColumn(c);
			Map<String, Object> entry = CanonicalJson.object();
			entry.put("name", table.getColumnName(c));
			entry.put("preferredWidth", column.getPreferredWidth());
			entry.put("maxWidth", column.getMaxWidth() == Integer.MAX_VALUE ? null : column.getMaxWidth());
			entry.put("class", table.getColumnClass(c).getName());
			columns.add(entry);
		}
		Map<String, Object> record = CanonicalJson.object();
		record.put("preferredSize", List.of(panel.getPreferredSize().width, panel.getPreferredSize().height));
		record.put("columns", columns);
		record.put("configure", configure.getText());
		line("PANEL", record);
	}

	private void state(String action, Integer row, Map<String, Object> setup) {
		List<Object> rows = new ArrayList<>();
		for (int r = 0; r < table.getRowCount(); r++) {
			List<Object> cells = new ArrayList<>();
			for (int c = 0; c < table.getColumnCount(); c++) {
				Object value = table.getValueAt(r, c);
				Map<String, Object> cell = CanonicalJson.object();
				cell.put("value", value);
				cell.put("class", value == null ? null : value.getClass().getName());
				cells.add(cell);
			}
			rows.add(cells);
		}
		List<Object> chosen = new ArrayList<>();
		for (Simulation simulation : MonteCarloReportOptionsAccess.selectedSimulations(panel)) {
			chosen.add(simulation.getName());
		}
		Map<String, Object> record = CanonicalJson.object();
		record.put("action", action);
		record.put("row", row);
		record.put("setup", setup);
		record.put("rows", rows);
		record.put("configureEnabled", configure.isEnabled());
		record.put("selectedRow", table.getSelectedRow() < 0 ? null : table.getSelectedRow());
		record.put("chosen", chosen);
		line("STATE", record);
	}

	// ------------------------------------------------------------------------------------ the steps

	private void steps() {
		untick(0);
		tick(0);
		select(1);
		// A tick of an unconfigured simulation opens the setup dialog, here closed without settings...
		tickWithSetup(3, null);
		// ... and here after it gave some.
		tickWithSetup(3, 60);
		// Unticked by the user, then configured anew: it stays unticked.
		untick(3);
		select(3);
		configure(3, 90);
		// The settings of a ticked one gone.
		simulations.get(2).setLandingDispersionSettings(null);
		MonteCarloReportOptionsAccess.refreshStatuses(panel);
		state("refresh", 2, null);
	}

	private void untick(int row) {
		table.setValueAt(Boolean.FALSE, row, 0);
		state("untick", row, null);
	}

	private void tick(int row) {
		table.setValueAt(Boolean.TRUE, row, 0);
		state("tick", row, null);
	}

	private void select(int row) {
		table.setRowSelectionInterval(row, row);
		state("select", row, null);
	}

	private void tickWithSetup(int row, Integer runs) {
		state("tick", row, whileSetUp(row, runs, () -> table.setValueAt(Boolean.TRUE, row, 0)));
	}

	private void configure(int row, Integer runs) {
		state("configure", row, whileSetUp(row, runs, configure::doClick));
	}

	/**
	 * Runs @p action, which opens the setup dialog of the simulation of @p row and returns once it is closed: a timer
	 * gives the simulation settings of @p runs runs (none when null) and disposes the dialog. Returns the record's
	 * "setup".
	 */
	private Map<String, Object> whileSetUp(int row, Integer runs, Runnable action) {
		List<String> opened = new ArrayList<>();
		int[] looks = new int[1];
		Timer timer = new Timer(LOOK_MILLIS, null);
		timer.addActionListener(event -> {
			looks[0]++;
			for (Window window : Window.getWindows()) {
				if (window.isShowing() && window instanceof LandingDispersionDialog) {
					Simulation simulation = (Simulation) SwingFacts.field(window, "simulation");
					opened.add(simulation.getName());
					if (runs != null) {
						simulation.setLandingDispersionSettings(settings(runs));
					}
					window.dispose();
				} else if (looks[0] > LOOKS) {
					// Something else is open: the probe must end.
					window.dispose();
				}
			}
		});
		timer.start();
		try {
			action.run();
		} finally {
			timer.stop();
		}
		if (opened.size() != 1 || !opened.get(0).equals(simulations.get(row).getName())) {
			throw new IllegalStateException("the setup dialogs opened for row " + row + ": " + opened);
		}
		Map<String, Object> setup = CanonicalJson.object();
		setup.put("simulation", opened.get(0));
		setup.put("runs", runsOf(simulations.get(row).getLandingDispersionSettings()));
		return setup;
	}
}
