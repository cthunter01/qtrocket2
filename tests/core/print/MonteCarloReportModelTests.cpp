#include "QtRocket/print/MonteCarloReportModel.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/ReportLayoutProbeTranscript.h"
#include "rocket/TestRockets.h"
#include "unit/CommaDecimalGlobalLocale.h"
#include "unit/DefaultUnitsGuard.h"

// MonteCarloReportModel, the Monte Carlo report of Print design info as pages of PrintItems
// (OpenRocket's swing gui/print/MonteCarloReport.java). The golden family monte-carlo-report
// (monte_carlo_report_golden_tests.cpp) compares whole reports with OpenRocket's, position by
// position; here are the rules one by one on hand-made results, QtRocket's fixes of three
// OpenRocket bugs among them, the charts' list against the charts' boxes, and, in the suite
// MonteCarloReportModelThreading, the port of OpenRocket's MonteCarloReportTest on a result
// QtRocket flies itself.

namespace
{

using QtRocket::DecimalFormat;
using QtRocket::DispersionStatistics;
using QtRocket::ErrorCode;
using QtRocket::InMemoryPreferences;
using QtRocket::kAllMonteCarloMetrics;
using QtRocket::kAllMonteCarloParameters;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MetricStatistics;
using QtRocket::MonteCarloAnalysis;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloReportChart;
using QtRocket::MonteCarloReportData;
using QtRocket::MonteCarloReportModel;
using QtRocket::MonteCarloReportTexts;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::PageSize;
using QtRocket::PaperSize;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::Rectangle2D;
using QtRocket::ReportTextStyle;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::SimulationRunner;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::CommaDecimalGlobalLocale;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::TestEstesAlphaIII;
using QtRocket::Test::testFcid;

using Metrics = std::map<MonteCarloMetric, double>;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The degree sign and the multiplication sign, in UTF-8.
constexpr std::string_view kDegree = "\xC2\xB0";
constexpr std::string_view kTimes  = "\xC3\x97";

/// The one body and branch of the hand-made results, and a second body that is lost.
constexpr std::string_view kSustainerId = "sustainer-id";
constexpr std::string_view kSustainer   = "Sustainer";
constexpr std::string_view kBoosterId   = "booster-id";
constexpr std::string_view kBooster     = "Booster";

/// A4, upright.
[[nodiscard]] PageSize a4()
{
    return QtRocket::paperPageSize(PaperSize::A4);
}

/// One trajectory of a hand-made result.
struct Trajectory
{
    /// Where the sustainer lands; nothing for a trajectory without its landing point.
    std::optional<Point2D> landing;
    /// The sustainer branch's metrics; without `branch` the trajectory has no branch result.
    Metrics metrics;
    bool    branch{true};
    /// The message of the sustainer's failure as a landing body; nothing without one.
    std::optional<std::string> bodyFailure;
    /// Whether the booster is observed, as a body that failed.
    bool boosterLost{false};
};

[[nodiscard]] MonteCarloRunResult runOf(int number, const Trajectory& trajectory)
{
    std::vector<LandingPoint>           points;
    std::vector<LandingBodyFailure>     failures;
    std::vector<MonteCarloBranchResult> branches;
    if (trajectory.landing.has_value())
    {
        points.emplace_back(std::string(kSustainerId), 0, std::string(kSustainer),
                            trajectory.landing->x, trajectory.landing->y);
    }
    if (trajectory.bodyFailure.has_value())
    {
        failures.emplace_back(std::string(kSustainerId), 0, std::string(kSustainer),
                              *trajectory.bodyFailure);
    }
    if (trajectory.boosterLost)
    {
        failures.emplace_back(std::string(kBoosterId), 1, std::string(kBooster), "lost");
    }
    if (trajectory.branch)
    {
        branches.emplace_back(std::string(kSustainerId), 0, std::string(kSustainer),
                              trajectory.metrics, std::nullopt);
    }
    const MonteCarloSample sample =
        number == 0 ? MonteCarloSample::nominal(1) : MonteCarloSample(number, number + 1, {});
    return {sample, std::move(points), std::move(failures), std::move(branches), 0.0,
            0.0,    std::nullopt};
}

/// Settings of @p runCount runs with the seed @p seed and the uncertainties @p builder has.
[[nodiscard]] MonteCarloSettings settingsOf(MonteCarloSettings::Builder builder, int runCount)
{
    Result<MonteCarloSettings> settings = builder.runCount(runCount).build();
    if (!settings.has_value())
    {
        ADD_FAILURE() << settings.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *settings;
}

/// The result of @p nominal and @p runs (as many as the settings' run count) with the settings
/// of @p builder.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> resultOf(
    const Trajectory& nominal, const std::vector<Trajectory>& runs,
    const MonteCarloSettings::Builder& builder       = MonteCarloSettings::builder(1),
    std::int64_t                       elapsedMillis = 0)
{
    std::vector<MonteCarloRunResult> results;
    results.reserve(runs.size());
    for (std::size_t i = 0; i < runs.size(); ++i)
    {
        results.push_back(runOf(static_cast<int>(i) + 1, runs[i]));
    }
    return std::make_shared<const MonteCarloResult>(
        settingsOf(builder, static_cast<int>(runs.size())), runOf(0, nominal), std::move(results),
        elapsedMillis);
}

/// A trajectory in which the sustainer lands at (@p east, @p north) with the apogee @p apogee.
[[nodiscard]] Trajectory landingAt(double east, double north, double apogee = 100.0)
{
    return {.landing     = Point2D{east, north},
            .metrics     = {{MonteCarloMetric::APOGEE_ALTITUDE, apogee}},
            .branch      = true,
            .bodyFailure = std::nullopt,
            .boosterLost = false};
}

/// A trajectory in which nothing is observed.
[[nodiscard]] Trajectory nothingObserved()
{
    return {.landing     = std::nullopt,
            .metrics     = {},
            .branch      = false,
            .bodyFailure = std::nullopt,
            .boosterLost = false};
}

/// The data of one entry of @p result.
[[nodiscard]] MonteCarloReportData dataOf(std::shared_ptr<const MonteCarloResult> result,
                                          std::string simulation    = "Hand-made",
                                          std::string configuration = "Club field")
{
    MonteCarloReportData data;
    data.entries.push_back({.simulationName    = std::move(simulation),
                            .configurationName = std::move(configuration),
                            .result            = std::move(result)});
    return data;
}

/// The report of @p data on @p pageSize; after a failure of the current test the report of no
/// data.
[[nodiscard]] MonteCarloReportModel modelOf(const MonteCarloReportData&  data,
                                            const PageSize&              pageSize = a4(),
                                            const MonteCarloReportTexts& texts    = {})
{
    Result<MonteCarloReportModel> model =
        MonteCarloReportModel::create(data, pageSize, bundledReportMeasurer(), texts);
    if (!model.has_value())
    {
        ADD_FAILURE() << model.error().toString();
        return MonteCarloReportModel::create({}, a4(), bundledReportMeasurer()).value();
    }
    return std::move(*model);
}

/// A text of a report: where it is and how it is printed.
struct Shown
{
    std::string text;
    std::size_t page{0};
    Point2D     origin;
    float       size{0.0F};
    bool        bold{false};
};

/// The texts of @p model's pages, in the order they were laid out.
[[nodiscard]] std::vector<Shown> shownTexts(const MonteCarloReportModel& model)
{
    std::vector<Shown> shown;
    std::size_t        number = 0;
    for (const std::vector<PrintItem>& page : model.pages())
    {
        for (const PrintItem& item : page)
        {
            if (item.kind() == PrintItem::Kind::TEXT)
            {
                shown.push_back({.text   = std::string(item.textString()),
                                 .page   = number,
                                 .origin = item.origin(),
                                 .size   = item.pointSize(),
                                 .bold   = item.bold()});
            }
        }
        number++;
    }
    return shown;
}

[[nodiscard]] std::vector<std::string> textsOf(const MonteCarloReportModel& model)
{
    std::vector<std::string> texts;
    for (const Shown& shown : shownTexts(model))
    {
        texts.push_back(shown.text);
    }
    return texts;
}

/// The texts of the page @p page of @p model.
[[nodiscard]] std::vector<std::string> textsOfPage(const MonteCarloReportModel& model,
                                                   std::size_t                  page)
{
    std::vector<std::string> texts;
    for (const Shown& shown : shownTexts(model))
    {
        if (shown.page == page)
        {
            texts.push_back(shown.text);
        }
    }
    return texts;
}

/// How many texts of @p model are @p text.
[[nodiscard]] std::ptrdiff_t countOf(const MonteCarloReportModel& model, std::string_view text)
{
    return std::ranges::count(textsOf(model), text);
}

/// True when a text of @p texts holds @p part (Java's String.contains() on the pages' text).
[[nodiscard]] bool anyHolds(const std::vector<std::string>& texts, std::string_view part)
{
    return std::ranges::any_of(texts, [&](const std::string& text) { return text.contains(part); });
}

/// The first text @p text of @p model; after a failure of the current test an empty one.
[[nodiscard]] Shown shownOf(const MonteCarloReportModel& model, std::string_view text)
{
    for (const Shown& shown : shownTexts(model))
    {
        if (shown.text == text)
        {
            return shown;
        }
    }
    ADD_FAILURE() << "no text \"" << text << "\"";
    return {};
}

/// The texts of @p model on the page and the baseline of its first text @p first, from the left
/// to the right: a row of a table whose cells have one line each.
[[nodiscard]] std::vector<std::string> rowOf(const MonteCarloReportModel& model,
                                             std::string_view             first)
{
    const Shown        anchor = shownOf(model, first);
    std::vector<Shown> row;
    for (const Shown& shown : shownTexts(model))
    {
        if (shown.page == anchor.page && shown.origin.y == anchor.origin.y)
        {
            row.push_back(shown);
        }
    }
    std::ranges::sort(row, {}, [](const Shown& shown) { return shown.origin.x; });
    std::vector<std::string> texts;
    texts.reserve(row.size());
    for (const Shown& shown : row)
    {
        texts.push_back(shown.text);
    }
    return texts;
}

/// The value beside the label @p label of a table of label and value pairs: the small text
/// next to the right of the bold label, on the baseline 3 points above the label's (the label's
/// leading is its size, 9, the value's 6, and both cells have the same padding, as iText lays
/// them out).
[[nodiscard]] std::string valueOf(const MonteCarloReportModel& model, std::string_view label)
{
    const Shown          anchor = shownOf(model, label);
    std::optional<Shown> value;
    for (const Shown& shown : shownTexts(model))
    {
        if (shown.page == anchor.page && shown.origin.y == anchor.origin.y - 3.0 &&
            shown.origin.x > anchor.origin.x && !shown.bold &&
            (!value.has_value() || shown.origin.x < value->origin.x))
        {
            value = shown;
        }
    }
    if (!anchor.bold || anchor.size != ReportTextStyle::kNormalSize || !value.has_value() ||
        value->size != ReportTextStyle::kSmallSize)
    {
        ADD_FAILURE() << "no value beside the label \"" << label << "\"";
        return {};
    }
    return value->text;
}

/// The CHART items of @p page.
[[nodiscard]] std::vector<PrintItem> chartItemsOf(std::span<const PrintItem> page)
{
    std::vector<PrintItem> charts;
    for (const PrintItem& item : page)
    {
        if (item.kind() == PrintItem::Kind::CHART)
        {
            charts.push_back(item);
        }
    }
    return charts;
}

/// The references of every CHART item of @p model, in the pages' order.
[[nodiscard]] std::vector<int> chartReferences(const MonteCarloReportModel& model)
{
    std::vector<int> references;
    for (const std::vector<PrintItem>& page : model.pages())
    {
        for (const PrintItem& item : chartItemsOf(page))
        {
            references.push_back(item.reference());
        }
    }
    return references;
}

/// How many pages of @p model hold exactly the two charts of a metric: the histogram and the
/// box plot of one branch and metric, in that order.
[[nodiscard]] std::size_t chartPairPages(const MonteCarloReportModel& model)
{
    std::size_t                                  count  = 0;
    const std::span<const MonteCarloReportChart> charts = model.charts();
    for (const std::vector<PrintItem>& page : model.pages())
    {
        const std::vector<PrintItem> items = chartItemsOf(page);
        if (items.size() != 2)
        {
            continue;
        }
        const MonteCarloReportChart& first =
            charts[static_cast<std::size_t>(items.front().reference())];
        const MonteCarloReportChart& second =
            charts[static_cast<std::size_t>(items.back().reference())];
        if (first.kind == MonteCarloReportChart::Kind::HISTOGRAM &&
            second.kind == MonteCarloReportChart::Kind::BOX_PLOT && first.id == second.id &&
            first.metric == second.metric && first.entry == second.entry)
        {
            count++;
        }
    }
    return count;
}

/// How many metrics of @p result's branches have a value.
[[nodiscard]] std::size_t metricsWithValues(const MonteCarloResult& result)
{
    std::size_t count = 0;
    for (const MonteCarloFlightBranch& branch : result.getFlightBranches())
    {
        for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
        {
            count += result.getMetricValues(branch.branchId(), metric).empty() ? 0U : 1U;
        }
    }
    return count;
}

/// NUMBER_FORMAT.format(): the pattern "0.###".
[[nodiscard]] std::string number(double value)
{
    return DecimalFormat("0.###").format(value);
}

/// A builder with every parameter uncertain: the spreads of the golden family's case
/// edge-every-spread.
[[nodiscard]] MonteCarloSettings::Builder everySpread()
{
    using enum MonteCarloParameter;
    using enum MonteCarloDistribution;
    constexpr double kDegrees = std::numbers::pi / 180.0;
    return MonteCarloSettings::builder(2026)
        .uncertainty(WIND_SPEED, NORMAL, 1.25)
        .uncertainty(WIND_DIRECTION, UNIFORM, 7.5 * kDegrees)
        .uncertainty(AIR_DENSITY, LOG_NORMAL, 0.02)
        .uncertainty(LAUNCH_GUIDE_ANGLE, NORMAL, 1.0 * kDegrees)
        .uncertainty(LAUNCH_GUIDE_DIRECTION, UNIFORM, 45.0 * kDegrees)
        .uncertainty(TOTAL_MASS, NORMAL, 0.015)
        .uncertainty(CG_AXIAL, UNIFORM, 0.0045)
        .uncertainty(AXIAL_DRAG, LOG_NORMAL, 0.1)
        .uncertainty(NORMAL_FORCE, UNIFORM, 0.125)
        .uncertainty(THRUST, NORMAL, 0.05)
        .uncertainty(IGNITION_DELAY, NORMAL, 0.25)
        .uncertainty(RECOVERY_DRAG, LOG_NORMAL, 0.2)
        .uncertainty(DEPLOYMENT_DELAY, UNIFORM, 0.5);
}

/// The third cell of each row of the uncertainties table of @p model: the spreads, in the
/// parameters' order.
[[nodiscard]] std::vector<std::string> spreadsOf(const MonteCarloReportModel& model)
{
    const MonteCarloReportTexts texts;
    std::vector<std::string>    spreads;
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        const std::vector<std::string> row = rowOf(model, texts.parameterName(parameter));
        spreads.push_back(row.size() == 3 ? row.back() : std::string("?"));
    }
    return spreads;
}

