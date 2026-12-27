package info.openrocket.swing.gui.print;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Font;
import java.awt.Paint;
import java.awt.Shape;
import java.awt.Stroke;
import java.awt.geom.Ellipse2D;
import java.awt.geom.Line2D;
import java.awt.geom.Path2D;
import java.awt.geom.Rectangle2D;
import java.util.ArrayList;
import java.util.Collection;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import org.jfree.chart.JFreeChart;
import org.jfree.chart.LegendItem;
import org.jfree.chart.LegendItemCollection;
import org.jfree.chart.axis.Axis;
import org.jfree.chart.axis.AxisLocation;
import org.jfree.chart.axis.ValueAxis;
import org.jfree.chart.block.BlockBorder;
import org.jfree.chart.plot.CategoryPlot;
import org.jfree.chart.plot.IntervalMarker;
import org.jfree.chart.plot.Marker;
import org.jfree.chart.plot.Plot;
import org.jfree.chart.plot.PlotOrientation;
import org.jfree.chart.plot.ValueMarker;
import org.jfree.chart.plot.XYPlot;
import org.jfree.chart.renderer.category.BoxAndWhiskerRenderer;
import org.jfree.chart.renderer.xy.StandardXYBarPainter;
import org.jfree.chart.renderer.xy.XYBarRenderer;
import org.jfree.chart.renderer.xy.XYLineAndShapeRenderer;
import org.jfree.chart.title.LegendTitle;
import org.jfree.chart.title.TextTitle;
import org.jfree.chart.title.Title;
import org.jfree.chart.ui.Layer;
import org.jfree.chart.ui.RectangleInsets;
import org.jfree.data.statistics.BoxAndWhiskerCategoryDataset;
import org.jfree.data.xy.IntervalXYDataset;
import org.jfree.data.xy.XYDataset;

import info.openrocket.core.simulation.montecarlo.LandingBody;
import info.openrocket.core.simulation.montecarlo.MonteCarloFlightBranch;
import info.openrocket.core.simulation.montecarlo.MonteCarloMetric;
import info.openrocket.core.simulation.montecarlo.MonteCarloResult;
import info.openrocket.swing.gui.theme.UITheme;
import printgoldens.PrintJson;

/**
 * What the charts of the Monte Carlo report show, read off the JFreeChart objects OpenRocket's MonteCarloReportCharts
 * (or its copy with QtRocket's fixes, fixes.py) makes: the records of the family monte-carlo-report (README.md, "The
 * charts' records"). A chart is made, never drawn: what is drawn depends on the machine's fonts.
 *
 * What a chart shows of its data goes into its record: the titles, the axes' labels and ranges, the legend, the
 * dataset at full precision and the markers. How the charts are drawn (the fonts, the colours, the strokes, the
 * shapes) is the same in every chart of a kind: it is recorded once, in {@link #style()}, and a chart that is drawn
 * another way fails the run.
 */
final class MonteCarloReportChartRecords {

	/** Makes the charts: OpenRocket's class or the copy. */
	private interface Charts {
		JFreeChart landing(String simulationName, MonteCarloResult result, LandingBody body);

		JFreeChart histogram(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric);

		JFreeChart boxPlot(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric);
	}

	private static final Charts OPENROCKET = new Charts() {
		@Override
		public JFreeChart landing(String simulationName, MonteCarloResult result, LandingBody body) {
			return MonteCarloReportCharts.landingChart(simulationName, result, body);
		}

		@Override
		public JFreeChart histogram(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric) {
			return MonteCarloReportCharts.histogramChart(result, branch, metric);
		}

		@Override
		public JFreeChart boxPlot(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric) {
			return MonteCarloReportCharts.boxPlotChart(result, branch, metric);
		}
	};

	private static final Charts COPY = new Charts() {
		@Override
		public JFreeChart landing(String simulationName, MonteCarloResult result, LandingBody body) {
			return FixedMonteCarloReportCharts.landingChart(simulationName, result, body);
		}

		@Override
		public JFreeChart histogram(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric) {
			return FixedMonteCarloReportCharts.histogramChart(result, branch, metric);
		}

		@Override
		public JFreeChart boxPlot(MonteCarloResult result, MonteCarloFlightBranch branch, MonteCarloMetric metric) {
			return FixedMonteCarloReportCharts.boxPlotChart(result, branch, metric);
		}
	};

	/** How the charts are drawn: a value per dotted name, the same whichever chart it is read off. */
	private static final Map<String, Object> STYLE = new LinkedHashMap<>();

