#include "QtRocket/file/rocksim/LaunchLugHandler.h"

#include <type_traits>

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
// Then QtRocket's test of what the ports do not reach.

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

}  // namespace
