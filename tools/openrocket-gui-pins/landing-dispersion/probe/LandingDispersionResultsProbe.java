package probe;

import info.openrocket.core.document.OpenRocketDocument;
import info.openrocket.core.document.Simulation;
import info.openrocket.core.file.GeneralRocketLoader;
import info.openrocket.core.models.wind.MultiLevelPinkNoiseWindModel;
import info.openrocket.core.simulation.SimulationOptions;
import info.openrocket.core.simulation.montecarlo.MonteCarloDistribution;
import info.openrocket.core.simulation.montecarlo.MonteCarloParameter;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.simulation.montecarlo.MonteCarloSimulationRunner;
import info.openrocket.swing.gui.simulation.LandingDispersionResultsDialog;
import info.openrocket.swing.gui.theme.UITheme;
import info.openrocket.swing.gui.util.GUIUtil;

import java.awt.Component;
import java.awt.Container;
import java.awt.Window;
import java.io.File;
import java.io.StringWriter;
import java.io.Writer;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Collection;
import java.util.List;
import java.util.Map;
import java.util.function.IntFunction;
import javax.swing.JComboBox;
import javax.swing.JFrame;
import javax.swing.JLabel;
import javax.swing.JTabbedPane;
import javax.swing.JTable;
import javax.swing.SwingUtilities;
import javax.swing.table.TableModel;
import javax.swing.text.JTextComponent;

import org.jfree.chart.JFreeChart;
import org.jfree.chart.LegendItem;
import org.jfree.chart.LegendItemCollection;
import org.jfree.chart.plot.CategoryPlot;
import org.jfree.chart.plot.IntervalMarker;
import org.jfree.chart.plot.Marker;
import org.jfree.chart.plot.ValueMarker;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.xy.XYItemRenderer;
import org.jfree.chart.title.TextTitle;
import org.jfree.chart.title.Title;
import org.jfree.chart.ui.Layer;
import org.jfree.data.statistics.BoxAndWhiskerCategoryDataset;
import org.jfree.data.xy.IntervalXYDataset;
import org.jfree.data.xy.XYSeriesCollection;

/**
 * OpenRocket's Monte Carlo results dialog (swing gui/simulation/LandingDispersionResultsDialog.java, with its metrics
 * panel MonteCarloMetricsPanel.java) for QtRocket's gui-pins family landing-dispersion (Milestone 7, run 4, part N5):
 * what the dialog shows of OpenRocket's own results, for the exit MonteCarloExitGolden to compare QtRocket's dialog
 * with, built from the same results (tests/core/goldens/GoldenMonteCarlo.h's GoldenMonteCarloCase::result()).
 * <p>
 * The results are those of tools/openrocket-analysis' family monte-carlo (MonteCarloGoldens, compiled with this
 * probe): each of its cases (MonteCarloGoldens.cases(), by reflection: the same example, simulation, run count, seed
 * and uncertainties) is run again as MonteCarloGoldens.run() runs it (the UUIDs seeded with the case's name, the
 * example loaded and settled by AnalysisEnvironment.settle(), the time step MonteCarloGoldens.STABLE_TIME_STEP and the
 * standard deviation of every wind model 0, the settings with one thread, MonteCarloSimulationRunner.run()); the
 * generator checks that its CSV export is the golden's, byte for byte (the same samples and results). The dialog shows
 * that result with an elapsed time of 0 (new MonteCarloResult(settings, nominal, runs, 0), as the JUnit tests build
 * theirs), so that its runtime label reads "Analysis runtime: 0.0 s", as QtRocket's of GoldenMonteCarloCase::result().
 * <p>
 * The dialog is made as the setup dialog makes it (new LandingDispersionResultsDialog(window, simulation name, result):
 * a JDialog, made but never shown, its owner a JFrame never shown), on the event dispatch thread, then:
 * <ol>
 * <li>its walk (SwingFacts' format) of both tabs' pages;</li>
 * <li>for each landing body of the body combo box, selected in it: the summary text, the landing chart's texts and
 * series (each series' name, its number of points and whether the legend lists it) and the run table's rows as the
 * table's renderers show them (the rows in the model's order, no sort), with the columns' names and tooltips;</li>
 * <li>for each flight branch of the metrics panel's branch combo box, selected in it: the metrics table's rows as its
 * renderers show them, with the columns' names and tooltips, and for each row, selected in the table, its histogram
 * (title, subtitle, axis labels, the bins' starts, ends and counts, the 5 % to 95 % interval, the nominal and mean
 * markers, the legend's labels) and its box plot (the plot type combo box's second item: title, subtitle, axis labels,
 * the box's mean, median, quartiles and regular extremes, the markers and the legend's labels).</li>
 * </ol>
 * Output: one record per line, its kind, a tab and a JSON object (CanonicalJson's, but for the walk's entries; every
 * double as Java's Double.toString() writes it, a NaN as "NaN").
 * <ul>
 * <li>CASE {"case", "example", "simulation", "runCount", "seed", "csv"}, then RESULTS {"title", "modality",
 * "elapsedMillis"}, WALK (the entries up to ENDWALK {"entries": count}), BODY per body, BRANCH per branch, END
 * {"case"}</li>
 * <li>E {an entry of a walk; "parent" indexes the entries of that walk}</li>
 * <li>BODY {"index", "name", "summary", "chart": {"title", "subtitle", "east", "north", "series": [{"name", "points",
 * "legend"}]}, "columns", "columnTips", "rows": [[the cells]]}</li>
 * <li>BRANCH {"index", "name", "columns", "columnTips", "rows": [[the cells]], "charts": [{"histogram": {...}, "box":
 * {...}} per row]}</li>
 * </ul>
 * usage: LandingDispersionResultsProbe REPOSITORY COMPONENTS
 */
