package interchange;

import java.util.ArrayList;
import java.util.EnumSet;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import info.openrocket.core.file.svg.export.FinSvgExporter;
import info.openrocket.core.file.svg.export.ProfileSvgExporter;
import info.openrocket.core.file.svg.export.RailButtonSvgExporter;
import info.openrocket.core.file.svg.export.SVGBuilder;
import info.openrocket.core.file.svg.export.SVGExportOptions;
import info.openrocket.core.file.svg.export.TubeSvgExporter;
import info.openrocket.core.rocketcomponent.BodyTube;
import info.openrocket.core.rocketcomponent.Coaxial;
import info.openrocket.core.rocketcomponent.FinSet;
import info.openrocket.core.rocketcomponent.LaunchLug;
import info.openrocket.core.rocketcomponent.NoseCone;
import info.openrocket.core.rocketcomponent.RailButton;
import info.openrocket.core.rocketcomponent.RingComponent;
import info.openrocket.core.rocketcomponent.RocketComponent;
import info.openrocket.core.rocketcomponent.SymmetricComponent;
import info.openrocket.core.rocketcomponent.Transition;
import info.openrocket.core.rocketcomponent.TubeFinSet;
import info.openrocket.core.util.CoordinateIF;

/**
 * OpenRocket's SVG parts sheet (swing gui/export/SVGRocketPartsExporter, export(components, file, options) before its
 * file is written) transcribed line by line over OpenRocket's own SVGBuilder and exporters, with QtRocket's fixes of
 * OpenRocket bugs 187, 188 and 189 each applied when it is asked for. Without a fix it writes OpenRocket's own sheet:
 * SvgExportGoldens checks that byte for byte against SVGRocketPartsExporter itself for every export it records, and
 * then records the sheet with every fix, the sheet QtRocket's file/svg/SvgRocketPartsExporter writes.
 */
final class SvgPartsSheet {

	/** QtRocket's fixes of OpenRocket's SVG export (plan section 15.4), the tool fixes of the family svg-export. */
	enum Fix {
		/**
		 * OpenRocket bug 187: a fin tab that lies entirely ahead of or behind the fin (FinSet.isTabBeyondFin()) is
		 * drawn and bounded with the fin's offset only. FinSvgExporter adds FinSet.getFinFront() to it
		 * (FinSvgExporter.java:17-21 and :31-36), although getTabPointsWithRoot() is in the fin's frame, as the fin's
		 * outline is.
		 */
		BUG_187(187, "a fin tab that lies entirely ahead of or behind the fin is drawn and bounded with the fin's"
				+ " offset only, in line with the fin's root (FinSvgExporter.java:17-21 and :31-36 add getFinFront())"),
		/**
		 * OpenRocket bug 188: a profile is drawn moved right by its bounds' smallest x, so that a fore shoulder
		 * (a transition's, or a flipped nose cone's) lies in the part's own tile. Part.fromProfile() draws at the
		 * tile's corner (SVGRocketPartsExporter.java:246-256), and ProfileSvgExporter draws the fore shoulder left of
		 * it (ProfileSvgExporter.java:78-91).
		 */
		BUG_188(188, "a profile is drawn moved right by its bounds' smallest x, so that a fore shoulder lies in its"
				+ " part's tile (SVGRocketPartsExporter.java:246-256 draws at the tile's corner)"),
		/**
		 * OpenRocket bug 189: the part spacing follows every part of a row. SVGRocketPartsExporter.java:103 adds it
		 * only after a part that is not the first of its row; the test for a new row (:86) is kept.
		 */
		BUG_189(189, "the part spacing follows every part of a row (SVGRocketPartsExporter.java:103 leaves it out"
				+ " after the first)");

		final int bug;
		final String description;

		Fix(int bug, String description) {
			this.bug = bug;
			this.description = description;
		}
	}

