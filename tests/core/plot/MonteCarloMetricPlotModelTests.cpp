#include "QtRocket/plot/MonteCarloMetricPlotModel.h"

#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/NumberAxisAutoRange.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/GeneralUnit.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

// The Monte Carlo metric charts' model (OpenRocket's MonteCarloMetricsPanel, its chart parts).
// Ports the four MonteCarloMetricsPanelTest tests run 1 left for it (the title, the label key in
// MonteCarloChartTextTests, the two tool tips; the bins and box statistics are
// HistogramBinsTests' and BoxAndWhiskerStatisticsTests', the widget's tests run 4's), then
// QtRocket's own rules: OpenRocket bug 159, the placeholder, the infinite values, the texts.
// monte_carlo_charts_probe_tests.cpp compares whole charts with OpenRocket's.

namespace
{

using QtRocket::BoxAndWhiskerStatistics;
using QtRocket::BugError;
using QtRocket::GeneralUnit;
using QtRocket::HistogramBins;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloMetricPlotModel;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::MonteCarloSettings;
using QtRocket::NumberAxisAutoRange;
using QtRocket::Unit;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
using Input    = MonteCarloMetricPlotModel::Input;
using Marker   = MonteCarloMetricPlotModel::Marker;
using PlotType = MonteCarloMetricPlotModel::PlotType;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

[[nodiscard]] const Unit& metres()
{
    return unitGroup(UnitGroupId::DISTANCE).getSIUnit();
}

/// The unit @p name of the group @p group.
[[nodiscard]] const Unit& unitNamed(UnitGroupId group, std::string_view name)
{
    const Unit* unit = unitGroup(group).getUnit(name);
    if (unit == nullptr)
    {
        ADD_FAILURE() << "no unit " << name;
        return metres();
    }
    return *unit;
}

/// An apogee row of the branch "Rocket": @p values and @p nominal, SI, 10 runs, seed 42.
[[nodiscard]] Input apogeeInput(std::vector<double> values, double nominal = kNaN)
{
    return {.metric         = MonteCarloMetric::APOGEE_ALTITUDE,
            .branchName     = "Rocket",
            .values         = std::move(values),
            .nominal        = nominal,
            .runCount       = 10,
            .seed           = 42,
            .simulationName = "Simulation 1"};
}

/// The histogram of @p model; a model without a chart is a failed test (and empty bins).
[[nodiscard]] const HistogramBins& histogramOf(const MonteCarloMetricPlotModel& model)
{
    static const HistogramBins kNoBins(std::span<const double>{}, 1, 0.0, 1.0);
    if (!model.histogram().has_value())
    {
        ADD_FAILURE() << "no histogram of " << model.valueAxisLabel();
        return kNoBins;
    }
    return *model.histogram();
}

/// The box statistics of @p model; a model without a chart is a failed test (and no values).
[[nodiscard]] const BoxAndWhiskerStatistics& boxOf(const MonteCarloMetricPlotModel& model)
{
    static const BoxAndWhiskerStatistics kNoBox{std::span<const double>{}};
    if (!model.box().has_value())
    {
        ADD_FAILURE() << "no box plot of " << model.valueAxisLabel();
        return kNoBox;
    }
    return *model.box();
}

/// The number of valid values of @p model; -1 without statistics.
[[nodiscard]] int sampleCountOf(const MonteCarloMetricPlotModel& model)
{
    return model.statistics().has_value() ? model.statistics()->getSampleCount() : -1;
}

/// Whether the home ranges of @p model are OpenRocket's, the bounds of its bins and box alone.
[[nodiscard]] testing::AssertionResult hasOpenRocketsRanges(const MonteCarloMetricPlotModel& model)
{
    const HistogramBins&           bins = histogramOf(model);
    const BoxAndWhiskerStatistics& box  = boxOf(model);
    if (model.histogramDomainRange() != NumberAxisAutoRange::histogramDomainRange(bins) ||
        model.histogramCountRange() != NumberAxisAutoRange::histogramCountRange(bins) ||
        model.boxValueRange() != NumberAxisAutoRange::boxValueRange(box))
    {
        return testing::AssertionFailure() << "other ranges than OpenRocket's";
    }
    return testing::AssertionSuccess();
}

/// Whether @p range holds @p value.
[[nodiscard]] bool holds(const NumberAxisAutoRange::Range& range, double value)
{
    return range.lower <= value && value <= range.upper;
}

// ==================================================================== OpenRocket's own tests

// Port of MonteCarloMetricsPanelTest.testMetricChartTitleIdentifiesThePlotAndMetric (its format
// with the metric's label; MonteCarloChartTextTests ports the format itself).
TEST(MonteCarloMetricPlotModel, MetricChartTitleIdentifiesThePlotAndMetric)
{
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 110.0}), metres());
    EXPECT_EQ(model.title(PlotType::HISTOGRAM), "Monte Carlo histogram \xE2\x80\x94 Apogee");
    EXPECT_EQ(model.title(PlotType::BOX_PLOT), "Monte Carlo box plot \xE2\x80\x94 Apogee");
}

