#include "QtRocket/file/rocksim/BodyTubeHandler.h"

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
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// BodyTubeHandler: a RockSim body tube. Ports of OpenRocket's BodyTubeHandlerTest; Java's null
// context is the fixture's here, and its null arguments of openElement() an empty element. Then
// QtRocket's tests of what the ports do not reach.

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BodyTubeHandler;
using QtRocket::ElementHandler;
using QtRocket::Finish;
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
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedBodyTubePart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of BodyTubeHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(BodyTubeHandler, Constructor)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    BodyTubeHandler handler(fixture.context(), stage, warnings);
    const BodyTube& component = handler.getComponent();
    EXPECT_TRUE(hasChild(stage, component));
}

// Port of BodyTubeHandlerTest.testOpenElement.
TEST(BodyTubeHandler, OpenElement)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    AxialStage      otherStage;
    WarningSet      warnings;
    BodyTubeHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(openedBodyTubePart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
    BodyTubeHandler other(fixture.context(), otherStage, warnings);
    EXPECT_NE(openedBodyTubePart(other.openElement("AttachedParts", {}, warnings)), nullptr);
}

// Port of BodyTubeHandlerTest.testCloseElement.
TEST(BodyTubeHandler, CloseElement)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      constructorWarnings;
    BodyTubeHandler handler(fixture.context(), stage, constructorWarnings);
    BodyTube&       component = handler.getComponent();
    WarningSet      warnings;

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

// Port of BodyTubeHandlerTest.testGetComponent: the body tube, as the base's getComponent()
// gives it too.
TEST(BodyTubeHandler, GetComponent)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    BodyTubeHandler handler(fixture.context(), stage, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), BodyTube&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<BodyTube*>(&base.getComponent()), nullptr);
}

// Port of BodyTubeHandlerTest.testGetMaterialType.
TEST(BodyTubeHandler, GetMaterialType)
{
    HandlerFixture        fixture;
    AxialStage            stage;
    WarningSet            warnings;
    const BodyTubeHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

// IsInsideTube is read and kept, and nothing else reads it (BodyTubeHandler.isInsideTube()).
TEST(BodyTubeHandler, IsInsideTubeIsKeptAsRead)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    BodyTubeHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(handler.isInsideTube(), 0);
    EXPECT_TRUE(closeElementOf(handler, "IsInsideTube", "1", warnings));
    EXPECT_EQ(handler.isInsideTube(), 1);
    EXPECT_TRUE(closeElementOf(handler, "IsInsideTube", "x", warnings));
    EXPECT_EQ(handler.isInsideTube(), 1);
    EXPECT_EQ(
        warningTexts(warnings),
        (Texts{"Could not convert IsInsideTube value of x.  It is expected to be a number."}));
}

// A body tube a nose cone cannot hold (SubAssemblyTest.rkt): Java's warning with its class
// name, and the tube, with what is attached to it, is not in the design.
TEST(BodyTubeHandler, ABodyTubeItsParentRefusesIsNotAttached)
{
    HandlerFixture     fixture;
    QtRocket::NoseCone noseCone;
    WarningSet         warnings;
    BodyTubeHandler    handler(fixture.context(), noseCone, warnings);
    const HandlerRun   run =
        runHandler(handler,
                   "<BodyTube><Name>Tube</Name><Len>100</Len><AttachedParts><Ring><Name>R</Name>"
                   "</Ring></AttachedParts></BodyTube>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"info.openrocket.core.rocketcomponent.BodyTube can not be attached to Nose "
                     "Cone, ignoring component."}));
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(noseCone.getChildCount(), 0U);
    EXPECT_EQ(handler.getComponent().getParent(), nullptr);
    EXPECT_EQ(handler.getComponent().getName(), "Tube");
    EXPECT_EQ(handler.getComponent().getChildCount(), 1U);
}

// Not OpenRocket's: a NaN or an infinity is a text that is no number (decision L3 of the .ork
// loader); Java would make the tube that wide.
TEST(BodyTubeHandler, ANumberThatIsNotFiniteIsNotRead)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    BodyTubeHandler handler(fixture.context(), stage, warnings);
    const double    radius = handler.getComponent().getOuterRadius();
    EXPECT_TRUE(closeElementOf(handler, "OD", "-Infinity", warnings));
    EXPECT_EQ(handler.getComponent().getOuterRadius(), radius);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"Could not convert OD value of -Infinity.  It is expected to be a number."}));
}

}  // namespace
