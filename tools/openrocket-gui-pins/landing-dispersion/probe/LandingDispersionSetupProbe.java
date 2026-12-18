package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.swing.gui.simulation.LandingDispersionDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Component;
import java.awt.Window;
import java.io.File;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JList;
import javax.swing.JTable;
import javax.swing.ListCellRenderer;
import javax.swing.SwingUtilities;
import javax.swing.table.TableCellEditor;
import javax.swing.text.JTextComponent;

/**
 * OpenRocket's Monte Carlo setup dialog (swing gui/simulation/LandingDispersionDialog.java) for QtRocket's gui-pins
 * family landing-dispersion (Milestone 7, run 4, part N5): what the dialog shows over the first simulation of each
 * example design, for the exit MonteCarloExitGolden to compare QtRocket's setup dialog with.
 * <p>
 * Each example of data/examples is loaded and settled as QtRocket's goldens load it (the family optimizer's
 * OptimizerEnvironment, compiled with this probe), and the dialog is made over its first simulation as the Simulations
 * tab's Monte Carlo button makes it (new LandingDispersionDialog(window, simulation): a JDialog, which a headless AWT
 * refuses, made but never shown, its owner a JFrame never shown). No example holds Monte Carlo settings and the
 * analysis cache (LandingDispersionAnalysisCache, process-wide) holds nothing, so the dialog shows its defaults: 500
 * runs, a random seed (ThreadLocalRandom: the generator replaces the seed field's text) and the default spreads. Then:
 * <ol>
 * <li>its walk (SwingFacts' format, the keys asked for while it was made: RecordingTranslator), the setup card only
 * (CardLayout hides the progress card, whose widgets a walk leaves out);</li>
 * <li>the parameter table's rows as its renderers show them (the five cells, whether each is bold), each row's help
 * text as the "Selected parameter" box shows it while the row is selected, and the distributions its editor offers
 * (DistributionCellEditor's DistributionComboBox: each item as its renderer shows it, enabled or not, with its
 * tooltip), the editor's selected item, and which cells are editable.</li>
 * </ol>
 * Everything runs on the event dispatch thread; the dialog is disposed after each design.
 * <p>
 * Output: one record per line, its kind, a tab and a JSON object (CanonicalJson's, but for the walk's entries).
 * <ul>
 * <li>DESIGN {"file", "simulation": the first simulation's name, "simulations": their count, "title", "modality"}, then
 * WALK (the entries up to ENDWALK {"entries": count}), then ROW per row, END {"file"}</li>
 * <li>E {an entry of a walk; "parent" indexes the entries of that walk}</li>
 * <li>ROW {"cells": [the five texts], "bold": [five booleans], "editable": [five booleans], "help", "editor": the
 * editor's selected item as rendered, "distributions": [{"text", "enabled", "tip"}]}</li>
 * </ul>
 * usage: LandingDispersionSetupProbe REPOSITORY COMPONENTS
 */
public final class LandingDispersionSetupProbe {

	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	private LandingDispersionSetupProbe() {
	}

