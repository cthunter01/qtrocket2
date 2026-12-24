#include "QtRocket/file/svg/ProfileSvgExporter.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/svg/SvgBuilder.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Sha256.h"
#include "QtRocket/util/Strings.h"
#include "file/svg/SvgExporterTestSupport.h"

// ProfileSvgExporter: the ports of OpenRocket's ProfileSvgExporterTest (core
// file/svg/export/ProfileSvgExporterTest.java, 16 methods), which read the sheet SvgBuilder::text()
// gives where Java writes a temporary file and reads it back (the same text), and QtRocket's own
// tests of what OpenRocket draws, pinned from the probe svg-exporters of tools/openrocket-probes
// (each test names its case). Java's test class extends BaseTestCase for OpenRocket's
// preferences; QtRocket's components need none.

namespace
{

using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::NoseCone;
using QtRocket::ProfileSvgExporter;
using QtRocket::SvgBuilder;
using QtRocket::SvgExportOptions;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::Test::javaSplitLength;
using QtRocket::Test::svgPathData;
using QtRocket::Test::SvgPathExtent;
using QtRocket::Test::svgPathExtent;
using QtRocket::Test::svgTextContains;

constexpr Color kBlack{0, 0, 0};
constexpr Color kRed{255, 0, 0};
constexpr Color kGray{128, 128, 128};

/// The options of the probe's sheets: the SVG options dialog's defaults (the crosshair off).
[[nodiscard]] SvgExportOptions probeProfileOptions()
{
    return {kBlack, 0.1, false, kGray, 2.0, true, kBlack, 0.01};
}

/// The SHA-256 of @p text's bytes, as the probe's sheets are pinned.
[[nodiscard]] std::string profileSheetDigest(std::string_view text)
{
    return QtRocket::sha256Hex(std::as_bytes(std::span{text}));
}

/// The value of the attribute @p name of the element @p index of @p builder, empty when there is
/// none.
[[nodiscard]] std::string profileAttribute(const SvgBuilder& builder, std::size_t index,
                                           std::string_view name)
{
    if (index >= builder.elements().size())
    {
        return {};
    }
    return std::string(builder.elements()[index].attribute(name).value_or(std::string_view{}));
}

/// Java's verifyPathDimensions(): finds the path of the largest extent (width times height) and
/// compares its width and height with the expected ones within @p toleranceMm.
void verifyProfilePathDimensions(std::string_view svgContent, double expectedWidthMm,
                                 double expectedHeightMm, double toleranceMm)
{
    // Extract all path data attributes
    const std::vector<std::string> paths = svgPathData(svgContent);
    if (paths.empty())
    {
        ADD_FAILURE() << "No path data found in SVG: " << svgContent;
        return;
    }

    // Find the largest path (main component body, not shoulders)
    double                     maxArea = 0;
    std::optional<std::string> mainPathData;
    double                     mainWidth  = 0;
    double                     mainHeight = 0;
    for (const std::string& pathData : paths)
    {
        const SvgPathExtent extent = svgPathExtent(pathData);
        const double        width  = extent.width();
        const double        height = extent.height();
        const double        area   = width * height;

        // Keep the largest path (main component)
        if (area > maxArea)
        {
            maxArea      = area;
            mainPathData = pathData;
            mainWidth    = width;
            mainHeight   = height;
        }
    }

    ASSERT_TRUE(mainPathData.has_value()) << "Should have found at least one path";
    EXPECT_NEAR(expectedWidthMm, mainWidth, toleranceMm)
        << "Width mismatch: expected " << QtRocket::Strings::formatFixed(expectedWidthMm, 3)
        << "mm, got " << QtRocket::Strings::formatFixed(mainWidth, 3)
        << "mm (path: " << mainPathData.value_or(std::string{}) << ")";
    EXPECT_NEAR(expectedHeightMm, mainHeight, toleranceMm)
        << "Height mismatch: expected " << QtRocket::Strings::formatFixed(expectedHeightMm, 3)
        << "mm, got " << QtRocket::Strings::formatFixed(mainHeight, 3)
        << "mm (path: " << mainPathData.value_or(std::string{}) << ")";
}

/// Whether @p extent is the shoulder Java's verifyShoulderDimensions() looks for: a fore shoulder
/// left of 0, an aft one from @p expectedStartX on, of the expected length and height within
/// 0.1 mm.
[[nodiscard]] bool isProfileShoulder(const SvgPathExtent& extent, double expectedStartX,
                                     double expectedLengthMm, double expectedHeightMm,
                                     std::string_view shoulderType)
{
    const double length = extent.width();
    const double height = extent.height();
    const bool   sized =
        std::abs(length - expectedLengthMm) < 0.1 && std::abs(height - expectedHeightMm) < 0.1;
    if (shoulderType == "fore")
    {
        return extent.minX < 0 && sized;
    }
    if (shoulderType == "aft")
    {
        return extent.minX >= expectedStartX && sized;
    }
    return false;
}

/// Java's verifyShoulderDimensions(): a path of the shoulder's place and size is in the sheet, its
/// length and height within 0.1 mm. (Java's unused expectedStartY is kept as a parameter.)
void verifyProfileShoulderDimensions(std::string_view svgContent, double expectedStartX,
                                     double /*expectedStartY*/, double   expectedLengthMm,
                                     double expectedHeightMm, std::string_view shoulderType)
{
    bool found = false;
    for (const std::string& pathData : svgPathData(svgContent))
    {
        // Check if this path matches the expected shoulder dimensions
        const SvgPathExtent extent = svgPathExtent(pathData);
        if (isProfileShoulder(extent, expectedStartX, expectedLengthMm, expectedHeightMm,
                              shoulderType))
        {
            found = true;
            EXPECT_NEAR(expectedLengthMm, extent.width(), 0.1)
                << shoulderType << " shoulder length: expected "
                << QtRocket::Strings::formatFixed(expectedLengthMm, 3) << "mm, got "
                << QtRocket::Strings::formatFixed(extent.width(), 3) << "mm";
            EXPECT_NEAR(expectedHeightMm, extent.height(), 0.1)
                << shoulderType << " shoulder height: expected "
                << QtRocket::Strings::formatFixed(expectedHeightMm, 3) << "mm, got "
                << QtRocket::Strings::formatFixed(extent.height(), 3) << "mm";
            break;
        }
    }

    EXPECT_TRUE(found) << "Shoulder " << shoulderType
                       << " not found with expected dimensions in SVG";
}

/// The JUnit tests' conical nose cone: 0.1 m long, 0.05 m aft radius, 0 fore radius.
void makeJUnitNoseCone(NoseCone& noseCone)
{
    noseCone.setLength(0.1);
    noseCone.setAftRadius(0.05);
    noseCone.setForeRadius(0.0);
    noseCone.setShapeType(TransitionShape::CONICAL);
}

/// The JUnit tests' conical transition: 0.15 m long, radii 0.03 m to 0.05 m, no shoulder.
void makeJUnitTransition(Transition& transition)
{
    transition.setLength(0.15);
    transition.setForeRadius(0.03);
    transition.setAftRadius(0.05);
    transition.setShapeType(TransitionShape::CONICAL);
}

/// The number of points of the profile of a conical nose cone of @p length (and radius 0.02 m).
[[nodiscard]] std::size_t conicalProfilePointCount(double length)
{
    const NoseCone cone{TransitionShape::CONICAL, length, 0.02};
    SvgBuilder     builder;
    ProfileSvgExporter::drawClosedProfile(cone, builder, 0, 0, probeProfileOptions());
    return QtRocket::Test::svgPathPoints(profileAttribute(builder, 0, "d")).size();
}

}  // namespace

