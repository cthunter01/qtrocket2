#include "QtRocket/file/svg/TubeSvgExporter.h"

#include <limits>
#include <span>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Sha256.h"

// TubeSvgExporter: OpenRocket has no JUnit test of its TubeSvgExporter. These tests pin what
// OpenRocket draws for the same calls, the probe svg-exporters of tools/openrocket-probes (each
// test names its case): the side view, the back view's circles at length + 10 mm + the outer
// radius, the crosshair and its clamping, filled tubes, and the bounds.

namespace
{

using QtRocket::BodyTube;
using QtRocket::Bulkhead;
using QtRocket::Color;
using QtRocket::LaunchLug;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::TubeSvgExporter;

constexpr Color kBlack{0, 0, 0};
constexpr Color kGray{128, 128, 128};

/// The probe's plain(): the SVG options dialog's defaults (the crosshair off).
[[nodiscard]] SvgExportOptions plainTubeOptions()
{
    return {kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01};
}

/// The probe's crosshair(sizeMm): the same with the crosshair on, @p sizeMm long.
[[nodiscard]] SvgExportOptions crosshairTubeOptions(double sizeMm)
{
    return {kBlack, 0.1, true, kGray, sizeMm, true, kBlack, 0.01};
}

/// The SHA-256 of @p text's bytes, as the probe's sheets are pinned.
[[nodiscard]] std::string tubeSheetDigest(std::string_view text)
{
    return QtRocket::sha256Hex(std::as_bytes(std::span{text}));
}

}  // namespace

// The probe's case tube and its BOUNDS line: the side view from the origin (10 mm, 35 mm), 200 mm
// long and 50 mm high, and the back view's outer and inner circles centred 10 mm and one outer
// radius to its right (245 mm); the bounds are both views side by side.
TEST(TubeSvgExporter, DrawsTheSideViewAndTheBackView)
{
    const BodyTube tube{0.2, 0.025, 0.001};

    const TubeSvgExporter::Bounds bounds = TubeSvgExporter::calculateBounds(tube, tube.getLength());
    EXPECT_EQ(bounds.getWidth(), 0.26);
    EXPECT_EQ(bounds.getHeight(), 0.05);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.025);

    SvgBuilder builder;
    TubeSvgExporter::drawTubeProfile(tube, tube.getLength(), builder, 0.01, 0.035,
                                     plainTubeOptions());
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="50.100mm" version="1.1" viewBox="9.950 9.950 260.100 50.100" width="260.100mm">
    <path d="M10.000,60.000 L210.000,60.000 L210.000,10.000 L10.000,10.000 L10.000,60.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="245.000" cy="35.000" fill="none" r="25.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="245.000" cy="35.000" fill="none" r="24.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "a922b9403df66a349322c3348e8cd2b547fe3e9164f9281403665d9cf8d322ae");
}

// The probe's case tube-crosshair: the crosshair marks the back view's centre in the crosshair
// colour and the stroke width, each arm half the 2 mm crosshair size long.
TEST(TubeSvgExporter, DrawsTheCrosshairOnTheBackView)
{
    const BodyTube tube{0.2, 0.025, 0.001};
    SvgBuilder     builder;
    TubeSvgExporter::drawTubeProfile(tube, tube.getLength(), builder, 0.01, 0.035,
                                     crosshairTubeOptions(2.0));
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="50.100mm" version="1.1" viewBox="9.950 9.950 260.100 50.100" width="260.100mm">
    <path d="M10.000,60.000 L210.000,60.000 L210.000,10.000 L10.000,10.000 L10.000,60.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="245.000" cy="35.000" fill="none" r="25.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="245.000" cy="35.000" fill="none" r="24.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="244.000" x2="246.000" y1="35.000" y2="35.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="245.000" x2="245.000" y1="34.000" y2="36.000"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "bcaab4f44d38f154b32ce3783632929ce35769a2b5c716621dae81563a8bf0d3");
}

// The probe's case lug-crosshair-minimum: on a launch lug of 0.5 mm radius the arm, at most 0.9
// times the radius (0.45 mm), is raised to the 0.5 mm minimum.
TEST(TubeSvgExporter, RaisesTheCrosshairToItsMinimum)
{
    LaunchLug lug;
    lug.setOuterRadius(0.0005);
    lug.setThickness(0.0001);
    lug.setLength(0.03);
    SvgBuilder builder;
    TubeSvgExporter::drawTubeProfile(lug, lug.getLength(), builder, 0, 0,
                                     crosshairTubeOptions(2.0));
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="1.100mm" version="1.1" viewBox="-0.050 -0.550 41.100 1.100" width="41.100mm">
    <path d="M0.000,0.500 L30.000,0.500 L30.000,-0.500 L0.000,-0.500 L0.000,0.500 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="40.500" cy="0.000" fill="none" r="0.500" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="40.500" cy="0.000" fill="none" r="0.400" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="40.000" x2="41.000" y1="0.000" y2="0.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="40.500" x2="40.500" y1="-0.500" y2="0.500"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "fe186a7ac2f18b1c82fc2e5c66c65e2186297cf6c1825aba410b159f60969dff");
}

