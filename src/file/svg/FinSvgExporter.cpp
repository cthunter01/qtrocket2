#include "QtRocket/file/svg/FinSvgExporter.h"

#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

// ---- Bounds

void FinSvgExporter::Bounds::include(double x, double y) noexcept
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

double FinSvgExporter::Bounds::getWidth() const noexcept
{
    return (m_maxX == -std::numeric_limits<double>::max()) ? 0 : (m_maxX - m_minX);
}

double FinSvgExporter::Bounds::getHeight() const noexcept
{
    return (m_maxY == -std::numeric_limits<double>::max()) ? 0 : (m_maxY - m_minY);
}

double FinSvgExporter::Bounds::getMinX() const noexcept
{
    return (m_minX == std::numeric_limits<double>::max()) ? 0 : m_minX;
}

double FinSvgExporter::Bounds::getMinY() const noexcept
{
    return (m_minY == std::numeric_limits<double>::max()) ? 0 : m_minY;
}

// ---- FinSvgExporter

FinSvgExporter::Bounds FinSvgExporter::calculateBounds(const FinSet& finSet)
{
    Bounds bounds;
    addPoints(bounds, finSet.generateContinuousFinAndTabShape(), 0, 0);

    if (finSet.isTabBeyondFin())
    {
        // OpenRocket bug 187: Java moves the tab by getFinFront() (its x and y), although the
        // tab's points are in the fin frame, as the fin's outline is: the bounds reached a tab
        // shifted by the fin's axial position and the parent's radius. The tab is taken where it
        // is.
        addPoints(bounds, finSet.getTabPointsWithRoot(), 0, 0);
    }

    return bounds;
}

void FinSvgExporter::drawFinSet(const FinSet& finSet, SvgBuilder& builder, double offsetX,
                                double offsetY, const SvgExportOptions& options)
{
    const std::vector<Coordinate> points = finSet.generateContinuousFinAndTabShape();
    builder.addPath(points, offsetX, offsetY, std::nullopt, options.getStrokeColor(),
                    options.getStrokeWidthMm());

    if (finSet.isTabBeyondFin())
    {
        // OpenRocket bug 187: Java draws the tab at offsetX + getFinFront().x and offsetY +
        // getFinFront().y, shifted by the fin's axial position and the parent's radius
        // (FinSvgExporter.java:31-36). The tab's points are in the fin frame, as the fin's
        // outline is, so the tab is drawn with the fin's offset, in line with the fin's root.
        const std::vector<Coordinate> tabPoints = finSet.getTabPointsWithRoot();
        builder.addPath(tabPoints, offsetX, offsetY, std::nullopt, options.getStrokeColor(),
                        options.getStrokeWidthMm());
    }
}

void FinSvgExporter::addPoints(Bounds& bounds, std::span<const Coordinate> points, double offsetX,
                               double offsetY) noexcept
{
    for (const Coordinate& coord : points)
    {
        const double x = coord.x + offsetX;
        const double y = coord.y + offsetY;
        bounds.include(x, y);
    }
}

}  // namespace QtRocket
