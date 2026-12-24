#include "QtRocket/print/AbstractPrintStrategy.h"

#include <limits>
#include <set>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"

// AbstractPrintStrategy: OpenRocket's AbstractPrintStrategy.fitsOnOnePage() and
// shouldPrintStage(), read from its source (no JUnit test covers them).

namespace
{

using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::paperPageSize;
using QtRocket::PaperSize;

namespace AbstractPrintStrategy = QtRocket::AbstractPrintStrategy;

TEST(AbstractPrintStrategy, APartFitsThePageWithinTheMargins)
{
    // Letter, 612 x 792: 570 x 750 within the 21-point margins.
    const PageSize letter = paperPageSize(PaperSize::LETTER);
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(letter, 570, 750));
    EXPECT_FALSE(AbstractPrintStrategy::fitsOnOnePage(letter, 571, 750));
    EXPECT_FALSE(AbstractPrintStrategy::fitsOnOnePage(letter, 570, 751));
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(letter, 217, 86));

    // A4, 595 x 842, and Letter turned, 792 x 612.
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(paperPageSize(PaperSize::A4), 553, 800));
    EXPECT_FALSE(AbstractPrintStrategy::fitsOnOnePage(paperPageSize(PaperSize::A4), 556, 100));
    const PageSize landscape = QtRocket::orient(PaperOrientation::LANDSCAPE, letter);
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(landscape, 750, 570));
    EXPECT_FALSE(AbstractPrintStrategy::fitsOnOnePage(landscape, 163, 571));
}

TEST(AbstractPrintStrategy, APartWithoutAreaFits)
{
    // Math.ceil() of 0 or of a negative ratio is at most 0: an equal-radii transition's template
    // (0 x 35) and a size whose int arithmetic wrapped go to the page-fit layout.
    const PageSize letter = paperPageSize(PaperSize::LETTER);
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(letter, 0, 35));
    EXPECT_TRUE(AbstractPrintStrategy::fitsOnOnePage(letter, std::numeric_limits<int>::min(), 10));
    EXPECT_FALSE(AbstractPrintStrategy::fitsOnOnePage(letter, std::numeric_limits<int>::max(), 10));
}

TEST(AbstractPrintStrategy, PrintsOnlyTheChosenStages)
{
    const std::set<int> stages{0, 2};
    EXPECT_TRUE(AbstractPrintStrategy::shouldPrintStage(stages, 0));
    EXPECT_FALSE(AbstractPrintStrategy::shouldPrintStage(stages, 1));
    EXPECT_TRUE(AbstractPrintStrategy::shouldPrintStage(stages, 2));
}

TEST(AbstractPrintStrategy, PrintsNoStageOfAnEmptySet)
{
    EXPECT_FALSE(AbstractPrintStrategy::shouldPrintStage({}, 0));
}

}  // namespace
