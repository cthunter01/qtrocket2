package probe;

import java.awt.Graphics2D;
import java.awt.geom.Rectangle2D;
import java.awt.image.BufferedImage;
import java.lang.reflect.Constructor;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.io.PrintStream;
import java.util.ArrayList;
import java.util.Collection;
import java.util.EnumMap;
import java.util.List;
import java.util.Map;

import javax.swing.JComboBox;
import javax.swing.JTable;

import org.jfree.chart.ChartFactory;
import org.jfree.chart.JFreeChart;
import org.jfree.chart.LegendItemCollection;
import org.jfree.chart.labels.CategoryToolTipGenerator;
import org.jfree.chart.labels.StandardXYToolTipGenerator;
import org.jfree.chart.labels.XYToolTipGenerator;
import org.jfree.chart.plot.CategoryPlot;
import org.jfree.chart.plot.IntervalMarker;
import org.jfree.chart.plot.Marker;
import org.jfree.chart.plot.PlotOrientation;
import org.jfree.chart.plot.ValueMarker;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.xy.XYLineAndShapeRenderer;
import org.jfree.chart.title.TextTitle;
import org.jfree.chart.title.Title;
import org.jfree.chart.ui.Layer;
import org.jfree.data.Range;
import org.jfree.data.category.CategoryDataset;
import org.jfree.data.xy.IntervalXYDataset;
import org.jfree.data.xy.XYSeries;
import org.jfree.data.xy.XYSeriesCollection;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.l10n.Translator;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.simulation.montecarlo.DispersionStatistics;
import info.openrocket.core.simulation.montecarlo.LandingBody;
import info.openrocket.core.simulation.montecarlo.LandingBodyFailure;
import info.openrocket.core.simulation.montecarlo.LandingPoint;
import info.openrocket.core.simulation.montecarlo.MonteCarloBranchResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloMetric;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloRunResult;
import info.openrocket.core.simulation.montecarlo.MonteCarloSample;
import info.openrocket.core.simulation.montecarlo.MonteCarloSettings;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.swing.gui.simulation.MonteCarloLabels;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 3, part M4: what OpenRocket's Monte Carlo charts show for one fixed result, without a flight
 * (Swing gui/simulation/MonteCarloMetricsPanel and LandingDispersionResultsDialog, their chart parts), for QtRocket's
 * core models plot/MonteCarloMetricPlotModel and plot/LandingDispersionPlotModel. Headless, on the core's
 * ServicesForTesting with SwingPreferences and the real English texts of messages.properties; package-private and
 * private members are reached through reflection. Prints, once with the metric default units and once with the
 * imperial ones (UnitGroup.setDefaultMetricUnits() and setDefaultImperialUnits()):
 * <ul>
 * <li>METRIC_LABEL: MonteCarloLabels.metricKey() and metric() of every metric, with the symbol of the metric's
 * default unit;</li>
 * <li>for a real MonteCarloMetricsPanel of the result (its flight branches, every row of its table, both plot types):
 * TABLE (the rows' metric column and valid-run column), then per chart the title, the subtitles, the axis labels,
 * the axes' ranges after the chart is drawn once (800 x 600), the markers (the 5 % to 95 % band, the nominal and the
 * mean), the fixed legend items, the tool tips of every histogram bin or of the box, and the export name (raw and
 * through safeFileName()); a row without statistics shows the placeholder chart (PLACEHOLDER);</li>
 * <li>for every landing body and for none: the landing chart's dataset as updateChart() builds it (the dispersed
 * landings in an auto-sorted XYSeries, the nominal landing, the mean, the launch pad and the three ellipses of
 * addEllipseSeries()), the renderer's legend flags (createRenderer()), the title (chartTitle()), the subtitle
 * (chartSubtitle()), the axis labels, the points (every point of the four point series, every twelfth of an ellipse)
 * with their StandardXYToolTipGenerator tool tips, fitAxisRanges() at four aspect ratios and the export name;</li>
 * <li>exportScale() of panel widths and safeFileName() of awkward names.</li>
 * </ul>
 * A double is printed as the hexadecimal of its raw bits. The probe uses no clock and no random numbers.
 */
