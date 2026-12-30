#include "QtRocket/print/FinMarkingGuide.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/FinMarkingGuideStrategy.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintUnit.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "print/FinMarkingGuidePins.h"
#include "print/PrintItemTranscript.h"

// The fin marking guide against OpenRocket's (commit 5f164fd0e; FinMarkingGuidePins.h): the
// drawing calls of two examples and of the print-templates scout's synthetic designs "edge-fins"
// (canted fins, a lug, a rail button, tube fins) and "fmg-three-tubes" (three guides of different
// lengths), each guide's calls Java's within kTranscriptTolerance (4 decimals) and the ints
// exactly, and where QtRocket's fixes of OpenRocket bugs 192, 193 and 209 change what a guide holds
// the calls of the probe's FIXED guide (the family print-templates' FixedFinMarkingGuide: Java's
// drawing code with the fixes; the probe fin-marking-guide of tools/openrocket-print/probes);
// every example's guides, places and size. A guide's calls are its own wherever it is: one that
// bug 193 moves down is compared moved back.

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BugError;
using QtRocket::FinMarkingGuide;
using QtRocket::FreeformFinSet;
using QtRocket::LaunchLug;
using QtRocket::LoadedDocument;
using QtRocket::NoseCone;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::PaperSize;
using QtRocket::PodSet;
using QtRocket::PrintItem;
using QtRocket::PrintUnit;
using QtRocket::RailButton;
using QtRocket::Rectangle2D;
using QtRocket::Result;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::TrapezoidFinSet;
using QtRocket::TubeFinSet;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::ExampleSource;
using QtRocket::Test::FinMarkingGuideExampleRow;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::itemMatchesTranscript;
using QtRocket::Test::itemsMatchTranscript;
using QtRocket::Test::kFinMarkingGuideExamples;

namespace FinMarkingGuideStrategy = QtRocket::FinMarkingGuideStrategy;
namespace MathUtil                = QtRocket::MathUtil;
namespace Pins                    = QtRocket::Test;

/// One guide's expected calls, and how far bug 193 moves QtRocket's guide down from OpenRocket's.
struct ExpectedGuide
{
    std::span<const std::string_view> calls;
    int                               movedDown{0};
};

/// The document of the example @p file, loaded without component presets and settled (null, and
/// a failure, when it does not load).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> settledExample(std::string_view file)
{
    const GoldenExample* const example = QtRocket::Test::findGoldenExample(file);
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example " << file;
        return nullptr;
    }
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(
        *example, ExampleSource::ORIGINAL, DesignFileEnvironment::Presets::NONE);
    if (!loaded)
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return nullptr;
    }
    return std::move(loaded->document);
}

/// Success when @p guide paints the white background over its size and then @p expected's calls
/// in turn, each guide's moved back up by its movedDown.
[[nodiscard]] ::testing::AssertionResult paintsTheGuides(const FinMarkingGuide&         guide,
                                                         std::span<const ExpectedGuide> expected)
{
    const std::vector<PrintItem> items = guide.paintComponent();
    std::size_t                  count = 1;
    for (const ExpectedGuide& one : expected)
    {
        count += one.calls.size();
    }
    if (items.size() != count)
    {
        return ::testing::AssertionFailure()
               << items.size() << " items where " << count << " are expected";
    }
    const std::string background = std::format(
        "fillRect w=1 cap=2 join=0 color=255,255,255 : M 0,0 L {0},0 L {0},{1} L 0,{1} L 0,0 Z",
        guide.getWidth(), guide.getHeight());
    if (const ::testing::AssertionResult result = itemMatchesTranscript(items.front(), background);
        !result)
    {
        return ::testing::AssertionFailure() << "the background: " << result.message();
    }
    std::size_t first = 1;
    for (std::size_t g = 0; g < expected.size(); ++g)
    {
        std::vector<PrintItem> moved;
        moved.reserve(expected[g].calls.size());
        for (std::size_t i = 0; i < expected[g].calls.size(); ++i)
        {
            moved.push_back(items[first + i].translated(0, -expected[g].movedDown));
        }
        if (const ::testing::AssertionResult result =
                itemsMatchTranscript(moved, expected[g].calls);
            !result)
        {
            return ::testing::AssertionFailure() << "guide " << g + 1 << ": " << result.message();
        }
        first += expected[g].calls.size();
    }
    return ::testing::AssertionSuccess();
}

/// The guides of @p guide as the example table describes them: "<tube> at <x>,<y> length
/// <length>: <component>, <component>" for a drawn guide, "<tube> not drawn: ..." for a tube
/// without fins, joined by "; ".
[[nodiscard]] std::string describeGuides(const FinMarkingGuide& guide)
{
    std::string text;
    for (const FinMarkingGuide::Guide& one : guide.getGuides())
    {
        if (!text.empty())
        {
            text += "; ";
        }
        text += one.drawn
                    ? std::format("{} at {},{} length {}:", one.tubeName, one.x, one.y, one.length)
                    : std::format("{} not drawn:", one.tubeName);
        for (std::size_t i = 0; i < one.marks.size(); ++i)
        {
            text += (i == 0 ? " " : ", ") + one.marks[i].name;
        }
    }
    return text;
}

