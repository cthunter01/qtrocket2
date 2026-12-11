package info.openrocket.swing.gui.simulation;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Graphics2D;
import java.awt.geom.Rectangle2D;
import java.awt.image.BufferedImage;
import java.io.InputStream;
import java.io.PrintStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Properties;
import java.util.Random;

import org.jfree.chart.ChartFactory;
import org.jfree.chart.JFreeChart;
import org.jfree.chart.axis.NumberAxis;
import org.jfree.chart.axis.ValueAxis;
import org.jfree.chart.plot.CategoryPlot;
import org.jfree.chart.plot.IntervalMarker;
import org.jfree.chart.plot.PlotOrientation;
import org.jfree.chart.plot.ValueMarker;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.category.BoxAndWhiskerRenderer;
import org.jfree.data.Range;
import org.jfree.data.RangeType;
import org.jfree.data.statistics.BoxAndWhiskerItem;
import org.jfree.data.statistics.DefaultBoxAndWhiskerCategoryDataset;
import org.jfree.data.statistics.HistogramDataset;

import com.google.inject.AbstractModule;
import com.google.inject.Guice;
import com.google.inject.Module;
import com.google.inject.util.Modules;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.preferences.ApplicationPreferences;
import info.openrocket.core.startup.Application;
import info.openrocket.core.unit.Unit;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.core.util.BuildProperties;
import info.openrocket.swing.gui.util.SwingPreferences;

/**
 * Milestone 7 run 1, part K2: what QtRocket's core ports of JFreeChart 1.5.6 (plot/HistogramBins,
 * plot/BoxAndWhiskerStatistics, plot/NumberAxisAutoRange) are compared with, from JFreeChart's own classes and
 * OpenRocket's own MonteCarloMetricsPanel (its package-private statics: this probe sits in its package), headless on
 * the core's ServicesForTesting with SwingPreferences:
 * <ul>
 * <li>BINS_FOR_SAMPLE_COUNT: MonteCarloMetricsPanel.binsForSampleCount() for sample counts;</li>
 * <li>AUTO_RANGE: NumberAxis.autoAdjustRange() (through configure()) over a given data range (a plot whose
 * getDataRange() answers it, null for no data) with the axis settings it reads: includes zero, sticky zero, the
 * range type, the fixed auto range, the minimum size and the two margins;</li>
 * <li>SERIES: HistogramDataset.addSeries() with a given bin count, over the values' own range or a given one;</li>
 * <li>SET, SET_HISTOGRAM, SET_BOX: for value sets in the SI unit of distance, OpenRocket's
 * createHistogramDataset() (its bin count, its zero-spread padding, JFreeChart's bins) with the axes of the
 * histogram chart MonteCarloMetricsPanel draws (ChartFactory.createHistogram(), markers for the 5 % to 95 % band,
 * a nominal value far beyond the data and the mean, drawn once; a marker at a value that is not finite, which
 * JFreeChart refuses, is left out), and OpenRocket's createBoxDataset() (JFreeChart's BoxAndWhiskerCalculator) with the
 * value axis of its box chart (createBoxAndWhiskerChart(), configureBoxPlot(), configureBoxRenderer(), the same
 * markers, drawn once).</li>
 * </ul>
 * Every double is Double.toHexString (NaN, Infinity and -Infinity as such). The value sets are fixed numbers or
 * drawn from java.util.Random with fixed seeds; the probe uses no clock.
 */
public class M7ChartsProbe {
	private static final PrintStream out = new PrintStream(System.out, true, StandardCharsets.UTF_8);

	public static void main(String[] args) throws Exception {
		bootstrap();
		meta();
		binsForSampleCount();
		autoRanges();
		series();
		valueSets();
	}

	// ---------------------------------------------------------------------------------------------
	// Output

	static String h(double v) {
		if (Double.isNaN(v) || Double.isInfinite(v)) {
			return Double.toString(v);
		}
		return Double.toHexString(v);
	}

	static String hs(double[] values) {
		StringBuilder line = new StringBuilder();
		for (double v : values) {
			if (line.length() > 0) {
				line.append(',');
			}
			line.append(h(v));
		}
		return line.toString();
	}

	static String range(Range r) {
		return r == null ? "null" : h(r.getLowerBound()) + "," + h(r.getUpperBound());
	}

	static String error(Throwable e) {
		return "ERROR " + e.getClass().getName() + ": " + String.valueOf(e.getMessage()).replace('\n', ' ');
	}