// Port of MonteCarloMetricsPanelTest.testHistogramTooltipDescribesTheBinRangeAndCount.
TEST(MonteCarloMetricPlotModel, HistogramTooltipDescribesTheBinRangeAndCount)
{
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 101.0, 102.0}), metres());
    const std::string               tooltip = model.histogramToolTip(0);
    EXPECT_NE(tooltip.find("\xE2\x80\x93"), std::string::npos) << tooltip;
    EXPECT_NE(tooltip.find('m'), std::string::npos) << tooltip;
    EXPECT_TRUE(tooltip.ends_with("runs")) << tooltip;
    // The whole text: five bins of 0.4 m from 100 m.
    EXPECT_EQ(tooltip,
              "100\xE2\x80\x93"
              "100.4 m: 1 runs");
}

// Port of MonteCarloMetricsPanelTest.testBoxPlotTooltipIsMultiLineAndHasNoAxisPrefix (Java
// gives the metric's name, "Apogee altitude", as an argument: here the texts' label).
TEST(MonteCarloMetricPlotModel, BoxPlotTooltipIsMultiLineAndHasNoAxisPrefix)
{
    MonteCarloMetricPlotModel::Texts texts;
    texts.metricLabels.at(QtRocket::ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = "Apogee altitude";
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 110.0, 120.0}), metres(), texts);
    const std::string               tooltip = model.boxToolTip();
    EXPECT_TRUE(tooltip.starts_with("<html><b>Apogee altitude \xE2\x80\x94 Rocket</b><br>"))
        << tooltip;
    EXPECT_NE(tooltip.find("110 m"), std::string::npos) << tooltip;
    EXPECT_TRUE(tooltip.ends_with("</html>")) << tooltip;
    EXPECT_EQ(tooltip.find("X:"), std::string::npos) << tooltip;
}

// ===================================================================== OpenRocket bug 159

TEST(MonteCarloMetricPlotModel, Bug159ANominalAboveTheValuesIsInTheHistogramsRange)
{
    // OpenRocket's x axis spans the bins only, [99.9, 102.1], and leaves the nominal at 110 out.
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 101.0, 102.0}, 110.0), metres());
    const HistogramBins&            bins = histogramOf(model);
    const auto                      java = NumberAxisAutoRange::histogramDomainRange(bins);
    ASSERT_FALSE(holds(java, 110.0));

    EXPECT_TRUE(holds(model.histogramDomainRange(), 110.0));
    const NumberAxisAutoRange::Range widened{.lower = 100.0, .upper = 110.0};
    EXPECT_EQ(model.histogramDomainRange(),
              NumberAxisAutoRange::autoRange(widened, NumberAxisAutoRange::histogramDomainAxis()));
    EXPECT_EQ(model.histogramDomainRange(),
              (NumberAxisAutoRange::Range{.lower = 99.5, .upper = 110.5}));
    // The count axis over the widened x range: every bin's middle is in it.
    EXPECT_EQ(model.histogramCountRange(),
              NumberAxisAutoRange::autoRange(
                  NumberAxisAutoRange::histogramCountBounds(bins, model.histogramDomainRange()),
                  NumberAxisAutoRange::histogramCountAxis()));
    EXPECT_EQ(model.histogramCountRange(), NumberAxisAutoRange::histogramCountRange(bins));
}