/// Where @p item is drawn: its path's bounds, or for a text its origin (an empty rectangle: how
/// wide a text is, the GUI measures).
[[nodiscard]] Rectangle2D placeOf(const PrintItem& item)
{
    if (item.kind() == PrintItem::Kind::TEXT)
    {
        return {.x = item.origin().x, .y = item.origin().y};
    }
    return item.path().bounds();
}

/// The items of @p guide that reach over its size on any of its four sides (empty when none does).
/// OpenRocket's do above and below (bug 193) and, a long canted fin's cross, to the right
/// ("Simulation extensions": x 951..957 of 486; bug 209).
[[nodiscard]] std::vector<std::string> itemsOutsideTheSize(const FinMarkingGuide& guide)
{
    std::vector<std::string>     outside;
    const std::vector<PrintItem> items = guide.paintComponent();
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        const Rectangle2D place = placeOf(items[i]);
        if (place.x < 0 || place.x + place.width > guide.getWidth() || place.y < 0 ||
            place.y + place.height > guide.getHeight())
        {
            outside.push_back(std::format("item {}", i));
        }
    }
    return outside;
}

/// The centre "<x>,<y>" of every line of a cross in @p guide's drawing, in order: a cross is two
/// lines 6 points wide and high of one centre, in the light grey of the "Front" tab, and no other
/// line of a guide has that size.
[[nodiscard]] std::vector<std::string> crossLineCentres(const FinMarkingGuide& guide)
{
    std::vector<std::string> centres;
    for (const PrintItem& item : guide.paintComponent())
    {
        const Rectangle2D place = placeOf(item);
        if (item.kind() == PrintItem::Kind::STROKE && place.width == 6.0 && place.height == 6.0 &&
            item.color() == FinMarkingGuide::kTabColor)
        {
            centres.push_back(std::format("{},{}", place.x + 3, place.y + 3));
        }
    }
    return centres;
}

/// The x of every canted fin's fore-end line in @p guide's drawing: the dashed upright lines (as
/// texts: GCC's -O3 -Wnull-dereference refuses an EXPECT_EQ of vectors of doubles).
[[nodiscard]] std::vector<std::string> foreEndLines(const FinMarkingGuide& guide)
{
    std::vector<std::string> lines;
    for (const PrintItem& item : guide.paintComponent())
    {
        const Rectangle2D place = placeOf(item);
        if (item.kind() == PrintItem::Kind::STROKE && item.stroke().isDashed() &&
            place.width == 0.0)
        {
            lines.push_back(std::format("{}", place.x));
        }
    }
    return lines;
}

/// The items of @p guide's drawing that begin right of the first column's guides (x 18 to 234): a
/// second guide's, and whatever a mark of the first puts there.
[[nodiscard]] std::vector<PrintItem> itemsRightOfTheFirstGuide(const FinMarkingGuide& guide)
{
    std::vector<PrintItem> items;
    for (const PrintItem& item : guide.paintComponent())
    {
        if (placeOf(item).x > FinMarkingGuide::kMargin + FinMarkingGuide::kGuideWidth)
        {
            items.push_back(item);
        }
    }
    return items;
}

/// The pairs of drawn guides of @p guide that overlap, each with its "Front" tab (empty when
/// none does).
[[nodiscard]] std::vector<std::string> overlappingGuides(const FinMarkingGuide& guide)
{
    std::vector<std::string>                   overlapping;
    const std::vector<FinMarkingGuide::Guide>& guides = guide.getGuides();
    const auto overlap = [](const FinMarkingGuide::Guide& a, const FinMarkingGuide::Guide& b) {
        const int aBottom = a.y + a.length + FinMarkingGuide::kTabHeight;
        const int bBottom = b.y + b.length + FinMarkingGuide::kTabHeight;
        return a.x < b.x + FinMarkingGuide::kGuideWidth &&
               b.x < a.x + FinMarkingGuide::kGuideWidth && a.y < bBottom && b.y < aBottom;
    };
    for (std::size_t i = 0; i < guides.size(); ++i)
    {
        for (std::size_t j = i + 1; j < guides.size(); ++j)
        {
            if (guides[i].drawn && guides[j].drawn && overlap(guides[i], guides[j]))
            {
                overlapping.push_back(std::format("{} and {}", i, j));
            }
        }
    }
    return overlapping;
}

/// The "Front" texts of @p guide's drawing.
[[nodiscard]] std::vector<PrintItem> frontTexts(const FinMarkingGuide& guide)
{
    std::vector<PrintItem> texts;
    for (const PrintItem& item : guide.paintComponent())
    {
        if (item.kind() == PrintItem::Kind::TEXT &&
            item.text() == PrintItem::Text::FIN_MARKING_GUIDE_FRONT)
        {
            texts.push_back(item);
        }
    }
    return texts;
}