// ================================================================== ProfileSvgExporterTest (Java)

// Port of ProfileSvgExporterTest.calculateBoundsForConstantRadiusComponent.
TEST(ProfileSvgExporterTest, CalculateBoundsForConstantRadiusComponent)
{
    BodyTube tube;
    tube.setOuterRadius(0.05);
    tube.setLength(0.2);

    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(tube);

    EXPECT_NEAR(0.2, bounds.getWidth(), 1e-9);
    // getMaxAbsY returns the maximum absolute Y value (radius), not the total height
    EXPECT_NEAR(0.05, bounds.getMaxAbsY(), 1e-9);  // radius
}

// Port of ProfileSvgExporterTest.calculateBoundsForVariableRadiusComponent.
TEST(ProfileSvgExporterTest, CalculateBoundsForVariableRadiusComponent)
{
    NoseCone noseCone;
    makeJUnitNoseCone(noseCone);

    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(noseCone);

    EXPECT_NEAR(0.1, bounds.getWidth(), 1e-6);
    EXPECT_TRUE(bounds.getMaxAbsY() > 0);
    EXPECT_TRUE(bounds.getMaxAbsY() <= 0.05);
}

// Port of ProfileSvgExporterTest.calculateBoundsForTransitionWithShoulders.
TEST(ProfileSvgExporterTest, CalculateBoundsForTransitionWithShoulders)
{
    Transition transition;
    makeJUnitTransition(transition);
    transition.setForeShoulderLength(0.02);
    transition.setForeShoulderRadius(0.03);
    transition.setAftShoulderLength(0.025);
    transition.setAftShoulderRadius(0.05);

    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(transition);

    // Should include transition body plus shoulders
    EXPECT_TRUE(bounds.getWidth() >= 0.15);
    // Width should account for shoulders extending beyond transition body
    EXPECT_TRUE(bounds.getWidth() >= 0.15 + 0.02 + 0.025);
}

