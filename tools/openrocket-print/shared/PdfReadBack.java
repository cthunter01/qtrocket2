package printgoldens;

import java.io.IOException;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

import com.itextpdf.text.BaseColor;
import com.itextpdf.text.Rectangle;
import com.itextpdf.text.pdf.PdfReader;
import com.itextpdf.text.pdf.parser.ExtRenderListener;
import com.itextpdf.text.pdf.parser.GraphicsState;
import com.itextpdf.text.pdf.parser.ImageRenderInfo;
import com.itextpdf.text.pdf.parser.Matrix;
import com.itextpdf.text.pdf.parser.Path;
import com.itextpdf.text.pdf.parser.PathConstructionRenderInfo;
import com.itextpdf.text.pdf.parser.PathPaintingRenderInfo;
import com.itextpdf.text.pdf.parser.PdfReaderContentParser;
import com.itextpdf.text.pdf.parser.TextRenderInfo;
import com.itextpdf.text.pdf.parser.Vector;

/**
 * A PDF read back: what iText 5.5.13.3 wrote on each page, through its own content parser, in the frame of QtRocket's
 * PrintItem (points, the origin at the top left corner of the page as it is shown, y down: for a page that is not
 * rotated the page's height minus the PDF's y; a landscape page of OpenRocket's is a portrait page with the entry
 * Rotate 90, PaperOrientation.LANDSCAPE, and is read back as it is shown, its header line ending " rotated=90"). One
 * line per thing drawn, in the order of the page's content:
 * <pre>
 *   text x=36.000 y=54.000 w=170.712 size=12.0 mode=2 stroke=0.400 color=0,0,0 "Monte Carlo analysis report"
 *   text x=39.000 y=77.000 w=17.328 size=6.0 mode=0 color=0,0,0 "row 0"
 *   line x1=36.000 y1=80.000 x2=287.040 y2=80.000 w=0.500 color=0,0,0
 *   path op=fill rule=1 w=1.000 color=255,255,255 : M 0.000,0.000 L 10.000,0.000 L 10.000,5.000 Z
 *   image x=98.500 y=44.000 w=100.000 h=150.000
 * </pre>
 * <ul>
 * <li><b>text</b>: a text run (one string of a show operator): where its baseline starts, its width as the parser
 * measures it from the font's widths in the PDF, the font size and the text render mode of the graphics state (0
 * fill; 2 fill and stroke, which is how iText draws a bold face of a font that has none, with the line width given as
 * stroke), the fill colour and the text, in which a quote, a backslash and every character outside printable ASCII
 * are written as {@code \}{@code uXXXX}. A run of blanks alone is left out: iText writes each paragraph spacing as a
 * blank run. A run that does not run to the right on the shown page ends with its direction, {@code angle=} in
 * degrees, clockwise on the page.</li>
 * <li><b>line</b>: a stroked path of one move and one line (a table's border): its ends, the line width and the
 * stroke colour.</li>
 * <li><b>path</b>: any other painted path, with the current transformation applied to its points (a rectangle as its
 * four corners): op is stroke, fill or fillstroke (with the winding rule: 1 non-zero, 2 even-odd), and clip for a
 * path that only clips.</li>
 * <li><b>image</b>: an image's box (the bounds of its corners): its top left corner and its size on the page.</li>
 * </ul>
 * Every number is written with three decimals (iText itself writes two into the PDF).
 */
public final class PdfReadBack {

	/** One page read back. */
	public static final class Page {
		/** The page's number, from 1. */
		public final int number;
		/** The size of the page as it is shown, in points. */
		public final float width;
		public final float height;
		/** The page's rotation in degrees, clockwise: 0, 90, 180 or 270. */
		public final int rotation;
		/** What is drawn on it, one line each (the class comment's notation). */
		public final List<String> lines = new ArrayList<>();

		/** The page's media box, as the content's coordinates see it. */
		private final Rectangle box;

		Page(int number, Rectangle box, int rotation) {
			this.number = number;
			this.box = box;
			this.rotation = rotation;
			boolean turned = rotation == 90 || rotation == 270;
			this.width = turned ? box.getHeight() : box.getWidth();
			this.height = turned ? box.getWidth() : box.getHeight();
		}

		/** The point (x, y) of the page's content on the page as it is shown: from its top left corner, y down. */
		float[] shown(float x, float y) {
			float fromLeft = x - box.getLeft();
			float fromBottom = y - box.getBottom();
			switch (rotation) {
				case 0:
					return new float[] {fromLeft, box.getHeight() - fromBottom};
				case 90:
					return new float[] {fromBottom, fromLeft};
				case 180:
					return new float[] {box.getWidth() - fromLeft, fromBottom};
				case 270:
					return new float[] {box.getHeight() - fromBottom, box.getWidth() - fromLeft};
				default:
					throw new IllegalStateException("a page rotated by " + rotation);
			}
		}
	}

