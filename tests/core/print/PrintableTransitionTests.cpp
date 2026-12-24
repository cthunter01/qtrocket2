#include "QtRocket/print/PrintableTransition.h"

#include <array>
#include <format>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "print/PrintItemTranscript.h"
#include "print/PrintTemplateDesigns.h"
#include "rocket/TestRockets.h"

// The transition templates against OpenRocket's (commit 5f164fd0e): the edge cases of the
// print-templates scout's probe (PrintTemplatesProbe of the Milestone 8 scouting, its synthetic
// design "edge-transitions"; the golden family print-templates of tools/openrocket-print holds
// the same records), and the transitions of the test designs the scout named, through the probe
// part-templates of tools/openrocket-print/probes (the same notation; the designs settled): sizes
// and fields exactly, coordinates within kTranscriptTolerance (4 decimals).

namespace
{

using QtRocket::LoadedDocument;
using QtRocket::PrintableTransition;
using QtRocket::PrintItem;
using QtRocket::PrintStroke;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::itemsNear;
using QtRocket::Test::loadSettledPrintDesign;
using QtRocket::Test::testDataDir;
using QtRocket::Test::testRocketMakers;
using QtRocket::Test::transitionsToPrint;

// NOLINTBEGIN(modernize-use-designated-initializers): the transcripts' values, row by row
constexpr auto kPLFairingTransition = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,234 L 55,234 M 0,234 C 0,341.5109 80.4763,432.0002 187.2521,444.5506 C 294.0279,457.1009 393.2931,387.7382 418.2221,283.1574 C 443.1511,178.5767 385.8504,71.8931 284.8947,34.9263 M 265.9834,86.5727 L 284.8947,34.9263 M 55,234 C 55,313.6189 114.598,380.6323 193.6725,389.9266 C 272.7471,399.2209 346.2595,347.8533 364.7211,270.4043 C 383.1827,192.9554 340.7477,113.9492 265.9834,86.5727)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 13,234 L 13,242)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 42,234 L 42,242)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 280.4248,47.1336 L 287.937,49.8843)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 270.4533,74.3654 L 277.9655,77.1161)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,234 L 35,199 L 20,199 L 55,234)",
});
constexpr auto kBoosterTailCone     = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,35 L 15,35 M 0,35 C 0,71.4308 21.7273,104.3506 55.2248,118.6728 C 88.7222,132.995 127.5331,125.959 153.871,100.7893 M 143.5077,89.9449 L 153.871,100.7893 M 15,35 C 15,65.4257 33.1459,92.9192 61.1218,104.8806 C 89.0976,116.8419 121.5111,110.9658 143.5077,89.9449)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 3,35 L 3,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 12,35 L 12,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 151.7984,98.6204 L 146.0147,104.1476)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 145.5803,92.1138 L 139.7967,97.6409)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,35 L 35,0 L -20,0 L 15,35)",
});
// equal radii 0 35 ('0.0', '2147483647', '35', '2147483647', '2147483647')
constexpr auto kEqualRadii = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,35 L 0,35 M 0,35 L 0,35 M 0,35)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,35 L 0,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,35 L 0,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M -1,35 L -1,27)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M -1,35 L -1,27)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,35 L 35,0 L -35,0 L 0,35)",
});
// steep 286 323 ('357.22003', '142', '177', '114', '56')
constexpr auto kSteep = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,177 L 114,177 M 0,177 C 0,254.7526 62.5307,318.0464 140.2776,318.9896 C 218.0245,319.9326 282.0721,258.1743 283.9582,180.4445 C 285.8443,102.7148 224.8673,37.9228 147.1662,35.094 C 69.465,32.2652 3.9382,92.4518 0.1671,170.1129 M 114.033,175.642 L 0.1671,170.1129 M 114,177 C 114,192.3315 126.33,204.812 141.6604,204.9979 C 156.9908,205.1839 169.6199,193.0062 169.9918,177.6792 C 170.3637,162.3522 158.34,149.5763 143.0187,149.0185 C 127.6973,148.4608 114.7765,160.3285 114.033,175.642)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 28,177 L 28,185)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 86,177 L 86,185)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 28.1342,171.4709 L 28.5222,163.4804)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 86.0659,174.284 L 86.4539,166.2934)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,177 L 35,142 L 79,142 L 114,177)",
});
// medium 333 357 ('254.55844', '160', '189', '130', '70')
constexpr auto kMedium = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,189 L 120,189 M 0,189 C 0,271.8031 63.1765,340.9261 145.6457,348.3548 C 228.1149,355.7834 302.627,299.0631 317.4244,217.5929 C 332.2218,136.1227 282.415,56.8224 202.6009,34.7756 M 170.6502,150.4439 L 202.6009,34.7756 M 120,189 C 120,209.7008 135.7941,226.9815 156.4114,228.8387 C 177.0287,230.6959 195.6568,216.5158 199.3561,196.1482 C 203.0555,175.7807 190.6037,155.9556 170.6502,150.4439)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 30,189 L 30,197)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 90,189 L 90,197)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 194.6132,63.6927 L 202.3244,65.8227)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 178.6379,121.5268 L 186.3491,123.6569)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,189 L 35,154 L 85,154 L 120,189)",
});
// normal boattail 241 342 ('53.40256', '382', '35', '346', '274')
constexpr auto kNormalBoattail = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,35 L 144,35 M 0,35 C 0,155.8767 57.2106,269.6211 154.2558,341.6865 M 240.107,226.0769 L 154.2558,341.6865 M 144,35 C 144,110.3106 179.6443,181.1775 240.107,226.0769)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 36,35 L 36,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 108,35 L 108,43)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 175.7186,312.7841 L 169.2959,308.0146)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 218.6442,254.9793 L 212.2215,250.2098)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,35 L 35,0 L 109,0 L 144,35)",
});
// pointed 291 271 ('216.0', '141', '117', '106', '35')
constexpr auto kPointed = std::to_array<std::string_view>({
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 0,117 L 141,117 M 0,117 C 0,178.0849 39.3334,232.2227 97.4286,251.099 C 155.5238,269.9753 219.1666,249.2964 255.0714,199.8777 C 290.9762,150.459 290.9762,83.541 255.0714,34.1223 M 141,117 L 255.0714,34.1223 M 141,117 C 141,117 141,117 141,117 C 141,117 141,117 141,117 C 141,117 141,117 141,117)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 35,117 L 35,125)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 106,117 L 106,125)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 226.7558,54.6948 L 231.4581,61.1669)",
    R"(draw w=1 cap=2 join=0 color=0,0,0 : M 169.3156,96.4275 L 174.0179,102.8997)",
    R"(draw w=1 cap=0 join=0 dash=[4]@0 color=0,0,0 : M 0,117 L 35,82 L 106,82 L 141,117)",
});
// NOLINTEND(modernize-use-designated-initializers)

