#include "QtRocket/file/svg/TubeSvgExporter.h"

#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// The inner radius below which a tube that is no SymmetricComponent is filled.
constexpr double kFilledTolerance = 1e-9;
/// The share of the part's radius the crosshair's arm may reach (Java: "Leave 10% margin").
constexpr double kCrosshairRadiusShare = 0.9;
/// Millimetres per metre.
constexpr double kMillimetresPerMetre = 1000.0;

/// Java's clampCrosshairHalfLength(): at most 0.9 times @p maxRadius, then between 0.5 mm and
/// 50 mm.
[[nodiscard]] double clampCrosshairHalfLength(double requestedHalfLength, double maxRadius) noexcept
{
    // Don't let crosshair extend beyond the part radius
    const double maxHalfLength = maxRadius * kCrosshairRadiusShare;  // Leave 10% margin
    const double clamped       = MathUtil::javaMin(requestedHalfLength, maxHalfLength);
    // Also clamp to absolute min/max bounds
    return MathUtil::javaMax(TubeSvgExporter::kMinCrosshairHalfLength,
                             MathUtil::javaMin(TubeSvgExporter::kMaxCrosshairHalfLength, clamped));
}

}  // namespace

// ---- Bounds

TubeSvgExporter::Bounds::Bounds(const BoundingBox& box) noexcept
  : m_minX{box.min().x}, m_minY{box.min().y}, m_maxX{box.max().x}, m_maxY{box.max().y}
{
}

void TubeSvgExporter::Bounds::include(double x, double y) noexcept
{
    // Java's comparisons as they are written: a NaN leaves a bound as it is.
    // NOLINTNEXTLINE(readability-use-std-min-max): Java's if, kept for its NaN and signed zeros
    if (x < m_minX)
    {
        m_minX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y < m_minY)
    {
        m_minY = y;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (x > m_maxX)
    {
        m_maxX = x;
    }
    // NOLINTNEXTLINE(readability-use-std-min-max): see above
    if (y > m_maxY)
    {
        m_maxY = y;
    }
}

double TubeSvgExporter::Bounds::getWidth() const noexcept
{
    return (m_maxX == -std::numeric_limits<double>::max()) ? 0 : (m_maxX - m_minX);
}

double TubeSvgExporter::Bounds::getHeight() const noexcept
{
    return (m_maxY == -std::numeric_limits<double>::max()) ? 0 : (m_maxY - m_minY);
}

double TubeSvgExporter::Bounds::getMaxAbsY() const noexcept
{
    if (m_maxY == -std::numeric_limits<double>::max() ||
        m_minY == std::numeric_limits<double>::max())
    {
        return 0;
    }
    return MathUtil::javaMax(std::abs(m_maxY), std::abs(m_minY));
}

// ---- TubeSvgExporter

TubeSvgExporter::Bounds TubeSvgExporter::calculateBounds(const Coaxial& component, double length)
{
    const double outerRadius = component.getOuterRadius();

    // Side profile dimensions
    const double sideWidth  = length;
    const double sideHeight = outerRadius * 2.0;

    // Back profile dimensions (circle with diameter = 2 * outerRadius)
    const double backProfileSize = outerRadius * 2.0;

    // Total dimensions: side profile + spacing + back profile
    const double totalWidth  = sideWidth + kProfileSpacing + backProfileSize;
    const double totalHeight = MathUtil::javaMax(sideHeight, backProfileSize);

    Bounds bounds;
    bounds.include(0, -totalHeight / 2.0);
    bounds.include(totalWidth, totalHeight / 2.0);

    return bounds;
}

void TubeSvgExporter::drawTubeProfile(const Coaxial& component, double length, SvgBuilder& builder,
                                      double originX, double originY,
                                      const SvgExportOptions& options)
{
    const double outerRadius = component.getOuterRadius();
    const double innerRadius = component.getInnerRadius();

    // Check if filled (inner radius is effectively 0)
    // For BodyTube: check isFilled() if it's a SymmetricComponent
    // For LaunchLug: inner radius == 0 if thickness == radius
    bool filled = false;
    if (const auto* const symmetric = dynamic_cast<const SymmetricComponent*>(&component))
    {
        filled = symmetric->isFilled();
    }
    else
    {
        filled = MathUtil::equals(innerRadius, 0.0, kFilledTolerance);
    }

    // Draw side profile (rectangle) - centered vertically at originY
    // Tubes always have constant radius, so we can draw a perfect rectangle
    const std::vector<Coordinate> rectangle{
        Coordinate{originX, originY + outerRadius},           // Top-left
        Coordinate{originX + length, originY + outerRadius},  // Top-right
        Coordinate{originX + length, originY - outerRadius},  // Bottom-right
        Coordinate{originX, originY - outerRadius},           // Bottom-left
        Coordinate{originX, originY + outerRadius}            // Close path
    };
    builder.addPath(rectangle, std::nullopt, options.getStrokeColor(), options.getStrokeWidthMm());

    // Draw back profile (concentric circles) - positioned to the right of side profile
    const double backCenterX = originX + length + kProfileSpacing + outerRadius;
    const double backCenterY = originY;

    // Draw outer circle
    builder.addCircle(backCenterX, backCenterY, outerRadius, std::nullopt, options.getStrokeColor(),
                      options.getStrokeWidthMm());

    // Draw inner circle if not filled and inner radius > 0
    if (!filled && innerRadius > 0)
    {
        builder.addCircle(backCenterX, backCenterY, innerRadius, std::nullopt,
                          options.getStrokeColor(), options.getStrokeWidthMm());
    }

    // Draw crosshair on back profile if enabled
    if (options.isDrawCrosshair())
    {
        const double crosshairSizeM = options.getCrosshairSizeMm() / kMillimetresPerMetre;
        const double halfLength     = clampCrosshairHalfLength(crosshairSizeM / 2.0, outerRadius);
        builder.addCrosshair(backCenterX, backCenterY, halfLength, halfLength,
                             options.getCrosshairColor(), options.getStrokeWidthMm());
    }
}

}  // namespace QtRocket
