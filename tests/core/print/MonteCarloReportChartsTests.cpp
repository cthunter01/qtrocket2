#include "QtRocket/print/MonteCarloReportCharts.h"

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/print/MonteCarloReportChartTexts.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "print/MonteCarloReportGoldens.h"
#include "print/MonteCarloReportTestSupport.h"
#include "print/ReportLayoutProbeTranscript.h"
#include "unit/DefaultUnitsGuard.h"

// MonteCarloReportCharts, the charts of the Monte Carlo report of Print design info as
// descriptions the GUI paints (OpenRocket's swing gui/print/MonteCarloReportCharts.java). The
// golden family monte-carlo-report (monte_carlo_report_charts_golden_tests.cpp) compares them
// with OpenRocket's own charts, value by value; here are the port of the chart assertions of
// OpenRocket's MonteCarloReportTest, QtRocket's fixes of three OpenRocket bugs of the charts on
// hand-made results, what is kept as OpenRocket has it, the texts and the units.

namespace
{

using QtRocket::BugError;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloReportChart;
using QtRocket::MonteCarloReportCharts;
using QtRocket::MonteCarloReportChartTexts;
using QtRocket::MonteCarloReportData;
using QtRocket::MonteCarloReportModel;
using QtRocket::MonteCarloResult;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::PaperSize;
using QtRocket::ReportFlow;
using QtRocket::Result;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::handMadeLandingAt;
using QtRocket::Test::handMadeReportData;
using QtRocket::Test::handMadeResult;
using QtRocket::Test::HandMadeTrajectory;
using QtRocket::Test::kHandMadeSustainerId;
using QtRocket::Test::loadMonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCase;
using QtRocket::Test::MonteCarloReportCaseData;
using QtRocket::Test::monteCarloReportCases;

using Chart = MonteCarloReportCharts::Chart;
using Kind  = MonteCarloReportChart::Kind;
using Range = QtRocket::NumberAxisAutoRange::Range;

/// The charts of the report of @p data on A4, described with @p texts. After a failure of the
/// current test none.
[[nodiscard]] std::vector<Chart> chartsOf(const MonteCarloReportData&       data,
                                          const MonteCarloReportChartTexts& texts = {})
{
    const Result<MonteCarloReportModel> model = MonteCarloReportModel::create(
        data, QtRocket::paperPageSize(PaperSize::A4), bundledReportMeasurer());
    if (!model.has_value())
    {
        ADD_FAILURE() << model.error().toString();
        return {};
    }
    return MonteCarloReportCharts::create(data, model->charts(),
                                          MonteCarloReportCharts::Units::defaults(), texts);
}

/// The report's data of three landings north of the pad, with the apogees 100, 110 and 120, and
/// a nominal trajectory that lands at (-3, 0) with the apogee @p nominalApogee.
[[nodiscard]] MonteCarloReportData threeLandings(double nominalApogee)
{
    return handMadeReportData(
        handMadeResult(handMadeLandingAt(-3.0, 0.0, nominalApogee),
                       {handMadeLandingAt(0.0, 100.0, 100.0), handMadeLandingAt(0.0, 200.0, 110.0),
                        handMadeLandingAt(0.0, 300.0, 120.0)}));
}

/// The range of @p axis; after a failure of the current test an empty one.
[[nodiscard]] Range rangeOf(const MonteCarloReportCharts::Axis& axis)
{
    if (!axis.range.has_value())
    {
        ADD_FAILURE() << "the axis \"" << axis.label << "\" has no range";
        return {};
    }
    return *axis.range;
}

[[nodiscard]] bool holds(const Range& range, double value)
{
    return range.lower <= value && value <= range.upper;
}

[[nodiscard]] double lengthOf(const Range& range)
{
    return range.upper - range.lower;
}

/// What is wrong with the two charts of the apogee of threeLandings(@p nominal): their value axes
/// hold the runs' values and the nominal one, whose line they have and their legends name.
[[nodiscard]] std::vector<std::string> nominalLineProblems(double nominal)
{
    const std::vector<Chart> charts = chartsOf(threeLandings(nominal));
    if (charts.size() != 3)
    {
        return {"not three charts"};
    }
    std::vector<std::string> problems;
    for (const std::size_t i : {1U, 2U})
    {
        const Range range = rangeOf(charts[i].horizontalAxis());
        if (!holds(range, nominal) || !holds(range, 100.0) || !holds(range, 120.0))
        {
            problems.push_back(
                std::format("the chart {} spans {} to {}", i, range.lower, range.upper));
        }
        if (charts[i].legend() != std::vector<std::string>{"Nominal", "Mean"} ||
            charts[i].metric() == nullptr || charts[i].metric()->nominalMarker() != nominal)
        {
            problems.push_back(std::format("the chart {} has no nominal line", i));
        }
    }
    return problems;
}

/// The result OpenRocket flew of MonteCarloReportTest's scenario: the golden family's case
/// "junit-a4" (null after a failure of the current test).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> junitResult()
{
    for (const MonteCarloReportCase& reportCase : monteCarloReportCases())
    {
        if (reportCase.name != "junit-a4")
        {
            continue;
        }
        const Result<MonteCarloReportCaseData>& data = loadMonteCarloReportCase(reportCase);
        if (data.has_value() && data->data.entries.size() == 1)
        {
            return data->data.entries.front().result;
        }
    }
    ADD_FAILURE() << "no case junit-a4";
    return nullptr;
}

/// A page of @p paper in @p orientation, and the size of a landing chart and of a metric's two
/// charts on it.
struct ChartSizeCase
{
    const char* name{""};
    PageSize    page;
    float       width{0.0F};
    float       height{0.0F};
    float       pairWidth{0.0F};
    float       pairHeight{0.0F};
};

/// The page of @p paper turned on its side.
[[nodiscard]] PageSize landscape(PaperSize paper)
{
    return QtRocket::orient(PaperOrientation::LANDSCAPE, QtRocket::paperPageSize(paper));
}

/// The sizes of a chart and of a pair on the pages of the golden family and on Letter: the
/// image's ratios, 1400:820 and 1400:1664, fitted into 520 by 430 and 520 by 680 points and into
/// the page less 72 points each way and, below a heading, 9 more.
[[nodiscard]] std::vector<ChartSizeCase> chartSizeCases()
{
    constexpr float kChart = 820.0F / 1400.0F;
    constexpr float kPair  = 1664.0F / 1400.0F;
    const auto sizes = [](const char* name, const PageSize& page, float width, float pairWidth) {
        return ChartSizeCase{.name       = name,
                             .page       = page,
                             .width      = width,
                             .height     = width * kChart,
                             .pairWidth  = pairWidth,
                             .pairHeight = pairWidth * kPair};
    };
    return {
        sizes("A4", QtRocket::paperPageSize(PaperSize::A4), 520.0F, 520.0F),
        sizes("Letter", QtRocket::paperPageSize(PaperSize::LETTER), 520.0F, 520.0F),
        sizes("A3", QtRocket::paperPageSize(PaperSize::A3), 520.0F, 520.0F),
        // 842 by 595: 514 high between the margins and below the drop, which bounds the pair.
        sizes("A4 landscape", landscape(PaperSize::A4), 520.0F, 514.0F / kPair),
        // 420 by 595: 348 wide.
        sizes("A5", QtRocket::paperPageSize(PaperSize::A5), 348.0F, 348.0F),
        // A6, 297 by 420: 225 wide.
        sizes("A6", PageSize{.width = 297.0F, .height = 420.0F, .rotation = 0}, 225.0F, 225.0F),
    };
}

/// Expects @p size to be @p width by @p height points and to fit between the margins of @p page.
void expectBox(const MonteCarloReportModel::FittedSize& size, float width, float height,
               const PageSize& page)
{
    EXPECT_FLOAT_EQ(size.width, width);
    EXPECT_FLOAT_EQ(size.height, height);
    EXPECT_LE(size.width, page.width - (2.0F * ReportFlow::kMargin));
    EXPECT_LE(size.height, page.height - (2.0F * ReportFlow::kMargin));
}

/// Whether describing @p chart as one of @p data is refused as a programming error.
[[nodiscard]] bool isRefused(const MonteCarloReportData& data, const MonteCarloReportChart& chart)
{
    const std::array<MonteCarloReportChart, 1> charts{chart};
    try
    {
        return MonteCarloReportCharts::create(data, charts,
                                              MonteCarloReportCharts::Units::defaults())
            .empty();
    }
    catch (const BugError&)
    {
        return true;
    }
}

/// The texts of @p chart: the title, the subtitle, the labels of the horizontal and the vertical
/// axis, the legend.
[[nodiscard]] std::vector<std::string> textsOf(const Chart& chart)
{
    std::vector<std::string> texts{chart.title(), chart.subtitle(), chart.horizontalAxis().label,
                                   chart.verticalAxis().label};
    for (const std::string& name : chart.legend())
    {
        texts.push_back(name);
    }
    return texts;
}

}  // namespace