/// A trajectory that lands at (0, 100) with the apogee @p apogee and the flight time @p time.
[[nodiscard]] Trajectory flightOf(double apogee, double time)
{
    Trajectory trajectory                             = landingAt(0.0, 100.0, apogee);
    trajectory.metrics[MonteCarloMetric::FLIGHT_TIME] = time;
    return trajectory;
}

/// The analysis runtime a report prints for a result that took @p elapsedMillis.
[[nodiscard]] std::string runtimeOf(std::int64_t elapsedMillis)
{
    return valueOf(
        modelOf(dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()},
                                MonteCarloSettings::builder(1), elapsedMillis))),
        "Analysis runtime");
}

/// The nominal bearing a report prints for a nominal landing at (@p east, @p north).
[[nodiscard]] std::string bearingOf(double east, double north)
{
    return valueOf(modelOf(dataOf(resultOf(landingAt(east, north),
                                           {landingAt(0.0, 100.0), landingAt(0.0, 300.0)}))),
                   "Nominal bearing");
}

/// The apogee's row of the metrics table of a result whose two runs reach 80 m and 90 m and
/// whose nominal trajectory is @p nominal.
[[nodiscard]] std::vector<std::string> apogeeRowWithTheNominal(const Trajectory& nominal)
{
    return rowOf(modelOf(dataOf(resultOf(
                     nominal, {landingAt(0.0, 100.0, 80.0), landingAt(0.0, 300.0, 90.0)}))),
                 "Apogee (m)");
}