public final class LandingDispersionResultsProbe {

	/** The dialogs' owner: a window that is never shown. */
	static JFrame owner;

	private LandingDispersionResultsProbe() {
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
			for (Object c : cases()) {
				MonteCarloResult result = run(repo, c);
				String simulationName = simulationNames.get(simulationNames.size() - 1);
				onEdt(() -> dialog(c, simulationName, result));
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

	// ------------------------------------------------------------------------------------ the cases

	/** The names of the cases' simulations, in the order they were run. */
	static final List<String> simulationNames = new ArrayList<>();

	/** MonteCarloGoldens.cases(), by reflection (a package-private method of the package analysis). */
	static List<?> cases() throws Exception {
		Method cases = Class.forName("analysis.MonteCarloGoldens").getDeclaredMethod("cases");
		cases.setAccessible(true);
		return (List<?>) cases.invoke(null);
	}

	/** The component @p name of the record @p c (a case or an uncertainty of MonteCarloGoldens). */
	static Object component(Object c, String name) throws Exception {
		Method accessor = c.getClass().getDeclaredMethod(name);
		accessor.setAccessible(true);
		return accessor.invoke(c);
	}

	/** MonteCarloGoldens.STABLE_TIME_STEP. */
	static double stableTimeStep() throws Exception {
		Field field = Class.forName("analysis.MonteCarloGoldens").getDeclaredField("STABLE_TIME_STEP");
		field.setAccessible(true);
		return field.getDouble(null);
	}

	/** The case @p c run as MonteCarloGoldens.run() runs it; its result with an elapsed time of 0. */
	static MonteCarloResult run(File repo, Object c) throws Exception {
		String name = (String) component(c, "name");
		String example = (String) component(c, "example");
		int index = (Integer) component(c, "simulation");
		int runCount = (Integer) component(c, "runCount");
		int seed = (Integer) component(c, "seed");
		DeterministicUuids.reseed(name);
		OpenRocketDocument document = new GeneralRocketLoader(new File(repo, "data/examples/" + example)).load();
		analysis.AnalysisEnvironment.settle(document.getRocket());
		Simulation simulation = document.getSimulations().get(index);
		SimulationOptions options = simulation.getOptions();
		options.setTimeStep(stableTimeStep());
		options.getAverageWindModel().setStandardDeviation(0);
		for (MultiLevelPinkNoiseWindModel.LevelWindModel level : options.getMultiLevelWindModel().getLevels()) {
			level.setStandardDeviation(0);
		}
		MonteCarloSettings.Builder builder = MonteCarloSettings.builder().runCount(runCount).seed(seed)
				.threadCount(1);
		for (Object u : (List<?>) component(c, "uncertainties")) {
			builder.uncertainty((MonteCarloParameter) component(u, "parameter"),
					(MonteCarloDistribution) component(u, "distribution"), (Double) component(u, "spread"));
		}
		MonteCarloResult result = new MonteCarloSimulationRunner().run(simulation, builder.build());
		simulationNames.add(simulation.getName());

		Map<String, Object> record = CanonicalJson.object();
		record.put("case", name);
		record.put("example", example);
		record.put("simulation", simulation.getName());
		record.put("runCount", runCount);
		record.put("seed", seed);
		record.put("csv", csv(result));
		OptimizerEnvironment.line("CASE", CanonicalJson.write(record));
		return new MonteCarloResult(result.getSettings(), result.getNominalResult(), result.getRunResults(), 0);
	}

	/** The CSV export of @p result (the package-private LandingDispersionCsvExporter.write(), by reflection). */
	static String csv(MonteCarloResult result) throws Exception {
		Class<?> exporter = Class.forName("info.openrocket.swing.gui.simulation.LandingDispersionCsvExporter");
		Method write = exporter.getDeclaredMethod("write", Writer.class, MonteCarloResult.class);
		write.setAccessible(true);
		StringWriter csv = new StringWriter();
		write.invoke(null, csv, result);
		return csv.toString();
	}

	// ------------------------------------------------------------------------------------ the dialog

	static void dialog(Object c, String simulationName, MonteCarloResult result) throws Exception {
		int mark = RecordingTranslator.INSTANCE.mark();
		LandingDispersionResultsDialog dialog = new LandingDispersionResultsDialog(owner, simulationName, result);
		SwingFacts.window = RecordingTranslator.INSTANCE.since(mark);
		SwingFacts.asked = RecordingTranslator.INSTANCE.since(0);
		Map<String, Object> results = CanonicalJson.object();
		results.put("title", dialog.getTitle());
		results.put("modality", dialog.getModalityType().name());
		results.put("elapsedMillis", result.getElapsedMillis());
		OptimizerEnvironment.line("RESULTS", CanonicalJson.write(results));
		walk(dialog);
		bodies(dialog);
		branches(dialog);
		Map<String, Object> end = CanonicalJson.object();
		end.put("case", component(c, "name"));
		OptimizerEnvironment.line("END", CanonicalJson.write(end));
		dialog.dispose();
	}

	static void walk(LandingDispersionResultsDialog dialog) {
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

	/** A double as Java's Double.toString() writes it ("NaN" for a NaN). */
	static Object number(double value) {
		return Double.isNaN(value) || Double.isInfinite(value) ? Double.toString(value)
				: new CanonicalJson.Num(Double.toString(value));
	}

	/** A number of a dataset or a marker (null for none). */
	static Object number(Number value) {
		return value == null ? null : number(value.doubleValue());
	}

	/** The table below @p container whose model is @p model, or null. */
	static JTable tableOf(Container container, TableModel model) {
		for (Component child : container.getComponents()) {
			if (child instanceof JTable table && table.getModel() == model) {
				return table;
			}
			if (child instanceof Container inner) {
				JTable found = tableOf(inner, model);
				if (found != null) {
					return found;
				}
			}
		}
		return null;
	}

	/** The columns of @p table: their names, and the tooltips of their headers (HeaderToolTipTable's provider). */
	@SuppressWarnings("unchecked")
	static void columns(JTable table, Map<String, Object> record) {
		IntFunction<String> tips = (IntFunction<String>) SwingFacts.field(table, "headerToolTipProvider");
		List<Object> names = new ArrayList<>();
		List<Object> tooltips = new ArrayList<>();
		for (int column = 0; column < table.getColumnCount(); column++) {
			names.add(table.getColumnName(column));
			tooltips.add(tips.apply(table.convertColumnIndexToModel(column)));
		}
		record.put("columns", names);
		record.put("columnTips", tooltips);
	}

	/** The rows of @p table as its renderers show them. */
	static List<Object> rows(JTable table) {
		List<Object> rows = new ArrayList<>();
		for (int r = 0; r < table.getRowCount(); r++) {
			List<Object> cells = new ArrayList<>();
			for (int column = 0; column < table.getColumnCount(); column++) {
				Object value = table.getValueAt(r, column);
				Component rendered = table.getCellRenderer(r, column).getTableCellRendererComponent(table, value,
						false, false, r, column);
				cells.add(((JLabel) rendered).getText());
			}
			rows.add(cells);
		}
		return rows;
	}

	/** The texts of the subtitles of @p chart that are text titles (the legend is no TextTitle). */
	static List<Object> subtitles(JFreeChart chart) {
		List<Object> texts = new ArrayList<>();
		for (Object subtitle : chart.getSubtitles()) {
			if (subtitle instanceof TextTitle text) {
				texts.add(text.getText());
			}
		}
		return texts;
	}

	/** The labels of @p items. */
	static List<Object> labels(LegendItemCollection items) {
		List<Object> labels = new ArrayList<>();
		if (items != null) {
			for (int i = 0; i < items.getItemCount(); i++) {
				LegendItem item = items.get(i);
				labels.add(item.getLabel());
			}
		}
		return labels;
	}

	static void bodies(LandingDispersionResultsDialog dialog) throws Exception {
		JComboBox<?> combo = (JComboBox<?>) SwingFacts.field(dialog, "bodyCombo");
		TableModel model = (TableModel) SwingFacts.field(dialog, "runTableModel");
		JTable table = tableOf(dialog.getContentPane(), model);
		if (table == null) {
			throw new IllegalStateException("no run table");
		}
		JTextComponent summary = (JTextComponent) SwingFacts.field(dialog, "summaryArea");
		JFreeChart chart = (JFreeChart) SwingFacts.field(dialog, "chart");
		for (int index = 0; index < combo.getItemCount(); index++) {
			combo.setSelectedIndex(index);
			Map<String, Object> record = CanonicalJson.object();
			record.put("index", index);
			record.put("name", String.valueOf(combo.getSelectedItem()));
			record.put("summary", summary.getText());
			XYPlot plot = chart.getXYPlot();
			Map<String, Object> landing = CanonicalJson.object();
			landing.put("title", chart.getTitle().getText());
			landing.put("subtitles", subtitles(chart));
			landing.put("east", plot.getDomainAxis().getLabel());
			landing.put("north", plot.getRangeAxis().getLabel());
			XYSeriesCollection dataset = (XYSeriesCollection) plot.getDataset();
			XYItemRenderer renderer = plot.getRenderer();
			List<Object> series = new ArrayList<>();
			for (int s = 0; s < dataset.getSeriesCount(); s++) {
				Map<String, Object> one = CanonicalJson.object();
				one.put("name", String.valueOf(dataset.getSeriesKey(s)));
				one.put("points", dataset.getItemCount(s));
				one.put("legend", renderer.isSeriesVisibleInLegend(s));
				series.add(one);
			}
			landing.put("series", series);
			landing.put("legend", labels(plot.getLegendItems()));
			record.put("chart", landing);
			columns(table, record);
			record.put("rows", rows(table));
			OptimizerEnvironment.line("BODY", CanonicalJson.write(record));
		}
		if (combo.getItemCount() > 0) {
			combo.setSelectedIndex(0);
		}
	}

	/** The markers of @p markers: an interval's start and end, a value marker's value, each with its label. */
	static List<Object> markers(Collection<?> markers) {
		List<Object> list = new ArrayList<>();
		if (markers != null) {
			for (Object marker : markers) {
				Map<String, Object> one = CanonicalJson.object();
				if (marker instanceof IntervalMarker interval) {
					one.put("kind", "interval");
					one.put("start", number(interval.getStartValue()));
					one.put("end", number(interval.getEndValue()));
					one.put("alpha", number(((Marker) interval).getAlpha()));
				} else if (marker instanceof ValueMarker value) {
					one.put("kind", "value");
					one.put("value", number(value.getValue()));
				}
				list.add(one);
			}
		}
		return list;
	}

	static Map<String, Object> histogram(JFreeChart chart) {
		Map<String, Object> record = CanonicalJson.object();
		record.put("title", chart.getTitle().getText());
		record.put("subtitles", subtitles(chart));
		if (!(chart.getPlot() instanceof XYPlot plot)) {
			throw new IllegalStateException("the histogram is no XYPlot");
		}
		record.put("xLabel", plot.getDomainAxis().getLabel());
		record.put("yLabel", plot.getRangeAxis().getLabel());
		IntervalXYDataset dataset = (IntervalXYDataset) plot.getDataset();
		List<Object> bins = new ArrayList<>();
		for (int s = 0; s < dataset.getSeriesCount(); s++) {
			for (int i = 0; i < dataset.getItemCount(s); i++) {
				bins.add(List.of(number(dataset.getStartXValue(s, i)), number(dataset.getEndXValue(s, i)),
						number(dataset.getYValue(s, i))));
			}
		}
		record.put("bins", bins);
		record.put("markers", markers(plot.getDomainMarkers(Layer.FOREGROUND)));
		record.put("legend", labels(plot.getFixedLegendItems()));
		return record;
	}

	static Map<String, Object> box(JFreeChart chart) {
		Map<String, Object> record = CanonicalJson.object();
		record.put("title", chart.getTitle().getText());
		record.put("subtitles", subtitles(chart));
		if (!(chart.getPlot() instanceof CategoryPlot plot)) {
			throw new IllegalStateException("the box plot is no CategoryPlot");
		}
		record.put("categoryLabel", plot.getDomainAxis().getLabel());
		record.put("valueLabel", plot.getRangeAxis().getLabel());
		BoxAndWhiskerCategoryDataset dataset = (BoxAndWhiskerCategoryDataset) plot.getDataset();
		record.put("category", String.valueOf(dataset.getColumnKey(0)));
		record.put("series", String.valueOf(dataset.getRowKey(0)));
		record.put("mean", number(dataset.getMeanValue(0, 0)));
		record.put("median", number(dataset.getMedianValue(0, 0)));
		record.put("q1", number(dataset.getQ1Value(0, 0)));
		record.put("q3", number(dataset.getQ3Value(0, 0)));
		record.put("minRegular", number(dataset.getMinRegularValue(0, 0)));
		record.put("maxRegular", number(dataset.getMaxRegularValue(0, 0)));
		record.put("markers", markers(plot.getRangeMarkers(Layer.FOREGROUND)));
		record.put("legend", labels(plot.getFixedLegendItems()));
		return record;
	}

	static void branches(LandingDispersionResultsDialog dialog) throws Exception {
		Object panel = SwingFacts.field(dialog, "metricsPanel");
		JComboBox<?> combo = (JComboBox<?>) SwingFacts.field(panel, "branchCombo");
		JComboBox<?> plotType = (JComboBox<?>) SwingFacts.field(panel, "plotTypeCombo");
		JTable table = (JTable) SwingFacts.field(panel, "metricTable");
		for (int index = 0; index < combo.getItemCount(); index++) {
			combo.setSelectedIndex(index);
			Map<String, Object> record = CanonicalJson.object();
			record.put("index", index);
			record.put("name", String.valueOf(combo.getSelectedItem()));
			columns(table, record);
			record.put("rows", rows(table));
			List<Object> charts = new ArrayList<>();
			for (int r = 0; r < table.getRowCount(); r++) {
				table.setRowSelectionInterval(r, r);
				Map<String, Object> pair = CanonicalJson.object();
				plotType.setSelectedIndex(0);
				pair.put("histogram", histogram((JFreeChart) SwingFacts.field(panel, "chart")));
				plotType.setSelectedIndex(1);
				pair.put("box", box((JFreeChart) SwingFacts.field(panel, "chart")));
				plotType.setSelectedIndex(0);
				charts.add(pair);
			}
			record.put("charts", charts);
			OptimizerEnvironment.line("BRANCH", CanonicalJson.write(record));
		}
		if (combo.getItemCount() > 0) {
			combo.setSelectedIndex(0);
		}
		JTabbedPane tabs = (JTabbedPane) SwingFacts.field(dialog, "resultTabs");
		tabs.setSelectedIndex(0);
	}
}