	private MonteCarloReportChartRecords() {
	}

	/**
	 * Switches OpenRocket to its light theme, whose colours the charts' classes read when they are loaded: called
	 * before the first chart is made.
	 */
	static void applyLightTheme() {
		UITheme.Themes.LIGHT.applyTheme();
	}

	/**
	 * The records of {@code charts} (their kinds, entries and names, as the report adds them): what each shows.
	 *
	 * @param original whether OpenRocket's class makes the charts, or the copy under the switches that are on
	 */
	static List<Object> of(List<Object> charts, List<String> simulations, List<MonteCarloResult> results,
			boolean original) {
		Charts maker = original ? OPENROCKET : COPY;
		List<Object> records = PrintJson.array();
		for (Object element : charts) {
			Map<?, ?> named = (Map<?, ?>) element;
			int entry = (Integer) named.get("entry");
			MonteCarloResult result = results.get(entry);
			Map<String, Object> record = PrintJson.object();
			for (Map.Entry<?, ?> member : named.entrySet()) {
				record.put((String) member.getKey(), member.getValue());
			}
			switch ((String) named.get("kind")) {
				case "LANDING" -> {
					LandingBody body = result.getLandingBodies().stream()
							.filter(b -> b.bodyId().equals(named.get("body"))).findFirst().orElseThrow();
					recordLanding(record, maker.landing(simulations.get(entry), result, body));
				}
				case "HISTOGRAM" -> recordHistogram(record, maker.histogram(result, branch(result, named),
						MonteCarloMetric.valueOf((String) named.get("metric"))));
				case "BOX_PLOT" -> recordBoxPlot(record, maker.boxPlot(result, branch(result, named),
						MonteCarloMetric.valueOf((String) named.get("metric"))));
				default -> throw new IllegalStateException("a chart of the kind " + named.get("kind"));
			}
			records.add(record);
		}
		return records;
	}

	private static MonteCarloFlightBranch branch(MonteCarloResult result, Map<?, ?> named) {
		return result.getFlightBranches().stream().filter(b -> b.branchId().equals(named.get("branch"))).findFirst()
				.orElseThrow();
	}

	/** How the charts recorded so far are drawn (README.md, "manifest.json"), by group. */
	static Map<String, Object> style() {
		Map<String, Object> groups = PrintJson.object();
		for (Map.Entry<String, Object> value : STYLE.entrySet()) {
			String[] name = value.getKey().split("\\.", 2);
			@SuppressWarnings("unchecked")
			Map<String, Object> group = (Map<String, Object>) groups.computeIfAbsent(name[0],
					key -> PrintJson.object());
			group.put(name[1], value.getValue());
		}
		return groups;
	}

	// ---- what every chart has ----

	/** The titles, the orientation, the renderer, the axes and the legend of {@code chart}. */
	private static void recordFrame(Map<String, Object> record, JFreeChart chart, Object renderer,
			PlotOrientation orientation, Axis domain, Axis range, LegendItemCollection legendItems) {
		record.put("title", chart.getTitle().getText());
		List<Object> subtitles = PrintJson.array();
		LegendTitle legend = null;
		for (Title title : chart.getSubtitles()) {
			if (title instanceof TextTitle text) {
				subtitles.add(text.getText());
				style("fonts.subtitle", font(text.getFont()));
				style("colors.text", color(text.getPaint()));
			} else if (title instanceof LegendTitle found && legend == null) {
				legend = found;
			} else {
				throw new IllegalStateException("a chart with the title " + title);
			}
		}
		record.put("subtitles", subtitles);
		record.put("orientation", orientation == PlotOrientation.HORIZONTAL ? "HORIZONTAL" : "VERTICAL");
		record.put("renderer", renderer.getClass().getSimpleName());
		record.put("domainAxis", axis(domain));
		record.put("rangeAxis", axis(range));

		if (legend == null || legend.getSources().length != 1 || legend.getSources()[0] != chart.getPlot()) {
			throw new IllegalStateException("a chart without a legend of its plot");
		}
		if (legend.getFrame() != BlockBorder.NONE) {
			throw new IllegalStateException("a legend with a frame");
		}
		List<Object> names = PrintJson.array();
		for (int i = 0; i < legendItems.getItemCount(); i++) {
			names.add(legendItems.get(i).getLabel());
		}
		record.put("legend", names);

		style("frame.legendPosition", legend.getPosition().toString().replaceAll(".*\\.", ""));
		style("fonts.title", font(chart.getTitle().getFont()));
		style("fonts.legend", font(legend.getItemFont()));
		style("colors.text", color(chart.getTitle().getPaint()));
		style("colors.text", color(legend.getItemPaint()));
		style("colors.background", color(chart.getBackgroundPaint()));
		style("colors.background", color(legend.getBackgroundPaint()));
		style("frame.padding", insets(chart.getPadding()));
		style("frame.antiAlias", chart.getAntiAlias());
		if (chart.isBorderVisible()) {
			throw new IllegalStateException("a chart with a border");
		}
	}

