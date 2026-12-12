// Component analysis plot golden tests: QtRocket's plot/CAPlotConfiguration and plot/CAPlotModel
// against OpenRocket's own component analysis plots (CAPlot over CAPlotConfiguration) of the 16
// example designs, in tests/data/goldens/plots/ca-plots.json (tools/openrocket-plots, CAPlotsProbe;
// the format is in that tool's README.md and plot/CAPlotGoldens.h).
//
// Every example as the component analysis goldens have it: loaded from its file and settled
// (loadSettledGoldenExample()); every plot over QtRocket's own sweep of the selected configuration
// (CAParameterSweep) at the table's conditions, which are the component analysis goldens' fixed
// ones (whose sweeps ComponentAnalysisGolden compares with OpenRocket's). The configuration of the
// preset is QtRocket's own preset with the rocket its row selector chooses
// (CAPlotConfiguration::retainValidComponentsOrRocket()); the custom ones are made from the table,
// their components the first that CADataType::calculateComponentsForType() offers, as the probe
// chose them. Compared (compareCAPlotModel()): the automatic axes, the titles, the labels, the
// series' names, rows, components, legend keys, units and colour indices, the legend and the
// readout tool tips exactly; the ranges and the data within a relative 1e-9.
//
// OpenRocket bugs 129 and 131 and the infinite extremes OpenRocket's chart cannot draw are fixed
// in the table by the probe (its README, "Where QtRocket's answers are not OpenRocket's"); the
// tests check that the table records where.

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenGeometry.h"
#include "plot/CAPlotGoldens.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::CADataBranch;
using QtRocket::CADataType;
using QtRocket::CAPlotConfiguration;
using QtRocket::CAPlotModel;
using QtRocket::Test::GoldenCAPlot;
using QtRocket::Test::GoldenCAPlotTable;

/// The plots of every example, in the table's order.
constexpr std::array<std::string_view, 5> kPlots{"preset", "two-axes", "negative",
                                                 "roll-damping-over-mach", "roll-rate"};

/// The title the Plot / Export tab gives its plots (CAPlotPanel.lbl.PlotTitle).
constexpr std::string_view kPlotTitle = "Component Analysis Plot";

/// The example of the golden input @p name (one of goldenExamples()).
[[nodiscard]] const QtRocket::Test::GoldenExample& exampleNamed(std::string_view name)
{
    const std::vector<QtRocket::Test::GoldenExample>& examples = QtRocket::Test::goldenExamples();
    const auto found = std::ranges::find(examples, name, &QtRocket::Test::GoldenExample::name);
    QTROCKET_ASSERT(found != examples.end());
    return *found;
}

/// The table, or an empty one after a failure.
[[nodiscard]] const GoldenCAPlotTable& tableOrFail()
{
    static const GoldenCAPlotTable             kEmpty;
    const QtRocket::Result<GoldenCAPlotTable>& table = QtRocket::Test::goldenCAPlotTable();
    if (!table)
    {
        ADD_FAILURE() << table.error().message;
        return kEmpty;
    }
    return *table;
}

/// What differs between the components of @p plot's rows and the first ones QtRocket offers for
/// their types on @p rocket.
[[nodiscard]] std::string offeredDifferences(const GoldenCAPlot&     plot,
                                             const QtRocket::Rocket& rocket)
{
    std::string report;
    for (const QtRocket::Test::GoldenCAPlotRow& row : plot.configuration.rows)
    {
        const std::vector<QtRocket::RocketComponent*> offered =
            CADataType::calculateComponentsForType(rocket.getSelectedConfiguration(),
                                                   CADataType::get(row.type));
        for (std::size_t i = 0; i < row.components.size(); ++i)
        {
            const std::string path = i < offered.size() ? QtRocket::Test::goldenPathOf(*offered[i])
                                                        : std::string{"none"};
            if (path != row.components[i].path)
            {
                report += std::format("{} {}: component {} is {}, QtRocket offers {}\n", plot.input,
                                      plot.plot, i, row.components[i].path, path);
            }
        }
    }
    return report;
}

/// QtRocket's preset with the components its row selector chooses on @p rocket (none chosen: the
/// rocket).
[[nodiscard]] CAPlotConfiguration presetOn(const QtRocket::Rocket& rocket)
{
    CAPlotConfiguration preset = CAPlotConfiguration::defaultConfigurations().front();
    for (std::size_t row = 0; row < preset.getDataCount(); ++row)
    {
        const std::vector<QtRocket::RocketComponent*> offered =
            CADataType::calculateComponentsForType(rocket.getSelectedConfiguration(),
                                                   preset.getType(row));
        preset.setPlotDataComponents(
            row, CAPlotConfiguration::retainValidComponentsOrRocket({}, offered));
    }
    return preset;
}

