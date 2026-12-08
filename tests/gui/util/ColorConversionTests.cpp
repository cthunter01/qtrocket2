#include "QtRocket/gui/util/ColorConversion.h"

#include <optional>

#include <QColor>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"

// The last three tests port ColorConversionTest
// (swing/src/test/java/info/openrocket/swing/gui/util/ ColorConversionTest.java), all three of its
// methods, which test compositeColor(); the others test the other conversions.

namespace QtRocket::Gui
{

namespace
{

using ColorConversionTest = Test::GuiTest;

TEST_F(ColorConversionTest, ConvertsTheCoresColourToQColorAndBack)
{
    const Color  color(200, 10, 30, 128);
    const QColor qt = ColorConversion::toQColor(color);
    EXPECT_EQ(qt, QColor(200, 10, 30, 128));
    EXPECT_EQ(ColorConversion::fromQColor(qt), color);
    EXPECT_EQ(ColorConversion::fromQColor(QColor::fromHsv(0, 255, 255)), Color(255, 0, 0));
}

TEST_F(ColorConversionTest, AnUnsetColourStaysUnset)
{
    EXPECT_EQ(ColorConversion::toQColor(std::optional<Color>()), std::nullopt);
    EXPECT_EQ(ColorConversion::toQColor(std::optional<Color>(Color::darkRed())),
              std::optional<QColor>(QColor(200, 0, 0)));
}

TEST_F(ColorConversionTest, AChannelOutOfRangeIsABug)
{
    // java.awt.Color throws an IllegalArgumentException for it.
    EXPECT_THROW(static_cast<void>(ColorConversion::toQColor(Color(256, 0, 0))), BugError);
    EXPECT_THROW(static_cast<void>(ColorConversion::toQColor(Color(0, 0, 0, -1))), BugError);
    EXPECT_THROW(static_cast<void>(ColorConversion::fromQColor(QColor())), BugError);
}

TEST_F(ColorConversionTest, FormatsAnHtmlColourInLowerCase)
{
    EXPECT_EQ(
        ColorConversion::formatHtmlColor(QColor(0xAB, 0x00, 0x7F, 10), QStringLiteral("Warning")),
        QStringLiteral("<font color=\"#ab007f\">Warning</font>"));
}

TEST_F(ColorConversionTest, WritesTheShortHexColourWhenEveryChannelRepeatsItsDigit)
{
    EXPECT_EQ(ColorConversion::toHexColor(Color(0xAA, 0xBB, 0xCC)), QStringLiteral("#ABC"));
    EXPECT_EQ(ColorConversion::toHexColor(Color(0, 0, 0)), QStringLiteral("#000"));
    EXPECT_EQ(ColorConversion::toHexColor(Color(0xAA, 0xBB, 0xCD)), QStringLiteral("#AABBCD"));
    EXPECT_EQ(ColorConversion::toHexColor(Color(1, 2, 3, 4)), QStringLiteral("#010203"));
}

TEST_F(ColorConversionTest, ReadsAHexColour)
{
    EXPECT_EQ(ColorConversion::fromHexColor(u"#abc"), Color(0xAA, 0xBB, 0xCC));
    EXPECT_EQ(ColorConversion::fromHexColor(u"ABC"), Color(0xAA, 0xBB, 0xCC));
    EXPECT_EQ(ColorConversion::fromHexColor(u"#0a1B2c"), Color(0x0A, 0x1B, 0x2C));
    EXPECT_EQ(ColorConversion::fromHexColor(u"# 123456 "), Color(0x12, 0x34, 0x56));
    // Java: null for a blank text, an IllegalArgumentException for the others.
    EXPECT_EQ(ColorConversion::fromHexColor(u""), std::nullopt);
    EXPECT_EQ(ColorConversion::fromHexColor(u"   "), std::nullopt);
    EXPECT_EQ(ColorConversion::fromHexColor(u"#12345"), std::nullopt);
    EXPECT_EQ(ColorConversion::fromHexColor(u"#ggg"), std::nullopt);
    // Java removes the '#' before it trims.
    EXPECT_EQ(ColorConversion::fromHexColor(u" #abc"), std::nullopt);
}

TEST_F(ColorConversionTest, BrightensAColourUpToWhite)
{
    EXPECT_EQ(ColorConversion::brightenColor(QColor(210, 31, 0, 100), 50), QColor(255, 81, 50));
}

// linearColor() (RocketFigure3d.applyBackgroundColor()): each channel / 255f, then sRGB to linear
// (ColorUtils.srgbToLinear(): the linear segment exactly, the curve through pow), the alpha / 255f
// as it is.
TEST_F(ColorConversionTest, TheThreeDViewDrawsAColourInLinearLight)
{
    const Vector4f black = ColorConversion::linearColor(QColor(0, 0, 0));
    EXPECT_EQ(black.x, 0.0F);
    EXPECT_EQ(black.y, 0.0F);
    EXPECT_EQ(black.z, 0.0F);
    EXPECT_EQ(black.w, 1.0F);
    const Vector4f mixed = ColorConversion::linearColor(QColor(10, 255, 128, 51));
    // 10 / 255f is below 0.04045f: the linear segment.
    EXPECT_EQ(mixed.x, (10.0F / 255.0F) / 12.92F);
    // (1 + 0.055f) / 1.055f is 1 in float, and 1 to any power is 1.
    EXPECT_EQ(mixed.y, 1.0F);
    EXPECT_NEAR(mixed.z, 0.2158605307340622, 1e-6);
    EXPECT_EQ(mixed.w, 51.0F / 255.0F);
}

TEST_F(ColorConversionTest, CompositeColorReturnsOpaqueForegroundUnchanged)
{
    // Port of ColorConversionTest.compositeColorReturnsOpaqueForegroundUnchanged.
    const QColor foreground(12, 34, 56);

    EXPECT_EQ(ColorConversion::compositeColor(foreground, QColor(Qt::white)), foreground);
}

TEST_F(ColorConversionTest, CompositeColorReturnsBackgroundForTransparentForeground)
{
    // Port of ColorConversionTest.compositeColorReturnsBackgroundForTransparentForeground.
    const QColor background(12, 34, 56);

    EXPECT_EQ(ColorConversion::compositeColor(QColor(200, 150, 100, 0), background), background);
}

TEST_F(ColorConversionTest, CompositeColorBlendsTranslucentForegroundIntoOpaqueBackground)
{
    // Port of ColorConversionTest.compositeColorBlendsTranslucentForegroundIntoOpaqueBackground.
    const QColor foreground(80, 45, 10, 60);
    const QColor background(73, 76, 79);

    EXPECT_EQ(ColorConversion::compositeColor(foreground, background), QColor(75, 69, 63));
}

TEST_F(ColorConversionTest, TheCompositeIsOpaqueAndIgnoresTheBackgroundsAlpha)
{
    // Java's new Color(r, g, b) is opaque; the background's alpha is not read.
    const QColor composite =
        ColorConversion::compositeColor(QColor(80, 45, 10, 60), QColor(73, 76, 79, 10));
    EXPECT_EQ(composite, QColor(75, 69, 63));
    EXPECT_EQ(composite.alpha(), 255);
    // Any colour model: the RGB values count.
    EXPECT_EQ(ColorConversion::compositeColor(QColor::fromHsv(0, 255, 255), QColor(Qt::black)),
              QColor(255, 0, 0));
}

}  // namespace

}  // namespace QtRocket::Gui