/// Success when @p text is the fixed text "Front" (FinMarkingGuide.lbl.Front) of the default
/// size, unturned, right-aligned at @p anchor with its baseline half a line below it.
[[nodiscard]] ::testing::AssertionResult isFrontAt(const PrintItem& text, QtRocket::Point2D anchor)
{
    if (text.kind() != PrintItem::Kind::TEXT ||
        text.text() != PrintItem::Text::FIN_MARKING_GUIDE_FRONT || text.textString() != "Front" ||
        PrintItem::textKey(text.text()) != "FinMarkingGuide.lbl.Front")
    {
        return ::testing::AssertionFailure() << "another text: " << text;
    }
    if (text.origin() != anchor || text.rotation() != 0.0 ||
        text.pointSize() != PrintItem::kDefaultPointSize)
    {
        return ::testing::AssertionFailure() << "another origin, rotation or size: " << text;
    }
    if (text.horizontalAlignment() != PrintItem::HorizontalAlignment::RIGHT ||
        text.verticalAlignment() != PrintItem::VerticalAlignment::HALF_LINE_BELOW)
    {
        return ::testing::AssertionFailure() << "another alignment: " << text;
    }
    return ::testing::AssertionSuccess();
}

/// A new design whose stage holds an ogive nose cone 0.1 long of radius 0.02 (when @p noseCone),
/// as the scout's probe and the probe fin-marking-guide begin theirs.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> newProbeDesign(bool noseCone)
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    if (noseCone)
    {
        document->getRocket().getStage(0)->addChild(
            std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.02));
    }
    return document;
}

/// The print-templates scout's "edge-fins" (PrintTemplatesProbe), built as it builds it but for
/// the fins' tab, which the guide does not draw: a tube of radius 0.0125 with three trapezoidal
/// fins canted 5 degrees and turned 10, a lug at 70 degrees and a rail button at 200 (which
/// RailButton keeps at pi), and a "second tube" of radius 0.02 with four tube fins.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeEdgeFinsDesign()
{
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(true);
    AxialStage&                         stage    = *document->getRocket().getStage(0);
    BodyTube& tube = stage.addChild(std::make_unique<BodyTube>(0.3, 0.02));
    tube.setOuterRadiusAutomatic(false);
    tube.setOuterRadius(0.0125);
    auto fins = std::make_unique<TrapezoidFinSet>(3, 0.06, 0.03, 0.02, 0.04);
    fins->setName("canted fins");
    fins->setCantAngle(MathUtil::javaToRadians(5));
    fins->setBaseRotation(MathUtil::javaToRadians(10));
    tube.addChild(std::move(fins));
    auto lug = std::make_unique<LaunchLug>();
    lug->setName("lug");
    lug->setAngleOffset(MathUtil::javaToRadians(70));
    tube.addChild(std::move(lug));
    auto button = std::make_unique<RailButton>();
    button->setName("button");
    button->setAngleOffset(MathUtil::javaToRadians(200));
    tube.addChild(std::move(button));
    auto second = std::make_unique<BodyTube>(0.3, 0.02);
    second->setName("second tube");
    BodyTube& secondTube = stage.addChild(std::move(second));
    auto      tubeFins   = std::make_unique<TubeFinSet>();
    tubeFins->setName("tube fins");
    tubeFins->setFinCount(4);
    secondTube.addChild(std::move(tubeFins));
    return document;
}

/// The scout's "fmg-three-tubes": tubes 0.3 long of radii 0.05, 0.02 and 0.035, named "tube 1" to
/// "tube 3", each with 3, 4 and 5 trapezoidal fins named "fins 1" to "fins 3".
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeThreeTubesDesign()
{
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    AxialStage&                         stage    = *document->getRocket().getStage(0);
    constexpr std::array                kRadii{0.05, 0.02, 0.035};
    for (std::size_t i = 0; i < kRadii.size(); ++i)
    {
        auto tube = std::make_unique<BodyTube>(0.3, kRadii.at(i));
        tube->setName(std::format("tube {}", i + 1));
        BodyTube& added = stage.addChild(std::move(tube));
        auto      fins =
            std::make_unique<TrapezoidFinSet>(3 + static_cast<int>(i), 0.05, 0.03, 0.02, 0.03);
        fins->setName(std::format("fins {}", i + 1));
        added.addChild(std::move(fins));
    }
    return document;
}

