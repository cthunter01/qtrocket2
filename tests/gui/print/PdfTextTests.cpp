// The texts of the printed pages (print/PdfText) on a recording device: where they start, at which
// size, turned how, in which font, and what is left of a character the font lacks. OpenRocket has
// no counterpart to test (iText and its PdfGraphics2D draw its texts).

#include "QtRocket/gui/print/PdfText.h"

#include <cstddef>
#include <limits>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"
#include "print/PaintedItems.h"

namespace QtRocket::Gui
{

namespace
{

using PdfTextTest = Gui::Test::GuiTest;
using Face        = PdfFonts::Face;
using Gui::Test::kPaintedTolerance;
using Gui::Test::PaintedText;
using Gui::Test::RecordedPaint;
using Gui::Test::RecordingPaintDevice;

constexpr QSizeF kPage(612, 792);

/// The fonts, or null after a failure.
[[nodiscard]] const PdfFonts* pdfFonts()
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return nullptr;
    }
    return &*fonts;
}

/// A text to draw: at the place, turned, in the style.
struct Drawing
{
    QPointF        start{72, 100};
    double         rotation{0.0};
    QString        text;
    PdfText::Style style{};
};

/// The records of @p drawing on a page, each text in one.
[[nodiscard]] std::vector<RecordedPaint> drawn(const Drawing& drawing)
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    return Gui::Test::paintedOn(kPage, [&](QPainter& painter) {
        PdfText(*fonts).draw(painter, drawing.start, drawing.rotation, drawing.text, drawing.style);
    });
}

/// The records of @p drawing as Qt hands them to the device: a text in runs of one script each.
[[nodiscard]] std::vector<RecordedPaint> drawnInRuns(const Drawing& drawing)
{
    const PdfFonts* const fonts = pdfFonts();
    if (fonts == nullptr)
    {
        return {};
    }
    RecordingPaintDevice device(kPage.toSize());
    QPainter             painter(&device);
    PdfText(*fonts).draw(painter, drawing.start, drawing.rotation, drawing.text, drawing.style);
    painter.end();
    return device.records();
}

/// The text of @p drawing on the page, or an empty one after a failure.
[[nodiscard]] PaintedText drawnText(const Drawing& drawing)
{
    const std::optional<PaintedText> text = Gui::Test::paintedTextOf(drawn(drawing));
    if (!text.has_value())
    {
        ADD_FAILURE() << "nothing drawn of " << drawing.text.toStdString();
    }
    return text.value_or(PaintedText{});
}

/// Expects @p text to start at (@p x, @p y), of @p size points and turned by @p rotation.
void expectPlace(const PaintedText& text, QPointF start, double size, double rotation)
{
    EXPECT_NEAR(text.start.x(), start.x(), kPaintedTolerance);
    EXPECT_NEAR(text.start.y(), start.y(), kPaintedTolerance);
    EXPECT_NEAR(text.size, size, kPaintedTolerance);
    EXPECT_NEAR(text.rotation, rotation, kPaintedTolerance);
}

/// The texts of @p records that are not in the em font of @p face, a font that is not bold.
[[nodiscard]] std::vector<std::string> textsInAnotherFont(const std::vector<RecordedPaint>& records,
                                                          Face                              face)
{
    std::vector<std::string> texts;
    const PdfFonts* const    fonts = pdfFonts();
    for (const RecordedPaint& record : records)
    {
        const QFont& font = record.font;
        if (record.kind == RecordedPaint::Kind::TEXT &&
            (fonts == nullptr || font != fonts->font(face) || font.weight() != QFont::Normal ||
             font.bold()))
        {
            texts.push_back(record.text.toStdString());
        }
    }
    return texts;
}

/// Expects every text of @p records to be in the em font of @p face, which is not bold.
void expectTheEmFont(const std::vector<RecordedPaint>& records, Face face)
{
    EXPECT_FALSE(records.empty());
    EXPECT_EQ(textsInAnotherFont(records, face), std::vector<std::string>{});
}

