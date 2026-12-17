#include "QtRocket/plot/LandingDispersionPlotModel.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/MonteCarloChartText.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

// The landing-dispersion chart's model (OpenRocket's LandingDispersionResultsDialog, its chart
// parts). Ports LandingDispersionResultsDialogTest's five model tests (its widget tests are run
// 4's), then QtRocket's own checks of the series, the texts, the tool tips and the fit;
// monte_carlo_charts_probe_tests.cpp compares whole charts with OpenRocket's.

namespace
{

using QtRocket::BugError;
using QtRocket::DispersionStatistics;
using QtRocket::LandingBody;
using QtRocket::LandingBodyFailure;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloChartText;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::Unit;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using Input      = LandingDispersionPlotModel::Input;
using Point      = LandingDispersionPlotModel::Point;
using SeriesKind = LandingDispersionPlotModel::SeriesKind;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] const Unit& metres()
{
    return unitGroup(UnitGroupId::DISTANCE).getSIUnit();
}

[[nodiscard]] const Unit& feet()
{
    const Unit* unit = unitGroup(UnitGroupId::DISTANCE).getUnit("ft");
    if (unit == nullptr)
    {
        ADD_FAILURE() << "no unit ft";
        return metres();
    }
    return *unit;
}

/// The input of the body "Main" with @p points (east, north pairs) and @p nominal.
[[nodiscard]] Input mainInput(const std::vector<std::pair<double, double>>& points,
                              std::optional<LandingPoint>                   nominal = std::nullopt)
{
    Input input{.body           = LandingBody("main", 0, "Main"),
                .points         = {},
                .nominal        = std::move(nominal),
                .runCount       = 20,
                .seed           = 7,
                .simulationName = "Alpha III"};
    for (const auto& [east, north] : points)
    {
        input.points.emplace_back("main", 0, "Main", east, north);
    }
    return input;
}

/// The points of the series @p kind.
[[nodiscard]] const std::vector<Point>& pointsOf(const LandingDispersionPlotModel& model,
                                                 SeriesKind                        kind)
{
    return model.series(kind).points;
}

