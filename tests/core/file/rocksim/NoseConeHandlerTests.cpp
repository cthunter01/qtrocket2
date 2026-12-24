#include "QtRocket/file/rocksim/NoseConeHandler.h"

#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// NoseConeHandler: a RockSim nose cone. Ports of OpenRocket's NoseConeHandlerTest; Java's null
// context is the fixture's here, and its null arguments of openElement() an empty element.

namespace
{

using QtRocket::AxialStage;
using QtRocket::ElementHandler;
using QtRocket::Finish;
using QtRocket::Material;
using QtRocket::NoseCone;
using QtRocket::NoseConeHandler;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
using QtRocket::RockSimNoseConeCode;
using QtRocket::TransitionShape;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::endHandlerOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::hasChild;
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedHandler(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of NoseConeHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(NoseConeHandler, Constructor)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    NoseConeHandler handler(fixture.context(), stage, warnings);
    const NoseCone& component = handler.getComponent();
    EXPECT_TRUE(hasChild(stage, component));
}

// Port of NoseConeHandlerTest.testOpenElement.
TEST(NoseConeHandler, OpenElement)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    AxialStage      otherStage;
    WarningSet      warnings;
    NoseConeHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(openedHandler(handler.openElement("", {}, warnings)), &PlainTextHandler::instance());
    NoseConeHandler other(fixture.context(), otherStage, warnings);
    EXPECT_NE(openedHandler(other.openElement("AttachedParts", {}, warnings)), nullptr);
}

// Port of NoseConeHandlerTest.testCloseElement. Its assertNotNull(getShapeType()) after "foo"
// becomes the shape that was there, which a number that is not one leaves.
TEST(NoseConeHandler, CloseElement)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    NoseConeHandler handler(fixture.context(), stage, warnings);
    NoseCone&       component = handler.getComponent();

    EXPECT_TRUE(closeElementOf(handler, "ShapeCode", "0", warnings));
    EXPECT_EQ(TransitionShape::CONICAL, component.getShapeType());
    EXPECT_TRUE(closeElementOf(handler, "ShapeCode", "1", warnings));
    EXPECT_EQ(TransitionShape::OGIVE, component.getShapeType());
    EXPECT_TRUE(closeElementOf(handler, "ShapeCode", "17", warnings));
    // test of default
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::PARABOLIC), component.getShapeType());
    EXPECT_TRUE(closeElementOf(handler, "ShapeCode", "foo", warnings));
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::PARABOLIC), component.getShapeType());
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

    EXPECT_TRUE(closeElementOf(handler, "BaseDia", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "BaseDia", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getAftRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "BaseDia", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    const double aft = 100.0;
    component.setAftRadius(aft);

    EXPECT_TRUE(closeElementOf(handler, "ConstructionType", "0", warnings));
    component.setAftShoulderRadius(1.1);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "-1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(component.getAftRadius(), component.getThickness(), 0.001);
    EXPECT_NEAR(component.getAftShoulderThickness(), component.getAftShoulderThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "100", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(aft, component.getThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "foo", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ConstructionType", "1", warnings));
    component.setAftShoulderRadius(1.1);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "-1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(0.0, component.getThickness(), 0.001);
    EXPECT_NEAR(0.0, component.getAftShoulderThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "1.1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(1.1 / kLength, component.getThickness(), 0.001);
    EXPECT_NEAR(1.1 / kLength, component.getAftShoulderThickness(), 0.001);

    EXPECT_TRUE(closeElementOf(handler, "ShoulderLen", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShoulderLen", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShoulderLen", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShoulderLen", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ShoulderOD", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShoulderOD", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getAftShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShoulderOD", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    component.setShapeType(TransitionShape::HAACK);
    EXPECT_TRUE(closeElementOf(handler, "ShapeParameter", "-1", warnings));
    EXPECT_NEAR(0.0, component.getShapeParameter(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShapeParameter", "100", warnings));
    EXPECT_NEAR(maxParameter(TransitionShape::HAACK), component.getShapeParameter(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShapeParameter", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"Could not convert ShapeParameter value of foo.  It is expected to be a "
                     "number."}));

    warnings.clear();

    component.setShapeType(TransitionShape::CONICAL);
    component.setShapeParameter(0.0);
    EXPECT_TRUE(closeElementOf(handler, "ShapeParameter", "100", warnings));
    EXPECT_NEAR(0.0, component.getShapeParameter(), 0.001);

    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "-1", warnings));
    EXPECT_EQ(Finish::NORMAL, component.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "100", warnings));
    EXPECT_EQ(Finish::NORMAL, component.getFinish());
    EXPECT_TRUE(closeElementOf(handler, "FinishCode", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");

    EXPECT_TRUE(closeElementOf(handler, "Material", "Some Material", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "NoseCone", warnings));
    EXPECT_NE(component.getMaterial().getName().find("Some Material"), std::string::npos);
}

// Port of NoseConeHandlerTest.testGetComponent: the nose cone, as the base's getComponent()
// gives it too.
TEST(NoseConeHandler, GetComponent)
{
    HandlerFixture  fixture;
    AxialStage      stage;
    WarningSet      warnings;
    NoseConeHandler handler(fixture.context(), stage, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), NoseCone&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<NoseCone*>(&base.getComponent()), nullptr);
}

// Port of NoseConeHandlerTest.testGetMaterialType.
TEST(NoseConeHandler, GetMaterialType)
{
    HandlerFixture        fixture;
    AxialStage            stage;
    WarningSet            warnings;
    const NoseConeHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

}  // namespace
