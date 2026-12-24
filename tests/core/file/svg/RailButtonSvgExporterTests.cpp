#include "QtRocket/file/svg/RailButtonSvgExporter.h"

#include <cstddef>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "file/svg/SvgExporterTestSupport.h"

// RailButtonSvgExporter: the ports of OpenRocket's RailButtonSvgExporterTest (core
// file/svg/export/RailButtonSvgExporterTest.java, 16 methods), which read the sheet
// SvgBuilder::text() gives where Java writes a temporary file and reads it back (the same text),
// and QtRocket's own tests of what OpenRocket draws, pinned from the probe svg-exporters of
// tools/openrocket-probes. Java's @BeforeAll sets up OpenRocket's Guice injector for the rail
// button's preferences; QtRocket's components need none.

namespace
{

using QtRocket::Color;
using QtRocket::RailButton;
using QtRocket::RailButtonSvgExporter;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::Strings::formatFixed;
using QtRocket::Test::javaSplitLength;
using QtRocket::Test::svgPathData;
using QtRocket::Test::SvgPathExtent;
using QtRocket::Test::svgPathExtent;
using QtRocket::Test::svgTextContains;

constexpr Color kBlack{0, 0, 0};
constexpr Color kBlue{0, 0, 255};
constexpr Color kGray{128, 128, 128};

/// Java's createRailButton(): a rail button of the diameters and heights given, its total height
/// the base and flange heights plus an inner height of 2 mm, and its screw height.
[[nodiscard]] std::unique_ptr<RailButton> createSvgRailButton(double outerDiameter,
                                                              double innerDiameter,
                                                              double baseHeight,
                                                              double flangeHeight,
                                                              double screwHeight)
{
    auto railButton = std::make_unique<RailButton>();
    railButton->setOuterDiameter(outerDiameter);
    railButton->setInnerDiameter(innerDiameter);
    railButton->setBaseHeight(baseHeight);
    railButton->setFlangeHeight(flangeHeight);
    // Calculate total height: base + inner + flange
    // innerHeight = totalHeight - baseHeight - flangeHeight
    // So we need to set totalHeight such that innerHeight is reasonable
    // Use a reasonable inner height (e.g., 0.002m = 2mm)
    const double innerHeight = 0.002;
    railButton->setTotalHeight(baseHeight + innerHeight + flangeHeight);
    railButton->setScrewHeight(screwHeight);
    return railButton;
}

/// The checks of drawRailButtonProfileHasCorrectDimensionsInMm on the first path, the base.
void expectRailButtonBase(const SvgPathExtent& extent)
{
    const double width  = extent.width();
    const double height = extent.height();
    // Base rectangle: 20mm wide (outerDiameter), 5mm tall (baseHeight)
    EXPECT_NEAR(20.0, width, 0.1) << "Base rectangle width: expected 20.0mm, got "
                                  << formatFixed(width, 3) << "mm";
    EXPECT_NEAR(5.0, height, 0.1) << "Base rectangle height: expected 5.0mm, got "
                                  << formatFixed(height, 3) << "mm";
    EXPECT_NEAR(0.0, extent.minY, 0.1) << "Base rectangle should start at y=0";
}

/// The checks of drawRailButtonProfileHasCorrectDimensionsInMm on the second path, the inner part.
void expectRailButtonInner(const SvgPathExtent& extent)
{
    const double width  = extent.width();
    const double height = extent.height();
    // Inner rectangle: 10mm wide (innerDiameter), 2mm tall (innerHeight)
    EXPECT_NEAR(10.0, width, 0.1) << "Inner rectangle width: expected 10.0mm, got "
                                  << formatFixed(width, 3) << "mm";
    EXPECT_NEAR(2.0, height, 0.1) << "Inner rectangle height: expected 2.0mm, got "
                                  << formatFixed(height, 3) << "mm";
    EXPECT_NEAR(5.0, extent.minY, 0.1) << "Inner rectangle should start at y=5mm (after base)";
}

/// The checks of drawRailButtonProfileHasCorrectDimensionsInMm on the third path, the flange.
void expectRailButtonFlange(const SvgPathExtent& extent)
{
    const double width  = extent.width();
    const double height = extent.height();
    // Flange rectangle: 20mm wide (outerDiameter), 2mm tall (flangeHeight)
    EXPECT_NEAR(20.0, width, 0.1) << "Flange rectangle width: expected 20.0mm, got "
                                  << formatFixed(width, 3) << "mm";
    EXPECT_NEAR(2.0, height, 0.1) << "Flange rectangle height: expected 2.0mm, got "
                                  << formatFixed(height, 3) << "mm";
    EXPECT_NEAR(7.0, extent.minY, 0.1)
        << "Flange rectangle should start at y=7mm (after base + inner)";
    EXPECT_NEAR(9.0, extent.maxY, 0.1) << "Flange rectangle should end at y=9mm (total height)";
}

/// The checks of drawRailButtonProfileHasCorrectDimensionsInMm on the path @p pathIndex: the base,
/// the inner part and the flange, their widths, heights and places within 0.1 mm (none for a
/// further path, as Java's loop).
void expectRailButtonRectangle(std::size_t pathIndex, const SvgPathExtent& extent)
{
    if (pathIndex == 0)
    {
        expectRailButtonBase(extent);
    }
    else if (pathIndex == 1)
    {
        expectRailButtonInner(extent);
    }
    else if (pathIndex == 2)
    {
        expectRailButtonFlange(extent);
    }
}

}  // namespace

