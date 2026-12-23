#include "QtRocket/print/PrintableComponent.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/PrintableTestSupport.h"

namespace
{

using QtRocket::Color;
using QtRocket::Point2D;
using QtRocket::PrintableComponent;
using QtRocket::PrintItem;
using QtRocket::Test::OutlinePrintable;

/// A PrintableComponent that paints itself, as the Rule does.
class SelfPaintedPrintable : public PrintableComponent
{
public:
    SelfPaintedPrintable() { setSize(176, 176); }

    [[nodiscard]] std::vector<PrintItem> paintComponent() const override
    {
        return {PrintItem::text(PrintItem::Text::RULE_IN_CM, {6, 40}, 10.0F, Color::black())
                    .translated(getOffsetX(), getOffsetY())};
    }
};

TEST(PrintableComponent, APartStartsUnplaced)
{
    const OutlinePrintable part(217, 86);
    EXPECT_EQ(part.getWidth(), 217);
    EXPECT_EQ(part.getHeight(), 86);
    EXPECT_EQ(part.getOffsetX(), 0);
    EXPECT_EQ(part.getOffsetY(), 0);
}

TEST(PrintableComponent, CompareToPutsTheWiderThenTheTallerFirst)
{
    const OutlinePrintable wide(300, 10);
    const OutlinePrintable narrow(100, 500);
    const OutlinePrintable tall(100, 600);
    EXPECT_EQ(narrow.compareTo(wide), 1);
    EXPECT_EQ(wide.compareTo(narrow), -1);
    // Equal widths: other.getHeight() - getHeight(), not just its sign.
    EXPECT_EQ(narrow.compareTo(tall), 100);
    EXPECT_EQ(tall.compareTo(narrow), -100);
    EXPECT_EQ(tall.compareTo(tall), 0);
}

TEST(PrintableComponent, CompareToWrapsAsJavasInts)
{
    // other.getWidth() - getWidth() overflows Java's int: MAX - (-1) is MIN, negative.
    const OutlinePrintable widest(std::numeric_limits<int>::max(), 1);
    const OutlinePrintable negative(-1, 1);
    EXPECT_EQ(negative.compareTo(widest), -1);
    const OutlinePrintable highest(5, std::numeric_limits<int>::max());
    const OutlinePrintable belowZero(5, -2);
    EXPECT_EQ(belowZero.compareTo(highest), std::numeric_limits<int>::min() + 1);
}

[[nodiscard]] std::vector<char> namesInOrder(
    const std::vector<std::unique_ptr<OutlinePrintable>>& parts)
{
    std::vector<char> names;
    names.reserve(parts.size());
    for (const auto& part : parts)
    {
        names.push_back(part->name());
    }
    return names;
}

TEST(PrintableComponent, AStableSortKeepsTiesInOrder)
{
    // PageFitPrintStrategy: Collections.sort(componentToPrint), a stable merge sort.
    std::vector<std::unique_ptr<OutlinePrintable>> parts;
    parts.push_back(std::make_unique<OutlinePrintable>(163, 565, 'a'));
    parts.push_back(std::make_unique<OutlinePrintable>(217, 86, 'b'));
    parts.push_back(std::make_unique<OutlinePrintable>(176, 176, 'c'));
    parts.push_back(std::make_unique<OutlinePrintable>(217, 86, 'd'));
    parts.push_back(std::make_unique<OutlinePrintable>(217, 199, 'e'));
    parts.push_back(std::make_unique<OutlinePrintable>(150, 150, 'f'));
    std::ranges::stable_sort(
        parts, [](const std::unique_ptr<OutlinePrintable>& a,
                  const std::unique_ptr<OutlinePrintable>& b) { return a->compareTo(*b) < 0; });
    EXPECT_EQ(namesInOrder(parts), (std::vector<char>{'e', 'b', 'd', 'c', 'a', 'f'}));
}

TEST(PrintableComponent, AnEmptyPartPrintsNothing)
{
    // JComponent.paint() returns at once when the width or the height is not positive: an
    // equal-radii transition (0 x 35) keeps its place on the page and draws nothing.
    OutlinePrintable zeroWidth(0, 35);
    zeroWidth.setPrintOffset(21, 21);
    EXPECT_TRUE(zeroWidth.print().empty());
    EXPECT_FALSE(zeroWidth.paintComponent().empty());
    EXPECT_TRUE(OutlinePrintable(10, 0).print().empty());
    EXPECT_TRUE(OutlinePrintable(-3, 10).print().empty());
    EXPECT_EQ(OutlinePrintable(1, 1).print().size(), 1U);
}

TEST(PrintableComponent, APartThatPaintsItself)
{
    SelfPaintedPrintable rule;
    rule.setPrintOffset(256, 221);
    const std::vector<PrintItem> items = rule.print();
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(items.front().origin(), Point2D(262, 261));
}

}  // namespace