/// A page that holds a metric's two charts and nothing else.
struct ChartPair
{
    /// Whether the page holds exactly two items, both charts, and no text.
    bool        alone{false};
    Rectangle2D histogram;
    Rectangle2D boxPlot;
    int         histogramReference{-1};
    int         boxPlotReference{-1};
};

/// The page @p page of @p model as a pair of charts; not `alone` when it is none.
[[nodiscard]] ChartPair chartPairOf(const MonteCarloReportModel& model, std::size_t page)
{
    const std::vector<PrintItem> items = chartItemsOf(model.pages()[page]);
    if (items.size() != 2 || model.pages()[page].size() != 2)
    {
        return {};
    }
    return {.alone              = true,
            .histogram          = items.front().bounds(),
            .boxPlot            = items.back().bounds(),
            .histogramReference = items.front().reference(),
            .boxPlotReference   = items.back().reference()};
}

/// The label of the @p sigma sigma ellipse's pair of the landing statistics.
[[nodiscard]] std::string ellipseLabel(int sigma)
{
    return std::format("{}\xCF\x83 ellipse (major \xC3\x97 minor)", sigma);
}

/// The value of that pair: the ellipse's two axes (twice its semi-axes) in metres.
[[nodiscard]] std::string ellipseAxes(const DispersionStatistics& statistics, int sigma)
{
    const DispersionStatistics::DispersionEllipse ellipse = statistics.getEllipse(sigma);
    return number(2 * ellipse.semiMajor) + " m " + std::string(kTimes) + " " +
           number(2 * ellipse.semiMinor) + " m";
}

/// A result of three runs: two land at (0, 100) and (0, 300), the third has no landing point;
/// the nominal trajectory lands at (-3, 0).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> twoLandingsOfThree()
{
    Trajectory lost = nothingObserved();
    lost.branch     = true;
    return resultOf(landingAt(-3.0, 0.0, 120.0),
                    {landingAt(0.0, 100.0, 110.0), landingAt(0.0, 300.0, 130.0), lost});
}

}  // namespace

// ----------------------------------------------------------------------------- what is refused

TEST(MonteCarloReportModel, RefusesAPageWithoutRoomBetweenTheMargins)
{
    const MonteCarloReportData data;
    for (const PageSize& page :
         {PageSize{.width = 72.0F, .height = 842.0F, .rotation = 0},
          PageSize{.width = 595.0F, .height = 72.0F, .rotation = 0},
          PageSize{
              .width = std::numeric_limits<float>::quiet_NaN(), .height = 842.0F, .rotation = 0},
          PageSize{
              .width = 595.0F, .height = std::numeric_limits<float>::infinity(), .rotation = 0}})
    {
        const Result<MonteCarloReportModel> model =
            MonteCarloReportModel::create(data, page, bundledReportMeasurer());
        ASSERT_FALSE(model.has_value());
        EXPECT_EQ(model.error().code, ErrorCode::INVALID_ARGUMENT);
    }
    EXPECT_TRUE(
        MonteCarloReportModel::create(
            data, PageSize{.width = 73.0F, .height = 73.0F, .rotation = 0}, bundledReportMeasurer())
            .has_value());
}

TEST(MonteCarloReportModel, RefusesAnEntryWithoutAResult)
{
    const MonteCarloReportData          data = dataOf(nullptr, "Never analysed");
    const Result<MonteCarloReportModel> model =
        MonteCarloReportModel::create(data, a4(), bundledReportMeasurer());
    ASSERT_FALSE(model.has_value());
    EXPECT_EQ(model.error().code, ErrorCode::INVALID_ARGUMENT);
    EXPECT_NE(model.error().message.find("Never analysed"), std::string::npos);
}

// ----------------------------------------------------------------------- the report's beginning

// writeToDocument() without an entry: the title and the paragraph, on the one page.
TEST(MonteCarloReportModel, WithoutEntriesItSaysThatThereAreNoResults)
{
    const MonteCarloReportModel model = modelOf({});
    EXPECT_EQ(model.pageSize(), a4());
    ASSERT_EQ(model.pages().size(), 1U);
    EXPECT_TRUE(model.charts().empty());
    const std::vector<Shown> shown = shownTexts(model);
    ASSERT_EQ(shown.size(), 2U);
    // The title: big and bold, its baseline the leading of 18 below the margin.
    EXPECT_EQ(shown[0].text, "Monte Carlo analysis report");
    EXPECT_EQ(shown[0].origin, (Point2D{36.0, 54.0}));
    EXPECT_EQ(shown[0].size, ReportTextStyle::kBigSize);
    EXPECT_TRUE(shown[0].bold);
    // The paragraph: normal, a leading of 13.5 below the title's spacing of 10.
    EXPECT_EQ(shown[1].text, "No Monte Carlo results were available for this report.");
    EXPECT_EQ(shown[1].origin, (Point2D{36.0, 77.5}));
    EXPECT_EQ(shown[1].size, ReportTextStyle::kNormalSize);
    EXPECT_FALSE(shown[1].bold);
}

// The omitted simulations are written before the entries are looked at: a report without an
// entry names them too, joined by ", ".
TEST(MonteCarloReportModel, TheOmittedSimulationsComeBeforeTheMissingResults)
{
    MonteCarloReportData data;
    data.omittedSimulations           = {"Simulation 1", "Windy day at the club field"};
    const MonteCarloReportModel model = modelOf(data);
    ASSERT_EQ(model.pages().size(), 1U);
    const std::vector<std::string> expected{
        "Monte Carlo analysis report", "Omitted simulations",
        "No valid cached results were available for: Simulation 1, Windy day at the club field.",
        "No Monte Carlo results were available for this report."};
    EXPECT_EQ(textsOf(model), expected);
    // The heading is big and bold as the title is.
    const Shown heading = shownOf(model, "Omitted simulations");
    EXPECT_EQ(heading.size, ReportTextStyle::kBigSize);
    EXPECT_TRUE(heading.bold);
}

// With entries the omitted simulations stand between the title and the first entry's heading.
TEST(MonteCarloReportModel, TheOmittedSimulationsStandBeforeTheFirstEntry)
{
    MonteCarloReportData data =
        dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()}));
    data.omittedSimulations              = {"Simulation 3"};
    const std::vector<std::string> texts = textsOf(modelOf(data));
    ASSERT_GE(texts.size(), 4U);
    EXPECT_EQ(texts[0], "Monte Carlo analysis report");
    EXPECT_EQ(texts[1], "Omitted simulations");
    EXPECT_EQ(texts[2], "No valid cached results were available for: Simulation 3.");
    EXPECT_EQ(texts[3], "Hand-made");
    EXPECT_FALSE(anyHolds(texts, "No Monte Carlo results"));
}

