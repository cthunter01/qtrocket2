// CaliperSnapGolden: the snap targets of the design view's calipers
// (CaliperSnapRegistry::figureSnapTargets()) of the sixteen examples and the test rockets makeBeta
// and makeFalcon9Heavy, in the side, top and back views, both caliper modes and two rotations,
// against OpenRocket's (the gui-pins family "calipers": tests/data/goldens/gui/calipers/
// snap-targets.json, CaliperSnapPins.h), which hold QtRocket's fixes of OpenRocket's bugs 86 and
// 87; and CaliperSnapSearch's two searches at each target's anchor pixel against what OpenRocket's
// CaliperManager found there. OpenRocket collects the targets in the order of a HashMap keyed by
// component; the probe sorted them into tree order, QtRocket's (U-M5-7 (10)), so the lists compare
// in order, and the searches' ties go to the first target in that order in both.
//
// The CG and CP targets come from the CG and CP of the table (the scenario's inputs, as
// RocketPanel gives them to the calipers); the GUI's caliper tests compare the design view's own
// carets and the calipers' initial positions with the table.

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <numbers>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapRegistry.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Uuid.h"
#include "figure/CaliperSnapPinChecks.h"
#include "figure/CaliperSnapPins.h"
#include "figure/DesignPinSupport.h"
#include "figure/FigureTestSupport.h"
#include "goldens/GoldenData.h"

namespace
{

using QtRocket::CaliperMode;
using QtRocket::CaliperSnapTarget;
using QtRocket::FigureView;
using QtRocket::Point2D;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::Test::CaliperSnapBlockPin;
using QtRocket::Test::CaliperSnapDesignPin;
using QtRocket::Test::CaliperSnapPins;
using QtRocket::Test::CaliperSnapScenarioPin;
using QtRocket::Test::CaliperSnapSearchCheck;
using QtRocket::Test::CaliperSnapTargetPin;
using QtRocket::Test::PinnedDesign;

namespace CaliperSnapRegistry = QtRocket::CaliperSnapRegistry;

/// A design of the table: the arguments of loadPinnedDesign().
struct CaliperSnapDesign
{
    std::string_view source;
    std::string_view name;
};

/// What GoogleTest prints for the design of a test that failed: its source and name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const CaliperSnapDesign& design, std::ostream* out)
{
    *out << design.source << " " << design.name;
}

/// The designs of the table, in its order (the probe's: the examples by file name, as Java's
/// String.compareTo sorts them, then the test rockets).
constexpr std::array<CaliperSnapDesign, 18> kDesigns{{
    {.source = "example", .name = "3D printable nose cone and fins.ork"},
    {.source = "example", .name = "A simple model rocket.ork"},
    {.source = "example", .name = "ARC payload rocket.ork"},
    {.source = "example", .name = "Airstart timing.ork"},
    {.source = "example", .name = "Chute release.ork"},
    {.source = "example", .name = "Clustered motors.ork"},
    {.source = "example", .name = "Deployable payload.ork"},
    {.source = "example", .name = "Dual parachute deployment.ork"},
    {.source = "example", .name = "Parallel booster staging.ork"},
    {.source = "example", .name = "Pods--airframes and winglets.ork"},
    {.source = "example", .name = "Pods--powered with recovery deployment.ork"},
    {.source = "example", .name = "Simulation extensions.ork"},
    {.source = "example", .name = "Simulation scripting.ork"},
    {.source = "example", .name = "Three stage low power rocket.ork"},
    {.source = "example", .name = "Tube fin rocket.ork"},
    {.source = "example", .name = "Two stage high power rocket.ork"},
    {.source = "testrocket", .name = "makeBeta"},
    {.source = "testrocket", .name = "makeFalcon9Heavy"},
}};

/// A coordinate no target has, for a missing optional one: every comparison with it fails.
constexpr QtRocket::Coordinate kNoCoordinate(std::numeric_limits<double>::quiet_NaN(),
                                             std::numeric_limits<double>::quiet_NaN(),
                                             std::numeric_limits<double>::quiet_NaN());

/// The table, or null after reporting why it cannot be read.
[[nodiscard]] const CaliperSnapPins* pinsOrFail()
{
    const QtRocket::Result<CaliperSnapPins>& pins = QtRocket::Test::caliperSnapPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().toString();
        return nullptr;
    }
    return &*pins;
}