// Port of the chart assertions of MonteCarloReportTest.writesConfigurationLandingAndMetricSections
// (swing gui/print/MonteCarloReportTest.java): boxPlotChart(result, the first flight branch,
// APOGEE_ALTITUDE) has a CategoryPlot (a category axis, without a range, beside the value axis),
// horizontal, drawn by a BoxAndWhiskerRenderer (a box). On the result OpenRocket flew of that
// test's scenario; its other assertions are MonteCarloReportModelTests.cpp's.
TEST(MonteCarloReportCharts, TheBoxPlotIsAHorizontalCategoryPlot)
{
    const std::shared_ptr<const MonteCarloResult> result = junitResult();
    ASSERT_NE(result, nullptr);
    const std::vector<MonteCarloFlightBranch> branches = result->getFlightBranches();
    ASSERT_FALSE(branches.empty());
    const std::array<MonteCarloReportChart, 1> wanted{
        MonteCarloReportChart{.kind   = Kind::BOX_PLOT,
                              .entry  = 0,
                              .id     = branches.front().branchId(),
                              .metric = MonteCarloMetric::APOGEE_ALTITUDE}};
    const std::vector<Chart> charts = MonteCarloReportCharts::create(
        handMadeReportData(result), wanted, MonteCarloReportCharts::Units::defaults());
    ASSERT_EQ(charts.size(), 1U);
    const Chart& chart = charts.front();
    EXPECT_TRUE(chart.isHorizontal());
    EXPECT_FALSE(chart.verticalAxis().range.has_value());
    EXPECT_EQ(chart.verticalAxis().label, "");
    EXPECT_TRUE(chart.horizontalAxis().range.has_value());
    ASSERT_NE(chart.metric(), nullptr);
    EXPECT_TRUE(chart.metric()->box().has_value());
    EXPECT_EQ(chart.metric()->branchName(), branches.front().branchName());
}