TEST(MonteCarloMetricPlotModel, Bug159ANominalBelowTheValuesIsInTheBoxPlotsRange)
{
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 110.0, 120.0}, 50.0), metres());
    ASSERT_FALSE(holds(NumberAxisAutoRange::boxValueRange(boxOf(model)), 50.0));

    const NumberAxisAutoRange::Range widened{.lower = 50.0, .upper = 120.0};
    EXPECT_EQ(model.boxValueRange(),
              NumberAxisAutoRange::autoRange(widened, NumberAxisAutoRange::boxValueAxis()));
    EXPECT_EQ(model.boxValueRange(), (NumberAxisAutoRange::Range{.lower = 46.5, .upper = 123.5}));
    EXPECT_TRUE(holds(model.histogramDomainRange(), 50.0));
}

TEST(MonteCarloMetricPlotModel, Bug159ANominalBesideAZeroSpreadIsShown)
{
    // A zero spread is padded by 1 % (9.9 to 10.1): OpenRocket's axes leave a nominal of 9 out.
    const MonteCarloMetricPlotModel model(apogeeInput({10.0, 10.0, 10.0}, 9.0), metres());
    EXPECT_TRUE(holds(model.histogramDomainRange(), 9.0));
    EXPECT_TRUE(holds(model.boxValueRange(), 9.0));
    EXPECT_FALSE(holds(NumberAxisAutoRange::histogramDomainRange(histogramOf(model)), 9.0));
    EXPECT_FALSE(holds(NumberAxisAutoRange::boxValueRange(boxOf(model)), 9.0));
}

TEST(MonteCarloMetricPlotModel, ANominalWithinTheValuesLeavesOpenRocketsRanges)
{
    const std::vector<double> values{100.0, 101.0, 102.0};
    EXPECT_TRUE(hasOpenRocketsRanges(MonteCarloMetricPlotModel(apogeeInput(values), metres())));
    EXPECT_TRUE(
        hasOpenRocketsRanges(MonteCarloMetricPlotModel(apogeeInput(values, 101.5), metres())));
    EXPECT_TRUE(
        hasOpenRocketsRanges(MonteCarloMetricPlotModel(apogeeInput(values, 100.0), metres())));
    EXPECT_TRUE(
        hasOpenRocketsRanges(MonteCarloMetricPlotModel(apogeeInput(values, 102.0), metres())));
}

// ===================================================================== the markers and texts

TEST(MonteCarloMetricPlotModel, TheMarkersAreTheStatisticsInTheUnitShown)
{
    // Ten values, 100 to 1000 m, shown in feet: the band from the 5 % to the 95 % quantile
    // (nearest rank: the first and the tenth value), the mean, the nominal value.
    const std::vector<double>       values{100.0, 200.0, 300.0, 400.0, 500.0,
                                           600.0, 700.0, 800.0, 900.0, 1000.0};
    const Unit&                     feet = unitNamed(UnitGroupId::DISTANCE, "ft");
    const MonteCarloMetricPlotModel model(apogeeInput(values, 400.0), feet);
    ASSERT_TRUE(model.hasChart());
    EXPECT_EQ(model.unitSymbol(), "ft");
    EXPECT_EQ(model.values().size(), 10U);
    EXPECT_EQ(model.values().front(), feet.toUnit(100.0));
    EXPECT_EQ(model.p5(), feet.toUnit(100.0));
    EXPECT_EQ(model.p95(), feet.toUnit(1000.0));
    EXPECT_EQ(model.mean(), feet.toUnit(550.0));
    EXPECT_EQ(model.nominalMarker(), feet.toUnit(400.0));
    EXPECT_EQ(model.nominal(), 400.0);
    EXPECT_EQ(sampleCountOf(model), 10);
    EXPECT_EQ(histogramOf(model).minimum(), feet.toUnit(100.0));
    EXPECT_EQ(model.valueAxisLabel(), "Apogee (ft)");
    EXPECT_EQ(model.countAxisLabel(), "Runs");
}

