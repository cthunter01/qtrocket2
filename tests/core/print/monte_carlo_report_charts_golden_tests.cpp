#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportColors.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/LineStyle.h"
#include "print/MonteCarloReportGoldens.h"

// The charts of the Monte Carlo report (MonteCarloReportCharts) against the golden family
// monte-carlo-report (tools/openrocket-print/README.md, "The charts' records"): what OpenRocket's
// own chart objects show, with QtRocket's fixes of two OpenRocket bugs of their axes applied by
// the generator. For every case a description per chart, in order, with the same texts, series,
// bins, box, markers and ranges (kMonteCarloReportChartRelative); how a chart is drawn, once
// (the manifest's chartStyle); and what the fixes change, and what is kept, where it is to be
// seen. The family itself and the pages are monte_carlo_report_golden_tests.cpp's.

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::Color;
using QtRocket::HistogramBins;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::MonteCarloMetricPlotModel;
using QtRocket::MonteCarloReportChart;
using QtRocket::MonteCarloReportChartFont;
using QtRocket::MonteCarloReportCharts;
using QtRocket::MonteCarloReportColors;
using QtRocket::MonteCarloReportSeriesStyle;
using QtRocket::Point2D;
using QtRocket::Result;
using QtRocket::Test::kMonteCarloReportChartRelative;
using QtRocket::Test::loadMonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;
using QtRocket::Test::monteCarloReportCases;
using QtRocket::Test::monteCarloReportCaseTestName;
using QtRocket::Test::MonteCarloReportChartAxis;
using QtRocket::Test::MonteCarloReportChartBox;
using QtRocket::Test::MonteCarloReportChartMarker;
using QtRocket::Test::MonteCarloReportChartRecord;
using QtRocket::Test::MonteCarloReportChartSeries;
using QtRocket::Test::MonteCarloReportJavaChart;
using QtRocket::Test::MonteCarloReportManifest;
using QtRocket::Test::monteCarloReportManifest;

using Kind       = MonteCarloReportChart::Kind;
using PointShape = MonteCarloReportSeriesStyle::PointShape;
using Problems   = std::vector<std::string>;

/// The manifest, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportManifest& chartManifestOrFail()
{
    static const MonteCarloReportManifest   kNone;
    const Result<MonteCarloReportManifest>& manifest = monteCarloReportManifest();
    if (!manifest.has_value())
    {
        ADD_FAILURE() << manifest.error().toString();
        return kNone;
    }
    return *manifest;
}

/// The file of @p reportCase, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportCaseData& chartCaseOrFail(
    const MonteCarloReportCase& reportCase)
{
    static const MonteCarloReportCaseData   kNone;
    const Result<MonteCarloReportCaseData>& data = loadMonteCarloReportCase(reportCase);
    if (!data.has_value())
    {
        ADD_FAILURE() << data.error().toString();
        return kNone;
    }
    return *data;
}

/// The case @p name of the manifest, or after a failure of the current test an empty one.
[[nodiscard]] const MonteCarloReportCaseData& chartCaseNamed(std::string_view name)
{
    static const MonteCarloReportCaseData kNone;
    for (const MonteCarloReportCase& reportCase : chartManifestOrFail().cases)
    {
        if (reportCase.name == name)
        {
            return chartCaseOrFail(reportCase);
        }
    }
    ADD_FAILURE() << "no case " << name;
    return kNone;
}

/// QtRocket's descriptions of the charts of @p data.
[[nodiscard]] std::vector<MonteCarloReportCharts::Chart> describedCharts(
    const MonteCarloReportCaseData& data)
{
    return MonteCarloReportCharts::create(data.data, data.charts,
                                          MonteCarloReportCharts::Units::defaults());
}

// ------------------------------------------------------------------------ one chart, compared

/// What is compared, value by value: the problems of one chart.
class ChartComparison
{
public:
    explicit ChartComparison(std::string what) : m_what(std::move(what)) { }

    void text(std::string_view name, std::string_view expected, std::string_view actual)
    {
        if (expected != actual)
        {
            problem(std::format(R"({} is "{}", not "{}")", name, actual, expected));
        }
    }

    void texts(std::string_view name, const std::vector<std::string>& expected,
               const std::vector<std::string>& actual)
    {
        if (expected != actual)
        {
            problem(std::format("{}: {} texts that are not the file's {}", name, actual.size(),
                                expected.size()));
        }
    }