/// Whether @p model has OpenRocket's seven series, by their English names, in their order, each
/// in the legend.
[[nodiscard]] testing::AssertionResult hasTheSevenSeriesInTheLegend(
    const LandingDispersionPlotModel& model)
{
    const std::vector<std::string> names{"Dispersed landings",
                                         "Nominal landing",
                                         "Mean landing",
                                         "Launch pad",
                                         "1\xCF\x83 covariance ellipse",
                                         "2\xCF\x83 covariance ellipse",
                                         "3\xCF\x83 covariance ellipse"};
    if (model.series().size() != names.size())
    {
        return testing::AssertionFailure() << model.series().size() << " series";
    }
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        const LandingDispersionPlotModel::Series& series = model.series().at(i);
        if (series.name != names.at(i) || series.kind != static_cast<SeriesKind>(i) ||
            !series.visibleInLegend)
        {
            return testing::AssertionFailure() << "series " << i << ": " << series.name;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether the series @p kind of @p model is empty and out of the legend.
[[nodiscard]] testing::AssertionResult isEmptyAndOutOfTheLegend(
    const LandingDispersionPlotModel& model, SeriesKind kind)
{
    const LandingDispersionPlotModel::Series& series = model.series(kind);
    if (!series.points.empty() || series.visibleInLegend)
    {
        return testing::AssertionFailure() << series.name << ": " << series.points.size()
                                           << " points, legend " << series.visibleInLegend;
    }
    return testing::AssertionSuccess();
}

/// The largest east coordinate of @p points, at least 0.
[[nodiscard]] double largestEastOf(const std::vector<Point>& points)
{
    double largest = 0.0;
    for (const Point& point : points)
    {
        largest = std::max(largest, point.x);
    }
    return largest;
}

// ===================================================================== OpenRocket's own tests

// Port of LandingDispersionResultsDialogTest.testPlotExportScalesUpToAUsableResolution.
TEST(LandingDispersionPlotModel, PlotExportScalesUpToAUsableResolution)
{
    EXPECT_EQ(LandingDispersionPlotModel::exportScale(540), 5);
    EXPECT_EQ(LandingDispersionPlotModel::exportScale(900), 3);
    EXPECT_GE(540 * LandingDispersionPlotModel::exportScale(540), 2400);
    EXPECT_GE(900 * LandingDispersionPlotModel::exportScale(900), 2400);

    // A very wide panel is already sharp enough, but never drops below supersampling.
    EXPECT_EQ(LandingDispersionPlotModel::exportScale(3000), 2);
    // A tiny or unrealised panel must not produce a degenerate scale.
    EXPECT_EQ(LandingDispersionPlotModel::exportScale(0), 6);
    EXPECT_EQ(LandingDispersionPlotModel::exportScale(100), 6);
}

// Port of LandingDispersionResultsDialogTest.testChartSubtitleIsEmptyWithoutALandingBody (Java:
// chartSubtitle(null, 0, settings) of 500 runs and seed 24680).
TEST(LandingDispersionPlotModel, ChartSubtitleIsEmptyWithoutALandingBody)
{
    const Input                      input{.body           = std::nullopt,
                                           .points         = {},
                                           .nominal        = std::nullopt,
                                           .runCount       = 500,
                                           .seed           = 24680,
                                           .simulationName = "Simulation"};
    const LandingDispersionPlotModel model(input, metres());
    EXPECT_EQ(model.subtitle(), "");
}

// Port of LandingDispersionResultsDialogTest.testChartTitleAndSubtitleTemplatesIdentifyTheAnalysis
// (Java formats the bundle's texts: here the model's English texts, through fill()).
TEST(LandingDispersionPlotModel, ChartTitleAndSubtitleTemplatesIdentifyTheAnalysis)
{
    const LandingDispersionPlotModel::Texts texts;

    const std::array<std::string_view, 1> titleArguments{"Alpha III"};
    const std::string title = MonteCarloChartText::fill(texts.title, titleArguments);
    EXPECT_NE(title.find("Alpha III"), std::string::npos) << title;

    const std::array<std::string_view, 4> subtitleArguments{"Sustainer", "487", "500", "24680"};
    const std::string subtitle = MonteCarloChartText::fill(texts.subtitle, subtitleArguments);
    EXPECT_NE(subtitle.find("Sustainer"), std::string::npos) << subtitle;
    EXPECT_NE(subtitle.find("487"), std::string::npos) << subtitle;
    EXPECT_NE(subtitle.find("500"), std::string::npos) << subtitle;
    EXPECT_NE(subtitle.find("24680"), std::string::npos) << subtitle;
}

// Port of LandingDispersionResultsDialogTest.testPlotExportFileNameIsSafe.
TEST(LandingDispersionPlotModel, PlotExportFileNameIsSafe)
{
    EXPECT_EQ(LandingDispersionPlotModel::safeFileName("Simulation 1-Main/body-dispersion"),
              "Simulation-1-Main-body-dispersion");
}

// Port of LandingDispersionResultsDialogTest.testEllipseSeriesPreservesPerimeterOrder (Java's
// series is not auto-sorted: the model's ellipses keep the polyline's order).
TEST(LandingDispersionPlotModel, EllipseSeriesPreservesPerimeterOrder)
{
    const std::vector<LandingPoint> points{
        LandingPoint(0, "Body", -4, 0), LandingPoint(0, "Body", 4, 0),
        LandingPoint(0, "Body", 0, -1), LandingPoint(0, "Body", 0, 1)};
    const DispersionStatistics statistics = DispersionStatistics::from(points);

    const std::vector<Point> series =
        LandingDispersionPlotModel::ellipsePolyline(statistics, 1, metres());

    ASSERT_EQ(series.size(), 97U);
    EXPECT_NEAR(series.at(0).x, series.at(96).x, 1.0e-12);
    EXPECT_NEAR(series.at(0).y, series.at(96).y, 1.0e-12);
    EXPECT_GT(series.at(0).x, series.at(24).x);
    EXPECT_GT(series.at(24).x, series.at(48).x);

    Input                            input = mainInput({{-4, 0}, {4, 0}, {0, -1}, {0, 1}});
    const LandingDispersionPlotModel model(std::move(input), metres());
    EXPECT_EQ(pointsOf(model, SeriesKind::ONE_SIGMA), series);
}

// ========================================================================== the series

TEST(LandingDispersionPlotModel, TheSeriesAreOpenRocketsSevenInTheirOrder)
{
    const LandingDispersionPlotModel model(
        mainInput({{3.0, 1.0}, {1.0, 2.0}, {2.0, 3.0}}, LandingPoint("main", 0, "Main", 2.5, 2.5)),
        metres());
    ASSERT_EQ(model.series().size(), LandingDispersionPlotModel::kSeriesCount);
    EXPECT_TRUE(hasTheSevenSeriesInTheLegend(model));
    // The landings sorted by east, as JFreeChart's XYSeries keeps them.
    EXPECT_EQ(
        pointsOf(model, SeriesKind::LANDINGS),
        (std::vector<Point>{{.x = 1.0, .y = 2.0}, {.x = 2.0, .y = 3.0}, {.x = 3.0, .y = 1.0}}));
    EXPECT_EQ(pointsOf(model, SeriesKind::NOMINAL), (std::vector<Point>{{.x = 2.5, .y = 2.5}}));
    EXPECT_EQ(pointsOf(model, SeriesKind::MEAN), (std::vector<Point>{{.x = 2.0, .y = 2.0}}));
    EXPECT_EQ(pointsOf(model, SeriesKind::LAUNCH_PAD), (std::vector<Point>{{.x = 0.0, .y = 0.0}}));
    EXPECT_EQ(pointsOf(model, SeriesKind::THREE_SIGMA).size(), 97U);
}

TEST(LandingDispersionPlotModel, SortingKeepsTheOrderOfEqualEastsAndPutsANaNLast)
{
    const LandingDispersionPlotModel model(
        mainInput({{1.0, 1.0}, {kNaN, 9.0}, {0.0, 2.0}, {1.0, 3.0}, {-0.0, 4.0}, {-1.0, 5.0}}),
        metres());
    const std::vector<Point>& landings = pointsOf(model, SeriesKind::LANDINGS);
    ASSERT_EQ(landings.size(), 6U);
    const std::vector<double> norths{landings.at(0).y, landings.at(1).y, landings.at(2).y,
                                     landings.at(3).y, landings.at(4).y, landings.at(5).y};
    EXPECT_EQ(norths, (std::vector<double>{5.0, 2.0, 4.0, 1.0, 3.0, 9.0}));
}

TEST(LandingDispersionPlotModel, ALegendEntryNeedsItsData)
{
    // No nominal landing: the series is empty and out of the legend; a landing body without
    // landings keeps "Dispersed landings" in it, but no mean nor ellipses.
    const LandingDispersionPlotModel noNominal(mainInput({{1.0, 1.0}}), metres());
    EXPECT_TRUE(pointsOf(noNominal, SeriesKind::NOMINAL).empty());
    EXPECT_FALSE(noNominal.series(SeriesKind::NOMINAL).visibleInLegend);
    EXPECT_TRUE(noNominal.series(SeriesKind::MEAN).visibleInLegend);

    const LandingDispersionPlotModel noLandings(mainInput({}), metres());
    EXPECT_FALSE(noLandings.statistics().has_value());
    EXPECT_TRUE(noLandings.series(SeriesKind::LANDINGS).visibleInLegend);
    EXPECT_TRUE(noLandings.series(SeriesKind::LAUNCH_PAD).visibleInLegend);
    EXPECT_TRUE(isEmptyAndOutOfTheLegend(noLandings, SeriesKind::MEAN));
    EXPECT_TRUE(isEmptyAndOutOfTheLegend(noLandings, SeriesKind::ONE_SIGMA));
    EXPECT_TRUE(isEmptyAndOutOfTheLegend(noLandings, SeriesKind::TWO_SIGMA));
    EXPECT_TRUE(isEmptyAndOutOfTheLegend(noLandings, SeriesKind::THREE_SIGMA));
}

TEST(LandingDispersionPlotModel, ThePointsAreInTheDistanceUnit)
{
    const LandingDispersionPlotModel model(
        mainInput({{30.48, -3.048}}, LandingPoint("main", 0, "Main", 3.048, 0.0)), feet());
    EXPECT_EQ(model.unitSymbol(), "ft");
    EXPECT_EQ(pointsOf(model, SeriesKind::LANDINGS).front(),
              (Point{.x = feet().toUnit(30.48), .y = feet().toUnit(-3.048)}));
    EXPECT_EQ(pointsOf(model, SeriesKind::NOMINAL).front(),
              (Point{.x = feet().toUnit(3.048), .y = 0.0}));
    EXPECT_EQ(model.eastAxisLabel(), "East displacement (ft)");
    EXPECT_EQ(model.northAxisLabel(), "North displacement (ft)");
    // The statistics stay in metres.
    EXPECT_EQ(model.statistics().has_value() ? model.statistics()->getMeanEast() : kNaN, 30.48);
}

// ===================================================================== texts and tool tips

TEST(LandingDispersionPlotModel, TheTextsNameTheSimulationTheBodyAndTheRuns)
{
    const LandingDispersionPlotModel model(mainInput({{1.0, 1.0}, {2.0, 2.0}}), metres());
    EXPECT_EQ(model.title(), "Landing dispersion \xE2\x80\x94 Alpha III");
    EXPECT_EQ(model.subtitle(), "Main \xC2\xB7 2 of 20 dispersed runs landed \xC2\xB7 seed 7");
    EXPECT_EQ(model.eastAxisLabel(), "East displacement (m)");
    EXPECT_EQ(model.exportName(), "Alpha III-Main-landing-dispersion");

    Input none = mainInput({});
    none.body  = std::nullopt;
    const LandingDispersionPlotModel noBody(std::move(none), metres());
    EXPECT_EQ(noBody.exportName(), "Alpha III-landing-dispersion");
}

TEST(LandingDispersionPlotModel, TheToolTipsGroupTheirDigits)
{
    const LandingDispersionPlotModel model(mainInput({{1234.5678, -0.0004}, {-98765.4321, 0.5}}),
                                           metres());
    EXPECT_EQ(model.toolTip(SeriesKind::LANDINGS, 0), "Dispersed landings: (-98,765.432, 0.5)");
    EXPECT_EQ(model.toolTip(SeriesKind::LANDINGS, 1), "Dispersed landings: (1,234.568, -0)");
    EXPECT_EQ(model.toolTip(SeriesKind::LAUNCH_PAD, 0), "Launch pad: (0, 0)");
    EXPECT_THROW(static_cast<void>(model.toolTip(SeriesKind::NOMINAL, 0)), BugError);
}

TEST(LandingDispersionPlotModel, TheGivenTextsAreUsed)
{
    LandingDispersionPlotModel::Texts texts;
    texts.title          = "Streuung %1";
    texts.subtitle       = "%1: %2/%3 (%4)";
    texts.eastAxis       = "Ost [%1]";
    texts.seriesNames[3] = "Startplatz";
    const LandingDispersionPlotModel model(mainInput({{1.0, 1.0}}), metres(), texts);
    EXPECT_EQ(model.title(), "Streuung Alpha III");
    EXPECT_EQ(model.subtitle(), "Main: 1/20 (7)");
    EXPECT_EQ(model.eastAxisLabel(), "Ost [m]");
    EXPECT_EQ(model.toolTip(SeriesKind::LAUNCH_PAD, 0), "Startplatz: (0, 0)");
}

// ============================================================================== the fit

TEST(LandingDispersionPlotModel, TheFitHoldsThePadAndAtLeastTenMetres)
{
    // Only the pad: 10 m each way, centred on it.
    const LandingDispersionPlotModel padOnly(mainInput({}), metres());
    EXPECT_EQ(padOnly.homeRanges(),
              (LandingDispersionPlotModel::Ranges{.x = {.lower = -5.0, .upper = 5.0},
                                                  .y = {.lower = -5.0, .upper = 5.0}}));
    // 10 m in feet.
    const LandingDispersionPlotModel inFeet(mainInput({}), feet());
    EXPECT_EQ(inFeet.homeRanges().x.upper, feet().toUnit(10.0) / 2.0);

    // A nominal landing at (40, 20) and the pad: [0, 40] x 1.15 and [0, 20] x 1.15 about their
    // middles; the wider plot area widens the north span.
    const LandingDispersionPlotModel nominal(
        mainInput({}, LandingPoint("main", 0, "Main", 40.0, 20.0)), metres());
    const auto home = nominal.homeRanges();
    EXPECT_EQ(home.x.lower, 20.0 - ((40.0 * 1.15) / 2.0));
    EXPECT_EQ(home.x.upper, 20.0 + ((40.0 * 1.15) / 2.0));
    EXPECT_EQ(home.y.lower, 10.0 - ((20.0 * 1.15) / 2.0));
    const auto wide = nominal.fittedRanges(4.0);
    EXPECT_EQ(wide.y, home.y);
    EXPECT_EQ(wide.x.lower, 20.0 - ((20.0 * 1.15 * 4.0) / 2.0));
    const auto square = nominal.fittedRanges(1.0);
    EXPECT_EQ(square.x, home.x);
    EXPECT_EQ(square.y.upper, 10.0 + ((40.0 * 1.15) / 2.0));
}

TEST(LandingDispersionPlotModel, TheFitReachesTheEllipses)
{
    const LandingDispersionPlotModel model(mainInput({{-4, 0}, {4, 0}, {0, -1}, {0, 1}}), metres());
    const double maximumEast = largestEastOf(pointsOf(model, SeriesKind::THREE_SIGMA));
    EXPECT_GT(maximumEast, 4.0);
    EXPECT_NEAR(model.homeRanges().x.upper, maximumEast * 1.15, 1.0e-12);
}

// ======================================================================== the result's input

/// The settings @p builder builds; a failure is a failed test (and the default settings).
[[nodiscard]] MonteCarloSettings settingsOf(const MonteCarloSettings::Builder& builder)
{
    auto built = builder.build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// A result of three runs: the body "a" landed in runs 1 and 2 (run 3 failed, its point
/// dropped), and failed in the nominal trajectory, which still holds its landing point.
[[nodiscard]] MonteCarloResult inputResult()
{
    const MonteCarloRunResult nominal(
        MonteCarloSample::nominal(0), {LandingPoint("a", 0, "A", 9.0, 9.0)},
        {LandingBodyFailure("a", 0, "A", "Broke")}, {}, kNaN, kNaN, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}),
                                    {LandingPoint("a", 0, "A", 1.0, 2.0)}, {}, {}, kNaN, kNaN,
                                    std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 2, {}),
                                     {LandingPoint("a", 0, "A", 3.0, 4.0)}, {}, {}, kNaN, kNaN,
                                     std::nullopt);
    const MonteCarloRunResult third(MonteCarloSample(3, 3, {}),
                                    {LandingPoint("a", 0, "A", 5.0, 6.0)}, {}, {}, kNaN, kNaN,
                                    "failed");
    return {settingsOf(MonteCarloSettings::builder(-3).runCount(3)),
            nominal,
            {first, second, third},
            0};
}

