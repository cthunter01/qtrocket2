#include "QtRocket/file/svg/SvgExportOptions.h"

#include <format>
#include <limits>
#include <string>

#include <gtest/gtest.h>

#include "QtRocket/util/Color.h"
#include "QtRocket/util/Strings.h"

// SvgExportOptions: OpenRocket's SVGExportOptions. Java has no JUnit test of the class. The values
// expected are what OpenRocket's getters give after each constructor and each with*() (the lines
// "OPTIONS ..." of the probe svg-builder of tools/openrocket-probes), written the same way: a
// colour as "r,g,b,a", a double as Double.toString().

namespace
{

using QtRocket::Color;
using QtRocket::SvgExportOptions;

// java.awt.Color's constants.
constexpr Color kBlack{0, 0, 0};
constexpr Color kRed{255, 0, 0};
constexpr Color kGreen{0, 255, 0};
constexpr Color kBlue{0, 0, 255};
constexpr Color kGray{128, 128, 128};

[[nodiscard]] std::string colorText(const Color& color)
{
    return std::format("{},{},{},{}", color.red(), color.green(), color.blue(), color.alpha());
}

/// The probe's line of @p options: "stroke <colour> width <mm> crosshair <on> <colour> size <mm>
/// labels <on> <colour> spacing <m>".
[[nodiscard]] std::string optionsText(const SvgExportOptions& options)
{
    using QtRocket::Strings::javaDoubleToString;
    return std::format(
        "stroke {} width {} crosshair {} {} size {} labels {} {} spacing {}",
        colorText(options.getStrokeColor()), javaDoubleToString(options.getStrokeWidthMm()),
        options.isDrawCrosshair(), colorText(options.getCrosshairColor()),
        javaDoubleToString(options.getCrosshairSizeMm()), options.isShowLabels(),
        colorText(options.getLabelColor()), javaDoubleToString(options.getPartSpacingM()));
}

/// The probe's base of the with*() lines: (red, 0.2, true, gray, 3.5, false, blue, 0.02).
[[nodiscard]] SvgExportOptions probeBaseOptions()
{
    return {kRed, 0.2, true, kGray, 3.5, false, kBlue, 0.02};
}

// The constructors: the shorter ones default the crosshair to on, its colour and the labels' to the
// stroke colour, the crosshair size to 2 mm, the labels to on and the spacing to 0.01 m.
TEST(SvgExportOptions, ConstructorsDefaultAsJavas)
{
    EXPECT_EQ(optionsText(SvgExportOptions(kBlack, 0.1)),
              "stroke 0,0,0,255 width 0.1 crosshair true 0,0,0,255 size 2.0 labels true 0,0,0,255 "
              "spacing 0.01");
    EXPECT_EQ(optionsText(SvgExportOptions(kRed, 0.2, false)),
              "stroke 255,0,0,255 width 0.2 crosshair false 255,0,0,255 size 2.0 labels true "
              "255,0,0,255 spacing 0.01");
    EXPECT_EQ(optionsText(SvgExportOptions(kRed, 0.2, true, kGray)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 2.0 labels true "
              "255,0,0,255 spacing 0.01");
    EXPECT_EQ(optionsText(SvgExportOptions(kRed, 0.2, true, kGray, 3.5, false)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "255,0,0,255 spacing 0.01");
    EXPECT_EQ(optionsText(SvgExportOptions(kRed, 0.2, true, kGray, 3.5, false, kBlue)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.01");
    EXPECT_EQ(optionsText(probeBaseOptions()),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.02");
}

// Each with*() replaces its one value and keeps the others.
TEST(SvgExportOptions, EachWithReplacesOneValue)
{
    const SvgExportOptions base = probeBaseOptions();
    EXPECT_EQ(optionsText(base.withStrokeColor(kGreen)),
              "stroke 0,255,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withStrokeWidth(0.5)),
              "stroke 255,0,0,255 width 0.5 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withDrawCrosshair(false)),
              "stroke 255,0,0,255 width 0.2 crosshair false 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withCrosshairColor(kGreen)),
              "stroke 255,0,0,255 width 0.2 crosshair true 0,255,0,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withCrosshairSize(4.0)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 4.0 labels false "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withShowLabels(true)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels true "
              "0,0,255,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withLabelColor(kGreen)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,255,0,255 spacing 0.02");
    EXPECT_EQ(optionsText(base.withPartSpacing(0.0)),
              "stroke 255,0,0,255 width 0.2 crosshair true 128,128,128,255 size 3.5 labels false "
              "0,0,255,255 spacing 0.0");
    // A changed stroke colour leaves the crosshair's and the labels' colour as they were.
    EXPECT_EQ(
        optionsText(SvgExportOptions(kBlack, 0.1).withStrokeColor(kGreen)),
        "stroke 0,255,0,255 width 0.1 crosshair true 0,0,0,255 size 2.0 labels true 0,0,0,255 "
        "spacing 0.01");
}

// QtRocket's own: a with*() leaves the options it was called on as they were, the values are taken
// without a range check (as Java's), a colour keeps its alpha, and options compare equal when every
// value does.
TEST(SvgExportOptions, IsAComparableValue)
{
    const SvgExportOptions base    = probeBaseOptions();
    const SvgExportOptions changed = base.withStrokeWidth(-1.0).withPartSpacing(1e9);
    EXPECT_TRUE(base == probeBaseOptions());
    EXPECT_FALSE(changed == base);
    EXPECT_EQ(base.getStrokeWidthMm(), 0.2);
    EXPECT_EQ(changed.getStrokeWidthMm(), -1.0);
    EXPECT_EQ(changed.getPartSpacingM(), 1e9);
    EXPECT_TRUE(changed.withStrokeWidth(0.2).withPartSpacing(0.02) == base);
    EXPECT_EQ(base.withLabelColor(Color(1, 2, 3, 4)).getLabelColor().alpha(), 4);
    EXPECT_FALSE(base.withCrosshairColor(Color(128, 128, 128, 0)) == base);

    const SvgExportOptions notANumber =
        base.withCrosshairSize(std::numeric_limits<double>::quiet_NaN());
    const SvgExportOptions copy = notANumber;
    EXPECT_FALSE(copy == notANumber);
}

}  // namespace