TEST_F(PdfTextTest, ATextStartsAtItsBaselineAtItsSize)
{
    const PaintedText serif =
        drawnText({.text = QStringLiteral("Altitude"), .style = {.face = Face::SERIF, .size = 9}});
    EXPECT_EQ(serif.string, QStringLiteral("Altitude"));
    EXPECT_EQ(serif.face, Face::SERIF);
    EXPECT_FALSE(serif.bold);
    expectPlace(serif, QPointF(72, 100), 9, 0);

    const PaintedText sans = drawnText({.start = QPointF(10.5, 20.25),
                                        .text  = QStringLiteral("in  cm"),
                                        .style = {.face = Face::SANS, .size = 12}});
    EXPECT_EQ(sans.string, QStringLiteral("in  cm"));
    EXPECT_EQ(sans.face, Face::SANS);
    expectPlace(sans, QPointF(10.5, 20.25), 12, 0);
}

TEST_F(PdfTextTest, ATextTurnsAboutItsStartClockwise)
{
    constexpr double kPi     = std::numbers::pi;
    const Drawing    quarter = {.rotation = kPi / 2, .text = QStringLiteral("down the page")};
    expectPlace(drawnText(quarter), QPointF(72, 100), 12, kPi / 2);
    // A quarter turn is exact, and +x turns towards +y: down the page.
    const std::vector<RecordedPaint> records = drawn(quarter);
    ASSERT_EQ(records.size(), 1U);
    EXPECT_EQ(records.front().transform, QTransform(0, 0.012, -0.012, 0, 72, 100));

    expectPlace(drawnText({.rotation = -0.0523, .text = QStringLiteral("canted")}),
                QPointF(72, 100), 12, -0.0523);
}

TEST_F(PdfTextTest, ThePaintersOwnTransformComesOnTop)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    RecordingPaintDevice device(QSize(100, 100));
    QPainter             painter(&device);
    // As a PDF's painter: 1200 dots per inch, the unit one point.
    painter.scale(1200.0 / 72, 1200.0 / 72);
    PdfText(*fonts).draw(painter, QPointF(72, 36), 0, QStringLiteral("text"), {.size = 9});
    painter.end();
    ASSERT_EQ(device.records().size(), 1U);
    const std::optional<PaintedText> text = Gui::Test::paintedTextOf(device.records());
    expectPlace(text.value_or(PaintedText{}), QPointF(1200, 600), 9 * 1200.0 / 72, 0);
    // The font is the em font all the same: the scale is in the coordinates.
    expectTheEmFont(device.records(), Face::SANS);
}

TEST_F(PdfTextTest, BoldIsTheTextWithItsOutlinesStrokedOverIt)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    const QColor                     color(10, 20, 30);
    const QString                    title   = QStringLiteral("Bold title");
    const std::vector<RecordedPaint> records = drawn(
        {.text = title, .style = {.face = Face::SERIF, .size = 12, .bold = true, .color = color}});
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(records[0].kind, RecordedPaint::Kind::TEXT);
    EXPECT_EQ(records[0].pen.color(), color);
    expectTheEmFont(records, Face::SERIF);

    const RecordedPaint& outlines = records[1];
    EXPECT_EQ(outlines.kind, RecordedPaint::Kind::PATH);
    EXPECT_EQ(outlines.brush.style(), Qt::NoBrush);
    EXPECT_EQ(outlines.pen.color(), color);
    EXPECT_EQ(outlines.pen.style(), Qt::SolidLine);
    EXPECT_FALSE(outlines.pen.isCosmetic());
    EXPECT_EQ(outlines.pen.capStyle(), Qt::FlatCap);
    EXPECT_EQ(outlines.pen.joinStyle(), Qt::MiterJoin);
    EXPECT_EQ(outlines.pen.miterLimit(), 10.0);
    // The size / 30 in points: iText's 0.4 at 12.
    EXPECT_EQ(outlines.transform, records[0].transform);
    EXPECT_NEAR(outlines.pen.widthF() * outlines.transform.m11(), 12.0 / 30, kPaintedTolerance);
    QPainterPath expected;
    expected.addText(QPointF(0, 0), fonts->font(Face::SERIF), title);
    EXPECT_EQ(outlines.path, expected);

    const PaintedText text = Gui::Test::paintedTextOf(records).value_or(PaintedText{});
    EXPECT_TRUE(text.bold);
    EXPECT_NEAR(text.boldStrokeWidth, 0.4, kPaintedTolerance);
    expectPlace(text, QPointF(72, 100), 12, 0);
}