// A description per chart of the report, in its order: the landing chart, then the metric's
// histogram and box plot, which share one model.
TEST(MonteCarloReportCharts, DescribesTheReportsChartsInTheirOrder)
{
    HandMadeTrajectory flight                     = handMadeLandingAt(0.0, 100.0);
    flight.metrics[MonteCarloMetric::FLIGHT_TIME] = 30.0;
    // The data goes before the charts are used: nothing of it is kept.
    const std::vector<Chart> charts =
        chartsOf(handMadeReportData(handMadeResult(flight, {flight, flight})));
    ASSERT_EQ(charts.size(), 5U);
    EXPECT_EQ(charts[0].chart().kind, Kind::LANDING);
    ASSERT_NE(charts[0].landing(), nullptr);
    EXPECT_EQ(charts[0].metric(), nullptr);
    EXPECT_FALSE(charts[0].isHorizontal());
    EXPECT_EQ(charts[1].chart().kind, Kind::HISTOGRAM);
    EXPECT_FALSE(charts[1].isHorizontal());
    EXPECT_EQ(charts[1].landing(), nullptr);
    EXPECT_EQ(charts[2].chart().kind, Kind::BOX_PLOT);
    EXPECT_TRUE(charts[2].isHorizontal());
    ASSERT_NE(charts[1].metric(), nullptr);
    EXPECT_EQ(charts[1].metric(), charts[2].metric());
    EXPECT_EQ(charts[1].metric()->metric(), MonteCarloMetric::APOGEE_ALTITUDE);
    ASSERT_NE(charts[3].metric(), nullptr);
    EXPECT_NE(charts[3].metric(), charts[1].metric());
    EXPECT_EQ(charts[3].metric(), charts[4].metric());
    EXPECT_EQ(charts[3].metric()->metric(), MonteCarloMetric::FLIGHT_TIME);
    EXPECT_FALSE(charts[1].aspectRatio().has_value());
    EXPECT_FALSE(charts[2].aspectRatio().has_value());
}

