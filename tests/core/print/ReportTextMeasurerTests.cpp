#include "QtRocket/print/ReportTextMeasurer.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Color.h"
#include "print/ReportLayoutProbeTranscript.h"

// The reports' text widths against iText 5.5.13.3's (the probe report-layout: every text of
// every case as its PDF holds it), and QtRocket's rule for the characters the font lacks.

namespace
{

using QtRocket::Color;
using QtRocket::ReportFontMetrics;
using QtRocket::ReportTextMeasurer;
using QtRocket::ReportTextStyle;
using QtRocket::Test::bundledReportFont;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kReportWidthTolerance;
using QtRocket::Test::ReportProbeCase;
using QtRocket::Test::reportProbeCase;
using QtRocket::Test::reportProbeCaseNames;
using QtRocket::Test::ReportProbePage;
using QtRocket::Test::ReportProbeText;

/// "A", the Chinese character U+4E2D, "B".
constexpr std::string_view kWithChinese =
    "A\xE4\xB8\xAD"
    "B";

/// How many texts of @p probed the measurer measures as the probe read them back; a failure for
/// each that it does not.
[[nodiscard]] std::size_t countMeasuredAsProbed(const ReportProbeCase& probed)
{
    std::size_t count = 0;
    for (const ReportProbePage& page : probed.pages)
    {
        for (const ReportProbeText& text : page.texts)
        {
            const ReportTextStyle style{
                .size = text.size, .bold = text.bold, .color = Color::black()};
            const auto width =
                static_cast<double>(bundledReportMeasurer().textWidth(text.text, style));
            if (std::abs(width - text.width) <= kReportWidthTolerance)
            {
                ++count;
            }
            else
            {
                ADD_FAILURE() << probed.name << ": \"" << text.text << "\" at " << text.size
                              << " points is " << width << " wide, in iText's PDF " << text.width;
            }
        }
    }
    return count;
}

TEST(ReportTextStyle, TheStylesArePrintUtilitiesFonts)
{
    // PrintUtilities.java:34-42: NORMAL, SMALL, BOLD and BIG_BOLD, all black.
    EXPECT_EQ(ReportTextStyle::normalStyle(),
              (ReportTextStyle{.size = 9.0F, .bold = false, .color = Color::black()}));
    EXPECT_EQ(ReportTextStyle::smallStyle(),
              (ReportTextStyle{.size = 6.0F, .bold = false, .color = Color::black()}));
    EXPECT_EQ(ReportTextStyle::boldStyle(),
              (ReportTextStyle{.size = 9.0F, .bold = true, .color = Color::black()}));
    EXPECT_EQ(ReportTextStyle::bigBoldStyle(),
              (ReportTextStyle{.size = 12.0F, .bold = true, .color = Color::black()}));
    EXPECT_EQ(ReportTextStyle{}, ReportTextStyle::normalStyle());
    EXPECT_NE(ReportTextStyle::normalStyle(), ReportTextStyle::boldStyle());
}

/// Fails where the reports' measurer gives @p text another width than the font's metrics.
void expectMeasuredAsTheFont(std::string_view text)
{
    const ReportTextMeasurer& measurer = bundledReportMeasurer();
    const ReportFontMetrics&  font     = bundledReportFont();
    SCOPED_TRACE(std::string(text));
    EXPECT_EQ(measurer.textWidth(text, ReportTextStyle::normalStyle()), font.textWidth(text, 9.0F));
    EXPECT_EQ(measurer.textWidth(text, ReportTextStyle::smallStyle()), font.textWidth(text, 6.0F));
    EXPECT_EQ(measurer.textWidth(text, ReportTextStyle::bigBoldStyle()),
              font.textWidth(text, 12.0F));
}

TEST(ReportTextMeasurer, MeasuresAsTheFontsMetrics)
{
    const ReportTextMeasurer& measurer = bundledReportMeasurer();
    expectMeasuredAsTheFont("Altitude");
    expectMeasuredAsTheFont("Rocket Design");
    expectMeasuredAsTheFont("");
    expectMeasuredAsTheFont(" ");
    expectMeasuredAsTheFont("\xC3\x97");
    expectMeasuredAsTheFont("1.5 m/s\xC2\xB2");
    // The probe's "style" lines: new Chunk("Rocket Design", font).getWidthPoint().
    EXPECT_EQ(measurer.textWidth("Rocket Design", ReportTextStyle::normalStyle()), 66.024F);
    EXPECT_EQ(measurer.textWidth("Rocket Design", ReportTextStyle::smallStyle()), 44.016003F);
    EXPECT_EQ(measurer.textWidth("Rocket Design", ReportTextStyle::boldStyle()), 66.024F);
    EXPECT_EQ(measurer.textWidth("Rocket Design", ReportTextStyle::bigBoldStyle()), 88.032005F);
}

TEST(ReportTextMeasurer, BoldChangesNoWidth)
{
    // The font has no bold face: iText strokes the outline, and the widths stay.
    const ReportTextMeasurer& measurer = bundledReportMeasurer();
    EXPECT_EQ(measurer.textWidth("Stage 1 Mass", ReportTextStyle::boldStyle()),
              measurer.textWidth("Stage 1 Mass", ReportTextStyle::normalStyle()));
    const ReportTextStyle red{.size = 9.0F, .bold = false, .color = Color(255, 0, 0)};
    EXPECT_EQ(measurer.textWidth("Stage 1 Mass", red),
              measurer.textWidth("Stage 1 Mass", ReportTextStyle::normalStyle()));
}

TEST(ReportTextMeasurer, MeasuresEveryTextOfTheProbeAsITextsPdfHoldsIt)
{
    std::size_t texts = 0;
    for (const std::string& name : reportProbeCaseNames())
    {
        texts += countMeasuredAsProbed(reportProbeCase(name));
    }
    // Every text of every case.
    EXPECT_GT(texts, 2500U);
}

TEST(ReportTextMeasurer, ACharacterTheFontLacksKeepsItsPlace)
{
    // OpenRocket bug (to be numbered): Characters DejaVu Serif lacks vanish from the reports.
    // iText measures the Chinese character as nothing (the probe: "A\u4E2DB" is 1456 units,
    // "AB"), and leaves it out of the PDF; QtRocket measures the box the font shows instead.
    const ReportTextMeasurer& measurer = bundledReportMeasurer();
    const ReportFontMetrics&  font     = bundledReportFont();
    ASSERT_FALSE(font.hasGlyph(U'\u4E2D'));
    EXPECT_EQ(font.textWidthUnits(kWithChinese), 1456);
    const float latin = measurer.textWidth("AB", ReportTextStyle::normalStyle());
    const float mixed = measurer.textWidth(kWithChinese, ReportTextStyle::normalStyle());
    EXPECT_GT(mixed, latin);
    EXPECT_EQ(mixed, static_cast<float>(1456 + font.missingGlyphWidth()) * 0.001F * 9.0F);
    EXPECT_EQ(measurer.textWidth("\xE4\xB8\xAD", ReportTextStyle::bigBoldStyle()),
              static_cast<float>(font.missingGlyphWidth()) * 0.001F * 12.0F);
    // Beyond the Basic Multilingual Plane, and a byte that is no UTF-8 (read as U+FFFD, which
    // the font has).
    EXPECT_EQ(measurer.textWidth("\xF0\x9F\x98\x80", ReportTextStyle::normalStyle()),
              static_cast<float>(font.missingGlyphWidth()) * 0.001F * 9.0F);
    EXPECT_EQ(measurer.textWidth("\xFF", ReportTextStyle::normalStyle()),
              static_cast<float>(font.glyphWidth(U'\uFFFD')) * 0.001F * 9.0F);
}

TEST(ReportTextMeasurer, AControlCharacterAddsNoWidth)
{
    // The font has no glyph for a tab or a line end either, and none is printed: no width, as
    // in iText (the probe: "\u0009" is 0 units).
    const ReportTextMeasurer& measurer = bundledReportMeasurer();
    const float plain = measurer.textWidth("tab[] end", ReportTextStyle::normalStyle());
    EXPECT_EQ(measurer.textWidth("tab[\t] end", ReportTextStyle::normalStyle()), plain);
    EXPECT_EQ(measurer.textWidth("\t", ReportTextStyle::normalStyle()), 0.0F);
    EXPECT_EQ(measurer.textWidth("\n\r\x1F", ReportTextStyle::normalStyle()), 0.0F);
    // The characters without a width that the font does have stay without one.
    EXPECT_EQ(measurer.textWidth("\xE2\x80\x8B", ReportTextStyle::normalStyle()), 0.0F);
}

TEST(ReportTextMeasurer, KeepsACopyOfTheMetrics)
{
    std::unique_ptr<ReportTextMeasurer> measurer;
    {
        ReportFontMetrics copy = bundledReportFont();
        measurer               = ReportTextMeasurer::forFont(std::move(copy));
    }
    EXPECT_EQ(measurer->textWidth("Altitude", ReportTextStyle::normalStyle()), 36.333F);
}

}  // namespace
