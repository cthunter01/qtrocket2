#include "QtRocket/print/PrintableFinSet.h"

#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

using Detail::javaIntAdd;
using Detail::javaIntNegate;
using Detail::javaIntSubtract;

namespace
{

/// The int extremes Java tracks over the points: (int) Math.min(float, int) and (int)
/// Math.max(float, int), the int widened to a float.
struct Extremes
{
    int minX{std::numeric_limits<int>::max()};
    int minY{std::numeric_limits<int>::max()};
    int maxX{std::numeric_limits<int>::min()};
    int maxY{std::numeric_limits<int>::min()};

    void add(float x, float y) noexcept
    {
        minX = javaMinOf(x, minX);
        minY = javaMinOf(y, minY);
        maxX = javaMaxOf(x, maxX);
        maxY = javaMaxOf(y, maxY);
    }

    /// (int) Math.min(value, (float) bound).
    [[nodiscard]] static int javaMinOf(float value, int bound) noexcept
    {
        return MathUtil::javaIntCast(MathUtil::javaMin(
            static_cast<double>(value), static_cast<double>(static_cast<float>(bound))));
    }

    /// (int) Math.max(value, (float) bound).
    [[nodiscard]] static int javaMaxOf(float value, int bound) noexcept
    {
        return MathUtil::javaIntCast(MathUtil::javaMax(
            static_cast<double>(value), static_cast<double>(static_cast<float>(bound))));
    }
};

/// The points of @p points in points, as floats, into @p polygon (moveTo, then lineTo), tracked
/// by @p extremes.
void addPolygon(std::span<const Coordinate> points, FigurePath& polygon, Extremes& extremes)
{
    for (std::size_t i = 0; i < points.size(); i++)
    {
        const auto x = static_cast<float>(toPoints(PrintUnit::METERS, points[i].x));
        const auto y = static_cast<float>(toPoints(PrintUnit::METERS, points[i].y));
        extremes.add(x, y);
        if (i == 0)
        {
            polygon.moveTo(static_cast<double>(x), static_cast<double>(y));
        }
        else
        {
            polygon.lineTo(static_cast<double>(x), static_cast<double>(y));
        }
    }
}

/// Math.abs(int): Integer.MIN_VALUE stays Integer.MIN_VALUE.
[[nodiscard]] int javaIntAbs(int a) noexcept
{
    return a < 0 ? javaIntNegate(a) : a;
}

}  // namespace

PrintableFinSet::PrintableFinSet(const FinSet& finSet, const Color& fillColor,
                                 const Color& lineColor)
  : m_finPolygon(FigurePath::Precision::FLOAT, WindingRule::NON_ZERO),
    m_finTabPolygon(FigurePath::Precision::FLOAT, WindingRule::NON_ZERO),
    m_fillColor(fillColor),
    m_lineColor(lineColor)
{
    const std::vector<Coordinate> points    = finSet.getFinPointsWithRoot();
    const std::vector<Coordinate> tabPoints = finSet.getTabPointsWithRoot();

    Extremes extremes;
    addPolygon(points, m_finPolygon, extremes);
    // Java closes the fin's path whatever it holds, which throws an IllegalPathStateException
    // for a fin without points; every fin set has some.
    if (!points.empty())
    {
        m_finPolygon.closePath();
    }
    addPolygon(tabPoints, m_finTabPolygon, extremes);
    if (!tabPoints.empty())
    {
        m_finTabPolygon.closePath();
    }

    m_minX = extremes.minX;
    m_minY = extremes.minY;
    setSize(javaIntAdd(javaIntSubtract(extremes.maxX, extremes.minX), 1),
            javaIntAdd(javaIntSubtract(extremes.maxY, extremes.minY), 1));
}

Point2D PrintableFinSet::translation() const noexcept
{
    int x = 0;
    int y = 0;

    const int marginX = getOffsetX();
    const int marginY = getOffsetY();

    // The minimum X/Y can be negative (primarily only Y due to fin tabs; rarely (never) X, but
    // protect both anyway).
    if (m_minX < marginX)
    {
        x = javaIntAdd(marginX, javaIntAbs(m_minX));
    }
    if (m_minY < marginY)
    {
        y = javaIntAdd(marginY, javaIntAbs(m_minY));
    }
    return {static_cast<double>(x), static_cast<double>(y)};
}

std::vector<PrintItem> PrintableFinSet::draw() const
{
    return {PrintItem::fill(m_finPolygon, m_fillColor),
            PrintItem::fill(m_finTabPolygon, m_fillColor),
            PrintItem::stroke(m_finPolygon, thinStroke(), m_lineColor),
            PrintItem::stroke(m_finTabPolygon, thinStroke(), m_lineColor)};
}

}  // namespace QtRocket