// Two entries with the same bodies and branches keep their own results.
TEST(MonteCarloReportCharts, EachEntryHasItsOwnCharts)
{
    MonteCarloReportData data           = threeLandings(105.0);
    data.entries.front().simulationName = "First";
    data.entries.push_back(handMadeReportData(handMadeResult(handMadeLandingAt(0.0, 0.0, 500.0),
                                                             {handMadeLandingAt(0.0, 10.0, 500.0),
                                                              handMadeLandingAt(0.0, 20.0, 510.0)}),
                                              "Second")
                               .entries.front());
    const std::vector<Chart> charts = chartsOf(data);
    ASSERT_EQ(charts.size(), 6U);
    EXPECT_EQ(charts[0].title(), "Monte Carlo landing dispersion - First");
    EXPECT_EQ(charts[3].title(), "Monte Carlo landing dispersion - Second");
    ASSERT_NE(charts[1].metric(), nullptr);
    ASSERT_NE(charts[4].metric(), nullptr);
    EXPECT_EQ(charts[1].metric()->values().size(), 3U);
    EXPECT_EQ(charts[4].metric()->values().size(), 2U);
}

// ---------------------------------------------------------- the OpenRocket bugs fixed, and kept

// OpenRocket bug (to be numbered): The report's landing chart is not drawn to scale
// JFreeChart ranges each axis for itself: here -3.15 to 0 m east and up to about 500 m north
// would fill the plot alike, the launch pad on its edge. QtRocket's ranges are the results
// dialog's fit, at least 10 m of each axis, and the chart is painted to scale: the axis whose
// range is too short for the plot's shape is widened about its middle.
TEST(MonteCarloReportCharts, TheLandingChartIsToScale)
{
    const DefaultUnitsGuard  units;
    const std::vector<Chart> charts = chartsOf(threeLandings(105.0));
    ASSERT_FALSE(charts.empty());
    const Chart& landing = charts.front();
    ASSERT_NE(landing.landing(), nullptr);
    EXPECT_EQ(landing.aspectRatio(), 1.0);

    const Range east  = rangeOf(landing.horizontalAxis());
    const Range north = rangeOf(landing.verticalAxis());
    EXPECT_EQ(landing.landing()->homeRanges(),
              (LandingDispersionPlotModel::Ranges{.x = east, .y = north}));
    // East: from the nominal landing at -3 to the pad, 3 m, widened to the least span.
    EXPECT_NEAR(east.lower, -6.5, 1e-9);
    EXPECT_NEAR(east.upper, 3.5, 1e-9);
    // North: the mean at 200 and three standard deviations of 100 around it: -100 to 500 and
    // 15 % more.
    EXPECT_NEAR(north.lower, 200.0 - 345.0, 1e-9);
    EXPECT_NEAR(north.upper, 200.0 + 345.0, 1e-9);

    // In a plot half as wide again as it is high, a metre has one length.
    const LandingDispersionPlotModel::Ranges fitted = landing.landing()->fittedRanges(1.5);
    EXPECT_NEAR(lengthOf(fitted.x) / 1.5, lengthOf(fitted.y), 1e-9);
    EXPECT_EQ(fitted.y, north);
    EXPECT_NEAR((fitted.x.lower + fitted.x.upper) / 2.0, -1.5, 1e-9);
}