TEST_F(PdfTextTest, TheOutlinesOfABoldTextLieOnItInARightToLeftScriptToo)
{
    // Hebrew letters first: Qt's outlines of the text alone would run from right to left, the
    // drawn text from left to right.
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    const QString                    hebrew  = QStringLiteral("\u05d0\u05d1\u05d2 12 ");
    const std::vector<RecordedPaint> records = drawn(
        {.text = hebrew + QStringLiteral("abc"), .style = {.face = Face::SANS, .bold = true}});
    ASSERT_FALSE(records.empty());
    ASSERT_EQ(records.back().kind, RecordedPaint::Kind::PATH);
    // "abc" ends the line: the outlines end where its letters do.
    const QFont  font = fonts->font(Face::SANS);
    QPainterPath letters;
    letters.addText(QPointF(QFontMetricsF(font).horizontalAdvance(hebrew), 0), font,
                    QStringLiteral("abc"));
    EXPECT_NEAR(records.back().path.boundingRect().right(), letters.boundingRect().right(), 1.0);
}

TEST_F(PdfTextTest, NoFontOfATextIsBold)
{
    for (const Face face : {Face::SANS, Face::SERIF})
    {
        for (const bool bold : {false, true})
        {
            expectTheEmFont(drawnInRuns({.text  = QStringLiteral("Mass 12 g"),
                                         .style = {.face = face, .bold = bold}}),
                            face);
        }
    }
}

/// Expects @p text to be drawn in @p runs runs, all in the font of @p face, which are one text.
void expectOneFontAndOneText(const QString& text, std::size_t runs, Face face)
{
    const Drawing                    drawing{.text = text, .style = {.face = face}};
    const std::vector<RecordedPaint> parts = drawnInRuns(drawing);
    EXPECT_GE(parts.size(), runs) << text.toStdString();
    expectTheEmFont(parts, face);
    const std::vector<RecordedPaint> joined = drawn(drawing);
    ASSERT_EQ(joined.size(), 1U) << text.toStdString();
    EXPECT_EQ(joined.front().text, text) << text.toStdString();
    expectPlace(drawnText(drawing), drawing.start, 12, 0);
}

TEST_F(PdfTextTest, EveryRunOfATextIsInItsFont)
{
    // OpenRocket bug 239: U+4E2D, which both fonts lack, is in the text and in the text's font
    // (its box), not in another one that has the character. Greek and Latin letters in one text
    // are runs of the same font.
    for (const Face face : {Face::SANS, Face::SERIF})
    {
        expectOneFontAndOneText(QStringLiteral("A\u4e2dB"), 1, face);
        expectOneFontAndOneText(QStringLiteral("1\u03c3 ellipse"), 2, face);
    }
}

TEST_F(PdfTextTest, ControlCharactersAreLeftOut)
{
    EXPECT_EQ(drawnText({.text = QStringLiteral("a\tb\nc\x01")}).string, QStringLiteral("abc"));
    EXPECT_TRUE(drawn({.text = QStringLiteral("\t\n"), .style = {.bold = true}}).empty());
}