	/** Every fix: the sheet QtRocket writes. */
	static final Set<Fix> ALL_FIXES = EnumSet.allOf(Fix.class);
	/** No fix: OpenRocket's own sheet. */
	static final Set<Fix> NO_FIXES = EnumSet.noneOf(Fix.class);

	private static final double PART_PADDING = 0.01; // meters
	private static final double DEFAULT_ROW_WIDTH = 0.35; // meters
	private static final double LABEL_FONT_SIZE_MM = 3.0; // millimeters
	private static final double LABEL_SPACING = 0.002; // meters spacing between part and label

	private SvgPartsSheet() {
	}

	/**
	 * Lays the parts of {@code components} out on {@code builder} with {@code fixes} (export(components, ...) up to
	 * the file): false, with nothing drawn, when they have no part (where Java throws its IllegalStateException).
	 */
	static boolean build(SVGBuilder builder, List<RocketComponent> components, SVGExportOptions options,
			Set<Fix> fixes) {
		List<Part> parts = collectParts(components, fixes);
		if (parts.isEmpty()) {
			return false;
		}
		double rowWidth = calculateRowWidth(parts);
		layoutParts(builder, parts, rowWidth, options, fixes);
		return true;
	}

	// SVGRocketPartsExporter.calculateRowWidth() (its options are not used).
	private static double calculateRowWidth(List<Part> parts) {
		double maxDimension = 0;
		for (Part part : parts) {
			maxDimension = Math.max(maxDimension, Math.max(part.width, part.height));
		}
		return Math.max(DEFAULT_ROW_WIDTH, maxDimension + (2 * PART_PADDING) + 0.05);
	}

	// SVGRocketPartsExporter.layoutParts().
	private static void layoutParts(SVGBuilder builder, List<Part> parts, double rowWidth, SVGExportOptions options,
			Set<Fix> fixes) {
		double cursorX = 0;
		double cursorY = 0;
		double rowHeight = 0;
		double labelHeight = options.isShowLabels() ? (LABEL_FONT_SIZE_MM / 1000.0) + LABEL_SPACING : 0;
		double partSpacing = options.getPartSpacingM();

		for (Part part : parts) {
			double width = part.width + (2 * PART_PADDING);
			double height = part.height + (2 * PART_PADDING) + labelHeight;

			if (cursorX > 0 && cursorX + width + partSpacing > rowWidth) {
				cursorX = 0;
				cursorY += rowHeight + partSpacing;
				rowHeight = 0;
			}

			double originX = cursorX + PART_PADDING;
			double originY = cursorY + PART_PADDING;
			part.renderer.render(builder, originX, originY, options);

			if (options.isShowLabels() && part.label != null && !part.label.trim().isEmpty()) {
				double labelX = originX + (part.width / 2.0);
				double labelY = originY + part.height + LABEL_SPACING + (LABEL_FONT_SIZE_MM / 1000.0);
				builder.addText(labelX, labelY, part.label, LABEL_FONT_SIZE_MM, options.getLabelColor());
			}

			if (fixes.contains(Fix.BUG_189)) {
				cursorX += width + partSpacing;
			} else {
				cursorX += width + (cursorX > 0 ? partSpacing : 0);
			}
			rowHeight = Math.max(rowHeight, height);
		}
	}

	// SVGRocketPartsExporter.collectParts(components).
	private static List<Part> collectParts(List<RocketComponent> components, Set<Fix> fixes) {
		List<Part> parts = new ArrayList<>();
		if (components == null || components.isEmpty()) {
			return parts;
		}
		Set<RocketComponent> processed = new HashSet<>();
		for (RocketComponent component : components) {
			collectRecursive(component, parts, processed, fixes);
		}
		return parts;
	}