/// The figure position of an optional caret, NaN for none (figureSnapTargets() adds no target).
[[nodiscard]] Point2D caretOrNaN(const std::optional<Point2D>& caret) noexcept
{
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    return caret.value_or(Point2D{kNaN, kNaN});
}

/// What was compared of a design: targets, search answers, and the answers that differ from
/// OpenRocket's by a tie only.
struct Compared
{
    std::size_t targets{};
    std::size_t answers{};
    std::size_t ties{};
};

/// The mismatches of QtRocket's targets and searches of @p block, for each of its modes, in
/// @p scenario of the design @p rocket (tree order @p order).
void compareBlock(std::vector<std::string>& lines, Compared& compared, const Rocket& rocket,
                  std::span<const RocketComponent* const> order,
                  const CaliperSnapScenarioPin& scenario, const CaliperSnapBlockPin& block,
                  const std::string& where)
{
    for (std::size_t k = 0; k < block.modes.size(); ++k)
    {
        const CaliperMode                    mode    = block.modes[k];
        const std::vector<CaliperSnapTarget> targets = CaliperSnapRegistry::figureSnapTargets(
            rocket.getSelectedConfiguration(), scenario.view, scenario.rotation, mode,
            caretOrNaN(scenario.cg), caretOrNaN(scenario.cp));
        const std::string here = std::format("{} {}", where, QtRocket::caliperModeName(mode));
        for (std::string& line :
             QtRocket::Test::caliperSnapTargetMismatches(targets, block, order, here))
        {
            lines.push_back(std::move(line));
        }
        CaliperSnapSearchCheck check =
            QtRocket::Test::checkCaliperSnapSearches(targets, scenario, block, k, here);
        for (std::string& line : check.mismatches)
        {
            lines.push_back(std::move(line));
        }
        compared.targets += targets.size();
        compared.answers += check.compared;
        compared.ties += check.ties;
    }
}

/// The mismatches of the design @p rocket against its pins @p pin: its components' classes in
/// tree order, then every scenario's blocks.
[[nodiscard]] std::vector<std::string> designMismatches(const CaliperSnapDesignPin& pin,
                                                        const Rocket& rocket, Compared& compared)
{
    std::vector<std::string>                  lines;
    const std::vector<const RocketComponent*> order = QtRocket::Test::treeOrder(rocket);
    std::vector<std::string>                  classes;
    classes.reserve(order.size());
    for (const RocketComponent* component : order)
    {
        classes.emplace_back(QtRocket::className(component->kind()));
    }
    if (classes != pin.components)
    {
        lines.emplace_back("the components differ from OpenRocket's tree");
        return lines;
    }
    for (const CaliperSnapScenarioPin& scenario : pin.scenarios)
    {
        const std::string where = std::format(
            "{} rotated by {}", QtRocket::figureViewName(scenario.view), scenario.rotation);
        for (const CaliperSnapBlockPin& block : scenario.blocks)
        {
            compareBlock(lines, compared, rocket, order, scenario, block, where);
        }
    }
    return lines;
}

/// One design of the table.
class CaliperSnapGolden : public ::testing::TestWithParam<CaliperSnapDesign>
{ };

// Every target of every scenario and mode of the design is OpenRocket's (its fixes of bugs 86 and
// 87 included), in tree order: component, type, orientation, description and coordinates; and at
// each target's anchor pixel, the snap mode's and the drag's searches find OpenRocket's target, or
// one that ties with it to the last bits.
TEST_P(CaliperSnapGolden, TargetsAndSearchesAsOpenRocketsWithBugs86And87Fixed)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    const CaliperSnapDesignPin* pin = pins->find(GetParam().source, GetParam().name);
    ASSERT_NE(pin, nullptr) << "the table has no design " << GetParam().name;
    const PinnedDesign design = QtRocket::Test::loadPinnedDesign(pin->source, pin->name);
    ASSERT_TRUE(design.isLoaded());
    Compared compared;
    EXPECT_EQ(designMismatches(*pin, design.rocket(), compared),
              QtRocket::Test::noGoldenMismatches());
    EXPECT_GT(compared.targets, 0U);
    RecordProperty("targets", static_cast<int>(compared.targets));
    RecordProperty("answers", static_cast<int>(compared.answers));
    RecordProperty("ties", static_cast<int>(compared.ties));
}