// Port of ProfileSvgExporterTest.drawClosedProfileForConstantRadiusWritesRectangle.
TEST(ProfileSvgExporterTest, DrawClosedProfileForConstantRadiusWritesRectangle)
{
    BodyTube tube;
    tube.setOuterRadius(0.05);
    tube.setLength(0.2);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain path data with rectangle coordinates
    EXPECT_TRUE(svgTextContains(contents, "M")) << "Should contain path with Move command";
    EXPECT_TRUE(svgTextContains(contents, "L")) << "Should contain path with Line commands";
    // Check for expected coordinates (converted to mm: 0.05m = 50mm, 0.2m = 200mm)
    EXPECT_TRUE(svgTextContains(contents, "50.000") || svgTextContains(contents, "50.0"))
        << "Should contain radius coordinate: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "200.000") || svgTextContains(contents, "200.0"))
        << "Should contain length coordinate: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileForVariableRadiusWritesCurvedPath.
TEST(ProfileSvgExporterTest, DrawClosedProfileForVariableRadiusWritesCurvedPath)
{
    NoseCone noseCone;
    makeJUnitNoseCone(noseCone);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(noseCone, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "M")) << "Should contain path with Move command";
    EXPECT_TRUE(svgTextContains(contents, "L")) << "Should contain path with Line commands";
    // Should have many points for variable radius
    const std::size_t lineCount = javaSplitLength(contents, "L") - 1;
    EXPECT_TRUE(lineCount > 10) << "Variable radius should have many line segments";
}

