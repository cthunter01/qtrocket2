// The tests' own check of a painted chart of the Monte Carlo report (print/ChartPaintChecks.h):
// that chartPaintDifference() notices each call that is missing, too many, elsewhere or of another
// look. The charts are those of the case junit-a4 of the golden family monte-carlo-report, whose
// record they are first compared with as they are painted.

#include "print/ChartPaintChecks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QRectF>
#include <QSizeF>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/print/MonteCarloReportChartPainter.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "figure/RecordingPaintDevice.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/PaintedItems.h"
#include "print/PrintPageChecks.h"

namespace QtRocket::Gui::Test
{

namespace
{

using ChartPaintChecksTest = GuiTest;

using Kind = MonteCarloReportChart::Kind;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;
using QtRocket::Test::MonteCarloReportChartRecord;
using Records = std::vector<RecordedPaint>;
using Strings = std::vector<std::string>;

constexpr QSizeF              kA4(595, 842);
constexpr QRectF              kBox(17.5, 100, 560, 328);
constexpr std::array<Kind, 3> kKinds{Kind::LANDING, Kind::HISTOGRAM, Kind::BOX_PLOT};

/// A chart of the case, what OpenRocket's holds, and what it is painted as in kBox.
struct PaintedChart
{
    MonteCarloReportCharts::Chart chart;
    MonteCarloReportChartRecord   expected;
    Records                       records;