[[nodiscard]] std::string designTestName(const ::testing::TestParamInfo<CaliperSnapDesign>& param)
{
    return QtRocket::Test::pinnedDesignTestName(param.param.source, param.param.name);
}

INSTANTIATE_TEST_SUITE_P(Pins, CaliperSnapGolden, ::testing::ValuesIn(kDesigns), designTestName);

// ---------------------------------------------------------------------------------------------
// The table itself

// The table comes from the OpenRocket commit of the goldens' manifest.
TEST(CaliperSnapGoldenTable, IsOfTheGoldensOpenRocketCommit)
{
    const auto manifest = QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(manifest.has_value()) << manifest.error().toString();
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->schemaVersion, QtRocket::Test::kCaliperSnapPinsSchemaVersion);
    EXPECT_EQ(pins->openrocketCommit, manifest->openrocketCommit);
}

/// "<source> <name>" of each design of @p pins.
[[nodiscard]] std::vector<std::string> designNames(const CaliperSnapPins& pins)
{
    std::vector<std::string> names;
    names.reserve(pins.designs.size());
    for (const CaliperSnapDesignPin& design : pins.designs)
    {
        names.push_back(design.source + " " + design.name);
    }
    return names;
}

/// "<source> <name>" of each design of kDesigns.
[[nodiscard]] std::vector<std::string> testedDesignNames()
{
    std::vector<std::string> names;
    names.reserve(kDesigns.size());
    for (const CaliperSnapDesign& design : kDesigns)
    {
        names.push_back(std::format("{} {}", design.source, design.name));
    }
    return names;
}

/// "<view> <rotation in degrees>" of each scenario of @p design.
[[nodiscard]] std::vector<std::string> scenarioNames(const CaliperSnapDesignPin& design)
{
    std::vector<std::string> names;
    names.reserve(design.scenarios.size());
    for (const CaliperSnapScenarioPin& scenario : design.scenarios)
    {
        names.push_back(std::format("{} {}", QtRocket::figureViewName(scenario.view),
                                    std::round(scenario.rotation * 180 / std::numbers::pi)));
    }
    return names;
}

/// The scenarios the table holds of the design @p name, as scenarioNames() writes them: every
/// design in the side and back views, four examples and makeBeta in the top view, three examples
/// and makeFalcon9Heavy rotated by 30 degrees (makeFalcon9Heavy in the side view only).
[[nodiscard]] std::vector<std::string> expectedScenarioNames(std::string_view name)
{
    if (name == "A simple model rocket.ork" || name == "Pods--airframes and winglets.ork")
    {
        return {"SIDE 0", "TOP 0", "BACK 0", "SIDE 30", "BACK 30"};
    }
    if (name == "Clustered motors.ork" || name == "Parallel booster staging.ork" ||
        name == "makeBeta")
    {
        return {"SIDE 0", "TOP 0", "BACK 0"};
    }
    if (name == "Chute release.ork")
    {
        return {"SIDE 0", "BACK 0", "SIDE 30", "BACK 30"};
    }
    if (name == "makeFalcon9Heavy")
    {
        return {"SIDE 0", "BACK 0", "SIDE 30"};
    }
    return {"SIDE 0", "BACK 0"};
}

/// "<design>: <scenarios>" of each design of @p pins whose scenarios are not
/// expectedScenarioNames().
[[nodiscard]] std::vector<std::string> unexpectedScenarios(const CaliperSnapPins& pins)
{
    std::vector<std::string> lines;
    for (const CaliperSnapDesignPin& design : pins.designs)
    {
        const std::vector<std::string> names = scenarioNames(design);
        if (names != expectedScenarioNames(design.name))
        {
            std::string line = design.name + ":";
            for (const std::string& name : names)
            {
                line += " " + name;
            }
            lines.push_back(std::move(line));
        }
    }
    return lines;
}

// The table holds the designs this test compares, in its order, and their scenarios
// (expectedScenarioNames()).
TEST(CaliperSnapGoldenTable, HoldsTheDesignsOfTheGoldenAndTheirScenarios)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(designNames(*pins), testedDesignNames());
    EXPECT_EQ(unexpectedScenarios(*pins), QtRocket::Test::noGoldenMismatches());
}