// writeToDocument(): startNewPage() before every entry but the first.
TEST(MonteCarloReportModel, EveryEntryButTheFirstStartsAPage)
{
    const auto result         = resultOf(nothingObserved(), {nothingObserved(), nothingObserved()});
    MonteCarloReportData data = dataOf(result, "First");
    data.entries.push_back(dataOf(result, "Second").entries.front());
    data.entries.push_back(dataOf(result, "Third").entries.front());
    const MonteCarloReportModel model = modelOf(data);
    ASSERT_EQ(model.pages().size(), 3U);
    EXPECT_EQ(shownOf(model, "First").page, 0U);
    EXPECT_EQ(shownOf(model, "Second").page, 1U);
    EXPECT_EQ(shownOf(model, "Third").page, 2U);
    // The title is the report's, not an entry's; an entry's heading is the first of its page.
    EXPECT_EQ(countOf(model, "Monte Carlo analysis report"), 1);
    EXPECT_EQ(textsOfPage(model, 1).front(), "Second");
    // At a page's top a heading's spacing before it does not count, as in iText.
    EXPECT_EQ(shownOf(model, "Second").origin, (Point2D{36.0, 54.0}));
}

// --------------------------------------------------------------------------------- the overview

// writeSimulationOverview(): the four pairs of the summary table. A label is bold with the
// leading of its size, 9, its value small with a leading of 6: the label's baseline is 3 points
// below its value's, as iText puts them.
TEST(MonteCarloReportModel, TheSummaryHoldsTheConfigurationTheSeedTheRunsAndTheRuntime)
{
    const MonteCarloReportModel model = modelOf(dataOf(
        resultOf(nothingObserved(), {nothingObserved(), nothingObserved(), nothingObserved()},
                 MonteCarloSettings::builder(-7), 1500)));
    // The configuration's label is wider than its column of an A4 page: two lines.
    EXPECT_EQ(countOf(model, "Flight"), 1);
    EXPECT_EQ(countOf(model, "configuration"), 1);
    EXPECT_EQ(valueOf(model, "Flight"), "Club field");
    EXPECT_EQ(valueOf(model, "Seed"), "-7");
    EXPECT_EQ(valueOf(model, "Dispersed runs"), "3");
    EXPECT_EQ(valueOf(model, "Analysis runtime"), "1.5 s");
    EXPECT_EQ(shownOf(model, "Seed").origin.y, shownOf(model, "-7").origin.y + 3.0);

    // The entry's heading, and the subheadings in the bold style.
    const Shown heading = shownOf(model, "Hand-made");
    EXPECT_EQ(heading.size, ReportTextStyle::kBigSize);
    EXPECT_TRUE(heading.bold);
    for (const std::string_view subheading : {"Input uncertainties", "Trajectory outcomes"})
    {
        const Shown shown = shownOf(model, subheading);
        EXPECT_EQ(shown.size, ReportTextStyle::kNormalSize);
        EXPECT_TRUE(shown.bold);
        EXPECT_EQ(shown.origin.x, 36.0);
    }
}

// The runtime is the elapsed milliseconds as seconds, to three decimals at most.
TEST(MonteCarloReportModel, TheRuntimeIsInSeconds)
{
    EXPECT_EQ(runtimeOf(0), "0 s");
    EXPECT_EQ(runtimeOf(4), "0.004 s");
    EXPECT_EQ(runtimeOf(12345), "12.345 s");
    EXPECT_EQ(runtimeOf(61000), "61 s");
}

// The uncertainties table: a header row, then a row per uncertainty in the parameters' order.
TEST(MonteCarloReportModel, TheUncertaintiesAreInTheParametersOrder)
{
    using enum MonteCarloParameter;
    // Given out of order: the settings keep them by parameter, as Java's EnumMap.
    const MonteCarloSettings::Builder builder =
        MonteCarloSettings::builder(1)
            .uncertainty(THRUST, MonteCarloDistribution::LOG_NORMAL, 0.035)
            .uncertainty(WIND_SPEED, MonteCarloDistribution::NORMAL, 1.25);
    const MonteCarloReportModel model = modelOf(
        dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()}, builder)));
    const std::vector<std::string> header{"Parameter", "Distribution", "Spread"};
    EXPECT_EQ(rowOf(model, "Parameter"), header);
    const std::vector<std::string> wind{"Wind speed", "Normal (1\xCF\x83)", "1.25 m/s"};
    EXPECT_EQ(rowOf(model, "Wind speed"), wind);
    const std::vector<std::string> thrust{"Motor thrust", "Log-normal (1\xCF\x83 of log)", "3.5%"};
    EXPECT_EQ(rowOf(model, "Motor thrust"), thrust);
    EXPECT_LT(shownOf(model, "Wind speed").origin.y, shownOf(model, "Motor thrust").origin.y);
    EXPECT_EQ(countOf(model, "All parameters were fixed at their nominal values."), 0);
    // A header cell is small and not bold.
    EXPECT_EQ(shownOf(model, "Parameter").size, ReportTextStyle::kSmallSize);
    EXPECT_FALSE(shownOf(model, "Parameter").bold);
}

// Without an uncertainty the table has one cell that says so, below its header.
TEST(MonteCarloReportModel, WithoutUncertaintiesTheTableSaysSo)
{
    const MonteCarloReportModel model =
        modelOf(dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()})));
    EXPECT_EQ(countOf(model, "Parameter"), 1);
    const std::vector<std::string> row{"All parameters were fixed at their nominal values."};
    EXPECT_EQ(rowOf(model, row.front()), row);
    EXPECT_GT(shownOf(model, row.front()).origin.y, shownOf(model, "Parameter").origin.y);
}

// formatSpread(): a relative parameter's spread in per cent; the wind speed's in the wind speed
// unit, an angle's in the angle unit, the axial CG's in the motor dimensions' unit, a delay's in
// the short time unit.
TEST(MonteCarloReportModel, ASpreadIsPrintedInItsParametersUnit)
{
    const DefaultUnitsGuard     units;
    const MonteCarloReportModel model = modelOf(
        dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()}, everySpread())));
    const std::string              degree{kDegree};
    const std::vector<std::string> expected{
        "1.25 m/s", "7.5" + degree, "2%", "1" + degree, "45" + degree, "1.5%", "4.5 mm",
        "10%",      "12.5%",        "5%", "0.25 s",     "20%",         "0.5 s"};
    EXPECT_EQ(spreadsOf(model), expected);
}

// The units are the default ones of their groups when the report is made.
TEST(MonteCarloReportModel, ASpreadFollowsTheDefaultUnits)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::WINDSPEED).setDefaultUnit("km/h"));
    ASSERT_TRUE(unitGroup(UnitGroupId::MOTOR_DIMENSIONS).setDefaultUnit("cm"));
    ASSERT_TRUE(unitGroup(UnitGroupId::ANGLE).setDefaultUnit("rad"));
    const MonteCarloReportModel model = modelOf(
        dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()}, everySpread())));
    const std::vector<std::string> spreads = spreadsOf(model);
    ASSERT_EQ(spreads.size(), 13U);
    EXPECT_EQ(spreads[0], "4.5 km/h");
    EXPECT_EQ(spreads[1], "0.131 rad");
    EXPECT_EQ(spreads[6], "0.45 cm");
    EXPECT_EQ(spreads[2], "2%");
}