	private static Map<String, Object> axis(Axis axis) {
		style("fonts.axisLabel", font(axis.getLabelFont()));
		style("fonts.tick", font(axis.getTickLabelFont()));
		style("colors.text", color(axis.getLabelPaint()));
		style("colors.text", color(axis.getTickLabelPaint()));
		style("colors.text", color(axis.getAxisLinePaint()));
		style("colors.text", color(axis.getTickMarkPaint()));
		style("frame.axisLineStroke", stroke(axis.getAxisLineStroke()));
		style("frame.axisLineVisible", axis.isAxisLineVisible());

		Map<String, Object> m = PrintJson.object();
		m.put("label", axis.getLabel());
		if (axis instanceof ValueAxis value) {
			style("frame.tickMarkStroke", stroke(axis.getTickMarkStroke()));
			style("frame.tickMarkLength", (double) axis.getTickMarkOutsideLength());
			if (!axis.isTickMarksVisible() || axis.getTickMarkInsideLength() != 0) {
				throw new IllegalStateException("a value axis without its tick marks");
			}
			double lower = value.getRange().getLowerBound();
			double upper = value.getRange().getUpperBound();
			// The range the chart would be painted with is the one it has: ranging the axis again changes nothing.
			if (value.isAutoRange()) {
				value.configure();
				if (value.getRange().getLowerBound() != lower || value.getRange().getUpperBound() != upper) {
					throw new IllegalStateException("the axis " + axis.getLabel() + " has not settled");
				}
			}
			if (value.isInverted()) {
				throw new IllegalStateException("an inverted axis");
			}
			m.put("lower", lower);
			m.put("upper", upper);
		}
		return m;
	}

	/** The plot's background, outline, grid lines and offsets. */
	private static void recordPlot(String kind, Plot plot, RectangleInsets offset, boolean domainGrid,
			boolean rangeGrid, Paint domainPaint, Paint rangePaint, Stroke domainStroke, Stroke rangeStroke) {
		style("colors.background", color(plot.getBackgroundPaint()));
		style("colors.grid", color(plot.getOutlinePaint()));
		style("colors.grid", color(domainPaint));
		style("colors.grid", color(rangePaint));
		style("frame.gridStroke", stroke(domainStroke));
		style("frame.gridStroke", stroke(rangeStroke));
		style("frame.outlineStroke", stroke(plot.getOutlineStroke()));
		style("frame.axisOffset", insets(offset));
		style(kind + ".domainGridLines", domainGrid);
		style(kind + ".rangeGridLines", rangeGrid);
		if (!plot.isOutlineVisible() || plot.getForegroundAlpha() != 1 || plot.getBackgroundAlpha() != 1) {
			throw new IllegalStateException("a plot without an outline or with an alpha of its own");
		}
	}

	private static void recordPlot(String kind, XYPlot plot) {
		recordPlot(kind, plot, plot.getAxisOffset(), plot.isDomainGridlinesVisible(), plot.isRangeGridlinesVisible(),
				plot.getDomainGridlinePaint(), plot.getRangeGridlinePaint(), plot.getDomainGridlineStroke(),
				plot.getRangeGridlineStroke());
	}

	// ---- the landing chart ----