TEST(LandingDispersionPlotModel, TheInputOfABodyIsTheResultsLandings)
{
    const MonteCarloResult result = inputResult();
    const LandingBody      body("a", 0, "A");
    const Input            input = LandingDispersionPlotModel::inputOf(result, &body, "Sim");
    ASSERT_TRUE(input.body.has_value());
    EXPECT_EQ(input.body.value_or(LandingBody(9, "none")).bodyId(), "a");
    EXPECT_EQ(input.points.size(), 2U);
    EXPECT_FALSE(input.nominal.has_value());
    EXPECT_EQ(input.runCount, 3);
    EXPECT_EQ(input.seed, -3);
    EXPECT_EQ(input.simulationName, "Sim");

    const Input none = LandingDispersionPlotModel::inputOf(result, nullptr, "Sim");
    EXPECT_FALSE(none.body.has_value());
    EXPECT_TRUE(none.points.empty());
    EXPECT_FALSE(none.nominal.has_value());
}

TEST(LandingDispersionPlotModel, ANominalLandingOfABodyThatDidNotFailIsShown)
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(0),
                                      {LandingPoint("b", 1, "B", -2.0, 3.0)}, kNaN, kNaN,
                                      std::nullopt);
    const MonteCarloResult result(settingsOf(MonteCarloSettings::builder(0).runCount(2)), nominal,
                                  {}, 0);
    const LandingBody      body("b", 1, "B");
    const Input            input = LandingDispersionPlotModel::inputOf(result, &body, "Sim");
    ASSERT_TRUE(input.nominal.has_value());
    EXPECT_EQ(input.nominal.value_or(LandingPoint(9, "none", kNaN, kNaN)).east(), -2.0);
}

}  // namespace