// The outcomes table: per landing body its landing points, the runs without one and the run
// count; per flight branch the same for the largest count of values among its metrics.
TEST(MonteCarloReportModel, TheOutcomesCountTheLandingsAndTheMetricsValues)
{
    Trajectory noApogee                              = landingAt(0.0, 300.0);
    noApogee.metrics                                 = {{MonteCarloMetric::FLIGHT_TIME, 30.0}};
    Trajectory lost                                  = landingAt(0.0, 0.0, 90.0);
    lost.landing                                     = std::nullopt;
    lost.metrics[MonteCarloMetric::FLIGHT_TIME]      = 31.0;
    lost.boosterLost                                 = true;
    Trajectory apogeeToo                             = landingAt(0.0, 100.0);
    apogeeToo.metrics[MonteCarloMetric::FLIGHT_TIME] = 29.0;
    const MonteCarloReportModel model =
        modelOf(dataOf(resultOf(landingAt(0.0, 0.0), {apogeeToo, noApogee, lost})));

    const std::vector<std::string> header{"Flight branch or landing body", "Valid",
                                          "Failed or missing", "Total"};
    EXPECT_EQ(rowOf(model, header.front()), header);
    // The sustainer landed twice of three runs; the booster never.
    const std::vector<std::string> sustainer{"Sustainer - landing", "2", "1", "3"};
    EXPECT_EQ(rowOf(model, sustainer.front()), sustainer);
    const std::vector<std::string> booster{"Booster - landing", "0", "3", "3"};
    EXPECT_EQ(rowOf(model, booster.front()), booster);
    // The branch: two apogees, three flight times: the larger count.
    const std::vector<std::string> metrics{"Sustainer - flight metrics", "3", "0", "3"};
    EXPECT_EQ(rowOf(model, metrics.front()), metrics);
    // The bodies' rows come before the branches'.
    EXPECT_LT(shownOf(model, booster.front()).origin.y, shownOf(model, metrics.front()).origin.y);
}

// ------------------------------------------------------------------------- the landing sections

// writeLandingSections(): a landing body without a landing point has its page, with the heading
// and the paragraph, and no chart.
TEST(MonteCarloReportModel, ALandingBodyWithoutALandingHasItsPageAndNoChart)
{
    Trajectory lost                   = nothingObserved();
    lost.boosterLost                  = true;
    const MonteCarloReportModel model = modelOf(dataOf(resultOf(lost, {lost, lost})));
    ASSERT_EQ(model.pages().size(), 2U);
    const std::vector<std::string> page{"Landing dispersion - Booster",
                                        "No dispersed run produced a landing for this body."};
    EXPECT_EQ(textsOfPage(model, 1), page);
    EXPECT_TRUE(model.charts().empty());
    EXPECT_TRUE(chartReferences(model).empty());
    // The heading: the leading of 18 below the margin (its spacing before it does not count at
    // a page's top); the paragraph the heading's spacing of 6 and its own leading of 13.5 below.
    EXPECT_EQ(shownOf(model, page[0]).origin, (Point2D{36.0, 54.0}));
    EXPECT_EQ(shownOf(model, page[1]).origin, (Point2D{36.0, 73.5}));
}

// addLandingStatistics(): the twelve pairs, in the default distance unit, the bearings in
// degrees.
TEST(MonteCarloReportModel, TheLandingStatisticsAreTheDispersionStatistics)
{
    const DefaultUnitsGuard                       units;
    const std::shared_ptr<const MonteCarloResult> result = twoLandingsOfThree();
    const MonteCarloReportModel                   model  = modelOf(dataOf(result));
    const std::vector<LandingPoint>               points = result->getLandingPoints(kSustainerId);
    ASSERT_EQ(points.size(), 2U);
    const DispersionStatistics statistics = DispersionStatistics::from(points);
    const std::string          degree{kDegree};

    ASSERT_GE(model.pages().size(), 2U);
    EXPECT_EQ(textsOfPage(model, 1).front(), "Landing dispersion - Sustainer");
    EXPECT_EQ(valueOf(model, "Valid landing runs"), "2 / 3");
    // The mean of (0, 100) and (0, 300) is 200 m north of the pad.
    EXPECT_EQ(valueOf(model, "Mean range from launch"), "200 m");
    EXPECT_EQ(valueOf(model, "Mean bearing"), "0" + degree);
    EXPECT_EQ(valueOf(model, "R50"), number(statistics.getContainmentRadius(0.50)) + " m");
    EXPECT_EQ(valueOf(model, "R90"), number(statistics.getContainmentRadius(0.90)) + " m");
    EXPECT_EQ(valueOf(model, "R95"), number(statistics.getContainmentRadius(0.95)) + " m");
    // The nominal landing, 3 m west of the pad: atan2 gives -90 degrees, the report 270.
    EXPECT_EQ(valueOf(model, "Nominal range from"), "3 m");
    EXPECT_EQ(valueOf(model, "Nominal bearing"), "270" + degree);
    EXPECT_EQ(valueOf(model, ellipseLabel(1)), ellipseAxes(statistics, 1));
    EXPECT_EQ(valueOf(model, ellipseLabel(2)), ellipseAxes(statistics, 2));
    EXPECT_EQ(valueOf(model, ellipseLabel(3)), ellipseAxes(statistics, 3));
    EXPECT_EQ(ellipseAxes(statistics, 1),
              number(200.0 * std::numbers::sqrt2) + " m " + std::string(kTimes) + " 0 m");
    EXPECT_EQ(valueOf(model, "Major-axis bearing"),
              number(statistics.getMajorAxisBearing() * 180.0 / std::numbers::pi) + degree);
}

// The distances follow the default distance unit.
TEST(MonteCarloReportModel, TheLandingStatisticsFollowTheDefaultDistanceUnit)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("km"));
    const MonteCarloReportModel model = modelOf(dataOf(twoLandingsOfThree()));
    EXPECT_EQ(valueOf(model, "Mean range from launch"), "0.2 km");
    EXPECT_EQ(valueOf(model, "Nominal range from"), "0.003 km");
}

// The nominal range and bearing are "-" when the nominal trajectory has no landing point of the
// body, and when it failed for the body though it has a point.
TEST(MonteCarloReportModel, WithoutANominalLandingTheNominalValuesAreDashes)
{
    Trajectory failed  = landingAt(5.0, 5.0);
    failed.bodyFailure = "The nominal trajectory did not land.";
    for (const Trajectory& nominal : {nothingObserved(), failed})
    {
        const MonteCarloReportModel model =
            modelOf(dataOf(resultOf(nominal, {landingAt(0.0, 100.0), landingAt(0.0, 300.0)})));
        EXPECT_EQ(valueOf(model, "Valid landing runs"), "2 / 2");
        EXPECT_EQ(valueOf(model, "Nominal range from"), "-");
        EXPECT_EQ(valueOf(model, "Nominal bearing"), "-");
    }
}

// bearingDegrees(): the nominal bearing is brought into 0 to 360 degrees.
TEST(MonteCarloReportModel, TheNominalBearingIsBetween0And360Degrees)
{
    const std::string degree{kDegree};
    EXPECT_EQ(bearingOf(0.0, 10.0), "0" + degree);
    EXPECT_EQ(bearingOf(10.0, 0.0), "90" + degree);
    EXPECT_EQ(bearingOf(0.0, -10.0), "180" + degree);
    EXPECT_EQ(bearingOf(-10.0, 0.0), "270" + degree);
    EXPECT_EQ(bearingOf(-10.0, -10.0), "225" + degree);
    EXPECT_EQ(bearingOf(-10.0, 10.0), "315" + degree);
}