	private PdfReadBack() {
	}

	/** The pages of {@code pdf}. */
	public static List<Page> pages(byte[] pdf) throws IOException {
		PdfReader reader = new PdfReader(pdf);
		try {
			PdfReaderContentParser parser = new PdfReaderContentParser(reader);
			List<Page> pages = new ArrayList<>();
			for (int number = 1; number <= reader.getNumberOfPages(); number++) {
				Page page = new Page(number, reader.getPageSize(number), reader.getPageRotation(number));
				parser.processContent(number, new Listener(page));
				pages.add(page);
			}
			return pages;
		} finally {
			reader.close();
		}
	}

	/**
	 * The transcript of {@code pdf}: for each page the line {@code -- page <number> <width>x<height>} (with
	 * {@code rotated=<degrees>} after it for a page with a rotation) and then its lines.
	 */
	public static List<String> transcript(byte[] pdf) throws IOException {
		List<String> out = new ArrayList<>();
		for (Page page : pages(pdf)) {
			out.add(String.format(Locale.ROOT, "-- page %d %.3fx%.3f%s", page.number, page.width, page.height,
					page.rotation == 0 ? "" : " rotated=" + page.rotation));
			out.addAll(page.lines);
		}
		return out;
	}

	/** {@code text} with a quote, a backslash and everything outside printable ASCII as UTF-16 escapes. */
	public static String escape(String text) {
		StringBuilder sb = new StringBuilder(text.length() + 8);
		for (int i = 0; i < text.length(); i++) {
			char c = text.charAt(i);
			if (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') {
				sb.append(c);
			} else {
				sb.append(String.format(Locale.ROOT, "\\u%04X", (int) c));
			}
		}
		return sb.toString();
	}

	private static String color(BaseColor color) {
		if (color == null) {
			return "0,0,0";  // the PDF's initial colour, black
		}
		return color.getRed() + "," + color.getGreen() + "," + color.getBlue();
	}

	private static final class Listener implements ExtRenderListener {
		private static final Field TEXT_STATE = stateField(TextRenderInfo.class);
		private static final Field PATH_STATE = stateField(PathPaintingRenderInfo.class);

		private final Page page;
		/** The current path's segments, with the transformation applied. */
		private final List<String> path = new ArrayList<>();
		private final List<float[]> pathPoints = new ArrayList<>();
		private int moves;
		private int lines;
		private int others;
		private boolean clip;

		Listener(Page page) {
			this.page = page;
		}

		private static Field stateField(Class<?> type) {
			try {
				Field field = type.getDeclaredField("gs");
				field.setAccessible(true);
				return field;
			} catch (ReflectiveOperationException e) {
				throw new IllegalStateException("iText's " + type.getSimpleName() + " has no field gs", e);
			}
		}

		private static GraphicsState state(Field field, Object info) {
			try {
				return (GraphicsState) field.get(info);
			} catch (IllegalAccessException e) {
				throw new IllegalStateException(e);
			}
		}

		@Override
		public void beginTextBlock() {
		}

		@Override
		public void endTextBlock() {
		}

		@Override
		public void renderText(TextRenderInfo info) {
			String text = info.getText();
			if (text.trim().isEmpty()) {
				return;
			}
			Vector baselineStart = info.getBaseline().getStartPoint();
			Vector baselineEnd = info.getBaseline().getEndPoint();
			float[] start = page.shown(baselineStart.get(Vector.I1), baselineStart.get(Vector.I2));
			float[] end = page.shown(baselineEnd.get(Vector.I1), baselineEnd.get(Vector.I2));
			float dx = end[0] - start[0];
			float dy = end[1] - start[1];
			boolean toTheRight = Math.abs(dy) < 0.0005f && dx >= 0;
			float width = toTheRight ? dx : (float) Math.hypot(dx, dy);
			String angle = toTheRight ? "" : String.format(Locale.ROOT, " angle=%.3f", Math.toDegrees(Math.atan2(dy, dx)));
			GraphicsState gs = state(TEXT_STATE, info);
			int mode = info.getTextRenderMode();
			String stroke = mode == 0 ? "" : String.format(Locale.ROOT, " stroke=%.3f", gs.getLineWidth());
			page.lines.add(String.format(Locale.ROOT, "text x=%.3f y=%.3f w=%.3f size=%s mode=%d%s color=%s \"%s\"%s",
					start[0], start[1], width, Float.toString(gs.getFontSize()), mode, stroke,
					color(info.getFillColor()), escape(text), angle));
		}

