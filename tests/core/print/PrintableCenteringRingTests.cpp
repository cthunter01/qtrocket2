#include "QtRocket/print/PrintableCenteringRing.h"

#include <array>
#include <cmath>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/CenteringRingStrategy.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/Error.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplateDesigns.h"

// The centering ring templates against OpenRocket's (commit 5f164fd0e): "A simple model rocket"
// and the synthetic design "edge-rings" of the print-templates scout's probe
// (PrintTemplatesProbe of the Milestone 8 scouting; the golden family print-templates of
// tools/openrocket-print holds the same records, OpenRocket's in its "java" records where
// QtRocket fixes bugs 197 and 198), coordinates within kTranscriptTolerance (4 decimals). Java's
// order of the holes follows identity hashes; here they come in the order of the mounts and of
// their cluster points.

namespace
{

using QtRocket::CenteringRing;
using QtRocket::InnerTube;
using QtRocket::LoadedDocument;
using QtRocket::PrintableCenteringRing;
using QtRocket::PrintItem;
using QtRocket::PrintUnit;
using QtRocket::Result;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::EdgeRingsDesign;
using QtRocket::Test::ExampleSource;
using QtRocket::Test::findGoldenExample;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::itemsNear;
using QtRocket::Test::kTranscriptTolerance;
using QtRocket::Test::loadSettledGoldenExample;
using QtRocket::Test::makeEdgeRingsDesign;

namespace CenteringRingStrategy = QtRocket::CenteringRingStrategy;

constexpr auto kSimpleModelRocketRing = std::to_array<std::string_view>({
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 65.1969,32.5984 C 65.1969,50.602 50.602,65.1969 32.5984,65.1969 C 14.5948,65.1969 0,50.602 0,32.5984 C 0,14.5948 14.5948,0 32.5984,0 C 50.602,0 65.1969,14.5948 65.1969,32.5984 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 65.1969,32.5984 C 65.1969,50.602 50.602,65.1969 32.5984,65.1969 C 14.5948,65.1969 0,50.602 0,32.5984 C 0,14.5948 14.5948,0 32.5984,0 C 50.602,0 65.1969,14.5948 65.1969,32.5984 Z)",
    R"(fill w=1 cap=2 join=0 color=255,255,255 : M 59.5276,32.5984 C 59.5276,47.471 47.471,59.5276 32.5984,59.5276 C 17.7259,59.5276 5.6693,47.471 5.6693,32.5984 C 5.6693,17.7259 17.7259,5.6693 32.5984,5.6693 C 47.471,5.6693 59.5276,17.7259 59.5276,32.5984 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 59.5276,32.5984 C 59.5276,47.471 47.471,59.5276 32.5984,59.5276 C 17.7259,59.5276 5.6693,47.471 5.6693,32.5984 C 5.6693,17.7259 17.7259,5.6693 32.5984,5.6693 C 47.471,5.6693 59.5276,17.7259 59.5276,32.5984 Z)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 27,32 L 37,32)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 32,27 L 32,37)",
});

constexpr auto kOffCentreRingInOpenRocket = std::to_array<std::string_view>({
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 215.4331,107.7165 C 215.4331,167.2067 167.2067,215.4331 107.7165,215.4331 C 48.2263,215.4331 0,167.2067 0,107.7165 C 0,48.2263 48.2263,0 107.7165,0 C 167.2067,0 215.4331,48.2263 215.4331,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 215.4331,107.7165 C 215.4331,167.2067 167.2067,215.4331 107.7165,215.4331 C 48.2263,215.4331 0,167.2067 0,107.7165 C 0,48.2263 48.2263,0 107.7165,0 C 167.2067,0 215.4331,48.2263 215.4331,107.7165 Z)",
    R"(fill w=1 cap=2 join=0 color=255,255,255 : M 141.7323,107.7165 C 141.7323,126.5029 126.5029,141.7323 107.7165,141.7323 C 88.9302,141.7323 73.7008,126.5029 73.7008,107.7165 C 73.7008,88.9302 88.9302,73.7008 107.7165,73.7008 C 126.5029,73.7008 141.7323,88.9302 141.7323,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 141.7323,107.7165 C 141.7323,126.5029 126.5029,141.7323 107.7165,141.7323 C 88.9302,141.7323 73.7008,126.5029 73.7008,107.7165 C 73.7008,88.9302 88.9302,73.7008 107.7165,73.7008 C 126.5029,73.7008 141.7323,88.9302 141.7323,107.7165 Z)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 102,107 L 112,107)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 107,102 L 107,112)",
});