TEST(MonteCarloMetricPlotModel, TheLegendNamesTheNominalOnlyWhenItIsMarked)
{
    const MonteCarloMetricPlotModel withNominal(apogeeInput({1.0, 2.0}, 1.5), metres());
    const std::vector<MonteCarloMetricPlotModel::LegendEntry> both{
        {.marker = Marker::NOMINAL, .name = "Nominal"}, {.marker = Marker::MEAN, .name = "Mean"}};
    EXPECT_EQ(withNominal.legend(), both);

    const MonteCarloMetricPlotModel withoutNominal(apogeeInput({1.0, 2.0}), metres());
    EXPECT_FALSE(withoutNominal.nominalMarker().has_value());
    const std::vector<MonteCarloMetricPlotModel::LegendEntry> mean{
        {.marker = Marker::MEAN, .name = "Mean"}};
    EXPECT_EQ(withoutNominal.legend(), mean);
}

TEST(MonteCarloMetricPlotModel, TheSubtitleNamesTheBranchTheValidRunsAndTheSeed)
{
    Input input    = apogeeInput({1.0, kNaN, 2.0, kInfinity});
    input.seed     = -7;
    input.runCount = 12;
    const MonteCarloMetricPlotModel model(std::move(input), metres());
    // Only the finite values count, as getMetricValues() keeps them.
    EXPECT_EQ(model.values(), (std::vector<double>{1.0, 2.0}));
    EXPECT_EQ(model.subtitle(), "Rocket \xC2\xB7 2 of 12 dispersed runs valid \xC2\xB7 seed -7");
}

