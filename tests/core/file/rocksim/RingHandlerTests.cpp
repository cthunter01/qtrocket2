#include "QtRocket/file/rocksim/RingHandler.h"

#include <format>
#include <optional>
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
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// RingHandler: RockSim's ring, which becomes a centering ring, a bulkhead, an engine block or a
// tube coupler. Ports of OpenRocket's RingHandlerTest (Java's null context is the fixture's
// here, and its null arguments of openElement() an empty element), then QtRocket's tests of what
// the ports do not reach.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::Bulkhead;
using QtRocket::CenteringRing;
using QtRocket::ElementHandler;
using QtRocket::EngineBlock;
using QtRocket::Material;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RingComponent;
using QtRocket::RingHandler;
using QtRocket::RockSimCommonConstants;
using QtRocket::TubeCoupler;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;
constexpr double kRadius = RockSimCommonConstants::kRockSimToOpenRocketRadius;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedRingPart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

/// The first child of @p tube as the ring component the tests expect there, or null.
[[nodiscard]] const RingComponent* firstRingOf(const BodyTube& tube)
{
    return tube.getChildCount() == 0 ? nullptr
                                     : dynamic_cast<const RingComponent*>(&tube.getChild(0));
}

/// Closes the elements of RingHandlerTest's rings: OD @p od, ID @p id, Len 10, Name "Test
/// Name", KnownMass 109.9, UsageCode @p usageCode and, when @p knownCg is given, KnownCG; then
/// UseKnownCG 1 and the end of the element. True when nothing failed.
[[nodiscard]] bool readTestRing(RingHandler& handler, const char* od, const char* id,
                                const char* usageCode, const char* knownCg, WarningSet& warnings)
{
    bool read = closeElementOf(handler, "OD", od, warnings) &&
                closeElementOf(handler, "ID", id, warnings) &&
                closeElementOf(handler, "Len", "10", warnings) &&
                closeElementOf(handler, "Name", "Test Name", warnings) &&
                closeElementOf(handler, "KnownMass", "109.9", warnings) &&
                closeElementOf(handler, "UsageCode", usageCode, warnings);
    if (knownCg != nullptr)
    {
        read = read && closeElementOf(handler, "KnownCG", knownCg, warnings);
    }
    return read && closeElementOf(handler, "UseKnownCG", "1", warnings) &&
           handler.endHandler("", {}, "", warnings).has_value();
}

// Port of RingHandlerTest.testOpenElement.
TEST(RingHandler, OpenElement)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     warnings;
    RingHandler    handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedRingPart(handler.openElement("", {}, warnings)), &PlainTextHandler::instance());
}

// Port of RingHandlerTest.testCloseElement.
TEST(RingHandler, CloseElement)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     constructorWarnings;
    RingHandler    handler(fixture.context(), tube, constructorWarnings);
    CenteringRing& component = handler.getComponent();
    WarningSet     warnings;

    EXPECT_TRUE(closeElementOf(handler, "OD", "0", warnings));
    EXPECT_NEAR(0.0, component.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "75", warnings));
    EXPECT_NEAR(75.0 / kRadius, component.getOuterRadius(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "OD", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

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

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");
}

// Port of RingHandlerTest.testBulkhead.
TEST(RingHandler, Bulkhead)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     constructorWarnings;
    RingHandler    handler(fixture.context(), tube, constructorWarnings);
    WarningSet     warnings;
    EXPECT_TRUE(readTestRing(handler, "75", "0", "1", nullptr, warnings));

    EXPECT_EQ(1U, tube.getChildCount());
    const RingComponent* const child = firstRingOf(tube);
    ASSERT_NE(child, nullptr);

    EXPECT_NEAR(75.0 / kRadius, child->getOuterRadius(), 0.001);
    EXPECT_NEAR(0.0 / kRadius, child->getInnerRadius(), 0.001);
    EXPECT_NEAR(10.0 / kLength, child->getLength(), 0.001);
    EXPECT_EQ(child->getName(), "Test Name");
    EXPECT_NEAR(109.9 / 1000, child->getMass(), 0.001);
    EXPECT_NEAR(0, child->getAxialOffset(), 0.0);
    EXPECT_EQ(AxialMethod::TOP, child->getAxialMethod());
    EXPECT_NE(dynamic_cast<const Bulkhead*>(child), nullptr);
}