// The probe's case tube-crosshair-maximum: a 200 mm crosshair on a tube of 100 mm radius is cut
// to 0.9 times the radius (90 mm) and then to the 50 mm maximum.
TEST(TubeSvgExporter, CutsTheCrosshairToItsMaximum)
{
    const BodyTube large{0.3, 0.1, 0.002};
    SvgBuilder     builder;
    TubeSvgExporter::drawTubeProfile(large, large.getLength(), builder, 0, 0,
                                     crosshairTubeOptions(200.0));
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="200.100mm" version="1.1" viewBox="-0.050 -100.050 510.100 200.100" width="510.100mm">
    <path d="M0.000,100.000 L300.000,100.000 L300.000,-100.000 L0.000,-100.000 L0.000,100.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="410.000" cy="0.000" fill="none" r="100.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <circle cx="410.000" cy="0.000" fill="none" r="98.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="360.000" x2="460.000" y1="0.000" y2="0.000"/>
    <line stroke="rgb(128,128,128)" stroke-linecap="square" stroke-width="0.100" x1="410.000" x2="410.000" y1="-50.000" y2="50.000"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "cd79f934208d15f0f50e00e1d63ad7df60d89151b1893c59df37b53c3350f315");
}

// The probe's case filled-lug: a launch lug whose wall is its radius has no inner circle.
TEST(TubeSvgExporter, DrawsNoInnerCircleForASolidLaunchLug)
{
    LaunchLug solid;
    solid.setOuterRadius(0.005);
    solid.setThickness(0.005);
    solid.setLength(0.04);
    EXPECT_EQ(solid.getInnerRadius(), 0.0);
    SvgBuilder builder;
    TubeSvgExporter::drawTubeProfile(solid, solid.getLength(), builder, 0, 0, plainTubeOptions());
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="10.100mm" version="1.1" viewBox="-0.050 -5.050 60.100 10.100" width="60.100mm">
    <path d="M0.000,5.000 L40.000,5.000 L40.000,-5.000 L0.000,-5.000 L0.000,5.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="55.000" cy="0.000" fill="none" r="5.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "9c161adf33d55f04d2dce9353011e10b821c320831d2d5c4623b1b3640c652f3");
}

// The probe's case filled-body-tube: a filled body tube has no inner circle.
TEST(TubeSvgExporter, DrawsNoInnerCircleForAFilledBodyTube)
{
    const BodyTube filled{0.1, 0.02, true};
    EXPECT_EQ(filled.getInnerRadius(), 0.0);
    SvgBuilder builder;
    TubeSvgExporter::drawTubeProfile(filled, filled.getLength(), builder, 0, 0, plainTubeOptions());
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="40.100mm" version="1.1" viewBox="-0.050 -20.050 150.100 40.100" width="150.100mm">
    <path d="M0.000,20.000 L100.000,20.000 L100.000,-20.000 L0.000,-20.000 L0.000,20.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="130.000" cy="0.000" fill="none" r="20.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "40f17023d9575a73f41091054a432d12e4547e7051c3926aba6062b61ceda5ee");
}

// The probe's case bulkhead: a bulkhead, a ring without a hole, is drawn as a filled tube: its
// side view and one circle.
TEST(TubeSvgExporter, DrawsABulkheadAsAFilledRing)
{
    Bulkhead bulkhead;
    bulkhead.setOuterRadius(0.02);
    bulkhead.setLength(0.005);
    EXPECT_EQ(bulkhead.getInnerRadius(), 0.0);
    SvgBuilder builder;
    TubeSvgExporter::drawTubeProfile(bulkhead, bulkhead.getLength(), builder, 0, 0,
                                     plainTubeOptions());
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="40.100mm" version="1.1" viewBox="-0.050 -20.050 55.100 40.100" width="55.100mm">
    <path d="M0.000,20.000 L5.000,20.000 L5.000,-20.000 L0.000,-20.000 L0.000,20.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <circle cx="35.000" cy="0.000" fill="none" r="20.000" stroke="rgb(0,0,0)" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(tubeSheetDigest(text),
              "0711091fafbde3d289addc2c3ad831d954182f57176186896434f53dacc923a1");
}

// The bounds of a tube's views: x from 0 to the length + 0.01 m + the diameter, y one outer radius
// up and down; Java's Bounds compare as its ifs (a NaN widens nothing; new bounds are empty).
TEST(TubeSvgExporter, BoundsAreBothViewsSideBySide)
{
    const BodyTube                tube{0.3, 0.04, 0.002};
    const TubeSvgExporter::Bounds bounds = TubeSvgExporter::calculateBounds(tube, 0.3);
    EXPECT_EQ(bounds.getWidth(), 0.3 + 0.01 + (0.04 * 2.0));
    EXPECT_EQ(bounds.getHeight(), 0.08);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.04);

    TubeSvgExporter::Bounds empty;
    EXPECT_EQ(empty.getWidth(), 0.0);
    EXPECT_EQ(empty.getHeight(), 0.0);
    EXPECT_EQ(empty.getMaxAbsY(), 0.0);
    empty.include(std::numeric_limits<double>::quiet_NaN(),
                  std::numeric_limits<double>::quiet_NaN());
    EXPECT_EQ(empty.getWidth(), 0.0);
    EXPECT_EQ(empty.getMaxAbsY(), 0.0);

    const TubeSvgExporter::Bounds box{QtRocket::BoundingBox{QtRocket::Coordinate{-0.001, -0.007, 0},
                                                            QtRocket::Coordinate{0.004, 0.005, 0}}};
    EXPECT_DOUBLE_EQ(box.getWidth(), 0.005);
    EXPECT_DOUBLE_EQ(box.getHeight(), 0.012);
    EXPECT_EQ(box.getMaxAbsY(), 0.007);
}
