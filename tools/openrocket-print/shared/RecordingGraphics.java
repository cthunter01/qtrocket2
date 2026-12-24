package printgoldens;

import java.awt.BasicStroke;
import java.awt.Color;
import java.awt.Composite;
import java.awt.Font;
import java.awt.FontMetrics;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.GraphicsConfiguration;
import java.awt.Image;
import java.awt.Paint;
import java.awt.Polygon;
import java.awt.Rectangle;
import java.awt.RenderingHints;
import java.awt.Shape;
import java.awt.Stroke;
import java.awt.font.FontRenderContext;
import java.awt.font.GlyphVector;
import java.awt.geom.AffineTransform;
import java.awt.geom.Line2D;
import java.awt.geom.PathIterator;
import java.awt.image.BufferedImage;
import java.awt.image.BufferedImageOp;
import java.awt.image.ImageObserver;
import java.awt.image.RenderedImage;
import java.awt.image.renderable.RenderableImage;
import java.text.AttributedCharacterIterator;
import java.util.List;
import java.util.Map;

/**
 * A Graphics2D that draws nothing and records every drawing call, one line each, with the current transform applied:
 * the device coordinates (PDF points, y down from the page's top left corner) that OpenRocket's PdfGraphics2D receives.
 * It is the print-templates scout's RecordingGraphics (the scouting run of Milestone 8), at full precision:
 * <pre>
 *   draw w=1.0 cap=2 join=0 miter=10.0 color=0,0,0 wind=NON_ZERO : M 0.5669,283.4643 L ... Z
 *   draw w=1.0 cap=0 join=0 miter=10.0 dash=[4.0]@0.0 color=0,0,0 wind=NON_ZERO : M 0.0,35.0 L 35.0,0.0 ...
 *   fill w=1.0 cap=2 join=0 miter=10.0 color=192,192,192 wind=NON_ZERO : M 65.19,32.59 C 65.19,50.60 ... Z
 *   line w=1.0 cap=2 join=0 miter=10.0 color=0,0,0 wind=NON_ZERO : M 27.0,32.0 L 37.0,32.0
 *   text "in  cm" at 6.0,40.0 align=LEFT/BASELINE rad=0.0 font=sanserif/0/10.0 color=0,0,0
 * </pre>
 * draw (Graphics2D.draw()), line (Graphics.drawLine()) and drawPolygon outline a shape with the stroke; fill,
 * fillPolygon and fillRect fill it (the stroke is written but is not the fill's) by the shape's winding rule (wind);
 * the path's segments come from the shape's path iterator with the transform (M, L, Q, C, Z). Every number is Double.toString() of the double (a
 * float's value widened), which reads back as the same double. A text gives its string, where it is drawn, its
 * rotation in radians (StrictMath.atan2 of the transform's shear and scale) and its font's name, style and size. A
 * text that Java places by its font's metrics (the fin marking guide's "Front", FinMarkingGuide.drawFrontIndication():
 * drawString(text, x - stringWidth - 3, y + height / 2 - 3)) is written at the anchor Java measured it from, (x - 3,
 * y - 3), with align=RIGHT/HALF_LINE_BELOW, so that the data do not depend on the fonts of the machine that made
 * them; every other text is at its own position, align=LEFT/BASELINE.
 */
public class RecordingGraphics extends Graphics2D {
	static final BufferedImage METRICS_IMAGE = new BufferedImage(4, 4, BufferedImage.TYPE_INT_ARGB);

	final List<String> out;
	AffineTransform transform;
	Stroke stroke = new BasicStroke(1.0f);
	Paint paint = Color.BLACK;
	Color background = Color.WHITE;
	Font font = new Font("sanserif", Font.PLAIN, 12);
	Shape clip;
	RenderingHints hints = new RenderingHints(null);

	public RecordingGraphics(List<String> out) {
		this.out = out;
		this.transform = new AffineTransform();
	}