public class MonteCarloChartsProbe {
	private static final PrintStream out = new PrintStream(System.out, true, StandardCharsets.UTF_8);
	private static final String SIMULATION = "Sim 1/Main <x>";
	private static final String BOOSTER = "Booster <B> & \"C\"";
	private static final double NAN = Double.NaN;

	public static void main(String[] args) throws Exception {
		bootstrap();
		labels();
		MonteCarloResult result = result();
		UnitGroup.setDefaultMetricUnits();
		pass("metric", result);
		UnitGroup.setDefaultImperialUnits();
		pass("imperial", result);
		UnitGroup.setDefaultMetricUnits();
		exportScales();
		safeFileNames();
	}

	static void bootstrap() {
		Module swingPrefs = new AbstractModule() {
			@Override
			protected void configure() {
				bind(ApplicationPreferences.class).to(SwingPreferences.class);
			}
		};
		Application.setInjector(Guice.createInjector(Modules.override(new ServicesForTesting()).with(swingPrefs),
				new PluginModule()));
	}

	static String h(double value) {
		return String.format("%016x", Double.doubleToRawLongBits(value));
	}

	static Translator trans() {
		return Application.getTranslator();
	}

	// ---------------------------------------------------------------------------------------- the result

	static MonteCarloSample sample(int runNumber, int seed) throws ReflectiveOperationException {
		Constructor<MonteCarloSample> constructor = MonteCarloSample.class.getDeclaredConstructor(int.class, int.class,
				Map.class);
		constructor.setAccessible(true);
		return constructor.newInstance(runNumber, seed, Map.of());
	}

	/** The metrics in declaration order; a NaN entry is left out of the map (a missing metric). */
	static Map<MonteCarloMetric, Double> metrics(double... values) {
		Map<MonteCarloMetric, Double> metrics = new EnumMap<>(MonteCarloMetric.class);
		MonteCarloMetric[] all = MonteCarloMetric.values();
		for (int i = 0; i < values.length; i++) {
			if (!Double.isNaN(values[i]) || i == 5) {
				metrics.put(all[i], values[i]);
			}
		}
		return metrics;
	}

	// The sustainer's metrics of runs 1 to 10: apogee, maximum velocity, Mach, acceleration, time to apogee,
	// flight time (a NaN kept as a value: run 6), landing velocity (missing).
	static final double[][] SUSTAINER = {
			{ 1012.25, 101.5, 0.3, 10.0, 9.0005, 60.5, NAN },
			{ 987.5, 98.25, 0.29, 10.0, 9.25, 61.25, NAN },
			{ 1050.75, 104.0, 0.315, 10.0, 9.5, 62.0, NAN },
			{ 1003.125, 99.0, 0.301, 10.0, 9.0015, Double.POSITIVE_INFINITY, NAN },
			{ 999.0, 97.5, 0.295, 10.0, 8.75, 60.0, NAN },
			{ 1021.5, 102.75, 0.305, 10.0, 9.125, NAN, NAN },
			{ 1110.6170107089363, 109.5, 0.33, 10.0, 9.375, 64.5, NAN },
			{ 872.5556303307596, 95.25, 0.28, 10.0, 9.0625, 59.75, NAN },
			{ 1005.5, 100.0, 0.3, 10.0, 9.1875, 63.0, NAN },
			{ 1011.0, 100.5, 0.31, 10.0, 9.3125, 62.5, NAN } };
	// The sustainer's landing points of runs 1 to 10.
	static final double[][] SUSTAINER_LANDINGS = { { 130.25, -25.5 }, { 1234.5678, -0.0004 }, { 98.0, -40.75 },
			{ 110.125, 12.5 }, { -15.5, -60.0 }, { 140.0, -35.25 }, { 125.75, -28.0 }, { 101.0, -45.5 },
			{ 118.5, -22.0 }, { 122.0, -31.5 } };