		@Override
		public void renderImage(ImageRenderInfo info) {
			// The image is the unit square under its transformation.
			Matrix m = info.getImageCTM();
			float left = Float.POSITIVE_INFINITY;
			float top = Float.POSITIVE_INFINITY;
			float right = Float.NEGATIVE_INFINITY;
			float bottom = Float.NEGATIVE_INFINITY;
			for (float[] corner : new float[][] {{0, 0}, {1, 0}, {1, 1}, {0, 1}}) {
				Vector v = new Vector(corner[0], corner[1], 1).cross(m);
				float[] p = page.shown(v.get(Vector.I1), v.get(Vector.I2));
				left = Math.min(left, p[0]);
				right = Math.max(right, p[0]);
				top = Math.min(top, p[1]);
				bottom = Math.max(bottom, p[1]);
			}
			page.lines.add(String.format(Locale.ROOT, "image x=%.3f y=%.3f w=%.3f h=%.3f", left, top, right - left,
					bottom - top));
		}

		private void point(StringBuilder sb, Matrix ctm, float x, float y) {
			Vector v = new Vector(x, y, 1).cross(ctm);
			float[] p = page.shown(v.get(Vector.I1), v.get(Vector.I2));
			pathPoints.add(p);
			sb.append(String.format(Locale.ROOT, " %.3f,%.3f", p[0], p[1]));
		}

		@Override
		public void modifyPath(PathConstructionRenderInfo info) {
			List<Float> data = info.getSegmentData();
			Matrix ctm = info.getCtm();
			StringBuilder sb = new StringBuilder();
			switch (info.getOperation()) {
				case PathConstructionRenderInfo.MOVETO:
					sb.append('M');
					point(sb, ctm, data.get(0), data.get(1));
					moves++;
					break;
				case PathConstructionRenderInfo.LINETO:
					sb.append('L');
					point(sb, ctm, data.get(0), data.get(1));
					lines++;
					break;
				case PathConstructionRenderInfo.CURVE_123:
					sb.append('C');
					point(sb, ctm, data.get(0), data.get(1));
					point(sb, ctm, data.get(2), data.get(3));
					point(sb, ctm, data.get(4), data.get(5));
					others++;
					break;
				case PathConstructionRenderInfo.CURVE_23:
					sb.append('V');
					point(sb, ctm, data.get(0), data.get(1));
					point(sb, ctm, data.get(2), data.get(3));
					others++;
					break;
				case PathConstructionRenderInfo.CURVE_13:
					sb.append('Y');
					point(sb, ctm, data.get(0), data.get(1));
					point(sb, ctm, data.get(2), data.get(3));
					others++;
					break;
				case PathConstructionRenderInfo.CLOSE:
					sb.append('Z');
					others++;
					break;
				case PathConstructionRenderInfo.RECT: {
					float x = data.get(0);
					float y = data.get(1);
					float w = data.get(2);
					float h = data.get(3);
					sb.append('M');
					point(sb, ctm, x, y);
					sb.append(" L");
					point(sb, ctm, x + w, y);
					sb.append(" L");
					point(sb, ctm, x + w, y + h);
					sb.append(" L");
					point(sb, ctm, x, y + h);
					sb.append(" Z");
					others++;
					break;
				}
				default:
					throw new IllegalStateException("unknown path operation " + info.getOperation());
			}
			path.add(sb.toString());
		}

		@Override
		public Path renderPath(PathPaintingRenderInfo info) {
			GraphicsState gs = state(PATH_STATE, info);
			int operation = info.getOperation();
			boolean stroke = (operation & PathPaintingRenderInfo.STROKE) != 0;
			boolean fill = (operation & PathPaintingRenderInfo.FILL) != 0;
			if (stroke && !fill && !clip && moves == 1 && lines == 1 && others == 0) {
				float[] a = pathPoints.get(0);
				float[] b = pathPoints.get(1);
				page.lines.add(String.format(Locale.ROOT, "line x1=%.3f y1=%.3f x2=%.3f y2=%.3f w=%.3f color=%s",
						a[0], a[1], b[0], b[1], info.getLineWidth(), color(gs.getStrokeColor())));
			} else if (stroke || fill || clip) {
				String op = stroke && fill ? "fillstroke" : stroke ? "stroke" : fill ? "fill" : "clip";
				BaseColor color = fill ? gs.getFillColor() : gs.getStrokeColor();
				page.lines.add(String.format(Locale.ROOT, "path op=%s%s rule=%d w=%.3f color=%s : %s", op,
						clip && (stroke || fill) ? "+clip" : "", info.getRule(), info.getLineWidth(), color(color),
						String.join(" ", path)));
			}
			path.clear();
			pathPoints.clear();
			moves = 0;
			lines = 0;
			others = 0;
			clip = false;
			return null;
		}

		@Override
		public void clipPath(int rule) {
			clip = true;
		}
	}
}