    void exactly(std::string_view name, std::size_t expected, std::size_t actual)
    {
        if (expected != actual)
        {
            problem(std::format("{}: {}, not {}", name, actual, expected));
        }
    }

    /// A value, within kMonteCarloReportChartRelative of itself or of @p magnitude, the largest
    /// of its series, and @p more.
    void value(std::string_view name, double expected, double actual, double magnitude,
               double more = 0.0)
    {
        const double allowed =
            (kMonteCarloReportChartRelative * std::max(std::abs(expected), magnitude)) + more;
        if (!(std::abs(expected - actual) <= allowed))
        {
            problem(std::format("{} is {}, not {}", name, actual, expected));
        }
    }

    /// An axis: its label, and its range or that it has none.
    void axis(std::string_view name, const MonteCarloReportChartAxis& expected,
              const MonteCarloReportCharts::Axis& actual)
    {
        text(name, expected.label, actual.label);
        if (expected.lower.has_value() != actual.range.has_value())
        {
            problem(std::format("{}: a range on one side only", name));
            return;
        }
        if (!expected.lower.has_value() || !expected.upper.has_value() || !actual.range.has_value())
        {
            return;
        }
        const double magnitude = std::max(std::abs(*expected.lower), std::abs(*expected.upper));
        value(std::format("{}'s lower end", name), *expected.lower, actual.range->lower, magnitude);
        value(std::format("{}'s upper end", name), *expected.upper, actual.range->upper, magnitude);
    }

    void problem(std::string_view text)
    {
        m_problems.push_back(std::format("{}: {}", m_what, text));
    }

    [[nodiscard]] const Problems& problems() const noexcept { return m_problems; }

private:
    std::string m_what;
    Problems    m_problems;
};

/// How far a point of an ellipse may be off beyond kMonteCarloReportChartRelative.
///
/// The minor axis is the square root of the covariance's smaller eigenvalue, which is a
/// difference of two numbers of the major axis' square: it is known to a few units in the last
/// place of that square, d = 8 eps major^2 (hypot() may be one off where the C++ library is
/// another), and the axis then to d / minor, or, where the landings lie on a line and the
/// eigenvalue is nothing but that rounding, to sqrt(d).
[[nodiscard]] double ellipseTolerance(const MonteCarloReportChartSeries& ellipse)
{
    constexpr std::size_t kHalf    = LandingDispersionPlotModel::kEllipseSegments / 2;
    constexpr std::size_t kQuarter = LandingDispersionPlotModel::kEllipseSegments / 4;
    if (ellipse.points.size() != LandingDispersionPlotModel::kEllipsePoints)
    {
        return 0.0;
    }
    const Point2D& first  = ellipse.points.front();
    const Point2D& across = ellipse.points[kHalf];
    const Point2D& side   = ellipse.points[kQuarter];
    const Point2D  centre{(first.x + across.x) / 2.0, (first.y + across.y) / 2.0};
    const double   major = std::hypot(first.x - centre.x, first.y - centre.y);
    const double   minor = std::hypot(side.x - centre.x, side.y - centre.y);
    const double   d     = 8.0 * std::numeric_limits<double>::epsilon() * major * major;
    return minor > 0.0 ? std::min(std::sqrt(d), d / minor) : std::sqrt(d);
}

/// The largest magnitude of the coordinates of @p series' points.
[[nodiscard]] double magnitudeOf(const MonteCarloReportChartSeries& series)
{
    double magnitude = 0.0;
    for (const Point2D& point : series.points)
    {
        magnitude = std::max({magnitude, std::abs(point.x), std::abs(point.y)});
    }
    return magnitude;
}

void compareSeries(ChartComparison& comparison, const MonteCarloReportChartSeries& expected,
                   const LandingDispersionPlotModel::Series& actual)
{
    comparison.text("a series", expected.name, actual.name);
    comparison.exactly(expected.name + "'s points", expected.points.size(), actual.points.size());
    const double magnitude = magnitudeOf(expected);
    const double more      = ellipseTolerance(expected);
    for (std::size_t i = 0; i < expected.points.size() && i < actual.points.size(); ++i)
    {
        const std::string name = std::format("{}'s point {}", expected.name, i);
        comparison.value(name, expected.points[i].x, actual.points[i].x, magnitude, more);
        comparison.value(name, expected.points[i].y, actual.points[i].y, magnitude, more);
    }
}

