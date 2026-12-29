package probe;

import java.awt.BasicStroke;
import java.awt.Font;
import java.awt.FontMetrics;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.geom.Rectangle2D;
import java.awt.image.BufferedImage;
import java.io.File;
import java.text.DecimalFormat;
import java.util.LinkedHashMap;
import java.util.Map;

import org.jfree.chart.axis.AxisState;
import org.jfree.chart.axis.NumberAxis;
import org.jfree.chart.axis.NumberTick;
import org.jfree.chart.axis.NumberTickUnit;
import org.jfree.chart.axis.NumberTickUnitSource;
import org.jfree.chart.axis.TickType;
import org.jfree.chart.axis.TickUnit;
import org.jfree.chart.renderer.category.BoxAndWhiskerRenderer;
import org.jfree.chart.ui.RectangleEdge;

/**
 * JFreeChart 1.5.6's automatic ticks of a value axis (NumberAxis, NumberTickUnitSource), as the Monte Carlo report's
 * charts have them (MonteCarloReportCharts.java: a raster with antialiasing, the tick font SansSerif 22), and the
 * strokes of its box plot (Milestone 8 run 3). The font is the repository's DejaVuSans.ttf, never the machine's.
 *
 * It prints:
 * - "unit": NumberTickUnitSource's ceiling unit of a size, the next larger unit, and three times the unit and
 *   -1234.5678 formatted in the unit;
 * - "axis": for a range, a direction (H: at the bottom, V: at the left) and a length in pixels the unit NumberAxis
 *   chose, how many major ticks it has, the ticks' texts (up to 60; the minor ticks of its list, which have an empty
 *   text and are never drawn, are left out), the line height Java measured (V) or the width of every text the choice
 *   needs (H: both ends in the first and in the second unit), in pixels. The probe computes the unit by the rule as
 *   well (rule()) and fails when NumberAxis chose another;
 * - "stroke": the item stroke (whiskers and caps) and the outline stroke (box and median) of a BoxAndWhiskerRenderer
 *   set up as MonteCarloReportCharts.java:224-234.
 *
 * A range 1e-8 wide (the box plot of a metric with one value) at a value beyond about 1e5 is not here: NumberAxis takes
 * the pixels of a unit as the difference of two positions (lengthToJava2D()), which has no digits left there, so that
 * its choice is not the rule's; every tick has the same text then.
 */
public class NumberAxisTicksProbe {

	private static final NumberTickUnitSource UNITS = new NumberTickUnitSource();

	private static double width(FontMetrics metrics, TickUnit unit, double lower, double upper,
			Map<String, Integer> measured) {
		String low = unit.valueToString(lower);
		String high = unit.valueToString(upper);
		measured.put(low, metrics.stringWidth(low));
		measured.put(high, metrics.stringWidth(high));
		return 8 + Math.max(measured.get(low), measured.get(high));
	}

	/** The rule QtRocket ports: NumberAxis.selectHorizontalAutoTickUnit() and selectVerticalAutoTickUnit(). */
	private static double rule(boolean horizontal, FontMetrics metrics, double lineHeight, double lower, double upper,
			double pixels, Map<String, Integer> measured) {
		double length = upper - lower;
		TickUnit unit = new NumberTickUnit(1.0, new DecimalFormat("0"));
		if (horizontal) {
			int count = (int) (length / 1.0);
			if (count < 3 || count > 40) {
				unit = UNITS.getCeilingTickUnit(length / 10);
			}
		}
		TickUnit first = UNITS.getCeilingTickUnit(unit);
		double label = horizontal ? width(metrics, first, lower, upper, measured) : 4 + lineHeight;
		double guess = label / (first.getSize() * pixels / length) * first.getSize();
		TickUnit second = UNITS.getCeilingTickUnit(guess);
		label = horizontal ? width(metrics, second, lower, upper, measured) : 4 + lineHeight;
		if (label > second.getSize() * pixels / length) {
			second = UNITS.getLargerTickUnit(second);
		}
		return second.getSize();
	}