/// The probe fin-marking-guide's "fmg-attachments": a "lug tube" (radius 0.02) with only a "lone
/// lug" at -30 degrees; a "main tube" (0.03) holding a pod set of two pods 0.05 out with a "pod
/// body" (0.01) carrying a "single pod fin" turned 45 degrees, then four fins "negative cant"
/// canted -3 degrees and a "main button" at 45; and a "boattail" transition with freeform "boattail
/// fins".
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeAttachmentsDesign()
{
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(true);
    AxialStage&                         stage    = *document->getRocket().getStage(0);
    auto                                lugTube  = std::make_unique<BodyTube>(0.2, 0.02);
    lugTube->setName("lug tube");
    auto lug = std::make_unique<LaunchLug>();
    lug->setName("lone lug");
    lug->setAngleOffset(MathUtil::javaToRadians(-30));
    stage.addChild(std::move(lugTube)).addChild(std::move(lug));

    auto mainTube = std::make_unique<BodyTube>(0.3, 0.03);
    mainTube->setName("main tube");
    BodyTube& main = stage.addChild(std::move(mainTube));
    auto      pods = std::make_unique<PodSet>();
    pods->setName("pods");
    pods->setInstanceCount(2);
    pods->setRadiusOffset(0.05);
    auto podBody = std::make_unique<BodyTube>(0.1, 0.01);
    podBody->setName("pod body");
    auto podFin = std::make_unique<TrapezoidFinSet>(1, 0.03, 0.02, 0.01, 0.02);
    podFin->setName("single pod fin");
    podFin->setBaseRotation(MathUtil::javaToRadians(45));
    main.addChild(std::move(pods)).addChild(std::move(podBody)).addChild(std::move(podFin));
    auto mainFins = std::make_unique<TrapezoidFinSet>(4, 0.08, 0.04, 0.03, 0.05);
    mainFins->setName("negative cant");
    mainFins->setCantAngle(MathUtil::javaToRadians(-3));
    main.addChild(std::move(mainFins));
    auto button = std::make_unique<RailButton>();
    button->setName("main button");
    button->setAngleOffset(MathUtil::javaToRadians(45));
    main.addChild(std::move(button));

    auto boattail = std::make_unique<Transition>();
    boattail->setName("boattail");
    auto tailFins = std::make_unique<FreeformFinSet>();
    tailFins->setName("boattail fins");
    stage.addChild(std::move(boattail)).addChild(std::move(tailFins));
    return document;
}

/// The guide of a rocket of two tubes of radius 0.0125: the first with one fin of root chord
/// @p rootChord (in metres) canted by @p cantDegrees, the second with three uncanted fins. The
/// first guide is at 18,18 and its fin in its middle, at y 18 + 224.4 / 2: 130.
[[nodiscard]] FinMarkingGuide guideOfACantedFin(double rootChord, double cantDegrees)
{
    const std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    AxialStage&                               stage    = *document->getRocket().getStage(0);
    BodyTube& first = stage.addChild(std::make_unique<BodyTube>(0.6, 0.0125));
    auto      fin   = std::make_unique<TrapezoidFinSet>(1, rootChord, 0.03, 0.02, 0.04);
    fin->setCantAngle(MathUtil::javaToRadians(cantDegrees));
    first.addChild(std::move(fin));
    BodyTube& second = stage.addChild(std::make_unique<BodyTube>(0.3, 0.0125));
    second.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.03));
    return FinMarkingGuide{document->getRocket()};
}

/// A mark of @p kind at @p angle with @p finCount fins, for findRadialOrigin().
[[nodiscard]] FinMarkingGuide::Mark markAt(FinMarkingGuide::MarkKind kind, double angle,
                                           int finCount = 1)
{
    FinMarkingGuide::Mark mark;
    mark.kind     = kind;
    mark.angle    = angle;
    mark.finCount = finCount;
    return mark;
}

TEST(FinMarkingGuide, TheConstantsAreJavas)
{
    EXPECT_EQ(FinMarkingGuide::kMargin, MathUtil::javaIntCast(QtRocket::toPoints(
                                            PrintUnit::INCHES, static_cast<double>(0.25F))));
    EXPECT_EQ(FinMarkingGuide::kGuideWidth,
              MathUtil::javaIntCast(
                  QtRocket::toPoints(PrintUnit::INCHES, FinMarkingGuide::kDefaultGuideWidth)));
    // PAPER_THICKNESS_IN_METERS as Java prints it.
    EXPECT_EQ(FinMarkingGuide::paperThickness(), 1.0E-4);
}