/// The series of a landing chart as JFreeChart draws them: XYSeries sorts the points of the
/// first four by their x coordinate (a stable insertion, as points of one x keep their order).
[[nodiscard]] LandingDispersionPlotModel::Series inDrawingOrder(
    LandingDispersionPlotModel::Series series)
{
    if (series.kind < LandingDispersionPlotModel::SeriesKind::ONE_SIGMA)
    {
        std::ranges::stable_sort(series.points, {}, &LandingDispersionPlotModel::Point::x);
    }
    return series;
}

void compareLanding(ChartComparison& comparison, const MonteCarloReportChartRecord& expected,
                    const MonteCarloReportCharts::Chart& actual)
{
    const LandingDispersionPlotModel* const model = actual.landing();
    if (model == nullptr || actual.metric() != nullptr)
    {
        comparison.problem("no landing chart");
        return;
    }
    comparison.exactly("the series", expected.series.size(), model->series().size());
    for (std::size_t i = 0; i < expected.series.size() && i < model->series().size(); ++i)
    {
        compareSeries(comparison, expected.series[i], inDrawingOrder(model->series()[i]));
    }
    // The fix "mc-report-landing-scale": painted to scale.
    if (actual.aspectRatio() != 1.0)
    {
        comparison.problem("not painted to scale");
    }
}

/// The markers of a metric's chart in their order: the histogram's interval, the nominal value
/// when there is one, the mean.
[[nodiscard]] std::vector<MonteCarloReportChartMarker> markersOf(
    const MonteCarloMetricPlotModel& model, Kind kind)
{
    std::vector<MonteCarloReportChartMarker> markers;
    if (kind == Kind::HISTOGRAM)
    {
        markers.push_back({.interval    = true,
                           .name        = {},
                           .start       = model.p5(),
                           .end         = model.p95(),
                           .strokeWidth = 0.0,
                           .color       = MonteCarloReportColors::kInterval});
    }
    for (const MonteCarloMetricPlotModel::LegendEntry& entry : model.legend())
    {
        const bool   nominal = entry.marker == MonteCarloMetricPlotModel::Marker::NOMINAL;
        const double value =
            nominal ? model.nominalMarker().value_or(std::numeric_limits<double>::quiet_NaN())
                    : model.mean();
        markers.push_back(
            {.interval    = false,
             .name        = entry.name,
             .start       = value,
             .end         = value,
             .strokeWidth = MonteCarloReportCharts::kMarkerLineWidth,
             .color = nominal ? MonteCarloReportColors::kNominal : MonteCarloReportColors::kMean});
    }
    return markers;
}

void compareMarkers(ChartComparison&                                comparison,
                    const std::vector<MonteCarloReportChartMarker>& expected,
                    const std::vector<MonteCarloReportChartMarker>& actual)
{
    comparison.exactly("the markers", expected.size(), actual.size());
    for (std::size_t i = 0; i < expected.size() && i < actual.size(); ++i)
    {
        const MonteCarloReportChartMarker& marker = expected[i];
        const std::string                  name   = std::format("the marker {}", i);
        comparison.text(name, marker.name, actual[i].name);
        comparison.value(name, marker.start, actual[i].start, 0.0);
        comparison.value(name, marker.end, actual[i].end, 0.0);
        // The interval has no outline: its stroke is not drawn.
        if (marker.interval != actual[i].interval || marker.color != actual[i].color ||
            (!marker.interval && marker.strokeWidth != actual[i].strokeWidth))
        {
            comparison.problem(name + " is of another kind, colour or stroke");
        }
    }
}

void compareBins(ChartComparison& comparison, const MonteCarloReportChartRecord& expected,
                 const std::optional<HistogramBins>& histogram)
{
    if (!histogram.has_value())
    {
        comparison.problem("no histogram");
        return;
    }
    const auto& bins = histogram->bins();
    comparison.exactly("the bins", expected.bins.size(), bins.size());
    for (std::size_t i = 0; i < expected.bins.size() && i < bins.size(); ++i)
    {
        const std::string name = std::format("the bin {}", i);
        comparison.value(name + "'s start", expected.bins[i].start, bins[i].start, 0.0);
        comparison.value(name + "'s end", expected.bins[i].end, bins[i].end, 0.0);
        if (expected.bins[i].count != bins[i].count)
        {
            comparison.problem(
                std::format("{} has {} runs, not {}", name, bins[i].count, expected.bins[i].count));
        }
    }
}

