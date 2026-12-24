#include "QtRocket/print/PrintableNoseCone.h"

#include <algorithm>
#include <numbers>
#include <vector>

#include "JavaIntArithmetic.h"
#include "QtRocket/figure/AffineTransform2D.h"
#include "QtRocket/figure/ComponentShape.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/figure/TransitionShapes.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Transformation.h"

namespace QtRocket
{

using Detail::javaIntAdd;

PrintableNoseCone::PrintableNoseCone(const NoseCone& noseCone)
{
    // if (radius < aft) radius = aft: std::max's (a < b) ? b : a, NaN and zeros alike.
    double radius = std::max(noseCone.getForeRadius(), noseCone.getAftRadius());
    // OpenRocket bug 196: the fore shoulder (a flipped cone's) counts as the aft one does; Java
    // reads the aft shoulder only (PrintableNoseCone.java:44). Not flipped, a cone has none.
    const double shoulderRadius =
        std::max(noseCone.getAftShoulderRadius(), noseCone.getForeShoulderRadius());
    // Really odd edge case where the shoulder radius exceeds the radius of the nose cone.
    if (radius < shoulderRadius)
    {
        const double tmp = radius;
        radius           = shoulderRadius;
        // OpenRocket bug 195: Java adds PageFitPrintStrategy.MARGIN here and draws at this x from
        // the page's edge (PrintableNoseCone.java:47, :74-80); the overhang alone moves the
        // drawing from the part's own offset (translation()).
        m_xOffset = MathUtil::javaIntCast(toPoints(PrintUnit::METERS, radius - tmp));
    }
    // OpenRocket bug 196: the height holds the fore shoulder too (Java's, :50, does not).
    setSize(
        javaIntAdd(MathUtil::javaIntCast(toPoints(PrintUnit::METERS, 2 * radius)), 4),
        javaIntAdd(MathUtil::javaIntCast(toPoints(
                       PrintUnit::METERS, noseCone.getLength() + noseCone.getAftShoulderLength() +
                                              noseCone.getForeShoulderLength())),
                   4));

    const double pointsPerMetre = toPoints(PrintUnit::METERS, 1);
    for (const ComponentShape& shape :
         TransitionShapes::getShapesSide(noseCone, Transformation{}, pointsPerMetre))
    {
        m_shapes.push_back(shape.shape());
    }
    if (!m_shapes.empty())
    {
        // Rectangle r = compShapes[0].shape.getBounds(); g2.translate(r.getHeight() / 2, 0);
        m_halfHeight =
            static_cast<double>(IntRectangle::boundsOf(m_shapes.front().bounds()).height) / 2;
    }
    // OpenRocket bug 196: the fore shoulder ends at -length * pointsPerMetre (TransitionShapes);
    // moved down by as much, it starts at the top of the slot.
    m_yOffset = noseCone.getForeShoulderLength() * pointsPerMetre;
}

std::vector<PrintItem> PrintableNoseCone::paintComponent() const
{
    // translate(translation()), then draw(): translate(r.getHeight() / 2, 0) and rotate(PI / 2).
    const Point2D     translation = this->translation();
    AffineTransform2D g2;
    g2.translate(translation.x, translation.y);
    g2.translate(m_halfHeight, 0.0);
    return turnedShapes(g2);
}

Point2D PrintableNoseCone::translation() const noexcept
{
    // OpenRocket bugs 195 and 196: from the part's own offset (Java: (xOffset, getOffsetY()) when
    // xOffset != 0, else the offset).
    return {static_cast<double>(javaIntAdd(getOffsetX(), m_xOffset)),
            static_cast<double>(getOffsetY()) + m_yOffset};
}

std::vector<PrintItem> PrintableNoseCone::draw() const
{
    AffineTransform2D g2;
    g2.translate(m_halfHeight, 0.0);
    return turnedShapes(g2);
}

std::vector<PrintItem> PrintableNoseCone::turnedShapes(AffineTransform2D g2) const
{
    // g2.rotate(Math.PI / 2), which Math.sin(PI / 2) == 1.0 makes the exact quarter turn
    // (AffineTransform.rotate90()); each shape drawn through it (Graphics2D.draw(): its iterator
    // transformed, in doubles).
    g2.rotate(std::numbers::pi / 2);
    std::vector<PrintItem> items;
    items.reserve(m_shapes.size());
    for (const FigureShape& shape : m_shapes)
    {
        items.push_back(
            PrintItem::stroke(g2.createTransformedShape(shape), thinStroke(), Color::black()));
    }
    return items;
}

}  // namespace QtRocket