TEST(FinMarkingGuide, ASimpleModelRocketsIsOpenRockets)
{
    // One guide with the launch lug and the three fins; the size holds the tab (OpenRocket bug
    // 193: OpenRocket's is 486 x 240, cutting the tab at y 243.5..263 off).
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("A simple model rocket.ork");
    ASSERT_NE(document, nullptr);
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(guide.getWidth(), 486);
    EXPECT_EQ(guide.getHeight(), 281);
    EXPECT_EQ(guide.getImageWidth(), 511);
    EXPECT_EQ(guide.getImageHeight(), 306);
    const std::array expected{ExpectedGuide{.calls = Pins::kASimpleModelRocketGuide1}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
    EXPECT_EQ(guide.print(), guide.paintComponent());
}

TEST(FinMarkingGuide, FrontIsRightAlignedBeforeTheArrow)
{
    // drawString("Front", 158 - stringWidth - 3, 253 + height / 2 - 3): the item ends 3 points
    // left of the arrow's start (x 158), its baseline half a line below 253 - 3; once for the
    // guide's outline, once more for its several components.
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("A simple model rocket.ork");
    ASSERT_NE(document, nullptr);
    const std::vector<PrintItem> texts = frontTexts(FinMarkingGuide{document->getRocket()});
    ASSERT_EQ(texts.size(), 2U);
    for (const PrintItem& text : texts)
    {
        EXPECT_TRUE(isFrontAt(text, {155, 250}));
    }
}

TEST(FinMarkingGuide, CantedFinsAreOpenRockets)
{
    // "Simulation extensions": a fin canted -3.982 degrees ("CONTROL") and three fin sets canted 1
    // degree, each fin's arrow turned about its ends, the dashed aft and fore lines, the cross and
    // the turned name; two guides in a row. The size is QtRocket's (bug 193), and the second
    // guide's fins, whose root chord is 1404 points long, have no cross (bug 209: OpenRocket draws
    // them at x 951..957, past the width of 486).
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("Simulation extensions.ork");
    ASSERT_NE(document, nullptr);
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(guide.getHeight(), 1305);
    const std::array expected{ExpectedGuide{.calls = Pins::kSimulationExtensionsFixedGuide1},
                              ExpectedGuide{.calls = Pins::kSimulationExtensionsFixedGuide2}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
}

TEST(FinMarkingGuide, ACantedFinsCrossIsAtTheMiddleOfItsRootChord)
{
    // A root chord of 100 mm (283.46 points) is longer than the guide is wide, so its fore end has
    // no line, but its middle is on the guide: Math.round(141.73) right of the left edge, 18.
    const FinMarkingGuide guide = guideOfACantedFin(0.1, 1);
    EXPECT_EQ(foreEndLines(guide), std::vector<std::string>{});
    EXPECT_EQ(crossLineCentres(guide), (std::vector<std::string>{"160,130", "160,130"}));
    // One of 60 mm (170.08 points) has both, the line at 18 + (int) 170.08.
    const FinMarkingGuide shorter = guideOfACantedFin(0.06, 1);
    EXPECT_EQ(foreEndLines(shorter), std::vector<std::string>{"188"});
    EXPECT_EQ(crossLineCentres(shorter), (std::vector<std::string>{"103,130", "103,130"}));
}

TEST(FinMarkingGuide, ACantedFinWhoseMiddleIsAheadOfTheGuideHasNoCross)
{
    // OpenRocket bug 209: OpenRocket draws the cross however long the root chord. The guide is 216
    // points wide: the middle of 151 mm is 214 points from its left edge (the cross's arms reach a
    // point over the right one), that of 152 mm 215, that of 6 inches just 216 and that of 153 mm
    // 217.
    EXPECT_EQ(crossLineCentres(guideOfACantedFin(0.151, 1)),
              (std::vector<std::string>{"232,130", "232,130"}));
    EXPECT_EQ(crossLineCentres(guideOfACantedFin(0.152, 1)),
              (std::vector<std::string>{"233,130", "233,130"}));
    EXPECT_EQ(crossLineCentres(guideOfACantedFin(0.1524, 1)), std::vector<std::string>{});
    EXPECT_EQ(crossLineCentres(guideOfACantedFin(0.153, 1)), std::vector<std::string>{});
}

TEST(FinMarkingGuide, ALongCantedFinMarksNothingOnTheGuideBesideIts)
{
    // OpenRocket bug 209: the middle of a root chord of 176 mm is 249 points from the first
    // guide's left edge, at x 267, on the second guide (x 252 to 468), where OpenRocket draws its
    // cross. The second guide is the one beside an uncanted fin.
    const FinMarkingGuide        guide   = guideOfACantedFin(0.176, 1);
    const std::vector<PrintItem> beside  = itemsRightOfTheFirstGuide(guide);
    const std::vector<PrintItem> without = itemsRightOfTheFirstGuide(guideOfACantedFin(0.176, 0));
    EXPECT_FALSE(beside.empty());
    EXPECT_EQ(beside, without);
    EXPECT_EQ(crossLineCentres(guide), std::vector<std::string>{});
    EXPECT_EQ(itemsOutsideTheSize(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, AFinWithoutCantHasNoCross)
{
    const FinMarkingGuide guide = guideOfACantedFin(0.06, 0);
    EXPECT_EQ(foreEndLines(guide), std::vector<std::string>{});
    EXPECT_EQ(crossLineCentres(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, CantedFinsLugsButtonsAndTubeFinsAreOpenRockets)
{
    const std::unique_ptr<OpenRocketDocument> document = makeEdgeFinsDesign();
    const FinMarkingGuide                     guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide),
              "Body Tube at 18,18 length 225: canted fins, lug, button; "
              "second tube at 252,18 length 358: tube fins");
    EXPECT_EQ(guide.getHeight(), 414);
    const std::array expected{ExpectedGuide{.calls = Pins::kEdgeFinsGuide1},
                              ExpectedGuide{.calls = Pins::kEdgeFinsGuide2}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
    EXPECT_EQ(itemsOutsideTheSize(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, EachComponentIsOnItsNearestBodyTube)
{
    // OpenRocket bug 192: OpenRocket draws ONE guide, "Booster Body Tube" (the last body tube
    // before the sustainer's fins in pre-order) at 18,18 length 302, with the booster's two fin
    // sets, the sustainer's fin set and its rail button; the sustainer's tube has no guide.
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("Parallel booster staging.ork");
    ASSERT_NE(document, nullptr);
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide),
              "Body Tube at 18,18 length 513: Trapezoidal Fin Set, Rail Button; "
              "Booster Body Tube at 252,18 length 302: Trapezoidal Fin Set, Trapezoidal Fin Set");
    EXPECT_EQ(guide.getHeight(), 569);
    const std::array expected{ExpectedGuide{.calls = Pins::kParallelBoosterStagingFixedGuide1},
                              ExpectedGuide{.calls = Pins::kParallelBoosterStagingFixedGuide2}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
}

TEST(FinMarkingGuide, APodsFinsAreOnThePodsTubeAndTheTubesFinsOnTheTube)
{
    // OpenRocket bugs 192 and 193: OpenRocket puts "Vertical stabilizer" (a fin of "Airframe")
    // on "Pod body", and the two ventral fins (of "Airframe" too) on "(phantom body)", the 2-point
    // guide of the stabilizer pod, which it draws at y 160 inside the first guide (18..340).
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("Pods--airframes and winglets.ork");
    ASSERT_NE(document, nullptr);
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide),
              "Airframe at 18,18 length 302: Launch Lug, Wings, Vertical stabilizer, Left ventral "
              "fin, Right ventral fin; (phantom body) at 252,18 length 2: Horizontal stabilizer");
    EXPECT_EQ(guide.getHeight(), 358);
    const std::array expected{ExpectedGuide{.calls = Pins::kPodsAirframesAndWingletsFixedGuide1},
                              ExpectedGuide{.calls = Pins::kPodsAirframesAndWingletsFixedGuide2}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
}

TEST(FinMarkingGuide, AComponentWithoutABodyTubeAboveItIsOnNoGuide)
{
    // OpenRocket bug 192 in P3's synthetic design: OpenRocket puts the main tube's fins and
    // button and the boattail's fins on "pod body" (the last tube before them). Here the
    // boattail's fins have no body tube above them and no guide, and "lug tube", which holds
    // only a lug, is not drawn.
    const std::unique_ptr<OpenRocketDocument> document = makeAttachmentsDesign();
    const FinMarkingGuide                     guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide),
              "lug tube not drawn: lone lug; main tube at 18,18 length 537: negative cant, main "
              "button; pod body at 252,18 length 180: single pod fin");
    EXPECT_EQ(guide.getHeight(), 593);
    const std::array expected{ExpectedGuide{.calls = Pins::kFmgAttachmentsFixedGuide1},
                              ExpectedGuide{.calls = Pins::kFmgAttachmentsFixedGuide2}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
    EXPECT_EQ(itemsOutsideTheSize(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, ARowStartsBelowTheTabsAboveIt)
{
    // OpenRocket bug 193: OpenRocket starts the second row at 18 + 224.x + 18 = 260, inside the
    // first row's "Front" tabs (243.5..263); here at 18 + 225 + 20 + 18 = 281.
    const std::unique_ptr<OpenRocketDocument> document =
        settledExample("Three stage low power rocket.ork");
    ASSERT_NE(document, nullptr);
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(guide.getHeight(), 544);
    const std::array expected{
        ExpectedGuide{.calls = Pins::kThreeStageLowPowerRocketGuide1},
        ExpectedGuide{.calls = Pins::kThreeStageLowPowerRocketGuide2},
        ExpectedGuide{.calls = Pins::kThreeStageLowPowerRocketGuide3, .movedDown = 21}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
    EXPECT_EQ(overlappingGuides(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, ARowIsAsTallAsItsTallestGuide)
{
    // OpenRocket bug 193: OpenRocket starts the second row below the first row's SECOND guide,
    // at 18 + 357.x + 18 = 393, inside the first guide (18..911); here below the first, at
    // 18 + 893 + 20 + 18 = 949.
    const std::unique_ptr<OpenRocketDocument> document = makeThreeTubesDesign();
    const FinMarkingGuide                     guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide),
              "tube 1 at 18,18 length 893: fins 1; tube 2 at 252,18 length 358: fins 2; "
              "tube 3 at 18,949 length 626: fins 3");
    EXPECT_EQ(guide.getHeight(), 1613);
    const std::array expected{
        ExpectedGuide{.calls = Pins::kFmgThreeTubesGuide1},
        ExpectedGuide{.calls = Pins::kFmgThreeTubesGuide2},
        ExpectedGuide{.calls = Pins::kFmgThreeTubesGuide3, .movedDown = 949 - 393}};
    EXPECT_TRUE(paintsTheGuides(guide, expected));
    EXPECT_EQ(overlappingGuides(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, ARocketWithoutFinsDrawsNoGuide)
{
    // A tube with a lug and a rail button but no fins: its guide is not drawn and the size is
    // 486 x 0 (OpenRocket's is 486 x 196, (int) its circumference + 18, for nothing drawn: bug
    // 193), which print() draws nothing of, as JComponent.paint().
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(true);
    BodyTube&                           tube =
        document->getRocket().getStage(0)->addChild(std::make_unique<BodyTube>(0.3, 0.01));
    tube.addChild(std::make_unique<LaunchLug>());
    tube.addChild(std::make_unique<RailButton>());
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide), "Body Tube not drawn: Launch Lug, Rail Button");
    EXPECT_EQ(guide.getWidth(), 486);
    EXPECT_EQ(guide.getHeight(), 0);
    EXPECT_EQ(guide.getImageHeight(), 25);
    EXPECT_EQ(guide.print(), std::vector<PrintItem>{});
    EXPECT_EQ(guide.paintComponent().size(), 1U);
}

TEST(FinMarkingGuide, AnEmptyRocketHasNoGuides)
{
    const std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    const FinMarkingGuide                     guide{document->getRocket()};
    EXPECT_TRUE(guide.getGuides().empty());
    EXPECT_EQ(guide.getHeight(), 0);
    EXPECT_EQ(guide.print(), std::vector<PrintItem>{});
}

TEST(FinMarkingGuide, ASingleAngleGivesTheOppositeOrigin)
{
    using Kind = FinMarkingGuide::MarkKind;
    const std::array lug{markAt(Kind::LAUNCH_LUG, 0.0)};
    EXPECT_EQ(FinMarkingGuide::findRadialOrigin(lug), std::numbers::pi);
    const std::array fin{markAt(Kind::FIN_SET, -std::numbers::pi / 2)};
    EXPECT_DOUBLE_EQ(FinMarkingGuide::findRadialOrigin(fin), std::numbers::pi / 2);
}

TEST(FinMarkingGuide, TheOriginIsInTheMiddleOfTheLargestGap)
{
    using Kind = FinMarkingGuide::MarkKind;
    // Four fins from 0: every gap a quarter turn, so the gap across 2 pi wins (a later one must
    // be strictly larger): its middle, -pi / 4, brought to 7 pi / 4.
    const std::array four{markAt(Kind::FIN_SET, 0.0, 4)};
    EXPECT_DOUBLE_EQ(FinMarkingGuide::findRadialOrigin(four), 7 * std::numbers::pi / 4);
    // Two fins from 1 rad and a lug at 0.5: the largest gap is between the fins, from 1 to
    // 1 + pi.
    const std::array two{markAt(Kind::FIN_SET, 1.0, 2), markAt(Kind::LAUNCH_LUG, 0.5)};
    EXPECT_DOUBLE_EQ(FinMarkingGuide::findRadialOrigin(two), 1.0 + (std::numbers::pi / 2));
    // A tube fin set's fins and a rail button count the same way: 0, pi / 2 and pi, of which
    // the gap across 2 pi is the largest.
    const std::array tubeFins{markAt(Kind::TUBE_FIN_SET, 0.0, 2),
                              markAt(Kind::RAIL_BUTTON, std::numbers::pi / 2)};
    EXPECT_DOUBLE_EQ(FinMarkingGuide::findRadialOrigin(tubeFins), 3 * std::numbers::pi / 2);
}

TEST(FinMarkingGuide, NoMarksHaveNoOrigin)
{
    EXPECT_THROW(static_cast<void>(FinMarkingGuide::findRadialOrigin({})), BugError);
}

TEST(FinMarkingGuide, AHugeAngleDoesNotHang)
{
    // A fin set turned by 1.7e308 radians, which MathUtil::reducePi() leaves at -1.99584e292:
    // Java's loops that bring an angle into [0, 2 pi] would never end (adding 2 pi to it changes
    // nothing). The guide reduces such an angle with std::fmod first, and draws the fins on it.
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    BodyTube&                           tube =
        document->getRocket().getStage(0)->addChild(std::make_unique<BodyTube>(0.3, 0.01));
    auto fins = std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.03);
    fins->setBaseRotation(1.7e308);
    tube.addChild(std::move(fins));
    const FinMarkingGuide guide{document->getRocket()};
    ASSERT_EQ(guide.getGuides().size(), 1U);
    const FinMarkingGuide::Guide& one = guide.getGuides().front();
    ASSERT_EQ(one.marks.size(), 1U);
    EXPECT_GT(std::abs(one.marks.front().angle), 1e290);
    EXPECT_GE(one.radialOrigin, 0.0);
    EXPECT_LE(one.radialOrigin, 2 * std::numbers::pi);
    EXPECT_EQ(itemsOutsideTheSize(guide), std::vector<std::string>{});
}

TEST(FinMarkingGuide, AHugeTubeAndANaNAngleDoNotOverflow)
{
    // A tube of radius 1e300, whose guide length is Integer.MAX_VALUE (and every int after it
    // wraps as Java's), with fins turned by NaN (a NaN origin: every mark at Math.round(NaN), 0):
    // the guide is made and drawn.
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    BodyTube&                           tube =
        document->getRocket().getStage(0)->addChild(std::make_unique<BodyTube>(0.3, 0.01));
    tube.setOuterRadius(1e300);
    auto fins = std::make_unique<TrapezoidFinSet>(4, 0.05, 0.03, 0.02, 0.03);
    fins->setBaseRotation(std::numeric_limits<double>::quiet_NaN());
    fins->setCantAngle(0.1);
    tube.addChild(std::move(fins));
    const FinMarkingGuide guide{document->getRocket()};
    ASSERT_EQ(guide.getGuides().size(), 1U);
    EXPECT_EQ(guide.getGuides().front().length, std::numeric_limits<int>::max());
    EXPECT_TRUE(std::isnan(guide.getGuides().front().radialOrigin));
    EXPECT_FALSE(guide.paintComponent().empty());
}

TEST(FinMarkingGuide, AGuideOfASaturatedLengthStillMakesItsRowAndTheHeight)
{
    // OpenRocket bug 193's sizing beyond the int range: a tube of radius 200 km, whose guide's
    // length saturates at Integer.MAX_VALUE, second in a row after an ordinary guide (200 points
    // with its tab). Its row is as tall as it, and the height the largest int, so the guide is
    // tiled (and a plan refuses its pages): Java's int sum of the length and the tab would wrap
    // below the first guide's, and the height would be 236 points, one page.
    std::unique_ptr<OpenRocketDocument> document = newProbeDesign(false);
    AxialStage&                         stage    = *document->getRocket().getStage(0);
    BodyTube& ordinary = stage.addChild(std::make_unique<BodyTube>(0.3, 0.01));
    ordinary.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.03));
    BodyTube& huge = stage.addChild(std::make_unique<BodyTube>(0.3, 0.01));
    huge.setOuterRadius(2e5);
    huge.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.03));
    const FinMarkingGuide guide{document->getRocket()};
    ASSERT_EQ(guide.getGuides().size(), 2U);
    EXPECT_EQ(guide.getGuides().front().length, 180);
    EXPECT_EQ(guide.getGuides().back().length, std::numeric_limits<int>::max());
    EXPECT_EQ(guide.getGuides().back().y, FinMarkingGuide::kMargin);
    EXPECT_EQ(guide.getHeight(), std::numeric_limits<int>::max());
    EXPECT_EQ(guide.getImageHeight(), std::numeric_limits<int>::max());
    EXPECT_EQ(FinMarkingGuideStrategy::layoutOf(guide, QtRocket::paperPageSize(PaperSize::LETTER)),
              FinMarkingGuideStrategy::Layout::TILED);
}

/// Checks the guide of @p example against its row of the table.
void expectGuideOfExample(const GoldenExample& example)
{
    const FinMarkingGuideExampleRow* row = nullptr;
    for (const FinMarkingGuideExampleRow& candidate : kFinMarkingGuideExamples)
    {
        if (candidate.example == example.file)
        {
            row = &candidate;
        }
    }
    if (row == nullptr)
    {
        ADD_FAILURE() << "no row for " << example.file;
        return;
    }
    const std::unique_ptr<OpenRocketDocument> document = settledExample(example.file);
    if (document == nullptr)
    {
        return;
    }
    const FinMarkingGuide guide{document->getRocket()};
    EXPECT_EQ(describeGuides(guide), row->guides);
    EXPECT_EQ(guide.getWidth(), 486);
    EXPECT_EQ(guide.getHeight(), row->height);
    // OpenRocket bug 193: the drawing stays within the height, which OpenRocket's cuts short
    // (but for "Two stage high power rocket", where it counts two tubes without fins); bug 209:
    // and within the width, which the crosses of the simulation examples' long fins left.
    EXPECT_EQ(itemsOutsideTheSize(guide), std::vector<std::string>{});
    EXPECT_EQ(overlappingGuides(guide), std::vector<std::string>{});
}

class FinMarkingGuideOfExamples : public ::testing::TestWithParam<GoldenExample>
{ };

TEST_P(FinMarkingGuideOfExamples, HoldsEachTubesComponents)
{
    expectGuideOfExample(GetParam());
}

INSTANTIATE_TEST_SUITE_P(Examples, FinMarkingGuideOfExamples,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

TEST(FinMarkingGuideOfExamples, TheTableHoldsEveryExampleOnce)
{
    // As strings: GCC's -O3 -Wnull-dereference refuses an EXPECT_EQ of string_views.
    std::vector<std::string> rows;
    rows.reserve(kFinMarkingGuideExamples.size());
    for (const FinMarkingGuideExampleRow& row : kFinMarkingGuideExamples)
    {
        rows.emplace_back(row.example);
    }
    std::vector<std::string> examples;
    examples.reserve(QtRocket::Test::goldenExamples().size());
    for (const GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        examples.push_back(example.file);
    }
    EXPECT_EQ(rows, examples);
}

}  // namespace