void compareBox(ChartComparison&                               comparison,
                const std::optional<MonteCarloReportChartBox>& expected,
                const std::optional<BoxAndWhiskerStatistics>&  actual)
{
    if (!expected.has_value() || !actual.has_value())
    {
        comparison.problem("no box");
        return;
    }
    comparison.value("the box' mean", expected->mean, actual->getMean(), 0.0);
    comparison.value("the box' median", expected->median, actual->getMedian(), 0.0);
    comparison.value("the box' first quartile", expected->q1, actual->getQ1(), 0.0);
    comparison.value("the box' third quartile", expected->q3, actual->getQ3(), 0.0);
    comparison.value("the lower whisker", expected->minimumRegular, actual->getMinRegularValue(),
                     0.0);
    comparison.value("the upper whisker", expected->maximumRegular, actual->getMaxRegularValue(),
                     0.0);
    const std::vector<double>& outliers = actual->getOutliers();
    comparison.exactly("the outliers", expected->outliers.size(), outliers.size());
    for (std::size_t i = 0; i < expected->outliers.size() && i < outliers.size(); ++i)
    {
        comparison.value("an outlier", expected->outliers[i], outliers[i], 0.0);
    }
}

void compareMetric(ChartComparison& comparison, const MonteCarloReportChartRecord& expected,
                   const MonteCarloReportCharts::Chart& actual)
{
    const MonteCarloMetricPlotModel* const model = actual.metric();
    if (model == nullptr || actual.landing() != nullptr || !model->hasChart())
    {
        comparison.problem("no chart of a metric");
        return;
    }
    comparison.text("the metric", expected.metricName, model->metricLabel());
    if (expected.chart.kind == Kind::HISTOGRAM)
    {
        compareBins(comparison, expected, model->histogram());
    }
    else
    {
        comparison.text("the category", expected.category, model->branchName());
        compareBox(comparison, expected.box, model->box());
    }
    compareMarkers(comparison, expected.markers, markersOf(*model, expected.chart.kind));
    if (actual.aspectRatio().has_value())
    {
        comparison.problem("an aspect ratio");
    }
}

/// The renderer OpenRocket draws a chart of @p kind with.
[[nodiscard]] std::string_view rendererOf(Kind kind)
{
    switch (kind)
    {
        case Kind::LANDING:
            return "XYLineAndShapeRenderer";
        case Kind::HISTOGRAM:
            return "XYBarRenderer";
        case Kind::BOX_PLOT:
            return "BoxAndWhiskerRenderer";
    }
    return "?";
}

/// What @p actual differs in from @p expected: nothing.
[[nodiscard]] Problems chartProblems(const MonteCarloReportChartRecord&   expected,
                                     const MonteCarloReportCharts::Chart& actual, std::size_t index)
{
    ChartComparison comparison(std::format("the chart {}", index));
    if (actual.chart() != expected.chart || rendererOf(actual.chart().kind) != expected.renderer)
    {
        comparison.problem("another chart");
        return comparison.problems();
    }
    comparison.text("the title", expected.title, actual.title());
    comparison.texts("the subtitle", expected.subtitles, {actual.subtitle()});
    comparison.texts("the legend", expected.legend, actual.legend());
    comparison.exactly("on its side", expected.horizontal ? 1U : 0U,
                       actual.isHorizontal() ? 1U : 0U);
    // JFreeChart's domain axis is the horizontal one, but in a horizontal plot.
    comparison.axis("the horizontal axis",
                    expected.horizontal ? expected.rangeAxis : expected.domainAxis,
                    actual.horizontalAxis());
    comparison.axis("the vertical axis",
                    expected.horizontal ? expected.domainAxis : expected.rangeAxis,
                    actual.verticalAxis());
    if (expected.chart.kind == Kind::LANDING)
    {
        compareLanding(comparison, expected, actual);
    }
    else
    {
        compareMetric(comparison, expected, actual);
    }
    return comparison.problems();
}

