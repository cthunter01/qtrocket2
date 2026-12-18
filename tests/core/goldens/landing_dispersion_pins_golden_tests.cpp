// The landing-dispersion pins (goldens/LandingDispersionPins.h; tools/openrocket-gui-pins'
// family landing-dispersion): the table reads, holds the setup dialog of the 16 examples and the
// results dialog of the Monte Carlo goldens' cases, and the charts of those results that QtRocket's
// core models (plot/LandingDispersionPlotModel, plot/MonteCarloMetricPlotModel, with their English
// texts) make of OpenRocket's own results (GoldenMonteCarloCase::result(), the result the pins'
// dialogs show) are OpenRocket's: the texts exactly, and the numbers exactly too, as the bins, the
// boxes and the quantiles are sums, products and quotients of the same values (in the default
// units, whose multipliers are 1). The GUI's dialogs are compared with the rest of the table by the
// exit MonteCarloExitGolden (tests/gui/exit/monte_carlo_exit_tests.cpp).

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenMonteCarlo.h"
#include "goldens/LandingDispersionPins.h"
#include "goldens/SwingEntryPin.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::LandingBody;
using QtRocket::LandingDispersionPlotModel;
using QtRocket::MonteCarloFlightBranch;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloMetricPlotModel;
using QtRocket::MonteCarloResult;
using QtRocket::Result;
using QtRocket::Test::GoldenMonteCarloCase;
using QtRocket::Test::LandingDispersionBodyPin;
using QtRocket::Test::LandingDispersionBranchPin;
using QtRocket::Test::LandingDispersionPins;
using QtRocket::Test::LandingDispersionResultsPin;
using QtRocket::Test::MonteCarloBoxPin;
using QtRocket::Test::MonteCarloHistogramPin;
using QtRocket::Test::MonteCarloMarkerPin;

/// The table, or null with a test failure.
[[nodiscard]] const LandingDispersionPins* landingPins()
{
    const Result<LandingDispersionPins>& table = QtRocket::Test::landingDispersionPins();
    if (!table.has_value())
    {
        ADD_FAILURE() << table.error().message;
        return nullptr;
    }
    return &*table;
}

/// Whether @p table's designs are the sixteen examples, each once.
[[nodiscard]] testing::AssertionResult holdTheSixteenExamples(const LandingDispersionPins& table)
{
    std::vector<std::string> pinned;
    pinned.reserve(table.designs.size());
    for (const QtRocket::Test::LandingDispersionDesignPin& design : table.designs)
    {
        pinned.push_back(design.file);
    }
    std::vector<std::string> examples;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        examples.push_back(example.file);
    }
    std::ranges::sort(pinned);
    std::ranges::sort(examples);
    if (examples.size() != 16U || pinned != examples)
    {
        return testing::AssertionFailure() << table.designs.size() << " designs, not the examples";
    }
    return testing::AssertionSuccess();
}

/// Whether @p table's results are those of the Monte Carlo goldens' cases, in their order: the
/// same example, simulation, run count and seed.
[[nodiscard]] testing::AssertionResult holdTheGoldenCases(const LandingDispersionPins& table)
{
    const auto& manifest = QtRocket::Test::goldenMonteCarloManifest();
    if (!manifest.has_value())
    {
        return testing::AssertionFailure() << manifest.error().message;
    }
    if (manifest->cases.size() != table.results.size())
    {
        return testing::AssertionFailure() << table.results.size() << " results";
    }
    for (std::size_t i = 0; i < table.results.size(); ++i)
    {
        const LandingDispersionResultsPin& pin = table.results[i];
        const Result<GoldenMonteCarloCase> golden =
            QtRocket::Test::loadGoldenMonteCarloCase(manifest->cases[i].name);
        if (!golden.has_value())
        {
            return testing::AssertionFailure() << golden.error().message;
        }
        const QtRocket::MonteCarloSettings& settings = golden->monteCarloSettings();
        if (pin.caseName != golden->name || pin.example != golden->example ||
            pin.simulation != golden->simulationName || pin.runCount != settings.getRunCount() ||
            pin.seed != settings.getSeed() || pin.elapsedMillis != 0)
        {
            return testing::AssertionFailure()
                   << "results " << i << " are not the case " << golden->name << "'s";
        }
    }
    return testing::AssertionSuccess();
}

