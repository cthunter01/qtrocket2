#include "QtRocket/file/rocksim/InnerBodyTubeHandler.h"

#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// InnerBodyTubeHandler: a RockSim body tube that is an inner tube. Ports of OpenRocket's
// InnerBodyTubeHandlerTest; Java's null context is the fixture's here, and its null arguments of
// openElement() an empty element. Then QtRocket's tests of what the ports do not reach.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::ElementHandler;
using QtRocket::InnerBodyTubeHandler;
using QtRocket::InnerTube;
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
[[nodiscard]] ElementHandler* openedInnerTubePart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of InnerBodyTubeHandlerTest.testConstructor. Its first assertion, that a null parent is
// an IllegalArgumentException, is not portable: the parent is a reference.
TEST(InnerBodyTubeHandler, Constructor)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    const InnerTube&     component = handler.getComponent();
    EXPECT_TRUE(hasChild(tube, component));
}

// Port of InnerBodyTubeHandlerTest.testOpenElement.
TEST(InnerBodyTubeHandler, OpenElement)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    BodyTube             otherTube;
    WarningSet           warnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedInnerTubePart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
    InnerBodyTubeHandler other(fixture.context(), otherTube, warnings);
    EXPECT_NE(openedInnerTubePart(other.openElement("AttachedParts", {}, warnings)), nullptr);
}

// Port of InnerBodyTubeHandlerTest.testCloseElement.
TEST(InnerBodyTubeHandler, CloseElement)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           constructorWarnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, constructorWarnings);
    InnerTube&           component = handler.getComponent();
    WarningSet           warnings;

    EXPECT_TRUE(closeElementOf(handler, "OD", "-1", warnings));
    EXPECT_NEAR(0.0, component.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "0", warnings));
    EXPECT_NEAR(0.0, component.getInnerRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, component.getInnerRadius(), 0.001);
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

    EXPECT_TRUE(closeElementOf(handler, "IsMotorMount", "1", warnings));
    EXPECT_TRUE(component.isMotorMount());
    EXPECT_TRUE(closeElementOf(handler, "IsMotorMount", "0", warnings));
    EXPECT_FALSE(component.isMotorMount());
    EXPECT_TRUE(closeElementOf(handler, "IsMotorMount", "foo", warnings));
    EXPECT_FALSE(component.isMotorMount());

    EXPECT_TRUE(closeElementOf(handler, "EngineOverhang", "-1", warnings));
    EXPECT_NEAR(-1.0 / kLength, component.getMotorOverhang(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "EngineOverhang", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getMotorOverhang(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "EngineOverhang", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getMotorOverhang(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "EngineOverhang", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");
}

// Port of InnerBodyTubeHandlerTest.testGetComponent: the inner tube, as the base's
// getComponent() gives it too.
TEST(InnerBodyTubeHandler, GetComponent)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), InnerTube&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<InnerTube*>(&base.getComponent()), nullptr);
}

// Port of InnerBodyTubeHandlerTest.testGetMaterialType.
TEST(InnerBodyTubeHandler, GetMaterialType)
{
    HandlerFixture             fixture;
    BodyTube                   tube;
    WarningSet                 warnings;
    const InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

// The radial angle is in radians and the radial position in millimetres; the tube is placed
// along its parent (PositionDependentHandler).
TEST(InnerBodyTubeHandler, TheRadialPlaceAndThePositionAreRead)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    const HandlerRun     run =
        runHandler(handler,
                   "<BodyTube><RadialAngle>0.5</RadialAngle><RadialLoc>12.5</RadialLoc>"
                   "<Xb>30</Xb><LocationMode>2</LocationMode></BodyTube>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_TRUE(run.texts().empty());
    const InnerTube& component = handler.getComponent();
    EXPECT_EQ(component.getRadialDirection(), 0.5);
    EXPECT_EQ(component.getRadialPosition(), 12.5 / kLength);
    EXPECT_EQ(component.getAxialMethod(), AxialMethod::BOTTOM);
    EXPECT_EQ(component.getAxialOffset(), -30.0 / kLength);
}

// As PositionDependentHandler's, an <Xb> that is no number fails the load (OpenRocket's import
// of E03-innertube-xb-abc.rkt).
TEST(InnerBodyTubeHandler, AnXbThatIsNoNumberFailsTheLoad)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    InnerBodyTubeHandler handler(fixture.context(), tube, warnings);
    const HandlerRun     run = runHandler(handler, "<BodyTube><Xb>abc</Xb></BodyTube>");
    ASSERT_FALSE(run.result.has_value());
    EXPECT_EQ(run.result.error().message, "For input string: \"abc\"");
}

}  // namespace