/// What the descriptions of @p data's charts differ in from its records: nothing.
[[nodiscard]] Problems chartsProblems(const MonteCarloReportCaseData& data)
{
    const std::vector<MonteCarloReportCharts::Chart> charts = describedCharts(data);
    Problems                                         problems;
    if (charts.size() != data.chartRecords.size())
    {
        problems.push_back(
            std::format("{} descriptions, not {}", charts.size(), data.chartRecords.size()));
    }
    for (std::size_t i = 0; i < charts.size() && i < data.chartRecords.size(); ++i)
    {
        for (const std::string& problem : chartProblems(data.chartRecords[i], charts[i], i))
        {
            problems.push_back(problem);
        }
    }
    return problems;
}

// ------------------------------------------------------------------------- how a chart is drawn

using StyleNumbers = std::map<std::string, double>;
using StyleTexts   = std::map<std::string, std::string>;

void addColor(StyleNumbers& numbers, const std::string& path, const Color& color)
{
    numbers[path + "/0"] = color.red();
    numbers[path + "/1"] = color.green();
    numbers[path + "/2"] = color.blue();
    numbers[path + "/3"] = color.alpha();
}

[[nodiscard]] std::string_view shapeName(PointShape shape)
{
    switch (shape)
    {
        case PointShape::NONE:
            return "NONE";
        case PointShape::CIRCLE:
            return "CIRCLE";
        case PointShape::SQUARE:
            return "SQUARE";
        case PointShape::DIAMOND:
            return "DIAMOND";
    }
    return "?";
}

/// The landing chart's series into @p numbers and @p texts, at the manifest's paths.
void addLandingSeries(StyleNumbers& numbers, StyleTexts& texts)
{
    std::size_t index = 0;
    for (const MonteCarloReportSeriesStyle& style : MonteCarloReportCharts::kLandingSeriesStyles)
    {
        const std::string path = std::format("landing/series/{}", index++);
        addColor(numbers, path + "/color", style.color);
        if (style.shape != PointShape::NONE)
        {
            numbers[path + "/size"] = style.size;
            texts[path + "/shape"]  = shapeName(style.shape);
            continue;
        }
        numbers[path + "/line/width"] = style.lineWidth;
        if (style.lineStyle == QtRocket::LineStyle::SOLID)
        {
            continue;
        }
        std::size_t dash = 0;
        for (const double length : QtRocket::dashes(style.lineStyle))
        {
            numbers[std::format("{}/line/dashes/{}", path, dash++)] = length;
        }
    }
}

/// The manifest's chartStyle as MonteCarloReportCharts and MonteCarloReportColors have it. The
/// values that are none of their constants are what their comments say in words: which grid lines
/// there are, that the bars have no outline and touch, that a landing chart's ellipse is one path
/// and a value's line opaque.
struct ExpectedStyle
{
    StyleNumbers numbers;
    StyleTexts   texts;
};