constexpr auto kSplitRing = std::to_array<std::string_view>({
    R"(fill w=1 cap=2 join=0 color=192,192,192 : M 215.4331,107.7165 C 215.4331,167.2067 167.2067,215.4331 107.7165,215.4331 C 48.2263,215.4331 0,167.2067 0,107.7165 C 0,48.2263 48.2263,0 107.7165,0 C 167.2067,0 215.4331,48.2263 215.4331,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 215.4331,107.7165 C 215.4331,167.2067 167.2067,215.4331 107.7165,215.4331 C 48.2263,215.4331 0,167.2067 0,107.7165 C 0,48.2263 48.2263,0 107.7165,0 C 167.2067,0 215.4331,48.2263 215.4331,107.7165 Z)",
    R"(fill w=1 cap=2 join=0 color=255,255,255 : M 198.4252,107.7165 C 198.4252,126.5029 183.1958,141.7323 164.4095,141.7323 C 145.6231,141.7323 130.3937,126.5029 130.3937,107.7165 C 130.3937,88.9302 145.6231,73.7008 164.4095,73.7008 C 183.1958,73.7008 198.4252,88.9302 198.4252,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 198.4252,107.7165 C 198.4252,126.5029 183.1958,141.7323 164.4095,141.7323 C 145.6231,141.7323 130.3937,126.5029 130.3937,107.7165 C 130.3937,88.9302 145.6231,73.7008 164.4095,73.7008 C 183.1958,73.7008 198.4252,88.9302 198.4252,107.7165 Z)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 159,107 L 169,107)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 164,102 L 164,112)",
    R"(fill w=1 cap=2 join=0 color=255,255,255 : M 76.5354,107.7165 C 76.5354,121.8063 65.1134,133.2283 51.0236,133.2283 C 36.9338,133.2283 25.5118,121.8063 25.5118,107.7165 C 25.5118,93.6268 36.9338,82.2047 51.0236,82.2047 C 65.1134,82.2047 76.5354,93.6268 76.5354,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 76.5354,107.7165 C 76.5354,121.8063 65.1134,133.2283 51.0236,133.2283 C 36.9338,133.2283 25.5118,121.8063 25.5118,107.7165 C 25.5118,93.6268 36.9338,82.2047 51.0236,82.2047 C 65.1134,82.2047 76.5354,93.6268 76.5354,107.7165 Z)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 46,107 L 56,107)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 51,102 L 51,112)",
});

/// The drawing of "off-centre ring" and of "long ring" in QtRocket: OpenRocket's disc, and the
/// hole of the mount (outer radius 0.012 m, 34.0157 points) at its radial position 0.015 m
/// (42.5197 points) right of the centre (OpenRocket bugs 197 and 198).
constexpr auto kOffCentreRing = std::to_array<std::string_view>({
    kOffCentreRingInOpenRocket[0],
    kOffCentreRingInOpenRocket[1],
    R"(fill w=1 cap=2 join=0 color=255,255,255 : M 184.252,107.7165 C 184.252,126.5029 169.0226,141.7323 150.2362,141.7323 C 131.4498,141.7323 116.2205,126.5029 116.2205,107.7165 C 116.2205,88.9302 131.4498,73.7008 150.2362,73.7008 C 169.0226,73.7008 184.252,88.9302 184.252,107.7165 Z)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 184.252,107.7165 C 184.252,126.5029 169.0226,141.7323 150.2362,141.7323 C 131.4498,141.7323 116.2205,126.5029 116.2205,107.7165 C 116.2205,88.9302 131.4498,73.7008 150.2362,73.7008 C 169.0226,73.7008 184.252,88.9302 184.252,107.7165 Z)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 145,107 L 155,107)",
    R"(line w=1 cap=2 join=0 color=0,0,0 : M 150,102 L 150,112)",
});