/// A transition of the probe's design "edge-transitions": a conical Transition of fixed radii
/// (new Transition(), the radii not automatic, CONICAL, the radii and the length set).
[[nodiscard]] std::unique_ptr<Transition> edgeTransition(double foreRadius, double aftRadius,
                                                         double length)
{
    auto transition = std::make_unique<Transition>();
    transition->setForeRadiusAutomatic(false);
    transition->setAftRadiusAutomatic(false);
    transition->setShapeType(TransitionShape::CONICAL);
    transition->setForeRadius(foreRadius);
    transition->setAftRadius(aftRadius);
    transition->setLength(length);
    return transition;
}

/// "<width>x<height> centre=(<x>, <y>) ticks=<tick3X>,<tick4X>" of @p part.
[[nodiscard]] std::string transitionFields(const PrintableTransition& part)
{
    return std::format("{}x{} centre=({}, {}) ticks={},{}", part.getWidth(), part.getHeight(),
                       part.getCircleCenterX(), part.getCircleCenterY(), part.getTick3X(),
                       part.getTick4X());
}

/// The fields of a template as transitionFields() writes them.
[[nodiscard]] std::string expectedTransitionFields(int width, int height, int centerX, int centerY,
                                                   int tick3X, int tick4X)
{
    return std::format("{}x{} centre=({}, {}) ticks={},{}", width, height, centerX, centerY, tick3X,
                       tick4X);
}

TEST(PrintableTransition, EqualRadiiGiveTheIntLimitAndPrintNothing)
{
    // The factor is infinite: (int) toPoints() gives Integer.MAX_VALUE for both radii, the angle
    // is 0, and the marks' -tickX, (float) -MAX_VALUE, lands at -1 once the centre's MAX_VALUE is
    // added. JComponent.print() draws nothing for a width of 0; the part keeps its 0 x 35 slot.
    const auto                transition = edgeTransition(0.02, 0.02, 0.05);
    const PrintableTransition part(*transition);
    EXPECT_EQ(part.getTheta(), 0.0F);
    EXPECT_EQ(transitionFields(part),
              expectedTransitionFields(0, 35, 2147483647, 35, 2147483647, 2147483647));
    EXPECT_TRUE(itemsMatchTranscript(part.paintComponent(), kEqualRadii));
    EXPECT_EQ(part.print(), std::vector<PrintItem>{});
}

