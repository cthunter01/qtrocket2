#pragma once

#include <vector>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintableComponent.h"

namespace QtRocket
{

/// The rule printed with the templates (OpenRocket's Swing gui/print/components/Rule): a vertical
/// and a horizontal rule of 2 inches meeting at a corner, each with an inch scale (ticks every
/// 1/4, 1/2 and 1 inch, 6, 9 and 14 points long) on one side and a centimetre scale (ticks every
/// 5 and 10 mm, 9 and 14 long) on the other, labelled "in  cm", "cm" and "in" in a font 2 points
/// smaller than the default (10 points; Java's literals, without keys: the GUI shows them through
/// tr()). A user measures it to check that the page was printed at 100 %.
///
/// Its size is 176 x 176 ((int) INCHES.toPoints(2) + 32) but it draws below that, to y = 204, and
/// its labels reach right of it, as in OpenRocket: the 21-point margins of the page-fit layout
/// hold all but the last 7 points of that, so that on a page filled to its foot the lower "in" and
/// the inch ticks run off the paper ("ARC payload rocket" on A5 landscape). The tick positions are
/// Java's double loops, each tick at the int cast of the running sum. Only Orientation::BOTTOM is
/// printed (PrintController); TOP is ported with it.
///
/// Java's rule draws in the colour and the font its Graphics has (a JPanel's foreground and font
/// minus 2 points, black and 12 points in the light look and feel); here its lines and texts are
/// black and its texts 10 points.
class Rule : public PrintableComponent
{
public:
    /// Where the horizontal rule is (the vertical one is always at the left).
    enum class Orientation
    {
        TOP,
        BOTTOM,
    };

    static constexpr int kTiniestTickLength  = 3;
    static constexpr int kMinorTickLength    = 6;
    static constexpr int kMidMajorTickLength = 9;
    static constexpr int kMajorTickLength    = 14;

    /// The texts' size: the default font's 12 points minus 2 (f.deriveFont(f.getSize() - 2.0f)).
    static constexpr float kTextPointSize = PrintItem::kDefaultPointSize - 2.0F;

    /// A rule with its horizontal rule at the top or the bottom (Java's constructor).
    explicit Rule(Orientation orientation);

    [[nodiscard]] Orientation getOrientation() const noexcept { return m_orientation; }

    /// paintComponent(Graphics): the texts, then the rules' lines and ticks (75 drawing calls), at
    /// the print offset.
    [[nodiscard]] std::vector<PrintItem> paintComponent() const override;

private:
    Orientation m_orientation;
};

}  // namespace QtRocket
