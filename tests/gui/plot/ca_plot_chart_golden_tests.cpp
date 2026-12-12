// The component analysis plot of the GUI (CAPlot over rocketplot) against OpenRocket's own
// component analysis plots of its example designs (the core's goldens, tests/data/goldens/plots/
// ca-plots.json, read through tests/core/plot/CAPlotGoldens.h): the five plots of a few examples
// (the plot panel's preset "Total CD vs. Mach number" and four custom configurations, among them
// an all-negative row, OpenRocket bug 131, and "Tube fin rocket"'s infinite roll damping, which
// OpenRocket cannot draw), each over QtRocket's own sweep of the selected configuration at the
// table's conditions, drawn and read back without pixels (plot/PlotReadback.h) and compared as
// plot/CAPlotGoldenChecks.h says: the model, the titles, the axes' labels and home ranges, the
// series, the legend, the lines at zero and the readout. The core's golden test compares the
// model with every example (CAPlotGolden); the component analysis exit (run 4) draws the dialog's
// plots of every example.

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>

#include <QColor>
#include <QPoint>
#include <QString>

#include <gtest/gtest.h>
#include <rocketplot/LineSeries.h>

#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/plot/CAPlotConfiguration.h"
#include "QtRocket/plot/CAPlotModel.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "TestGuiServices.h"
#include "goldens/GoldenExamples.h"
#include "plot/CAPlotGoldenChecks.h"
#include "plot/CAPlotGoldens.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::GoldenCAPlot;
using QtRocket::Test::GoldenCAPlotTable;

/// The plots of every example, in the table's order.
constexpr std::array<std::string_view, 5> kPlots{"preset", "two-axes", "negative",
                                                 "roll-damping-over-mach", "roll-rate"};

/// The title the Plot / Export tab gives its plots (CAPlotPanel.lbl.PlotTitle).
constexpr std::string_view kPlotTitle = "Component Analysis Plot";

constexpr int kPlotWidth  = 900;
constexpr int kPlotHeight = 700;

/// An example whose plots are compared.
struct ChartExample
{
    /// Its golden input.
    const char* input;
    /// The test's name (GoogleTest's, without spaces).
    const char* name;
};

// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const ChartExample& example, std::ostream* out)
{
    *out << example.name;
}

/// One stage and the simplest design; three stages; tube fins (an infinite value).
constexpr std::array kChartExamples{
    ChartExample{.input = "example-a-simple-model-rocket", .name = "a_simple_model_rocket"},
    ChartExample{.input = "example-three-stage-low-power-rocket",
                 .name  = "three_stage_low_power_rocket"},
    ChartExample{.input = "example-tube-fin-rocket", .name = "tube_fin_rocket"},
};

/// A readout hook that shows nothing.
void silentReadout(const QPoint& /*globalPosition*/, const QString& /*text*/) { }

/// The table, or null with a test failure.
[[nodiscard]] const GoldenCAPlotTable* caPlotTableOrFail()
{
    const Result<GoldenCAPlotTable>& table = QtRocket::Test::goldenCAPlotTable();
    if (!table)
    {
        ADD_FAILURE() << table.error().message;
        return nullptr;
    }
    return &*table;
}

/// The comparison of the plots of an example.
struct ChartRun
{
    std::size_t plots{0};
    std::size_t compared{0};
    std::string report;
};

/// The sweeps of an example, by the table's names.
using Sweeps = std::map<std::string, CADataBranch, std::less<>>;

/// The model of @p golden on @p rocket over its sweep (made once into @p sweeps), or nullopt with
/// the reason in @p run.
[[nodiscard]] std::optional<CAPlotModel> goldenModel(ChartRun& run, Sweeps& sweeps,
                                                     const GoldenCAPlotTable& table,
                                                     const GoldenCAPlot&      golden,
                                                     const Rocket&            rocket)
{
    Result<CAPlotConfiguration> configuration =
        QtRocket::Test::goldenCAPlotConfiguration(golden, rocket);
    if (!configuration)
    {
        run.report +=
            std::format("{} {}: {}\n", golden.input, golden.plot, configuration.error().message);
        return std::nullopt;
    }
    if (!sweeps.contains(golden.sweep.name))
    {
        Result<CADataBranch> sweep = QtRocket::Test::goldenCAPlotSweep(
            golden, table.conditions, rocket,
            QtRocket::Test::goldenExampleEnvironment().preferences());
        if (!sweep)
        {
            run.report +=
                std::format("{} {}: {}\n", golden.input, golden.plot, sweep.error().message);
            return std::nullopt;
        }
        sweeps.emplace(golden.sweep.name, std::move(*sweep));
    }
    return CAPlotModel(std::string(kPlotTitle), sweeps.at(golden.sweep.name),
                       std::move(*configuration), rocket, CAPlot::translator());
}