	public static void main(String[] args) throws Exception {
		int status = 0;
		try {
			OptimizerEnvironment.utf8Output();
			File repo = new File(args[0]);
			OptimizerEnvironment.bootstrap(new File(args[1]));
			onEdt(() -> {
				GUIUtil.setUITheme(UITheme.Themes.LIGHT);
				owner = new JFrame();
			});
			for (File file : OptimizerEnvironment.examples(repo)) {
				onEdt(() -> dialog(file));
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

	static void dialog(File file) throws Exception {
		OpenRocketDocument document = OptimizerEnvironment.loadSettled(file);
		if (document.getSimulations().isEmpty()) {
			throw new IllegalStateException(file.getName() + " has no simulation");
		}
		Simulation simulation = document.getSimulations().get(0);
		if (simulation.getLandingDispersionSettings() != null) {
			throw new IllegalStateException(file.getName() + " holds Monte Carlo settings: the walk expects none");
		}
		int mark = RecordingTranslator.INSTANCE.mark();
		LandingDispersionDialog dialog = new LandingDispersionDialog(owner, simulation);
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
		Map<String, Object> design = CanonicalJson.object();
		design.put("file", file.getName());
		design.put("simulation", simulation.getName());
		design.put("simulations", document.getSimulations().size());
		design.put("title", dialog.getTitle());
		design.put("modality", dialog.getModalityType().name());
		OptimizerEnvironment.line("DESIGN", CanonicalJson.write(design));
		walk(dialog);
		rows(dialog);
		Map<String, Object> end = CanonicalJson.object();
		end.put("file", file.getName());
		OptimizerEnvironment.line("END", CanonicalJson.write(end));
		dialog.dispose();
	}

	static void walk(LandingDispersionDialog dialog) {
		OptimizerEnvironment.line("WALK", "{}");
		int[] count = new int[1];
		SwingFacts.Walk walk = new SwingFacts.Walk(entry -> {
			OptimizerEnvironment.line("E", entry);
			return count[0]++;
		}, new SwingFacts.Options());
		walk.children(dialog.getContentPane(), -1);
		Map<String, Object> end = CanonicalJson.object();
		end.put("entries", count[0]);
		OptimizerEnvironment.line("ENDWALK", CanonicalJson.write(end));
	}

	/** The text of @p c, a renderer's component (a JLabel). */
	static String text(Component c) {
		return ((JLabel) c).getText();
	}

	@SuppressWarnings({ "unchecked", "rawtypes" })
	static void rows(LandingDispersionDialog dialog) {
		JTable table = (JTable) SwingFacts.field(dialog, "parameterTable");
		JTextComponent description = (JTextComponent) SwingFacts.field(dialog, "parameterDescription");
		if (table.getSelectedRow() != 0) {
			throw new IllegalStateException("the parameter table's first row is not selected");
		}
		for (int r = 0; r < table.getRowCount(); r++) {
			table.setRowSelectionInterval(r, r);
			List<Object> cells = new ArrayList<>();
			List<Object> bold = new ArrayList<>();
			List<Object> editable = new ArrayList<>();
			for (int c = 0; c < table.getColumnCount(); c++) {
				Object value = table.getValueAt(r, c);
				Component rendered = table.getCellRenderer(r, c).getTableCellRendererComponent(table, value, false,
						false, r, c);
				cells.add(text(rendered));
				bold.add(rendered.getFont().isBold());
				editable.add(table.isCellEditable(r, c));
			}
			Map<String, Object> row = CanonicalJson.object();
			row.put("cells", cells);
			row.put("bold", bold);
			row.put("editable", editable);
			row.put("help", description.getText());

			// The distributions the row's editor offers, as its renderer shows them.
			TableCellEditor editor = table.getCellEditor(r, 2);
			JComboBox<?> combo = (JComboBox<?>) editor.getTableCellEditorComponent(table, table.getValueAt(r, 2),
					true, r, 2);
			ListCellRenderer renderer = combo.getRenderer();
			JList<Object> list = new JList<>();
			List<Object> distributions = new ArrayList<>();
			for (int i = 0; i < combo.getItemCount(); i++) {
				Component item = renderer.getListCellRendererComponent(list, combo.getItemAt(i), i, false, false);
				Map<String, Object> d = CanonicalJson.object();
				d.put("text", text(item));
				d.put("enabled", item.isEnabled());
				d.put("tip", ((JLabel) item).getToolTipText());
				distributions.add(d);
			}
			Component selected = renderer.getListCellRendererComponent(list, combo.getSelectedItem(),
					combo.getSelectedIndex(), false, false);
			row.put("editor", text(selected));
			row.put("distributions", distributions);
			editor.cancelCellEditing();
			OptimizerEnvironment.line("ROW", CanonicalJson.write(row));
		}
		table.setRowSelectionInterval(0, 0);
	}
}
