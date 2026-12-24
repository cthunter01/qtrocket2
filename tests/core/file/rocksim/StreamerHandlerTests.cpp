#include "QtRocket/file/rocksim/StreamerHandler.h"

#include <cmath>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// StreamerHandler: a RockSim streamer. Ports of OpenRocket's StreamerHandlerTest; Java's null
// context is the fixture's here, its null arguments of openElement() an empty element, and its
// reflective read of the field streamer getComponent(). Then QtRocket's test of what the ports do
// not reach. RecoveryDeviceHandlerTests.cpp has the densities of both recovery devices, OpenRocket
// bug 179 among them.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::ElementHandler;
using QtRocket::Material;
using QtRocket::PlainTextHandler;
using QtRocket::Result;
using QtRocket::RockSimCommonConstants;
using QtRocket::RockSimDensityType;
using QtRocket::Streamer;
using QtRocket::StreamerHandler;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::endHandlerOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::hasChild;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

constexpr double kLength = RockSimCommonConstants::kRockSimToOpenRocketLength;

/// The handler @p result holds, or null when it failed.
[[nodiscard]] ElementHandler* openedStreamerPart(const Result<ElementHandler*>& result)
{
    return result.value_or(nullptr);
}

// Port of StreamerHandlerTest.testOpenElement.
TEST(StreamerHandler, OpenElement)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(openedStreamerPart(handler.openElement("", {}, warnings)),
              &PlainTextHandler::instance());
}

// Port of StreamerHandlerTest.testCloseElement.
TEST(StreamerHandler, CloseElement)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      constructorWarnings;
    StreamerHandler handler(fixture.context(), tube, constructorWarnings);
    const Streamer& component = handler.getComponent();
    WarningSet      warnings;

    EXPECT_TRUE(closeElementOf(handler, "Width", "0", warnings));
    EXPECT_NEAR(0.0 / kLength, component.getStripWidth(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Width", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getStripWidth(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Width", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Len", "-1", warnings));
    EXPECT_NEAR(0.0, component.getStripLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getStripLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "10.0", warnings));
    EXPECT_NEAR(10.0 / kLength, component.getStripLength(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "Len", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();

    EXPECT_TRUE(closeElementOf(handler, "Name", "Test Name", warnings));
    EXPECT_EQ(component.getName(), "Test Name");

    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "0.94", warnings));
    EXPECT_NEAR(0.94, component.getCD(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "-0.94", warnings));
    EXPECT_NEAR(-0.94, component.getCD(), 0.001);
    EXPECT_TRUE(closeElementOf(handler, "DragCoefficient", "foo", warnings));
    EXPECT_EQ(1U, warnings.size());
    warnings.clear();
}

// Port of StreamerHandlerTest.testConstructor. Its first assertion, that a null parent is an
// IllegalArgumentException, is not portable: the parent is a reference.
TEST(StreamerHandler, Constructor)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    const Streamer& component = handler.getComponent();
    EXPECT_TRUE(hasChild(tube, component));
}

// Port of StreamerHandlerTest.testSetRelativePosition.
TEST(StreamerHandler, SetRelativePosition)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    const Streamer& component = handler.getComponent();
    handler.getComponent().setAxialMethod(AxialMethod::ABSOLUTE);
    EXPECT_EQ(AxialMethod::ABSOLUTE, component.getAxialMethod());
}

// Port of StreamerHandlerTest.testGetComponent: the streamer, as the base's getComponent() gives
// it too.
TEST(StreamerHandler, GetComponent)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), Streamer&>);
    QtRocket::BaseHandler& base = handler;
    EXPECT_NE(dynamic_cast<Streamer*>(&base.getComponent()), nullptr);
}

// Port of StreamerHandlerTest.testGetMaterialType.
TEST(StreamerHandler, GetMaterialType)
{
    HandlerFixture        fixture;
    BodyTube              tube;
    WarningSet            warnings;
    const StreamerHandler handler(fixture.context(), tube, warnings);
    EXPECT_EQ(Material::Type::SURFACE, handler.getMaterialType());
}

// Port of StreamerHandlerTest.testEndHandler. It calls endHandler() several times; each computes
// the density anew from what was read since (BaseHandler reassigns its density).
TEST(StreamerHandler, EndHandler)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      constructorWarnings;
    StreamerHandler handler(fixture.context(), tube, constructorWarnings);
    const Streamer& component = handler.getComponent();
    WarningSet      warnings;

    EXPECT_TRUE(closeElementOf(handler, "Xb", "-10", warnings));
    EXPECT_TRUE(closeElementOf(handler, "LocationMode", "1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Streamer", warnings));
    EXPECT_EQ(AxialMethod::ABSOLUTE, component.getAxialMethod());
    EXPECT_NEAR(component.getAxialOffset(), -10.0 / kLength, 0.001);

    EXPECT_TRUE(closeElementOf(handler, "Xb", "-10", warnings));
    EXPECT_TRUE(closeElementOf(handler, "LocationMode", "2", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Streamer", warnings));
    EXPECT_EQ(AxialMethod::BOTTOM, component.getAxialMethod());
    EXPECT_NEAR(component.getAxialOffset(), 10.0 / kLength, 0.001);

    EXPECT_TRUE(closeElementOf(handler, "Thickness", "0.02", warnings));
    EXPECT_NEAR(0.01848, handler.computeDensity(RockSimDensityType::ROCKSIM_BULK, 924.0), 0.001);

    // Test Density Type 0 (Bulk)
    EXPECT_TRUE(closeElementOf(handler, "Density", "924.0", warnings));
    EXPECT_TRUE(closeElementOf(handler, "DensityType", "0", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Streamer", warnings));
    EXPECT_NEAR(0.01848, component.getMaterial().getDensity(), 0.001);

    // Test Density Type 1 (Surface)
    EXPECT_TRUE(closeElementOf(handler, "Density", "0.006685", warnings));
    EXPECT_TRUE(closeElementOf(handler, "DensityType", "1", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Streamer", warnings));
    EXPECT_TRUE(std::abs(0.06685 - component.getMaterial().getDensity()) < 0.00001);

    // Test Density Type 2 (Line)
    EXPECT_TRUE(closeElementOf(handler, "Density", "0.223225", warnings));
    EXPECT_TRUE(closeElementOf(handler, "DensityType", "2", warnings));
    EXPECT_TRUE(closeElementOf(handler, "Len", "3810.", warnings));
    EXPECT_TRUE(closeElementOf(handler, "Width", "203.2", warnings));
    EXPECT_TRUE(endHandlerOf(handler, "Streamer", warnings));

    EXPECT_NEAR(1.728190092, component.getMass(), 0.001);
}

// ------------------------------------------------------------------------- QtRocket's tests

// A streamer's material is a surface material of the name of <Material>.
TEST(StreamerHandler, TheMaterialIsASurfaceMaterialOfItsName)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    StreamerHandler  handler(fixture.context(), tube, warnings);
    const HandlerRun run =
        runHandler(handler,
                   "<Streamer><Material>Mylar</Material><Density>0.003927</Density><DensityType>1"
                   "</DensityType><Len>500</Len><Width>50</Width>"
                   "</Streamer>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{});
    const Material& material = handler.getComponent().getMaterial();
    EXPECT_EQ(material.getType(), Material::Type::SURFACE);
    EXPECT_EQ(material.getName(), "Mylar");
    EXPECT_NEAR(material.getDensity(), 0.03927, 1e-15);
}

}  // namespace
