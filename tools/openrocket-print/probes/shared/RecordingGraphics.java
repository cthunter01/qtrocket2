package probe;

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
 * A Graphics2D that draws nothing and records every draw/fill/text call with the current transform applied (the
 * device coordinates: points, y down, as PdfGraphics2D receives them), the stroke and the colour: the print-templates
 * scout's recorder of the Milestone 8 scouting, in its notation (every number with at most 4 decimals, or
 * Double.toString with -Dprobe.full), which tests/core/print/PrintItemTranscript.h reads. A text is written with its
 * AWT metrics (awtWidth, awtHeight), which depend on the machine's fonts. The family print-templates records with
 * its own recorder at full precision (../shared/RecordingGraphics.java).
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

	RecordingGraphics(RecordingGraphics o) {
		this.out = o.out;
		this.transform = new AffineTransform(o.transform);
		this.stroke = o.stroke;
		this.paint = o.paint;
		this.background = o.background;
		this.font = o.font;
		this.clip = o.clip;
	}

	static final boolean FULL = System.getProperty("probe.full") != null;

	static String num(double v) {
		if (FULL) {
			return Double.toString(v);
		}
		if (v == Math.rint(v) && Math.abs(v) < 1e15) {
			return Long.toString((long) v);
		}
		String s = String.format(java.util.Locale.ROOT, "%.4f", v);
		s = s.replaceAll("0+$", "");
		if (s.endsWith(".")) {
			s = s.substring(0, s.length() - 1);
		}
		return s.equals("-0") ? "0" : s;
	}

	String style() {
		StringBuilder b = new StringBuilder();
		if (stroke instanceof BasicStroke) {
			BasicStroke bs = (BasicStroke) stroke;
			b.append("w=").append(num(bs.getLineWidth()));
			b.append(" cap=").append(bs.getEndCap()).append(" join=").append(bs.getLineJoin());
			if (bs.getDashArray() != null) {
				b.append(" dash=[");
				for (int i = 0; i < bs.getDashArray().length; i++) {
					b.append(i == 0 ? "" : ",").append(num(bs.getDashArray()[i]));
				}
				b.append("]@").append(num(bs.getDashPhase()));
			}
		}
		b.append(" color=").append(colorText(paint));
		return b.toString();
	}

	static String colorText(Paint p) {
		if (p instanceof Color) {
			Color c = (Color) p;
			return c.getRed() + "," + c.getGreen() + "," + c.getBlue() + (c.getAlpha() != 255 ? "," + c.getAlpha() : "");
		}
		return String.valueOf(p);
	}

	static String segments(Shape s, AffineTransform t) {
		StringBuilder b = new StringBuilder();
		PathIterator it = s.getPathIterator(t);
		double[] c = new double[6];
		int n = 0;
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
			}
			n++;
			it.next();
		}
		return b.toString();
	}

	@Override
	public void draw(Shape s) {
		out.add("draw " + style() + " :" + segments(s, transform));
	}

	@Override
	public void fill(Shape s) {
		out.add("fill " + style() + " :" + segments(s, transform));
	}

	@Override
	public void drawLine(int x1, int y1, int x2, int y2) {
		out.add("line " + style() + " :" + segments(new Line2D.Double(x1, y1, x2, y2), transform));
	}

	@Override
	public void fillPolygon(int[] xPoints, int[] yPoints, int nPoints) {
		out.add("fillPolygon " + style() + " :" + segments(new Polygon(xPoints, yPoints, nPoints), transform));
	}

	@Override
	public void drawPolygon(int[] xPoints, int[] yPoints, int nPoints) {
		out.add("drawPolygon " + style() + " :" + segments(new Polygon(xPoints, yPoints, nPoints), transform));
	}

	@Override
	public void drawPolyline(int[] xPoints, int[] yPoints, int nPoints) {
		out.add("drawPolyline n=" + nPoints);
	}

	@Override
	public void drawString(String str, int x, int y) {
		drawString(str, (float) x, (float) y);
	}

	@Override
	public void drawString(String str, float x, float y) {
		double[] p = { x, y };
		transform.transform(p, 0, p, 0, 1);
		double angle = Math.toDegrees(Math.atan2(transform.getShearY(), transform.getScaleX()));
		FontMetrics fm = getFontMetrics(font);
		out.add("text \"" + str + "\" at " + num(p[0]) + "," + num(p[1]) + " rot=" + num(angle) + " font=" + font.getName()
				+ "/" + font.getStyle() + "/" + num(font.getSize2D()) + " awtWidth=" + fm.stringWidth(str) + " awtHeight="
				+ fm.getHeight() + " color=" + colorText(paint));
	}

	@Override
	public void drawString(AttributedCharacterIterator iterator, int x, int y) {
		out.add("textACI");
	}

	@Override
	public void drawString(AttributedCharacterIterator iterator, float x, float y) {
		out.add("textACI");
	}

	@Override
	public void drawGlyphVector(GlyphVector g, float x, float y) {
		out.add("glyphs");
	}

	@Override
	public boolean drawImage(Image img, AffineTransform xform, ImageObserver obs) {
		out.add("image");
		return true;
	}

	@Override
	public void drawImage(BufferedImage img, BufferedImageOp op, int x, int y) {
		out.add("image");
	}

	@Override
	public void drawRenderedImage(RenderedImage img, AffineTransform xform) {
		out.add("image");
	}

	@Override
	public void drawRenderableImage(RenderableImage img, AffineTransform xform) {
		out.add("image");
	}

	@Override
	public boolean drawImage(Image img, int x, int y, ImageObserver observer) {
		out.add("image at " + x + "," + y);
		return true;
	}

	@Override
	public boolean drawImage(Image img, int x, int y, int width, int height, ImageObserver observer) {
		out.add("image");
		return true;
	}

	@Override
	public boolean drawImage(Image img, int x, int y, Color bgcolor, ImageObserver observer) {
		out.add("image");
		return true;
	}

	@Override
	public boolean drawImage(Image img, int x, int y, int width, int height, Color bgcolor, ImageObserver observer) {
		out.add("image");
		return true;
	}

	@Override
	public boolean drawImage(Image img, int dx1, int dy1, int dx2, int dy2, int sx1, int sy1, int sx2, int sy2,
			ImageObserver observer) {
		out.add("image");
		return true;
	}

	@Override
	public boolean drawImage(Image img, int dx1, int dy1, int dx2, int dy2, int sx1, int sy1, int sx2, int sy2,
			Color bgcolor, ImageObserver observer) {
		out.add("image");
		return true;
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
		out.add("clip");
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
		out.add("clipRect " + x + "," + y + "," + width + "," + height);
	}

	@Override
	public void setClip(int x, int y, int width, int height) {
		out.add("setClip " + x + "," + y + "," + width + "," + height);
		clip = new Rectangle(x, y, width, height);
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
	}

	@Override
	public void fillRect(int x, int y, int width, int height) {
		out.add("fillRect " + style() + " :" + segments(new Rectangle(x, y, width, height), transform));
	}

	@Override
	public void clearRect(int x, int y, int width, int height) {
		out.add("clearRect " + x + "," + y + "," + width + "," + height);
	}

	@Override
	public void drawRoundRect(int x, int y, int width, int height, int arcWidth, int arcHeight) {
		out.add("roundRect");
	}

	@Override
	public void fillRoundRect(int x, int y, int width, int height, int arcWidth, int arcHeight) {
		out.add("roundRect");
	}

	@Override
	public void drawOval(int x, int y, int width, int height) {
		out.add("oval");
	}

	@Override
	public void fillOval(int x, int y, int width, int height) {
		out.add("oval");
	}

	@Override
	public void drawArc(int x, int y, int width, int height, int startAngle, int arcAngle) {
		out.add("arc");
	}

	@Override
	public void fillArc(int x, int y, int width, int height, int startAngle, int arcAngle) {
		out.add("arc");
	}

	@Override
	public void dispose() {
	}
}
