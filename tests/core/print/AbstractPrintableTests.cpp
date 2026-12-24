#include "QtRocket/print/AbstractPrintable.h"

#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/PrintableTestSupport.h"

namespace
{

using QtRocket::AbstractPrintable;
using QtRocket::Color;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::PrintStroke;
using QtRocket::Test::OutlinePrintable;

/// A part that moves itself by its own x offset, as PrintableNoseCone.translate() does when the
/// shoulder is wider than the cone (OpenRocket bug 195).
class ShiftedPrintable : public OutlinePrintable
{
public:
    using OutlinePrintable::OutlinePrintable;

protected:
    [[nodiscard]] Point2D translation() const noexcept override
    {
        return {49.0, static_cast<double>(getOffsetY())};
    }
};

TEST(AbstractPrintable, PaintsAtThePrintOffset)
{
    OutlinePrintable part(217, 86);
    EXPECT_EQ(part.paintComponent().front().path().segments(), part.outlineAt(0, 0));
    part.setPrintOffset(256, 21);
    const std::vector<PrintItem> items = part.print();
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(items.front().path().segments(), part.outlineAt(256, 21));
    EXPECT_EQ(items.front().stroke(), PrintStroke(1.0F));
    EXPECT_EQ(items.front().color(), Color::black());
}

TEST(AbstractPrintable, ATemplateMayMoveItselfOtherwise)
{
    ShiftedPrintable part(74, 344);
    part.setPrintOffset(218, 21);
    EXPECT_EQ(part.print().front().path().segments(), part.outlineAt(49, 21));
}

TEST(AbstractPrintable, StrokesAreBasicStrokes)
{
    // thinStroke = new BasicStroke(1.0f), thickStroke = new BasicStroke(4.0f).
    EXPECT_EQ(AbstractPrintable::thinStroke(), PrintStroke(1.0F));
    EXPECT_EQ(AbstractPrintable::thickStroke(), PrintStroke(4.0F));
}

}  // namespace