/// "<design> <view> <rotation>: <modes of each block>" of each scenario whose blocks are not one
/// block of both modes in the back view and a block of each mode in the side and top views.
[[nodiscard]] std::vector<std::string> unexpectedBlocks(const CaliperSnapPins& pins)
{
    std::vector<std::string> lines;
    for (const CaliperSnapDesignPin& design : pins.designs)
    {
        for (const CaliperSnapScenarioPin& scenario : design.scenarios)
        {
            std::string modes;
            for (const CaliperSnapBlockPin& block : scenario.blocks)
            {
                modes += " [";
                for (const CaliperMode mode : block.modes)
                {
                    modes += QtRocket::caliperModeName(mode);
                    modes += ' ';
                }
                modes += ']';
            }
            const std::string expected = scenario.view == FigureView::BACK
                                             ? " [VERTICAL HORIZONTAL ]"
                                             : " [VERTICAL ] [HORIZONTAL ]";
            if (modes != expected)
            {
                lines.push_back(std::format("{} {} {}:{}", design.name,
                                            QtRocket::figureViewName(scenario.view),
                                            scenario.rotation, modes));
            }
        }
    }
    return lines;
}

// OpenRocket's targets of the back view do not depend on the caliper mode (the probe checked the
// two lists, OpenRocket's and QtRocket's, target for target), so a back view has one block for
// both modes; the side and top views have a block for each.
TEST(CaliperSnapGoldenTable, TheBackViewsTargetsServeBothModes)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(unexpectedBlocks(*pins), QtRocket::Test::noGoldenMismatches());
}

/// The number of targets of @p pins that a fix of bug @p bug changes, and the lines of those
/// that are not of the components and features the fix is of, or not changed by it.
struct FixedTargets
{
    std::size_t              count{};
    std::vector<std::string> unexpected;
};

/// Whether OpenRocket's coordinates of @p target differ from QtRocket's.
[[nodiscard]] bool openRocketsDiffer(const CaliperSnapTargetPin& target)
{
    if (!target.openRocket.has_value())
    {
        return false;
    }
    const auto differs = [](const QtRocket::Coordinate& a, const QtRocket::Coordinate& b) {
        return !QtRocket::Test::figureValueNear(a.x, b.x, 1e-15) ||
               !QtRocket::Test::figureValueNear(a.y, b.y, 1e-15) ||
               !QtRocket::Test::figureValueNear(a.z, b.z, 1e-15);
    };
    const auto& own = *target.openRocket;
    return differs(own.start, target.start) ||
           (own.end.has_value() && target.end.has_value() && differs(*own.end, *target.end));
}

/// Whether the fix of @p bug may change a target of @p feature of a component of @p className.
[[nodiscard]] bool fixApplies(int bug, std::string_view className,
                              const CaliperSnapTargetPin& target)
{
    if (bug == 86)
    {
        return className == "NoseCone" || className == "Transition";
    }
    return bug == 87 && className == "EllipticalFinSet" && target.description == "Fin top";
}

[[nodiscard]] FixedTargets fixedTargets(const CaliperSnapPins& pins, int bug)
{
    FixedTargets fixed;
    for (const CaliperSnapDesignPin& design : pins.designs)
    {
        for (const CaliperSnapScenarioPin& scenario : design.scenarios)
        {
            for (const CaliperSnapBlockPin& block : scenario.blocks)
            {
                for (const CaliperSnapTargetPin& target : block.targets)
                {
                    if (!target.openRocket.has_value() || target.openRocket->bug != bug)
                    {
                        continue;
                    }
                    ++fixed.count;
                    const std::string& className = design.components.at(target.treeIndex);
                    if (!fixApplies(bug, className, target) || !openRocketsDiffer(target))
                    {
                        fixed.unexpected.push_back(
                            std::format("{} {} {}: {} [{}]", design.name,
                                        QtRocket::figureViewName(scenario.view), scenario.rotation,
                                        className, target.description));
                    }
                }
            }
        }
    }
    return fixed;
}

// Where the table holds OpenRocket's own coordinates beside QtRocket's, they differ, and they are
// of the targets the fixes are of: bug 86 those of a nose cone or transition, bug 87 the "Fin top"
// of an elliptical fin set. Both fixes show in the table.
TEST(CaliperSnapGoldenTable, OnlyBugs86And87ChangeOpenRocketsTargets)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    const FixedTargets bug86 = fixedTargets(*pins, 86);
    const FixedTargets bug87 = fixedTargets(*pins, 87);
    EXPECT_GT(bug86.count, 0U);
    EXPECT_GT(bug87.count, 0U);
    EXPECT_EQ(bug86.unexpected, QtRocket::Test::noGoldenMismatches());
    EXPECT_EQ(bug87.unexpected, QtRocket::Test::noGoldenMismatches());
}