    /// chartPaintDifference() of @p painted instead of the chart's own records.
    [[nodiscard]] std::string differenceOf(const Records& painted) const
    {
        return chartPaintDifference(painted, chart, kBox, expected);
    }
};

/// The case junit-a4, or why it cannot be read.
[[nodiscard]] Result<MonteCarloReportCaseData> junitCase()
{
    for (const MonteCarloReportCase& reportCase : QtRocket::Test::monteCarloReportCases())
    {
        if (reportCase.name == "junit-a4")
        {
            return QtRocket::Test::loadMonteCarloReportCase(reportCase);
        }
    }
    return fail(ErrorCode::NOT_FOUND, "no case junit-a4");
}

/// The first chart of @p kind of the case, painted; one without records after a failure of the
/// current test.
[[nodiscard]] PaintedChart paintedChart(Kind kind)
{
    const Result<MonteCarloReportCaseData> data  = junitCase();
    const PdfFonts* const                  fonts = printedFonts();
    if (!data.has_value() || fonts == nullptr)
    {
        ADD_FAILURE() << (data.has_value() ? "no fonts" : data.error().toString());
        return {};
    }
    const auto found = std::ranges::find(data->charts, kind, &MonteCarloReportChart::kind);
    if (found == data->charts.end())
    {
        ADD_FAILURE() << "no such chart";
        return {};
    }
    const auto index = static_cast<std::size_t>(found - data->charts.begin());
    const MonteCarloReportCharts::Chart chart =
        MonteCarloReportCharts::create(data->data, data->charts,
                                       MonteCarloReportCharts::Units::defaults())
            .at(index);
    return {.chart    = chart,
            .expected = data->chartRecords.at(index),
            .records  = paintedOn(kA4, [&](QPainter& painter) {
                MonteCarloReportChartPainter(*fonts).paint(painter, chart, kBox);
            })};
}

/// The records of @p painted, by index, that can be left out or painted twice without a difference.
[[nodiscard]] Strings unnoticedCounts(const PaintedChart& painted)
{
    Strings unnoticed;
    for (std::size_t index = 0; index < painted.records.size(); ++index)
    {
        const auto at      = static_cast<std::ptrdiff_t>(index);
        Records    without = painted.records;
        without.erase(without.begin() + at);
        if (painted.differenceOf(without).empty())
        {
            unnoticed.push_back(std::format("{} left out", index));
        }
        Records twice = painted.records;
        twice.insert(twice.begin() + at, painted.records.at(index));
        if (painted.differenceOf(twice).empty())
        {
            unnoticed.push_back(std::format("{} painted twice", index));
        }
    }
    return unnoticed;
}

TEST_F(ChartPaintChecksTest, EveryCallThatIsMissingOrTooManyIsNoticed)
{
    for (const Kind kind : kKinds)
    {
        const PaintedChart painted = paintedChart(kind);
        ASSERT_FALSE(painted.records.empty());
        EXPECT_EQ(painted.differenceOf(painted.records), std::string{});
        EXPECT_EQ(unnoticedCounts(painted), Strings{});
    }
}

/// A change of a call's look or place.
struct Change
{
    std::string_view name;
    /// Makes the change; false for a call that has nothing of the kind.
    bool (*apply)(RecordedPaint&);
};

[[nodiscard]] bool hasLine(const RecordedPaint& record)
{
    return record.pen.style() != Qt::NoPen;
}

bool moveIt(RecordedPaint& record)
{
    // A thousandth of a point is far beyond kPaintedChartTolerance.
    record.path.translate(0.001 / record.transform.m11(), 0.0);
    return true;
}

bool recolourItsArea(RecordedPaint& record)
{
    // The brush of a line paints nothing.
    if (record.brush.style() == Qt::NoBrush || record.kind == RecordedPaint::Kind::LINE)
    {
        return false;
    }
    record.brush.setColor(record.brush.color().darker());
    return true;
}

bool recolourItsLine(RecordedPaint& record)
{
    record.pen.setColor(QColor(1, 2, 3));
    return hasLine(record);
}

bool widenItsLine(RecordedPaint& record)
{
    record.pen.setWidthF(record.pen.widthF() * 1.5);
    return hasLine(record);
}

bool changeItsEnds(RecordedPaint& record)
{
    record.pen.setCapStyle(Qt::RoundCap);
    return hasLine(record);
}

bool changeItsCorners(RecordedPaint& record)
{
    record.pen.setJoinStyle(Qt::RoundJoin);
    return hasLine(record);
}

bool changeItsDashes(RecordedPaint& record)
{
    if (!hasLine(record))
    {
        return false;
    }
    if (record.pen.style() == Qt::SolidLine)
    {
        record.pen.setDashPattern({3.0, 1.0});
    }
    else
    {
        record.pen.setStyle(Qt::SolidLine);
    }
    return true;
}

bool shiftItsDashes(RecordedPaint& record)
{
    record.pen.setDashOffset(1.0);
    return hasLine(record) && record.pen.style() != Qt::SolidLine;
}

bool hatchItsArea(RecordedPaint& record)
{
    if (record.brush.style() == Qt::NoBrush || record.kind == RecordedPaint::Kind::LINE)
    {
        return false;
    }
    record.brush.setStyle(Qt::Dense1Pattern);
    return true;
}

bool letItShineThrough(RecordedPaint& record)
{
    record.opacity = 0.5;
    return true;
}

constexpr std::array<Change, 10> kChanges{{
    {.name = "moved", .apply = moveIt},
    {.name = "area recoloured", .apply = recolourItsArea},
    {.name = "line recoloured", .apply = recolourItsLine},
    {.name = "line widened", .apply = widenItsLine},
    {.name = "other ends", .apply = changeItsEnds},
    {.name = "other corners", .apply = changeItsCorners},
    {.name = "other dashes", .apply = changeItsDashes},
    {.name = "dashes begin elsewhere", .apply = shiftItsDashes},
    {.name = "area hatched", .apply = hatchItsArea},
    {.name = "not opaque", .apply = letItShineThrough},
}};

/// Whether the record at @p index of @p records is neither a text nor a bold text's outlines
/// (whose look paintedTextOf() reads: PaintedItemsTests.cpp).
[[nodiscard]] bool isNoText(const Records& records, std::size_t index)
{
    return records.at(index).kind != RecordedPaint::Kind::TEXT &&
           records.at(index).kind != RecordedPaint::Kind::PATH;
}

/// The changes of the records of @p painted but its texts that go unnoticed.
[[nodiscard]] Strings unnoticedChanges(const PaintedChart& painted)
{
    Strings unnoticed;
    for (std::size_t index = 0; index < painted.records.size(); ++index)
    {
        for (const Change& change : kChanges)
        {
            Records changed = painted.records;
            if (isNoText(changed, index) && change.apply(changed.at(index)) &&
                painted.differenceOf(changed).empty())
            {
                unnoticed.push_back(std::format("{}: {}", index, change.name));
            }
        }
    }
    return unnoticed;
}

TEST_F(ChartPaintChecksTest, EveryCallThatLooksOrLiesOtherwiseIsNoticed)
{
    for (const Kind kind : kKinds)
    {
        const PaintedChart painted = paintedChart(kind);
        ASSERT_FALSE(painted.records.empty());
        EXPECT_EQ(unnoticedChanges(painted), Strings{});
    }
}

/// The texts of @p painted that can be moved, turned or upside down without a difference; at least
/// one of them reads up the page. A bold text's outlines go with it.
[[nodiscard]] Strings unnoticedPlacesOfTexts(const PaintedChart& painted)
{
    // About the text's own start: only its turn changes.
    QTransform moved;
    moved.translate(1.0, 0.0);
    QTransform turned;
    turned.rotate(90.0);
    QTransform upsideDown;
    upsideDown.rotate(180.0);
    const std::array<std::pair<std::string_view, QTransform>, 3> changes{
        {{"moved", moved}, {"turned", turned}, {"upside down", upsideDown}}};
    Strings     unnoticed;
    std::size_t texts = 0;
    for (std::size_t index = 0; index < painted.records.size(); ++index)
    {
        if (painted.records.at(index).kind != RecordedPaint::Kind::TEXT)
        {
            continue;
        }
        ++texts;
        const QTransform unchanged = painted.records.at(index).transform;
        for (const auto& [name, change] : changes)
        {
            Records changed = painted.records;
            for (std::size_t at = index;
                 at < changed.size() && at <= index + 1 && changed.at(at).transform == unchanged;
                 ++at)
            {
                changed.at(at).transform = change * unchanged;
            }
            if (painted.differenceOf(changed).empty())
            {
                unnoticed.push_back(std::format("{}: {}", index, name));
            }
        }
    }
    EXPECT_GT(texts, 0U);
    return unnoticed;
}

TEST_F(ChartPaintChecksTest, ATextThatLiesOrIsTurnedOtherwiseIsNoticed)
{
    for (const Kind kind : kKinds)
    {
        const PaintedChart painted = paintedChart(kind);
        ASSERT_FALSE(painted.records.empty());
        EXPECT_EQ(unnoticedPlacesOfTexts(painted), Strings{});
    }
}

/// Replaces every shape of @p records filled in @p color by the rectangle around it, and says how
/// many there are.
[[nodiscard]] std::size_t squareTheShapes(Records& records, const Color& color)
{
    std::size_t count = 0;
    for (RecordedPaint& record : records)
    {
        // The brush of a shape stays set for the lines and the texts after it.
        if (record.kind != RecordedPaint::Kind::LINE && record.kind != RecordedPaint::Kind::TEXT &&
            record.brush.style() != Qt::NoBrush &&
            record.brush.color() == ColorConversion::toQColor(color))
        {
            QPainterPath square;
            square.addRect(record.path.boundingRect());
            record.path = square;
            ++count;
        }
    }
    return count;
}

TEST_F(ChartPaintChecksTest, AShapeOfTheSameSizeIsAnotherShape)
{
    const PaintedChart painted = paintedChart(Kind::LANDING);
    ASSERT_FALSE(painted.records.empty());
    // The launch pad's diamond and the mean's circle, each in the plot and in the legend.
    for (const Color& color : {MonteCarloReportColors::kLaunchPad, MonteCarloReportColors::kMean})
    {
        Records changed = painted.records;
        EXPECT_EQ(squareTheShapes(changed, color), 2U);
        EXPECT_NE(painted.differenceOf(changed), std::string{});
    }
    // The nominal landing's square is one already.
    Records same = painted.records;
    EXPECT_EQ(squareTheShapes(same, MonteCarloReportColors::kNominal), 2U);
    EXPECT_EQ(painted.differenceOf(same), std::string{});
}

}  // namespace

}  // namespace QtRocket::Gui::Test
