#include "QtRocket/file/svg/RingSvgExporter.h"

#include <optional>
#include <span>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// The share of the radius a crosshair's arm may reach (Java: "Leave 10% margin").
constexpr double kCrosshairRadiusShare = 0.9;
/// Millimetres per metre.
constexpr double kMillimetresPerMetre = 1000.0;

/// Java's clampCrosshairHalfLength(): at most 0.9 times @p maxRadius, then between 0.5 mm and
/// 50 mm.
[[nodiscard]] double clampRingCrosshairHalfLength(double requestedHalfLength,
                                                  double maxRadius) noexcept
{
    // Don't let crosshair extend beyond the part radius
    const double maxHalfLength = maxRadius * kCrosshairRadiusShare;  // Leave 10% margin
    const double clamped       = MathUtil::javaMin(requestedHalfLength, maxHalfLength);
    // Also clamp to absolute min/max bounds
    return MathUtil::javaMax(RingSvgExporter::kMinCrosshairHalfLength,
                             MathUtil::javaMin(RingSvgExporter::kMaxCrosshairHalfLength, clamped));
}

}  // namespace

void RingSvgExporter::drawCenteringRing(const CenteringRing& ring, SvgBuilder& builder,
                                        const SvgExportOptions& options,
                                        std::span<const Hole>   additionalHoles)
{
    // Java reads the outer radius before the inner one (its argument order).
    const double outerRadius = ring.getOuterRadius();
    const double innerRadius = ring.getInnerRadius();
    renderRing(builder, 0, 0, outerRadius, innerRadius, additionalHoles, options);
}

void RingSvgExporter::drawBulkhead(const Bulkhead& bulkhead, SvgBuilder& builder,
                                   const SvgExportOptions& options,
                                   std::span<const Hole>   additionalHoles)
{
    renderRing(builder, 0, 0, bulkhead.getOuterRadius(), 0, additionalHoles, options);
}

void RingSvgExporter::renderRing(SvgBuilder& builder, double centerX, double centerY,
                                 double outerRadius, double innerRadius,
                                 std::span<const Hole> holes, const SvgExportOptions& options)
{
    builder.addCircle(centerX, centerY, outerRadius, std::nullopt, options.getStrokeColor(),
                      options.getStrokeWidthMm());
    if (innerRadius > 0)
    {
        builder.addCircle(centerX, centerY, innerRadius, std::nullopt, options.getStrokeColor(),
                          options.getStrokeWidthMm());
    }

    if (options.isDrawCrosshair())
    {
        // Use configurable crosshair size (length of one full line in mm), convert to meters and
        // get half-length
        const double crosshairSizeM = options.getCrosshairSizeMm() / kMillimetresPerMetre;
        const double halfLength = clampRingCrosshairHalfLength(crosshairSizeM / 2.0, outerRadius);
        builder.addCrosshair(centerX, centerY, halfLength, halfLength, options.getCrosshairColor(),
                             options.getStrokeWidthMm());
    }

    // Java's null collection is an empty span here: no hole.
    for (const Hole& hole : holes)
    {
        builder.addCircle(centerX + hole.offsetY, centerY + hole.offsetZ, hole.radius, std::nullopt,
                          options.getStrokeColor(), options.getStrokeWidthMm());
        if (options.isDrawCrosshair())
        {
            // Use configurable crosshair size, clamp to not exceed hole radius
            const double crosshairSizeM = options.getCrosshairSizeMm() / kMillimetresPerMetre;
            const double halfLength =
                clampRingCrosshairHalfLength(crosshairSizeM / 2.0, hole.radius);
            builder.addCrosshair(centerX + hole.offsetY, centerY + hole.offsetZ, halfLength,
                                 halfLength, options.getCrosshairColor(),
                                 options.getStrokeWidthMm());
        }
    }
}

std::vector<RingSvgExporter::Hole> RingSvgExporter::holesFromMotorMounts(
    std::span<const InnerTube* const> motorMounts)
{
    if (motorMounts.empty())
    {
        return {};
    }

    std::vector<Hole> holes;
    for (const InnerTube* const tube : motorMounts)
    {
        if (tube == nullptr)
        {
            continue;
        }
        const std::vector<Coordinate> clusterPoints = tube->getClusterPoints();
        if (clusterPoints.empty())
        {
            holes.push_back(Hole{.offsetY = tube->getRadialShiftY(),
                                 .offsetZ = tube->getRadialShiftZ(),
                                 .radius  = tube->getOuterRadius()});
            continue;
        }

        for (const Coordinate& coordinate : clusterPoints)
        {
            holes.push_back(Hole{.offsetY = coordinate.y,
                                 .offsetZ = coordinate.z,
                                 .radius  = tube->getOuterRadius()});
        }
    }

    return holes;
}

}  // namespace QtRocket