// OpenRocket bug (to be numbered): The Nominal line is off the report's histogram and box plot
// JFreeChart leaves the markers out of an axis' automatic range: with runs between 100 and 120 m
// a nominal apogee of 200 m, or of 20 m, is in the legend and not on the chart. QtRocket's axes
// hold it.
TEST(MonteCarloReportCharts, TheNominalLineIsOnTheCharts)
{
    const DefaultUnitsGuard units;
    for (const double nominal : {200.0, 20.0, 105.0})
    {
        EXPECT_EQ(nominalLineProblems(nominal), std::vector<std::string>{}) << nominal;
    }
    // Within the runs' values the ranges are JFreeChart's: 5 % of the length on either side.
    const std::vector<Chart> inside = chartsOf(threeLandings(105.0));
    ASSERT_EQ(inside.size(), 3U);
    EXPECT_NEAR(rangeOf(inside[2].horizontalAxis()).lower, 99.0, 1e-9);
    EXPECT_NEAR(rangeOf(inside[2].horizontalAxis()).upper, 121.0, 1e-9);
}

// Without a nominal value there is no line and no entry of the legend.
TEST(MonteCarloReportCharts, WithoutANominalValueTheMeanIsAlone)
{
    HandMadeTrajectory nominal = handMadeLandingAt(0.0, 0.0);
    nominal.metrics.clear();
    const std::vector<Chart> charts = chartsOf(handMadeReportData(
        handMadeResult(nominal, {handMadeLandingAt(0.0, 1.0), handMadeLandingAt(0.0, 2.0)})));
    ASSERT_EQ(charts.size(), 3U);
    EXPECT_EQ(charts[1].legend(), std::vector<std::string>{"Mean"});
    EXPECT_EQ(charts[2].legend(), std::vector<std::string>{"Mean"});
}

// The comment is formatted by hand: the marker stays on one line, unbroken.
// clang-format off
// OpenRocket bug (to be numbered): The report's charts have a fixed size and run off small or landscape pages
// OpenRocket's charts are 520 points wide on every page. QtRocket's fit the page between its
// margins: on A4 and Letter upright nothing changes, on smaller pages the picture is smaller, its
// shape kept.
// clang-format on
TEST(MonteCarloReportCharts, TheirBoxesFitThePage)
{
    for (const ChartSizeCase& size : chartSizeCases())
    {
        SCOPED_TRACE(size.name);
        expectBox(MonteCarloReportModel::chartSize(size.page), size.width, size.height, size.page);
        expectBox(MonteCarloReportModel::chartPairSize(size.page), size.pairWidth, size.pairHeight,
                  size.page);
    }
    // OpenRocket's own sizes, bit for bit, wherever they fit.
    const MonteCarloReportModel::FittedSize a4 =
        MonteCarloReportModel::chartPairSize(QtRocket::paperPageSize(PaperSize::A4));
    EXPECT_EQ(a4.width, MonteCarloReportModel::fitted(1400.0F, 1664.0F, 520.0F, 680.0F).width);
    EXPECT_EQ(a4.height, MonteCarloReportModel::fitted(1400.0F, 1664.0F, 520.0F, 680.0F).height);
}

// A page with next to no room between its margins still gives a chart a size.
TEST(MonteCarloReportCharts, TheirBoxesHaveASizeOnTheSmallestPage)
{
    const PageSize smallest{.width = 73.0F, .height = 73.0F, .rotation = 0};
    const MonteCarloReportModel::FittedSize chart = MonteCarloReportModel::chartSize(smallest);
    const MonteCarloReportModel::FittedSize pair  = MonteCarloReportModel::chartPairSize(smallest);
    EXPECT_GT(chart.width, 0.0F);
    EXPECT_GT(chart.height, 0.0F);
    EXPECT_GT(pair.width, 0.0F);
    EXPECT_GT(pair.height, 0.0F);
}