[[nodiscard]] ExpectedStyle expectedStyle()
{
    using Charts = MonteCarloReportCharts;
    using Colors = MonteCarloReportColors;
    ExpectedStyle                                          style;
    StyleNumbers&                                          numbers = style.numbers;
    const std::map<std::string, MonteCarloReportChartFont> fonts{
        {"title", Charts::kTitleFont},
        {"subtitle", Charts::kSubtitleFont},
        {"axisLabel", Charts::kAxisLabelFont},
        {"tick", Charts::kTickFont},
        {"legend", Charts::kLegendFont}};
    for (const auto& [name, font] : fonts)
    {
        numbers["fonts/" + name + "/size"]       = font.size;
        numbers["fonts/" + name + "/bold"]       = font.bold ? 1.0 : 0.0;
        style.texts["fonts/" + name + "/family"] = "SansSerif";
    }
    const std::map<std::string, Color> colors{{"background", Colors::kBackground},
                                              {"text", Colors::kText},
                                              {"grid", Colors::kGrid},
                                              {"landing", Colors::kLanding},
                                              {"nominal", Colors::kNominal},
                                              {"mean", Colors::kMean},
                                              {"launchPad", Colors::kLaunchPad},
                                              {"ellipse", Colors::kEllipse},
                                              {"interval", Colors::kInterval},
                                              {"histogram", Colors::kHistogram},
                                              {"boxFill", Colors::kBoxFill},
                                              {"median", Colors::kMedian}};
    for (const auto& [name, color] : colors)
    {
        addColor(numbers, "colors/" + name, color);
    }
    numbers["frame/axisLineStroke/width"] = Charts::kAxisLineWidth;
    numbers["frame/tickMarkStroke/width"] = Charts::kAxisLineWidth;
    numbers["frame/axisLineVisible"]      = 1.0;
    numbers["frame/antiAlias"]            = 1.0;
    numbers["frame/tickMarkLength"]       = Charts::kTickMarkLength;
    numbers["frame/padding/top"]          = Charts::kPaddingTop;
    numbers["frame/padding/left"]         = Charts::kPaddingLeft;
    numbers["frame/padding/bottom"]       = Charts::kPaddingBottom;
    numbers["frame/padding/right"]        = Charts::kPaddingRight;
    numbers["frame/gridStroke/width"]     = Charts::kGridLineWidth;
    numbers["frame/gridStroke/dashes/0"]  = Charts::kGridDash;
    numbers["frame/gridStroke/dashes/1"]  = Charts::kGridDash;
    numbers["frame/outlineStroke/width"]  = Charts::kPlotOutlineWidth;
    for (const std::string_view side : {"top", "left", "bottom", "right"})
    {
        numbers[std::format("frame/axisOffset/{}", side)] = Charts::kAxisOffset;
    }
    style.texts["frame/legendPosition"] = "BOTTOM";
    addLandingSeries(numbers, style.texts);
    numbers["landing/legendLine"]          = Charts::kLandingLegendLineLength;
    numbers["landing/seriesLineAsPath"]    = 1.0;
    numbers["landing/domainGridLines"]     = 1.0;
    numbers["landing/rangeGridLines"]      = 1.0;
    numbers["histogram/domainGridLines"]   = 1.0;
    numbers["histogram/rangeGridLines"]    = 1.0;
    numbers["histogram/barOutline"]        = 0.0;
    numbers["histogram/barMargin"]         = 0.0;
    numbers["markers/legendLine"]          = Charts::kMarkerLegendLineLength;
    numbers["markers/intervalAlpha"]       = Charts::kIntervalOpacity;
    numbers["markers/valueStroke/width"]   = Charts::kMarkerLineWidth;
    numbers["markers/valueAlpha"]          = 1.0;
    numbers["boxPlot/domainGridLines"]     = 0.0;
    numbers["boxPlot/rangeGridLines"]      = 1.0;
    numbers["boxPlot/outlineStroke/width"] = Charts::kBoxOutlineWidth;
    numbers["boxPlot/lowerMargin"]         = Charts::kBoxCategoryMargin;
    numbers["boxPlot/upperMargin"]         = Charts::kBoxCategoryMargin;
    numbers["boxPlot/maximumBarWidth"]     = Charts::kBoxMaximumBarWidth;
    numbers["boxPlot/whiskerWidth"]        = Charts::kBoxWhiskerWidth;
    return style;
}

// ----------------------------------------------------------------- the fixes of the charts' axes

/// The marker of an OpenRocket bug of the charts and the cases that show it.
struct ChartFix
{
    std::string_view         switchName;
    std::string_view         bug;
    std::vector<std::string> cases;
};

/// The fixes of the charts' axes as the manifest has them. Each marker is on one line, unbroken,
/// so that it is found when the bugs get their numbers.
[[nodiscard]] std::vector<ChartFix> chartFixes()
{
    // clang-format off
    return {
        {.switchName = "mc-report-landing-scale",
         .bug = "OpenRocket bug (to be numbered): The report's landing chart is not drawn to scale",
         .cases = {"junit-a4", "junit-a4-landscape", "junit-a5", "junit-a6",
                   "simple-default-spreads", "simple-mixed-distributions", "two-stage-high-power",
                   "dual-parachute-deployment", "edge-two-entries", "edge-one-landing",
                   "edge-empty-branch", "edge-no-nominal", "edge-every-spread",
                   "edge-no-uncertainties", "edge-constant-metric", "edge-nominal-outside"}},
        {.switchName = "mc-report-nominal-range",
         .bug = "OpenRocket bug (to be numbered): The Nominal line is off the report's histogram and box plot",
         .cases = {"junit-a4", "junit-a4-landscape", "junit-a5", "junit-a6", "edge-one-landing",
                   "edge-nominal-outside"}},
    };
    // clang-format on
}

/// The value axis of a metric's chart: of @p java, the chart as OpenRocket makes it, or of
/// @p record.
[[nodiscard]] const MonteCarloReportChartAxis& valueAxisOf(
    const MonteCarloReportChartRecord& record)
{
    return record.horizontal ? record.rangeAxis : record.domainAxis;
}
[[nodiscard]] const MonteCarloReportChartAxis& valueAxisOf(const MonteCarloReportJavaChart& java,
                                                           bool horizontal)
{
    return horizontal ? java.rangeAxis : java.domainAxis;
}

