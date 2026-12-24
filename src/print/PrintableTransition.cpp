#include "QtRocket/print/PrintableTransition.h"

#include <cmath>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/AffineTransform2D.h"
#include "QtRocket/figure/FigureArc.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

using Detail::javaIntAdd;
using Detail::javaIntNegate;
using Detail::javaIntSubtract;

namespace
{

/// The glue tab's offset and the room above the sector (Java's tabOffset).
constexpr int kTabOffset = 35;

/// The length of the alignment ticks (Java's tickLength and the marks' 8).
constexpr int kTickLength = 8;

/// A Line2D.Float from (@p x1, @p y1) to (@p x2, @p y2), as its iterator gives it (an int
/// argument becomes a float, which the float path rounds it to).
[[nodiscard]] FigurePath floatLine(double x1, double y1, double x2, double y2)
{
    FigurePath line{FigurePath::Precision::FLOAT};
    line.moveTo(x1, y1);
    line.lineTo(x2, y2);
    return line;
}

}  // namespace

PrintableTransition::PrintableTransition(const Transition& transition)
{
    double r1 = transition.getAftRadius();
    double r2 = transition.getForeRadius();

    // Regardless of orientation, we have the convention of R1 as the smaller radius. Flip if
    // different.
    if (r1 > r2)
    {
        r1 = r2;
        r2 = transition.getAftRadius();
    }
    const double len    = transition.getLength();
    const double v      = r2 - r1;
    const double tmp    = std::sqrt((v * v) + (len * len));
    const double factor = tmp / v;

    m_theta = static_cast<float>(360.0 * v / tmp);

    const int r1InPoints = MathUtil::javaIntCast(toPoints(PrintUnit::METERS, r1 * factor));
    const int r2InPoints = MathUtil::javaIntCast(toPoints(PrintUnit::METERS, r2 * factor));

    const int x = 0;
    int       y = kTabOffset;

    // If the arcs are more than 3/4 of a circle, then assume the height (y) is the same as the
    // radius of the bigger arc.
    if (m_theta >= 270.0F)
    {
        y = javaIntAdd(y, r2InPoints);
    }
    // If the arc is between 1/2 and 3/4 of a circle, then compute the actual height based upon
    // the angle and radius of the bigger arc.
    else if (m_theta >= 180.0F)
    {
        // Math.toRadians(theta - 180): the difference in float arithmetic.
        const double thetaRads = MathUtil::javaToRadians(static_cast<double>(m_theta - 180.0F));
        y                      = javaIntAdd(
            y, MathUtil::javaIntCast((std::cos(thetaRads) * static_cast<double>(r2InPoints)) *
                                     std::tan(thetaRads)));
    }

    m_circleCenterY = y;
    m_circleCenterX = javaIntAdd(r2InPoints, x);

    // Create the larger arc and the smaller arc.
    const FigureArc outerArc =
        FigureArc::byCenter(m_circleCenterX, m_circleCenterY, r2InPoints, 180,
                            static_cast<double>(m_theta), FigureArc::Type::OPEN);
    const FigureArc innerArc =
        FigureArc::byCenter(m_circleCenterX, m_circleCenterY, r1InPoints, 180,
                            static_cast<double>(m_theta), FigureArc::Type::OPEN);

    // Create the line between the start of the larger arc and the start of the smaller arc.
    const int  width = javaIntSubtract(r2InPoints, r1InPoints);
    FigurePath line{FigurePath::Precision::DOUBLE, WindingRule::NON_ZERO};
    line.moveTo(x, y);
    line.lineTo(javaIntAdd(width, x), y);

    // Create the line between the endpoint of the larger arc and the endpoint of the smaller arc.
    FigurePath    closingLine{FigurePath::Precision::DOUBLE, WindingRule::NON_ZERO};
    const Point2D innerArcEndPoint = innerArc.getEndPoint();
    closingLine.moveTo(innerArcEndPoint.x, innerArcEndPoint.y);
    const Point2D outerArcEndPoint = outerArc.getEndPoint();
    closingLine.lineTo(outerArcEndPoint.x, outerArcEndPoint.y);

    // Add all shapes to the polygon path.
    m_gp = FigurePath{FigurePath::Precision::FLOAT, WindingRule::EVEN_ODD};
    m_gp.append(line.segments(), false);
    m_gp.append(FigureShape{outerArc}, false);
    m_gp.append(closingLine.segments(), false);
    m_gp.append(FigureShape{innerArc}, false);

    // Create the glue tab (the ints as floats, which the float path rounds them to).
    m_glueTab1 = FigurePath{FigurePath::Precision::FLOAT, WindingRule::EVEN_ODD};
    m_glueTab1.moveTo(x, y);
    m_glueTab1.lineTo(javaIntAdd(x, kTabOffset), javaIntSubtract(y, kTabOffset));
    m_glueTab1.lineTo(javaIntSubtract(javaIntAdd(width, x), kTabOffset),
                      javaIntSubtract(y, kTabOffset));
    m_glueTab1.lineTo(javaIntAdd(width, x), y);

    // Create tick marks for alignment, 1/4 of the width in from either edge.
    const int fromEdge = width / 4;
    // Upper left
    m_tick1 =
        floatLine(javaIntAdd(x, fromEdge), y, javaIntAdd(x, fromEdge), javaIntAdd(y, kTickLength));
    // Upper right
    const int rightTickX = javaIntSubtract(javaIntAdd(x, width), fromEdge);
    m_tick2              = floatLine(rightTickX, y, rightTickX, javaIntAdd(y, kTickLength));

    m_tick3X = javaIntSubtract(r2InPoints, fromEdge);
    m_tick4X = javaIntAdd(r1InPoints, fromEdge);

    const IntRectangle bounds = IntRectangle::boundsOf(m_gp);
    setSize(bounds.width, javaIntAdd(bounds.height, kTabOffset));
}

