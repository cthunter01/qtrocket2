#include "QtRocket/file/rocksim/LaunchLugHandler.h"

#include <format>
#include <numbers>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// LaunchLugHandler: a RockSim launch lug. Ports of OpenRocket's LaunchLugHandlerTest; Java's
// null context is the fixture's here, and its null arguments of openElement() an empty element.
// Then QtRocket's tests of what the ports do not reach and of OpenRocket bugs 221 and 264.

namespace
{

using QtRocket::BodyTube;
using QtRocket::ElementHandler;
using QtRocket::Finish;
using QtRocket::LaunchLug;
using QtRocket::LaunchLugHandler;
using QtRocket::Material;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::hasChild;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedLaunchLugPart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of LaunchLugHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(LaunchLugHandler, Constructor)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    const LaunchLug& component = handler.getComponent();
    EXPECT_TRUE(hasChild(tube, component));
}

// Port of LaunchLugHandlerTest.testOpenElement.
TEST(LaunchLugHandler, OpenElement)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedLaunchLugPart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
}

// Port of LaunchLugHandlerTest.testCloseElement.
TEST(LaunchLugHandler, CloseElement)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       constructorWarnings;
    LaunchLugHandler handler(fixture.context(), tube, constructorWarnings);
    LaunchLug&       component = handler.getComponent();
    WarningSet       warnings;

    EXPECT_TRUE(closeElementOf(handler, "OD", "-1", warnings));
    EXPECT_NEAR(0.0, component.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "0", warnings));
    EXPECT_NEAR(0.0, component.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, component.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ID", "-1", warnings));
    EXPECT_NEAR(0.0, component.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "0", warnings));
    EXPECT_NEAR(0.0, component.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, component.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ID", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Len", "-1", warnings));
    EXPECT_NEAR(0.0, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "-1", warnings));
    EXPECT_EQ(Finish::NORMAL, component.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "100", warnings));
    EXPECT_EQ(Finish::NORMAL, component.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");
}

// Port of LaunchLugHandlerTest.testGetComponent: the launch lug, as the base's getComponent()
// gives it too.
TEST(LaunchLugHandler, GetComponent)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), LaunchLug&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<LaunchLug*>(&base.getComponent()), nullptr);
}

// Port of LaunchLugHandlerTest.testGetMaterialType.
TEST(LaunchLugHandler, GetMaterialType)
{
    HandlerFixture         fixture;
    BodyTube               tube;
    WarningSet             warnings;
    const LaunchLugHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

// The radial angle, in radians, is the lug's angle offset; an <AttachedParts> is plain text: a
// lug has no parts.
TEST(LaunchLugHandler, TheRadialAngleIsTheAngleOffset)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    const HandlerRun run = runHandler(handler,
                                      "<LaunchLug><RadialAngle>1.25</RadialAngle>"
                                      "<AttachedParts><Ring/></AttachedParts></LaunchLug>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getComponent().getAngleOffset(), 1.25);
    EXPECT_EQ(handler.getComponent().getChildCount(), 0U);
}

// OpenRocket bug 264 (fixed): Import: a launch lug's angle beyond half a turn is clamped. A lug at
// three quarters of a turn is at that place, counted the other way round; Java, whose lug clamps
// the angle, reads it at half a turn. An angle beyond a whole turn is read as a fin set reads it
// too.
TEST(LaunchLugHandler, ARadialAngleBeyondHalfATurnIsTheSamePlaceWithinIt)
{
    constexpr double kTurn = 2.0 * std::numbers::pi;
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", "4.712", warnings));
    EXPECT_NEAR(handler.getComponent().getAngleOffset(), 4.712 - kTurn, 1e-12);
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", "-4.712", warnings));
    EXPECT_NEAR(handler.getComponent().getAngleOffset(), kTurn - 4.712, 1e-12);
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", "13.5", warnings));
    EXPECT_NEAR(handler.getComponent().getAngleOffset(), 13.5 - (2.0 * kTurn), 1e-12);
    EXPECT_EQ(warnings.size(), 0U);
}

// Half a turn, as the export writes it, is half a turn of its own sign.
TEST(LaunchLugHandler, ARadialAngleOfHalfATurnKeepsItsSign)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", "-3.141592653589793", warnings));
    EXPECT_EQ(handler.getComponent().getAngleOffset(), -std::numbers::pi);
    EXPECT_TRUE(closeElementOf(handler, "RadialAngle", "3.1415926535898", warnings));
    EXPECT_EQ(handler.getComponent().getAngleOffset(), std::numbers::pi);
    EXPECT_EQ(warnings.size(), 0U);
}

/// The size of a launch lug: its outer radius, its wall and its inner radius, in metres.
struct LugSize
{
    double outerRadius{0.0};
    double thickness{0.0};
    double innerRadius{0.0};
};

