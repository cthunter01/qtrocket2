#include "QtRocket/file/rocksim/TransitionHandler.h"

#include <memory>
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
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// TransitionHandler: a RockSim transition. Ports of OpenRocket's TransitionHandlerTest; Java's
// null context is the fixture's here, and its null arguments of openElement() an empty element.
// Then QtRocket's tests of the two helpers the nose cone shares and of OpenRocket bug 262.

namespace
{

using QtRocket::AxialStage;
using QtRocket::ElementHandler;
using QtRocket::Finish;
using QtRocket::Material;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
using QtRocket::RockSimNoseConeCode;
using QtRocket::Transition;
using QtRocket::TransitionHandler;
using QtRocket::TransitionShape;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::endHandlerOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::hasChild;
using QtRocket::Test::runHandler;
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedTransitionPart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of TransitionHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(TransitionHandler, Constructor)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    const Transition& component = handler.getComponent();
    EXPECT_TRUE(hasChild(stage, component));
}

// Port of TransitionHandlerTest.testOpenElement.
TEST(TransitionHandler, OpenElement)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(openedTransitionPart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
}

// Port of TransitionHandlerTest.testCloseElement. Its assertNotNull(getShapeType()) after "foo"
// becomes the shape that was there, which a number that is not one leaves.
TEST(TransitionHandler, CloseElement)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    WarningSet        constructorWarnings;
    TransitionHandler handler(fixture.context(), stage, constructorWarnings);
    Transition&       component = handler.getComponent();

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

    EXPECT_TRUE(closeElementOf(handler, "FrontDia", "-1", warnings));
    EXPECT_NEAR(0.0, component.getForeRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontDia", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getForeRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontDia", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "RearDia", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearDia", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getAftRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearDia", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    const double aft = 100.0;
    component.setAftRadius(aft);

    EXPECT_TRUE(closeElementOf(handler, "ConstructionType", "0", warnings));
    component.setAftShoulderRadius(1.1);
    component.setForeShoulderRadius(1.1);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "-1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(component.getAftRadius(), component.getThickness(), 0.001);
    EXPECT_NEAR(component.getAftShoulderThickness(), component.getAftShoulderThickness(), 0.001);
    EXPECT_NEAR(component.getForeShoulderThickness(), component.getForeShoulderThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "100", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(aft, component.getThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "foo", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ConstructionType", "1", warnings));
    component.setAftShoulderRadius(1.1);
    component.setForeShoulderRadius(1.1);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "-1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(0.0, component.getThickness(), 0.001);
    EXPECT_NEAR(0.0, component.getAftShoulderThickness(), 0.001);
    EXPECT_NEAR(0.0, component.getForeShoulderThickness(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "WallThickness", "1.1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NEAR(1.1 / kLength, component.getThickness(), 0.001);
    EXPECT_NEAR(1.1 / kLength, component.getAftShoulderThickness(), 0.001);
    EXPECT_NEAR(1.1 / kLength, component.getForeShoulderThickness(), 0.001);

    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderLen", "-1", warnings));
    EXPECT_NEAR(0.0, component.getForeShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderLen", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getForeShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderLen", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getForeShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderLen", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "RearShoulderLen", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearShoulderLen", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearShoulderLen", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getAftShoulderLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearShoulderLen", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderDia", "-1", warnings));
    EXPECT_NEAR(0.0, component.getForeShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderDia", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getForeShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "FrontShoulderDia", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "RearShoulderDia", "-1", warnings));
    EXPECT_NEAR(0.0, component.getAftShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearShoulderDia", "100", warnings));
    EXPECT_NEAR(100.0 / kRadius, component.getAftShoulderRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "RearShoulderDia", "foo", warnings));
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
    EXPECT_TRUE(endHandlerOf(handler, "Transition", warnings));
    EXPECT_NE(component.getMaterial().getName().find("Some Material"), std::string::npos);
}

// Port of TransitionHandlerTest.testGetComponent: the transition, as the base's getComponent()
// gives it too.
TEST(TransitionHandler, GetComponent)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), Transition&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<Transition*>(&base.getComponent()), nullptr);
}

// Port of TransitionHandlerTest.testGetMaterialType.
TEST(TransitionHandler, GetMaterialType)
{
    HandlerFixture          fixture;
    AxialStage              stage;
    WarningSet              warnings;
    const TransitionHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

// The three shapes whose <ShapeParameter> both handlers read (TransitionHandler.java:103-105,
// NoseConeHandler.java:102-104).
TEST(TransitionHandler, OnlyThePowerHaackAndParabolicSeriesTakeTheShapeParameter)
{
    EXPECT_TRUE(TransitionHandler::takesShapeParameter(TransitionShape::POWER));
    EXPECT_TRUE(TransitionHandler::takesShapeParameter(TransitionShape::HAACK));
    EXPECT_TRUE(TransitionHandler::takesShapeParameter(TransitionShape::PARABOLIC));
    EXPECT_FALSE(TransitionHandler::takesShapeParameter(TransitionShape::CONICAL));
    EXPECT_FALSE(TransitionHandler::takesShapeParameter(TransitionShape::OGIVE));
    EXPECT_FALSE(TransitionHandler::takesShapeParameter(TransitionShape::ELLIPSOID));
}

// ConstructionType: 0 solid, 1 hollow, anything else leaves the component as it is.
TEST(TransitionHandler, TheConstructionTypeMakesTheComponentSolidOrHollow)
{
    QtRocket::NoseCone noseCone;
    TransitionHandler::setConstructionType(noseCone, 0);
    EXPECT_TRUE(noseCone.isFilled());
    TransitionHandler::setConstructionType(noseCone, 2);
    EXPECT_TRUE(noseCone.isFilled());
    TransitionHandler::setConstructionType(noseCone, 1);
    EXPECT_FALSE(noseCone.isFilled());
    TransitionHandler::setConstructionType(noseCone, -1);
    EXPECT_FALSE(noseCone.isFilled());
}

// A shape parameter is read only for a shape that takes one: for the others even a text that is
// no number is passed over without a warning, as in Java (the shape comes first in RockSim's
// files).
TEST(TransitionHandler, TheShapeParameterOfAShapeWithoutOneIsNotRead)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    const HandlerRun  run =
        runHandler(handler,
                   "<Transition><ShapeCode>0</ShapeCode><ShapeParameter>x</ShapeParameter>"
                   "<ShapeCode>4</ShapeCode><ShapeParameter>0.25</ShapeParameter></Transition>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_TRUE(run.texts().empty());
    EXPECT_EQ(handler.getComponent().getShapeType(), TransitionShape::POWER);
    EXPECT_EQ(handler.getComponent().getShapeParameter(), 0.25);
}

/// The radii of a transition's shoulders, in metres.
struct ShoulderRadii
{
    double fore{0.0};
    double aft{0.0};
};

/// The shoulders of the transition of a <Transition> that holds @p elements, in a stage of its
/// own, where an end's automatic radius is the default 25 mm.
[[nodiscard]] ShoulderRadii shouldersOf(const std::string& elements)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    const HandlerRun  run = runHandler(handler, "<Transition>" + elements + "</Transition>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{});
    const Transition& transition = handler.getComponent();
    return {.fore = transition.getForeShoulderRadius(), .aft = transition.getAftShoulderRadius()};
}

// OpenRocket bug 262 (fixed): Import: a transition's shoulder read before its end's diameter is
// clamped to the default radius. A shoulder wider than 50 mm on an end that is wider still is read
// as it is, whichever comes first: RockSim's own files hold the ends first, the export
// (OpenRocket's as QtRocket's) writes them last, and Java then reads 25 mm for both radii.
TEST(TransitionHandler, AShoulderIsReadBeforeOrAfterItsEnd)
{
    const std::string ends = "<FrontDia>100</FrontDia><RearDia>80</RearDia>";
    const std::string shoulders =
        "<FrontShoulderLen>10</FrontShoulderLen><RearShoulderLen>12</RearShoulderLen>"
        "<FrontShoulderDia>90</FrontShoulderDia><RearShoulderDia>80</RearShoulderDia>";
    for (const std::string& elements : {ends + shoulders, shoulders + ends})
    {
        const ShoulderRadii radii = shouldersOf(elements);
        EXPECT_EQ(radii.fore, 0.045) << elements;
        EXPECT_EQ(radii.aft, 0.04) << elements;
    }
}

// A shoulder wider than its end is clamped to that end in both orders, as in Java, and the other
// end's radius says nothing of it.
TEST(TransitionHandler, AShoulderWiderThanItsEndIsClampedToIt)
{
    const std::string ends = "<FrontDia>60</FrontDia><RearDia>80</RearDia>";
    const std::string shoulders =
        "<FrontShoulderDia>90</FrontShoulderDia><RearShoulderDia>90</RearShoulderDia>";
    for (const std::string& elements : {ends + shoulders, shoulders + ends})
    {
        const ShoulderRadii radii = shouldersOf(elements);
        EXPECT_EQ(radii.fore, 0.03) << elements;
        EXPECT_EQ(radii.aft, 0.04) << elements;
    }
}

// A shoulder of diameter 0 with a length: a transition gives a shoulder without a radius one when
// it gets its length, its end's automatic radius less the wall, 23 mm here
// (Transition.java:508-521). It stays in both orders, as in Java: the end that is read after it
// brings no 0 back (OpenRocket bug 262's fix sets a radius again that an end may have clamped).
TEST(TransitionHandler, AShoulderOfNoDiameterKeepsTheRadiusOfItsLength)
{
    const std::string ends = "<FrontDia>100</FrontDia><RearDia>80</RearDia>";
    const std::string shoulders =
        "<FrontShoulderDia>0</FrontShoulderDia><RearShoulderDia>0</RearShoulderDia>"
        "<FrontShoulderLen>10</FrontShoulderLen><RearShoulderLen>12</RearShoulderLen>";
    for (const std::string& elements : {ends + shoulders, shoulders + ends})
    {
        const ShoulderRadii radii = shouldersOf(elements);
        EXPECT_NEAR(radii.fore, 0.023, 1e-15) << elements;
        EXPECT_NEAR(radii.aft, 0.023, 1e-15) << elements;
    }
    // Without a length it has no radius.
    const ShoulderRadii none = shouldersOf("<FrontShoulderDia>0</FrontShoulderDia>" + ends);
    EXPECT_EQ(none.fore, 0.0);
    EXPECT_EQ(none.aft, 0.0);
}

/// The radius of the fore shoulder of the transition of a <Transition> that holds @p elements,
/// behind a transition whose aft radius is still automatic, as a file without its <RearDia> leaves
/// it: the fore end's automatic radius is -1 then (Transition::getFrontAutoRadius()). The stage is
/// a rocket's, as a stage of its own gives its parts no neighbours.
[[nodiscard]] double foreShoulderBehindAnAutomaticEnd(const std::string& elements)
{
    HandlerFixture    fixture;
    AxialStage&       stage = fixture.rocket().addChild(std::make_unique<AxialStage>());
    WarningSet        warnings;
    TransitionHandler before(fixture.context(), stage, warnings);
    TransitionHandler handler(fixture.context(), stage, warnings);
    EXPECT_EQ(handler.getComponent().getForeRadius(), -1.0);
    const HandlerRun run = runHandler(handler, "<Transition>" + elements + "</Transition>");
    EXPECT_TRUE(run.result.has_value());
    return handler.getComponent().getForeShoulderRadius();
}

// A fore shoulder of diameter 0 whose end has the automatic radius -1 when it is read is clamped
// below 0. The end that is read after it brings the 0 back; Java keeps -1 m.
TEST(TransitionHandler, AShoulderOfNoDiameterIsNotLeftBelowZeroByItsEnd)
{
    const std::string end      = "<FrontDia>50</FrontDia>";
    const std::string shoulder = "<FrontShoulderDia>0</FrontShoulderDia>";
    EXPECT_EQ(foreShoulderBehindAnAutomaticEnd(end + shoulder), 0.0);
    EXPECT_EQ(foreShoulderBehindAnAutomaticEnd(shoulder + end), 0.0);
}

// A diameter so small that the transition takes it for none (MathUtil::equals()) gives way to the
// radius of the shoulder's length in both orders too, as one of 0 does.
TEST(TransitionHandler, AShoulderOfNearlyNoDiameterKeepsTheRadiusOfItsLength)
{
    const std::string ends = "<FrontDia>100</FrontDia><RearDia>80</RearDia>";
    const std::string shoulders =
        "<FrontShoulderDia>1e-6</FrontShoulderDia><RearShoulderDia>1e-6</RearShoulderDia>"
        "<FrontShoulderLen>10</FrontShoulderLen><RearShoulderLen>12</RearShoulderLen>";
    for (const std::string& elements : {ends + shoulders, shoulders + ends})
    {
        const ShoulderRadii radii = shouldersOf(elements);
        EXPECT_NEAR(radii.fore, 0.023, 1e-15) << elements;
        EXPECT_NEAR(radii.aft, 0.023, 1e-15) << elements;
    }
}

// Not OpenRocket's: a NaN or an infinity is a text that is no number (decision L3 of the .ork
// loader); Java would make the transition that long.
TEST(TransitionHandler, ANumberThatIsNotFiniteIsNotRead)
{
    HandlerFixture    fixture;
    AxialStage        stage;
    WarningSet        warnings;
    TransitionHandler handler(fixture.context(), stage, warnings);
    const double      length = handler.getComponent().getLength();
    EXPECT_TRUE(closeElementOf(handler, "Len", "NaN", warnings));
    EXPECT_TRUE(closeElementOf(handler, "Len", "Infinity", warnings));
    EXPECT_EQ(handler.getComponent().getLength(), length);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"Could not convert Len value of NaN.  It is expected to be a number.",
                     "Could not convert Len value of Infinity.  It is expected to be a number."}));
}

}  // namespace