TEST(LandingDispersionPins, HoldTheSixteenExamplesAndTheMonteCarloGoldensCases)
{
    const LandingDispersionPins* const table = landingPins();
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->commit.size(), 40U);
    EXPECT_TRUE(holdTheSixteenExamples(*table));
    EXPECT_TRUE(holdTheGoldenCases(*table));
    EXPECT_EQ(table->setup.rows.size(), 13U);
    EXPECT_EQ(table->setup.walk.at(table->setup.randomSeedEntry).kind,
              QtRocket::Test::SwingEntryKind::FIELD);
    EXPECT_FALSE(table->setup.walk.at(table->setup.randomSeedEntry).text.has_value());
    EXPECT_NE(table->design("A simple model rocket.ork"), nullptr);
    EXPECT_NE(table->resultsOf("two-stage-high-power"), nullptr);
    EXPECT_EQ(table->resultsOf("no-such-case"), nullptr);
}

TEST(LandingDispersionPins, RefuseAnotherSchemaAndASeedEntryThatIsNoField)
{
    const Result<LandingDispersionPins> other = QtRocket::Test::parseLandingDispersionPinsText(
        R"({"schema": "landing-dispersion", "schemaVersion": 2, "generator": "",
            "openrocket": {"commit": ""}, "setup": {"walk": [], "randomSeedEntry": 0, "rows": []},
            "designs": [], "results": []})");
    ASSERT_FALSE(other.has_value());
    EXPECT_EQ(other.error().code, QtRocket::ErrorCode::PARSE);
    const Result<LandingDispersionPins> label = QtRocket::Test::parseLandingDispersionPinsText(
        R"({"schema": "landing-dispersion", "schemaVersion": 1, "generator": "",
            "openrocket": {"commit": ""},
            "setup": {"walk": [{"kind": "LABEL", "text": "Master seed:"}], "randomSeedEntry": 0,
                      "rows": []},
            "designs": [], "results": []})");
    ASSERT_FALSE(label.has_value());
    EXPECT_EQ(label.error().code, QtRocket::ErrorCode::PARSE);
    const Result<LandingDispersionPins> field = QtRocket::Test::parseLandingDispersionPinsText(
        R"({"schema": "landing-dispersion", "schemaVersion": 1, "generator": "",
            "openrocket": {"commit": ""},
            "setup": {"walk": [{"kind": "FIELD"}], "randomSeedEntry": 0, "rows": []},
            "designs": [], "results": []})");
    ASSERT_TRUE(field.has_value()) << field.error().message;
    EXPECT_FALSE(QtRocket::Test::parseLandingDispersionPinsText("[").has_value());
}

// ==================================================================== the charts of the results

/// What differs between the landing chart of @p pin and QtRocket's model of its body in @p result.
[[nodiscard]] std::vector<std::string> landingChartDifferences(const MonteCarloResult& result,
                                                               const std::string&      simulation,
                                                               const LandingDispersionBodyPin& pin)
{
    std::vector<std::string>       differences;
    const std::vector<LandingBody> bodies = result.getLandingBodies();
    if (pin.index < 0 || static_cast<std::size_t>(pin.index) >= bodies.size() ||
        bodies[static_cast<std::size_t>(pin.index)].branchName() != pin.name)
    {
        return {std::format("body {} ({}) is not the result's", pin.index, pin.name)};
    }
    const LandingDispersionPlotModel model(
        LandingDispersionPlotModel::inputOf(result, &bodies[static_cast<std::size_t>(pin.index)],
                                            simulation),
        QtRocket::unitGroup(QtRocket::UnitGroupId::DISTANCE).getDefaultUnit());
    const auto expect = [&differences, &pin](const std::string& what, const std::string& actual,
                                             const std::string& expected) {
        if (actual != expected)
        {
            differences.push_back(
                std::format("{}: {} is '{}', OpenRocket's '{}'", pin.name, what, actual, expected));
        }
    };
    expect("the title", model.title(), pin.chart.title);
    expect("the subtitle", model.subtitle(),
           pin.chart.subtitles.size() == 1U ? pin.chart.subtitles.front() : "(not one subtitle)");
    expect("the east axis", model.eastAxisLabel(), pin.chart.east);
    expect("the north axis", model.northAxisLabel(), pin.chart.north);
    if (model.series().size() != pin.chart.series.size())
    {
        differences.push_back(std::format("{}: {} series", pin.name, model.series().size()));
        return differences;
    }
    std::vector<std::string> legend;
    for (std::size_t i = 0; i < model.series().size(); ++i)
    {
        const LandingDispersionPlotModel::Series& series   = model.series()[i];
        const auto&                               expected = pin.chart.series[i];
        expect(std::format("series {}'s name", i), series.name, expected.name);
        if (series.points.size() != static_cast<std::size_t>(expected.points) ||
            series.visibleInLegend != expected.legend)
        {
            differences.push_back(std::format("{}: series {} has {} points, legend {}", pin.name,
                                              series.name, series.points.size(),
                                              series.visibleInLegend));
        }
        if (series.visibleInLegend)
        {
            legend.push_back(series.name);
        }
    }
    if (legend != pin.chart.legend)
    {
        differences.push_back(std::format("{}: another legend", pin.name));
    }
    return differences;
}