// Port of RingHandlerTest.testTubeCoupler.
TEST(RingHandler, TubeCoupler)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     constructorWarnings;
    RingHandler    handler(fixture.context(), tube, constructorWarnings);
    WarningSet     warnings;
    EXPECT_TRUE(readTestRing(handler, "75", "70", "4", nullptr, warnings));

    EXPECT_EQ(1U, tube.getChildCount());
    const RingComponent* const child = firstRingOf(tube);
    ASSERT_NE(child, nullptr);
    EXPECT_NE(dynamic_cast<const TubeCoupler*>(child), nullptr);

    EXPECT_NEAR(75.0 / kRadius, child->getOuterRadius(), 0.001);
    EXPECT_NEAR(70.0 / kRadius, child->getInnerRadius(), 0.001);
    EXPECT_NEAR(10.0 / kLength, child->getLength(), 0.001);
    EXPECT_EQ(child->getName(), "Test Name");
    EXPECT_NEAR(109.9 / 1000, child->getMass(), 0.001);
    EXPECT_NEAR(0, child->getAxialOffset(), 0.0);
    EXPECT_EQ(AxialMethod::TOP, child->getAxialMethod());
}

// Port of RingHandlerTest.testEngineBlock.
TEST(RingHandler, EngineBlock)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     constructorWarnings;
    RingHandler    handler(fixture.context(), tube, constructorWarnings);
    WarningSet     warnings;
    EXPECT_TRUE(readTestRing(handler, "75", "70", "2", "4", warnings));

    EXPECT_EQ(1U, tube.getChildCount());
    const RingComponent* const child = firstRingOf(tube);
    ASSERT_NE(child, nullptr);
    EXPECT_NE(dynamic_cast<const EngineBlock*>(child), nullptr);

    EXPECT_NEAR(75.0 / kRadius, child->getOuterRadius(), 0.001);
    EXPECT_NEAR(70.0 / kRadius, child->getInnerRadius(), 0.001);
    EXPECT_NEAR(10.0 / kLength, child->getLength(), 0.001);
    EXPECT_EQ(child->getName(), "Test Name");
    EXPECT_NEAR(109.9 / 1000, child->getMass(), 0.001);
    EXPECT_NEAR(0, child->getAxialOffset(), 0.0);
    EXPECT_EQ(AxialMethod::TOP, child->getAxialMethod());
    EXPECT_NEAR(4.0 / kLength, child->getCG().x, 0.000001);
}

// Port of RingHandlerTest.testRing.
TEST(RingHandler, Ring)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     constructorWarnings;
    RingHandler    handler(fixture.context(), tube, constructorWarnings);
    WarningSet     warnings;
    EXPECT_TRUE(readTestRing(handler, "75", "0", "0", nullptr, warnings));

    EXPECT_EQ(1U, tube.getChildCount());
    const RingComponent* const child = firstRingOf(tube);
    ASSERT_NE(child, nullptr);

    EXPECT_NEAR(75.0 / kRadius, child->getOuterRadius(), 0.001);
    EXPECT_NEAR(0.0 / kRadius, child->getInnerRadius(), 0.001);
    EXPECT_NEAR(10.0 / kLength, child->getLength(), 0.001);
    EXPECT_EQ(child->getName(), "Test Name");
    EXPECT_NEAR(109.9 / 1000, child->getMass(), 0.001);
    EXPECT_NEAR(0, child->getAxialOffset(), 0.0);
    EXPECT_EQ(AxialMethod::TOP, child->getAxialMethod());
    EXPECT_NE(dynamic_cast<const CenteringRing*>(child), nullptr);
}

// Port of RingHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference. Its second reads the
// field ring, which getComponent() is.
TEST(RingHandler, Constructor)
{
    HandlerFixture fixture;
    BodyTube       tube;
    WarningSet     warnings;
    RingHandler    handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), CenteringRing&>);
    // Nothing is attached before the end of the element.
    EXPECT_EQ(handler.getComponent().getParent(), nullptr);
    EXPECT_EQ(tube.getChildCount(), 0U);
}

// Port of RingHandlerTest.testGetComponent: the centering ring, as the base's getComponent()
// gives it too.
TEST(RingHandler, GetComponent)
{
    HandlerFixture         fixture;
    BodyTube               tube;
    WarningSet             warnings;
    RingHandler            handler(fixture.context(), tube, warnings);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<CenteringRing*>(&base.getComponent()), nullptr);
}