// addChart(): the landing chart's place, OpenRocket's image of 1400 by 820 pixels fitted into
// 520 by 430 points, centred between the margins.
TEST(MonteCarloReportModel, TheLandingChartIsCentredBelowItsTable)
{
    const MonteCarloReportModel  model = modelOf(dataOf(twoLandingsOfThree()));
    const std::vector<PrintItem> items = chartItemsOf(model.pages()[1]);
    ASSERT_EQ(items.size(), 1U);
    const auto [width, height, scale] = MonteCarloReportModel::chartSize();
    EXPECT_EQ(width, 520.0F);
    EXPECT_FLOAT_EQ(height, 304.57143F);
    EXPECT_FLOAT_EQ(scale, 520.0F / 1400.0F);
    EXPECT_EQ(items.front().bounds().width, static_cast<double>(width));
    EXPECT_EQ(items.front().bounds().height, static_cast<double>(height));
    EXPECT_EQ(items.front().bounds().x, (595.0 - 520.0) / 2.0);
    // Below the last row of the statistics table.
    EXPECT_GT(items.front().bounds().y, shownOf(model, "Major-axis bearing").origin.y);
    ASSERT_FALSE(model.charts().empty());
    const MonteCarloReportChart landing{.kind   = MonteCarloReportChart::Kind::LANDING,
                                        .entry  = 0,
                                        .id     = std::string(kSustainerId),
                                        .metric = MonteCarloMetric::APOGEE_ALTITUDE};
    EXPECT_EQ(model.charts()[static_cast<std::size_t>(items.front().reference())], landing);
}

// -------------------------------------------------------------------------- the metric sections

// addMetricSummary(): a row per metric that has a value, in the metrics' order: its label and
// unit, the nominal value, the statistics and the count of values.
TEST(MonteCarloReportModel, TheMetricsTableHasARowPerMetricWithValues)
{
    const DefaultUnitsGuard units;
    Trajectory              noValue = flightOf(100.0, 33.0);
    noValue.metrics.erase(MonteCarloMetric::APOGEE_ALTITUDE);
    const std::shared_ptr<const MonteCarloResult> result =
        resultOf(flightOf(101.5, 30.0), {flightOf(100.0, 29.0), flightOf(103.25, 31.0), noValue});
    const MonteCarloReportModel model = modelOf(dataOf(result));

    const std::size_t              page = shownOf(model, "Flight metrics - Sustainer").page;
    const std::vector<std::string> header{"Metric",    "Nominal", "Mean", "Median",
                                          "Std. dev.", "P5",      "P95",  "Valid runs"};
    EXPECT_EQ(rowOf(model, "Metric"), header);
    EXPECT_EQ(shownOf(model, "Metric").page, page);

    const MetricStatistics apogee = MetricStatistics::from(
        result->getMetricValues(kSustainerId, MonteCarloMetric::APOGEE_ALTITUDE));
    const std::vector<std::string> apogeeRow{"Apogee (m)",
                                             "101.5",
                                             number(apogee.getMean()),
                                             number(apogee.getMedian()),
                                             number(apogee.getStandardDeviation()),
                                             number(apogee.getQuantile(0.05)),
                                             number(apogee.getQuantile(0.95)),
                                             "2 / 3"};
    EXPECT_EQ(rowOf(model, "Apogee (m)"), apogeeRow);
    EXPECT_EQ(apogeeRow[2], "101.625");
    // The quantiles are nearest ranks: of 29, 31 and 33 the first and the last.
    const std::vector<std::string> timeRow{
        "Flight time (s)", "30", "31", "31", "2", "29", "33", "3 / 3"};
    EXPECT_EQ(rowOf(model, "Flight time (s)"), timeRow);
    // The metrics without a value have no row.
    const std::vector<std::string> texts = textsOf(model);
    EXPECT_FALSE(anyHolds(texts, "Maximum velocity"));
    EXPECT_FALSE(anyHolds(texts, "Landing velocity"));
    EXPECT_EQ(countOf(model, "No flight metric available"), 0);
}

// formatValue(): "-" for a nominal value that is not there: the nominal trajectory has no result
// of the branch, none of the metric, or one that is not a number.
TEST(MonteCarloReportModel, AMetricWithoutANominalValueHasADash)
{
    Trajectory noMetric = landingAt(0.0, 0.0);
    noMetric.metrics.clear();
    Trajectory noBranch = landingAt(0.0, 0.0);
    noBranch.branch     = false;
    for (const Trajectory& nominal : {noMetric, noBranch, landingAt(0.0, 0.0, kNaN)})
    {
        // The mean and the median of 80 and 90, their standard deviation and nearest ranks.
        EXPECT_EQ(apogeeRowWithTheNominal(nominal),
                  (std::vector<std::string>{"Apogee (m)", "-", "85", "85", "7.071", "80", "90",
                                            "2 / 2"}));
    }
}

// A metric is in the default unit of its unit group, which its label names.
TEST(MonteCarloReportModel, AMetricFollowsItsUnitGroupsDefaultUnit)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("km"));
    const MonteCarloReportModel model =
        modelOf(dataOf(resultOf(landingAt(0.0, 0.0, 1500.0),
                                {landingAt(0.0, 100.0, 1000.0), landingAt(0.0, 300.0, 2000.0)})));
    const std::vector<std::string> row = rowOf(model, "Apogee (km)");
    ASSERT_EQ(row.size(), 8U);
    EXPECT_EQ(row[1], "1.5");
    EXPECT_EQ(row[2], "1.5");
}

// Kept as OpenRocket has it: a metric without a unit keeps the parentheses of its label. The
// Mach number's unit is the coefficients', whose name is a zero width space, which is not
// printed (ReportParagraph, as iText).
TEST(MonteCarloReportModel, AMetricWithoutAUnitKeepsItsParentheses)
{
    Trajectory supersonic                              = landingAt(0.0, 100.0);
    supersonic.metrics[MonteCarloMetric::MAXIMUM_MACH] = 1.2346;
    const MonteCarloReportModel model =
        modelOf(dataOf(resultOf(supersonic, {supersonic, supersonic})));
    const std::vector<std::string> row = rowOf(model, "Maximum Mach number ()");
    ASSERT_EQ(row.size(), 8U);
    EXPECT_EQ(row[1], "1.235");
    EXPECT_EQ(row[7], "2 / 2");
}

// addMetricChartPair(): each metric with values has a page of its own with its histogram above
// its box plot: OpenRocket's one image of 1400 by 1664 pixels (two charts of 820, 24 apart)
// fitted into 520 by 680 points, centred, half the leading below the page's top margin.
TEST(MonteCarloReportModel, AMetricsTwoChartsStandOnAPageOfTheirOwn)
{
    Trajectory flight                             = landingAt(0.0, 100.0);
    flight.metrics[MonteCarloMetric::FLIGHT_TIME] = 30.0;
    const MonteCarloReportModel model = modelOf(dataOf(resultOf(flight, {flight, flight})));
    // The overview, the landing section, the metrics table, a page for each of the two metrics.
    ASSERT_EQ(model.pages().size(), 5U);
    EXPECT_EQ(chartPairPages(model), 2U);
    const auto [pairWidth, pairHeight, pairScale] = MonteCarloReportModel::chartPairSize();
    EXPECT_EQ(pairWidth, 520.0F);
    EXPECT_FLOAT_EQ(pairHeight, 618.05714F);
    EXPECT_FLOAT_EQ(pairScale, 520.0F / 1400.0F);
    const ChartPair first = chartPairOf(model, 3);
    ASSERT_TRUE(first.alone);
    EXPECT_EQ(first.histogram.x, 37.5);
    EXPECT_EQ(first.histogram.y, 45.0);
    EXPECT_EQ(first.histogram.width, 520.0);
    EXPECT_NEAR(first.histogram.height, 820.0 * 520.0 / 1400.0, 1e-4);
    EXPECT_EQ(first.boxPlot.x, first.histogram.x);
    EXPECT_EQ(first.boxPlot.width, first.histogram.width);
    EXPECT_EQ(first.boxPlot.height, first.histogram.height);
    // The box plot begins 844 pixels below the histogram's top and ends at the pair's foot.
    EXPECT_NEAR(first.boxPlot.y - first.histogram.y, 844.0 * 520.0 / 1400.0, 1e-4);
    EXPECT_NEAR(first.boxPlot.y + first.boxPlot.height - first.histogram.y,
                static_cast<double>(pairHeight), 1e-4);
    EXPECT_EQ(first.boxPlotReference, first.histogramReference + 1);
    // The second metric's pair stands at the same place of its page.
    const ChartPair second = chartPairOf(model, 4);
    ASSERT_TRUE(second.alone);
    EXPECT_EQ(second.histogram, first.histogram);
    EXPECT_EQ(second.boxPlot, first.boxPlot);
    EXPECT_EQ(second.histogramReference, first.boxPlotReference + 1);
    EXPECT_EQ(second.boxPlotReference, second.histogramReference + 1);
}