TEST(MonteCarloMetricPlotModel, TheGivenTextsAreUsed)
{
    MonteCarloMetricPlotModel::Texts texts;
    texts.metricLabels.at(QtRocket::ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = "Gipfel";
    texts.histogramTitle                                                        = "Histogramm: %1";
    texts.subtitle                                                              = "%4/%3/%2/%1";
    texts.mean                                                                  = "Mittel";
    texts.histogramToolTip                                                      = "[%4] %1..%2 %3";
    texts.frequency                                                             = "Fluege";
    const MonteCarloMetricPlotModel model(apogeeInput({100.0, 101.0, 102.0}), metres(), texts);
    EXPECT_EQ(model.title(PlotType::HISTOGRAM), "Histogramm: Gipfel");
    EXPECT_EQ(model.subtitle(), "42/10/3/Rocket");
    EXPECT_EQ(model.valueAxisLabel(), "Gipfel (m)");
    EXPECT_EQ(model.countAxisLabel(), "Fluege");
    EXPECT_EQ(model.legend().back().name, "Mittel");
    EXPECT_EQ(model.histogramToolTip(0), "[1] 100..100.4 m");
    EXPECT_TRUE(
        model.boxToolTip().starts_with("<html><b>Gipfel \xE2\x80\x94 Rocket</b><br>Mittel: "));
}

TEST(MonteCarloMetricPlotModel, TheToolTipsFormatOnJavasGeneralPath)
{
    // "0.###" without grouping takes FloatingDecimal's digits: 5e-4, whose digits make a tie,
    // rounds to even, "0" (the exact path of "#,##0.###" would give "0.001"). The first bin
    // starts at the smallest value.
    const MonteCarloMetricPlotModel model(apogeeInput({0.0005, 1.0005}), metres());
    ASSERT_EQ(histogramOf(model).bins().front().start, 0.0005);
    EXPECT_TRUE(model.histogramToolTip(0).starts_with("0\xE2\x80\x93"))
        << model.histogramToolTip(0);
}

TEST(MonteCarloMetricPlotModel, TheBoxToolTipEscapesItsNamesAndAddsANonBlankUnit)
{
    Input input      = apogeeInput({1.0, 2.0, 3.0});
    input.branchName = "<B> & \"C\" 'd'";
    const MonteCarloMetricPlotModel withSymbol(input, metres());
    EXPECT_EQ(withSymbol.boxToolTip(),
              "<html><b>Apogee \xE2\x80\x94 &lt;B&gt; &amp; &quot;C&quot; &#39;d&#39;</b>"
              "<br>Mean: 2 m<br>Median: 2 m<br>First quartile: 1.5 m<br>Third quartile: 2.5 m"
              "<br>Lower whisker: 1 m<br>Upper whisker: 3 m</html>");

    // Java's isBlank(): white space (an em space, U+2003) is blank; a zero-width space (the
    // coefficients' symbol) is not.
    const GeneralUnit               blank(1.0, " \xE2\x80\x83");
    const MonteCarloMetricPlotModel blankUnit(input, blank);
    EXPECT_NE(blankUnit.boxToolTip().find("<br>Mean: 2<br>"), std::string::npos);
    const GeneralUnit               zeroWidth(1.0, "\xE2\x80\x8B");
    const MonteCarloMetricPlotModel zeroWidthUnit(input, zeroWidth);
    EXPECT_NE(zeroWidthUnit.boxToolTip().find("<br>Mean: 2 \xE2\x80\x8B<br>"), std::string::npos);
    EXPECT_EQ(zeroWidthUnit.valueAxisLabel(), "Apogee (\xE2\x80\x8B)");
}

// ======================================================================== no chart

TEST(MonteCarloMetricPlotModel, WithoutValuesItIsOpenRocketsPlaceholder)
{
    const MonteCarloMetricPlotModel model(apogeeInput({}, 4.5), metres());
    EXPECT_FALSE(model.hasChart());
    EXPECT_FALSE(model.statistics().has_value());
    EXPECT_FALSE(model.histogram().has_value());
    EXPECT_FALSE(model.box().has_value());
    EXPECT_EQ(model.title(PlotType::HISTOGRAM), "No flight metric available");
    EXPECT_EQ(model.title(PlotType::BOX_PLOT), "No flight metric available");
    EXPECT_EQ(model.subtitle(), "");
    EXPECT_TRUE(model.legend().empty());
    EXPECT_EQ(model.nominalMarker(), 4.5);
    EXPECT_TRUE(std::isnan(model.mean()));
    EXPECT_EQ(model.histogramDomainRange(),
              (NumberAxisAutoRange::Range{.lower = 0.0, .upper = 1.0}));
    EXPECT_THROW(static_cast<void>(model.histogramToolTip(0)), BugError);
    EXPECT_THROW(static_cast<void>(model.boxToolTip()), BugError);
    EXPECT_EQ(model.exportName(), "Simulation 1-Rocket-apogee_altitude");
}

TEST(MonteCarloMetricPlotModel, AValueThatOverflowsInTheUnitShownGivesThePlaceholder)
{
    // 1e306 m is 1e309 mm: no chart, where OpenRocket fails to draw ("Must be finite.").
    const MonteCarloMetricPlotModel converted(apogeeInput({1.0, 1.0e306}),
                                              unitNamed(UnitGroupId::LENGTH, "mm"));
    EXPECT_FALSE(converted.hasChart());
    EXPECT_TRUE(converted.statistics().has_value());
    EXPECT_EQ(converted.title(PlotType::HISTOGRAM), "No flight metric available");

    // The mean's sum overflows.
    const MonteCarloMetricPlotModel summed(apogeeInput({1.7e308, 1.7e308}), metres());
    EXPECT_FALSE(summed.hasChart());

    // The bins' width overflows.
    const MonteCarloMetricPlotModel spread(apogeeInput({-1.7e308, 1.7e308}), metres());
    EXPECT_FALSE(spread.hasChart());
}

TEST(MonteCarloMetricPlotModel, ANominalValueThatOverflowsLosesOnlyItsMarker)
{
    const MonteCarloMetricPlotModel model(apogeeInput({1.0, 2.0}, 1.0e306),
                                          unitNamed(UnitGroupId::LENGTH, "mm"));
    EXPECT_TRUE(model.hasChart());
    EXPECT_FALSE(model.nominalMarker().has_value());
    EXPECT_EQ(model.legend().size(), 1U);
}

// ====================================================================== the result's rows

/// A result of two runs and seed 5: the branch "b" has an apogee in both runs (one only in the
/// nominal trajectory for the Mach number), the flight time only in a failed trajectory.
[[nodiscard]] MonteCarloResult rowsResult()
{
    using Metrics = MonteCarloBranchResult::Metrics;
    Metrics nominalMetrics;
    nominalMetrics.at(QtRocket::ordinal(MonteCarloMetric::MAXIMUM_MACH))    = 0.5;
    nominalMetrics.at(QtRocket::ordinal(MonteCarloMetric::APOGEE_ALTITUDE)) = 300.0;
    Metrics runMetrics;
    runMetrics.at(QtRocket::ordinal(MonteCarloMetric::APOGEE_ALTITUDE))  = 310.0;
    runMetrics.at(QtRocket::ordinal(MonteCarloMetric::LANDING_VELOCITY)) = kNaN;
    Metrics failedMetrics;
    failedMetrics.at(QtRocket::ordinal(MonteCarloMetric::FLIGHT_TIME)) = 20.0;
    const MonteCarloRunResult nominal(
        MonteCarloSample::nominal(0), {}, {},
        {MonteCarloBranchResult("b", 0, "B", nominalMetrics, std::nullopt)}, kNaN, kNaN,
        std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}), {}, {},
                                    {MonteCarloBranchResult("b", 0, "B", runMetrics, std::nullopt)},
                                    kNaN, kNaN, std::nullopt);
    const MonteCarloRunResult second(
        MonteCarloSample(2, 2, {}), {}, {},
        {MonteCarloBranchResult("b", 0, "B", failedMetrics, std::nullopt)}, kNaN, kNaN, "failed");
    auto settings = MonteCarloSettings::builder(5).runCount(2).build();
    if (!settings.has_value())
    {
        ADD_FAILURE() << settings.error().toString();
        return {MonteCarloSettings::builder(5).build().value(), nominal, {}, 0};
    }
    return {*settings, nominal, {first, second}, 0};
}

