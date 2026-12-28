// The tests' own reader of painted pages (print/PaintedItems.h): what it joins, and that it tells
// a record that differs from its item.

#include "print/PaintedItems.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QSizeF>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/gui/print/PrintItemPainter.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"

namespace QtRocket::Gui::Test
{

namespace
{

using PaintedItemsTest = GuiTest;

constexpr QSizeF kPage(612, 792);

/// The records of @p paint with a painter of texts.
[[nodiscard]] std::vector<RecordedPaint> paintedTexts(
    const std::function<void(QPainter&, const PdfText&)>& paint)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return {};
    }
    const PdfText text(*fonts);
    return paintedOn(kPage, [&](QPainter& painter) { paint(painter, text); });
}

/// The records of @p items.
[[nodiscard]] std::vector<RecordedPaint> paintedItems(const std::vector<PrintItem>& items)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        ADD_FAILURE() << fonts.error().toString();
        return {};
    }
    return paintedOn(kPage,
                     [&](QPainter& painter) { PrintItemPainter(*fonts).paint(painter, items); });
}

/// The strings of the TEXT records of @p records.
[[nodiscard]] std::vector<std::string> stringsOf(const std::vector<RecordedPaint>& records)
{
    std::vector<std::string> strings;
    for (const RecordedPaint& record : records)
    {
        if (record.kind == RecordedPaint::Kind::TEXT)
        {
            strings.push_back(record.text.toStdString());
        }
    }
    return strings;
}

TEST_F(PaintedItemsTest, TheRunsOfATextAreJoinedAndTheCellsOfARowAreNot)
{
    const QString                    sigma = QStringLiteral("1\u03c3 ellipse");
    const std::vector<RecordedPaint> records =
        paintedTexts([&](QPainter& painter, const PdfText& text) {
            // A table's row: three texts of one baseline, then the last one again.
            text.draw(painter, QPointF(72, 100), 0, QStringLiteral("Altitude"), {.size = 8});
            text.draw(painter, QPointF(172, 100), 0, QStringLiteral("Flight time"), {.size = 8});
            text.draw(painter, QPointF(272, 100), 0, sigma, {.size = 8});
            text.draw(painter, QPointF(272, 100), 0, sigma, {.size = 8});
        });
    EXPECT_EQ(stringsOf(records),
              (std::vector<std::string>{"Altitude", "Flight time", sigma.toStdString(),
                                        sigma.toStdString()}));
}

/// A square of @p side at (10, 10), closed.
[[nodiscard]] FigurePath square(double side)
{
    FigurePath path;
    path.moveTo(10, 10);
    path.lineTo(10 + side, 10);
    path.lineTo(10 + side, 10 + side);
    path.lineTo(10, 10 + side);
    path.closePath();
    return path;
}

/// The difference of a stroke of @p painted from @p expected.
[[nodiscard]] std::string pathDifference(const FigurePath& painted, const FigurePath& expected)
{
    const std::vector<RecordedPaint> records =
        paintedItems({PrintItem::stroke(painted, PrintStroke::thin(), Color::black())});
    return records.size() == 1 ? paintedPathDifference(records.front(), expected) : "not painted";
}

TEST_F(PaintedItemsTest, APathIsComparedAsQtKeepsIt)
{
    EXPECT_EQ(pathDifference(square(30), square(30)), "");
    // Points that go nowhere, a close where the path is already, a subpath of one point, a close
    // followed by a line from the start.
    FigurePath path;
    path.moveTo(0, 0);
    path.lineTo(0, 0);
    path.quadTo(10, 0, 10, 10);
    path.quadTo(10, 10, 10, 10);
    path.lineTo(0, 0);
    path.closePath();
    path.lineTo(5, 5);
    path.moveTo(50, 50);
    path.lineTo(50, 50);
    path.moveTo(60, 60);
    path.curveTo(61, 60, 62, 61, 62, 62);
    path.closePath();
    EXPECT_EQ(pathDifference(path, path), "");

    EXPECT_EQ(pathDifference(square(30), square(30.5)),
              "step 1 (L) has point 0 at (40, 10), the item's is at (40.5, 10)");
    FigurePath open = square(30);
    open.moveTo(0, 0);
    open.lineTo(1, 1);
    EXPECT_EQ(pathDifference(square(30), open), "5 steps, the item has 7");
    FigurePath curved;
    curved.moveTo(10, 10);
    curved.quadTo(20, 5, 40, 10);
    EXPECT_EQ(pathDifference(square(30), curved), "step 1 is a L, the item's a C");
}

/// The difference of the painted @p painted from the item @p expected.
[[nodiscard]] std::string itemDifference(const PrintItem& painted, const PrintItem& expected)
{
    return paintedItemsDifference(paintedItems({painted}), std::vector<PrintItem>{expected});
}

/// How a stroke 1 wide with dashes of 4 differs, painted, from the same path's in @p other.
[[nodiscard]] std::string strokeDifference(const PrintStroke& other)
{
    const PrintStroke dashed(1.0F, PrintStroke::Cap::BUTT, PrintStroke::Join::MITER, 10.0F, {4.0F},
                             0.0F);
    return itemDifference(PrintItem::stroke(square(30), dashed, Color::black()),
                          PrintItem::stroke(square(30), other, Color::black()));
}

