package probe;

import java.awt.Color;
import java.io.File;
import java.nio.file.Files;
import java.util.List;

import com.google.inject.Guice;
import com.google.inject.Injector;
import com.google.inject.Module;

import info.openrocket.core.ServicesForTesting;
import info.openrocket.core.file.svg.export.FinSvgExporter;
import info.openrocket.core.file.svg.export.ProfileSvgExporter;
import info.openrocket.core.file.svg.export.RailButtonSvgExporter;
import info.openrocket.core.file.svg.export.RingSvgExporter;
import info.openrocket.core.file.svg.export.SVGBuilder;
import info.openrocket.core.file.svg.export.SVGExportOptions;
import info.openrocket.core.file.svg.export.TubeSvgExporter;
import info.openrocket.core.plugin.PluginModule;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Bulkhead;
import info.openrocket.core.rocketcomponent.CenteringRing;
import info.openrocket.core.rocketcomponent.ClusterConfiguration;
import info.openrocket.core.rocketcomponent.InnerTube;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TrapezoidFinSet;
import info.openrocket.core.rocketcomponent.position.AxialMethod;
import info.openrocket.core.startup.Application;

/**
 * Milestone 8 run 1, part S2: what OpenRocket's five SVG exporters (core file/svg/export: TubeSvgExporter,
 * ProfileSvgExporter, FinSvgExporter, RailButtonSvgExporter, RingSvgExporter) draw through SVGBuilder, headless,
 * which QtRocket's TubeSvgExporterTests, ProfileSvgExporterTests, FinSvgExporterTests, RailButtonSvgExporterTests
 * and RingSvgExporterTests pin by hand. Every sheet is written with writeToFile() to a temporary file, read back
 * and printed byte for byte as the probe svg-builder prints it (printable ASCII as it is, a line feed as "\n"
 * followed by a new line, a carriage return as "\r", any other byte as "\xNN"); bounds and holes are printed with
 * Double.toString(). Its cases: a body tube's two views without and with the crosshair, a launch lug's crosshair at
 * its 0.5 mm minimum, a large tube's at its 50 mm maximum, a filled launch lug, a filled body tube, a bulkhead;
 * a body tube's profile (a rectangle), a conical transition with both shoulders and its bounds, a flipped conical
 * nose cone with its shoulder, the segment counts of conical nose cones of several lengths; a trapezoidal fin set
 * with its tab inside the fin and beyond it (OpenRocket bug 187: Java moves that tab by the fin front), with their
 * bounds; a default rail button and its bounds; a ring with holes and crosshairs, a centering ring with the holes
 * of a double cluster, a bulkhead with the hole of a radially shifted mount.
 */
public class SvgExportersProbe {