[[nodiscard]] bool holds(const MonteCarloReportChartAxis& axis, double value)
{
    return axis.lower.has_value() && axis.upper.has_value() && *axis.lower <= value &&
           value <= *axis.upper;
}

/// The nominal value's line of @p record; nullopt without one.
[[nodiscard]] std::optional<double> nominalOf(const MonteCarloReportChartRecord& record)
{
    for (const MonteCarloReportChartMarker& marker : record.markers)
    {
        if (!marker.interval && marker.name == "Nominal")
        {
            return marker.start;
        }
    }
    return std::nullopt;
}

/// What is wrong with the charts of @p data whose axes a fix changes: a landing chart's is one of
/// every case, and a metric's chart is changed exactly when OpenRocket's value axis does not hold
/// the nominal value, which QtRocket's does.
[[nodiscard]] Problems javaChartProblems(const MonteCarloReportCaseData& data)
{
    std::map<std::size_t, MonteCarloReportJavaChart> java;
    for (const MonteCarloReportJavaChart& chart : data.javaCharts)
    {
        java.emplace(chart.chart, chart);
    }
    Problems problems;
    for (std::size_t i = 0; i < data.chartRecords.size(); ++i)
    {
        const MonteCarloReportChartRecord& record  = data.chartRecords[i];
        const auto                         changed = java.find(i);
        if (record.chart.kind == Kind::LANDING)
        {
            if (changed == java.end())
            {
                problems.push_back(std::format("the landing chart {} is OpenRocket's", i));
            }
            continue;
        }
        const std::optional<double> nominal = nominalOf(record);
        if (nominal.has_value() && !holds(valueAxisOf(record), *nominal))
        {
            problems.push_back(std::format("the chart {} does not hold the nominal value", i));
        }
        if (changed != java.end() &&
            (!nominal.has_value() ||
             holds(valueAxisOf(changed->second, record.horizontal), *nominal)))
        {
            problems.push_back(std::format("the chart {} is changed for nothing", i));
        }
    }
    return problems;
}

/// How many charts of metrics of @p data are changed by a fix.
[[nodiscard]] std::ptrdiff_t changedMetricCharts(const MonteCarloReportCaseData& data)
{
    return std::ranges::count_if(data.javaCharts, [&](const MonteCarloReportJavaChart& java) {
        return java.chart < data.chartRecords.size() &&
               data.chartRecords[java.chart].chart.kind != Kind::LANDING;
    });
}

/// The first chart of @p data of the kind @p kind; after a failure of the current test an empty
/// one.
[[nodiscard]] const MonteCarloReportChartRecord& firstChartOf(const MonteCarloReportCaseData& data,
                                                              Kind                            kind)
{
    static const MonteCarloReportChartRecord kNone;
    const auto                               found = std::ranges::find_if(
        data.chartRecords, [&](const auto& record) { return record.chart.kind == kind; });
    if (found == data.chartRecords.end())
    {
        ADD_FAILURE() << "no such chart";
        return kNone;
    }
    return *found;
}

/// How long the range of @p axis is; 0 for an axis without one.
[[nodiscard]] double lengthOf(const MonteCarloReportChartAxis& axis)
{
    return axis.upper.value_or(0.0) - axis.lower.value_or(0.0);
}

}  // namespace

// The fixes of the charts' axes, with their markers and the cases that show them. The manifest's
// other fixes, those of the pages, are MonteCarloReportGolden's.
TEST(MonteCarloReportChartsGolden, TheFixesOfTheAxesHaveTheirMarkersAndCases)
{
    const MonteCarloReportManifest& manifest = chartManifestOrFail();
    ASSERT_EQ(manifest.toolFixes.size(), 6U);
    std::size_t index = 3;
    for (const ChartFix& expected : chartFixes())
    {
        const auto& fix = manifest.toolFixes[index++];
        EXPECT_EQ(fix.switchName, expected.switchName);
        EXPECT_EQ(fix.bug, expected.bug);
        EXPECT_EQ(fix.cases, expected.cases) << fix.switchName;
    }
}

