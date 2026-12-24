#include "QtRocket/print/PageFitLayout.h"

#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "print/PrintableTestSupport.h"

// PageFitLayout: OpenRocket's PageFitPrintStrategy, the parts that fit a page placed in rows on as
// few pages as it can. The expected places are OpenRocket's (commit 5f164fd0e), from the
// print-templates scout's LayoutProbe of the Milestone 8 scouting (the golden family
// print-templates of tools/openrocket-print holds the same places in its layouts' "java" records),
// with stand-ins of the examples' parts' sizes in the order PrintController adds them (nose cones,
// rings, fins, then the rule).

namespace
{

using QtRocket::PageFitLayout;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::PaperSize;
using QtRocket::Test::OutlinePrintable;

/// The parts of a layout test, each a stand-in of a given size and name.
class LayoutParts
{
public:
    /// Adds a part of @p width x @p height named @p name.
    void add(int width, int height, char name)
    {
        m_parts.push_back(std::make_unique<OutlinePrintable>(width, height, name));
    }

    /// Adds @p count parts of @p width x @p height named @p name.
    void add(int count, int width, int height, char name)
    {
        for (int i = 0; i < count; ++i)
        {
            add(width, height, name);
        }
    }

    /// The pages of laying the parts out on @p pageSize, each "name x,y" per part in the order
    /// placed.
    [[nodiscard]] std::vector<std::vector<std::string>> layOut(const PageSize& pageSize)
    {
        PageFitLayout layout(pageSize);
        for (const std::unique_ptr<OutlinePrintable>& part : m_parts)
        {
            layout.addComponent(*part);
        }
        std::vector<std::vector<std::string>> pages;
        for (const std::vector<std::size_t>& placed : layout.fitPrintComponents())
        {
            std::vector<std::string>& page = pages.emplace_back();
            for (const std::size_t index : placed)
            {
                const OutlinePrintable& part = *m_parts.at(index);
                page.push_back(
                    std::format("{} {},{}", part.name(), part.getOffsetX(), part.getOffsetY()));
            }
        }
        return pages;
    }

private:
    std::vector<std::unique_ptr<OutlinePrintable>> m_parts;
};

using Pages = std::vector<std::vector<std::string>>;

[[nodiscard]] PageSize letter()
{
    return QtRocket::paperPageSize(PaperSize::LETTER);
}

/// "ARC payload rocket"'s parts: the nose cone (N), two centering rings (C), three fins (F) and
/// the rule (R).
[[nodiscard]] LayoutParts arcPayloadRocketParts()
{
    LayoutParts parts;
    parts.add(163, 565, 'N');
    parts.add(2, 156, 156, 'C');
    parts.add(3, 214, 158, 'F');
    parts.add(176, 176, 'R');
    return parts;
}

TEST(PageFitLayout, TheMarginIs21Points)
{
    EXPECT_EQ(PageFitLayout::kMargin, 21);
}

TEST(PageFitLayout, PlacesTheWidestFirstInRowsAsOpenRocket)
{
    // Rows 42 points apart below their tallest part; the nose cone fits no row of the first page.
    LayoutParts parts = arcPayloadRocketParts();
    const Pages expected{{"F 21,21", "F 256,21", "F 21,221", "R 256,221", "C 21,439", "C 198,439"},
                         {"N 21,21"}};
    EXPECT_EQ(parts.layOut(letter()), expected);
}

TEST(PageFitLayout, LaysOutALandscapePageOnItsTurnedSides)
{
    LayoutParts parts = arcPayloadRocketParts();
    const Pages expected{{"F 21,21", "F 256,21", "F 491,21", "R 21,221", "C 218,221", "C 395,221"},
                         {"N 21,21"}};
    EXPECT_EQ(parts.layOut(QtRocket::orient(PaperOrientation::LANDSCAPE, letter())), expected);
}

TEST(PageFitLayout, ARowTakesEveryLaterPartThatFits)
{
    // "Two stage high power rocket" on Letter: a row walks every part not yet placed, so smaller
    // parts fill it after larger ones that do not fit (the rings of 215 below the second fin, the
    // rule beside a ring of 280).
    LayoutParts parts;
    parts.add(6, 280, 280, 'C');
    parts.add(2, 215, 215, 'c');
    parts.add(415, 465, 'f');
    parts.add(415, 554, 'F');
    parts.add(176, 176, 'R');
    const Pages expected{{"F 21,21"},
                         {"f 21,21", "c 21,528", "c 257,528"},
                         {"C 21,21", "R 322,21", "C 21,343"},
                         {"C 21,21", "C 21,343"},
                         {"C 21,21", "C 21,343"}};
    EXPECT_EQ(parts.layOut(letter()), expected);
}

TEST(PageFitLayout, PartsOfOneSizeKeepTheirOrder)
{
    LayoutParts parts;
    parts.add(100, 50, 'a');
    parts.add(100, 60, 'b');
    parts.add(100, 50, 'c');
    parts.add(100, 50, 'd');
    const Pages expected{{"b 21,21", "a 142,21", "c 263,21", "d 384,21"}};
    EXPECT_EQ(parts.layOut(letter()), expected);
}

TEST(PageFitLayout, APartWithoutAreaKeepsItsPlace)
{
    // An equal-radii transition's template, 0 x 35: placed beside the rule, the row advancing by
    // the margin alone.
    LayoutParts parts;
    parts.add(0, 35, 'T');
    parts.add(176, 176, 'R');
    parts.add(10, 10, 'x');
    const Pages expected{{"R 21,21", "x 218,21", "T 249,21"}};
    EXPECT_EQ(parts.layOut(letter()), expected);
}

TEST(PageFitLayout, NoPartsNoPages)
{
    LayoutParts parts;
    EXPECT_TRUE(parts.layOut(letter()).empty());
}

TEST(PageFitLayout, APartLargerThanAnEmptyPageGetsAPageOfItsOwn)
{
    // Java loops forever on such a part (which no strategy sends there): here it is left at the
    // margins on a page of its own once no part fits an empty page, and the layout goes on.
    LayoutParts parts;
    parts.add(571, 100, 'W');
    parts.add(100, 751, 'H');
    parts.add(100, 100, 'x');
    const Pages expected{{"x 21,21"}, {"W 21,21"}, {"H 21,21"}};
    EXPECT_EQ(parts.layOut(letter()), expected);
}

TEST(PageFitLayout, SizesJavasIntArithmeticWrapsAreLaidOut)
{
    // Sizes an int cast saturated and an addition wrapped: Java's checks wrap as here; the order
    // compares the sizes exactly (Java's compareTo() is inconsistent there). Every part is placed
    // once and the layout ends.
    constexpr int kMax = std::numeric_limits<int>::max();
    constexpr int kMin = std::numeric_limits<int>::min();
    LayoutParts   parts;
    parts.add(100, 100, 'n');
    parts.add(kMin + 3, 50, 'w');
    parts.add(kMax, kMax, 'M');
    parts.add(-5, kMin + 3, 'v');
    const Pages pages  = parts.layOut(letter());
    std::size_t placed = 0;
    for (const std::vector<std::string>& page : pages)
    {
        placed += page.size();
    }
    EXPECT_EQ(placed, 4U);
    ASSERT_FALSE(pages.empty());
    EXPECT_EQ(pages.front().front(), "M 21,21");
}

}  // namespace
