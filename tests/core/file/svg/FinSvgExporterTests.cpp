#include "QtRocket/file/svg/FinSvgExporter.h"

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Sha256.h"

// FinSvgExporter: OpenRocket has no JUnit test of its FinSvgExporter (Swing's
// FinSetConfigTest.testExportToSVG, of the dead ComponentSvgExportService, asserts nothing and is
// not ported). These tests pin what OpenRocket draws for the same calls, the probe svg-exporters of
// tools/openrocket-probes (each test names its case): the fin's continuous outline with its tab
// let into the root, and a tab that lies beyond the fin, which QtRocket draws where it is
// (OpenRocket bug 187; the probe shows Java's shifted tab).

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::FinSvgExporter;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::TrapezoidFinSet;

constexpr Color kBlack{0, 0, 0};
constexpr Color kGray{128, 128, 128};

/// The probe's plain(): the SVG options dialog's defaults (the crosshair off).
[[nodiscard]] SvgExportOptions plainFinOptions()
{
    return {kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01};
}

/// The SHA-256 of @p text's bytes, as the probe's sheets are pinned.
[[nodiscard]] std::string finSheetDigest(std::string_view text)
{
    return QtRocket::sha256Hex(std::as_bytes(std::span{text}));
}

/// The probe's finSet(): three trapezoidal fins (root chord 50 mm, tip chord 30 mm, sweep 20 mm,
/// height 40 mm) at the back of @p body, named "Fins", with a tab 10 mm high and 20 mm long whose
/// front edge is @p tabOffset behind the fin's front.
TrapezoidFinSet& addProbeFins(BodyTube& body, double tabOffset)
{
    auto& fins = body.addChild(std::make_unique<TrapezoidFinSet>(3, 0.05, 0.03, 0.02, 0.04));
    fins.setAxialMethod(AxialMethod::BOTTOM);
    fins.setAxialOffset(0);
    fins.setName("Fins");
    fins.setTabHeight(0.01);
    fins.setTabLength(0.02);
    fins.setTabOffsetMethod(AxialMethod::TOP);
    fins.setTabOffset(tabOffset);
    return fins;
}

/// The data of the path @p index of @p builder, empty when there is none.
[[nodiscard]] std::string finPathData(const SvgBuilder& builder, std::size_t index)
{
    if (index >= builder.elements().size())
    {
        return {};
    }
    return std::string(builder.elements()[index].attribute("d").value_or(std::string_view{}));
}

}  // namespace

// The probe's case fin-tab-inside: a tab under the fin is let into the root of one closed outline,
// in the fin frame (x aft from the root's leading edge, y outwards; the tab's y negative); the
// bounds reach the tab.
TEST(FinSvgExporter, LetsATabUnderTheFinIntoItsOutline)
{
    BodyTube                     body{0.3, 0.025, 0.001};
    const TrapezoidFinSet&       fins   = addProbeFins(body, 0.01);
    const FinSvgExporter::Bounds bounds = FinSvgExporter::calculateBounds(fins);
    EXPECT_FALSE(fins.isTabBeyondFin());
    EXPECT_EQ(bounds.getWidth(), 0.05);
    EXPECT_EQ(bounds.getHeight(), 0.05);
    EXPECT_EQ(bounds.getMinX(), 0.0);
    EXPECT_EQ(bounds.getMinY(), -0.01);

    SvgBuilder builder;
    FinSvgExporter::drawFinSet(fins, builder, 0, 0, plainFinOptions());
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="50.100mm" version="1.1" viewBox="-0.050 -10.050 50.100 50.100" width="50.100mm">
    <path d="M0.000,0.000 L20.000,40.000 L50.000,40.000 L50.000,0.000 L30.000,0.000 L30.000,-10.000 L10.000,-10.000 L10.000,0.000 L0.000,0.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(finSheetDigest(text),
              "9ce541fa065812860928462c700d9095ca310ff27d1526c8927135c143d13527");
}

// OpenRocket bug 187, the probe's case fin-tab-beyond: a tab that lies beyond the fin is a second
// path, in the fin frame as the outline, 70 to 90 mm behind the root's leading edge and 10 mm
// deep. Java moves it by the fin front as well (the fin's 0.25 m down the tube and the tube's
// 25 mm radius): it writes the tab as "M320.000,25.000 L320.000,15.000 L340.000,15.000
// L340.000,25.000 L320.000,25.000 Z" on a sheet 340.100 mm wide, and its bounds are 0.34 m wide,
// 0.04 m high and start at y 0. QtRocket's tab is in line with the root, and the bounds reach it
// there.
TEST(FinSvgExporter, DrawsATabBeyondTheFinInLineWithTheRoot)
{
    BodyTube               body{0.3, 0.025, 0.001};
    const TrapezoidFinSet& fins = addProbeFins(body, 0.07);
    EXPECT_TRUE(fins.isTabBeyondFin());

    const FinSvgExporter::Bounds bounds = FinSvgExporter::calculateBounds(fins);
    EXPECT_DOUBLE_EQ(bounds.getWidth(), 0.09);
    EXPECT_DOUBLE_EQ(bounds.getHeight(), 0.05);
    EXPECT_EQ(bounds.getMinX(), 0.0);
    EXPECT_EQ(bounds.getMinY(), -0.01);

    SvgBuilder builder;
    FinSvgExporter::drawFinSet(fins, builder, 0, 0, plainFinOptions());
    EXPECT_EQ(finPathData(builder, 1),
              "M70.000,0.000 L70.000,-10.000 L90.000,-10.000 L90.000,0.000 L70.000,0.000 Z");
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="50.100mm" version="1.1" viewBox="-0.050 -10.050 90.100 50.100" width="90.100mm">
    <path d="M0.000,0.000 L20.000,40.000 L50.000,40.000 L50.000,0.000 L50.000,0.000 L0.000,0.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M70.000,0.000 L70.000,-10.000 L90.000,-10.000 L90.000,0.000 L70.000,0.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
</svg>
)svg");
}

// The parts export draws a fin at an offset (its tile's origin less the bounds' minimum): the
// outline and a tab beyond the fin move by the same offset (OpenRocket bug 187).
TEST(FinSvgExporter, MovesTheOutlineAndTheTabByTheSameOffset)
{
    BodyTube               body{0.3, 0.025, 0.001};
    const TrapezoidFinSet& fins = addProbeFins(body, 0.07);

    SvgBuilder builder;
    FinSvgExporter::drawFinSet(fins, builder, 0.01, 0.02, plainFinOptions());
    EXPECT_EQ(finPathData(builder, 0),
              "M10.000,20.000 L30.000,60.000 L60.000,60.000 L60.000,20.000 L60.000,20.000 "
              "L10.000,20.000 Z");
    EXPECT_EQ(finPathData(builder, 1),
              "M80.000,20.000 L80.000,10.000 L100.000,10.000 L100.000,20.000 L80.000,20.000 Z");
}

// Java's FinSvgExporter.Bounds: new bounds are empty, their width and height 0 and their minima
// 0 (not the largest double, as RailButtonSvgExporter's).
TEST(FinSvgExporter, EmptyBoundsAreZero)
{
    const FinSvgExporter::Bounds bounds;
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getHeight(), 0.0);
    EXPECT_EQ(bounds.getMinX(), 0.0);
    EXPECT_EQ(bounds.getMinY(), 0.0);
}