	// SVGRocketPartsExporter.collectRecursive().
	private static void collectRecursive(RocketComponent component, List<Part> parts, Set<RocketComponent> processed,
			Set<Fix> fixes) {
		if (component == null) {
			return;
		}
		if (processed.contains(component)) {
			return;
		}
		processed.add(component);

		if (component instanceof RingComponent ringComponent) {
			parts.add(fromTube(ringComponent));
		} else if (component instanceof FinSet) {
			parts.add(fromFinSet((FinSet) component, fixes));
		} else if (component instanceof NoseCone) {
			parts.add(fromProfile((NoseCone) component, fixes));
		} else if (component instanceof BodyTube) {
			parts.add(fromTube((BodyTube) component));
		} else if (component instanceof LaunchLug) {
			parts.add(fromTube((LaunchLug) component));
		} else if (component instanceof TubeFinSet) {
			parts.add(fromTube((TubeFinSet) component));
		} else if (component instanceof Transition) {
			parts.add(fromProfile((Transition) component, fixes));
		} else if (component instanceof RailButton) {
			parts.add(fromRailButton((RailButton) component));
		}

		List<RocketComponent> children = component.getChildren();
		if (children == null || children.isEmpty()) {
			return;
		}
		for (RocketComponent child : children) {
			collectRecursive(child, parts, processed, fixes);
		}
	}

	private interface PartRenderer {
		void render(SVGBuilder builder, double originX, double originY, SVGExportOptions options);
	}

	// SVGRocketPartsExporter.Part.
	private record Part(double width, double height, PartRenderer renderer, String label) {
	}

	// Part.fromFinSet(), with OpenRocket bug 187 fixed when asked for.
	private static Part fromFinSet(FinSet finSet, Set<Fix> fixes) {
		if (!fixes.contains(Fix.BUG_187)) {
			FinSvgExporter.Bounds bounds = FinSvgExporter.calculateBounds(finSet);
			double width = bounds.getWidth();
			double height = bounds.getHeight();
			double minX = bounds.getMinX();
			double minY = bounds.getMinY();
			String label = finSet.getName();
			return new Part(width, height, (builder, originX, originY, options) -> {
				double offsetX = originX - minX;
				double offsetY = originY - minY;
				FinSvgExporter.drawFinSet(finSet, builder, offsetX, offsetY, options);
			}, label);
		}
		FinBounds bounds = FinBounds.of(finSet);
		double width = bounds.getWidth();
		double height = bounds.getHeight();
		double minX = bounds.getMinX();
		double minY = bounds.getMinY();
		String label = finSet.getName();
		return new Part(width, height, (builder, originX, originY, options) -> {
			double offsetX = originX - minX;
			double offsetY = originY - minY;
			drawFinSetFixed(finSet, builder, offsetX, offsetY, options);
		}, label);
	}

	// FinSvgExporter.drawFinSet() with OpenRocket bug 187 fixed: the tab drawn with the fin's offset.
	private static void drawFinSetFixed(FinSet finSet, SVGBuilder builder, double offsetX, double offsetY,
			SVGExportOptions options) {
		CoordinateIF[] points = finSet.generateContinuousFinAndTabShape();
		builder.addPath(points, offsetX, offsetY, null, options.getStrokeColor(), options.getStrokeWidthMm());

		if (finSet.isTabBeyondFin()) {
			CoordinateIF[] tabPoints = finSet.getTabPointsWithRoot();
			builder.addPath(tabPoints, offsetX, offsetY, null, options.getStrokeColor(), options.getStrokeWidthMm());
		}
	}

	/**
	 * FinSvgExporter.calculateBounds() with OpenRocket bug 187 fixed (the tab's points taken where they are), over a
	 * copy of FinSvgExporter.Bounds, whose include() is private.
	 */
	private static final class FinBounds {
		private double minX = Double.MAX_VALUE;
		private double minY = Double.MAX_VALUE;
		private double maxX = -Double.MAX_VALUE;
		private double maxY = -Double.MAX_VALUE;

		static FinBounds of(FinSet finSet) {
			FinBounds bounds = new FinBounds();
			bounds.addPoints(finSet.generateContinuousFinAndTabShape(), 0, 0);
			if (finSet.isTabBeyondFin()) {
				bounds.addPoints(finSet.getTabPointsWithRoot(), 0, 0);
			}
			return bounds;
		}