// charts(): the report's charts in its order, each the reference of exactly one CHART item, the
// items in the same order: per entry the landing bodies' charts (of those with a landing), then
// per flight branch and metric with a value the histogram and the box plot.
TEST(MonteCarloReportModel, TheChartsAreTheBoxesReferencesInTheReportsOrder)
{
    Trajectory flight                             = landingAt(0.0, 100.0);
    flight.metrics[MonteCarloMetric::FLIGHT_TIME] = 30.0;
    flight.boosterLost                            = true;
    MonteCarloReportData data = dataOf(resultOf(flight, {flight, flight}), "First");
    data.entries.push_back(
        dataOf(resultOf(landingAt(1.0, 1.0), {landingAt(0.0, 100.0), landingAt(0.0, 300.0)}),
               "Second")
            .entries.front());
    const MonteCarloReportModel model = modelOf(data);

    using Kind = MonteCarloReportChart::Kind;
    const std::string                        sustainer{kSustainerId};
    const std::vector<MonteCarloReportChart> expected{
        // The first entry: the sustainer's landings (the booster has none), then its two metrics.
        {.kind   = Kind::LANDING,
         .entry  = 0,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
        {.kind   = Kind::HISTOGRAM,
         .entry  = 0,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
        {.kind   = Kind::BOX_PLOT,
         .entry  = 0,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
        {.kind   = Kind::HISTOGRAM,
         .entry  = 0,
         .id     = sustainer,
         .metric = MonteCarloMetric::FLIGHT_TIME},
        {.kind   = Kind::BOX_PLOT,
         .entry  = 0,
         .id     = sustainer,
         .metric = MonteCarloMetric::FLIGHT_TIME},
        // The second entry.
        {.kind   = Kind::LANDING,
         .entry  = 1,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
        {.kind   = Kind::HISTOGRAM,
         .entry  = 1,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
        {.kind   = Kind::BOX_PLOT,
         .entry  = 1,
         .id     = sustainer,
         .metric = MonteCarloMetric::APOGEE_ALTITUDE},
    };
    const std::span<const MonteCarloReportChart> charts = model.charts();
    EXPECT_EQ(std::vector<MonteCarloReportChart>(charts.begin(), charts.end()), expected);
    const std::vector<int> references{0, 1, 2, 3, 4, 5, 6, 7};
    EXPECT_EQ(chartReferences(model), references);
    EXPECT_EQ(chartPairPages(model), 3U);
}

// ------------------------------------------------------------------------ the three fixed bugs

// OpenRocket bug (to be numbered): A table without a body row is not printed
// A result in which no trajectory gave a landing body or a flight branch: OpenRocket's outcomes
// table is its header row alone, of which iText prints nothing, so the subheading stands over
// nothing. QtRocket's has one row that says so.
TEST(MonteCarloReportModel, AnOutcomesTableWithoutARowSaysSo)
{
    const MonteCarloReportModel model =
        modelOf(dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()})));
    ASSERT_EQ(model.pages().size(), 1U);
    const Shown subheading = shownOf(model, "Trajectory outcomes");
    const Shown header     = shownOf(model, "Flight branch or landing body");
    const Shown row        = shownOf(model, "No landing body or flight branch was observed.");
    EXPECT_LT(subheading.origin.y, header.origin.y);
    EXPECT_LT(header.origin.y, row.origin.y);
    const std::vector<std::string> headers{"Flight branch or landing body", "Valid",
                                           "Failed or missing", "Total"};
    EXPECT_EQ(rowOf(model, headers.front()), headers);
    // The one cell is over the table's four columns: alone on its line, at the table's left.
    const std::vector<std::string> alone{row.text};
    EXPECT_EQ(rowOf(model, row.text), alone);
    EXPECT_EQ(row.origin.x, 39.0);
    EXPECT_EQ(row.size, ReportTextStyle::kSmallSize);
    // A table with a row has no such cell.
    EXPECT_EQ(countOf(modelOf(dataOf(twoLandingsOfThree())), row.text), 0);
}

// OpenRocket bug (to be numbered): A table without a body row is not printed
// A flight branch none of whose metrics has a value: OpenRocket's metrics table is its header
// row alone, and the branch's page holds its heading and nothing else. QtRocket's has one row
// that says so, and the branch has no chart.
TEST(MonteCarloReportModel, AMetricsTableWithoutARowSaysSo)
{
    Trajectory noValues               = nothingObserved();
    noValues.branch                   = true;
    const MonteCarloReportModel model = modelOf(dataOf(resultOf(noValues, {noValues, noValues})));
    ASSERT_EQ(model.pages().size(), 2U);
    const std::vector<std::string> page{"Flight metrics - Sustainer",
                                        "Metric",
                                        "Nominal",
                                        "Mean",
                                        "Median",
                                        "Std. dev.",
                                        "P5",
                                        "P95",
                                        "Valid runs",
                                        "No flight metric available"};
    EXPECT_EQ(textsOfPage(model, 1), page);
    const Shown row = shownOf(model, "No flight metric available");
    EXPECT_EQ(row.origin.x, 39.0);
    EXPECT_GT(row.origin.y, shownOf(model, "Metric").origin.y);
    EXPECT_TRUE(model.charts().empty());
    // The outcomes table has the branch's row: it is not the table without one.
    const std::vector<std::string> outcome{"Sustainer - flight metrics", "0", "2", "2"};
    EXPECT_EQ(rowOf(model, outcome.front()), outcome);
    EXPECT_EQ(countOf(model, "No landing body or flight branch was observed."), 0);
}

// The fix's texts are the caller's, as every other.
TEST(MonteCarloReportModel, TheRowsOfTheTablesWithoutOneAreTheTextsGiven)
{
    MonteCarloReportTexts texts;
    texts.noOutcome = "Nichts beobachtet.";
    EXPECT_EQ(
        countOf(modelOf(dataOf(resultOf(nothingObserved(), {nothingObserved(), nothingObserved()})),
                        a4(), texts),
                "Nichts beobachtet."),
        1);
}

// OpenRocket bug (to be numbered): The report's numbers follow the JVM's locale
// OpenRocket's numbers take the decimal separator of the JVM's default locale ("1,5 s" under a
// German one). QtRocket's have a point whatever the process's locale is.
TEST(MonteCarloReportModel, TheNumbersHaveAPointInEveryLocale)
{
    const DefaultUnitsGuard        units;
    const CommaDecimalGlobalLocale german;
    const Trajectory               flight = landingAt(0.0, 100.5, 1234.5);
    const MonteCarloReportModel    model  = modelOf(
        dataOf(resultOf(landingAt(0.0, 2.5, 1234.5), {flight, flight},
                        MonteCarloSettings::builder(1).uncertainty(
                            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 1.25),
                        1500)));
    EXPECT_EQ(valueOf(model, "Analysis runtime"), "1.5 s");
    EXPECT_EQ(rowOf(model, "Wind speed").back(), "1.25 m/s");
    EXPECT_EQ(valueOf(model, "Mean range from launch"), "100.5 m");
    EXPECT_EQ(valueOf(model, "Nominal range from"), "2.5 m");
    // No grouping either: "0.###" has none.
    const std::vector<std::string> row = rowOf(model, "Apogee (m)");
    ASSERT_EQ(row.size(), 8U);
    EXPECT_EQ(row[1], "1234.5");
    EXPECT_FALSE(anyHolds(textsOf(model), ","));
}

// OpenRocket bug (to be numbered): Degrees are printed two ways in one report
// OpenRocket's format() puts a blank before every unit's name: an angle's spread is "5 " and the
// degree sign, the bearings of the same report "5" and the sign. QtRocket puts the blank only
// where the unit has one (Unit::hasSpace()): no text of the report has a blank before the sign.
TEST(MonteCarloReportModel, DegreesHaveNoBlankBeforeTheirSign)
{
    const DefaultUnitsGuard     units;
    const std::string           degree{kDegree};
    const MonteCarloReportModel model = modelOf(dataOf(resultOf(
        landingAt(10.0, 0.0), {landingAt(0.0, 100.0), landingAt(0.0, 300.0)},
        MonteCarloSettings::builder(1234)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         5.0 * std::numbers::pi / 180.0)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 2.0))));
    EXPECT_EQ(rowOf(model, "Wind direction").back(), "5" + degree);
    EXPECT_EQ(valueOf(model, "Nominal bearing"), "90" + degree);
    EXPECT_FALSE(anyHolds(textsOf(model), " " + degree));
    // A unit with a blank keeps it.
    EXPECT_EQ(rowOf(model, "Wind speed").back(), "2 m/s");
    EXPECT_EQ(valueOf(model, "Nominal range from"), "10 m");
}