TEST_F(PaintedItemsTest, APenThatDiffersIsTold)
{
    using Cap  = PrintStroke::Cap;
    using Join = PrintStroke::Join;
    EXPECT_EQ(strokeDifference({1.0F, Cap::BUTT, Join::MITER, 10.0F, {4.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::BUTT, Join::MITER}), "");
    EXPECT_NE(strokeDifference({2.0F, Cap::BUTT, Join::MITER, 10.0F, {4.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::ROUND, Join::MITER, 10.0F, {4.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::BUTT, Join::BEVEL, 10.0F, {4.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::BUTT, Join::MITER, 9.0F, {4.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::BUTT, Join::MITER, 10.0F, {5.0F}, 0.0F}), "");
    EXPECT_NE(strokeDifference({1.0F, Cap::BUTT, Join::MITER, 10.0F, {4.0F}, 1.0F}), "");
}

TEST_F(PaintedItemsTest, AStrokeOrAFillThatDiffersIsTold)
{
    const PrintStroke thin   = PrintStroke::thin();
    const PrintItem   stroke = PrintItem::stroke(square(30), thin, Color::black());
    EXPECT_EQ(itemDifference(stroke, stroke), "");
    EXPECT_NE(itemDifference(stroke, PrintItem::stroke(square(30), thin, Color(1, 0, 0))), "");
    EXPECT_NE(itemDifference(stroke, PrintItem::stroke(square(31), thin, Color::black())), "");

    const PrintItem fill = PrintItem::fill(square(30), Color::black());
    EXPECT_EQ(itemDifference(fill, fill), "");
    EXPECT_NE(itemDifference(fill, PrintItem::fill(square(30), Color(0, 0, 1))), "");
    FigurePath evenOdd(FigurePath::Precision::DOUBLE, WindingRule::EVEN_ODD);
    evenOdd.append(square(30).segments(), false);
    EXPECT_NE(itemDifference(fill, PrintItem::fill(evenOdd, Color::black())), "");
    EXPECT_NE(itemDifference(fill, stroke), "");
    EXPECT_NE(itemDifference(stroke, fill), "");
}

TEST_F(PaintedItemsTest, ATextThatDiffersIsTold)
{
    using Horizontal     = PrintItem::HorizontalAlignment;
    using Vertical       = PrintItem::VerticalAlignment;
    const PrintItem text = PrintItem::verbatimText("Fins", {100, 100}, 12, Color::black());
    EXPECT_EQ(itemDifference(text, text), "");
    const PrintItem bold = PrintItem::reportText("Fins", {100, 100}, 12, true, Color::black(), 30);
    const std::vector<PrintItem> others{
        PrintItem::verbatimText("Fin", {100, 100}, 12, Color::black()),
        PrintItem::verbatimText("Fins", {100, 101}, 12, Color::black()),
        PrintItem::verbatimText("Fins", {100, 100}, 11, Color::black()),
        PrintItem::verbatimText("Fins", {100, 100}, 12, Color(0, 1, 0)),
        text.rotated(0.01),
        text.aligned(Horizontal::RIGHT, Vertical::BASELINE),
        text.aligned(Horizontal::LEFT, Vertical::HALF_LINE_BELOW),
        PrintItem::reportText("Fins", {100, 100}, 12, false, Color::black(), 30),
        bold,
        PrintItem::fill(square(30), Color::black()),
    };
    for (const PrintItem& other : others)
    {
        EXPECT_NE(itemDifference(text, other), "") << ::testing::PrintToString(other);
        EXPECT_NE(itemDifference(other, text), "") << ::testing::PrintToString(other);
    }
    EXPECT_EQ(itemDifference(bold, bold), "");
}

TEST_F(PaintedItemsTest, ALineAfterAPlainTextDoesNotMakeItBold)
{
    const std::vector<PrintItem> items{
        PrintItem::verbatimText("Fins", {100, 100}, 12, Color::black()),
        PrintItem::stroke(square(30), PrintStroke::thin(), Color::black()),
    };
    const std::vector<RecordedPaint> records = paintedItems(items);
    const std::optional<PaintedText> text    = paintedTextOf(records);
    ASSERT_TRUE(text.has_value());
    EXPECT_FALSE(text.value_or(PaintedText{}).bold);
    EXPECT_EQ(paintedItemsDifference(records, items), "");
}

TEST_F(PaintedItemsTest, NothingMayBeMissingOrLeftOver)
{
    const PrintItem line = PrintItem::stroke(square(30), PrintStroke::thin(), Color::black());
    FigurePath      point;
    point.moveTo(1, 1);
    point.lineTo(1, 1);
    const PrintItem nothing = PrintItem::stroke(point, PrintStroke::thin(), Color::black());
    const std::vector<PrintItem>     items{line, nothing, line};
    const std::vector<RecordedPaint> records = paintedItems(items);
    // The line without a length takes no record.
    EXPECT_EQ(records.size(), 2U);
    EXPECT_EQ(paintedItemsDifference(records, items), "");
    EXPECT_EQ(paintedItemsDifference(records, std::vector<PrintItem>{line}),
              "1 records after the last item");
    EXPECT_EQ(paintedItemsDifference(records, std::vector<PrintItem>{line, line, line}),
              "item 2: no path");
}

}  // namespace

}  // namespace QtRocket::Gui::Test