	static MonteCarloResult result() throws ReflectiveOperationException {
		MonteCarloSettings settings = MonteCarloSettings.builder().runCount(12).seed(-24680).build();
		Method nominalMethod = MonteCarloSample.class.getDeclaredMethod("nominal", int.class);
		nominalMethod.setAccessible(true);
		MonteCarloSample nominalSample = (MonteCarloSample) nominalMethod.invoke(null, 0);
		MonteCarloRunResult nominal = new MonteCarloRunResult(nominalSample,
				List.of(new LandingPoint("stage-a", 0, "Sustainer", 120.5, -30.25),
						new LandingPoint("stage-b", 1, BOOSTER, 5.0, 5.0),
						new LandingPoint("stage-d", 3, "Pod", 6.0, -2.0)),
				List.of(new LandingBodyFailure("stage-b", 1, BOOSTER, "Booster broke")),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer",
						metrics(1001.5, 140.0, 0.3, 9.0, NAN, 61.0, 4.5), null)),
				1001.5, 61.0, null);

		List<MonteCarloRunResult> runs = new ArrayList<>();
		for (int i = 0; i < 10; i++) {
			int run = i + 1;
			List<LandingPoint> points = new ArrayList<>();
			points.add(new LandingPoint("stage-a", 0, "Sustainer", SUSTAINER_LANDINGS[i][0],
					SUSTAINER_LANDINGS[i][1]));
			List<LandingBodyFailure> failures = new ArrayList<>();
			List<MonteCarloBranchResult> branches = new ArrayList<>();
			branches.add(new MonteCarloBranchResult("stage-a", 0, "Sustainer", metrics(SUSTAINER[i]), null));
			if (run == 1) {
				points.add(new LandingPoint("stage-b", 1, BOOSTER, -20.5, 15.25));
				branches.add(new MonteCarloBranchResult("stage-b", 1, BOOSTER,
						metrics(250.0, 33.5, NAN, NAN, NAN, NAN, NAN), null));
			} else if (run == 2) {
				points.add(new LandingPoint("stage-b", 1, BOOSTER, -22.0, 18.0));
				branches.add(new MonteCarloBranchResult("stage-b", 1, BOOSTER,
						metrics(240.5, NAN, NAN, NAN, NAN, NAN, NAN), null));
			} else if (run == 3) {
				points.add(new LandingPoint("stage-b", 1, BOOSTER, -19.75, 14.5));
				branches.add(new MonteCarloBranchResult("stage-b", 1, BOOSTER,
						metrics(260.25, NAN, NAN, NAN, NAN, NAN, NAN), null));
			} else if (run == 4) {
				failures.add(new LandingBodyFailure("stage-c", 2, "Side", "Lost"));
			} else if (run == 5) {
				points.add(new LandingPoint("stage-d", 3, "Pod", 7.5, -3.25));
			}
			runs.add(new MonteCarloRunResult(sample(run, 1000 + run), points, failures, branches,
					SUSTAINER[i][0], 60.0, null));
		}
		runs.add(new MonteCarloRunResult(sample(11, 1011),
				List.of(new LandingPoint("stage-a", 0, "Sustainer", 50.0, 50.0)), List.of(),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer",
						metrics(500.0, 50.0, NAN, NAN, NAN, NAN, NAN), null)),
				500.0, 20.0, "Motor failed"));
		runs.add(new MonteCarloRunResult(sample(12, 1012), List.of(),
				List.of(new LandingBodyFailure("stage-a", 0, "Sustainer", "Stage began to tumble under thrust.")),
				List.of(new MonteCarloBranchResult("stage-a", 0, "Sustainer",
						metrics(400.0, 60.0, NAN, NAN, NAN, NAN, NAN), "Stage began to tumble under thrust.")),
				400.0, 30.0, null));
		return new MonteCarloResult(settings, nominal, runs, 4321);
	}

	// -------------------------------------------------------------------------------------------- labels

	static void labels() {
		out.println("== LABELS");
		for (MonteCarloMetric metric : MonteCarloMetric.values()) {
			out.println("METRIC_LABEL " + metric.name() + " key=" + MonteCarloLabels.metricKey(metric) + " label="
					+ MonteCarloLabels.metric(metric));
		}
	}

	// ------------------------------------------------------------------------------------- one unit pass

	static void pass(String name, MonteCarloResult result) throws Exception {
		out.println("== PASS " + name);
		for (MonteCarloMetric metric : MonteCarloMetric.values()) {
			out.println("UNIT " + metric.name() + " " + metric.getUnitGroup().getDefaultUnit().getUnit());
		}
		metricsPanel(result);
		landing(result);
	}

	static Object field(Object object, String name) throws ReflectiveOperationException {
		Field field = object.getClass().getDeclaredField(name);
		field.setAccessible(true);
		return field.get(object);
	}

	static Object call(Object object, String name) throws ReflectiveOperationException {
		Method method = object.getClass().getDeclaredMethod(name);
		method.setAccessible(true);
		try {
			return method.invoke(object);
		} catch (InvocationTargetException exception) {
			throw new IllegalStateException(exception.getCause());
		}
	}

	static Object callStatic(String className, String name, Class<?>[] types, Object... arguments)
			throws ReflectiveOperationException {
		Method method = Class.forName(className).getDeclaredMethod(name, types);
		method.setAccessible(true);
		try {
			return method.invoke(null, arguments);
		} catch (InvocationTargetException exception) {
			throw new IllegalStateException(exception.getCause());
		}
	}

	static final String PANEL = "info.openrocket.swing.gui.simulation.MonteCarloMetricsPanel";
	static final String DIALOG = "info.openrocket.swing.gui.simulation.LandingDispersionResultsDialog";

	static String safeFileName(String name) throws ReflectiveOperationException {
		return (String) callStatic(DIALOG, "safeFileName", new Class<?>[] { String.class }, name);
	}

	static void render(JFreeChart chart) {
		BufferedImage image = new BufferedImage(800, 600, BufferedImage.TYPE_INT_ARGB);
		Graphics2D g = image.createGraphics();
		chart.draw(g, new Rectangle2D.Double(0, 0, 800, 600));
		g.dispose();
	}

	static String range(Range range) {
		return h(range.getLowerBound()) + "," + h(range.getUpperBound());
	}

	static void printTitles(JFreeChart chart) {
		out.println("TITLE " + chart.getTitle().getText());
		for (Object subtitle : chart.getSubtitles()) {
			if (subtitle instanceof TextTitle textTitle) {
				out.println("SUBTITLE " + textTitle.getText());
			}
		}
	}

	static void printMarkers(Collection<?> markers) {
		StringBuilder line = new StringBuilder("MARKERS");
		if (markers != null) {
			for (Object marker : markers) {
				if (marker instanceof IntervalMarker interval) {
					line.append(" band=").append(h(interval.getStartValue())).append(',')
							.append(h(interval.getEndValue()));
				} else if (marker instanceof ValueMarker value) {
					line.append(" value=").append(h(value.getValue()));
				}
			}
		}
		out.println(line);
	}

	static void printLegend(LegendItemCollection items) {
		StringBuilder line = new StringBuilder("LEGEND");
		for (int i = 0; i < items.getItemCount(); i++) {
			line.append(i == 0 ? " " : "|").append(items.get(i).getLabel());
		}
		out.println(line);
	}

	@SuppressWarnings("unchecked")
	static void metricsPanel(MonteCarloResult result) throws Exception {
		Constructor<?> constructor = Class.forName(PANEL).getDeclaredConstructor(String.class,
				MonteCarloResult.class);
		constructor.setAccessible(true);
		Object panel = constructor.newInstance(SIMULATION, result);
		JComboBox<Object> branches = (JComboBox<Object>) field(panel, "branchCombo");
		JComboBox<Object> plotTypes = (JComboBox<Object>) field(panel, "plotTypeCombo");
		JTable table = (JTable) field(panel, "metricTable");
		for (int b = 0; b < branches.getItemCount(); b++) {
			branches.setSelectedIndex(b);
			String branchName = branches.getItemAt(b).toString();
			StringBuilder rows = new StringBuilder("TABLE " + branchName + " rows=" + table.getRowCount());
			for (int r = 0; r < table.getRowCount(); r++) {
				rows.append(r == 0 ? " " : "|").append(table.getModel().getValueAt(r, 0)).append(" valid=")
						.append(table.getModel().getValueAt(r, 7));
			}
			out.println(rows);
			for (int r = 0; r < table.getRowCount(); r++) {
				table.setRowSelectionInterval(r, r);
				for (int t = 0; t < plotTypes.getItemCount(); t++) {
					plotTypes.setSelectedIndex(t);
					JFreeChart chart = (JFreeChart) call(panel, "getChart");
					String type = t == 0 ? "histogram" : "boxPlot";
					out.println("CHART " + branchName + "|" + table.getModel().getValueAt(r, 0) + "|" + type);
					render(chart);
					printChart(chart);
					String export = (String) call(panel, "getExportName");
					out.println("EXPORT " + export + "|" + safeFileName(export) + ".png");
				}
			}
		}
	}

	static void printChart(JFreeChart chart) {
		printTitles(chart);
		if (chart.getPlot() instanceof XYPlot plot) {
			out.println("AXES " + plot.getDomainAxis().getLabel() + "|" + plot.getRangeAxis().getLabel());
			IntervalXYDataset dataset = (IntervalXYDataset) plot.getDataset();
			if (dataset.getSeriesCount() == 0) {
				out.println("PLACEHOLDER");
				return;
			}
			out.println("RANGES " + range(plot.getDomainAxis().getRange()) + "|"
					+ range(plot.getRangeAxis().getRange()));
			printMarkers(plot.getDomainMarkers(Layer.FOREGROUND));
			printLegend(plot.getFixedLegendItems());
			XYToolTipGenerator tips = plot.getRenderer().getDefaultToolTipGenerator();
			for (int item = 0; item < dataset.getItemCount(0); item++) {
				out.println("BIN " + item + " " + h(dataset.getStartXValue(0, item)) + ","
						+ h(dataset.getEndXValue(0, item)) + " " + (int) dataset.getYValue(0, item) + " "
						+ tips.generateToolTip(dataset, 0, item));
			}
		} else if (chart.getPlot() instanceof CategoryPlot plot) {
			out.println("AXES " + plot.getDomainAxis().getLabel() + "|" + plot.getRangeAxis().getLabel());
			CategoryDataset dataset = plot.getDataset();
			out.println("CATEGORIES " + dataset.getColumnKeys() + " ROWS " + dataset.getRowKeys());
			out.println("RANGES " + range(plot.getRangeAxis().getRange()));
			printMarkers(plot.getRangeMarkers(Layer.FOREGROUND));
			printLegend(plot.getFixedLegendItems());
			CategoryToolTipGenerator tips = plot.getRenderer().getDefaultToolTipGenerator();
			out.println("BOX " + tips.generateToolTip(dataset, 0, 0));
		}
	}

	// ------------------------------------------------------------------------------------- landing chart

	static void landing(MonteCarloResult result) throws Exception {
		List<LandingBody> bodies = new ArrayList<>(result.getLandingBodies());
		bodies.add(null);
		for (LandingBody body : bodies) {
			landingBody(result, body);
		}
	}

	static void landingBody(MonteCarloResult result, LandingBody body) throws Exception {
		Translator trans = trans();
		Unit unit = UnitGroup.UNITS_DISTANCE.getDefaultUnit();
		List<LandingPoint> points = body == null ? List.of() : result.getLandingPoints(body.bodyId());
		LandingPoint nominal = body == null ? null
				: result.getNominalResult().getFailureMessage(body.bodyId()) == null
						? result.getNominalResult().getLandingPoint(body.bodyId()) : null;
		DispersionStatistics statistics = points.isEmpty() ? null : DispersionStatistics.from(points);

		// LandingDispersionResultsDialog.updateChart()
		XYSeriesCollection dataset = new XYSeriesCollection();
		XYSeries landings = new XYSeries(trans.get("LandingDispersionResultsDlg.series.landings"));
		for (LandingPoint point : points) {
			landings.add(unit.toUnit(point.east()), unit.toUnit(point.north()));
		}
		dataset.addSeries(landings);
		XYSeries nominalSeries = new XYSeries(trans.get("LandingDispersionResultsDlg.series.nominal"));
		if (nominal != null) {
			nominalSeries.add(unit.toUnit(nominal.east()), unit.toUnit(nominal.north()));
		}
		dataset.addSeries(nominalSeries);
		XYSeries meanSeries = new XYSeries(trans.get("LandingDispersionResultsDlg.series.mean"));
		if (statistics != null) {
			meanSeries.add(unit.toUnit(statistics.getMeanEast()), unit.toUnit(statistics.getMeanNorth()));
		}
		dataset.addSeries(meanSeries);
		XYSeries padSeries = new XYSeries(trans.get("LandingDispersionResultsDlg.series.pad"));
		padSeries.add(0, 0);
		dataset.addSeries(padSeries);
		Class<?>[] ellipseTypes = { XYSeriesCollection.class, String.class, DispersionStatistics.class, double.class,
				Unit.class };
		callStatic(DIALOG, "addEllipseSeries", ellipseTypes, dataset,
				trans.get("LandingDispersionResultsDlg.series.oneSigma"), statistics, 1.0, unit);
		callStatic(DIALOG, "addEllipseSeries", ellipseTypes, dataset,
				trans.get("LandingDispersionResultsDlg.series.twoSigma"), statistics, 2.0, unit);
		callStatic(DIALOG, "addEllipseSeries", ellipseTypes, dataset,
				trans.get("LandingDispersionResultsDlg.series.threeSigma"), statistics, 3.0, unit);
		XYLineAndShapeRenderer renderer = (XYLineAndShapeRenderer) callStatic(DIALOG, "createRenderer",
				new Class<?>[] { boolean.class, boolean.class }, nominal != null, statistics != null);

		out.println("BODY " + (body == null ? "none" : body.bodyId() + "|" + body.branchName()));
		out.println("TITLE " + callStatic(DIALOG, "chartTitle", new Class<?>[] { String.class }, SIMULATION));
		out.println("SUBTITLE " + callStatic(DIALOG, "chartSubtitle",
				new Class<?>[] { LandingBody.class, int.class, MonteCarloSettings.class }, body, points.size(),
				result.getSettings()));
		out.println("AXES " + String.format(trans.get("LandingDispersionResultsDlg.chart.east"), unit.getUnit()) + "|"
				+ String.format(trans.get("LandingDispersionResultsDlg.chart.north"), unit.getUnit()));
		StandardXYToolTipGenerator tips = new StandardXYToolTipGenerator();
		for (int s = 0; s < dataset.getSeriesCount(); s++) {
			out.println("SERIES " + s + " " + dataset.getSeriesKey(s) + " legend="
					+ renderer.isSeriesVisibleInLegend(s) + " count=" + dataset.getItemCount(s));
			for (int i = 0; i < dataset.getItemCount(s); i++) {
				if (s < 4 || i % 12 == 0) {
					out.println("POINT " + s + " " + i + " " + h(dataset.getXValue(s, i)) + ","
							+ h(dataset.getYValue(s, i)) + " " + tips.generateToolTip(dataset, s, i));
				}
			}
		}
		JFreeChart chart = ChartFactory.createXYLineChart("t", "x", "y", new XYSeriesCollection(),
				PlotOrientation.VERTICAL, true, true, false);
		XYPlot plot = chart.getXYPlot();
		for (double aspect : new double[] { 540.0 / 420.0, 1.0, 3.0, 0.25 }) {
			callStatic(DIALOG, "fitAxisRanges",
					new Class<?>[] { XYPlot.class, XYSeriesCollection.class, double.class, double.class }, plot,
					dataset, aspect, unit.toUnit(10));
			out.println("FIT " + h(aspect) + " " + range(plot.getDomainAxis().getRange()) + "|"
					+ range(plot.getRangeAxis().getRange()));
		}
		String plotName = body == null ? SIMULATION + "-landing-dispersion"
				: SIMULATION + "-" + body.branchName() + "-landing-dispersion";
		out.println("EXPORT " + plotName + "|" + safeFileName(plotName) + ".png");
	}

	// ----------------------------------------------------------------------------------------- the rest

	static void exportScales() throws ReflectiveOperationException {
		out.println("== EXPORT_SCALE");
		for (int width : new int[] { Integer.MIN_VALUE, -5, 0, 1, 100, 399, 400, 401, 479, 480, 481, 540, 599, 600,
				800, 900, 1199, 1200, 1201, 2399, 2400, 3000, Integer.MAX_VALUE }) {
			out.println("EXPORT_SCALE " + width + " "
					+ callStatic(DIALOG, "exportScale", new Class<?>[] { int.class }, width));
		}
	}

	static void safeFileNames() throws ReflectiveOperationException {
		out.println("== SAFE_FILE_NAME");
		String[] names = { "Simulation 1-Main/body-dispersion", "", "plain_name-1.2", "  two  spaces  ",
				"a//b\\\\c", "caf\u00e9 \u00fcber", "rocket \ud83d\ude80 launch", "tab\there", "---",
				"Sim 1/Main <x>-Booster <B> & \"C\"-landing-dispersion", "..", "\u00e9" };
		for (String name : names) {
			out.println("SAFE_FILE_NAME [" + name + "] [" + safeFileName(name) + "]");
		}
	}
}