	private static void axis(Graphics2D g, Font font, boolean horizontal, double lower, double upper, double pixels) {
		NumberAxis axis = new NumberAxis("x");
		axis.setTickLabelFont(font);
		axis.setRange(lower, upper);
		Rectangle2D area = horizontal ? new Rectangle2D.Double(100, 120, pixels, 560)
				: new Rectangle2D.Double(100, 120, 1200, pixels);
		StringBuilder texts = new StringBuilder();
		int count = 0;
		for (Object o : axis.refreshTicks(g, new AxisState(), area,
				horizontal ? RectangleEdge.BOTTOM : RectangleEdge.LEFT)) {
			NumberTick tick = (NumberTick) o;
			if (tick.getTickType() != TickType.MAJOR) {
				continue;
			}
			if (count++ < 60) {
				texts.append(texts.length() == 0 ? "" : "|").append(tick.getText());
			}
		}
		FontMetrics metrics = g.getFontMetrics(font);
		double lineHeight = font.getLineMetrics("123", g.getFontRenderContext()).getHeight();
		Map<String, Integer> measured = new LinkedHashMap<>();
		double unit = axis.getTickUnit().getSize();
		double rule = rule(horizontal, metrics, lineHeight, lower, upper, pixels, measured);
		if (unit != rule) {
			throw new IllegalStateException("the rule gives " + rule + ", NumberAxis " + unit);
		}
		StringBuilder measures = new StringBuilder();
		if (horizontal) {
			measured.forEach((text, w) -> measures.append(measures.length() == 0 ? "" : "|").append(text).append('=')
					.append(w));
		} else {
			measures.append(lineHeight);
		}
		System.out.println("axis " + (horizontal ? "H " : "V ") + lower + " " + upper + " px=" + pixels + " unit="
				+ unit + " ticks=" + count + " [" + texts + "] measured=[" + measures + "]");
	}

	private static String stroke(BasicStroke s) {
		return "width=" + s.getLineWidth() + " cap=" + s.getEndCap() + " join=" + s.getLineJoin() + " miter="
				+ s.getMiterLimit();
	}

	public static void main(String[] args) throws Exception {
		Font font = Font.createFont(Font.TRUETYPE_FONT,
				new File(System.getProperty("qtrocket.repo"), "data/fonts/dejavu/DejaVuSans.ttf")).deriveFont(22f);
		for (double size : new double[] {3e-7, 1.1e-5, 0.00013, 0.0021, 0.013, 0.13, 0.5, 0.7, 1, 3, 7, 12, 400, 3000,
				2.1e5, 3e6, 3e7, 3e9}) {
			TickUnit unit = UNITS.getCeilingTickUnit(size);
			System.out.println("unit " + size + " ceiling=" + unit.getSize() + " larger="
					+ UNITS.getLargerTickUnit(unit).getSize() + " texts=[" + unit.valueToString(unit.getSize() * 3) + "|"
					+ unit.valueToString(-1234.5678) + "]");
		}
		BufferedImage image = new BufferedImage(1400, 820, BufferedImage.TYPE_INT_ARGB);
		Graphics2D g = image.createGraphics();
		g.setRenderingHint(RenderingHints.KEY_ANTIALIASING, RenderingHints.VALUE_ANTIALIAS_ON);
		double[][] ranges = {{-120, 130}, {0, 45}, {97.2, 103.9}, {0, 1.05}, {0, 2.1}, {0, 3}, {0, 12}, {0, 40.5},
				{0, 41.5}, {-0.004, 0.0061}, {2.5e-5, 9.1e-5}, {-1234.5, 8765.4}, {0, 99999}, {1.2e5, 1.9e6},
				{-3e7, 8e7}, {131.691291, 131.691545}, {131.69, 131.69000001}};
		for (double[] range : ranges) {
			axis(g, font, true, range[0], range[1], 1220);
			axis(g, font, false, range[0], range[1], 520);
		}
		axis(g, font, true, -57.3, 88.8, 310);
		axis(g, font, false, -57.3, 88.8, 95);
		// More than 500 ticks: none.
		axis(g, font, true, 0, 100, 100000);
		axis(g, font, false, 0, 100, 100000);
		BoxAndWhiskerRenderer renderer = new BoxAndWhiskerRenderer();
		renderer.setSeriesOutlineStroke(0, new BasicStroke(2.4f));
		renderer.setUseOutlinePaintForWhiskers(true);
		System.out.println("stroke item " + stroke((BasicStroke) renderer.getItemStroke(0, 0)));
		System.out.println("stroke outline " + stroke((BasicStroke) renderer.getItemOutlineStroke(0, 0)));
		g.dispose();
	}
}
