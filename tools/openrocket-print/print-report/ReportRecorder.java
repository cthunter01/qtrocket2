package printgoldens;

import java.awt.Graphics2D;
import java.awt.geom.Rectangle2D;
import java.io.ByteArrayOutputStream;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

import com.itextpdf.awt.FontMapper;
import com.itextpdf.awt.PdfGraphics2D;
import com.itextpdf.text.Document;
import com.itextpdf.text.DocumentException;
import com.itextpdf.text.Paragraph;
import com.itextpdf.text.Rectangle;
import com.itextpdf.text.pdf.PdfContentByte;
import com.itextpdf.text.pdf.PdfWriter;

import info.openrocket.core.motor.Motor;
import info.openrocket.core.rocketcomponent.AxialStage;
import info.openrocket.core.rocketcomponent.FlightConfiguration;
import info.openrocket.core.rocketcomponent.FlightConfigurationId;
import info.openrocket.core.rocketcomponent.Rocket;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.simulation.FlightData;
import info.openrocket.core.simulation.FlightDataBranch;
import info.openrocket.core.unit.UnitGroup;
import info.openrocket.swing.gui.figureelements.Caret;
import info.openrocket.swing.gui.figureelements.FigureElement;
import info.openrocket.swing.gui.figureelements.RocketInfo;
import info.openrocket.swing.gui.print.PrintFigure;

/**
 * What the copies of OpenRocket's reports (fixes.py: FixedDesignReport, FixedPartsDetailVisitorStrategy) tell the
 * generator while they write: the figure's numbers, the raw values behind the printed numbers and each icon's
 * component class. The copies call the static hooks; a hook does nothing unless a recorder was begun
 * ({@link #begin}), and none changes what the report writes.
 *
 * The one hook with a say is {@link #figureGraphics}: it gives the design report the Graphics2D its figure is
 * painted on, iText's PdfGraphics2D as in OpenRocket, or, when the recorder was begun with {@code recordDrawing},
 * a RecordingGraphics in the page's frame. PdfGraphics2D writes the figure's paths into the page's content in page
 * coordinates, where nothing tells a fin's edge from a table's border; with the recorder the page holds the tables'
 * lines alone and the figure's drawing calls are kept apart.
 */
public final class ReportRecorder {

	/** How near a decision of a fix may be to its tie before the generator refuses the case. */
	private static final double NEAR_TIE = 1e-6;
	private static final float NEAR_FIT = 0.05f;

	private static ReportRecorder current;

	private final float pageHeight;
	/** The figure's drawing calls (RecordingGraphics' lines, in the page's frame), or null: the figure is in the PDF. */
	private final List<String> drawing;
	/** The height of the Graphics2D the figure is painted on (its origin is that far above the page's foot). */
	private float graphicsHeight;
	/** Whether the figure's height limits its scale (the fix of the figure band). */
	private boolean heightLimited;

	private final Map<String, Object> figure = PrintJson.object();
	private final Map<String, Object> values = PrintJson.object();
	private final List<Object> configurations = PrintJson.array();
	private Map<String, Object> configuration;
	private Map<String, Object> stage;
	private final List<Map<String, Object>> icons = new ArrayList<>();
	/** The figure's box on the page (x, y, width, height), or null when the figure has no extent. */
	private double[] figureBox;

	private ReportRecorder(float pageHeight, boolean recordDrawing) {
		this.pageHeight = pageHeight;
		this.drawing = recordDrawing ? new ArrayList<>() : null;
	}

	/** Begins a recorder for a report on pages {@code pageHeight} points high; the hooks record into it. */
	static ReportRecorder begin(float pageHeight, boolean recordDrawing) {
		current = new ReportRecorder(pageHeight, recordDrawing);
		return current;
	}

	/** Ends the recording: the hooks do nothing again. */
	static void end() {
		current = null;
	}

	/** The figure's numbers (the family's README lists them), empty for a parts detail. */
	Map<String, Object> figure() {
		return figure;
	}

