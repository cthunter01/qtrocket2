package probe;

import java.awt.Color;
import java.io.File;
import java.nio.file.Files;

import info.openrocket.core.file.svg.export.SVGBuilder;
import info.openrocket.core.file.svg.export.SVGExportOptions;
import info.openrocket.core.util.Coordinate;
import info.openrocket.core.util.CoordinateIF;

/**
 * Milestone 8 run 1, part S1: what OpenRocket's SVGBuilder writes through the JDK 17 serializer (its
 * Transformer with OutputKeys.INDENT) and what SVGExportOptions holds, headless, which QtRocket's
 * SvgBuilderTests and SvgExportOptionsTests pin by hand. Every case is written with writeToFile() to a
 * temporary file, read back and printed byte for byte: printable ASCII as it is, a line feed as "\n" followed by
 * a new line, a carriage return as "\r" and any other byte as "\xNN". Its cases: an empty sheet, an empty label,
 * every element and its attributes, the numbers' rounding (a half, a negative zero, large values, NaN and the
 * infinities), the path text (no point, one, two, the closing "Z" within 1e-10 or not, the offsets), the
 * escaping of a label (every C0 control, DEL, every C1 control, the separators, noncharacters, supplementary
 * characters, the XML specials, CR and LF), a lone surrogate (which fails), the escaping of an attribute value
 * (through the text anchor), the anchors and the bounds they give, the origin, the stroke widths the bounds take,
 * finalizeSVG() before an element, a second write, and the label width of supplementary characters; then the
 * values of SVGExportOptions after each constructor and each with*().
 */
public class SvgBuilderProbe {

	static String cp(int... cps) {
		StringBuilder b = new StringBuilder();
		for (int c : cps) {
			b.appendCodePoint(c);
		}
		return b.toString();
	}

	static String written(SVGBuilder builder) throws Exception {
		File file = File.createTempFile("svg-builder", ".svg");
		try {
			builder.writeToFile(file);
			byte[] bytes = Files.readAllBytes(file.toPath());
			StringBuilder s = new StringBuilder();
			for (byte x : bytes) {
				int c = x & 0xff;
				if (c == '\n') {
					s.append("\\n\n");
				} else if (c == '\r') {
					s.append("\\r");
				} else if (c < 0x20 || c > 0x7e || c == '\\') {
					s.append(String.format("\\x%02x", c));
				} else {
					s.append((char) c);
				}
			}
			return "(" + bytes.length + " bytes)\n" + s;
		} finally {
			file.delete();
		}
	}

	static void dump(String title, SVGBuilder builder) {
		try {
			System.out.println("-- " + title + " " + written(builder));
		} catch (Exception e) {
			System.out.println("-- " + title + " FAILS: " + e.getClass().getName() + ": " + e.getMessage());
		}
	}

	static String color(Color c) {
		return c.getRed() + "," + c.getGreen() + "," + c.getBlue() + "," + c.getAlpha();
	}

	static void options(String title, SVGExportOptions o) {
		System.out.println("OPTIONS " + title + ": stroke " + color(o.getStrokeColor()) + " width "
				+ o.getStrokeWidthMm() + " crosshair " + o.isDrawCrosshair() + " " + color(o.getCrosshairColor())
				+ " size " + o.getCrosshairSizeMm() + " labels " + o.isShowLabels() + " " + color(o.getLabelColor())
				+ " spacing " + o.getPartSpacingM());
	}

	static CoordinateIF[] points(double... xy) {
		CoordinateIF[] result = new CoordinateIF[xy.length / 2];
		for (int i = 0; i < result.length; i++) {
			result[i] = new Coordinate(xy[2 * i], xy[2 * i + 1]);
		}
		return result;
	}