PrintStroke PrintableTransition::dashedStroke()
{
    return {1.0F, PrintStroke::Cap::BUTT, PrintStroke::Join::MITER, 10.0F, {4.0F}, 0.0F};
}

std::vector<PrintItem> PrintableTransition::paintComponent() const
{
    return drawAt(translation());
}

std::vector<PrintItem> PrintableTransition::draw() const
{
    return drawAt({0.0, 0.0});
}

std::vector<PrintItem> PrintableTransition::drawAt(Point2D translation) const
{
    // The graphics' transform as Java changes it, from translate(Graphics2D) on: each call draws
    // through the transform of its moment (Graphics2D.draw(): the shape's iterator transformed).
    AffineTransform2D g2;
    g2.translate(translation.x, translation.y);
    const auto drawn = [&g2](const FigurePath& shape, const PrintStroke& stroke) {
        return PrintItem::stroke(g2.createTransformedShape(FigureShape{shape}), stroke,
                                 Color::black());
    };
    // Render it.
    std::vector<PrintItem> items;
    items.reserve(6);
    items.push_back(drawn(m_gp, thinStroke()));
    items.push_back(drawn(m_tick1, thinStroke()));
    items.push_back(drawn(m_tick2, thinStroke()));
    drawAlignmentMarks(g2, m_tick3X, items);
    drawAlignmentMarks(g2, m_tick4X, items);
    items.push_back(drawn(m_glueTab1, dashedStroke()));
    return items;
}

void PrintableTransition::drawAlignmentMarks(AffineTransform2D& g2, int tickX,
                                             std::vector<PrintItem>& items) const
{
    // g2.translate(x, y); g2.rotate(Math.toRadians(-myTheta)); g2.draw(line);
    // g2.rotate(Math.toRadians(myTheta)); g2.translate(-x, -y): the two rotations need not cancel
    // exactly, and what is drawn next carries the difference, as in Java.
    g2.translate(m_circleCenterX, m_circleCenterY);
    g2.rotate(MathUtil::javaToRadians(static_cast<double>(-m_theta)));
    const auto lineX = static_cast<double>(static_cast<float>(javaIntNegate(tickX)));
    items.push_back(PrintItem::stroke(
        g2.createTransformedShape(FigureShape{floatLine(lineX, 0.0, lineX, -kTickLength)}),
        thinStroke(), Color::black()));
    g2.rotate(MathUtil::javaToRadians(static_cast<double>(m_theta)));
    g2.translate(javaIntNegate(m_circleCenterX), javaIntNegate(m_circleCenterY));
}

}  // namespace QtRocket