		private void addPoints(CoordinateIF[] points, double offsetX, double offsetY) {
			for (CoordinateIF coord : points) {
				double x = coord.getX() + offsetX;
				double y = coord.getY() + offsetY;
				include(x, y);
			}
		}

		private void include(double x, double y) {
			if (x < minX) {
				minX = x;
			}
			if (y < minY) {
				minY = y;
			}
			if (x > maxX) {
				maxX = x;
			}
			if (y > maxY) {
				maxY = y;
			}
		}

		double getWidth() {
			return (maxX == -Double.MAX_VALUE) ? 0 : (maxX - minX);
		}

		double getHeight() {
			return (maxY == -Double.MAX_VALUE) ? 0 : (maxY - minY);
		}

		double getMinX() {
			return minX == Double.MAX_VALUE ? 0 : minX;
		}

		double getMinY() {
			return minY == Double.MAX_VALUE ? 0 : minY;
		}
	}

	// Part.fromProfile(), with OpenRocket bug 188 fixed when asked for.
	private static Part fromProfile(SymmetricComponent comp, Set<Fix> fixes) {
		ProfileSvgExporter.Bounds b = ProfileSvgExporter.calculateBounds(comp);
		double width = b.getWidth();
		double height = b.getMaxAbsY() * 2.0; // accommodate top and bottom space
		// The bounds' smallest x, which Java's Bounds keeps private (QtRocket's
		// ProfileSvgExporter::Bounds::getMinX(): 0 for bounds without a point).
		double minX = fixes.contains(Fix.BUG_188) ? profileMinX(b) : 0;
		String label = comp.getName();
		boolean fixed = fixes.contains(Fix.BUG_188);
		return new Part(width, height, (builder, originX, originY, options) -> {
			double midY = originY + (height / 2.0);
			double profileX = fixed ? originX - minX : originX;
			ProfileSvgExporter.drawClosedProfile(comp, builder, profileX, midY, options);
		}, label);
	}

	/** ProfileSvgExporter.Bounds' private minX, 0 when it is Double.MAX_VALUE (no point). */
	private static double profileMinX(ProfileSvgExporter.Bounds bounds) {
		try {
			java.lang.reflect.Field field = ProfileSvgExporter.Bounds.class.getDeclaredField("minX");
			field.setAccessible(true);
			double minX = field.getDouble(bounds);
			return minX == Double.MAX_VALUE ? 0 : minX;
		} catch (ReflectiveOperationException e) {
			throw new IllegalStateException("ProfileSvgExporter.Bounds has no field minX", e);
		}
	}

	// Part.fromTube().
	private static Part fromTube(Coaxial tube) {
		double length = ((RocketComponent) tube).getLength();
		TubeSvgExporter.Bounds bounds = TubeSvgExporter.calculateBounds(tube, length);
		double width = bounds.getWidth();
		double height = bounds.getHeight();
		String label = ((RocketComponent) tube).getName();
		return new Part(width, height, (builder, originX, originY, options) -> {
			double centerY = originY + (height / 2.0);
			TubeSvgExporter.drawTubeProfile(tube, length, builder, originX, centerY, options);
		}, label);
	}

	// Part.fromRailButton().
	private static Part fromRailButton(RailButton railButton) {
		RailButtonSvgExporter.Bounds bounds = RailButtonSvgExporter.calculateBounds(railButton);
		double width = bounds.getWidth();
		double height = bounds.getHeight();
		String label = railButton.getName();
		return new Part(width, height, (builder, originX, originY, options) -> {
			double adjustedY = originY - bounds.getMinY();
			double adjustedX = originX - bounds.getMinX();
			RailButtonSvgExporter.drawRailButtonProfile(railButton, builder, adjustedX, adjustedY, options);
		}, label);
	}
}