TEST_F(PdfTextTest, ASoftHyphenIsAHyphenOfItsWidth)
{
    const QString soft = QStringLiteral("so\u00adft");
    const QString hard = QStringLiteral("so-ft");
    EXPECT_EQ(drawnText({.text = soft}).string, hard);
    EXPECT_EQ(drawnText({.text = soft, .style = {.bold = true}}).string, hard);
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    for (const Face face : {Face::SANS, Face::SERIF})
    {
        const PdfText::Style style{.face = face, .size = 10.0F};
        EXPECT_EQ(PdfText(*fonts).width(soft, style), PdfText(*fonts).width(hard, style));
    }
}

TEST_F(PdfTextTest, NothingIsDrawnWithoutATextASizeOrAPlace)
{
    constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    const QString    text      = QStringLiteral("text");
    EXPECT_TRUE(drawn({.text = QString(), .style = {.bold = true}}).empty());
    for (const float size : {0.0F, -12.0F, std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity()})
    {
        EXPECT_TRUE(drawn({.text = text, .style = {.size = size, .bold = true}}).empty()) << size;
    }
    EXPECT_TRUE(drawn({.start = QPointF(kNaN, 0), .text = text}).empty());
    EXPECT_TRUE(drawn({.start = QPointF(0, kInfinity), .text = text}).empty());
    EXPECT_TRUE(drawn({.rotation = kNaN, .text = text}).empty());
}

TEST_F(PdfTextTest, AColourKeepsItsAlpha)
{
    const QColor                     color(1, 2, 3, 40);
    const std::vector<RecordedPaint> records =
        drawn({.text = QStringLiteral("text"), .style = {.bold = true, .color = color}});
    ASSERT_EQ(records.size(), 2U);
    EXPECT_EQ(records[0].pen.color(), color);
    EXPECT_EQ(records[1].pen.color(), color);
}

TEST_F(PdfTextTest, ThePaintersStateIsRestored)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    RecordingPaintDevice device(QSize(100, 100));
    QPainter             painter(&device);
    const QTransform     transform = QTransform::fromTranslate(5, 7);
    painter.setWorldTransform(transform);
    painter.setPen(QColor(1, 2, 3));
    painter.setBrush(QColor(4, 5, 6));
    painter.setLayoutDirection(Qt::RightToLeft);
    const QFont font = painter.font();
    PdfText(*fonts).draw(painter, QPointF(10, 10), 1.0, QStringLiteral("text"), {.bold = true});
    EXPECT_EQ(painter.worldTransform(), transform);
    EXPECT_EQ(painter.pen().color(), QColor(1, 2, 3));
    EXPECT_EQ(painter.brush().color(), QColor(4, 5, 6));
    EXPECT_EQ(painter.layoutDirection(), Qt::RightToLeft);
    EXPECT_EQ(painter.font(), font);
    painter.end();
}

/// Expects a text of several scripts in @p face to be as wide as PdfFonts says, bold too.
void expectTheFontsWidth(Face face)
{
    const PdfFonts* const fonts = pdfFonts();
    ASSERT_NE(fonts, nullptr);
    const PdfText text(*fonts);
    const QString degrees = QStringLiteral("5.1\u00b0 \u4e2d");
    const float   width   = text.width(degrees, {.face = face, .size = 9});
    EXPECT_GT(width, 0.0F);
    EXPECT_EQ(width, fonts->textWidth(face, "5.1\u00b0 \u4e2d", 9));
    EXPECT_EQ(text.width(degrees, {.face = face, .size = 9, .bold = true}), width);
    EXPECT_EQ(text.width(QString(), {.face = face}), 0.0F);
}

TEST_F(PdfTextTest, AWidthIsTheFontsAndBoldChangesNone)
{
    expectTheFontsWidth(Face::SANS);
    expectTheFontsWidth(Face::SERIF);
}

}  // namespace

}  // namespace QtRocket::Gui