TEST(PrintableTransition, ASteepOneIsOpenRockets)
{
    // An angle of at least 270 degrees: the centre is r2In below the tab; the glue tab overlaps
    // the sector, as in OpenRocket.
    const auto                transition = edgeTransition(0.01, 0.05, 0.005);
    const PrintableTransition part(*transition);
    EXPECT_EQ(part.getTheta(), 357.22003F);
    EXPECT_EQ(transitionFields(part), expectedTransitionFields(286, 323, 142, 177, 114, 56));
    EXPECT_TRUE(itemsMatchTranscript(part.paintComponent(), kSteep));
}

TEST(PrintableTransition, AMediumOneIsOpenRockets)
{
    // An angle between 180 and 270 degrees: the centre is (int) (cos t r2In tan t) lower.
    const auto                transition = edgeTransition(0.01, 0.04, 0.03);
    const PrintableTransition part(*transition);
    EXPECT_EQ(part.getTheta(), 254.55844F);
    EXPECT_EQ(transitionFields(part), expectedTransitionFields(333, 357, 160, 189, 130, 70));
    EXPECT_TRUE(itemsMatchTranscript(part.paintComponent(), kMedium));
}

TEST(PrintableTransition, ABoattailIsOpenRockets)
{
    // The fore radius larger: the radii are swapped so that r1 is the smaller.
    const auto                transition = edgeTransition(0.02, 0.0125, 0.05);
    const PrintableTransition part(*transition);
    EXPECT_EQ(part.getTheta(), 53.40256F);
    EXPECT_EQ(transitionFields(part), expectedTransitionFields(241, 342, 382, 35, 346, 274));
    EXPECT_TRUE(itemsMatchTranscript(part.paintComponent(), kNormalBoattail));
}

TEST(PrintableTransition, APointedOneHasAnArcOfRadiusZero)
{
    const auto                transition = edgeTransition(0.0, 0.03, 0.04);
    const PrintableTransition part(*transition);
    EXPECT_EQ(part.getTheta(), 216.0F);
    EXPECT_EQ(transitionFields(part), expectedTransitionFields(291, 271, 141, 117, 106, 35));
    EXPECT_TRUE(itemsMatchTranscript(part.paintComponent(), kPointed));
}

TEST(PrintableTransition, TheGlueTabIsDashed)
{
    // new BasicStroke(1.0f, CAP_BUTT, JOIN_MITER, 10.0f, {4.0f}, 0.0f)
    EXPECT_EQ(
        PrintableTransition::dashedStroke(),
        PrintStroke(1.0F, PrintStroke::Cap::BUTT, PrintStroke::Join::MITER, 10.0F, {4.0F}, 0.0F));
}

TEST(PrintableTransition, AtAnOffsetTheDrawingMovesByIt)
{
    // The alignment marks are turned about the centre with the translation composed into one
    // matrix, which may round otherwise than moving the drawing at the origin.
    const auto             transition = edgeTransition(0.01, 0.04, 0.03);
    PrintableTransition    part(*transition);
    std::vector<PrintItem> moved;
    for (const PrintItem& item : part.paintComponent())
    {
        moved.push_back(item.translated(256, 21));
    }
    part.setPrintOffset(256, 21);
    EXPECT_TRUE(itemsNear(part.print(), moved, 1e-9));
}

/// One transition template of a test design: the design, the component's name, the size, the
/// angle, the centre and the ticks.
struct TestDesignTransition
{
    std::string_view design;
    std::string_view name;
    int              width;
    int              height;
    float            theta;
    int              centerX;
    int              centerY;
    int              tick3X;
    int              tick4X;
};