/// The target @p index of the block for @p mode in the scenario @p view, @p rotation of the
/// design @p name; fails the test and returns an empty target when there is none.
[[nodiscard]] CaliperSnapTargetPin pinnedTarget(const CaliperSnapPins& pins, std::string_view name,
                                                FigureView view, CaliperMode mode,
                                                std::size_t index)
{
    const CaliperSnapDesignPin* design = pins.find("example", name);
    if (design != nullptr)
    {
        for (const CaliperSnapScenarioPin& scenario : design->scenarios)
        {
            for (const CaliperSnapBlockPin& block : scenario.blocks)
            {
                if (scenario.view == view && scenario.rotation == 0 &&
                    block.modes.front() == mode && index < block.targets.size())
                {
                    return block.targets[index];
                }
            }
        }
    }
    ADD_FAILURE() << "no target " << index << " of " << name;
    return {};
}

// Bug 86 in the top view of "A simple model rocket": OpenRocket's vertical target of the nose
// cone's aft end is a line of no length on the axis (its two ends (0.1, +-0.0125, 0) went through
// the view's quarter turn into z), QtRocket's the end's outline from -0.0125 to 0.0125, as the
// figure draws it; its fore end, of radius 0, is a point on the axis in both.
TEST(CaliperSnapGoldenTable, Bug86CollapsesTheNoseConesTargetsOntoTheAxisInTheTopView)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    const CaliperSnapTargetPin fore =
        pinnedTarget(*pins, "A simple model rocket.ork", FigureView::TOP, CaliperMode::VERTICAL, 0);
    EXPECT_EQ(fore.description, "Fore end");
    EXPECT_FALSE(fore.isLine());
    EXPECT_FALSE(fore.openRocket.has_value());
    const CaliperSnapTargetPin aft =
        pinnedTarget(*pins, "A simple model rocket.ork", FigureView::TOP, CaliperMode::VERTICAL, 1);
    EXPECT_EQ(aft.description, "Aft end");
    const QtRocket::Coordinate                     aftEnd = aft.end.value_or(kNoCoordinate);
    const QtRocket::Test::CaliperSnapOpenRocketPin own =
        aft.openRocket.value_or(QtRocket::Test::CaliperSnapOpenRocketPin{});
    const QtRocket::Coordinate ownEnd = own.end.value_or(kNoCoordinate);
    EXPECT_EQ(own.bug, 86);
    EXPECT_NEAR(own.start.y, 0, 1e-18);
    EXPECT_NEAR(ownEnd.y, 0, 1e-18);
    EXPECT_NEAR(own.start.z, 0.0125, 1e-15);
    EXPECT_NEAR(ownEnd.z, -0.0125, 1e-15);
    EXPECT_EQ(aft.start.y, -0.0125);
    EXPECT_EQ(aftEnd.y, 0.0125);
    EXPECT_EQ(aft.start.z, 0);
    EXPECT_EQ(aftEnd.z, 0);
}

// The anchor pixel of the nose cone's tip (the model's origin, a point target of the side view)
// is the figure's origin, and the model point under the origin pixel is the model's origin.
TEST(CaliperSnapGoldenTable, ThePixelOfTheModelsOriginIsTheFiguresOrigin)
{
    const CaliperSnapPins* pins = pinsOrFail();
    ASSERT_NE(pins, nullptr);
    const CaliperSnapDesignPin* design = pins->find("example", "A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const CaliperSnapScenarioPin& side = design->scenarios.front();
    ASSERT_EQ(side.view, FigureView::SIDE);
    ASSERT_FALSE(side.blocks.empty());
    ASSERT_FALSE(side.blocks.front().targets.empty());
    const CaliperSnapTargetPin& tip = side.blocks.front().targets.front();
    EXPECT_EQ(tip.description, "Fore end");
    EXPECT_EQ(tip.start, QtRocket::Coordinate(0, 0, 0));
    EXPECT_EQ(tip.pixel.x, side.origin.x);
    EXPECT_EQ(tip.pixel.y, side.origin.y);
    EXPECT_EQ(side.modelPoint(side.origin), Point2D(0, 0));
    EXPECT_EQ(side.size.x, 1000);
}

/// A table of one design of one scenario of one block with the target @p target (a target's
/// JSON), as the reader reads it.
[[nodiscard]] QtRocket::Result<CaliperSnapPins> parseOneTarget(std::string_view target)
{
    const std::string text = std::format(
        R"({{"schema": "calipers", "schemaVersion": 1, "openrocket": {{"commit": "c"}},
 "features": [["VERTICAL", "Left edge"]],
 "designs": [{{"source": "example", "name": "n", "components": ["Rocket", "BodyTube"],
  "scenarios": [{{"view": "SIDE", "rotation": 0, "scale": 100, "origin": [10, 20],
   "size": [1000, 700], "cg": null, "cp": [0.5, 0],
   "calipers": {{"VERTICAL": [0, 1, 1, "100"], "HORIZONTAL": [0.1, -0.1, 0.2, "20"]}},
   "blocks": [{{"modes": ["VERTICAL"], "targets": [{}]}}]}}]}}]}})",
        target);
    return QtRocket::Test::parseCaliperSnapPinsText(text);
}

