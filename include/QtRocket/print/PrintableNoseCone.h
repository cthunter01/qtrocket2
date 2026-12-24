#pragma once

#include <vector>

#include "QtRocket/figure/AffineTransform2D.h"
#include "QtRocket/figure/FigureShape.h"
#include "QtRocket/print/AbstractPrintable.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

class NoseCone;

/// The nose cone template (OpenRocket's Swing gui/print/PrintableNoseCone): the cone's side
/// profile at 1:1, its tip up and its shoulder below, outlined in black (no fill: the template
/// colours of the print settings are the fin templates' alone).
///
/// The outline is TransitionShapes::getShapesSide() of the cone at the points per metre
/// (toPoints(PrintUnit::METERS, 1)), the shoulders as rectangles after it. Java's draw()
/// translates by half the height of the int bounds of the first shape (Shape.getBounds(),
/// IntRectangle::boundsOf()) and turns by PI / 2, which AffineTransform makes exactly: a point
/// (x, y) of the profile is drawn at (-y + h / 2, x), plus the print offset. The size is
/// ((int) toPoints(2 r) + 4, (int) toPoints(length + aft shoulder length) + 4) with r the larger of
/// the fore and aft radii, or the shoulder's radius when that is larger.
///
/// The part is made from the cone's values at construction and keeps no pointer to it.
///
/// Fixes (the user's decision U-M8-3 of 2026-12-23):
/// - OpenRocket bug 195: when the shoulder is wider than the cone, Java widens the slot and moves
///   the drawing right by the overhang, but to x = xOffset counted from the page's edge
///   (PrintableNoseCone.java:44-48 adds PageFitPrintStrategy.MARGIN to the overhang and :74-80
///   translates to (xOffset, getOffsetY())), whatever the part's place: a cone placed anywhere but
///   the first column is drawn over its neighbours. Here the overhang moves the drawing from the
///   part's own offset: getXOffset() is the overhang alone, and the cone is drawn at its print
///   offset plus it.
/// - OpenRocket bug 196: a flipped cone (a tail cone) has its shoulder at the fore end, which Java
///   neither counts in the size nor makes room for (PrintableNoseCone.java:39-50 reads the aft
///   shoulder only): its shoulder is drawn above the slot, over the part above it or off the
///   page. Here the fore shoulder counts as the aft one does (its radius in the width, its length
///   in the height), and the drawing moves down by its length (getYOffset()), so that it starts
///   at the top of the slot. A cone that is not flipped has no fore shoulder, and nothing
///   changes for it.
class PrintableNoseCone : public AbstractPrintable
{
public:
    /// The template of @p noseCone (Java's constructor and init()).
    explicit PrintableNoseCone(const NoseCone& noseCone);

    /// paintComponent(Graphics): draw()'s turn composed with the translation, as Java2D
    /// concatenates them into one transform (translate, translate by h / 2, rotate by PI / 2:
    /// AffineTransform2D's translate() and rotate()): a point (x, y) of the profile is drawn at
    /// (-y + (translation x + h / 2), x + translation y). (Moving draw()'s items afterwards would
    /// round twice.)
    [[nodiscard]] std::vector<PrintItem> paintComponent() const override;

    /// How far right of its print offset the cone is drawn: the shoulder's overhang beyond the
    /// cone, (int) toPoints(shoulder radius - radius), or 0 (Java's xOffset is this plus
    /// PageFitPrintStrategy.MARGIN, from the page's edge: OpenRocket bug 195).
    [[nodiscard]] int getXOffset() const noexcept { return m_xOffset; }

    /// How far below its print offset the cone is drawn: the fore shoulder's length in points
    /// (the scale of the profile times the length), 0 for a cone that is not flipped (OpenRocket
    /// bug 196).
    [[nodiscard]] double getYOffset() const noexcept { return m_yOffset; }

protected:
    /// translate(Graphics2D): the print offset, moved by getXOffset() and getYOffset().
    [[nodiscard]] Point2D translation() const noexcept override;

    /// draw(Graphics2D) on an untranslated graphics: each shape's outline turned, a thin black
    /// stroke.
    [[nodiscard]] std::vector<PrintItem> draw() const override;

private:
    /// The shapes drawn with the graphics' transform @p g2 turned by rotate(PI / 2), each a thin
    /// black stroke.
    [[nodiscard]] std::vector<PrintItem> turnedShapes(AffineTransform2D g2) const;

    std::vector<FigureShape> m_shapes;
    /// r.getHeight() / 2 of the int bounds r of the first shape.
    double m_halfHeight{0.0};
    int    m_xOffset{0};
    double m_yOffset{0.0};
};

}  // namespace QtRocket