// ================================================================ RailButtonSvgExporterTest (Java)

// Port of RailButtonSvgExporterTest.calculateBoundsForNominalRailButton.
TEST(RailButtonSvgExporterTest, CalculateBoundsForNominalRailButton)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    const RailButtonSvgExporter::Bounds bounds =
        RailButtonSvgExporter::calculateBounds(*railButton);

    EXPECT_NEAR(0.02, bounds.getWidth(), 1e-9);                           // outerDiameter
    EXPECT_NEAR(railButton->getTotalHeight(), bounds.getHeight(), 1e-9);  // totalHeight
    EXPECT_NEAR(-0.01, bounds.getMinX(), 1e-9);                           // -outerRadius
    EXPECT_NEAR(0.0, bounds.getMinY(), 1e-9);                             // bottom at y=0
}

// Port of RailButtonSvgExporterTest.calculateBoundsForRailButtonWithZeroBaseHeight.
TEST(RailButtonSvgExporterTest, CalculateBoundsForRailButtonWithZeroBaseHeight)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.0, 0.002, 0.0);

    const RailButtonSvgExporter::Bounds bounds =
        RailButtonSvgExporter::calculateBounds(*railButton);

    EXPECT_NEAR(0.02, bounds.getWidth(), 1e-9);
    // Height should be innerHeight + flangeHeight
    const double expectedHeight = railButton->getInnerHeight() + railButton->getFlangeHeight();
    EXPECT_NEAR(expectedHeight, bounds.getHeight(), 1e-9);
}