/// The comparison of every plot of the examples.
struct CAPlotRun
{
    std::size_t plots{0};
    std::size_t compared{0};
    std::string report;
};

/// The plots of one example, @p rocket, against the table.
void compareExample(CAPlotRun& run, const GoldenCAPlotTable& table, std::string_view input,
                    const QtRocket::Rocket& rocket, const QtRocket::Preferences& preferences)
{
    std::map<std::string, CADataBranch, std::less<>> sweeps;
    for (const std::string_view name : kPlots)
    {
        const GoldenCAPlot* plot = table.find(input, name);
        if (plot == nullptr)
        {
            run.report += std::format("{}: no plot {}\n", input, name);
            continue;
        }
        run.report += offeredDifferences(*plot, rocket);
        QtRocket::Result<CAPlotConfiguration> configuration =
            name == "preset" ? QtRocket::Result<CAPlotConfiguration>(presetOn(rocket))
                             : QtRocket::Test::goldenCAPlotConfiguration(*plot, rocket);
        if (!configuration)
        {
            run.report += std::format("{} {}: {}\n", input, name, configuration.error().message);
            continue;
        }
        if (!sweeps.contains(plot->sweep.name))
        {
            QtRocket::Result<CADataBranch> sweep =
                QtRocket::Test::goldenCAPlotSweep(*plot, table.conditions, rocket, preferences);
            if (!sweep)
            {
                run.report += std::format("{} {}: {}\n", input, name, sweep.error().message);
                continue;
            }
            sweeps.emplace(plot->sweep.name, std::move(*sweep));
        }
        const CAPlotModel model(std::string(kPlotTitle), sweeps.at(plot->sweep.name),
                                std::move(*configuration), rocket);
        const std::string report = QtRocket::Test::compareCAPlotModel(model, *plot, run.compared);
        if (!report.empty())
        {
            run.report += std::format("{} {}:\n{}", input, name, report);
        }
        run.plots++;
    }
}

/// Every example against the table.
[[nodiscard]] CAPlotRun examplesRun()
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const GoldenCAPlotTable&                table = tableOrFail();
    CAPlotRun                               run;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        const QtRocket::Result<QtRocket::LoadedDocument> loaded =
            QtRocket::Test::loadSettledGoldenExample(example);
        if (!loaded)
        {
            run.report += std::format("{}: {}\n", example.name, loaded.error().message);
            continue;
        }
        compareExample(run, table, example.name, loaded->document->getRocket(),
                       QtRocket::Test::goldenExampleEnvironment().preferences());
    }
    return run;
}

/// What the table's preset rows say that QtRocket's preset does not.
[[nodiscard]] std::string presetDifferences(const GoldenCAPlotTable& table)
{
    if (table.presets.size() != 1 || table.presets.front().rows.size() != 1)
    {
        return "the table has not OpenRocket's one preset of one row";
    }
    const QtRocket::Test::GoldenCAPlotPreset& expected = table.presets.front();
    const CAPlotConfiguration preset = CAPlotConfiguration::defaultConfigurations().front();
    std::string               report;
    if (expected.name != preset.getName() ||
        expected.domain != preset.getDomainAxisType().getId() ||
        expected.domainUnit != preset.getDomainAxisUnit().getUnit())
    {
        report += "the preset's name or domain\n";
    }
    const QtRocket::Test::GoldenCAPlotRow& row = expected.rows.front();
    if (row.type != preset.getType(0).getId() || row.unit != preset.getUnit(0).getUnit() ||
        row.axis != preset.getAxis(0) || preset.getComponents(0).has_value())
    {
        report += "the preset's row\n";
    }
    return report;
}

/// The plots whose table records a fix, "<input> <plot> <fixes>" each.
[[nodiscard]] std::vector<std::string> fixedPlots(const GoldenCAPlotTable& table)
{
    std::vector<std::string> fixed;
    for (const GoldenCAPlot& plot : table.plots)
    {
        std::string fixes;
        for (const std::string& fix : plot.fixes)
        {
            fixes += ' ';
            fixes += fix;
        }
        if (!fixes.empty() && (plot.plot != "negative" && plot.plot != "roll-rate"))
        {
            fixed.push_back(std::format("{} {}{}", plot.input, plot.plot, fixes));
        }
    }
    return fixed;
}

