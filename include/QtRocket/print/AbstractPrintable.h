#pragma once

#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket
{

/// The base of the component templates (OpenRocket's Swing gui/print/AbstractPrintable<T>): a
/// part whose drawing is draw() in its own frame, moved by translate(), the print offset unless
/// the template says otherwise. Java's paintComponent() sets the colour black and the thin
/// stroke on the Graphics2D before it translates and calls draw(); here every item carries its
/// own colour and stroke (a template draws black with thinStroke() unless it says otherwise).
///
/// Java's init(T), which the constructor calls, is the template's own constructor here (the
/// part computes its size there, setSize()). createImage(), the 72-dpi raster of the part that the
/// tiling of an oversized part prints (a white image of the part's size with paintComponent() at
/// offset (0, 0), which an oversized part keeps: the page-fit layout never places it), is the
/// GUI's to make from paintComponent(); QtRocket's tiles are vectors (the user's decision U-M8-4
/// of 2026-12-23).
class AbstractPrintable : public PrintableComponent
{
public:
    /// AbstractPrintable.thinStroke: new BasicStroke(1.0f).
    [[nodiscard]] static PrintStroke thinStroke() { return PrintStroke::thin(); }
    /// AbstractPrintable.thickStroke: new BasicStroke(4.0f).
    [[nodiscard]] static PrintStroke thickStroke() { return PrintStroke::thick(); }

    /// paintComponent(Graphics): draw()'s items moved by translate() (PrintItem::translated()).
    /// A template whose drawing turns the graphics (the nose cone, the transition's alignment
    /// marks) overrides it and draws through the graphics' transform as Java changes it
    /// (AffineTransform2D's translate() and rotate()), the translation included: moving the
    /// turned items afterwards would round otherwise than Java's one transform.
    [[nodiscard]] std::vector<PrintItem> paintComponent() const override;

protected:
    AbstractPrintable() = default;

    /// translate(Graphics2D): the move paintComponent() applies to draw()'s items:
    /// (getOffsetX(), getOffsetY()) unless the template overrides it.
    [[nodiscard]] virtual Point2D translation() const noexcept;

    /// draw(Graphics2D): the part's drawing calls in its own frame, in order.
    [[nodiscard]] virtual std::vector<PrintItem> draw() const = 0;
};

}  // namespace QtRocket