// Port of RingHandlerTest.testGetMaterialType.
TEST(RingHandler, GetMaterialType)
{
    HandlerFixture    fixture;
    BodyTube          tube;
    WarningSet        warnings;
    const RingHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::BULK, handler.getMaterialType());
}

// ------------------------------------------------------------------------- QtRocket's tests

/// The ring of UsageCode @p usageCode made of a <Ring> with a colour, a material, a position
/// from the back and an override, as the line "<class name> <name> <method> <offset> <mass>
/// <material> <colour>", or the failure.
[[nodiscard]] std::string ringOfUsageCode(const char* usageCode)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    RingHandler      handler(fixture.context(), tube, warnings);
    const HandlerRun run = runHandler(
        handler, std::string("<Ring><Name>R</Name><OD>20</OD><ID>10</ID><Len>5</Len>"
                             "<Material>Paper</Material><Density>1121.29</Density>"
                             "<Color>rgb(1,2,3)</Color><KnownMass>4</KnownMass>"
                             "<UseKnownCG>1</UseKnownCG><Xb>7</Xb><LocationMode>2</LocationMode>"
                             "<UsageCode>") +
                     usageCode + "</UsageCode></Ring>");
    const RingComponent* const ring = firstRingOf(tube);
    if (!run.result || ring == nullptr || tube.getChildCount() != 1)
    {
        return "not one ring";
    }
    const std::optional<QtRocket::Color> color = ring->getColor();
    return std::format("{} {} {} {} {} {} {}", ring->getComponentName(), ring->getName(),
                       QtRocket::axialMethodName(ring->getAxialMethod()), ring->getAxialOffset(),
                       ring->getMass(), ring->getMaterial().getName(),
                       color.has_value() ? "coloured" : "no colour");
}

// What each usage code makes (RingHandler.java:332-343): 1 a bulkhead, 2 an engine block, 4 a
// tube coupler, anything else (0, 3 a sleeve, 9) the centering ring itself. A converted ring
// takes the values but its colour (RingHandler.copyValues()); the centering ring keeps it.
TEST(RingHandler, TheUsageCodeDecidesWhatTheRingBecomes)
{
    EXPECT_EQ(ringOfUsageCode("0"), "Centering Ring R BOTTOM -0.007 0.004 Paper coloured");
    EXPECT_EQ(ringOfUsageCode("1"), "Bulkhead R BOTTOM -0.007 0.004 Paper no colour");
    EXPECT_EQ(ringOfUsageCode("2"), "Engine Block R BOTTOM -0.007 0.004 Paper no colour");
    EXPECT_EQ(ringOfUsageCode("3"), "Centering Ring R BOTTOM -0.007 0.004 Paper coloured");
    EXPECT_EQ(ringOfUsageCode("4"), "Tube Coupler R BOTTOM -0.007 0.004 Paper no colour");
    EXPECT_EQ(ringOfUsageCode("9"), "Centering Ring R BOTTOM -0.007 0.004 Paper coloured");
}

// A ring whose parent cannot hold it (a launch lug holds nothing) gets Java's warning with the
// class name of what it would have become, and is not in the design.
TEST(RingHandler, ARingItsParentRefusesIsNotAttached)
{
    HandlerFixture      fixture;
    QtRocket::LaunchLug lug;
    WarningSet          warnings;
    RingHandler         handler(fixture.context(), lug, warnings);
    const HandlerRun    run = runHandler(handler, "<Ring><UsageCode>1</UsageCode></Ring>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(lug.getChildCount(), 0U);
    EXPECT_EQ(run.texts(),
              (Texts{"info.openrocket.core.rocketcomponent.Bulkhead can not be attached to Launch "
                     "Lug, ignoring component."}));
    // The ring itself, as a centering ring.
    RingHandler      ringHandler(fixture.context(), lug, warnings);
    const HandlerRun ringRun = runHandler(ringHandler, "<Ring><UsageCode>0</UsageCode></Ring>");
    EXPECT_TRUE(ringRun.result.has_value());
    EXPECT_EQ(lug.getChildCount(), 0U);
    EXPECT_EQ(ringHandler.getComponent().getParent(), nullptr);
    EXPECT_EQ(ringRun.texts(),
              (Texts{"info.openrocket.core.rocketcomponent.CenteringRing can not be attached to "
                     "Launch Lug, ignoring component."}));
}

}  // namespace
