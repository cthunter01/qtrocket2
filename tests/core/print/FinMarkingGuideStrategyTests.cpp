#include "QtRocket/print/FinMarkingGuideStrategy.h"

#include <memory>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"

// FinMarkingGuideStrategy: where OpenRocket's FinMarkingGuideStrategy prints the fin marking
// guide, read from its source (no JUnit test covers it), with OpenRocket bug 194 fixed.

namespace
{

using QtRocket::BodyTube;
using QtRocket::FinMarkingGuide;
using QtRocket::OpenRocketDocument;
using QtRocket::PageSize;
using QtRocket::paperPageSize;
using QtRocket::PaperSize;

namespace FinMarkingGuideStrategy = QtRocket::FinMarkingGuideStrategy;
using QtRocket::FinMarkingGuideStrategy::Layout;

/// A new design whose stage holds a body tube of outer radius @p radius, which holds a launch
/// lug and, with @p fins, a trapezoidal fin set.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> tubeDesign(double radius, bool fins)
{
    std::unique_ptr<OpenRocketDocument> document =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    BodyTube& tube =
        document->getRocket().getStage(0)->addChild(std::make_unique<BodyTube>(0.3, radius));
    tube.setOuterRadiusAutomatic(false);
    tube.setOuterRadius(radius);
    tube.addChild(std::make_unique<QtRocket::LaunchLug>());
    if (fins)
    {
        tube.addChild(std::make_unique<QtRocket::TrapezoidFinSet>());
    }
    return document;
}

TEST(FinMarkingGuideStrategy, TheGuideFitsThePageWithoutMargins)
{
    const PageSize letter = paperPageSize(PaperSize::LETTER);
    EXPECT_TRUE(FinMarkingGuideStrategy::fitsOnOnePage(letter, 612, 792));
    EXPECT_FALSE(FinMarkingGuideStrategy::fitsOnOnePage(letter, 613, 792));
    EXPECT_FALSE(FinMarkingGuideStrategy::fitsOnOnePage(letter, 486, 793));
    // A5, 420 points wide, is narrower than any guide.
    EXPECT_FALSE(FinMarkingGuideStrategy::fitsOnOnePage(paperPageSize(PaperSize::A5), 486, 100));
}

TEST(FinMarkingGuideStrategy, AGuideThatFitsGetsAPageOfItsOwn)
{
    const std::unique_ptr<OpenRocketDocument> design = tubeDesign(0.02, true);
    const FinMarkingGuide                     guide(design->getRocket());
    ASSERT_GT(guide.getHeight(), 0);
    ASSERT_LE(guide.getHeight(), 792);
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(guide, paperPageSize(PaperSize::LETTER)),
              Layout::ONE_PAGE);
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(guide, paperPageSize(PaperSize::A5)),
              Layout::TILED);
}

TEST(FinMarkingGuideStrategy, AGuideTallerThanThePageIsTiled)
{
    const std::unique_ptr<OpenRocketDocument> design = tubeDesign(0.05, true);
    const FinMarkingGuide                     guide(design->getRocket());
    ASSERT_GT(guide.getHeight(), 792);
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(guide, paperPageSize(PaperSize::LETTER)),
              Layout::TILED);
}

TEST(FinMarkingGuideStrategy, AGuideWithoutFinsGetsNoPage)
{
    // OpenRocket bug 194: Java prints a guide that draws nothing on a page of its own, which stays
    // blank (its height counts this tube of a launch lug, which it does not draw; here it is 0).
    const std::unique_ptr<OpenRocketDocument> withLug = tubeDesign(0.02, false);
    const FinMarkingGuide                     guide(withLug->getRocket());
    EXPECT_EQ(guide.getHeight(), 0);
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(guide, paperPageSize(PaperSize::LETTER)),
              Layout::NONE);

    const std::unique_ptr<OpenRocketDocument> empty =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(FinMarkingGuide(empty->getRocket()),
                                                paperPageSize(PaperSize::A5)),
              Layout::NONE);
}

}  // namespace
