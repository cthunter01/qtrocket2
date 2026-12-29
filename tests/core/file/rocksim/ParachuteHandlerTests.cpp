#include "QtRocket/file/rocksim/ParachuteHandler.h"

#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// ParachuteHandler: a RockSim parachute. Ports of OpenRocket's ParachuteHandlerTest; Java's null
// context is the fixture's here, its null arguments of openElement() an empty element, and its
// reflective read of the field chute getComponent(). Then QtRocket's tests of what the ports do
// not reach.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::ElementHandler;
using QtRocket::LoaderWarnings;
using QtRocket::Material;
using QtRocket::Parachute;
using QtRocket::ParachuteHandler;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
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

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedParachutePart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of ParachuteHandlerTest.testOpenElement.
TEST(ParachuteHandler, OpenElement)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedParachutePart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
}

// Port of ParachuteHandlerTest.testCloseElement.
TEST(ParachuteHandler, CloseElement)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       constructorWarnings;
    ParachuteHandler handler(fixture.context(), tube, constructorWarnings);
    const Parachute& component = handler.getComponent();
    WarningSet       warnings;

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");

    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "0.94", warnings));
    EXPECT_NEAR(0.94, component.getCD(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "-0.94", warnings));
    EXPECT_NEAR(-0.94, component.getCD(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Dia", "-1", warnings));
    EXPECT_NEAR(-1.0 / kLength, component.getDiameter(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Dia", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getDiameter(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Dia", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ShroudLineCount", "-1", warnings));
    EXPECT_EQ(0, component.getLineCount());
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineCount", "10", warnings));
    EXPECT_EQ(10, component.getLineCount());
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineCount", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "ShroudLineLen", "-1", warnings));
    EXPECT_NEAR(0.0, component.getLineLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineLen", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getLineLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineLen", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
}

// Port of ParachuteHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(ParachuteHandler, Constructor)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    const Parachute& component = handler.getComponent();
    EXPECT_TRUE(hasChild(tube, component));
}

// Port of ParachuteHandlerTest.testSetAxialMethod.
TEST(ParachuteHandler, SetAxialMethod)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    const Parachute& component = handler.getComponent();
    handler.getComponent().setAxialMethod(AxialMethod::ABSOLUTE);
    EXPECT_EQ(AxialMethod::ABSOLUTE, component.getAxialMethod());
}

// Port of ParachuteHandlerTest.testGetComponent: the parachute, as the base's getComponent()
// gives it too.
TEST(ParachuteHandler, GetComponent)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), Parachute&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<Parachute*>(&base.getComponent()), nullptr);
}

// Port of ParachuteHandlerTest.testGetMaterialType.
TEST(ParachuteHandler, GetMaterialType)
{
    HandlerFixture         fixture;
    BodyTube               tube;
    WarningSet             warnings;
    const ParachuteHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::SURFACE, handler.getMaterialType());
}

// Port of ParachuteHandlerTest.testEndHandler.
TEST(ParachuteHandler, EndHandler)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       constructorWarnings;
    ParachuteHandler handler(fixture.context(), tube, constructorWarnings);
    const Parachute& component = handler.getComponent();
    WarningSet       warnings;

    EXPECT_TRUE(closeElementOf(handler, "Xb", "-10", warnings));
    EXPECT_TRUE(closeElementOf(handler, "LocationMode", "1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Parachute", warnings));
    EXPECT_EQ(AxialMethod::ABSOLUTE, component.getAxialMethod());
    EXPECT_NEAR(component.getAxialOffset(), -10.0 / kLength, 0.001);

    EXPECT_TRUE(closeElementOf(handler, "Xb", "-10", warnings));
    EXPECT_TRUE(closeElementOf(handler, "LocationMode", "2", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Parachute", warnings));
    EXPECT_EQ(AxialMethod::BOTTOM, component.getAxialMethod());
    EXPECT_NEAR(component.getAxialOffset(), 10.0 / kLength, 0.001);
}

// ------------------------------------------------------------------------- QtRocket's tests

// RockSim has no packed radius: a parachute in a body tube is packed to 0.9 of its outer radius,
// in an inner tube to 0.9 of its inner radius, and elsewhere to a fortieth of its diameter
// (ParachuteHandler.java:70-84).
TEST(ParachuteHandler, ThePackedSizeIsApproximatedFromTheParent)
{
    HandlerFixture fixture;
    WarningSet     warnings;

    BodyTube tube;
    tube.setOuterRadius(0.02);
    ParachuteHandler inTube(fixture.context(), tube, warnings);
    EXPECT_TRUE(closeElementOf(inTube, "Dia", "300", warnings));
    EXPECT_DOUBLE_EQ(inTube.getComponent().getRadius(), 0.02 * 0.9);
    EXPECT_DOUBLE_EQ(inTube.getComponent().getLength(), 0.02 * 0.9);

    QtRocket::InnerTube inner;
    inner.setOuterRadius(0.012);
    inner.setThickness(0.002);
    ParachuteHandler inInner(fixture.context(), inner, warnings);
    EXPECT_TRUE(closeElementOf(inInner, "Dia", "300", warnings));
    EXPECT_DOUBLE_EQ(inInner.getComponent().getRadius(), inner.getInnerRadius() * 0.9);

    // A pod set takes no parachute: the parachute is in no tree.
    QtRocket::PodSet pods;
    ParachuteHandler detached(fixture.context(), pods, warnings);
    EXPECT_TRUE(closeElementOf(detached, "Dia", "300", warnings));
    EXPECT_EQ(detached.getComponent().getParent(), nullptr);
    EXPECT_DOUBLE_EQ(detached.getComponent().getRadius(), 0.3 * 0.025);
    EXPECT_DOUBLE_EQ(detached.getComponent().getLength(), 0.3 * 0.025);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"info.openrocket.core.rocketcomponent.Parachute can not be attached to Pod "
                     "Set, ignoring component."}));
}