/// The plots of the example @p input drawn and compared with the table.
[[nodiscard]] ChartRun chartRun(std::string_view input)
{
    ChartRun                                   run;
    const GoldenCAPlotTable* const             table   = caPlotTableOrFail();
    const QtRocket::Test::GoldenExample* const example = QtRocket::Test::findGoldenExample(input);
    if (table == nullptr || example == nullptr)
    {
        run.report = std::format("{}: no table or no example\n", input);
        return run;
    }
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded)
    {
        run.report = std::format("{}: {}\n", input, loaded.error().message);
        return run;
    }
    const Rocket&                    rocket = loaded->document->getRocket();
    const Gui::Test::TestGuiServices services;
    Sweeps                           sweeps;
    for (const std::string_view name : kPlots)
    {
        const GoldenCAPlot* const golden = table->find(input, name);
        if (golden == nullptr)
        {
            run.report += std::format("{}: no plot {}\n", input, name);
            continue;
        }
        std::optional<CAPlotModel> model = goldenModel(run, sweeps, *table, *golden, rocket);
        if (!model)
        {
            continue;
        }
        CAPlot plot(services.services(), std::move(*model), false);
        plot.resize(kPlotWidth, kPlotHeight);
        plot.setReadoutHook(silentReadout);
        const std::string report = Gui::Test::compareCAPlotChart(plot, *golden, run.compared);
        if (!report.empty())
        {
            run.report += std::format("{} {}:\n{}", input, name, report);
        }
        run.plots++;
    }
    return run;
}

class CAPlotChartGolden : public Gui::Test::GuiTest,
                          public ::testing::WithParamInterface<ChartExample>
{ };

using CAPlotChartGoldenMutation = Gui::Test::GuiTest;

}  // namespace

TEST_P(CAPlotChartGolden, EveryPlotIsDrawnAsOpenRocketsPlot)
{
    const ChartRun run = chartRun(GetParam().input);
    EXPECT_EQ(run.report, "");
    EXPECT_EQ(run.plots, kPlots.size());
    EXPECT_GT(run.compared, std::size_t{500});
}

INSTANTIATE_TEST_SUITE_P(Examples, CAPlotChartGolden, ::testing::ValuesIn(kChartExamples),
                         [](const ::testing::TestParamInfo<ChartExample>& example) {
                             return std::string(example.param.name);
                         });

// What the chart shows is compared besides its model: a series drawn in another colour, and one
// in another legend group, are reported, each once.
TEST_F(CAPlotChartGoldenMutation, AChangedChartIsReported)
{
    const GoldenCAPlotTable* const table = caPlotTableOrFail();
    ASSERT_NE(table, nullptr);
    const GoldenCAPlot* const golden = table->find("example-a-simple-model-rocket", "negative");
    ASSERT_NE(golden, nullptr);
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample("example-a-simple-model-rocket");
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    ASSERT_TRUE(loaded.has_value());
    ChartRun                   run;
    Sweeps                     sweeps;
    std::optional<CAPlotModel> model =
        goldenModel(run, sweeps, *table, *golden, loaded->document->getRocket());
    if (!model.has_value())
    {
        FAIL() << run.report;
    }
    const Gui::Test::TestGuiServices services;
    CAPlot                           plot(services.services(), std::move(*model), true);
    plot.resize(kPlotWidth, kPlotHeight);
    plot.setReadoutHook(silentReadout);
    std::size_t unchanged = 0;
    EXPECT_EQ(Gui::Test::compareCAPlotChart(plot, *golden, unchanged), "");

    rocketplot::LineSeries* const first  = plot.series(0);
    rocketplot::LineSeries* const second = plot.series(1);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    first->setColor(QColor::fromRgb(1, 2, 3));
    second->setLegendGroup(QStringLiteral("elsewhere"));
    std::size_t       compared = 0;
    const std::string report   = Gui::Test::compareCAPlotChart(plot, *golden, compared);
    EXPECT_NE(report.find("series 0: the colour: "), std::string::npos) << report;
    EXPECT_NE(report.find("series 1: the legend group: "), std::string::npos) << report;
    EXPECT_NE(report.find("legend entry 1: the group: "), std::string::npos) << report;
    EXPECT_EQ(std::ranges::count(report, '\n'), 3) << report;
    EXPECT_EQ(compared, unchanged);
}

}  // namespace QtRocket::Gui