/// The size of the lug of a <LaunchLug> that holds @p elements, and the warnings of reading it.
[[nodiscard]] std::pair<LugSize, Texts> lugOf(std::string_view elements)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    LaunchLugHandler handler(fixture.context(), tube, warnings);
    const HandlerRun run = runHandler(handler, std::format("<LaunchLug>{}</LaunchLug>", elements));
    EXPECT_TRUE(run.result.has_value());
    const LaunchLug& lug = handler.getComponent();
    return {LugSize{.outerRadius = lug.getOuterRadius(),
                    .thickness   = lug.getThickness(),
                    .innerRadius = lug.getInnerRadius()},
            run.texts()};
}

// OpenRocket bug 221 (fixed): Import: a RockSim launch lug's ID sets its outer radius. A lug of 15
// by 10 mm is one, whichever diameter comes first; Java, which keeps the wall of a new lug, 1 mm,
// and moves the outside, reads one of 12 by 10 mm.
TEST(LaunchLugHandler, ALugHasTheOuterAndTheInnerDiameterOfTheFile)
{
    for (const std::string_view elements : {"<OD>15.</OD><ID>10.</ID>", "<ID>10.</ID><OD>15.</OD>"})
    {
        const auto [size, warnings] = lugOf(elements);
        EXPECT_EQ(size.outerRadius, 0.0075) << elements;
        // 0.0075 - 0.005 in double, the wall the goldens hold.
        EXPECT_EQ(size.thickness, 0.0024999999999999996) << elements;
        EXPECT_NEAR(size.innerRadius, 0.005, 1e-15) << elements;
        EXPECT_EQ(warnings, Texts{}) << elements;
    }
}

// One diameter alone: with the <OD> the lug keeps the wall of a new one, and so with the <ID>,
// whose outside moves, as in Java.
TEST(LaunchLugHandler, OneDiameterAloneLeavesTheWallOfANewLug)
{
    const auto [outerAlone, outerWarnings] = lugOf("<OD>15</OD>");
    EXPECT_EQ(outerAlone.outerRadius, 0.0075);
    EXPECT_EQ(outerAlone.thickness, 0.001);
    EXPECT_EQ(outerWarnings, Texts{});

    const auto [innerAlone, innerWarnings] = lugOf("<ID>10</ID>");
    EXPECT_NEAR(innerAlone.innerRadius, 0.005, 1e-15);
    EXPECT_EQ(innerAlone.thickness, 0.001);
    EXPECT_EQ(innerWarnings, Texts{});
}

// A diameter that cannot be read counts as none, in either order, with the warning: the other one
// is then alone.
TEST(LaunchLugHandler, AnInnerDiameterThatCannotBeReadLeavesTheOuterAlone)
{
    for (const std::string_view elements : {"<OD>15</OD><ID>wide</ID>", "<ID>wide</ID><OD>15</OD>"})
    {
        const auto [size, warnings] = lugOf(elements);
        EXPECT_EQ(size.outerRadius, 0.0075) << elements;
        EXPECT_EQ(size.thickness, 0.001) << elements;
        EXPECT_EQ(warnings,
                  (Texts{"Could not convert ID value of wide.  It is expected to be a number."}));
    }
}

// As Java: the wall of a new lug around the <ID>.
TEST(LaunchLugHandler, AnOuterDiameterThatCannotBeReadLeavesTheInnerAlone)
{
    for (const std::string_view elements : {"<OD>wide</OD><ID>10</ID>", "<ID>10</ID><OD>wide</OD>"})
    {
        const auto [size, warnings] = lugOf(elements);
        EXPECT_NEAR(size.innerRadius, 0.005, 1e-15) << elements;
        EXPECT_EQ(size.thickness, 0.001) << elements;
        EXPECT_EQ(warnings,
                  (Texts{"Could not convert OD value of wide.  It is expected to be a number."}));
    }
}

// The wall stays within 0 and the outer radius: none for an <ID> above the <OD>, a solid lug for
// one of 0 or below.
TEST(LaunchLugHandler, TheWallStaysWithinTheLug)
{
    for (const std::string_view elements : {"<OD>10</OD><ID>15</ID>", "<ID>15</ID><OD>10</OD>"})
    {
        const LugSize size = lugOf(elements).first;
        EXPECT_EQ(size.outerRadius, 0.005) << elements;
        EXPECT_EQ(size.thickness, 0.0) << elements;
    }
    const LugSize solid = lugOf("<OD>10</OD><ID>-1</ID>").first;
    EXPECT_EQ(solid.outerRadius, 0.005);
    EXPECT_EQ(solid.thickness, 0.005);
}

// An <OD> of 0 was read all the same: the lug has no size, whatever its <ID> (Java's has the
// <ID>'s and no wall when the <ID> comes last).
TEST(LaunchLugHandler, AnOuterDiameterOfZeroGivesALugWithoutASize)
{
    for (const std::string_view elements : {"<OD>0</OD><ID>10</ID>", "<ID>10</ID><OD>0</OD>"})
    {
        const LugSize size = lugOf(elements).first;
        EXPECT_EQ(size.outerRadius, 0.0) << elements;
        EXPECT_EQ(size.thickness, 0.0) << elements;
    }
}

}  // namespace
