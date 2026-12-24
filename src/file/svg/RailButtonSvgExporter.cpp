#include "QtRocket/file/svg/RailButtonSvgExporter.h"

#include <limits>
#include <optional>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

namespace
{

/// A rectangle as Java writes the rail button's: bottom left (@p left, @p bottom), bottom right,
/// top right (@p right, @p top), top left and bottom left again.
[[nodiscard]] std::vector<Coordinate> stackedRectangle(double left, double bottom, double right,
                                                       double top)
{
    return {Coordinate{left, bottom}, Coordinate{right, bottom}, Coordinate{right, top},
            Coordinate{left, top}, Coordinate{left, bottom}};
}

}  // namespace

// ---- Bounds

void RailButtonSvgExporter::Bounds::include(double x, double y) noexcept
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

double RailButtonSvgExporter::Bounds::getWidth() const noexcept
{
    return (m_maxX == -std::numeric_limits<double>::max()) ? 0 : (m_maxX - m_minX);
}

double RailButtonSvgExporter::Bounds::getHeight() const noexcept
{
    return (m_maxY == -std::numeric_limits<double>::max()) ? 0 : (m_maxY - m_minY);
}

// ---- RailButtonSvgExporter

RailButtonSvgExporter::Bounds RailButtonSvgExporter::calculateBounds(const RailButton& railButton)
{
    const double outerRadius = railButton.getOuterDiameter() / 2.0;
    const double totalHeight = railButton.getTotalHeight();

    Bounds bounds;
    bounds.include(-outerRadius, 0);
    bounds.include(outerRadius, 0);
    bounds.include(-outerRadius, totalHeight);
    bounds.include(outerRadius, totalHeight);

    return bounds;
}

void RailButtonSvgExporter::drawRailButtonProfile(const RailButton& railButton, SvgBuilder& builder,
                                                  double originX, double originY,
                                                  const SvgExportOptions& options)
{
    const double outerDiameter = railButton.getOuterDiameter();
    const double innerDiameter = railButton.getInnerDiameter();
    const double baseHeight    = railButton.getBaseHeight();
    const double innerHeight   = railButton.getInnerHeight();
    const double flangeHeight  = railButton.getFlangeHeight();

    const double outerRadius = outerDiameter / 2.0;
    const double innerRadius = innerDiameter / 2.0;

    // Base rectangle (bottom)
    if (baseHeight > 0)
    {
        const std::vector<Coordinate> basePath = stackedRectangle(
            originX - outerRadius, originY, originX + outerRadius, originY + baseHeight);
        builder.addPath(basePath, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }

    // Inner rectangle (middle)
    if (innerHeight > 0)
    {
        const double                  innerY    = originY + baseHeight;
        const std::vector<Coordinate> innerPath = stackedRectangle(
            originX - innerRadius, innerY, originX + innerRadius, innerY + innerHeight);
        builder.addPath(innerPath, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }

    // Flange rectangle (top)
    if (flangeHeight > 0)
    {
        const double                  flangeY    = originY + baseHeight + innerHeight;
        const std::vector<Coordinate> flangePath = stackedRectangle(
            originX - outerRadius, flangeY, originX + outerRadius, flangeY + flangeHeight);
        builder.addPath(flangePath, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }

    // Note that we don't export the screw; it doesn't make sense for a profile export
}

}  // namespace QtRocket