	private static void recordLanding(Map<String, Object> record, JFreeChart chart) {
		XYPlot plot = chart.getXYPlot();
		XYLineAndShapeRenderer renderer = (XYLineAndShapeRenderer) plot.getRenderer();
		recordFrame(record, chart, renderer, plot.getOrientation(), plot.getDomainAxis(), plot.getRangeAxis(),
				plot.getLegendItems());
		recordPlot("landing", plot);
		if (plot.getDatasetCount() != 1 || plot.getDomainMarkers(Layer.FOREGROUND) != null
				|| plot.getRangeMarkers(Layer.FOREGROUND) != null) {
			throw new IllegalStateException("a landing chart with more than its dataset");
		}
		XYDataset dataset = plot.getDataset();
		List<Object> series = PrintJson.array();
		List<Object> styles = PrintJson.array();
		for (int i = 0; i < dataset.getSeriesCount(); i++) {
			Map<String, Object> s = PrintJson.object();
			s.put("name", dataset.getSeriesKey(i).toString());
			List<Object> points = PrintJson.array();
			for (int item = 0; item < dataset.getItemCount(i); item++) {
				points.add(PrintJson.list(dataset.getXValue(i, item), dataset.getYValue(i, item)));
			}
			s.put("points", points);
			series.add(s);
			styles.add(seriesStyle(renderer, i));
		}
		record.put("series", series);
		style("colors.landing", color(renderer.getSeriesPaint(0)));
		style("colors.nominal", color(renderer.getSeriesPaint(1)));
		style("colors.mean", color(renderer.getSeriesPaint(2)));
		style("colors.launchPad", color(renderer.getSeriesPaint(3)));
		for (int i = 4; i <= 6; i++) {
			style("colors.ellipse", color(renderer.getSeriesPaint(i)));
		}
		style("landing.series", styles);
		style("landing.seriesLineAsPath", renderer.getDrawSeriesLineAsPath());
		style("landing.legendLine", line(renderer.getLegendLine()));
	}

	/** How the series {@code index} is drawn: its shape, filled in its colour, or its line. */
	private static Map<String, Object> seriesStyle(XYLineAndShapeRenderer renderer, int index) {
		Map<String, Object> m = PrintJson.object();
		boolean shapes = renderer.getItemShapeVisible(index, 0);
		if (shapes == renderer.getItemLineVisible(index, 0)) {
			throw new IllegalStateException("the series " + index + " has both a shape and a line, or neither");
		}
		if (shapes) {
			// The filled shape is painted with the series' fill paint only when the renderer says so.
			Shape shape = renderer.getSeriesShape(index);
			if (!renderer.getItemShapeFilled(index, 0) || renderer.getUseFillPaint() || renderer.getUseOutlinePaint()
					|| !renderer.getDrawOutlines()) {
				throw new IllegalStateException("the series " + index + " is not drawn as a filled shape");
			}
			Rectangle2D bounds = shape.getBounds2D();
			if (bounds.getCenterX() != 0 || bounds.getCenterY() != 0 || bounds.getWidth() != bounds.getHeight()) {
				throw new IllegalStateException("the shape of the series " + index + " is not about its point");
			}
			m.put("shape", shape instanceof Ellipse2D ? "CIRCLE"
					: shape instanceof Rectangle2D ? "SQUARE" : shape instanceof Path2D ? "DIAMOND" : "?");
			m.put("size", bounds.getWidth());
		} else {
			m.put("line", stroke(renderer.getSeriesStroke(index)));
		}
		m.put("color", color(renderer.getSeriesPaint(index)));
		return m;
	}

	// ---- a metric's charts ----

	private static void recordHistogram(Map<String, Object> record, JFreeChart chart) {
		XYPlot plot = chart.getXYPlot();
		XYBarRenderer renderer = (XYBarRenderer) plot.getRenderer();
		recordFrame(record, chart, renderer, plot.getOrientation(), plot.getDomainAxis(), plot.getRangeAxis(),
				plot.getFixedLegendItems());
		recordPlot("histogram", plot);
		IntervalXYDataset dataset = (IntervalXYDataset) plot.getDataset();
		if (plot.getDatasetCount() != 1 || dataset.getSeriesCount() != 1
				|| plot.getRangeMarkers(Layer.FOREGROUND) != null) {
			throw new IllegalStateException("a histogram with more than its series and the value's markers");
		}
		record.put("series", dataset.getSeriesKey(0).toString());
		List<Object> bins = PrintJson.array();
		for (int item = 0; item < dataset.getItemCount(0); item++) {
			double count = dataset.getYValue(0, item);
			if (count != Math.rint(count)) {
				throw new IllegalStateException("a bin of " + count);
			}
			bins.add(PrintJson.list(dataset.getStartXValue(0, item), dataset.getEndXValue(0, item), (int) count));
		}
		record.put("bins", bins);
		record.put("markers", markers(plot.getDomainMarkers(Layer.FOREGROUND), plot.getFixedLegendItems()));
		if (plot.getDomainMarkers(Layer.BACKGROUND) != null || renderer.getShadowsVisible()
				|| !(renderer.getBarPainter() instanceof StandardXYBarPainter)) {
			throw new IllegalStateException("a histogram with markers behind its bars or a bar with a shadow");
		}
		style("colors.histogram", color(renderer.getSeriesPaint(0)));
		style("histogram.barOutline", renderer.isDrawBarOutline());
		style("histogram.barMargin", renderer.getMargin());
	}