/// What differs between the landing charts of every case's results in @p table and QtRocket's
/// models of the case's own result.
[[nodiscard]] std::vector<std::string> everyLandingChartDifference(
    const LandingDispersionPins& table)
{
    std::vector<std::string> differences;
    for (const LandingDispersionResultsPin& pin : table.results)
    {
        const Result<GoldenMonteCarloCase> golden =
            QtRocket::Test::loadGoldenMonteCarloCase(pin.caseName);
        if (!golden.has_value())
        {
            differences.push_back(pin.caseName + ": " + golden.error().message);
            continue;
        }
        const MonteCarloResult result = golden->result();
        if (pin.bodies.size() != result.getLandingBodies().size())
        {
            differences.push_back(pin.caseName + ": other landing bodies");
        }
        for (const LandingDispersionBodyPin& body : pin.bodies)
        {
            std::ranges::move(landingChartDifferences(result, pin.simulation, body),
                              std::back_inserter(differences));
        }
    }
    return differences;
}

TEST(LandingDispersionPinsGolden, TheLandingChartsOfOpenRocketsResultsAreTheCoresModels)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const LandingDispersionPins* const      table = landingPins();
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(everyLandingChartDifference(*table), std::vector<std::string>{});
}

/// What differs between the markers of a metric chart @p markers, OpenRocket's (the interval
/// first, then the nominal value when there is one, then the mean; or for a box plot without the
/// interval), and QtRocket's model @p model.
void addMarkerDifferences(const MonteCarloMetricPlotModel&        model,
                          const std::vector<MonteCarloMarkerPin>& markers, bool interval,
                          const std::string& what, std::vector<std::string>& differences)
{
    std::vector<MonteCarloMarkerPin> expected;
    if (interval)
    {
        expected.push_back(
            MonteCarloMarkerPin{.kind = "interval", .start = model.p5(), .end = model.p95()});
    }
    if (model.nominalMarker().has_value())
    {
        expected.push_back(MonteCarloMarkerPin{.kind = "value", .value = *model.nominalMarker()});
    }
    expected.push_back(MonteCarloMarkerPin{.kind = "value", .value = model.mean()});
    if (expected.size() != markers.size())
    {
        differences.push_back(std::format("{}: {} markers", what, expected.size()));
        return;
    }
    for (std::size_t i = 0; i < markers.size(); ++i)
    {
        const MonteCarloMarkerPin& pin = markers[i];
        if (pin.kind != expected[i].kind || pin.start != expected[i].start ||
            pin.end != expected[i].end || pin.value != expected[i].value)
        {
            differences.push_back(std::format("{}: marker {} differs", what, i));
        }
    }
}

/// The legend's names of @p model.
[[nodiscard]] std::vector<std::string> legendNamesOf(const MonteCarloMetricPlotModel& model)
{
    std::vector<std::string> names;
    for (const MonteCarloMetricPlotModel::LegendEntry& entry : model.legend())
    {
        names.push_back(entry.name);
    }
    return names;
}

/// What differs between the histogram @p pin and QtRocket's model @p model.
void addHistogramDifferences(const MonteCarloMetricPlotModel& model,
                             const MonteCarloHistogramPin& pin, const std::string& what,
                             std::vector<std::string>& differences)
{
    if (model.title(MonteCarloMetricPlotModel::PlotType::HISTOGRAM) != pin.title ||
        pin.subtitles != std::vector<std::string>{model.subtitle()} ||
        model.valueAxisLabel() != pin.xLabel || model.countAxisLabel() != pin.yLabel ||
        legendNamesOf(model) != pin.legend)
    {
        differences.push_back(what + ": another text");
    }
    if (!model.histogram().has_value() || model.histogram()->bins().size() != pin.bins.size())
    {
        differences.push_back(what + ": other bins");
        return;
    }
    for (std::size_t i = 0; i < pin.bins.size(); ++i)
    {
        const QtRocket::HistogramBins::Bin& bin = model.histogram()->bins()[i];
        if (bin.start != pin.bins[i].start || bin.end != pin.bins[i].end ||
            static_cast<double>(bin.count) != pin.bins[i].count)
        {
            differences.push_back(
                std::format("{}: bin {} is [{}, {}] {}", what, i, bin.start, bin.end, bin.count));
        }
    }
    addMarkerDifferences(model, pin.markers, true, what, differences);
}