// NOLINTBEGIN(modernize-use-designated-initializers): the probe's values, row by row
constexpr auto kTestDesignTransitions = std::to_array<TestDesignTransition>({
    {"v1.6-boosted-dart.ork", "Transition", 112, 388, 8.997189F, 2254, 35, 2233, 2190},
    {"v1.6-boosted-dart.ork", "Transition", 272, 289, 95.45634F, 248, 35, 237, 215},
    {"v1.6-boosted-dart.ork", "Transition", 696, 420, 159.54486F, 359, 35, 307, 200},
    {"v1.6-boosted-dart.ork", "Transition", 433, 996, 28.70828F, 1999, 35, 1946, 1839},
    {"v1.8-logo-rocket.ork", "Transition", 145, 137, 44.652504F, 145, 35, 109, 36},
    {"v1.8-logo-rocket.ork", "Transition", 246, 251, 29.896372F, 433, 35, 379, 270},
    {"v1.6-apocd.ork", "Transition", 551, 658, 80.891785F, 630, 35, 598, 533},
    {"testrocket makeFalcon9Heavy", "PL Fairing Transition", 444, 459, 249.88881F, 212, 234, 199,
     170},
    {"testrocket makeBeta", "Booster Tail Cone", 154, 133, 133.70064F, 91, 35, 88, 79},
});
// NOLINTEND(modernize-use-designated-initializers)

/// "<name> <fields> theta=<theta>" of every transition template of @p rocket.
[[nodiscard]] std::vector<std::string> transitionLines(const RocketComponent& rocket)
{
    std::vector<std::string> lines;
    for (const Transition* const transition : transitionsToPrint(rocket))
    {
        const PrintableTransition part(*transition);
        lines.push_back(std::format("{} {} theta={}", transition->getName(), transitionFields(part),
                                    part.getTheta()));
    }
    return lines;
}

/// The lines of transitionLines() kTestDesignTransitions gives for @p design.
[[nodiscard]] std::vector<std::string> expectedTransitionLines(std::string_view design)
{
    std::vector<std::string> lines;
    for (const TestDesignTransition& row : kTestDesignTransitions)
    {
        if (row.design == design)
        {
            lines.push_back(
                std::format("{} {} theta={}", row.name,
                            expectedTransitionFields(row.width, row.height, row.centerX,
                                                     row.centerY, row.tick3X, row.tick4X),
                            row.theta));
        }
    }
    return lines;
}

/// Loads the test file @p file of tests/data/ork and compares its transition templates.
void expectTransitionsOfTestFile(std::string_view file)
{
    const Result<LoadedDocument> loaded =
        loadSettledPrintDesign(testDataDir() / "ork" / std::string(file));
    if (!loaded)
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return;
    }
    EXPECT_EQ(transitionLines(loaded->document->getRocket()), expectedTransitionLines(file))
        << file;
}

/// The test rocket of TestRockets' @p method, settled (null, and a failure, when there is none).
[[nodiscard]] std::unique_ptr<Rocket> settledTestRocket(std::string_view method)
{
    for (const auto& maker : testRocketMakers())
    {
        if (maker.method == method)
        {
            std::unique_ptr<Rocket> rocket  = maker.make();
            const Result<int>       settled = QtRocket::settleAutomaticDimensions(*rocket);
            EXPECT_TRUE(settled.has_value()) << method;
            return rocket;
        }
    }
    ADD_FAILURE() << "no test rocket " << method;
    return nullptr;
}

TEST(PrintableTransition, TheTestDesignsTransitionsAreOpenRockets)
{
    expectTransitionsOfTestFile("v1.6-boosted-dart.ork");
    expectTransitionsOfTestFile("v1.8-logo-rocket.ork");
    expectTransitionsOfTestFile("v1.6-apocd.ork");
}

/// Compares the one transition template of the test rocket of @p method with @p lines.
void expectTestRocketTransition(std::string_view method, std::span<const std::string_view> lines)
{
    const std::unique_ptr<Rocket> rocket = settledTestRocket(method);
    if (rocket == nullptr)
    {
        return;
    }
    EXPECT_EQ(transitionLines(*rocket),
              expectedTransitionLines(std::format("testrocket {}", method)));
    const std::vector<const Transition*> transitions = transitionsToPrint(*rocket);
    if (transitions.size() != 1)
    {
        ADD_FAILURE() << method << " has " << transitions.size() << " transition templates";
        return;
    }
    EXPECT_TRUE(
        itemsMatchTranscript(PrintableTransition(*transitions.front()).paintComponent(), lines))
        << method;
}

TEST(PrintableTransition, TheFalconFairingsDevelopmentIsOpenRockets)
{
    // An angle between 180 and 270 degrees on a real design.
    expectTestRocketTransition("makeFalcon9Heavy", kPLFairingTransition);
}

TEST(PrintableTransition, TheBetasTailConesDevelopmentIsOpenRockets)
{
    // A glue tab narrower than its 35-point slants: its top runs backwards, as in OpenRocket.
    expectTestRocketTransition("makeBeta", kBoosterTailCone);
}

}  // namespace
