#include "QtRocket/file/svg/RingSvgExporter.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Sha256.h"
#include "file/svg/SvgExporterTestSupport.h"

// RingSvgExporter: the ports of OpenRocket's RingSvgExporterTest (core
// file/svg/export/RingSvgExporterTest.java, 2 methods), which read the sheet SvgBuilder::text()
// gives where Java writes a temporary file and reads it back (the same text), and QtRocket's own
// tests of what OpenRocket draws, pinned from the probe svg-exporters of tools/openrocket-probes.
// OpenRocket's GUI never draws through this class (only the dead ComponentSvgExportService does);
// it is ported for these tests.

namespace
{

using QtRocket::Bulkhead;
using QtRocket::CenteringRing;
using QtRocket::ClusterConfiguration;
using QtRocket::Color;
using QtRocket::InnerTube;
using QtRocket::RingSvgExporter;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::Test::svgTextContains;

constexpr Color kBlack{0, 0, 0};
constexpr Color kGray{128, 128, 128};

/// The probe's plain(): the SVG options dialog's defaults (the crosshair off).
[[nodiscard]] SvgExportOptions plainRingOptions()
{
    return {kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01};
}

/// The probe's crosshair(sizeMm): the same with the crosshair on, @p sizeMm long.
[[nodiscard]] SvgExportOptions crosshairRingOptions(double sizeMm)
{
    return {kBlack, 0.1, true, kGray, sizeMm, true, kBlack, 0.01};
}

/// The SHA-256 of @p text's bytes, as the probe's sheets are pinned.
[[nodiscard]] std::string ringSheetDigest(std::string_view text)
{
    return QtRocket::sha256Hex(std::as_bytes(std::span{text}));
}

}  // namespace

// ===================================================================== RingSvgExporterTest (Java)

// Port of RingSvgExporterTest.renderRingWritesOuterAndInnerCircles.
TEST(RingSvgExporterTest, RenderRingWritesOuterAndInnerCircles)
{
    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.2, true};

    RingSvgExporter::renderRing(builder, 0, 0, 0.05, 0.02, {}, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "r=\"50.000\"")) << contents;
    EXPECT_TRUE(svgTextContains(contents, "r=\"20.000\"")) << contents;
}

// Port of RingSvgExporterTest.holesFromMotorMountsFallsBackToRadialShift. (Despite its name, a
// mount always has a cluster point, the single cluster's at its radial shift, which gives the
// hole: InnerTube::getClusterPoints() adds the radial position.)
TEST(RingSvgExporterTest, HolesFromMotorMountsFallsBackToRadialShift)
{
    InnerTube tube;
    tube.setOuterRadius(0.01);
    tube.setRadialShift(0.02, -0.01);

    const std::array<const InnerTube*, 1>    mounts{&tube};
    const std::vector<RingSvgExporter::Hole> holes = RingSvgExporter::holesFromMotorMounts(mounts);
    ASSERT_EQ(1U, holes.size());
    const RingSvgExporter::Hole hole = holes.front();
    EXPECT_NEAR(0.02, hole.offsetY, 1e-9);
    EXPECT_NEAR(-0.01, hole.offsetZ, 1e-9);
    EXPECT_NEAR(0.01, hole.radius, 1e-9);
}

// ============================================================================ RingSvgExporter

// The probe's case ring-holes-crosshair: the outer circle (no inner one for an inner radius of 0),
// the crosshair on the centre, then each hole around the centre moved by its offset with a
// crosshair of its own: on a hole of 0.3 mm radius the arm, at most 0.27 mm, is raised to the
// 0.5 mm minimum; on one of 9 mm it is half the 2 mm crosshair size.
TEST(RingSvgExporter, DrawsTheHolesWithTheirCrosshairs)
{
    const std::array<RingSvgExporter::Hole, 2> holes{
        RingSvgExporter::Hole{.offsetY = 0.01, .offsetZ = -0.005, .radius = 0.0003},
        RingSvgExporter::Hole{.offsetY = -0.02, .offsetZ = 0.0, .radius = 0.009}};
    SvgBuilder builder;
    RingSvgExporter::renderRing(builder, 0.05, 0.06, 0.04, 0.0, holes, crosshairRingOptions(2.0));
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="80.100mm" version="1.1" viewBox="9.950 19.950 80.100 80.100" width="80.100mm">
    <circle cx="50.000" cy="60.000" fill="none" r="40.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="49.000" x2="51.000" y1="60.000" y2="60.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="50.000" x2="50.000" y1="59.000" y2="61.000"/>
    <circle cx="60.000" cy="55.000" fill="none" r="0.300" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="59.500" x2="60.500" y1="55.000" y2="55.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="60.000" x2="60.000" y1="54.500" y2="55.500"/>
    <circle cx="30.000" cy="60.000" fill="none" r="9.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="29.000" x2="31.000" y1="60.000" y2="60.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="30.000" x2="30.000" y1="59.000" y2="61.000"/>
</svg>
)svg");
    EXPECT_EQ(ringSheetDigest(text),
              "6f953fbfaf347edb3ca250c2f08bee333d42faf2f26dd560e08e2ea863a5a49f");
}