/// What differs between the box plot @p pin and QtRocket's model @p model.
void addBoxDifferences(const MonteCarloMetricPlotModel& model, const MonteCarloBoxPin& pin,
                       const std::string& what, std::vector<std::string>& differences)
{
    if (model.title(MonteCarloMetricPlotModel::PlotType::BOX_PLOT) != pin.title ||
        pin.subtitles != std::vector<std::string>{model.subtitle()} ||
        model.valueAxisLabel() != pin.valueLabel || !pin.categoryLabel.empty() ||
        model.branchName() != pin.category || model.metricLabel() != pin.series ||
        legendNamesOf(model) != pin.legend)
    {
        differences.push_back(what + ": another text");
    }
    if (!model.box().has_value() || model.box()->getMean() != pin.mean ||
        model.box()->getMedian() != pin.median || model.box()->getQ1() != pin.q1 ||
        model.box()->getQ3() != pin.q3 || model.box()->getMinRegularValue() != pin.minRegular ||
        model.box()->getMaxRegularValue() != pin.maxRegular)
    {
        differences.push_back(what + ": another box");
    }
    addMarkerDifferences(model, pin.markers, false, what, differences);
}

/// What differs between the charts of @p pin's rows and QtRocket's models of its branch in
/// @p result.
[[nodiscard]] std::vector<std::string> metricChartDifferences(const MonteCarloResult& result,
                                                              const std::string&      simulation,
                                                              const LandingDispersionBranchPin& pin)
{
    const std::vector<MonteCarloFlightBranch> branches = result.getFlightBranches();
    if (pin.index < 0 || static_cast<std::size_t>(pin.index) >= branches.size() ||
        branches[static_cast<std::size_t>(pin.index)].branchName() != pin.name)
    {
        return {std::format("branch {} ({}) is not the result's", pin.index, pin.name)};
    }
    const MonteCarloFlightBranch&       branch = branches[static_cast<std::size_t>(pin.index)];
    const std::vector<MonteCarloMetric> metrics =
        MonteCarloMetricPlotModel::tableMetrics(result, branch.branchId());
    if (metrics.size() != pin.charts.size())
    {
        return {std::format("branch {}: {} rows", pin.name, metrics.size())};
    }
    std::vector<std::string> differences;
    for (std::size_t i = 0; i < metrics.size(); ++i)
    {
        const MonteCarloMetricPlotModel model(
            MonteCarloMetricPlotModel::inputOf(result, branch, metrics[i], simulation),
            QtRocket::unitGroup(QtRocket::monteCarloMetricUnitGroup(metrics[i])).getDefaultUnit());
        const std::string what = std::format("{}, {}", pin.name, model.metricLabel());
        addHistogramDifferences(model, pin.charts[i].histogram, what + "'s histogram", differences);
        addBoxDifferences(model, pin.charts[i].box, what + "'s box plot", differences);
    }
    return differences;
}

/// What differs between the metric charts of every case's results in @p table and QtRocket's
/// models of the case's own result.
[[nodiscard]] std::vector<std::string> everyMetricChartDifference(
    const LandingDispersionPins& table)
{
    std::vector<std::string> differences;
    for (const LandingDispersionResultsPin& pin : table.results)
    {
        const Result<GoldenMonteCarloCase> golden =
            QtRocket::Test::loadGoldenMonteCarloCase(pin.caseName);
        if (!golden.has_value())
        {
            differences.push_back(pin.caseName + ": " + golden.error().message);
            continue;
        }
        const MonteCarloResult result = golden->result();
        if (pin.branches.size() != result.getFlightBranches().size())
        {
            differences.push_back(pin.caseName + ": other flight branches");
        }
        for (const LandingDispersionBranchPin& branch : pin.branches)
        {
            std::ranges::move(metricChartDifferences(result, pin.simulation, branch),
                              std::back_inserter(differences));
        }
    }
    return differences;
}

TEST(LandingDispersionPinsGolden, TheMetricChartsOfOpenRocketsResultsAreTheCoresModels)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const LandingDispersionPins* const      table = landingPins();
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(everyMetricChartDifference(*table), std::vector<std::string>{});
}

}  // namespace