	/**
	 * A recorder for JComponent.print(): as OpenRocket's PdfGraphics2D, which starts with the page as its clip, it has a
	 * clip (one that holds every point), so that JComponent.paint() sets none.
	 */
	public static RecordingGraphics forPrint(List<String> out) {
		RecordingGraphics g = new RecordingGraphics(out);
		g.clip = new Rectangle(Integer.MIN_VALUE / 2, Integer.MIN_VALUE / 2, Integer.MAX_VALUE, Integer.MAX_VALUE);
		return g;
	}

	RecordingGraphics(RecordingGraphics o) {
		this.out = o.out;
		this.transform = new AffineTransform(o.transform);
		this.stroke = o.stroke;
		this.paint = o.paint;
		this.background = o.background;
		this.font = o.font;
		this.clip = o.clip;
	}

	/** A number as the lines write it: Double.toString(). */
	public static String num(double v) {
		return Double.toString(v);
	}

	String style() {
		StringBuilder b = new StringBuilder();
		if (!(stroke instanceof BasicStroke bs)) {
			throw new IllegalStateException("not a BasicStroke: " + stroke);
		}
		b.append("w=").append(num(bs.getLineWidth()));
		b.append(" cap=").append(bs.getEndCap()).append(" join=").append(bs.getLineJoin());
		b.append(" miter=").append(num(bs.getMiterLimit()));
		if (bs.getDashArray() != null) {
			b.append(" dash=[");
			for (int i = 0; i < bs.getDashArray().length; i++) {
				b.append(i == 0 ? "" : ",").append(num(bs.getDashArray()[i]));
			}
			b.append("]@").append(num(bs.getDashPhase()));
		}
		b.append(" color=").append(colorText(paint));
		return b.toString();
	}

	static String colorText(Paint p) {
		if (!(p instanceof Color c)) {
			throw new IllegalStateException("not a Color: " + p);
		}
		return c.getRed() + "," + c.getGreen() + "," + c.getBlue() + (c.getAlpha() != 255 ? "," + c.getAlpha() : "");
	}

	static String segments(Shape s, AffineTransform t) {
		StringBuilder b = new StringBuilder();
		PathIterator it = s.getPathIterator(t);
		double[] c = new double[6];
		while (!it.isDone()) {
			int type = it.currentSegment(c);
			switch (type) {
			case PathIterator.SEG_MOVETO:
				b.append(" M ").append(num(c[0])).append(',').append(num(c[1]));
				break;
			case PathIterator.SEG_LINETO:
				b.append(" L ").append(num(c[0])).append(',').append(num(c[1]));
				break;
			case PathIterator.SEG_QUADTO:
				b.append(" Q ").append(num(c[0])).append(',').append(num(c[1])).append(' ').append(num(c[2]))
						.append(',').append(num(c[3]));
				break;
			case PathIterator.SEG_CUBICTO:
				b.append(" C ").append(num(c[0])).append(',').append(num(c[1])).append(' ').append(num(c[2]))
						.append(',').append(num(c[3])).append(' ').append(num(c[4])).append(',').append(num(c[5]));
				break;
			case PathIterator.SEG_CLOSE:
				b.append(" Z");
				break;
			default:
				throw new IllegalStateException("segment type " + type);
			}
			it.next();
		}
		return b.toString();
	}

	/** The line of a call that draws or fills {@code s}. */
	private String shapeLine(String call, Shape s) {
		String wind = switch (s.getPathIterator(transform).getWindingRule()) {
		case PathIterator.WIND_EVEN_ODD -> "EVEN_ODD";
		case PathIterator.WIND_NON_ZERO -> "NON_ZERO";
		default -> throw new IllegalStateException("winding rule");
		};
		return call + " " + style() + " wind=" + wind + " :" + segments(s, transform);
	}

	@Override
	public void draw(Shape s) {
		out.add(shapeLine("draw", s));
	}

	@Override
	public void fill(Shape s) {
		out.add(shapeLine("fill", s));
	}

	@Override
	public void drawLine(int x1, int y1, int x2, int y2) {
		out.add(shapeLine("line", new Line2D.Double(x1, y1, x2, y2)));
	}

	@Override
	public void fillPolygon(int[] xPoints, int[] yPoints, int nPoints) {
		out.add(shapeLine("fillPolygon", new Polygon(xPoints, yPoints, nPoints)));
	}