	private static void recordBoxPlot(Map<String, Object> record, JFreeChart chart) {
		CategoryPlot plot = chart.getCategoryPlot();
		BoxAndWhiskerRenderer renderer = (BoxAndWhiskerRenderer) plot.getRenderer();
		recordFrame(record, chart, renderer, plot.getOrientation(), plot.getDomainAxis(), plot.getRangeAxis(),
				plot.getFixedLegendItems());
		recordPlot("boxPlot", plot, plot.getAxisOffset(), plot.isDomainGridlinesVisible(),
				plot.isRangeGridlinesVisible(), plot.getDomainGridlinePaint(), plot.getRangeGridlinePaint(),
				plot.getDomainGridlineStroke(), plot.getRangeGridlineStroke());
		BoxAndWhiskerCategoryDataset dataset = (BoxAndWhiskerCategoryDataset) plot.getDataset();
		if (plot.getDatasetCount() != 1 || dataset.getRowCount() != 1 || dataset.getColumnCount() != 1) {
			throw new IllegalStateException("a box plot of more than one box");
		}
		record.put("row", dataset.getRowKey(0).toString());
		record.put("column", dataset.getColumnKey(0).toString());
		Map<String, Object> box = PrintJson.object();
		box.put("mean", dataset.getMeanValue(0, 0).doubleValue());
		box.put("median", dataset.getMedianValue(0, 0).doubleValue());
		box.put("q1", dataset.getQ1Value(0, 0).doubleValue());
		box.put("q3", dataset.getQ3Value(0, 0).doubleValue());
		box.put("minimumRegular", dataset.getMinRegularValue(0, 0).doubleValue());
		box.put("maximumRegular", dataset.getMaxRegularValue(0, 0).doubleValue());
		List<Object> outliers = PrintJson.array();
		for (Object outlier : dataset.getOutliers(0, 0)) {
			outliers.add(((Number) outlier).doubleValue());
		}
		box.put("outliers", outliers);
		record.put("box", box);
		record.put("markers", markers(plot.getRangeMarkers(Layer.FOREGROUND), plot.getFixedLegendItems()));
		if (plot.getDomainMarkers(Layer.FOREGROUND) != null || plot.getRangeMarkers(Layer.BACKGROUND) != null
				|| !renderer.getFillBox() || renderer.isMeanVisible() || !renderer.isMedianVisible()
				|| !renderer.getUseOutlinePaintForWhiskers()
				|| plot.getRangeAxisLocation() != AxisLocation.BOTTOM_OR_LEFT) {
			throw new IllegalStateException("a box plot drawn another way");
		}
		style("colors.boxFill", color(renderer.getSeriesPaint(0)));
		style("colors.histogram", color(renderer.getSeriesOutlinePaint(0)));
		style("colors.median", color(renderer.getArtifactPaint()));
		style("boxPlot.outlineStroke", stroke(renderer.getSeriesOutlineStroke(0)));
		style("boxPlot.lowerMargin", plot.getDomainAxis().getLowerMargin());
		style("boxPlot.upperMargin", plot.getDomainAxis().getUpperMargin());
		style("boxPlot.maximumBarWidth", renderer.getMaximumBarWidth());
		style("boxPlot.whiskerWidth", renderer.getWhiskerWidth());
	}