// ------------------------------------------------------------------------------------ the texts

// Every text is the caller's: the GUI gives its translations.
TEST(MonteCarloReportModel, UsesTheTextsItIsGiven)
{
    MonteCarloReportTexts texts;
    texts.title                                                       = "Bericht";
    texts.landingTitle                                                = "Landung: %1";
    texts.metricsTitle                                                = "Flugwerte: %1";
    texts.columnMean                                                  = "Mittel";
    texts.metricLabels.at(ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = "Gipfel";
    texts.parameterNames.at(ordinal(MonteCarloParameter::WIND_SPEED)) = "Wind";
    texts.distributionNames.at(0)                                     = "Normal";
    const MonteCarloReportModel model                                 = modelOf(
        dataOf(resultOf(landingAt(0.0, 0.0), {landingAt(0.0, 100.0), landingAt(0.0, 300.0)},
                        MonteCarloSettings::builder(1).uncertainty(
                            MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 1.0))),
        a4(), texts);
    for (const std::string_view text :
         {"Bericht", "Landung: Sustainer", "Flugwerte: Sustainer", "Mittel", "Gipfel (m)", "Wind"})
    {
        EXPECT_EQ(countOf(model, text), 1) << text;
    }
    const std::vector<std::string> wind{"Wind", "Normal", "1 m/s"};
    EXPECT_EQ(rowOf(model, "Wind"), wind);
    EXPECT_EQ(countOf(model, "Monte Carlo analysis report"), 0);
}

// The report is laid out on the page it is given: a wider page has wider columns, and the
// charts keep their size and stay centred.
TEST(MonteCarloReportModel, IsLaidOutOnThePageGiven)
{
    const PageSize              a3    = QtRocket::paperPageSize(PaperSize::A3);
    const MonteCarloReportModel model = modelOf(dataOf(twoLandingsOfThree()), a3);
    EXPECT_EQ(model.pageSize(), a3);
    // The configuration's label fits its column on A3: one line.
    EXPECT_EQ(countOf(model, "Flight configuration"), 1);
    const std::vector<PrintItem> items = chartItemsOf(model.pages()[1]);
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(items.front().bounds().width, 520.0);
    EXPECT_EQ(items.front().bounds().x, (static_cast<double>(a3.width) - 520.0) / 2.0);
}

// ============================================================ MonteCarloReportModelThreading

// Port of MonteCarloReportTest.writesConfigurationLandingAndMetricSections (swing
// gui/print/MonteCarloReportTest.java), the model's part: the Estes Alpha III of TestRockets in
// the simulation "Report simulation" of TEST_FCID_0, two runs of the seed 1234 with the wind
// direction uniform within 5 degrees, flown here by QtRocket through MonteCarloAnalysis::runOn()
// (its own samples, so structure only: OpenRocket's own flight of this scenario is the golden
// family monte-carlo-report's case junit-a4), and the report on A4.
//
// Java reads the PDF back: at least 8 pages, the five texts, and more than 50 000 bytes ("charts
// should be embedded in the report"). Here the pages and the texts are the model's, and in place
// of the PDF's size every metric with values has its page with the two charts' boxes. The
// assertions on the PDF itself (its page count and its size) are run 3's, where the GUI writes
// the PDF; the three on the box plot chart (a CategoryPlot, horizontal, with a
// BoxAndWhiskerRenderer) are those of the charts' models, which come after this model.
//
// A suite of threads (ctest TIMEOUT, QTROCKET_THREADED_SUITES): three trajectories on a runner.
TEST(MonteCarloReportModelThreading, WritesConfigurationLandingAndMetricSections)
{
    const TestEstesAlphaIII alpha;
    Simulation              simulation(*alpha.rocket);
    simulation.setName("Report simulation");
    simulation.setFlightConfigurationId(testFcid(0));
    const Result<MonteCarloSettings> settings =
        MonteCarloSettings::builder(1234)
            .runCount(2)
            .uncertainty(MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::UNIFORM,
                         5.0 * std::numbers::pi / 180.0)
            .build();
    ASSERT_TRUE(settings.has_value()) << settings.error().toString();
    simulation.setLandingDispersionSettings(*settings);

    Result<MonteCarloAnalysis> analysis = MonteCarloAnalysis::create(simulation, *settings);
    ASSERT_TRUE(analysis.has_value()) << analysis.error().toString();
    SimulationRunner         runner(2);
    Result<MonteCarloResult> flown = analysis->runOn(runner);
    ASSERT_TRUE(flown.has_value()) << flown.error().toString();
    const auto result = std::make_shared<const MonteCarloResult>(std::move(*flown));

    const InMemoryPreferences preferences;
    MonteCarloReportData      data;
    data.entries.push_back(MonteCarloReportData::entryOf(simulation, preferences, result));
    const Result<MonteCarloReportModel> model =
        MonteCarloReportModel::create(data, a4(), bundledReportMeasurer());
    ASSERT_TRUE(model.has_value()) << model.error().toString();

    // "the report should include a combined histogram and box-plot page for each metric"
    EXPECT_GE(model->pages().size(), 8U);
    const std::vector<std::string> texts = textsOf(*model);
    EXPECT_TRUE(anyHolds(texts, "Monte Carlo analysis report"));
    EXPECT_TRUE(anyHolds(texts, "Report simulation"));
    EXPECT_TRUE(anyHolds(texts, "Input uncertainties"));
    EXPECT_TRUE(anyHolds(texts, "Landing dispersion"));
    EXPECT_TRUE(anyHolds(texts, "Flight metrics"));
    // "charts should be embedded in the report"
    const std::size_t metrics = metricsWithValues(*result);
    EXPECT_GE(metrics, 6U);
    EXPECT_EQ(chartPairPages(*model), metrics);
    EXPECT_EQ(model->charts().size(), result->getLandingBodies().size() + (2 * metrics));
    EXPECT_EQ(chartReferences(*model).size(), model->charts().size());
}