// The reader resolves a target's feature and keeps its numbers, and a scenario's.
TEST(CaliperSnapGoldenTable, TheReaderReadsATarget)
{
    const auto good = parseOneTarget(
        R"([1, 0, [0.25, -0.0125, 0, 0.25, 0.0125, 0], [35, 21], [[0, -1]], {"bug": 86, "openrocket": [0.25, -1e-19, 0, 0.25, 1e-19, 0]}])");
    ASSERT_TRUE(good.has_value()) << good.error().toString();
    ASSERT_EQ(good->designs.size(), 1U);
    const CaliperSnapScenarioPin& scenario = good->designs.front().scenarios.at(0);
    EXPECT_FALSE(scenario.cg.has_value());
    EXPECT_EQ(scenario.cp, Point2D(0.5, 0));
    EXPECT_EQ(scenario.calipersOf(CaliperMode::HORIZONTAL).text, "20");
    EXPECT_EQ(scenario.modelPoint({.x = 35, .y = 21}), Point2D(0.25, -0.01));
    const CaliperSnapTargetPin& target = scenario.blocks.at(0).targets.at(0);
    EXPECT_EQ(target.treeIndex, 1U);
    EXPECT_EQ(target.orientation, CaliperMode::VERTICAL);
    EXPECT_EQ(target.description, "Left edge");
    EXPECT_TRUE(target.isLine());
    EXPECT_EQ(target.end.value_or(kNoCoordinate), QtRocket::Coordinate(0.25, 0.0125, 0));
    EXPECT_EQ(target.searches.at(0).nearest, 0U);
    EXPECT_FALSE(target.searches.at(0).drag.has_value());
    EXPECT_EQ(target.openRocket.value_or(QtRocket::Test::CaliperSnapOpenRocketPin{}).bug, 86);
}

// ---------------------------------------------------------------------------------------------
// The search check's tie rule

/// The model point (0.1, 0): the pixel (20, 20) of tieScenario()'s figure.
constexpr QtRocket::Coordinate kTiePoint(0.1, 0, 0);

/// A side view of scale 100 with the model's origin at the pixel (10, 20), whose one VERTICAL
/// block holds two targets at the pixel (20, 20), at both of which OpenRocket's searches found
/// the target @p pinned.
[[nodiscard]] CaliperSnapScenarioPin tieScenario(std::size_t pinned)
{
    CaliperSnapScenarioPin scenario;
    scenario.view   = FigureView::SIDE;
    scenario.scale  = 100;
    scenario.origin = {.x = 10, .y = 20};
    scenario.size   = {.x = 1000, .y = 700};
    CaliperSnapBlockPin block;
    block.modes = {CaliperMode::VERTICAL};
    for (const std::string_view description : {"First", "Second"})
    {
        CaliperSnapTargetPin target;
        target.treeIndex   = 1;
        target.orientation = CaliperMode::VERTICAL;
        target.description = description;
        target.start       = kTiePoint;
        target.pixel       = {.x = 20, .y = 20};
        target.searches = {QtRocket::Test::CaliperSnapSearchPin{.nearest = pinned, .drag = pinned}};
        block.targets.push_back(std::move(target));
    }
    scenario.blocks.push_back(std::move(block));
    return scenario;
}