// The shroud lines' material is a line material of the density <ShroudLineMassPerMM> gave before
// it; a spill hole is not supported (ParachuteHandler.java:92-106).
TEST(ParachuteHandler, TheShroudLineMaterialTakesTheDensityReadBeforeIt)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    const HandlerRun run =
        runHandler(handler,
                   "<Parachute><SpillHoleDia>0</SpillHoleDia><ShroudLineMassPerMM>0.0003"
                   "</ShroudLineMassPerMM><ShroudLineMaterial>Braided nylon</ShroudLineMaterial>"
                   "<SpillHoleDia>12.5</SpillHoleDia></Parachute>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), (Texts{"Parachute spill holes are not supported. Ignoring."}));
    const Material& line = handler.getComponent().getLineMaterial();
    EXPECT_EQ(line.getType(), Material::Type::LINE);
    EXPECT_EQ(line.getName(), "Braided nylon");
    EXPECT_EQ(line.getDensity(), 0.0003);
}

// OpenRocket bug 207 (fixed): Import: a negative parachute diameter or shroud line mass is kept.
// Both are read as 0, and the packed size of a parachute in no tube follows from that diameter.
TEST(ParachuteHandler, ANegativeDiameterOrShroudLineMassIsReadAsZero)
{
    HandlerFixture fixture;
    WarningSet     warnings;

    BodyTube         tube;
    ParachuteHandler inTube(fixture.context(), tube, warnings);
    EXPECT_TRUE(closeElementOf(inTube, "Dia", "-300", warnings));
    EXPECT_EQ(inTube.getComponent().getDiameter(), 0.0);
    EXPECT_TRUE(closeElementOf(inTube, "ShroudLineMassPerMM", "-0.0003", warnings));
    EXPECT_TRUE(closeElementOf(inTube, "ShroudLineMaterial", "Braided nylon", warnings));
    const Material& line = inTube.getComponent().getLineMaterial();
    EXPECT_EQ(line.getType(), Material::Type::LINE);
    EXPECT_EQ(line.getName(), "Braided nylon");
    EXPECT_EQ(line.getDensity(), 0.0);
    EXPECT_EQ(warnings.size(), 0U);

    // A pod set takes no parachute: the parachute is in no tree.
    QtRocket::PodSet pods;
    ParachuteHandler detached(fixture.context(), pods, warnings);
    EXPECT_TRUE(closeElementOf(detached, "Dia", "-300", warnings));
    EXPECT_EQ(detached.getComponent().getDiameter(), 0.0);
    EXPECT_EQ(detached.getComponent().getRadius(), 0.0);
    EXPECT_EQ(detached.getComponent().getLength(), 0.0);
}

// Not OpenRocket's: a shroud line count above the .ork loader's bound is refused, as the .ork
// loader refuses its <linecount>, and the parachute keeps its count.
TEST(ParachuteHandler, AShroudLineCountAboveTheBoundIsRefused)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       constructorWarnings;
    ParachuteHandler handler(fixture.context(), tube, constructorWarnings);
    WarningSet       warnings;
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineCount", "12", warnings));
    EXPECT_TRUE(closeElementOf(handler, "ShroudLineCount",
                               std::to_string(QtRocket::DocumentConfig::kMaxCount + 1), warnings));
    EXPECT_EQ(handler.getComponent().getLineCount(), 12);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{LoaderWarnings::countAboveBound(QtRocket::DocumentConfig::kMaxCount)}));
}

}  // namespace