// Port of ProfileSvgExporterTest.drawClosedProfileForTransitionWithForeShoulder.
TEST(ProfileSvgExporterTest, DrawClosedProfileForTransitionWithForeShoulder)
{
    Transition transition;
    makeJUnitTransition(transition);
    transition.setForeShoulderLength(0.02);
    transition.setForeShoulderRadius(0.03);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain multiple paths (transition body + fore shoulder)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_TRUE(pathCount >= 2) << "Should contain transition body and fore shoulder paths";
    // Fore shoulder extends backward (negative X)
    EXPECT_TRUE(svgTextContains(contents, "-20.000") || svgTextContains(contents, "-20.0"))
        << "Should contain negative coordinate for fore shoulder: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileForTransitionWithAftShoulder.
TEST(ProfileSvgExporterTest, DrawClosedProfileForTransitionWithAftShoulder)
{
    Transition transition;
    makeJUnitTransition(transition);
    transition.setAftShoulderLength(0.025);
    transition.setAftShoulderRadius(0.05);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain multiple paths (transition body + aft shoulder)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_TRUE(pathCount >= 2) << "Should contain transition body and aft shoulder paths";
    // Aft shoulder extends forward (positive X beyond transition length)
    EXPECT_TRUE(svgTextContains(contents, "175.000") || svgTextContains(contents, "175.0"))
        << "Should contain coordinate beyond transition length for aft shoulder: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileForTransitionWithBothShoulders.
TEST(ProfileSvgExporterTest, DrawClosedProfileForTransitionWithBothShoulders)
{
    Transition transition;
    makeJUnitTransition(transition);
    transition.setForeShoulderLength(0.02);
    transition.setForeShoulderRadius(0.03);
    transition.setAftShoulderLength(0.025);
    transition.setAftShoulderRadius(0.05);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain multiple paths (transition body + both shoulders)
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_TRUE(pathCount >= 3) << "Should contain transition body and both shoulder paths";
}

// Port of ProfileSvgExporterTest.drawClosedProfileForTransitionWithoutShoulders.
TEST(ProfileSvgExporterTest, DrawClosedProfileForTransitionWithoutShoulders)
{
    Transition transition;
    makeJUnitTransition(transition);
    // No shoulders set

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    // Should contain only transition body path
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_EQ(1U, pathCount) << "Should contain only transition body path";
}

// Port of ProfileSvgExporterTest.drawClosedProfileRespectsOriginOffset.
TEST(ProfileSvgExporterTest, DrawClosedProfileRespectsOriginOffset)
{
    BodyTube tube;
    tube.setOuterRadius(0.05);
    tube.setLength(0.2);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    // Draw at offset origin
    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.1, 0.05, options);

    const std::string contents = builder.text();
    // SVG builder adjusts viewBox based on content, but path should be present
    EXPECT_TRUE(svgTextContains(contents, "<path")) << "Should contain path element: " << contents;
    // Path should contain coordinates (viewBox will be adjusted automatically)
    EXPECT_TRUE(svgTextContains(contents, "M") && svgTextContains(contents, "L"))
        << "Should contain path commands: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileUsesCorrectStrokeColor.
TEST(ProfileSvgExporterTest, DrawClosedProfileUsesCorrectStrokeColor)
{
    BodyTube tube;
    tube.setOuterRadius(0.05);
    tube.setLength(0.2);

    SvgBuilder             builder;
    const SvgExportOptions options{kRed, 0.2};

    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "stroke=\"rgb(255,0,0)\"") ||
                svgTextContains(contents, "stroke=\"#ff0000\""))
        << "Should contain red stroke color: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileUsesCorrectStrokeWidth.
TEST(ProfileSvgExporterTest, DrawClosedProfileUsesCorrectStrokeWidth)
{
    BodyTube tube;
    tube.setOuterRadius(0.05);
    tube.setLength(0.2);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.5};

    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();
    EXPECT_TRUE(svgTextContains(contents, "stroke-width=\"0.500\""))
        << "Should contain correct stroke width: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileForBodyTubeHasCorrectDimensionsInMm.
TEST(ProfileSvgExporterTest, DrawClosedProfileForBodyTubeHasCorrectDimensionsInMm)
{
    // Test with specific dimensions: 50mm radius, 200mm length
    BodyTube tube;
    tube.setOuterRadius(0.05);  // 50mm
    tube.setLength(0.2);        // 200mm

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Verify the path contains expected dimensions in millimeters
    // Width should be 200mm (length)
    // Height should span 100mm (radius * 2 = 50mm * 2)
    verifyProfilePathDimensions(contents, 0.2 * 1000, 0.05 * 2 * 1000, 0.1);

    // Also verify specific coordinates are present
    // Should contain coordinates for 200mm length and +-50mm radius
    EXPECT_TRUE(svgTextContains(contents, "200.000") || svgTextContains(contents, "200.0"))
        << "Should contain 200mm length coordinate: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "50.000") || svgTextContains(contents, "50.0"))
        << "Should contain 50mm radius coordinate: " << contents;
}

// Port of
// ProfileSvgExporterTest.drawClosedProfileForTransitionWithShouldersHasCorrectDimensionsInMm.
TEST(ProfileSvgExporterTest, DrawClosedProfileForTransitionWithShouldersHasCorrectDimensionsInMm)
{
    // Test transition: 150mm length, fore shoulder 20mm, aft shoulder 25mm
    Transition transition;
    transition.setLength(0.15);      // 150mm
    transition.setForeRadius(0.03);  // 30mm
    transition.setAftRadius(0.05);   // 50mm
    transition.setShapeType(TransitionShape::CONICAL);
    transition.setForeShoulderLength(0.02);  // 20mm
    transition.setForeShoulderRadius(0.03);  // 30mm
    transition.setAftShoulderLength(0.025);  // 25mm
    transition.setAftShoulderRadius(0.05);   // 50mm

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Should have 3 paths: transition body + 2 shoulders
    const std::size_t pathCount = javaSplitLength(contents, "<path") - 1;
    EXPECT_TRUE(pathCount >= 3) << "Should contain transition body and both shoulders: "
                                << contents;

    // Verify fore shoulder dimensions: 20mm length, 60mm height (30mm radius * 2)
    verifyProfileShoulderDimensions(contents, -0.02 * 1000, 0.0, 0.02 * 1000, 0.03 * 2 * 1000,
                                    "fore");

    // Verify aft shoulder dimensions: 25mm length, 100mm height (50mm radius * 2)
    verifyProfileShoulderDimensions(contents, 0.15 * 1000, 0.0, 0.025 * 1000, 0.05 * 2 * 1000,
                                    "aft");
}

// Port of ProfileSvgExporterTest.drawClosedProfileForNoseConeHasCorrectDimensionsInMm.
TEST(ProfileSvgExporterTest, DrawClosedProfileForNoseConeHasCorrectDimensionsInMm)
{
    // Test nose cone: 100mm length, 50mm base radius
    NoseCone noseCone;
    makeJUnitNoseCone(noseCone);

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(noseCone, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Verify length is 100mm, height spans 100mm (50mm radius * 2)
    verifyProfilePathDimensions(contents, 0.1 * 1000, 0.05 * 2 * 1000, 0.1);

    // Verify specific coordinates
    EXPECT_TRUE(svgTextContains(contents, "100.000") || svgTextContains(contents, "100.0"))
        << "Should contain 100mm length coordinate: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "50.000") || svgTextContains(contents, "50.0"))
        << "Should contain 50mm radius coordinate: " << contents;
}

// Port of ProfileSvgExporterTest.drawClosedProfileForSmallComponentHasCorrectDimensionsInMm.
TEST(ProfileSvgExporterTest, DrawClosedProfileForSmallComponentHasCorrectDimensionsInMm)
{
    // Test with very small dimensions to verify precision
    // 10mm radius, 20mm length
    BodyTube tube;
    tube.setOuterRadius(0.01);  // 10mm
    tube.setLength(0.02);       // 20mm

    SvgBuilder             builder;
    const SvgExportOptions options{kBlack, 0.1};

    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.0, 0.0, options);

    const std::string contents = builder.text();

    // Verify dimensions: 20mm width, 20mm height (10mm radius * 2)
    verifyProfilePathDimensions(contents, 0.02 * 1000, 0.01 * 2 * 1000, 0.01);

    // Verify specific coordinates with high precision
    EXPECT_TRUE(svgTextContains(contents, "20.000") || svgTextContains(contents, "20.0"))
        << "Should contain 20mm coordinate: " << contents;
    EXPECT_TRUE(svgTextContains(contents, "10.000") || svgTextContains(contents, "10.0"))
        << "Should contain 10mm coordinate: " << contents;
}

// ========================================================================== ProfileSvgExporter

// The probe's case body-tube-profile: a constant radius is a rectangle of five points from the
// origin, top edge first, closed with "Z".
TEST(ProfileSvgExporter, AConstantRadiusIsARectangle)
{
    const BodyTube tube{0.2, 0.05};
    SvgBuilder     builder;
    ProfileSvgExporter::drawClosedProfile(tube, builder, 0.01, 0.06, probeProfileOptions());
    EXPECT_EQ(builder.text(), R"svg(<?xml version="1.0" encoding="UTF-8" standalone="no"?>
<svg xmlns="http://www.w3.org/2000/svg" height="100.100mm" version="1.1" viewBox="9.950 9.950 200.100 100.100" width="200.100mm">
    <path d="M10.000,110.000 L210.000,110.000 L210.000,10.000 L10.000,10.000 L10.000,110.000 Z" fill="none" stroke="rgb(0,0,0)" stroke-linecap="square" stroke-width="0.100"/>
</svg>
)svg");
}

// The probe's case transition-shoulders: a 20 mm conical transition is sampled in 100 segments
// (the minimum), top edge forward then bottom edge back and the first point again (203 points);
// the fore shoulder is drawn left of the origin, the aft one right of the profile. The sheet is
// OpenRocket's byte for byte (3567 bytes, pinned by its SHA-256); its bounds include both
// shoulders.
TEST(ProfileSvgExporter, SamplesATransitionAndDrawsItsShoulders)
{
    Transition transition;
    transition.setLength(0.02);
    transition.setForeRadius(0.01);
    transition.setAftRadius(0.015);
    transition.setShapeType(TransitionShape::CONICAL);
    transition.setForeShoulderLength(0.01);
    transition.setForeShoulderRadius(0.009);
    transition.setAftShoulderLength(0.012);
    transition.setAftShoulderRadius(0.014);

    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(transition);
    EXPECT_EQ(bounds.getWidth(), 0.042);
    EXPECT_EQ(bounds.getHeight(), 0.03);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.015);
    EXPECT_EQ(bounds.getMinX(), -0.01);

    SvgBuilder builder;
    ProfileSvgExporter::drawClosedProfile(transition, builder, 0.03, 0.02, probeProfileOptions());
    ASSERT_EQ(builder.elements().size(), 3U);
    const std::string profile = profileAttribute(builder, 0, "d");
    EXPECT_EQ(QtRocket::Test::svgPathPoints(profile).size(), 203U);
    EXPECT_TRUE(profile.starts_with("M30.000,30.000 L30.200,30.050 L30.400,30.100 ")) << profile;
    EXPECT_TRUE(profile.ends_with(" L30.200,9.950 L30.000,10.000 L30.000,30.000 Z")) << profile;
    EXPECT_EQ(profileAttribute(builder, 1, "d"),
              "M20.000,29.000 L30.000,29.000 L30.000,11.000 L20.000,11.000 L20.000,29.000 Z");
    EXPECT_EQ(profileAttribute(builder, 2, "d"),
              "M50.000,34.000 L62.000,34.000 L62.000,6.000 L50.000,6.000 L50.000,34.000 Z");

    const std::string text = builder.text();
    EXPECT_EQ(text.size(), 3567U);
    EXPECT_EQ(profileSheetDigest(text),
              "0ad437a79849c2c434b997055e720ebc3a8ba77cb97f0626d2f56fbaca930cc8");
}

