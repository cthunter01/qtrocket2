#include "QtRocket/file/rocksim/MassObjectHandler.h"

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
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// MassObjectHandler: RockSim's mass object, which becomes a mass component or a shock cord.
// Ports of OpenRocket's MassObjectHandlerTest (Java's null context is the fixture's here, its
// null arguments of openElement() an empty element, and its reflective reads of the fields mass
// and current getMassComponent() and getCurrent()), then QtRocket's tests of the shock cord rule
// (the scout's probe E24 pins OpenRocket's cord) and of what the ports do not reach.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::ElementHandler;
using QtRocket::MassComponent;
using QtRocket::MassObject;
using QtRocket::MassObjectHandler;
using QtRocket::Material;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
using QtRocket::ShockCord;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedMassObjectPart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of MassObjectHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(MassObjectHandler, Constructor)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    MassObjectHandler    handler(fixture.context(), tube, warnings);
    const MassComponent& mass    = handler.getMassComponent();
    const MassObject&    current = handler.getCurrent();
    EXPECT_EQ(&mass, &current);
}

// Port of MassObjectHandlerTest.testOpenElement.
TEST(MassObjectHandler, OpenElement)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    MassObjectHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedMassObjectPart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
}

// Port of MassObjectHandlerTest.testCloseElement.
TEST(MassObjectHandler, CloseElement)
{
    HandlerFixture       fixture;
    BodyTube             tube;
    WarningSet           warnings;
    WarningSet           constructorWarnings;
    MassObjectHandler    handler(fixture.context(), tube, constructorWarnings);
    const MassComponent& component = handler.getMassComponent();

    EXPECT_TRUE(closeElementOf(handler, "Len", "-1", warnings));
    EXPECT_NEAR(0.0, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10", warnings));
    EXPECT_NEAR(0.01, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10.0", warnings));
    EXPECT_NEAR(0.01, component.getLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "KnownMass", "-1", warnings));
    EXPECT_NEAR(0.0, component.getComponentMass(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "KnownMass", "100", warnings));
    EXPECT_NEAR(100.0 / RockSimCommonConstants::kRockSimToOpenRocketMass,
                component.getComponentMass(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "KnownMass", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
}

// Port of MassObjectHandlerTest.testGetComponent: the mass component, as the base's
// getComponent() gives it too.
TEST(MassObjectHandler, GetComponent)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    MassObjectHandler handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), MassObject&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<MassComponent*>(&base.getComponent()), nullptr);
}

