#include "QtRocket/print/PageTiling.h"

#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/BugError.h"

// PageTiling: OpenRocket's ITextHelper.renderImageAcrossPages(), the crops of a part too large for
// a page. The expected crops are OpenRocket's (commit 5f164fd0e), from the print-templates scout's
// LayoutProbe of the Milestone 8 scouting, which ran Java's loop on the examples' parts (the golden
// family print-templates of tools/openrocket-print holds the same crops in its layouts' "java"
// records): a part's image cut left to right, then down, each crop at most the page less
// twice the 21-point margin.

namespace
{

using QtRocket::IntRectangle;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::paperPageSize;
using QtRocket::PaperSize;

namespace PageTiling = QtRocket::PageTiling;

[[nodiscard]] PageSize letterPortrait()
{
    return paperPageSize(PaperSize::LETTER);
}

[[nodiscard]] PageSize a4Portrait()
{
    return paperPageSize(PaperSize::A4);
}

[[nodiscard]] PageSize letterLandscape()
{
    return QtRocket::orient(PaperOrientation::LANDSCAPE, paperPageSize(PaperSize::LETTER));
}

[[nodiscard]] IntRectangle rect(int x, int y, int width, int height)
{
    return IntRectangle{.x = x, .y = y, .width = width, .height = height};
}

TEST(PageTiling, TheMarginIsThePageFitLayouts)
{
    EXPECT_EQ(PageTiling::kMargin, 21);
}

TEST(PageTiling, ATallPartIsCutDownThePage)
{
    // "Airstart timing"'s nose cone, 556 x 1947, on Letter: 570 x 750 within the margins.
    const std::vector<IntRectangle> expected{rect(0, 0, 556, 750), rect(0, 750, 556, 750),
                                             rect(0, 1500, 556, 447)};
    EXPECT_EQ(PageTiling::crops(556, 1947, letterPortrait()), expected);
    EXPECT_EQ(PageTiling::cropCount(556, 1947, letterPortrait()), 3);
}

TEST(PageTiling, APartWiderAndTallerThanThePageIsCutRowByRow)
{
    // The same nose cone on A4, 553 x 800 within the margins: two crops a row, the second 3
    // points wide.
    const std::vector<IntRectangle> expected{rect(0, 0, 553, 800),    rect(553, 0, 3, 800),
                                             rect(0, 800, 553, 800),  rect(553, 800, 3, 800),
                                             rect(0, 1600, 553, 347), rect(553, 1600, 3, 347)};
    EXPECT_EQ(PageTiling::crops(556, 1947, a4Portrait()), expected);
    EXPECT_EQ(PageTiling::cropCount(556, 1947, a4Portrait()), 6);
}

TEST(PageTiling, AWidePartIsCutAcrossThePage)
{
    // "Simulation extensions"' main fins, 1404 x 525, on Letter portrait and landscape.
    const std::vector<IntRectangle> portrait{rect(0, 0, 570, 525), rect(570, 0, 570, 525),
                                             rect(1140, 0, 264, 525)};
    EXPECT_EQ(PageTiling::crops(1404, 525, letterPortrait()), portrait);
    const std::vector<IntRectangle> landscape{rect(0, 0, 750, 525), rect(750, 0, 654, 525)};
    EXPECT_EQ(PageTiling::crops(1404, 525, letterLandscape()), landscape);
}

TEST(PageTiling, TheLastCropKeepsASliver)
{
    // "Chute release"'s fin, 571 points wide: a page with a strip 1 point wide on Letter, 18 on
    // A4 (kept as OpenRocket's).
    const std::vector<IntRectangle> letter{rect(0, 0, 570, 275), rect(570, 0, 1, 275)};
    EXPECT_EQ(PageTiling::crops(571, 275, letterPortrait()), letter);
    const std::vector<IntRectangle> a4{rect(0, 0, 553, 275), rect(553, 0, 18, 275)};
    EXPECT_EQ(PageTiling::crops(571, 275, a4Portrait()), a4);
}

TEST(PageTiling, AnImageAsLargeAsThePageWithinItsMarginsIsOneCrop)
{
    EXPECT_EQ(PageTiling::crops(570, 750, letterPortrait()),
              std::vector<IntRectangle>{rect(0, 0, 570, 750)});
    EXPECT_EQ(PageTiling::cropCount(570, 750, letterPortrait()), 1);
    EXPECT_EQ(PageTiling::cropCount(571, 751, letterPortrait()), 4);
}

TEST(PageTiling, TheFinMarkingGuidesRasterIsCutAsAPartsImage)
{
    // "Airstart timing"'s guide as OpenRocket sizes it, 486 x 1753: its raster is 25 points
    // larger each way.
    const std::vector<IntRectangle> expected{rect(0, 0, 511, 570), rect(0, 570, 511, 570),
                                             rect(0, 1140, 511, 570), rect(0, 1710, 511, 68)};
    EXPECT_EQ(PageTiling::crops(511, 1778, letterLandscape()), expected);
}

TEST(PageTiling, AnImageWithoutAreaHasNoCrop)
{
    EXPECT_TRUE(PageTiling::crops(0, 100, letterPortrait()).empty());
    EXPECT_TRUE(PageTiling::crops(100, -5, letterPortrait()).empty());
    EXPECT_EQ(PageTiling::cropCount(0, 100, letterPortrait()), 0);
    EXPECT_EQ(PageTiling::cropCount(100, std::numeric_limits<int>::min(), letterPortrait()), 0);
}

TEST(PageTiling, CountsAnImageBeyondTheIntRange)
{
    // A raster size Java's int arithmetic wraps (createImage()'s height + 25).
    const std::int64_t height = std::int64_t{std::numeric_limits<int>::max()} + 25;
    EXPECT_EQ(PageTiling::cropCount(511, height, letterPortrait()), (height + 749) / 750);
}

TEST(PageTiling, FollowsJavasFloatArithmeticBeyondTwoToTheTwentyFour)
{
    // 16777381 = 29434 x 570 + 1 is no float: Java's image width is 16777380 points, and the
    // last column, 1 point wide, is lost (cropCount() counts it).
    const std::vector<IntRectangle> crops = PageTiling::crops(16777381, 10, letterPortrait());
    ASSERT_EQ(crops.size(), 29434U);
    EXPECT_EQ(crops.back(), rect(16776810, 0, 570, 10));
    EXPECT_EQ(PageTiling::cropCount(16777381, 10, letterPortrait()), 29435);
}

TEST(PageTiling, APageSmallerThanItsMarginsIsABug)
{
    const PageSize tiny{.width = 42.0F, .height = 100.0F, .rotation = 0};
    EXPECT_THROW(static_cast<void>(PageTiling::crops(10, 10, tiny)), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(PageTiling::cropCount(10, 10, tiny)), QtRocket::BugError);
}

}  // namespace