// The probe's case tail-cone: a flipped nose cone's shoulder is its fore shoulder, drawn left of
// the origin; the cone runs from its base at the front to its tip at the back (3471 bytes).
TEST(ProfileSvgExporter, DrawsATailConesShoulderAtItsFront)
{
    NoseCone tail{TransitionShape::CONICAL, 0.03, 0.02};
    tail.setFlipped(true);
    tail.setShoulderLength(0.01);
    tail.setShoulderRadius(0.019);

    const ProfileSvgExporter::Bounds bounds = ProfileSvgExporter::calculateBounds(tail);
    EXPECT_EQ(bounds.getWidth(), 0.04);
    EXPECT_EQ(bounds.getHeight(), 0.04);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.02);

    SvgBuilder builder;
    ProfileSvgExporter::drawClosedProfile(tail, builder, 0.02, 0.025, probeProfileOptions());
    ASSERT_EQ(builder.elements().size(), 2U);
    const std::string profile = profileAttribute(builder, 0, "d");
    EXPECT_TRUE(profile.ends_with(" L20.300,5.200 L20.000,5.000 L20.000,45.000 Z")) << profile;
    EXPECT_EQ(profileAttribute(builder, 1, "d"),
              "M10.000,44.000 L20.000,44.000 L20.000,6.000 L10.000,6.000 L10.000,44.000 Z");

    const std::string text = builder.text();
    EXPECT_EQ(text.size(), 3471U);
    EXPECT_EQ(profileSheetDigest(text),
              "4fa4804e16cb7f1ec7fd5c8dfcd91508a945260d17b324e662c555b00e2a8ca6");
}