// Kept as OpenRocket has it: a metric with one value in every run has a box plot whose value axis
// is 1e-8 wide, JFreeChart's smallest automatic range, while its histogram spans 1 % of the value
// on either side.
TEST(MonteCarloReportCharts, AConstantMetricsBoxPlotKeepsItsNarrowAxis)
{
    const DefaultUnitsGuard  units;
    const HandMadeTrajectory flight = handMadeLandingAt(0.0, 100.0, 100.0);
    const std::vector<Chart> charts =
        chartsOf(handMadeReportData(handMadeResult(flight, {flight, flight, flight})));
    ASSERT_EQ(charts.size(), 3U);
    const Range box = rangeOf(charts[2].horizontalAxis());
    EXPECT_NEAR(lengthOf(box), 1e-8, 1e-12);
    EXPECT_TRUE(holds(box, 100.0));
    const Range histogram = rangeOf(charts[1].horizontalAxis());
    EXPECT_LE(histogram.lower, 99.0);
    EXPECT_GE(histogram.upper, 101.0);
}

// ----------------------------------------------------------------------------- texts and units

// The English texts: the report's own titles, with a hyphen, and those it borrows from the
// results dialog's charts.
TEST(MonteCarloReportCharts, TheTextsAreOpenRockets)
{
    const DefaultUnitsGuard  units;
    const std::vector<Chart> charts = chartsOf(threeLandings(105.0));
    ASSERT_EQ(charts.size(), 3U);
    EXPECT_EQ(textsOf(charts[0]),
              (std::vector<std::string>{
                  "Monte Carlo landing dispersion - Hand-made",
                  "Sustainer \xC2\xB7 3 of 3 dispersed runs landed \xC2\xB7 seed 1",
                  "East displacement (m)", "North displacement (m)", "Dispersed landings",
                  "Nominal landing", "Mean landing", "Launch pad", "1\xCF\x83 covariance ellipse",
                  "2\xCF\x83 covariance ellipse", "3\xCF\x83 covariance ellipse"}));
    const std::string subtitle = "Sustainer \xC2\xB7 3 of 3 dispersed runs valid \xC2\xB7 seed 1";
    EXPECT_EQ(textsOf(charts[1]),
              (std::vector<std::string>{"Monte Carlo histogram - Apogee", subtitle, "Apogee (m)",
                                        "Runs", "Nominal", "Mean"}));
    EXPECT_EQ(textsOf(charts[2]),
              (std::vector<std::string>{"Monte Carlo box plot - Apogee", subtitle, "Apogee (m)", "",
                                        "Nominal", "Mean"}));
}