// Port of MassObjectHandlerTest.testGetMaterialType.
TEST(MassObjectHandler, GetMaterialType)
{
    HandlerFixture          fixture;
    BodyTube                tube;
    WarningSet              warnings;
    const MassObjectHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::LINE, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

/// The mass object of BodyTubeChildrenTest.rkt's forward body tube that the scout's probe E24
/// made a shock cord (its TypeCode 1), with @p typeCode, @p densityType and @p length in its
/// place.
[[nodiscard]] std::string shockCordElement(const char* typeCode, const char* densityType,
                                           const char* length)
{
    return std::string(
               "<MassObject><KnownMass>1.2996672000000002</KnownMass>"
               "<Density>0.0</Density><Material></Material><Name>Shock Cord</Name>"
               "<KnownCG>187.325</KnownCG><UseKnownCG>1</UseKnownCG><Xb>187.325</Xb>"
               "<CalcMass>0.0</CalcMass><CalcCG>0.0</CalcCG><DensityType>") +
           densityType +
           "</DensityType><RadialLoc>0.0</RadialLoc><RadialAngle>0.0</RadialAngle>"
           "<LocationMode>0</LocationMode><Len>" +
           length + "</Len><FinishCode>0</FinishCode><SerialNo>5</SerialNo><TypeCode>" + typeCode +
           "</TypeCode></MassObject>";
}

/// The "Forward Body tube" of BodyTubeChildrenTest.rkt: 457.2 mm long, outer diameter 24.892
/// mm, inner 24.13 mm.
void makeForwardBodyTube(BodyTube& tube)
{
    tube.setLength(457.2 / 1000);
    tube.setOuterRadius(24.892 / 2000);
    tube.setInnerRadius(24.13 / 2000);
}

// OpenRocket's import of E24-shockcord-typecode1.rkt: the mass object of TypeCode 1 is a shock
// cord of the mass object's name, overrides, radial place and length (a hundredth of it packed),
// of the parent's inner radius and an empty line material of density 0.
TEST(MassObjectHandler, ATypeCodeOfOneIsAShockCord)
{
    HandlerFixture fixture;
    BodyTube       tube;
    makeForwardBodyTube(tube);
    WarningSet        warnings;
    MassObjectHandler handler(fixture.context(), tube, warnings);
    const HandlerRun  run = runHandler(handler, shockCordElement("1", "0", "12.192000000000002"));
    EXPECT_TRUE(run.result.has_value());
    EXPECT_TRUE(run.texts().empty());
    ASSERT_EQ(tube.getChildCount(), 1U);
    const auto* const cord = dynamic_cast<const ShockCord*>(&tube.getChild(0));
    ASSERT_NE(cord, nullptr);
    EXPECT_EQ(&handler.getComponent(), cord);
    EXPECT_EQ(cord->getName(), "Shock Cord");
    EXPECT_EQ(cord->getAxialMethod(), AxialMethod::TOP);
    EXPECT_EQ(cord->getAxialOffset(), 0.187325);
    EXPECT_TRUE(cord->isMassOverridden());
    EXPECT_TRUE(cord->isCGOverridden());
    EXPECT_FALSE(cord->isSubcomponentsOverriddenMass());
    EXPECT_FALSE(cord->isSubcomponentsOverriddenCG());
    // The texts of OpenRocket's re-save: 0.0012996672000000003, 0.0, 1.2192000000000001E-4,
    // 0.012065 and 0.012192000000000001.
    EXPECT_EQ(cord->getOverrideMass(), 0.0012996672000000003);
    EXPECT_EQ(cord->getOverrideCGX(), 0.0);
    EXPECT_EQ(cord->getLength(), 1.2192000000000001E-4);
    EXPECT_EQ(cord->getRadius(), 0.012065);
    EXPECT_EQ(cord->getCordLength(), 0.012192000000000001);
    EXPECT_EQ(cord->getMaterial().getType(), Material::Type::LINE);
    EXPECT_EQ(cord->getMaterial().getName(), "");
    EXPECT_EQ(cord->getMaterial().getDensity(), 0.0);
    // The mass component it was read into is in no tree.
    EXPECT_EQ(handler.getMassComponent().getParent(), nullptr);
}

// The same mass object of TypeCode 0, as BodyTubeChildrenTest.rkt has it: a mass component
// with the overrides, its CG at its position.
TEST(MassObjectHandler, ATypeCodeOfZeroIsAMassComponent)
{
    HandlerFixture fixture;
    BodyTube       tube;
    makeForwardBodyTube(tube);
    WarningSet        warnings;
    MassObjectHandler handler(fixture.context(), tube, warnings);
    const HandlerRun  run = runHandler(handler, shockCordElement("0", "0", "12.192000000000002"));
    EXPECT_TRUE(run.result.has_value());
    ASSERT_EQ(tube.getChildCount(), 1U);
    const auto* const mass = dynamic_cast<const MassComponent*>(&tube.getChild(0));
    ASSERT_NE(mass, nullptr);
    EXPECT_EQ(mass, &handler.getMassComponent());
    EXPECT_EQ(&handler.getComponent(), mass);
    EXPECT_EQ(mass->getLength(), 12.192000000000002 / 1000);
    EXPECT_EQ(mass->getComponentMass(), 1.2996672000000002 / 1000);
    EXPECT_EQ(mass->getOverrideMass(), 1.2996672000000002 / 1000);
    EXPECT_EQ(mass->getOverrideCGX(), 0.0);
    EXPECT_EQ(mass->getAxialOffset(), 0.187325);
}

/// What the mass object of shockCordElement() with TypeCode 0, the density type @p densityType
/// and the length @p length becomes in the forward body tube: the component name of the tube's
/// child, or "none".
[[nodiscard]] std::string massObjectKindOf(const char* densityType, const char* length)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     warnings;
    makeForwardBodyTube(tube);
    MassObjectHandler handler(fixture.context(), tube, warnings);
    static_cast<void>(runHandler(handler, shockCordElement("0", densityType, length)));
    return tube.getChildCount() == 1 ? tube.getChild(0).getComponentName() : "none";
}