	public static void main(String[] args) throws Exception {
		dump("empty", new SVGBuilder());

		SVGBuilder b = new SVGBuilder();
		b.addText(0, 0, "", 3.0, null);
		dump("empty-label", b);

		b = new SVGBuilder();
		b.addPath(points(0.01, 0.02, 0.03, 0.02, 0.03, 0.04, 0.01, 0.02), null, Color.BLACK, 0.1);
		b.addPath(points(0.01, 0.02, 0.03, 0.02, 0.01, 0.02), new Color(10, 20, 30), new Color(40, 50, 60), 0.2,
				SVGBuilder.LineCap.ROUND);
		b.addPath(points(0.01, 0.02, 0.03, 0.02), 0.001, -0.002, null, new Color(1, 2, 3, 4), 0.3,
				SVGBuilder.LineCap.BUTT);
		b.addCircle(0.05, 0.06, 0.007, null, Color.BLACK, 0.1);
		b.addCircle(0.05, 0.06, 0.007, Color.BLUE, null, 0.4);
		b.addLine(0.01, 0.02, 0.03, 0.04, Color.RED, 0.1);
		b.addLine(0.01, 0.02, 0.03, 0.04, Color.RED, 0.1, SVGBuilder.LineCap.ROUND);
		b.addCrosshair(0.05, 0.06, 0.001, 0.002, Color.GRAY, 0.1);
		b.addAnnulus(0.05, 0.06, 0.005, 0.002, null, Color.BLACK, 0.1);
		b.addAnnulus(0.05, 0.06, 0.005, 0.0, null, Color.BLACK, 0.1);
		b.addText(0.05, 0.07, "Body tube", 3.0, new Color(0, 128, 0));
		b.addText(0.05, 0.08, "Fins", 2.5, null, "start");
		dump("elements", b);

		b = new SVGBuilder();
		b.addCircle(0.0015875, -0.0000005, 0.0000005, null, Color.BLACK, 1.5875);
		b.addCircle(-0.0, 1e17, 1e-3, Color.BLUE, null, 0.0005);
		b.addCircle(0.0020005, 123456.7890125, -1e-7, null, null, 2.0005);
		dump("numbers", b);

		b = new SVGBuilder();
		b.addLine(-0.0, -0.0, -0.0, -0.0, Color.BLACK, -0.0);
		dump("negative-zero", b);

		b = new SVGBuilder();
		b.addLine(-1e-7, -1e-7, 0.0, 0.0, Color.BLACK, 0.0);
		dump("negative-rounding-to-zero", b);

		b = new SVGBuilder();
		b.addLine(Double.NaN, 0.001, 0.002, Double.POSITIVE_INFINITY, Color.BLACK, Double.NaN);
		dump("nan-and-infinity", b);

		b = new SVGBuilder();
		b.addLine(Double.NaN, 0.001, Double.NaN, 0.002, Color.BLACK, 0.1);
		dump("nan-x-only", b);

		b = new SVGBuilder();
		b.addCircle(Double.NEGATIVE_INFINITY, 0.0, 0.001, null, Color.BLACK, Double.POSITIVE_INFINITY);
		dump("negative-infinity", b);

		b = new SVGBuilder();
		b.addPath(new CoordinateIF[0], null, Color.BLACK, 0.1);
		b.addPath(points(0.001, 0.002), null, Color.BLACK, 0.1);
		b.addPath(points(0.001, 0.002, 0.001, 0.002), null, Color.BLACK, 0.1);
		b.addPath(points(0.001, 0.002, 0.003, 0.002, 0.001 + 0.5e-10, 0.002 - 0.5e-10), null, Color.BLACK, 0.1);
		b.addPath(points(0.001, 0.002, 0.003, 0.002, 0.001 + 1e-10, 0.002), null, Color.BLACK, 0.1);
		b.addPath(points(0.001, 0.002, 0.003, 0.002, 0.001, 0.002 + 2e-10), null, Color.BLACK, 0.1);
		b.addPath(points(0, 0, 0.01, 0, 0, 0), 0.1, 0.2, null, Color.BLACK, 0.05);
		dump("paths", b);

		b = new SVGBuilder();
		StringBuilder t = new StringBuilder();
		for (int c = 0; c < 0x20; c++) {
			t.append('[').appendCodePoint(c).append(']');
		}
		for (int c = 0x7f; c <= 0xa0; c++) {
			t.append('{').appendCodePoint(c).append('}');
		}
		t.append(cp(0x2028, '|', 0x2029, '|', 0xd7ff, '|', 0xe000, '|', 0xfdd0, '|', 0xfffd, '|', 0xfffe, '|', 0xffff,
				'|', 0x10000, '|', 0x1f600, '|', 0x1fffe, '|', 0x10ffff, '|', '"', '\'', '&', '<', '>', '|', ']', ']',
				'>', '|', 0xe9, 0x4e2d));
		b.addText(0, 0, t.toString(), 3.0, null);
		dump("label-characters", b);

		b = new SVGBuilder();
		b.addText(0, 0, "cr\rlf\ncrlf\r\nend", 3.0, null);
		dump("label-line-breaks", b);

		b = new SVGBuilder();
		b.addText(0, 0, "  ", 3.0, null, "start");
		dump("label-blank", b);

		b = new SVGBuilder();
		b.addText(0, 0, "lone" + (char) 0xd800 + "x", 3.0, null);
		dump("label-lone-surrogate", b);

		b = new SVGBuilder();
		b.addText(0, 0, "a", 3.0, Color.RED, "q\"a'amp&lt<gt>tab\tlf\ncr\rnul" + (char) 1 + "sup" + cp(0x1f600) + "e"
				+ cp(0xe9));
		dump("attribute-escaping", b);

		b = new SVGBuilder();
		b.addText(0, 0, "a", 3.0, Color.RED, "del" + cp(0x7f, '|', 0x80, '|', 0x9f, '|', 0xa0, '|', 0xfffe, '|', 0xffff,
				'|', 0x2028, '|', 0x10000, '|', 0, '|', 0x1f));
		dump("attribute-controls", b);

		b = new SVGBuilder();
		b.addText(0, 0, "abc", 3.0, null, "");
		b.addText(0, 0.01, "abc", 3.0, null, null);
		b.addText(0, 0.02, "abc", 3.0, null, "start");
		b.addText(0, 0.03, "abc", 3.0, null, "end");
		b.addText(0, 0.04, "abc", 3.0, null, "middle");
		b.addText(0, 0.05, "abc", 3.0, null, "weird");
		dump("anchors", b);

		b = new SVGBuilder();
		b.addText(0, 0, "abcd", 3.0, null, "end");
		dump("anchor-end-bounds", b);

		b = new SVGBuilder();
		b.addText(0, 0, "abcd", 3.0, null, "middle");
		dump("anchor-middle-bounds", b);

		b = new SVGBuilder();
		b.addText(0, 0, "abcd", 3.0, null, "Middle");
		dump("anchor-other-bounds", b);

		b = new SVGBuilder();
		b.setOrigin(0.01, 0.02);
		b.translate(0.001, -0.002);
		System.out.println("ORIGIN " + b.getOriginX() + " " + b.getOriginY());
		b.addPath(points(0, 0, 0.01, 0, 0, 0), null, Color.BLACK, 0.1);
		b.addCircle(0, 0, 0.001, null, Color.BLACK, 0.1);
		b.addLine(0, 0, 0.001, 0.001, Color.BLACK, 0.1);
		b.addAnnulus(0, 0, 0.002, 0.001, null, Color.BLACK, 0.1);
		b.addText(0, 0, "o", 2.0, Color.BLACK);
		dump("origin", b);

		b = new SVGBuilder();
		b.addCircle(0, 0, 0.001, null, null, 5.0);
		b.addCircle(0, 0, 0.001, null, Color.BLACK, Double.NaN);
		b.addCircle(0, 0, 0.001, null, Color.BLACK, 0.2);
		b.addCircle(0, 0, 0.001, null, Color.BLACK, 0.1);
		b.addText(0, 0, "x", 3.0, Color.BLACK);
		dump("stroke-widths", b);

		b = new SVGBuilder();
		b.finalizeSVG();
		b.addCircle(0.05, 0.05, 0.001, null, Color.BLACK, 0.0);
		dump("finalize-before-elements", b);

		b = new SVGBuilder();
		b.addCircle(0.05, 0.05, 0.001, null, Color.BLACK, 0.1);
		String first = written(b);
		String second = written(b);
		System.out.println("WRITTEN TWICE " + (first.equals(second) ? "same" : "different"));
		b.addCircle(0.08, 0.05, 0.001, null, Color.BLACK, 0.1);
		dump("element-after-a-write", b);

		b = new SVGBuilder();
		b.addText(0, 0, cp(0x1f600, 0x1f600), 3.0, null, "start");
		dump("label-width-of-supplementary", b);

		options("(black, 0.1)", new SVGExportOptions(Color.BLACK, 0.1));
		options("(red, 0.2, false)", new SVGExportOptions(Color.RED, 0.2, false));
		options("(red, 0.2, true, gray)", new SVGExportOptions(Color.RED, 0.2, true, Color.GRAY));
		options("(red, 0.2, true, gray, 3.5, false)",
				new SVGExportOptions(Color.RED, 0.2, true, Color.GRAY, 3.5, false));
		options("(red, 0.2, true, gray, 3.5, false, blue)",
				new SVGExportOptions(Color.RED, 0.2, true, Color.GRAY, 3.5, false, Color.BLUE));
		options("(red, 0.2, true, gray, 3.5, false, blue, 0.02)",
				new SVGExportOptions(Color.RED, 0.2, true, Color.GRAY, 3.5, false, Color.BLUE, 0.02));
		SVGExportOptions base = new SVGExportOptions(Color.RED, 0.2, true, Color.GRAY, 3.5, false, Color.BLUE, 0.02);
		options("withStrokeColor(green)", base.withStrokeColor(Color.GREEN));
		options("withStrokeWidth(0.5)", base.withStrokeWidth(0.5));
		options("withDrawCrosshair(false)", base.withDrawCrosshair(false));
		options("withCrosshairColor(green)", base.withCrosshairColor(Color.GREEN));
		options("withCrosshairSize(4.0)", base.withCrosshairSize(4.0));
		options("withShowLabels(true)", base.withShowLabels(true));
		options("withLabelColor(green)", base.withLabelColor(Color.GREEN));
		options("withPartSpacing(0.0)", base.withPartSpacing(0.0));
		options("withStrokeColor(green) of (black, 0.1)", new SVGExportOptions(Color.BLACK, 0.1).withStrokeColor(Color.GREEN));
	}
}
