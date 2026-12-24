#pragma once

#include <span>
#include <vector>

namespace QtRocket
{

class Bulkhead;
class CenteringRing;
class InnerTube;
class SvgBuilder;
class SvgExportOptions;

/// Draws a centering ring or a bulkhead seen from the end, with holes, for an SVG sheet
/// (OpenRocket's core file/svg/export/RingSvgExporter). OpenRocket reaches it only from Swing's
/// ComponentSvgExportService, which no part of its GUI calls: its SVG parts export draws rings
/// through TubeSvgExporter, and so does QtRocket's (SvgRocketPartsExporter). It is ported with
/// its JUnit tests (RingSvgExporterTest); ComponentSvgExportService and SvgExportHelper are not.
///
/// renderRing() adds a circle of the outer radius around the centre, a circle of the inner radius
/// when that is above 0, and with the options' crosshair on a crosshair on the centre; then for
/// each hole a circle of its radius around the centre moved by the hole's offset, with a
/// crosshair of its own when the crosshair is on. A crosshair's arms are half the crosshair size
/// long, at most 0.9 times the radius it marks, and then between 0.5 mm and 50 mm (Java's
/// Math.min and Math.max), in the crosshair colour and the stroke width. Every circle has no fill
/// and the options' stroke colour and width. A centering ring is rendered at (0, 0) with its outer
/// and inner radius, a bulkhead at (0, 0) with its outer radius and no inner circle.
/// holesFromMotorMounts() gives a hole of each mount's outer radius at each of its cluster points
/// (InnerTube::getClusterPoints(): the radial shift included), or at its radial shift when it has
/// no cluster point.
///
/// Differences from Java, none of which changes a drawn value: the class is a C++ class of static
/// functions (Java's private constructor is deleted); Java's record Hole is a struct (offsetY,
/// offsetZ and radius are its fields, not accessors); a collection of holes is a span, and Java's
/// null collection, which draws no hole, is an empty one; Java's null checks of its arguments
/// (Objects.requireNonNull) have no counterpart, as they are references; a null motor mount in the
/// span is skipped, as Java skips a null element of its list.
class RingSvgExporter
{
public:
    RingSvgExporter() = delete;

    /// A hole of a ring: its centre's offset from the ring's centre in y and z, and its radius, in
    /// m (Java: the record RingSvgExporter.Hole).
    struct Hole
    {
        double offsetY{0.0};
        double offsetZ{0.0};
        double radius{0.0};

        [[nodiscard]] bool operator==(const Hole&) const noexcept = default;
    };

    /// The shortest arm of a crosshair, in m (Java: MIN_CROSSHAIR_HALF_LENGTH, 0.5 mm).
    static constexpr double kMinCrosshairHalfLength = 0.0005;
    /// The longest arm of a crosshair, in m (Java: MAX_CROSSHAIR_HALF_LENGTH, 50 mm).
    static constexpr double kMaxCrosshairHalfLength = 0.05;

    /// Renders @p ring at (0, 0) with its outer and inner radius and @p additionalHoles.
    static void drawCenteringRing(const CenteringRing& ring, SvgBuilder& builder,
                                  const SvgExportOptions& options,
                                  std::span<const Hole>   additionalHoles);

    /// Renders @p bulkhead at (0, 0) with its outer radius, no inner circle, and
    /// @p additionalHoles.
    static void drawBulkhead(const Bulkhead& bulkhead, SvgBuilder& builder,
                             const SvgExportOptions& options,
                             std::span<const Hole>   additionalHoles);

    /// Adds the ring's circles, crosshairs and @p holes to @p builder (see the class comment); all
    /// in m.
    static void renderRing(SvgBuilder& builder, double centerX, double centerY, double outerRadius,
                           double innerRadius, std::span<const Hole> holes,
                           const SvgExportOptions& options);

    /// The holes of @p motorMounts, in their order: one of each mount's outer radius at each of its
    /// cluster points, or at its radial shift when it has none; a null mount gives none.
    [[nodiscard]] static std::vector<Hole> holesFromMotorMounts(
        std::span<const InnerTube* const> motorMounts);
};

}  // namespace QtRocket