	@Override
	public void drawPolygon(int[] xPoints, int[] yPoints, int nPoints) {
		out.add(shapeLine("drawPolygon", new Polygon(xPoints, yPoints, nPoints)));
	}

	@Override
	public void fillRect(int x, int y, int width, int height) {
		out.add(shapeLine("fillRect", new Rectangle(x, y, width, height)));
	}

	@Override
	public void drawPolyline(int[] xPoints, int[] yPoints, int nPoints) {
		throw unrecorded("drawPolyline");
	}

	@Override
	public void drawString(String str, int x, int y) {
		drawString(str, (float) x, (float) y);
	}

	@Override
	public void drawString(String str, float x, float y) {
		boolean measured = StackWalker.getInstance()
				.walk(frames -> frames.anyMatch(f -> f.getMethodName().equals("drawFrontIndication")));
		double[] p = { x, y };
		String align = "LEFT/BASELINE";
		if (measured) {
			// FinMarkingGuide.drawFrontIndication(): drawString(text, anchorX - stringWidth - 3, anchorY +
			// height / 2 - 3) with the int metrics: the anchor less 3 in both directions.
			FontMetrics fm = getFontMetrics(font);
			p[0] = (int) x + fm.stringWidth(str);
			p[1] = (int) y - fm.getHeight() / 2;
			align = "RIGHT/HALF_LINE_BELOW";
		}
		transform.transform(p, 0, p, 0, 1);
		double angle = StrictMath.atan2(transform.getShearY(), transform.getScaleX());
		out.add("text \"" + str + "\" at " + num(p[0]) + "," + num(p[1]) + " align=" + align + " rad=" + num(angle)
				+ " font=" + font.getName() + "/" + font.getStyle() + "/" + num(font.getSize2D()) + " color="
				+ colorText(paint));
	}

	private static IllegalStateException unrecorded(String call) {
		return new IllegalStateException("a drawing call the data do not record: " + call);
	}

	@Override
	public void drawString(AttributedCharacterIterator iterator, int x, int y) {
		throw unrecorded("drawString(AttributedCharacterIterator)");
	}

	@Override
	public void drawString(AttributedCharacterIterator iterator, float x, float y) {
		throw unrecorded("drawString(AttributedCharacterIterator)");
	}

	@Override
	public void drawGlyphVector(GlyphVector g, float x, float y) {
		throw unrecorded("drawGlyphVector");
	}

	@Override
	public boolean drawImage(Image img, AffineTransform xform, ImageObserver obs) {
		throw unrecorded("drawImage");
	}

	@Override
	public void drawImage(BufferedImage img, BufferedImageOp op, int x, int y) {
		throw unrecorded("drawImage");
	}

	@Override
	public void drawRenderedImage(RenderedImage img, AffineTransform xform) {
		throw unrecorded("drawRenderedImage");
	}

	@Override
	public void drawRenderableImage(RenderableImage img, AffineTransform xform) {
		throw unrecorded("drawRenderableImage");
	}

