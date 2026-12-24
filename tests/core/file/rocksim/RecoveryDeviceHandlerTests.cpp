#include "QtRocket/file/rocksim/RecoveryDeviceHandler.h"

#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/ParachuteHandler.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/rocksim/StreamerHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/RockSimHandlerTestSupport.h"

// RecoveryDeviceHandler: the density of a RockSim recovery device's material
// (RecoveryDeviceHandler.java:74-105), on the streamers and parachutes that have it, and
// OpenRocket bug 179. OpenRocket has no JUnit test of this class of its own; StreamerHandlerTest
// tests a density of each type (StreamerHandlerTests.cpp).

namespace
{

using QtRocket::BodyTube;
using QtRocket::LoaderWarnings;
using QtRocket::Material;
using QtRocket::ParachuteHandler;
using QtRocket::RockSimDensityType;
using QtRocket::StreamerHandler;
using QtRocket::WarningSet;
using QtRocket::Test::closeElementOf;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using Texts = std::vector<std::string>;

/// A streamer 500 mm long and 50 mm wide, of the area 0.025 m^2, 0.02 mm thick, of which RockSim
/// computed 10 g, read by @p handler.
void readStreamerOfKnownArea(StreamerHandler& handler)
{
    WarningSet warnings;
    static_cast<void>(closeElementOf(handler, "Len", "500", warnings));
    static_cast<void>(closeElementOf(handler, "Width", "50", warnings));
    static_cast<void>(closeElementOf(handler, "Thickness", "0.02", warnings));
    static_cast<void>(closeElementOf(handler, "CalcMass", "10", warnings));
}

// A density above 0: a surface or a line density divided by 0.1, as a surface one; a bulk one
// times the thickness.
TEST(RecoveryDeviceHandler, ADensityAboveZeroIsTakenAsASurfaceDensity)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    readStreamerOfKnownArea(handler);
    QtRocket::RecoveryDeviceHandler& device = handler;
    EXPECT_EQ(device.computeDensity(RockSimDensityType::ROCKSIM_SURFACE, 0.006685), 0.006685 / 0.1);
    EXPECT_EQ(device.computeDensity(RockSimDensityType::ROCKSIM_LINE, 0.006685), 0.006685 / 0.1);
    EXPECT_EQ(device.computeDensity(RockSimDensityType::ROCKSIM_BULK, 924.0),
              (924.0 / 1.0) * (0.02 / 1000));
}

// A density of 0 (RockSim's own slip): the mass RockSim computed over the area, times the
// thickness for a bulk density.
TEST(RecoveryDeviceHandler, ADensityOfZeroComesFromTheComputedMass)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    readStreamerOfKnownArea(handler);
    const double area = handler.getComponent().getArea();
    EXPECT_DOUBLE_EQ(area, 0.025);
    EXPECT_EQ(handler.computeDensity(RockSimDensityType::ROCKSIM_SURFACE, 0.0), 0.01 / area);
    EXPECT_EQ(handler.computeDensity(RockSimDensityType::ROCKSIM_BULK, 0.0),
              (0.01 / area) * (0.02 / 1000));
}

/// The material of the recovery device of @p handler after @p xml, with the warnings of the
/// run.
template <class H>
[[nodiscard]] Material recoveryMaterialAfter(H& handler, const char* xml, Texts& warnings)
{
    const HandlerRun run = runHandler(handler, xml);
    warnings             = run.texts();
    return handler.getComponent().getMaterial();
}

// OpenRocket bug 179: a streamer without width has no area, so that a density of 0 gives Java
// 0 / 0 for the density, a NaN (with a computed mass, an infinity): the streamer, and the
// rocket, then weigh a NaN. Here the density is 0, with a warning.
TEST(RecoveryDeviceHandler, AStreamerWithoutAreaGetsTheDensityZeroWithAWarning)
{
    HandlerFixture  fixture;
    BodyTube        tube;
    WarningSet      warnings;
    StreamerHandler handler(fixture.context(), tube, warnings);
    Texts           texts;
    const Material  material = recoveryMaterialAfter(
        handler,
        "<Streamer><Name>Tape</Name><Width>0</Width><Len>500</Len><Material>Mylar</Material>"
        "<Density>0</Density><CalcMass>0</CalcMass></Streamer>",
        texts);
    EXPECT_EQ(material.getName(), "Mylar");
    EXPECT_EQ(material.getDensity(), 0.0);
    EXPECT_EQ(handler.getComponent().getComponentMass(), 0.0);
    EXPECT_EQ(handler.getDensity(), 0.0);
    EXPECT_EQ(texts, (Texts{LoaderWarnings::rockSimDensityNotComputable("Tape")}));

    // A computed mass over no area: Java's infinity.
    StreamerHandler withMass(fixture.context(), tube, warnings);
    const Material  massive = recoveryMaterialAfter(
        withMass,
        "<Streamer><Width>0</Width><Density>0</Density><DensityType>0</DensityType>"
        "<Thickness>0.02</Thickness><CalcMass>5</CalcMass></Streamer>",
        texts);
    EXPECT_EQ(massive.getDensity(), 0.0);
    EXPECT_TRUE(std::isfinite(withMass.getComponent().getComponentMass()));
    EXPECT_EQ(texts, (Texts{LoaderWarnings::rockSimDensityNotComputable("Streamer")}));
}

// OpenRocket bug 179 on a parachute of no diameter.
TEST(RecoveryDeviceHandler, AParachuteWithoutAreaGetsTheDensityZeroWithAWarning)
{
    HandlerFixture   fixture;
    BodyTube         tube;
    WarningSet       warnings;
    ParachuteHandler handler(fixture.context(), tube, warnings);
    Texts            texts;
    const Material   material = recoveryMaterialAfter(
        handler, "<Parachute><Dia>0</Dia><Density>0</Density></Parachute>", texts);
    EXPECT_EQ(material.getDensity(), 0.0);
    EXPECT_EQ(texts, (Texts{LoaderWarnings::rockSimDensityNotComputable("Parachute")}));
    // A later end with an area computes the density again, without the warning.
    WarningSet later;
    EXPECT_TRUE(closeElementOf(handler, "Dia", "300", later));
    EXPECT_TRUE(QtRocket::Test::endHandlerOf(handler, "Parachute", later));
    EXPECT_EQ(later.size(), 0U);
}

}  // namespace