/// QtRocket's two targets at kTiePoint: the first of @p first's orientation, the second VERTICAL.
[[nodiscard]] std::vector<CaliperSnapTarget> tieTargets(CaliperMode first)
{
    constexpr QtRocket::Uuid kComponent{1, 1};
    return {CaliperSnapTarget(kTiePoint, first, kComponent, "First"),
            CaliperSnapTarget(kTiePoint, CaliperMode::VERTICAL, kComponent, "Second")};
}

// Of two targets exactly as far from the point, the searches must find the first in tree order
// (U-M5-7 (10), Java's strict '<'): the check counts QtRocket's answer of an earlier target than
// OpenRocket's as a tie (OpenRocket's distances may differ in the last bits), but that of a later
// one as a mismatch. Here OpenRocket's answer is a HORIZONTAL target, which QtRocket's VERTICAL
// searches pass over for the second: as a search that broke the tie rule would answer.
TEST(CaliperSnapGoldenTable, TheSearchCheckGivesAnExactTieToTheFirstTarget)
{
    const std::vector<CaliperSnapTarget> sameTargets = tieTargets(CaliperMode::VERTICAL);
    const CaliperSnapScenarioPin         first       = tieScenario(0);
    const CaliperSnapSearchCheck         same        = QtRocket::Test::checkCaliperSnapSearches(
        sameTargets, first, first.blocks.front(), 0, "same");
    EXPECT_EQ(same.mismatches, QtRocket::Test::noGoldenMismatches());
    EXPECT_EQ(same.compared, 4U);
    EXPECT_EQ(same.ties, 0U);

    const CaliperSnapScenarioPin second  = tieScenario(1);
    const CaliperSnapSearchCheck earlier = QtRocket::Test::checkCaliperSnapSearches(
        sameTargets, second, second.blocks.front(), 0, "earlier");
    EXPECT_EQ(earlier.mismatches, QtRocket::Test::noGoldenMismatches());
    EXPECT_EQ(earlier.ties, 4U);

    const CaliperSnapSearchCheck later = QtRocket::Test::checkCaliperSnapSearches(
        tieTargets(CaliperMode::HORIZONTAL), first, first.blocks.front(), 0, "later");
    EXPECT_EQ(later.mismatches.size(), 4U);
    EXPECT_EQ(later.ties, 0U);
}

/// Whether @p result is a parse error.
[[nodiscard]] bool isParseError(const QtRocket::Result<CaliperSnapPins>& result)
{
    return !result.has_value() && result.error().code == QtRocket::ErrorCode::PARSE;
}

// A table that is not JSON, of another schema, or with an index out of range (a component, a
// feature, a search's answer), searches for another number of modes, coordinates that are neither
// a point nor a line or a fix of an unknown bug, is a parse error.
TEST(CaliperSnapGoldenTable, TheReaderRefusesAMalformedTable)
{
    EXPECT_TRUE(isParseError(QtRocket::Test::parseCaliperSnapPinsText("{")));
    EXPECT_TRUE(isParseError(QtRocket::Test::parseCaliperSnapPinsText(
        R"({"schema": "plots", "schemaVersion": 1, "openrocket": {"commit": "c"}, "features": [], "designs": []})")));
    EXPECT_TRUE(isParseError(parseOneTarget("[2, 0, [0, 0, 0], [0, 0], [[0, 0]]]")));
    EXPECT_TRUE(isParseError(parseOneTarget("[1, 1, [0, 0, 0], [0, 0], [[0, 0]]]")));
    EXPECT_TRUE(isParseError(parseOneTarget("[1, 0, [0, 0, 0], [0, 0], [[1, 0]]]")));
    EXPECT_TRUE(isParseError(parseOneTarget("[1, 0, [0, 0, 0], [0, 0], [[0, 0], [0, 0]]]")));
    EXPECT_TRUE(isParseError(parseOneTarget("[1, 0, [0, 0, 0, 0], [0, 0], [[0, 0]]]")));
    EXPECT_TRUE(isParseError(parseOneTarget(
        R"([1, 0, [0, 0, 0], [0, 0], [[0, 0]], {"bug": 5, "openrocket": [0, 0, 0]}])")));
    EXPECT_FALSE(isParseError(parseOneTarget("[1, 0, [0, 0, 0], [0, 0], [[0, 0]]]")));
}

}  // namespace