	@Override
	public boolean drawImage(Image img, int x, int y, ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean drawImage(Image img, int x, int y, int width, int height, ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean drawImage(Image img, int x, int y, Color bgcolor, ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean drawImage(Image img, int x, int y, int width, int height, Color bgcolor, ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean drawImage(Image img, int dx1, int dy1, int dx2, int dy2, int sx1, int sy1, int sx2, int sy2,
			ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean drawImage(Image img, int dx1, int dy1, int dx2, int dy2, int sx1, int sy1, int sx2, int sy2,
			Color bgcolor, ImageObserver observer) {
		throw unrecorded("drawImage");
	}

	@Override
	public boolean hit(Rectangle rect, Shape s, boolean onStroke) {
		return false;
	}

	@Override
	public GraphicsConfiguration getDeviceConfiguration() {
		return null;
	}

	@Override
	public void setComposite(Composite comp) {
	}

	@Override
	public void setPaint(Paint paint) {
		this.paint = paint;
	}

	@Override
	public void setStroke(Stroke s) {
		this.stroke = s;
	}

	@Override
	public void setRenderingHint(RenderingHints.Key hintKey, Object hintValue) {
		hints.put(hintKey, hintValue);
	}

	@Override
	public Object getRenderingHint(RenderingHints.Key hintKey) {
		return hints.get(hintKey);
	}

	@Override
	public void setRenderingHints(Map<?, ?> h) {
	}

	@Override
	public void addRenderingHints(Map<?, ?> h) {
	}

	@Override
	public RenderingHints getRenderingHints() {
		return hints;
	}

	@Override
	public void translate(int x, int y) {
		transform.translate(x, y);
	}

	@Override
	public void translate(double tx, double ty) {
		transform.translate(tx, ty);
	}

	@Override
	public void rotate(double theta) {
		transform.rotate(theta);
	}

	@Override
	public void rotate(double theta, double x, double y) {
		transform.rotate(theta, x, y);
	}

	@Override
	public void scale(double sx, double sy) {
		transform.scale(sx, sy);
	}

	@Override
	public void shear(double shx, double shy) {
		transform.shear(shx, shy);
	}

	@Override
	public void transform(AffineTransform tx) {
		transform.concatenate(tx);
	}

	@Override
	public void setTransform(AffineTransform tx) {
		transform = new AffineTransform(tx);
	}

	@Override
	public AffineTransform getTransform() {
		return new AffineTransform(transform);
	}

	@Override
	public Paint getPaint() {
		return paint;
	}

	@Override
	public Composite getComposite() {
		return null;
	}

	@Override
	public void setBackground(Color color) {
		background = color;
	}

	@Override
	public Color getBackground() {
		return background;
	}

	@Override
	public Stroke getStroke() {
		return stroke;
	}

	@Override
	public void clip(Shape s) {
		throw unrecorded("clip");
	}

	@Override
	public FontRenderContext getFontRenderContext() {
		return METRICS_IMAGE.createGraphics().getFontRenderContext();
	}

	@Override
	public Graphics create() {
		return new RecordingGraphics(this);
	}

	@Override
	public Color getColor() {
		return paint instanceof Color ? (Color) paint : null;
	}

	@Override
	public void setColor(Color c) {
		paint = c;
	}

	@Override
	public void setPaintMode() {
	}

	@Override
	public void setXORMode(Color c1) {
	}

	@Override
	public Font getFont() {
		return font;
	}

	@Override
	public void setFont(Font font) {
		this.font = font;
	}

	@Override
	public FontMetrics getFontMetrics(Font f) {
		Graphics2D g = METRICS_IMAGE.createGraphics();
		FontMetrics fm = g.getFontMetrics(f);
		g.dispose();
		return fm;
	}

	@Override
	public Rectangle getClipBounds() {
		return clip == null ? null : clip.getBounds();
	}

	@Override
	public void clipRect(int x, int y, int width, int height) {
		throw unrecorded("clipRect");
	}

	@Override
	public void setClip(int x, int y, int width, int height) {
		throw unrecorded("setClip");
	}

	@Override
	public Shape getClip() {
		return clip;
	}

	@Override
	public void setClip(Shape clip) {
		this.clip = clip;
	}

	@Override
	public void copyArea(int x, int y, int width, int height, int dx, int dy) {
		throw unrecorded("copyArea");
	}

	@Override
	public void clearRect(int x, int y, int width, int height) {
		throw unrecorded("clearRect");
	}

	@Override
	public void drawRoundRect(int x, int y, int width, int height, int arcWidth, int arcHeight) {
		throw unrecorded("drawRoundRect");
	}

	@Override
	public void fillRoundRect(int x, int y, int width, int height, int arcWidth, int arcHeight) {
		throw unrecorded("fillRoundRect");
	}

	@Override
	public void drawOval(int x, int y, int width, int height) {
		throw unrecorded("drawOval");
	}

	@Override
	public void fillOval(int x, int y, int width, int height) {
		throw unrecorded("fillOval");
	}

	@Override
	public void drawArc(int x, int y, int width, int height, int startAngle, int arcAngle) {
		throw unrecorded("drawArc");
	}

	@Override
	public void fillArc(int x, int y, int width, int height, int startAngle, int arcAngle) {
		throw unrecorded("fillArc");
	}

	@Override
	public void dispose() {
	}
}