	static String written(SVGBuilder builder) throws Exception {
		File file = File.createTempFile("svg-exporters", ".svg");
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

	static void dump(String title, SVGBuilder builder) throws Exception {
		System.out.println("-- " + title + " " + written(builder));
	}

	/** The options of the SVG options dialog's defaults (crosshair off), as the parts export takes them. */
	static SVGExportOptions plain() {
		return new SVGExportOptions(Color.BLACK, 0.1, false, Color.GRAY, 2.0, true, Color.BLACK, 0.01);
	}

	/** The same with the crosshair on, of the given size in mm. */
	static SVGExportOptions crosshair(double sizeMm) {
		return new SVGExportOptions(Color.BLACK, 0.1, true, Color.GRAY, sizeMm, true, Color.BLACK, 0.01);
	}

	static void tubes() throws Exception {
		BodyTube tube = new BodyTube(0.2, 0.025, 0.001);
		TubeSvgExporter.Bounds bounds = TubeSvgExporter.calculateBounds(tube, tube.getLength());
		System.out.println("BOUNDS tube: width " + bounds.getWidth() + " height " + bounds.getHeight()
				+ " maxAbsY " + bounds.getMaxAbsY());
		SVGBuilder b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(tube, tube.getLength(), b, 0.01, 0.035, plain());
		dump("tube", b);

		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(tube, tube.getLength(), b, 0.01, 0.035, crosshair(2.0));
		dump("tube-crosshair", b);

		LaunchLug lug = new LaunchLug();
		lug.setOuterRadius(0.0005);
		lug.setThickness(0.0001);
		lug.setLength(0.03);
		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(lug, lug.getLength(), b, 0, 0, crosshair(2.0));
		dump("lug-crosshair-minimum", b);

		BodyTube large = new BodyTube(0.3, 0.1, 0.002);
		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(large, large.getLength(), b, 0, 0, crosshair(200.0));
		dump("tube-crosshair-maximum", b);

		LaunchLug solid = new LaunchLug();
		solid.setOuterRadius(0.005);
		solid.setThickness(0.005);
		solid.setLength(0.04);
		System.out.println("filled-lug: inner radius " + solid.getInnerRadius());
		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(solid, solid.getLength(), b, 0, 0, plain());
		dump("filled-lug", b);

		BodyTube filled = new BodyTube(0.1, 0.02, true);
		System.out.println("filled-body-tube: inner radius " + filled.getInnerRadius());
		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(filled, filled.getLength(), b, 0, 0, plain());
		dump("filled-body-tube", b);

		Bulkhead bulkhead = new Bulkhead();
		bulkhead.setOuterRadius(0.02);
		bulkhead.setLength(0.005);
		System.out.println("bulkhead: inner radius " + bulkhead.getInnerRadius());
		b = new SVGBuilder();
		TubeSvgExporter.drawTubeProfile(bulkhead, bulkhead.getLength(), b, 0, 0, plain());
		dump("bulkhead", b);
	}

	static void profiles() throws Exception {
		BodyTube tube = new BodyTube(0.2, 0.05);
		SVGBuilder b = new SVGBuilder();
		ProfileSvgExporter.drawClosedProfile(tube, b, 0.01, 0.06, plain());
		dump("body-tube-profile", b);

		Transition transition = new Transition();
		transition.setLength(0.02);
		transition.setForeRadius(0.01);
		transition.setAftRadius(0.015);
		transition.setShapeType(Transition.Shape.CONICAL);
		transition.setForeShoulderLength(0.01);
		transition.setForeShoulderRadius(0.009);
		transition.setAftShoulderLength(0.012);
		transition.setAftShoulderRadius(0.014);
		ProfileSvgExporter.Bounds bounds = ProfileSvgExporter.calculateBounds(transition);
		System.out.println("BOUNDS transition-shoulders: width " + bounds.getWidth() + " height "
				+ bounds.getHeight() + " maxAbsY " + bounds.getMaxAbsY());
		b = new SVGBuilder();
		ProfileSvgExporter.drawClosedProfile(transition, b, 0.03, 0.02, plain());
		dump("transition-shoulders", b);

		NoseCone tail = new NoseCone(Transition.Shape.CONICAL, 0.03, 0.02);
		tail.setFlipped(true);
		tail.setShoulderLength(0.01);
		tail.setShoulderRadius(0.019);
		System.out.println("tail-cone: fore radius " + tail.getForeRadius() + " aft radius " + tail.getAftRadius()
				+ " fore shoulder " + tail.getForeShoulderLength() + "/" + tail.getForeShoulderRadius()
				+ " aft shoulder " + tail.getAftShoulderLength() + "/" + tail.getAftShoulderRadius());
		bounds = ProfileSvgExporter.calculateBounds(tail);
		System.out.println("BOUNDS tail-cone: width " + bounds.getWidth() + " height " + bounds.getHeight()
				+ " maxAbsY " + bounds.getMaxAbsY());
		b = new SVGBuilder();
		ProfileSvgExporter.drawClosedProfile(tail, b, 0.02, 0.025, plain());
		dump("tail-cone", b);

		for (double length : new double[] { 0.02, 0.0499, 0.05, 0.0501, 0.1, 0.25, 0.2501, 1.0 }) {
			NoseCone cone = new NoseCone(Transition.Shape.CONICAL, length, 0.02);
			b = new SVGBuilder();
			ProfileSvgExporter.drawClosedProfile(cone, b, 0, 0, plain());
			String text = written(b);
			int points = text.split("L").length;
			System.out.println("SEGMENTS conical nose cone of length " + length + ": " + points + " points");
		}
	}

	static TrapezoidFinSet finSet(BodyTube body) {
		TrapezoidFinSet fins = new TrapezoidFinSet(3, 0.05, 0.03, 0.02, 0.04);
		body.addChild(fins);
		fins.setAxialMethod(AxialMethod.BOTTOM);
		fins.setAxialOffset(0);
		fins.setName("Fins");
		fins.setTabHeight(0.01);
		fins.setTabLength(0.02);
		fins.setTabOffsetMethod(AxialMethod.TOP);
		return fins;
	}

	static void fins() throws Exception {
		for (double tabOffset : new double[] { 0.01, 0.07 }) {
			BodyTube body = new BodyTube(0.3, 0.025, 0.001);
			TrapezoidFinSet fins = finSet(body);
			fins.setTabOffset(tabOffset);
			String title = fins.isTabBeyondFin() ? "fin-tab-beyond" : "fin-tab-inside";
			System.out.println(title + ": tab offset " + tabOffset + " beyond " + fins.isTabBeyondFin()
					+ " fin front " + fins.getFinFront());
			FinSvgExporter.Bounds bounds = FinSvgExporter.calculateBounds(fins);
			System.out.println("BOUNDS " + title + ": width " + bounds.getWidth() + " height " + bounds.getHeight()
					+ " minX " + bounds.getMinX() + " minY " + bounds.getMinY());
			SVGBuilder b = new SVGBuilder();
			FinSvgExporter.drawFinSet(fins, b, 0, 0, plain());
			dump(title, b);
		}
	}

	static void railButtons() throws Exception {
		RailButton button = new RailButton();
		RailButtonSvgExporter.Bounds bounds = RailButtonSvgExporter.calculateBounds(button);
		System.out.println("BOUNDS rail-button: width " + bounds.getWidth() + " height " + bounds.getHeight()
				+ " minX " + bounds.getMinX() + " minY " + bounds.getMinY());
		SVGBuilder b = new SVGBuilder();
		RailButtonSvgExporter.drawRailButtonProfile(button, b, 0.01, 0.02, plain());
		dump("rail-button", b);
	}

	static void printHoles(String title, List<RingSvgExporter.Hole> holes) {
		for (RingSvgExporter.Hole hole : holes) {
			System.out.println("HOLE " + title + ": " + hole.offsetY() + " " + hole.offsetZ() + " " + hole.radius());
		}
	}

	static void rings() throws Exception {
		SVGBuilder b = new SVGBuilder();
		RingSvgExporter.renderRing(b, 0.05, 0.06, 0.04, 0.0,
				List.of(new RingSvgExporter.Hole(0.01, -0.005, 0.0003), new RingSvgExporter.Hole(-0.02, 0.0, 0.009)),
				crosshair(2.0));
		dump("ring-holes-crosshair", b);

		CenteringRing ring = new CenteringRing();
		ring.setOuterRadius(0.03);
		ring.setInnerRadius(0.01);
		InnerTube mount = new InnerTube();
		mount.setOuterRadius(0.009);
		mount.setClusterConfiguration(ClusterConfiguration.CONFIGURATIONS[1]);
		List<RingSvgExporter.Hole> holes = RingSvgExporter.holesFromMotorMounts(List.of(mount));
		printHoles("double-cluster", holes);
		b = new SVGBuilder();
		RingSvgExporter.drawCenteringRing(ring, b, plain(), holes);
		dump("centering-ring", b);

		Bulkhead bulkhead = new Bulkhead();
		bulkhead.setOuterRadius(0.02);
		InnerTube shifted = new InnerTube();
		shifted.setOuterRadius(0.004);
		shifted.setRadialShift(0.005, 0.003);
		holes = RingSvgExporter.holesFromMotorMounts(List.of(shifted));
		printHoles("radial-shift", holes);
		b = new SVGBuilder();
		RingSvgExporter.drawBulkhead(bulkhead, b, crosshair(2.0), holes);
		dump("bulkhead-holes", b);
	}

	public static void main(String[] args) throws Exception {
		Module applicationModule = new ServicesForTesting();
		Module pluginModule = new PluginModule();
		Injector injector = Guice.createInjector(applicationModule, pluginModule);
		Application.setInjector(injector);

		tubes();
		profiles();
		fins();
		railButtons();
		rings();
	}
}