// The probe's case centering-ring and its HOLE lines: a double cluster's mount gives a hole of its
// outer radius at each cluster point (9 mm to either side: the separation is the mount's diameter);
// the centering ring is drawn at the origin with its outer and inner circle and the holes.
TEST(RingSvgExporter, DrawsACenteringRingWithTheHolesOfAClusteredMount)
{
    CenteringRing ring;
    ring.setOuterRadius(0.03);
    ring.setInnerRadius(0.01);
    InnerTube mount;
    mount.setOuterRadius(0.009);
    mount.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    ASSERT_EQ(mount.getClusterConfiguration().getXmlName(), "double");

    const std::array<const InnerTube*, 1>    mounts{&mount};
    const std::vector<RingSvgExporter::Hole> holes = RingSvgExporter::holesFromMotorMounts(mounts);
    EXPECT_EQ(holes, (std::vector<RingSvgExporter::Hole>{
                         {.offsetY = -0.009, .offsetZ = 0.0, .radius = 0.009},
                         {.offsetY = 0.009, .offsetZ = 0.0, .radius = 0.009}}));

    SvgBuilder builder;
    RingSvgExporter::drawCenteringRing(ring, builder, plainRingOptions(), holes);
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="60.100mm" version="1.1" viewBox="-30.050 -30.050 60.100 60.100" width="60.100mm">
    <circle cx="0.000" cy="0.000" fill="none" r="30.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="0.000" cy="0.000" fill="none" r="10.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="-9.000" cy="0.000" fill="none" r="9.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="9.000" cy="0.000" fill="none" r="9.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(ringSheetDigest(text),
              "f609aa056ebc35f7d2a1b47d99083c7f32935246ebde30e266ee665a0fc4a190");
}

// The probe's case bulkhead-holes and its HOLE line: a radially shifted mount's hole is at its
// shift (computed through its radial position and direction, so compared within 1e-9 as the JUnit
// test compares it; the sheet's 5.000 and 3.000 mm lie far from a rounding boundary of "%.3f", so
// the last bits libm gives on each platform cannot change its text); a bulkhead has no inner
// circle; with the crosshair on, the bulkhead's centre and the hole get one each.
TEST(RingSvgExporter, DrawsABulkheadWithTheHoleOfAShiftedMount)
{
    Bulkhead bulkhead;
    bulkhead.setOuterRadius(0.02);
    InnerTube shifted;
    shifted.setOuterRadius(0.004);
    shifted.setRadialShift(0.005, 0.003);

    const std::array<const InnerTube*, 1>    mounts{&shifted};
    const std::vector<RingSvgExporter::Hole> holes = RingSvgExporter::holesFromMotorMounts(mounts);
    ASSERT_EQ(holes.size(), 1U);
    EXPECT_NEAR(holes.front().offsetY, 0.005, 1e-9);
    EXPECT_NEAR(holes.front().offsetZ, 0.003, 1e-9);
    EXPECT_EQ(holes.front().radius, 0.004);

    SvgBuilder builder;
    RingSvgExporter::drawBulkhead(bulkhead, builder, crosshairRingOptions(2.0), holes);
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="40.100mm" version="1.1" viewBox="-20.050 -20.050 40.100 40.100" width="40.100mm">
    <circle cx="0.000" cy="0.000" fill="none" r="20.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="-1.000" x2="1.000" y1="0.000" y2="0.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="0.000" x2="0.000" y1="-1.000" y2="1.000"/>
    <circle cx="5.000" cy="3.000" fill="none" r="4.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="4.000" x2="6.000" y1="3.000" y2="3.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="5.000" x2="5.000" y1="2.000" y2="4.000"/>
</svg>
)svg");
    EXPECT_EQ(ringSheetDigest(text),
              "e5fb86964d7eda7e2cc058e5816b2f6e8895f6bb0f0e7b0e337c43b06a329592");
}

// Java's holesFromMotorMounts(): no mount (Java's null or empty list) gives no hole, and a null
// mount in the list is skipped.
TEST(RingSvgExporter, SkipsMissingMounts)
{
    EXPECT_TRUE(RingSvgExporter::holesFromMotorMounts({}).empty());

    InnerTube mount;
    mount.setOuterRadius(0.006);
    const std::array<const InnerTube*, 3>    mounts{nullptr, &mount, nullptr};
    const std::vector<RingSvgExporter::Hole> holes = RingSvgExporter::holesFromMotorMounts(mounts);
    EXPECT_EQ(
        holes,
        (std::vector<RingSvgExporter::Hole>{{.offsetY = 0.0, .offsetZ = 0.0, .radius = 0.006}}));
}