TEST(CAPlotGoldenTable, TheTableIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenCAPlotTable&                               table = tableOrFail();
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value());
    EXPECT_EQ(table.schemaVersion, QtRocket::Test::kGoldenCAPlotSchemaVersion);
    EXPECT_EQ(table.openrocketCommit, goldens->openrocketCommit);
    EXPECT_FALSE(table.dirty);
    EXPECT_EQ(table.plots.size(), 16 * kPlots.size());
    EXPECT_EQ(presetDifferences(table), "");
}

TEST(CAPlotGoldenTable, TheConditionsAreTheComponentAnalysisGoldensFixedOnes)
{
    const GoldenCAPlotTable&                                  table = tableOrFail();
    const QtRocket::Result<QtRocket::Test::GoldenCAManifest>& manifest =
        QtRocket::Test::goldenCAManifest();
    ASSERT_TRUE(manifest.has_value());
    EXPECT_EQ(table.conditions.theta, manifest->fixed.theta);
    EXPECT_EQ(table.conditions.aoa, manifest->fixed.aoa);
    EXPECT_EQ(table.conditions.mach, manifest->fixed.mach);
    EXPECT_EQ(table.conditions.rollRate, manifest->fixed.rollRate);
}

// The fixes the table records: bug 129 on every plot of a total roll row ("negative" and
// "roll-rate" of every example), bug 131 on the all-negative rows, and the infinite extremes of
// "Tube fin rocket"'s roll damping over the Mach numbers, which OpenRocket cannot draw.
TEST(CAPlotGoldenTable, TheTableRecordsWhereQtRocketsFixesChangeOpenRocketsPlots)
{
    const GoldenCAPlotTable& table = tableOrFail();
    EXPECT_EQ(fixedPlots(table),
              std::vector<std::string>{
                  "example-tube-fin-rocket roll-damping-over-mach infinite-extreme"});
    const GoldenCAPlot* tubeFins = table.find("example-tube-fin-rocket", "roll-damping-over-mach");
    ASSERT_NE(tubeFins, nullptr);
    EXPECT_EQ(tubeFins->openRocket.value_or(QtRocket::Test::GoldenCAPlotOpenRocket{}).draw,
              "IllegalArgumentException: Must be finite.");
    const GoldenCAPlot* negative = table.find("example-a-simple-model-rocket", "negative");
    ASSERT_NE(negative, nullptr);
    EXPECT_EQ(negative->fixes, (std::vector<std::string>{"129", "131"}));
}

TEST(CAPlotGolden, TheExamplesAreOpenRockets)
{
    const CAPlotRun run = examplesRun();
    EXPECT_EQ(run.report, "");
    EXPECT_EQ(run.plots, 16 * kPlots.size());
    EXPECT_GT(run.compared, std::size_t{10000});
}

// Each golden value is compared: a changed one is reported, once.
TEST(CAPlotGoldenMutation, AChangedValueOrTextIsReported)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    const GoldenCAPlotTable&                table = tableOrFail();
    const GoldenCAPlot* golden = table.find("example-a-simple-model-rocket", "two-axes");
    ASSERT_NE(golden, nullptr);
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(exampleNamed("example-a-simple-model-rocket"));
    ASSERT_TRUE(loaded.has_value());
    const QtRocket::Rocket& rocket = loaded->document->getRocket();
    ASSERT_EQ(rocket.getName(), "A simple model rocket");
    QtRocket::Result<CAPlotConfiguration> configuration =
        QtRocket::Test::goldenCAPlotConfiguration(*golden, rocket);
    ASSERT_TRUE(configuration.has_value());
    QtRocket::Result<CADataBranch> sweep =
        QtRocket::Test::goldenCAPlotSweep(*golden, table.conditions, rocket,
                                          QtRocket::Test::goldenExampleEnvironment().preferences());
    ASSERT_TRUE(sweep.has_value());
    const CAPlotModel model(std::string(kPlotTitle), std::move(*sweep), std::move(*configuration),
                            rocket);

    GoldenCAPlot changed = *golden;
    changed.series.at(1).y.at(7) *= 1.0 + 1e-8;
    changed.toolTips.at(0).html += ' ';
    std::size_t       compared = 0;
    const std::string report   = QtRocket::Test::compareCAPlotModel(model, changed, compared);
    EXPECT_NE(report.find("series 1: y[7]: "), std::string::npos) << report;
    EXPECT_NE(report.find("the tool tip of point 0 of series 0: "), std::string::npos) << report;
    EXPECT_EQ(std::ranges::count(report, '\n'), 2) << report;

    std::size_t unchangedCompared = 0;
    EXPECT_EQ(QtRocket::Test::compareCAPlotModel(model, *golden, unchangedCompared), "");
    EXPECT_EQ(unchangedCompared, compared);
}

}  // namespace