// Every text is the caller's: the GUI gives its translations.
TEST(MonteCarloReportCharts, UsesTheTextsItIsGiven)
{
    const DefaultUnitsGuard    units;
    MonteCarloReportChartTexts texts;
    texts.landingTitle    = "Landungen: %1";
    texts.landingSubtitle = "%1, %2/%3, %4";
    texts.eastAxis        = "Ost [%1]";
    texts.northAxis       = "Nord [%1]";
    texts.seriesNames     = {"a", "b", "c", "d", "e", "f", "g"};
    texts.histogramTitle  = "Histogramm: %1";
    texts.boxPlotTitle    = "Kastengrafik: %1";
    texts.metricSubtitle  = "%4: %1 (%2/%3)";
    texts.frequency       = "Anzahl";
    texts.nominal         = "Soll";
    texts.mean            = "Mittel";
    texts.metricLabels.at(ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = "Gipfel";
    const std::vector<Chart> charts = chartsOf(threeLandings(105.0), texts);
    ASSERT_EQ(charts.size(), 3U);
    EXPECT_EQ(textsOf(charts[0]),
              (std::vector<std::string>{"Landungen: Hand-made", "Sustainer, 3/3, 1", "Ost [m]",
                                        "Nord [m]", "a", "b", "c", "d", "e", "f", "g"}));
    EXPECT_EQ(textsOf(charts[1]),
              (std::vector<std::string>{"Histogramm: Gipfel", "1: Sustainer (3/3)", "Gipfel (m)",
                                        "Anzahl", "Soll", "Mittel"}));
    EXPECT_EQ(textsOf(charts[2]),
              (std::vector<std::string>{"Kastengrafik: Gipfel", "1: Sustainer (3/3)", "Gipfel (m)",
                                        "", "Soll", "Mittel"}));
}

// The charts are in the units given; Units::defaults() are the default ones of the moment, in
// which the report prints its numbers.
TEST(MonteCarloReportCharts, FollowsTheDefaultUnits)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("km"));
    const std::vector<Chart> charts = chartsOf(threeLandings(105.0));
    ASSERT_EQ(charts.size(), 3U);
    EXPECT_EQ(charts[0].horizontalAxis().label, "East displacement (km)");
    EXPECT_EQ(charts[1].horizontalAxis().label, "Apogee (km)");
    EXPECT_NEAR(rangeOf(charts[2].horizontalAxis()).upper, 0.121, 1e-12);
    ASSERT_NE(charts[0].landing(), nullptr);
    const auto& landings =
        charts[0].landing()->series(LandingDispersionPlotModel::SeriesKind::LANDINGS);
    ASSERT_EQ(landings.points.size(), 3U);
    EXPECT_DOUBLE_EQ(landings.points.front().y, 0.1);
}

// A size of the raster on the page: a chart's box is the raster's place.
TEST(MonteCarloReportCharts, APixelIsAShareOfTheBoxsWidth)
{
    EXPECT_DOUBLE_EQ(MonteCarloReportCharts::pointsPerPixel(520.0), 520.0 / 1400.0);
    EXPECT_DOUBLE_EQ(MonteCarloReportCharts::pointsPerPixel(1400.0), 1.0);
    // The title of a chart on A4: 32 pixels, 11.9 points.
    EXPECT_NEAR(
        MonteCarloReportCharts::kTitleFont.size * MonteCarloReportCharts::pointsPerPixel(520.0),
        11.886, 1e-3);
}

// ------------------------------------------------------------------------- what cannot be drawn

// Values whose sum overflows, which no flight gives: OpenRocket fails to draw their charts and
// with them the report; here they have the placeholder's title and no data.
TEST(MonteCarloReportCharts, AMetricThatCannotBeDrawnHasThePlaceholdersTitle)
{
    const double             huge   = 1.7e308;
    const HandMadeTrajectory flight = handMadeLandingAt(0.0, 100.0, huge);
    const std::vector<Chart> charts =
        chartsOf(handMadeReportData(handMadeResult(flight, {flight, flight})));
    ASSERT_EQ(charts.size(), 3U);
    ASSERT_NE(charts[1].metric(), nullptr);
    EXPECT_FALSE(charts[1].metric()->hasChart());
    EXPECT_EQ(charts[1].title(), "No flight metric available");
    EXPECT_EQ(charts[2].title(), "No flight metric available");
}

// A chart that is not of the report's data is a programming error.
TEST(MonteCarloReportCharts, RefusesAChartThatIsNotTheDatas)
{
    const MonteCarloReportData  data = threeLandings(105.0);
    const std::string           id{kHandMadeSustainerId};
    const MonteCarloReportChart landing{
        .kind = Kind::LANDING, .entry = 0, .id = id, .metric = MonteCarloMetric::APOGEE_ALTITUDE};
    EXPECT_FALSE(isRefused(data, landing));
    MonteCarloReportChart other = landing;
    other.entry                 = 1;
    EXPECT_TRUE(isRefused(data, other));
    other    = landing;
    other.id = "other";
    EXPECT_TRUE(isRefused(data, other));
    other.kind = Kind::HISTOGRAM;
    EXPECT_TRUE(isRefused(data, other));
    EXPECT_TRUE(isRefused(handMadeReportData(nullptr), landing));
}