	/** The figure's drawing calls, or null. */
	List<String> drawing() {
		return drawing;
	}

	/** The figure's box on the page, or null. */
	double[] figureBox() {
		return figureBox;
	}

	/** The raw values of the design report. */
	Map<String, Object> values() {
		Map<String, Object> all = PrintJson.object();
		all.putAll(values);
		all.put("configurations", configurations);
		return all;
	}

	/**
	 * The icons, in the order the parts detail made them: component (the class's simple name), pixelWidth,
	 * pixelHeight.
	 */
	List<Map<String, Object>> icons() {
		return icons;
	}

	// ---- the hooks of FixedDesignReport ----

	/** The Graphics2D the figure is painted on. */
	public static Graphics2D figureGraphics(PdfContentByte canvas, float width, float height, FontMapper mapper) {
		ReportRecorder r = current;
		if (r != null) {
			r.graphicsHeight = height;
			if (r.drawing != null) {
				RecordingGraphics g = RecordingGraphics.forPrint(r.drawing);
				// Into the page's frame: the PdfGraphics2D's origin is its height above the page's foot.
				g.translate(0.0, (double) r.pageHeight - (double) height);
				return g;
			}
		}
		return new PdfGraphics2D(canvas, width, height, mapper);
	}

	/**
	 * The two scales of the fix of the figure band, the width's and the height's: the smaller one is taken, and a
	 * choice that the last bits of the arithmetic could turn is refused.
	 */
	public static void scales(double widthScale, double heightScale) {
		if (Math.abs(widthScale - heightScale) <= NEAR_TIE * Math.max(widthScale, heightScale)) {
			throw new IllegalStateException("the figure's scales " + widthScale + " and " + heightScale
					+ " are too near a tie: change the design");
		}
		ReportRecorder r = current;
		if (r != null) {
			r.heightLimited = heightScale < widthScale;
		}
	}

	/**
	 * A value OpenRocket casts to an int (the figure's height in points, the figure's origin in pixels): one that the
	 * last bits of the arithmetic could carry over an integer is refused. An exact 0 (an empty design's height, a
	 * rocket that starts at x = 0) is none.
	 */
	public static void cast(String name, double value) {
		if (current != null && value != 0.0 && Math.abs(value - Math.rint(value)) < NEAR_TIE) {
			throw new IllegalStateException(name + " is the int of " + value + ", too near a tie: change the design");
		}
	}