	static void meta() throws Exception {
		Properties pom = new Properties();
		try (InputStream in = HistogramDataset.class
				.getResourceAsStream("/META-INF/maven/org.jfree/jfreechart/pom.properties")) {
			pom.load(in);
		}
		out.println("META openrocket=" + BuildProperties.getVersion() + " jfreechart=" + pom.getProperty("version")
				+ " java=" + System.getProperty("java.version"));
	}

	// ---------------------------------------------------------------------------------------------
	// MonteCarloMetricsPanel.binsForSampleCount()

	static void binsForSampleCount() {
		List<Integer> counts = new ArrayList<>();
		for (int n = -1; n <= 40; n++) {
			counts.add(n);
		}
		for (int n : new int[] { 48, 49, 50, 100, 101, 2401, 2402, 2500, 2501, 10000, 100000, Integer.MAX_VALUE }) {
			counts.add(n);
		}
		for (int n : counts) {
			out.println("BINS_FOR_SAMPLE_COUNT " + n + " " + MonteCarloMetricsPanel.binsForSampleCount(n));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// NumberAxis.autoAdjustRange()

	/** A plot whose data range for every axis is the one given (null: no data). */
	static final class FixedRangePlot extends XYPlot {
		private final Range dataRange;

		FixedRangePlot(Range dataRange) {
			this.dataRange = dataRange;
		}

		@Override
		public Range getDataRange(ValueAxis axis) {
			return dataRange;
		}
	}

	/** The axis settings autoAdjustRange() reads. */
	static final class Settings {
		final String name;
		boolean includesZero = true;
		boolean stickyZero = true;
		RangeType rangeType = RangeType.FULL;
		double fixedAutoRange = 0.0;
		double minimumSize = 1.0e-8;
		double lowerMargin = 0.05;
		double upperMargin = 0.05;

		Settings(String name) {
			this.name = name;
		}
	}

	static List<Settings> settings() {
		List<Settings> list = new ArrayList<>();
		list.add(new Settings("default"));
		Settings s;
		s = new Settings("noZero");
		s.includesZero = false;
		list.add(s);
		s = new Settings("noZeroNotSticky");
		s.includesZero = false;
		s.stickyZero = false;
		list.add(s);
		s = new Settings("notSticky");
		s.stickyZero = false;
		list.add(s);
		s = new Settings("positive");
		s.includesZero = false;
		s.rangeType = RangeType.POSITIVE;
		list.add(s);
		s = new Settings("negative");
		s.includesZero = false;
		s.rangeType = RangeType.NEGATIVE;
		list.add(s);
		s = new Settings("positiveZero");
		s.rangeType = RangeType.POSITIVE;
		list.add(s);
		s = new Settings("negativeZero");
		s.rangeType = RangeType.NEGATIVE;
		list.add(s);
		s = new Settings("fixed");
		s.includesZero = false;
		s.fixedAutoRange = 5.0;
		list.add(s);
		s = new Settings("minimumSize");
		s.includesZero = false;
		s.minimumSize = 2.0;
		list.add(s);
		s = new Settings("minimumSizePositive");
		s.includesZero = false;
		s.minimumSize = 2.0;
		s.rangeType = RangeType.POSITIVE;
		list.add(s);
		s = new Settings("minimumSizeNegative");
		s.includesZero = false;
		s.minimumSize = 2.0;
		s.rangeType = RangeType.NEGATIVE;
		list.add(s);
		s = new Settings("minimumSizeNotSticky");
		s.minimumSize = 2.0;
		s.stickyZero = false;
		list.add(s);
		s = new Settings("margins");
		s.includesZero = false;
		s.lowerMargin = 0.1;
		s.upperMargin = 0.2;
		list.add(s);
		s = new Settings("noMargins");
		s.includesZero = false;
		s.lowerMargin = 0.0;
		s.upperMargin = 0.0;
		list.add(s);
		return list;
	}

	static List<Range> dataRanges() {
		List<Range> list = new ArrayList<>();
		double[][] bounds = {
				{ 1, 2 }, { 4, 5 }, { -5, -4 }, { -0.5, -0.1 }, { -3, 7 }, { 0, 10 }, { -10, 0 }, { 0.5, 10 },
				{ 0.1, 10 }, { -10, -0.5 }, { -10, -0.1 }, { 0, 0 }, { -0.0, -0.0 }, { -0.0, 0.0 }, { 5, 5 },
				{ -5, -5 }, { 1, 1 + 1.0e-10 }, { 1.0e-9, 2.0e-9 }, { -1, -0.5 }, { 0.25, 1.25 }, { 1.0e300, 1.0e300 },
				{ -1.0e308, 1.0e308 }, { 872.5556303307596, 1110.6170107089363 }, { 0.0, 21.0 }, { 90.0, 120.0 },
				{ Double.NEGATIVE_INFINITY, Double.POSITIVE_INFINITY }, { 3.0, Double.POSITIVE_INFINITY } };
		for (double[] b : bounds) {
			list.add(new Range(b[0], b[1]));
		}
		list.add(null);
		return list;
	}

	static void autoRanges() {
		for (Settings s : settings()) {
			for (Range data : dataRanges()) {
				String head = "AUTO_RANGE " + s.name + " data=" + range(data) + " includesZero=" + s.includesZero
						+ " sticky=" + s.stickyZero + " type=" + rangeTypeName(s.rangeType) + " fixed="
						+ h(s.fixedAutoRange) + " min=" + h(s.minimumSize) + " lower=" + h(s.lowerMargin) + " upper="
						+ h(s.upperMargin);
				try {
					NumberAxis axis = new NumberAxis();
					axis.setAutoRangeIncludesZero(s.includesZero);
					axis.setAutoRangeStickyZero(s.stickyZero);
					axis.setRangeType(s.rangeType);
					axis.setFixedAutoRange(s.fixedAutoRange);
					axis.setAutoRangeMinimumSize(s.minimumSize);
					axis.setLowerMargin(s.lowerMargin);
					axis.setUpperMargin(s.upperMargin);
					axis.setPlot(new FixedRangePlot(data));
					axis.configure();
					out.println(head + " -> " + range(axis.getRange()));
				} catch (RuntimeException e) {
					out.println(head + " -> " + error(e));
				}
			}
		}
	}

	static String rangeTypeName(RangeType type) {
		if (type == RangeType.POSITIVE) {
			return "POSITIVE";
		}
		if (type == RangeType.NEGATIVE) {
			return "NEGATIVE";
		}
		return "FULL";
	}

	// ---------------------------------------------------------------------------------------------
	// HistogramDataset.addSeries()

	static String bins(HistogramDataset dataset) {
		StringBuilder line = new StringBuilder();
		for (int i = 0; i < dataset.getItemCount(0); i++) {
			if (line.length() > 0) {
				line.append(';');
			}
			line.append(h(dataset.getStartXValue(0, i))).append(',').append(h(dataset.getEndXValue(0, i)))
					.append(',').append((int) dataset.getYValue(0, i)).append(',').append(h(dataset.getXValue(0, i)));
		}
		return line.toString();
	}

	static void oneSeries(String name, double[] values, int bins, Double minimum, Double maximum) {
		String head = "SERIES " + name + " bins=" + bins + " range="
				+ (minimum == null ? "-" : h(minimum) + "," + h(maximum)) + " values=" + hs(values);
		try {
			HistogramDataset dataset = new HistogramDataset();
			if (minimum == null) {
				dataset.addSeries("x", values, bins);
			} else {
				dataset.addSeries("x", values, bins, minimum, maximum);
			}
			out.println(head + " -> " + bins(dataset));
		} catch (RuntimeException e) {
			out.println(head + " -> " + error(e));
		}
	}

	static void series() {
		double[] eleven = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
		for (int bins : new int[] { 1, 2, 3, 7, 10, 11, 12 }) {
			oneSeries("eleven" + bins, eleven, bins, null, null);
		}
		oneSeries("outside", new double[] { -5, 0, 5, 9.999, 10, 15 }, 4, 0.0, 10.0);
		oneSeries("tenths", new double[] { 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 }, 3, null, null);
		oneSeries("thirds", new double[] { 0.0, 1.0 / 3.0, 2.0 / 3.0, 1.0 }, 3, null, null);
		oneSeries("nan", new double[] { 1, Double.NaN, 2, 3 }, 2, null, null);
		oneSeries("nanGivenRange", new double[] { Double.NaN, 0.5 }, 2, 0.0, 1.0);
		oneSeries("zeroSpread", new double[] { 2, 2 }, 3, null, null);
		oneSeries("zeroSpreadPadded", new double[] { 2, 2 }, 3, 1.98, 2.02);
		oneSeries("negative", new double[] { -7.5, -3.25, -1.0 }, 5, null, null);
		oneSeries("noBins", new double[] { 1, 2 }, 0, null, null);
		oneSeries("noValues", new double[0], 5, null, null);
		oneSeries("noValuesGivenRange", new double[0], 5, 0.0, 1.0);
	}

	// ---------------------------------------------------------------------------------------------
	// OpenRocket's histogram and box plot of a metric

	static final class ValueSet {
		final String name;
		final double[] values;

		ValueSet(String name, double[] values) {
			this.name = name;
			this.values = values;
		}
	}

	static List<ValueSet> sets() {
		List<ValueSet> sets = new ArrayList<>();
		Random random = new Random(42);
		double[] normal = new double[100];
		for (int i = 0; i < normal.length; i++) {
			normal[i] = 1000 + 50 * random.nextGaussian();
		}
		sets.add(new ValueSet("normal100", normal));
		sets.add(new ValueSet("openRocketBox", new double[] { 100, 110, 120 }));
		sets.add(new ValueSet("openRocketUnit", new double[] { 100, 200 }));
		sets.add(new ValueSet("openRocketToolTip", new double[] { 100, 101, 102 }));
		sets.add(new ValueSet("openRocketZeroSpread", new double[] { 10, 10, 10 }));
		sets.add(new ValueSet("evenCount", new double[] { 1, 2, 3, 4 }));
		sets.add(new ValueSet("binEdges", new double[] { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 }));
		double[] twentySix = new double[26];
		for (int i = 0; i < twentySix.length; i++) {
			twentySix[i] = i;
		}
		sets.add(new ValueSet("twentySix", twentySix));
		sets.add(new ValueSet("farOutliers", new double[] { 1, 2, 3, 4, 5, 6, 7, 8, 9, 40, 100 }));
		sets.add(new ValueSet("mildHighOutlier", new double[] { 1, 2, 3, 4, 5, 6, 7, 8, 9, 17 }));
		sets.add(new ValueSet("mildLowOutlier", new double[] { -7, 1, 2, 3, 4, 5, 6, 7, 8, 9 }));
		sets.add(new ValueSet("bothOutliers", new double[] { -30, -8, 1, 2, 3, 4, 5, 6, 7, 8, 9, 18, 50 }));
		double[] squares = new double[37];
		for (int i = 0; i < squares.length; i++) {
			squares[i] = 0.1 * i * i;
		}
		sets.add(new ValueSet("squares37", squares));
		double[] uniform = new double[500];
		for (int i = 0; i < uniform.length; i++) {
			uniform[i] = 3 * random.nextDouble() - 1.5;
		}
		sets.add(new ValueSet("uniform500", uniform));
		Random big = new Random(7);
		double[] many = new double[2500];
		for (int i = 0; i < many.length; i++) {
			many[i] = 10 + 3 * big.nextGaussian();
		}
		sets.add(new ValueSet("normal2500", many));
		sets.add(new ValueSet("single", new double[] { 5 }));
		sets.add(new ValueSet("singleZero", new double[] { 0.0 }));
		sets.add(new ValueSet("negativeZeroSpread", new double[] { -3, -3 }));
		sets.add(new ValueSet("tinyZeroSpread", new double[] { 1.0e-12, 1.0e-12 }));
		sets.add(new ValueSet("signedZeros", new double[] { -0.0, 0.0 }));
		sets.add(new ValueSet("signedZerosAndOne", new double[] { 0.0, -0.0, 1.0 }));
		sets.add(new ValueSet("negatives", new double[] { -120, -110, -100 }));
		sets.add(new ValueSet("acrossZero", new double[] { -2, -1, 0, 1, 2, 3 }));
		sets.add(new ValueSet("oneDifferent", new double[] { 5, 5, 5, 5, 6 }));
		sets.add(new ValueSet("large", new double[] { 1.0e15, 1.0e15 + 2, 1.0e15 + 5 }));
		sets.add(new ValueSet("subnormal", new double[] { Double.MIN_VALUE, 2 * Double.MIN_VALUE }));
		sets.add(new ValueSet("unsorted", new double[] { 9.5, -1.25, 3.0, 7.75, 0.5, 3.0, 12.0 }));
		sets.add(new ValueSet("withNaN", new double[] { 1, 2, Double.NaN, 3 }));
		sets.add(new ValueSet("withInfinity", new double[] { 1, 2, Double.POSITIVE_INFINITY }));
		return sets;
	}

	static void valueSets() {
		Unit unit = UnitGroup.UNITS_DISTANCE.getSIUnit();
		for (ValueSet set : sets()) {
			List<Double> values = new ArrayList<>();
			for (double v : set.values) {
				values.add(v);
			}
			out.println("SET " + set.name + " values=" + hs(set.values));
			histogram(set, values, unit);
			box(set, values, unit);
		}
	}

	static void render(JFreeChart chart) {
		BufferedImage image = new BufferedImage(800, 600, BufferedImage.TYPE_INT_ARGB);
		Graphics2D g = image.createGraphics();
		chart.draw(g, new Rectangle2D.Double(0, 0, 800, 600));
		g.dispose();
	}

	/** A value far beyond the data, which the charts mark but do not include in their ranges. */
	static double farNominal(double[] values) {
		double max = Double.NEGATIVE_INFINITY;
		for (double v : values) {
			if (Double.isFinite(v)) {
				max = Math.max(max, v);
			}
		}
		return Double.isFinite(max) ? max + 1000 : 1000;
	}

	static void histogram(ValueSet set, List<Double> values, Unit unit) {
		HistogramDataset dataset;
		try {
			dataset = MonteCarloMetricsPanel.createHistogramDataset("metric", values, unit);
		} catch (RuntimeException e) {
			out.println("SET_HISTOGRAM " + set.name + " " + error(e));
			return;
		}
		String bins = bins(dataset);
		try {
			JFreeChart chart = ChartFactory.createHistogram("histogram", "metric (m)", "Runs", dataset,
					PlotOrientation.VERTICAL, false, true, false);
			XYPlot plot = chart.getXYPlot();
			double start = dataset.getStartXValue(0, 0);
			double end = dataset.getEndXValue(0, dataset.getItemCount(0) - 1);
			if (Double.isFinite(start) && Double.isFinite(end)) {
				plot.addDomainMarker(new IntervalMarker(start, end, Color.GREEN));
			}
			plot.addDomainMarker(new ValueMarker(farNominal(set.values), Color.ORANGE, new BasicStroke(2.0f)));
			if (Double.isFinite(dataset.getXValue(0, 0))) {
				plot.addDomainMarker(new ValueMarker(dataset.getXValue(0, 0), Color.RED, new BasicStroke(2.0f)));
			}
			render(chart);
			out.println("SET_HISTOGRAM " + set.name + " bins=" + bins + " x=" + range(plot.getDomainAxis().getRange())
					+ " y=" + range(plot.getRangeAxis().getRange()));
		} catch (RuntimeException e) {
			out.println("SET_HISTOGRAM " + set.name + " bins=" + bins + " chart " + error(e));
		}
	}

	static void box(ValueSet set, List<Double> values, Unit unit) {
		DefaultBoxAndWhiskerCategoryDataset dataset = MonteCarloMetricsPanel.createBoxDataset(values, unit, "metric",
				"Rocket");
		BoxAndWhiskerItem item = dataset.getItem(0, 0);
		StringBuilder outliers = new StringBuilder();
		for (Object outlier : item.getOutliers()) {
			if (outliers.length() > 0) {
				outliers.append(',');
			}
			outliers.append(h(((Number) outlier).doubleValue()));
		}
		String statistics = "mean=" + h(item.getMean().doubleValue()) + " median=" + h(item.getMedian().doubleValue())
				+ " q1=" + h(item.getQ1().doubleValue()) + " q3=" + h(item.getQ3().doubleValue()) + " minRegular="
				+ h(item.getMinRegularValue().doubleValue()) + " maxRegular="
				+ h(item.getMaxRegularValue().doubleValue()) + " minOutlier=" + h(item.getMinOutlier().doubleValue())
				+ " maxOutlier=" + h(item.getMaxOutlier().doubleValue()) + " outliers=" + outliers;
		try {
			JFreeChart chart = ChartFactory.createBoxAndWhiskerChart("box", "", "metric (m)", dataset, false);
			CategoryPlot plot = chart.getCategoryPlot();
			MonteCarloMetricsPanel.configureBoxRenderer((BoxAndWhiskerRenderer) plot.getRenderer());
			MonteCarloMetricsPanel.configureBoxPlot(plot);
			plot.addRangeMarker(new ValueMarker(farNominal(set.values), Color.ORANGE, new BasicStroke(2.0f)));
			if (Double.isFinite(item.getMean().doubleValue())) {
				plot.addRangeMarker(new ValueMarker(item.getMean().doubleValue(), Color.RED, new BasicStroke(2.0f)));
			}
			render(chart);
			out.println("SET_BOX " + set.name + " " + statistics + " range=" + range(plot.getRangeAxis().getRange()));
		} catch (RuntimeException e) {
			out.println("SET_BOX " + set.name + " " + statistics + " chart " + error(e));
		}
	}

	// ---------------------------------------------------------------------------------------------
	// Start-up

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
}