// Port of RailButtonSvgExporterTest.calculateBoundsForRailButtonWithZeroFlangeHeight.
TEST(RailButtonSvgExporterTest, CalculateBoundsForRailButtonWithZeroFlangeHeight)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.0, 0.0);

    const RailButtonSvgExporter::Bounds bounds =
        RailButtonSvgExporter::calculateBounds(*railButton);

    EXPECT_NEAR(0.02, bounds.getWidth(), 1e-9);
    // Height should be baseHeight + innerHeight
    const double expectedHeight = railButton->getBaseHeight() + railButton->getInnerHeight();
    EXPECT_NEAR(expectedHeight, bounds.getHeight(), 1e-9);
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileWritesThreeRectangles.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileWritesThreeRectangles)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain 3 paths (base, inner, flange)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(3U, pathCount) << "Should contain 3 rectangle paths: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileSkipsZeroHeightBase.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileSkipsZeroHeightBase)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.0, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain only 2 paths (inner, flange)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(2U, pathCount) << "Should contain only inner and flange paths: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileSkipsZeroHeightFlange.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileSkipsZeroHeightFlange)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.0, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain only 2 paths (base, inner)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(2U, pathCount) << "Should contain only base and inner paths: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileSkipsZeroHeightInner.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileSkipsZeroHeightInner)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);
    // Set total height equal to base + flange to make inner height zero
    railButton->setTotalHeight(railButton->getBaseHeight() + railButton->getFlangeHeight());

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain only 2 paths (base, flange)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(2U, pathCount) << "Should contain only base and flange paths: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileBaseRectangleHasCorrectDimensions.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileBaseRectangleHasCorrectDimensions)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Base rectangle: outerDiameter wide (20mm), baseHeight tall (5mm)
    // Should contain coordinates: -10mm to +10mm (outerRadius), 0 to 5mm (baseHeight)
    EXPECT_TRUE(svgTextContains(contents, "-10.000") || svgTextContains(contents, "-10.0"))
        << "Should contain negative outer radius: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "10.000") || svgTextContains(contents, "10.0"))
        << "Should contain positive outer radius: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "5.000") || svgTextContains(contents, "5.0"))
        << "Should contain base height coordinate: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileInnerRectangleHasCorrectDimensions.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileInnerRectangleHasCorrectDimensions)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Inner rectangle: innerDiameter wide (10mm), innerHeight tall
    // Should contain coordinates: -5mm to +5mm (innerRadius)
    EXPECT_TRUE(svgTextContains(contents, "-5.000") || svgTextContains(contents, "-5.0"))
        << "Should contain negative inner radius: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "5.000") || svgTextContains(contents, "5.0"))
        << "Should contain positive inner radius: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileFlangeRectangleHasCorrectDimensions.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileFlangeRectangleHasCorrectDimensions)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Flange rectangle: outerDiameter wide (20mm), flangeHeight tall (2mm)
    // Should be positioned at y = baseHeight + innerHeight
    const double      expectedY    = railButton->getBaseHeight() + railButton->getInnerHeight();
    const std::string expectedYStr = formatFixed(expectedY * 1000, 3);  // Convert to mm
    EXPECT_TRUE(svgTextContains(contents, expectedYStr) ||
                svgTextContains(contents, formatFixed(expectedY * 1000, 1)))
        << "Should contain flange Y position: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileRespectsOriginOffset.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileRespectsOriginOffset)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    // Draw at offset origin
    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.1, 0.05, options);

    const std::string contents = builder.text();
    // SVG builder adjusts viewBox, but path coordinates should contain offset values
    // The viewBox will be adjusted, but paths should still be present
    EXPECT_TRUE(svgTextContains(contents, "<path")) << "Should contain path elements: " << contents;
    // Check that paths are written (should have 3 paths for base, inner, flange)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(3U, pathCount) << "Should contain 3 rectangle paths: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileUsesCorrectStrokeColor.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileUsesCorrectStrokeColor)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlue, 0.2};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "stroke=\"rgb(0,0,255)\"") ||
                svgTextContains(contents, "stroke=\"#0000ff\""))
        << "Should contain blue stroke color: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileUsesCorrectStrokeWidth.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileUsesCorrectStrokeWidth)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.3};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "stroke-width=\"0.300\""))
        << "Should contain correct stroke width: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileRectanglesAreStackedCorrectly.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileRectanglesAreStackedCorrectly)
{
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);
    // baseHeight = 0.005 (5mm), innerHeight = 0.002 (2mm), flangeHeight = 0.002 (2mm)
    // Total height = 9mm

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Base: y from 0 to 5mm
    EXPECT_TRUE(svgTextContains(contents, "0.000") || svgTextContains(contents, "0.0"))
        << "Should contain base bottom coordinate: " << contents;
    // Inner: y from 5mm to 7mm
    EXPECT_TRUE(svgTextContains(contents, "5.000") || svgTextContains(contents, "5.0"))
        << "Should contain inner bottom coordinate: " << contents;
    // Flange: y from 7mm to 9mm
    const double flangeBottom =
        (railButton->getBaseHeight() + railButton->getInnerHeight()) * 1000;  // Convert to mm
    const std::string flangeBottomStr = formatFixed(flangeBottom, 3);
    EXPECT_TRUE(svgTextContains(contents, flangeBottomStr) ||
                svgTextContains(contents, formatFixed(flangeBottom, 1)))
        << "Should contain flange bottom coordinate: " << contents;
    const double      flangeTop    = railButton->getTotalHeight() * 1000;  // Convert to mm
    const std::string flangeTopStr = formatFixed(flangeTop, 3);
    EXPECT_TRUE(svgTextContains(contents, flangeTopStr) ||
                svgTextContains(contents, formatFixed(flangeTop, 1)))
        << "Should contain flange top coordinate: " << contents;
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileHasCorrectDimensionsInMm.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileHasCorrectDimensionsInMm)
{
    // Test with specific dimensions: 20mm outer diameter, 10mm inner diameter
    // Base: 5mm, Inner: 2mm, Flange: 2mm
    const auto railButton = createSvgRailButton(0.02, 0.01, 0.005, 0.002, 0.0);
    // outerDiameter = 20mm, innerDiameter = 10mm
    // baseHeight = 5mm, innerHeight = 2mm, flangeHeight = 2mm
    // Total height = 9mm

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(*railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Extract all path coordinates
    const std::vector<std::string> paths = svgPathData(contents);
    for (std::size_t pathIndex = 0; pathIndex < paths.size(); ++pathIndex)
    {
        expectRailButtonRectangle(pathIndex, svgPathExtent(paths[pathIndex]));
    }

    EXPECT_EQ(3U, paths.size()) << "Should have exactly 3 rectangles";
}

// Port of RailButtonSvgExporterTest.drawRailButtonProfileConvertsMetersToMillimetersCorrectly.
TEST(RailButtonSvgExporterTest, DrawRailButtonProfileConvertsMetersToMillimetersCorrectly)
{
    // Test the conversion factor: 1 meter = 1000 millimeters
    // Use a simple case: 10mm outer diameter, 5mm base height
    RailButton railButton;
    railButton.setOuterDiameter(0.01);   // 10mm
    railButton.setInnerDiameter(0.008);  // 8mm
    railButton.setBaseHeight(0.005);     // 5mm
    railButton.setFlangeHeight(0.002);   // 2mm
    railButton.setTotalHeight(0.009);    // 9mm total

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    RailButtonSvgExporter::drawRailButtonProfile(railButton, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Extract first path (base rectangle) and verify dimensions
    const std::vector<std::string> paths = svgPathData(contents);
    ASSERT_FALSE(paths.empty()) << "Should contain at least one path";

    // Parse coordinates
    const SvgPathExtent extent = svgPathExtent(paths.front());

    // Verify conversion: 0.01m outer diameter = 10mm in SVG
    const double width = extent.width();
    EXPECT_NEAR(10.0, width, 0.01) << "Outer diameter conversion: 0.01m should be 10.0mm, got "
                                   << formatFixed(width, 3) << "mm";

    // Verify conversion: 0.005m base height = 5mm in SVG
    const double height = extent.height();
    EXPECT_NEAR(5.0, height, 0.01)
        << "Base height conversion: 0.005m should be 5.0mm, got " << formatFixed(height, 3) << "mm";
}

// ======================================================================= RailButtonSvgExporter

// The probe's case rail-button and its BOUNDS line: a default rail button (9.7 mm outer diameter
// and total height, 8 mm inner diameter, 2 mm base and flange) drawn with its bottom centre at
// (10 mm, 20 mm): the base, the inner part and the flange stacked upwards (+y), each from its
// bottom left corner.
TEST(RailButtonSvgExporter, StacksTheBaseTheInnerPartAndTheFlange)
{
    const RailButton button;

    const RailButtonSvgExporter::Bounds bounds = RailButtonSvgExporter::calculateBounds(button);
    EXPECT_EQ(bounds.getWidth(), 0.0097);
    EXPECT_EQ(bounds.getHeight(), 0.0097);
    EXPECT_EQ(bounds.getMinX(), -0.00485);
    EXPECT_EQ(bounds.getMinY(), 0.0);

    SvgBuilder builder;
    RailButtonSvgExporter::drawRailButtonProfile(
        button, builder, 0.01, 0.02,
        SvgExportOptions{kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01});
    const std::string text = builder.text();
    EXPECT_EQ(text, R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="9.800mm" version="1.1" viewBox="5.100 19.950 9.800 9.800" width="9.800mm">
    <path d="M5.150,20.000 L14.850,20.000 L14.850,22.000 L5.150,22.000 L5.150,20.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M6.000,22.000 L14.000,22.000 L14.000,27.700 L6.000,27.700 L6.000,22.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
    <path d="M5.150,27.700 L14.850,27.700 L14.850,29.700 L5.150,29.700 L5.150,27.700 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
</svg>
)svg");
    EXPECT_EQ(QtRocket::sha256Hex(std::as_bytes(std::span{text})),
              "f48e84adb7d1247549bd6efcac8603ae5ac8b76a23414c6dbed5253bb81a5103");
}

// Java's RailButtonSvgExporter.Bounds: new bounds have width and height 0, but their minima are
// the largest double (Java's getMinX() and getMinY() give the field, unlike FinSvgExporter's);
// a NaN widens nothing.
TEST(RailButtonSvgExporter, EmptyBoundsKeepTheirInitialMinima)
{
    RailButtonSvgExporter::Bounds bounds;
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getHeight(), 0.0);
    EXPECT_EQ(bounds.getMinX(), std::numeric_limits<double>::max());
    EXPECT_EQ(bounds.getMinY(), std::numeric_limits<double>::max());
    bounds.include(std::numeric_limits<double>::quiet_NaN(), -0.001);
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getMinX(), std::numeric_limits<double>::max());
    EXPECT_EQ(bounds.getMinY(), -0.001);
}