	/** The figure as it was painted: under translate(tx, ty) and scale(fudge), at {@code scale} pixels per metre. */
	public static void figurePainted(PrintFigure fig, double scale, int tx, int ty, double fudge, FigureElement cp,
			FigureElement cg) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		Rectangle2D bounds = fig.getDimensions();
		java.awt.Point origin = fig.getSubjectOrigin();
		// The casts of the figure's origin (AbstractScaleFigure.updateCanvasOrigin()).
		cast("the figure's width in pixels", bounds.getWidth() * scale);
		cast("the figure's height in pixels", bounds.getHeight() * scale);
		cast("the figure's left edge in pixels", bounds.getMinX() * scale);
		double offset = (double) r.pageHeight - (double) r.graphicsHeight;
		// Metres to the page (PrintItem's frame): translate(tx, ty + offset) scale(fudge) translate(origin)
		// scale(scale, -scale).
		double m00 = fudge * scale;
		double m11 = -fudge * scale;
		double m02 = tx + fudge * origin.x;
		double m12 = offset + ty + fudge * origin.y;
		r.figure.put("scale", scale);
		r.figure.put("heightLimited", r.heightLimited);
		r.figure.put("figureWidth", fig.getFigureWidth());
		r.figure.put("figureHeight", fig.getFigureHeight());
		r.figure.put("translation", PrintJson.list(tx, ty));
		r.figure.put("originPixels", PrintJson.list(origin.x, origin.y));
		r.figure.put("subjectBounds",
				PrintJson.list(bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight()));
		r.figure.put("graphicsOffsetY", offset);
		r.figure.put("transform", PrintJson.list(m00, 0.0, 0.0, m11, m02, m12));
		r.figure.put("cg", caret(cg));
		r.figure.put("cp", caret(cp));
		double width = m00 * bounds.getWidth();
		double height = -m11 * bounds.getHeight();
		if (width > 0 && height > 0 && Double.isFinite(width) && Double.isFinite(height)) {
			r.figureBox = new double[] { m02 + m00 * bounds.getMinX(), m12 + m11 * bounds.getMaxY(), width, height };
		}
	}

	private static List<Object> caret(FigureElement element) {
		Caret caret = (Caret) element;
		return PrintJson.list(caret.getX(), caret.getY());
	}

	/** What writeToDocument() makes of the figure. */
	public static void figureBand(int pageImageableWidth, int pageImageableHeight, int figHeightPts, int diagramHeight) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		r.figure.put("pageImageableWidth", pageImageableWidth);
		r.figure.put("pageImageableHeight", pageImageableHeight);
		r.figure.put("figHeightPts", figHeightPts);
		r.figure.put("diagramHeight", diagramHeight);
	}

	/**
	 * The decision of the fix of the figure band: the figure's bottom and the first data line, both below the
	 * Graphics2D's origin. A decision that the last bits of the arithmetic could turn is refused.
	 */
	public static void figureBottom(double figureBottom, int firstLine) {
		if (Math.abs(figureBottom - firstLine) < NEAR_TIE
				|| (firstLine < figureBottom && Math.abs(figureBottom - Math.rint(figureBottom)) < NEAR_TIE)) {
			throw new IllegalStateException("the figure's bottom " + figureBottom + " is too near a tie (first line "
					+ firstLine + "): change the design");
		}
		ReportRecorder r = current;
		if (r != null) {
			r.figure.put("figureBottom", figureBottom);
			r.figure.put("firstLine", firstLine);
		}
	}

	/** The raw values behind the six lines. */
	public static void design(Rocket rocket, FlightConfiguration configuration, RocketInfo text) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		double cg = number(text, "cg");
		double cp = number(text, "cp");
		r.values.put("stageCount", rocket.getStageCount());
		r.values.put("configurationStageCount", configuration.getStageCount());
		r.values.put("hasMotors", configuration.hasMotors());
		r.values.put("mass", text.getMassWithMotors());
		r.values.put("cg", cg);
		r.values.put("cp", cp);
		r.values.put("stability", cp - cg);
		r.values.put("stabilityPrimary", ((UnitGroup) field(text, "stabilityUnits")).getDefaultUnit().toUnit(cp - cg));
		r.values.put("stabilitySecondary",
				((UnitGroup) field(text, "secondaryStabilityUnits")).getDefaultUnit().toUnit(cp - cg));
	}

	private static Object field(Object object, String name) {
		try {
			Field f = object.getClass().getDeclaredField(name);
			f.setAccessible(true);
			return f.get(object);
		} catch (ReflectiveOperationException e) {
			throw new IllegalStateException("no field " + name + " in " + object.getClass().getName(), e);
		}
	}

	private static double number(Object object, String name) {
		return (Double) field(object, name);
	}

	/** The configuration whose table is made next. */
	public static void configuration(FlightConfigurationId id) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		r.configuration = PrintJson.object();
		r.configuration.put("id", id.key.toString());
		r.configuration.put("heading", null);
		r.configuration.put("flight", null);
		r.configuration.put("motors", PrintJson.array());
		r.configuration.put("total", null);
		r.configurations.add(r.configuration);
		r.stage = null;
	}

	/** The configuration's heading. */
	public static void heading(Paragraph heading) {
		ReportRecorder r = current;
		if (r != null) {
			r.configuration.put("heading", heading.getContent());
		}
	}

	/** The eight values of the flight table. */
	public static void flight(FlightData flight, FlightDataBranch branch) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		Map<String, Object> m = PrintJson.object();
		m.put("maxAltitude", flight.getMaxAltitude());
		m.put("flightTime", flight.getFlightTime());
		m.put("timeToApogee", flight.getTimeToApogee());
		m.put("optimumDelay", branch.getOptimumDelay());
		m.put("launchRodVelocity", flight.getLaunchRodVelocity());
		m.put("maxVelocity", flight.getMaxVelocity());
		m.put("deploymentVelocity", flight.getDeploymentVelocity());
		m.put("groundHitVelocity", flight.getGroundHitVelocity());
		r.configuration.put("flight", m);
	}

	/** A stage of the motor table: the mass the thrust-to-weight of its motors is taken of. */
	public static void stage(AxialStage stage, double stageMass) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		r.stage = PrintJson.object();
		r.stage.put("stage", stage.getStageNumber());
		r.stage.put("mass", stageMass);
	}

	/** A row of the motor table. */
	@SuppressWarnings("unchecked")
	public static void motor(Motor motor, int count, double thrustToWeight, double propellantMass) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		Map<String, Object> m = PrintJson.object();
		m.put("stage", r.stage.get("stage"));
		m.put("stageMass", r.stage.get("mass"));
		m.put("designation", motor.getDesignation());
		m.put("count", count);
		m.put("averageThrust", motor.getAverageThrustEstimate());
		m.put("burnTime", motor.getBurnTimeEstimate());
		m.put("maxThrust", motor.getMaxThrustEstimate());
		m.put("totalImpulse", motor.getTotalImpulseEstimate());
		m.put("thrustToWeight", thrustToWeight);
		m.put("propellantMass", propellantMass);
		m.put("diameter", motor.getDiameter());
		m.put("length", motor.getLength());
		((List<Object>) r.configuration.get("motors")).add(m);
	}

	/** The motor table's Total row. */
	public static void total(int motorCount, double totalImpulse, double thrustToWeight, double propellantMass) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		Map<String, Object> m = PrintJson.object();
		m.put("stage", r.stage == null ? null : r.stage.get("stage"));
		m.put("motorCount", motorCount);
		m.put("totalImpulse", totalImpulse);
		m.put("thrustToWeight", thrustToWeight);
		m.put("propellantMass", propellantMass);
		r.configuration.put("total", m);
	}

	/**
	 * The height {@code paragraph}'s lines take in a document of {@code pageSize}: its lines times its leading, as
	 * iText breaks and places them, measured in a document of its own.
	 */
	public static float paragraphHeight(Paragraph paragraph, Rectangle pageSize) throws DocumentException {
		Document document = new Document(pageSize);
		PdfWriter writer = PdfWriter.getInstance(document, new ByteArrayOutputStream());
		document.open();
		Paragraph copy = new Paragraph(paragraph);
		copy.setSpacingBefore(0);
		copy.setSpacingAfter(0);
		float before = writer.getVerticalPosition(true);
		document.add(copy);
		float after = writer.getVerticalPosition(true);
		writer.setPageEmpty(false);
		document.close();
		return before - after;
	}

	/** The decision of the fix of the heading: a fit that the last bits of the arithmetic could turn is refused. */
	public static void fit(float needed, float rest) {
		if (Math.abs(needed - rest) < NEAR_FIT) {
			throw new IllegalStateException("a heading and its table need " + needed + " of " + rest
					+ " points: too near a tie, change the design");
		}
	}

	// ---- the hook of FixedPartsDetailVisitorStrategy ----

	/** An icon of the parts detail: its component and its size in pixels. */
	public static void icon(RocketComponent component, int pixelWidth, int pixelHeight) {
		ReportRecorder r = current;
		if (r == null) {
			return;
		}
		Map<String, Object> m = PrintJson.object();
		m.put("component", component.getClass().getSimpleName());
		m.put("pixelWidth", pixelWidth);
		m.put("pixelHeight", pixelHeight);
		r.icons.add(m);
	}
}