TEST(MonteCarloMetricPlotModel, TheTableListsTheMetricsWithAValueOrAFiniteNominal)
{
    const MonteCarloResult result = rowsResult();
    EXPECT_EQ(MonteCarloMetricPlotModel::tableMetrics(result, "b"),
              (std::vector<MonteCarloMetric>{MonteCarloMetric::APOGEE_ALTITUDE,
                                             MonteCarloMetric::MAXIMUM_MACH}));
    EXPECT_TRUE(MonteCarloMetricPlotModel::tableMetrics(result, "other").empty());
}

TEST(MonteCarloMetricPlotModel, TheInputOfARowIsTheResultsValues)
{
    const MonteCarloResult       result = rowsResult();
    const MonteCarloFlightBranch branch("b", 0, "B");
    const Input                  apogee = MonteCarloMetricPlotModel::inputOf(
        result, branch, MonteCarloMetric::APOGEE_ALTITUDE, "Sim");
    EXPECT_EQ(apogee.metric, MonteCarloMetric::APOGEE_ALTITUDE);
    EXPECT_EQ(apogee.branchName, "B");
    EXPECT_EQ(apogee.values, (std::vector<double>{310.0}));
    EXPECT_EQ(apogee.nominal, 300.0);
    EXPECT_EQ(apogee.runCount, 2);
    EXPECT_EQ(apogee.seed, 5);
    EXPECT_EQ(apogee.simulationName, "Sim");

    const Input time = MonteCarloMetricPlotModel::inputOf(
        result, MonteCarloFlightBranch("x", 1, "X"), MonteCarloMetric::FLIGHT_TIME, "Sim");
    EXPECT_TRUE(time.values.empty());
    EXPECT_TRUE(std::isnan(time.nominal));
}

TEST(MonteCarloMetricPlotModel, TheExportNameIsOpenRocketsWithItsFallbacks)
{
    const std::string branch = "Main stage";
    EXPECT_EQ(MonteCarloMetricPlotModel::exportName("Sim", &branch, MonteCarloMetric::MAXIMUM_MACH),
              "Sim-Main stage-maximum_mach");
    EXPECT_EQ(MonteCarloMetricPlotModel::exportName("Sim", nullptr, std::nullopt),
              "Sim-flight-metrics");
    EXPECT_EQ(MonteCarloMetricPlotModel::exportName("", &branch, std::nullopt),
              "-Main stage-metrics");
}

}  // namespace
