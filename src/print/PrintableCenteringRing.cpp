#include "QtRocket/print/PrintableCenteringRing.h"

#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/FigureEllipse.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

using Detail::javaIntAdd;
using Detail::javaIntSubtract;

namespace
{

/// The line length of the cross hairs (Java's lineLength).
constexpr int kLineLength = 10;

/// java.awt.Color.lightGray, the disc's fill.
constexpr Color kLightGray{192, 192, 192};

/// java.awt.Color.white, the holes' fill.
constexpr Color kWhite{255, 255, 255};

/// The outline of Ellipse2D.Double(x, y, width, height), as its iterator gives it.
[[nodiscard]] FigurePath ellipsePath(double x, double y, double width, double height)
{
    FigurePath path;
    path.append(FigureShape{FigureEllipse{x, y, width, height}}, false);
    return path;
}

/// Graphics.drawLine(x1, y1, x2, y2): a Line2D.Double of the ints.
[[nodiscard]] PrintItem lineItem(int x1, int y1, int x2, int y2)
{
    FigurePath line;
    line.moveTo(x1, y1);
    line.lineTo(x2, y2);
    return PrintItem::stroke(std::move(line), AbstractPrintable::thinStroke(), Color::black());
}

/// Whether @p mount lies off the axis: a radial shift (OpenRocket bug 197).
[[nodiscard]] bool isOffAxis(const InnerTube& mount) noexcept
{
    return mount.getRadialShiftY() != 0.0 || mount.getRadialShiftZ() != 0.0;
}

}  // namespace

PrintableCenteringRing::PrintableCenteringRing(const CenteringRing&              ring,
                                               std::span<const InnerTube* const> motorMounts)
  : m_outerRadius(ring.getOuterRadius())
{
    // init()
    const double radius = m_outerRadius;
    setSize(MathUtil::javaIntCast(toPoints(PrintUnit::METERS, 2 * radius)),
            MathUtil::javaIntCast(toPoints(PrintUnit::METERS, 2 * radius)));

    for (const InnerTube* const mount : motorMounts)
    {
        QTROCKET_ASSERT(mount != nullptr);
    }
    if (motorMounts.size() > 1)
    {
        // A "split cluster", where each motor mount tube is a distinct entity: transform the
        // radial positions of the tubes.
        std::vector<Coordinate> points;
        for (const InnerTube* const mount : motorMounts)
        {
            if (mount->getInstanceCount() > 1)
            {
                for (const Coordinate& coordinate : mount->getClusterPoints())
                {
                    points.push_back(coordinate.setX(mount->getOuterRadius()));
                }
            }
            else
            {
                points.emplace_back(mount->getOuterRadius(), mount->getRadialShiftY(),
                                    mount->getRadialShiftZ());
            }
        }
        populateCenterPoints(points);
        return;
    }
    const InnerTube* const mount = motorMounts.empty() ? nullptr : motorMounts.front();
    // OpenRocket bug 197: a single tube off the axis gets its hole where it is (Java draws it at
    // the centre, PrintableCenteringRing.java:50-56).
    if (mount == nullptr ||
        (mount->getClusterConfiguration() == ClusterConfiguration::single() && !isOffAxis(*mount)))
    {
        // Single motor.
        const auto v = static_cast<float>(toPoints(PrintUnit::METERS, m_outerRadius));
        m_innerCenterPoints.push_back(
            {.centerX = v,
             .centerY = v,
             .radius  = static_cast<float>(toPoints(PrintUnit::METERS, ring.getInnerRadius()))});
        return;
    }
    addClusterHoles(*mount);
}

std::unique_ptr<PrintableCenteringRing> PrintableCenteringRing::create(
    const CenteringRing& ring, std::span<const InnerTube* const> motorMounts)
{
    return std::make_unique<PrintableCenteringRing>(ring, motorMounts);
}

void PrintableCenteringRing::addClusterHoles(const InnerTube& mount)
{
    std::vector<Coordinate> points;
    for (const Coordinate& coordinate : mount.getClusterPoints())
    {
        points.push_back(coordinate.setX(mount.getOuterRadius()));
    }
    populateCenterPoints(points);
}

void PrintableCenteringRing::populateCenterPoints(std::span<const Coordinate> coordinates)
{
    // Each coordinate is in metres and is transformed to the printing (points) coordinate
    // system, in float arithmetic as Java's.
    const auto radius = static_cast<float>(toPoints(PrintUnit::METERS, m_outerRadius));
    for (const Coordinate& coordinate : coordinates)
    {
        m_innerCenterPoints.push_back(
            {.centerX = static_cast<float>(toPoints(PrintUnit::METERS, coordinate.y)) + radius,
             .centerY = static_cast<float>(toPoints(PrintUnit::METERS, coordinate.z)) + radius,
             .radius  = static_cast<float>(toPoints(PrintUnit::METERS, coordinate.x))});
    }
}

std::vector<PrintItem> PrintableCenteringRing::draw() const
{
    const double radius = toPoints(PrintUnit::METERS, m_outerRadius);

    std::vector<PrintItem> items;
    const FigurePath       outerCircle = ellipsePath(0, 0, radius * 2, radius * 2);
    items.push_back(PrintItem::fill(outerCircle, kLightGray));
    items.push_back(PrintItem::stroke(outerCircle, thinStroke(), Color::black()));

    for (const Hole& next : m_innerCenterPoints)
    {
        // drawInnerCircle(g2, next.getWidth(), next.getHeight(), next.getBreadth()): the floats
        // as doubles.
        const auto       centerX     = static_cast<double>(next.centerX);
        const auto       centerY     = static_cast<double>(next.centerY);
        const auto       innerRadius = static_cast<double>(next.radius);
        const FigurePath innerCircle = ellipsePath(centerX - innerRadius, centerY - innerRadius,
                                                   innerRadius * 2, innerRadius * 2);
        items.push_back(PrintItem::fill(innerCircle, kWhite));
        items.push_back(PrintItem::stroke(innerCircle, thinStroke(), Color::black()));

        // drawCross(g2, (int) theCenterX, (int) theCenterY, lineLength, lineLength)
        const int x = MathUtil::javaIntCast(centerX);
        const int y = MathUtil::javaIntCast(centerY);
        items.push_back(
            lineItem(javaIntSubtract(x, kLineLength / 2), y, javaIntAdd(x, kLineLength / 2), y));
        items.push_back(
            lineItem(x, javaIntSubtract(y, kLineLength / 2), x, javaIntAdd(y, kLineLength / 2)));
    }
    return items;
}

}  // namespace QtRocket