/// Whether @p hole is (@p centerX, @p centerY) with @p radius, within the transcript's 4 decimals.
[[nodiscard]] ::testing::AssertionResult holeIs(const PrintableCenteringRing::Hole& hole,
                                                double centerX, double centerY, double radius)
{
    if (std::abs(static_cast<double>(hole.centerX) - centerX) <= kTranscriptTolerance &&
        std::abs(static_cast<double>(hole.centerY) - centerY) <= kTranscriptTolerance &&
        std::abs(static_cast<double>(hole.radius) - radius) <= kTranscriptTolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << "the hole (" << hole.centerX << ", " << hole.centerY << ") r=" << hole.radius;
}

/// The ring template of the first centering ring of "A simple model rocket".
void expectSimpleModelRocketsRing()
{
    const GoldenExample* const example = findGoldenExample("A simple model rocket.ork");
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = loadSettledGoldenExample(
        *example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const std::vector<const CenteringRing*> rings =
        CenteringRingStrategy::goDeep(loaded.value().document->getRocket());
    ASSERT_EQ(rings.size(), 2U);
    const std::unique_ptr<PrintableCenteringRing> part = CenteringRingStrategy::render(*rings[0]);
    EXPECT_EQ(part->getWidth(), 65);
    EXPECT_EQ(part->getHeight(), 65);
    EXPECT_TRUE(itemsMatchTranscript(part->paintComponent(), kSimpleModelRocketRing));
}

TEST(PrintableCenteringRing, ASimpleModelRocketsIsOpenRockets)
{
    // One mount of a single tube: the hole at the centre with the ring's inner radius, the disc
    // light grey, the hole white, both outlined in black, and the cross at the int centre.
    expectSimpleModelRocketsRing();
}

TEST(PrintableCenteringRing, AtAnOffsetTheDrawingMovesByIt)
{
    const EdgeRingsDesign  design = makeEdgeRingsDesign();
    PrintableCenteringRing part(*design.splitRing,
                                CenteringRingStrategy::findMotorMount(*design.splitRing));
    std::vector<PrintItem> moved;
    for (const PrintItem& item : part.paintComponent())
    {
        moved.push_back(item.translated(198, 439));
    }
    part.setPrintOffset(198, 439);
    EXPECT_TRUE(itemsNear(part.print(), moved, 0.0));
}

TEST(PrintableCenteringRing, AClusteredMountHasAHoleAtEachClusterPoint)
{
    // OpenRocket's holes of "cluster ring": (82.2047, 92.9873), (133.2283, 92.9873) and
    // (107.7165, 137.175), r = 25.5118; here in the order of the mount's cluster points.
    const EdgeRingsDesign        design = makeEdgeRingsDesign();
    const PrintableCenteringRing part(*design.clusterRing,
                                      CenteringRingStrategy::findMotorMount(*design.clusterRing));
    EXPECT_EQ(part.getWidth(), 215);
    EXPECT_EQ(part.getHeight(), 215);
    const std::vector<PrintableCenteringRing::Hole>& holes = part.getInnerCenterPoints();
    ASSERT_EQ(holes.size(), 3U);
    EXPECT_TRUE(holeIs(holes[0], 82.2047, 92.9873, 25.5118));
    EXPECT_TRUE(holeIs(holes[1], 133.2283, 92.9873, 25.5118));
    EXPECT_TRUE(holeIs(holes[2], 107.7165, 137.175, 25.5118));
}

TEST(PrintableCenteringRing, SeveralMountsHaveAHoleEach)
{
    // A split cluster: each single tube at its radial shift with its own outer radius.
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    const auto            part   = CenteringRingStrategy::render(*design.splitRing);
    EXPECT_TRUE(itemsMatchTranscript(part->paintComponent(), kSplitRing));
}

TEST(PrintableCenteringRing, ASingleMountOffTheAxisHasItsHoleWhereItIs)
{
    // OpenRocket bug 197: OpenRocket draws the hole of the one mount of a single tube at the
    // centre, whatever the tube's radial position (0.015 m here), with the ring's inner radius.
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    const auto            part   = CenteringRingStrategy::render(*design.offCentreRing);
    EXPECT_FALSE(itemsMatchTranscript(part->paintComponent(), kOffCentreRingInOpenRocket));
    EXPECT_TRUE(itemsMatchTranscript(part->paintComponent(), kOffCentreRing));
}

TEST(PrintableCenteringRing, ASingleMountOnTheAxisKeepsTheRingsInnerRadius)
{
    // Java's centre hole for a tube on the axis: the ring's inner radius, not the tube's (a ring
    // whose inner radius is set by hand keeps it).
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    design.offCentreRing->setInnerRadiusAutomatic(false);
    design.offCentreRing->setInnerRadius(0.005);
    design.offCentreMount->setRadialPosition(0.0);
    const std::vector<const InnerTube*> mounts{design.offCentreMount};
    const PrintableCenteringRing        part(*design.offCentreRing, mounts);
    ASSERT_EQ(part.getInnerCenterPoints().size(), 1U);
    const auto r = static_cast<double>(static_cast<float>(toPoints(PrintUnit::METERS, 0.005)));
    EXPECT_TRUE(holeIs(part.getInnerCenterPoints().front(), 107.7165, 107.7165, r));
}

TEST(PrintableCenteringRing, WithoutMountsTheHoleIsAtTheCentre)
{
    const EdgeRingsDesign               design = makeEdgeRingsDesign();
    const std::vector<const InnerTube*> none;
    const PrintableCenteringRing        part(*design.clusterRing, none);
    ASSERT_EQ(part.getInnerCenterPoints().size(), 1U);
    EXPECT_TRUE(holeIs(part.getInnerCenterPoints().front(), 107.7165, 107.7165, 25.5118));
}

TEST(PrintableCenteringRing, ARingThatEnclosesItsMountHasItsHole)
{
    // OpenRocket bug 198 (CenteringRingStrategy): OpenRocket finds no mount for "long ring", which
    // encloses "off-centre mount", and draws one hole at the centre; here it finds the mount, whose
    // hole is where the tube is (bug 197).
    const EdgeRingsDesign design = makeEdgeRingsDesign();
    const auto            part   = CenteringRingStrategy::render(*design.longRing);
    EXPECT_FALSE(itemsMatchTranscript(part->paintComponent(), kOffCentreRingInOpenRocket));
    EXPECT_TRUE(itemsMatchTranscript(part->paintComponent(), kOffCentreRing));
}

}  // namespace