// The probe's SEGMENTS lines: one segment per started 0.5 mm of length (Java's (int) of
// Math.ceil), at least 100 and at most 500, so 2 * segments + 3 points.
TEST(ProfileSvgExporter, SamplesOneSegmentPerHalfMillimetreBetween100And500)
{
    EXPECT_EQ(conicalProfilePointCount(0.02), 203U);
    EXPECT_EQ(conicalProfilePointCount(0.0499), 203U);
    EXPECT_EQ(conicalProfilePointCount(0.05), 203U);
    EXPECT_EQ(conicalProfilePointCount(0.0501), 205U);
    EXPECT_EQ(conicalProfilePointCount(0.1), 403U);
    EXPECT_EQ(conicalProfilePointCount(0.25), 1003U);
    EXPECT_EQ(conicalProfilePointCount(0.2501), 1003U);
    EXPECT_EQ(conicalProfilePointCount(1.0), 1003U);
}

// Bounds compare as Java's ifs: new bounds are empty (width, height, |y| and QtRocket's minimum x
// all 0), a NaN widens nothing, and the bounding box's corners are taken as they are.
TEST(ProfileSvgExporter, BoundsStartEmptyAndIgnoreNaN)
{
    ProfileSvgExporter::Bounds bounds;
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getHeight(), 0.0);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.0);
    EXPECT_EQ(bounds.getMinX(), 0.0);

    bounds.include(std::numeric_limits<double>::quiet_NaN(), 0.002);
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.002);
    bounds.include(-0.003, -0.004);
    EXPECT_EQ(bounds.getWidth(), 0.0);
    EXPECT_EQ(bounds.getMinX(), -0.003);
    EXPECT_DOUBLE_EQ(bounds.getHeight(), 0.006);
    EXPECT_EQ(bounds.getMaxAbsY(), 0.004);
    bounds.include(0.005, 0);
    EXPECT_DOUBLE_EQ(bounds.getWidth(), 0.008);

    const ProfileSvgExporter::Bounds box{QtRocket::BoundingBox{
        QtRocket::Coordinate{-0.001, -0.002, -0.003}, QtRocket::Coordinate{0.004, 0.005, 0.006}}};
    EXPECT_DOUBLE_EQ(box.getWidth(), 0.005);
    EXPECT_DOUBLE_EQ(box.getHeight(), 0.007);
    EXPECT_EQ(box.getMaxAbsY(), 0.005);
    EXPECT_EQ(box.getMinX(), -0.001);
}