TEST(MonteCarloReportChartsGolden, TheChartsAreDrawnAsOpenRocketsAre)
{
    const MonteCarloReportManifest& manifest = chartManifestOrFail();
    const ExpectedStyle             style    = expectedStyle();
    EXPECT_EQ(manifest.chartStyleNumbers, style.numbers);
    EXPECT_EQ(manifest.chartStyleTexts, style.texts);
    EXPECT_EQ(manifest.chartPixelWidth, MonteCarloReportCharts::kRasterWidth);
    EXPECT_EQ(manifest.chartPixelHeight, MonteCarloReportCharts::kRasterHeight);
}

// The landing chart's axes: OpenRocket's are JFreeChart's automatic ranges, whose ends are the
// data's and which leave the launch pad on the plot's edge; QtRocket's hold it with room to
// spare, 10 m of each axis at least.
TEST(MonteCarloReportChartsGolden, TheLandingChartsRangesAreTheResultsDialogs)
{
    const MonteCarloReportCaseData& data = chartCaseNamed("junit-a4");
    ASSERT_FALSE(data.javaCharts.empty());
    const MonteCarloReportJavaChart&   java   = data.javaCharts.front();
    const MonteCarloReportChartRecord& record = firstChartOf(data, Kind::LANDING);
    ASSERT_EQ(java.chart, 0U);
    EXPECT_EQ(java.domainAxis.upper, 0.0);
    EXPECT_GT(record.domainAxis.upper.value_or(0.0), 0.0);
    EXPECT_GE(lengthOf(record.domainAxis), LandingDispersionPlotModel::kMinimumSpan);
    EXPECT_GE(lengthOf(record.rangeAxis), LandingDispersionPlotModel::kMinimumSpan);
}

// The nominal value's line is on every chart whose legend names it, and OpenRocket's axes are
// changed only where it was not.
TEST(MonteCarloReportChartsGolden, TheAxesHoldTheNominalValue)
{
    for (const MonteCarloReportCase& reportCase : monteCarloReportCases())
    {
        EXPECT_EQ(javaChartProblems(chartCaseOrFail(reportCase)), Problems{}) << reportCase.name;
    }
    // Two metrics of three have a nominal value outside the runs', one above and one below: both
    // charts of each.
    EXPECT_EQ(changedMetricCharts(chartCaseNamed("edge-nominal-outside")), 4);
    EXPECT_EQ(changedMetricCharts(chartCaseNamed("edge-no-nominal")), 0);
}

// Kept as OpenRocket has it: a metric with one value in every run has a box plot whose value axis
// is 1e-8 wide, and a histogram whose bins span 1 % of the value on either side.
TEST(MonteCarloReportChartsGolden, AConstantMetricsBoxPlotKeepsItsNarrowAxis)
{
    const MonteCarloReportCaseData&    data      = chartCaseNamed("edge-constant-metric");
    const MonteCarloReportChartRecord& histogram = firstChartOf(data, Kind::HISTOGRAM);
    const MonteCarloReportChartRecord& box       = firstChartOf(data, Kind::BOX_PLOT);
    EXPECT_NEAR(lengthOf(box.rangeAxis), 1e-8, 1e-12);
    EXPECT_GT(lengthOf(histogram.domainAxis), 1.0);
    ASSERT_TRUE(box.box.has_value());
    EXPECT_EQ(box.box.value_or(MonteCarloReportChartBox{}).q1,
              box.box.value_or(MonteCarloReportChartBox{}).q3);
}

namespace
{

class MonteCarloReportChartsGoldenCase : public ::testing::TestWithParam<MonteCarloReportCase>
{ };

}  // namespace

TEST_P(MonteCarloReportChartsGoldenCase, TheChartsAreOpenRockets)
{
    const MonteCarloReportCaseData& data = chartCaseOrFail(GetParam());
    ASSERT_FALSE(data.info.name.empty());
    EXPECT_EQ(data.chartRecords.size(), static_cast<std::size_t>(GetParam().charts));
    EXPECT_EQ(chartsProblems(data), Problems{});
}

INSTANTIATE_TEST_SUITE_P(Cases, MonteCarloReportChartsGoldenCase,
                         ::testing::ValuesIn(monteCarloReportCases()),
                         monteCarloReportCaseTestName);

// Without the manifest the suite above has no test: say so here.
TEST(MonteCarloReportChartsGolden, TheChartsSuiteHasEveryCase)
{
    EXPECT_EQ(monteCarloReportCases().size(), 19U);
}