	/**
	 * The markers in the order they are drawn, each with its stroke and its colour. A value's marker is named by the
	 * legend's entry of its colour; no marker has a label of its own.
	 */
	private static List<Object> markers(Collection<?> markers, LegendItemCollection legend) {
		List<Object> list = PrintJson.array();
		List<String> unnamed = new ArrayList<>();
		for (int i = 0; i < legend.getItemCount(); i++) {
			LegendItem item = legend.get(i);
			unnamed.add(item.getLabel());
			style("markers.legendLine", line(item.getLine()));
			if (item.isShapeVisible() || !item.isLineVisible()) {
				throw new IllegalStateException("a legend entry of a marker that is no line");
			}
		}
		for (Object element : markers) {
			Marker marker = (Marker) element;
			if (marker.getLabel() != null) {
				throw new IllegalStateException("a marker with the label " + marker.getLabel());
			}
			Map<String, Object> m = PrintJson.object();
			if (marker instanceof IntervalMarker interval) {
				m.put("type", "INTERVAL");
				m.put("start", interval.getStartValue());
				m.put("end", interval.getEndValue());
				style("colors.interval", color(marker.getPaint()));
				if (marker.getOutlinePaint() != null) {
					throw new IllegalStateException("an interval with an outline");
				}
				style("markers.intervalAlpha", decimal(marker.getAlpha()));
			} else {
				LegendItem item = legend.get(legend.getItemCount() - unnamed.size());
				String name = unnamed.remove(0);
				if (!item.getLinePaint().equals(marker.getPaint()) || !item.getLineStroke().equals(marker.getStroke())) {
					throw new IllegalStateException("the legend's entry " + name + " is not the marker's");
				}
				m.put("type", "VALUE");
				m.put("name", name);
				m.put("value", ((ValueMarker) marker).getValue());
				// OpenRocket adds the nominal value's marker before the mean's.
				style(unnamed.isEmpty() ? "colors.mean" : "colors.nominal", color(marker.getPaint()));
				style("markers.valueStroke", stroke(marker.getStroke()));
				style("markers.valueAlpha", decimal(marker.getAlpha()));
			}
			m.put("stroke", stroke(marker.getStroke()));
			m.put("color", color(marker.getPaint()));
			list.add(m);
		}
		if (!unnamed.isEmpty()) {
			throw new IllegalStateException("the legend names " + unnamed + ", which have no marker");
		}
		return list;
	}

	// ---- how it is drawn ----

	/** Notes that a chart is drawn with {@code value} under {@code name}; another value than before fails the run. */
	private static void style(String name, Object value) {
		Object before = STYLE.putIfAbsent(name, value);
		if (before != null && !PrintJson.compact(before).equals(PrintJson.compact(value))) {
			throw new IllegalStateException("a chart whose " + name + " is " + PrintJson.compact(value) + ", not "
					+ PrintJson.compact(before));
		}
	}

	private static List<Object> color(Paint paint) {
		Color color = (Color) paint;
		return PrintJson.list(color.getRed(), color.getGreen(), color.getBlue(), color.getAlpha());
	}

	private static Map<String, Object> font(Font font) {
		if (font.isItalic()) {
			throw new IllegalStateException("an italic font");
		}
		Map<String, Object> m = PrintJson.object();
		m.put("family", font.getName());
		m.put("bold", font.isBold());
		m.put("size", font.getSize());
		return m;
	}

	private static Map<String, Object> stroke(Stroke stroke) {
		BasicStroke basic = (BasicStroke) stroke;
		Map<String, Object> m = PrintJson.object();
		m.put("width", decimal(basic.getLineWidth()));
		if (basic.getDashArray() != null) {
			List<Object> dashes = PrintJson.array();
			for (float dash : basic.getDashArray()) {
				dashes.add(decimal(dash));
			}
			m.put("dashes", dashes);
			if (basic.getDashPhase() != 0) {
				throw new IllegalStateException("a dash that starts in its middle");
			}
		}
		return m;
	}

	/** The number a float was written as: 1.8f is 1.8. */
	private static double decimal(float value) {
		return Double.parseDouble(Float.toString(value));
	}

	private static Map<String, Object> insets(RectangleInsets insets) {
		Map<String, Object> m = PrintJson.object();
		m.put("top", insets.getTop());
		m.put("left", insets.getLeft());
		m.put("bottom", insets.getBottom());
		m.put("right", insets.getRight());
		return m;
	}

	/** A legend entry's line, which is level and centred: its length. */
	private static double line(Shape shape) {
		Line2D line = (Line2D) shape;
		if (line.getY1() != 0 || line.getY2() != 0 || line.getX1() != -line.getX2()) {
			throw new IllegalStateException("a legend's line that is not level or not centred");
		}
		return line.getX2() - line.getX1();
	}

	/** Whether a box plot among {@code records} has a value axis shorter than {@code length}. */
	static boolean hasNarrowBoxAxis(List<Object> records, double length) {
		for (Object element : records) {
			Map<?, ?> record = (Map<?, ?>) element;
			if (record.get("kind").equals("BOX_PLOT")) {
				Map<?, ?> axis = (Map<?, ?>) record.get("rangeAxis");
				if ((Double) axis.get("upper") - (Double) axis.get("lower") < length) {
					return true;
				}
			}
		}
		return false;
	}
}