// Without TypeCode 1, a mass object at least twice as long as its parent (2 x 457.2 mm) with a
// line density is a shock cord too (MassObjectHandler.inferAsShockCord()); not with another
// density type, nor when shorter.
TEST(MassObjectHandler, ALongMassObjectOfALineDensityIsAShockCord)
{
    EXPECT_EQ(massObjectKindOf("2", "914.4"), "Shock Cord");
    EXPECT_EQ(massObjectKindOf("2", "914.3"), "Mass Component");
    EXPECT_EQ(massObjectKindOf("0", "914.4"), "Mass Component");
    EXPECT_EQ(massObjectKindOf("1", "2000"), "Mass Component");
}

// A shock cord is made only when its parent takes one, which is asked without a warning: a
// nose cone takes it, a launch lug takes neither a cord nor a mass component, and gives the
// warning of the mass component.
TEST(MassObjectHandler, AShockCordOnlyWhereThePartTakesOne)
{
    HandlerFixture     fixture;
    QtRocket::NoseCone noseCone;
    WarningSet         warnings;
    MassObjectHandler  handler(fixture.context(), noseCone, warnings);
    const HandlerRun   run = runHandler(handler, shockCordElement("1", "0", "1"));
    EXPECT_TRUE(run.texts().empty());
    ASSERT_EQ(noseCone.getChildCount(), 1U);
    const auto* const cord = dynamic_cast<const ShockCord*>(&noseCone.getChild(0));
    ASSERT_NE(cord, nullptr);
    // A nose cone is no Coaxial: the cord keeps the mass object's radius.
    EXPECT_EQ(cord->getRadius(), handler.getMassComponent().getRadius());

    QtRocket::LaunchLug lug;
    MassObjectHandler   lugHandler(fixture.context(), lug, warnings);
    const HandlerRun    lugRun = runHandler(lugHandler, shockCordElement("1", "0", "1"));
    EXPECT_TRUE(lugRun.result.has_value());
    EXPECT_EQ(lug.getChildCount(), 0U);
    EXPECT_EQ(lugRun.texts(),
              (Texts{"info.openrocket.core.rocketcomponent.MassComponent can not be attached to "
                     "Launch Lug, ignoring component."}));
    EXPECT_EQ(&lugHandler.getComponent(), &lugHandler.getMassComponent());
}

// A KnownCG, a number or not, makes the CG the override takes 0: RockSim's CG of a mass object
// is the position (MassObjectHandler.java:450-462). Only the number's own warning is given.
TEST(MassObjectHandler, TheKnownCgIsAlwaysZero)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    MassObjectHandler handler(fixture.context(), tube, warnings);
    const HandlerRun  run = runHandler(handler,
                                       "<MassObject><KnownMass>5</KnownMass><KnownCG>x</KnownCG>"
                                       "<UseKnownCG>1</UseKnownCG></MassObject>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(),
              (Texts{"Could not convert KnownCG value of x.  It is expected to be a number."}));
    EXPECT_EQ(handler.getMassComponent().getOverrideCGX(), 0.0);
    EXPECT_EQ(handler.getMassComponent().getOverrideMass(), 0.005);
}

}  // namespace
