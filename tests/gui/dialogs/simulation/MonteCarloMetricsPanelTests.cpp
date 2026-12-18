#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <QAbstractItemView>
#include <QComboBox>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLatin1Char>
#include <QSize>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "MonteCarloMetricsTestSupport.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenMonteCarlo.h"

// OpenRocket's Monte Carlo metrics panel (swing gui/simulation/MonteCarloMetricsPanel): the
// branch and the kind of chart, the metrics table and the chart of its selected row, on
// OpenRocket's own results of the monte-carlo goldens (GoldenMonteCarloCase::result(), whose
// statistics the table shows as OpenRocket computed them) and on hand-made results, never on a
// fresh flight. The table's own tests: MonteCarloMetricTableModelTests.cpp; the chart's:
// tests/gui/plot/MonteCarloMetricPlotTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloMetricsPanelTest = Gui::Test::GuiTest;
using PlotType                   = MonteCarloMetricPlotModel::PlotType;
using TableModel                 = MonteCarloMetricTableModel;

/// The golden case of two branches (the sustainer and the booster), 10 runs, the seed 13579.
constexpr std::string_view kTwoStageCase = "two-stage-high-power";

/// A panel of @p result of the simulation @p simulationName.
class MetricsPanelUnderTest
{
public:
    explicit MetricsPanelUnderTest(std::shared_ptr<const MonteCarloResult> result,
                                   QString simulationName = QStringLiteral("Simulation 1"))
      : m_panel(std::move(simulationName), std::move(result))
    {
    }

    [[nodiscard]] MonteCarloMetricsPanel&       panel() noexcept { return m_panel; }
    [[nodiscard]] const MonteCarloMetricsPanel& panel() const noexcept { return m_panel; }

    /// The chart's model now; a failure and nullptr without one.
    [[nodiscard]] const MonteCarloMetricPlotModel* chartModel() const
    {
        const std::optional<MonteCarloMetricPlotModel>& model = m_panel.plot().model();
        return model.has_value() ? &*model : nullptr;
    }

    /// Selects the table's row @p row, as a click does.
    void selectRow(int row) { m_panel.metricTable().selectRow(row); }

    /// Chooses the item @p index of @p combo, as a user does.
    static void choose(QComboBox& combo, int index)
    {
        combo.setCurrentIndex(index);
        Q_EMIT combo.activated(index);
    }

private:
    MonteCarloMetricsPanel m_panel;
};

/// The name of the branch @p panel's combo box chooses; empty for none.
[[nodiscard]] std::string selectedBranchNameOf(const MonteCarloMetricsPanel& panel)
{
    const MonteCarloFlightBranch* const branch = panel.selectedBranch();
    return branch == nullptr ? std::string() : branch->branchName();
}

/// Whether @p panel has the label @p name with the text @p text, the buddy of @p buddy.
[[nodiscard]] testing::AssertionResult hasLabel(const MonteCarloMetricsPanel& panel,
                                                const QString& name, const QString& text,
                                                const QWidget& buddy)
{
    const auto* const label = panel.findChild<QLabel*>(name);
    if (label == nullptr)
    {
        return testing::AssertionFailure() << "no label " << QtStrings::toUtf8(name);
    }
    if (label->text() != text || label->buddy() != &buddy)
    {
        return testing::AssertionFailure() << "the label " << QtStrings::toUtf8(label->text());
    }
    return testing::AssertionSuccess();
}

/// Whether @p panel splits the table's box "Output summary" (at least 150 high) and the chart
/// vertically, neither collapsible (the JSplitPane of buildPanel()).
[[nodiscard]] testing::AssertionResult hasJavasSplit(const MonteCarloMetricsPanel& panel)
{
    const auto* const box   = panel.findChild<QGroupBox*>(QStringLiteral("tableScrollPane"));
    const auto* const split = panel.findChild<QSplitter*>(QStringLiteral("splitPane"));
    if (box == nullptr || split == nullptr)
    {
        return testing::AssertionFailure() << "no box or split";
    }
    if (box->title() != QStringLiteral("Output summary") || box->minimumHeight() != 150)
    {
        return testing::AssertionFailure() << "the box " << QtStrings::toUtf8(box->title());
    }
    if (split->orientation() != Qt::Vertical || split->childrenCollapsible() ||
        split->count() != 2 || split->widget(0) != box || split->widget(1) != &panel.plot())
    {
        return testing::AssertionFailure() << "another split";
    }
    return testing::AssertionSuccess();
}

/// The texts of the combo box @p combo's items.
[[nodiscard]] QStringList itemsOf(const QComboBox& combo)
{
    QStringList items;
    for (int index = 0; index < combo.count(); ++index)
    {
        items.push_back(combo.itemText(index));
    }
    return items;
}

/// The texts of the panel's table's column @p column.
[[nodiscard]] QStringList metricColumnOf(const MonteCarloMetricsPanel& panel, int column)
{
    const TableModel& model = panel.tableModel();
    QStringList       texts;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        texts.push_back(model.index(row, column).data().toString());
    }
    return texts;
}

/// The tool tips the table's header shows over each of its columns.
[[nodiscard]] QStringList metricHeaderToolTipsOf(const HeaderToolTipTable& table)
{
    const QHeaderView& header = *table.horizontalHeader();
    QStringList        tips;
    for (int column = 0; column < header.count(); ++column)
    {
        tips.push_back(table.headerToolTipAt(header.sectionPosition(column) + 2));
    }
    return tips;
}

/// Java's FORMAT ("0.###") of @p value (SI) in the default unit of @p metric's group.
[[nodiscard]] QString javaCell(MonteCarloMetric metric, double value)
{
    static const DecimalFormat kFormat("0.###");
    const Unit&                unit = unitGroup(monteCarloMetricUnitGroup(metric)).getDefaultUnit();
    return QtStrings::fromUtf8(kFormat.format(unit.toUnit(value)));
}

/// The statistics OpenRocket computed of @p metric of the branch @p branchId in @p golden; null
/// without them.
[[nodiscard]] const QtRocket::Test::GoldenMonteCarloMetricStatistics* goldenStatisticsOf(
    const QtRocket::Test::GoldenMonteCarloCase& golden, const std::string& branchId,
    MonteCarloMetric metric)
{
    for (const QtRocket::Test::GoldenMonteCarloMetricStatistics& statistics : golden.metrics)
    {
        if (statistics.branchId == branchId && statistics.metric == metric)
        {
            return &statistics;
        }
    }
    return nullptr;
}

/// OpenRocket's getQuantile(@p probability) in @p statistics; NaN without it.
[[nodiscard]] double goldenQuantileOf(
    const QtRocket::Test::GoldenMonteCarloMetricStatistics& statistics, double probability)
{
    for (const auto& [p, value] : statistics.quantiles)
    {
        if (p == probability)
        {
            return value;
        }
    }
    ADD_FAILURE() << "no quantile " << probability;
    return 0.0;
}

/// The cells OpenRocket's table shows for @p statistics with the nominal value @p nominal, of
/// @p runCount runs.
[[nodiscard]] QStringList javaMetricRow(
    const QtRocket::Test::GoldenMonteCarloMetricStatistics& statistics, double nominal,
    int runCount)
{
    const MonteCarloMetric metric = statistics.metric;
    const Unit&            unit   = unitGroup(monteCarloMetricUnitGroup(metric)).getDefaultUnit();
    return {MonteCarloMetricPlot::metricLabel(metric) + QStringLiteral(" (") +
                QtStrings::fromUtf8(unit.getUnit()) + QLatin1Char(')'),
            javaCell(metric, nominal),
            javaCell(metric, statistics.mean),
            javaCell(metric, statistics.median),
            javaCell(metric, statistics.standardDeviation),
            javaCell(metric, goldenQuantileOf(statistics, 0.05)),
            javaCell(metric, goldenQuantileOf(statistics, 0.95)),
            QStringLiteral("%1 / %2").arg(statistics.sampleCount).arg(runCount)};
}

/// Whether @p panel's table shows, for the branch it shows, every metric OpenRocket listed of it in
/// @p golden with the statistics OpenRocket computed (all valid there), in the metrics' order.
[[nodiscard]] testing::AssertionResult showsOpenRocketsStatistics(
    const MonteCarloMetricsPanel& panel, const QtRocket::Test::GoldenMonteCarloCase& golden)
{
    const MonteCarloFlightBranch* const branch = panel.selectedBranch();
    if (branch == nullptr)
    {
        return testing::AssertionFailure() << "no branch";
    }
    const MonteCarloResult&             result = panel.monteCarloResult();
    const MonteCarloBranchResult* const nominal =
        result.getNominalResult().getBranchResult(branch->branchId());
    const TableModel& model = panel.tableModel();
    if (nominal == nullptr || model.rowCount() != static_cast<int>(kMonteCarloMetricCount))
    {
        return testing::AssertionFailure()
               << model.rowCount() << " rows of " << branch->branchName();
    }
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const MonteCarloMetric metric = kAllMonteCarloMetrics.at(static_cast<std::size_t>(row));
        const QtRocket::Test::GoldenMonteCarloMetricStatistics* const statistics =
            goldenStatisticsOf(golden, branch->branchId(), metric);
        if (statistics == nullptr || model.row(row) == nullptr ||
            model.row(row)->metric() != metric)
        {
            return testing::AssertionFailure() << "row " << row << " is no golden metric";
        }
        QStringList texts;
        for (int column = 0; column < TableModel::kColumnCount; ++column)
        {
            texts.push_back(model.index(row, column).data().toString());
        }
        const QStringList expected = javaMetricRow(*statistics, nominal->getMetric(metric),
                                                   result.getSettings().getRunCount());
        if (texts != expected)
        {
            return testing::AssertionFailure()
                   << "row " << row << ": " << QtStrings::toUtf8(texts.join(QLatin1Char('|')))
                   << " instead of " << QtStrings::toUtf8(expected.join(QLatin1Char('|')));
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p test's chart is the histogram or box plot (@p type) of @p metric of the branch
/// @p branchName.
[[nodiscard]] testing::AssertionResult chartsTheMetric(const MetricsPanelUnderTest& test,
                                                       MonteCarloMetric             metric,
                                                       const std::string& branchName, PlotType type)
{
    const MonteCarloMetricPlotModel* const model = test.chartModel();
    const MonteCarloMetricPlot&            plot  = test.panel().plot();
    if (model == nullptr || !plot.hasChart())
    {
        return testing::AssertionFailure() << "no chart";
    }
    if (model->metric() != metric || model->branchName() != branchName || plot.plotType() != type ||
        test.panel().plotType() != type)
    {
        return testing::AssertionFailure()
               << "the chart of " << model->valueAxisLabel() << " of " << model->branchName();
    }
    if ((type == PlotType::BOX_PLOT) != (plot.box() != nullptr) ||
        (type == PlotType::HISTOGRAM) != (plot.bars() != nullptr))
    {
        return testing::AssertionFailure() << "another kind of chart";
    }
    return testing::AssertionSuccess();
}

// ---------------------------------------------------------------------------------- layout

TEST_F(MonteCarloMetricsPanelTest, ItIsOpenRocketsPanel)
{
    const std::shared_ptr<const MonteCarloResult> result =
        Gui::Test::goldenMetricsResult(kTwoStageCase);
    ASSERT_NE(result, nullptr);
    const MetricsPanelUnderTest   test(result);
    const MonteCarloMetricsPanel& panel = test.panel();
    EXPECT_EQ(panel.objectName(), QStringLiteral("metricsPanel"));
    EXPECT_TRUE(hasLabel(panel, QStringLiteral("branchLabel"), QStringLiteral("Flight branch:"),
                         panel.branchCombo()));
    EXPECT_TRUE(hasLabel(panel, QStringLiteral("plotTypeLabel"), QStringLiteral("Plot:"),
                         panel.plotTypeCombo()));
    EXPECT_EQ(panel.seedLabel().text(), QStringLiteral("Seed: 13579"));
    EXPECT_EQ(panel.branchCombo().objectName(), QStringLiteral("branchCombo"));
    EXPECT_EQ(itemsOf(panel.branchCombo()),
              (QStringList{QStringLiteral("Sustainer"), QStringLiteral("Booster")}));
    EXPECT_TRUE(panel.branchCombo().isEnabled());
    EXPECT_GE(panel.branchCombo().minimumWidth(), 220);
    EXPECT_EQ(panel.plotTypeCombo().objectName(), QStringLiteral("plotTypeCombo"));
    EXPECT_EQ(itemsOf(panel.plotTypeCombo()),
              (QStringList{QStringLiteral("Histogram"), QStringLiteral("Box plot")}));

    EXPECT_TRUE(hasJavasSplit(panel));
    EXPECT_EQ(panel.plot().minimumSize(), QSize(340, 260));
    EXPECT_EQ(panel.plot().objectName(), QStringLiteral("chartPanel"));
}

TEST_F(MonteCarloMetricsPanelTest, TheTableSelectsOneWholeRowAndSortsNothing)
{
    const MetricsPanelUnderTest test(Gui::Test::handMadeMetricsResult());
    const HeaderToolTipTable&   table = test.panel().metricTable();
    EXPECT_EQ(table.objectName(), QStringLiteral("metricTable"));
    EXPECT_EQ(table.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(table.selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(table.editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_FALSE(table.isSortingEnabled());
    EXPECT_TRUE(table.verticalHeader()->isHidden());
    EXPECT_EQ(table.columnWidth(TableModel::kMetricColumn), 175);
    EXPECT_EQ(table.columnWidth(TableModel::kNominalColumn), 75);
    EXPECT_EQ(table.model(), &test.panel().tableModel());
    EXPECT_EQ(metricHeaderToolTipsOf(table),
              (QStringList{TableModel::columnToolTip(0), TableModel::columnToolTip(1),
                           TableModel::columnToolTip(2), TableModel::columnToolTip(3),
                           TableModel::columnToolTip(4), TableModel::columnToolTip(5),
                           TableModel::columnToolTip(6), TableModel::columnToolTip(7)}));
    EXPECT_EQ(metricHeaderToolTipsOf(table).front(),
              QStringLiteral(
                  "Flight output being summarized; its display unit is shown beside its name."));
}

// ------------------------------------------------------------------------- golden results

TEST_F(MonteCarloMetricsPanelTest, TheTableShowsOpenRocketsStatisticsOfBothBranches)
{
    const Result<QtRocket::Test::GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase(kTwoStageCase);
    ASSERT_TRUE(golden.has_value()) << golden.error().toString();
    MetricsPanelUnderTest test(std::make_shared<const MonteCarloResult>(golden->result()));
    EXPECT_TRUE(showsOpenRocketsStatistics(test.panel(), *golden));
    MetricsPanelUnderTest::choose(test.panel().branchCombo(), 1);
    EXPECT_TRUE(showsOpenRocketsStatistics(test.panel(), *golden));
    // The sustainer's apogee: OpenRocket's mean 654.0771, deviation 42.3598, P5 601.2121.
    MetricsPanelUnderTest::choose(test.panel().branchCombo(), 0);
    const QStringList apogee{
        test.panel().tableModel().index(0, TableModel::kMeanColumn).data().toString(),
        test.panel().tableModel().index(0, TableModel::kStandardDeviationColumn).data().toString(),
        test.panel().tableModel().index(0, TableModel::kP5Column).data().toString(),
        test.panel().tableModel().index(0, TableModel::kValidColumn).data().toString()};
    EXPECT_EQ(apogee, (QStringList{QStringLiteral("654.077"), QStringLiteral("42.36"),
                                   QStringLiteral("601.212"), QStringLiteral("10 / 10")}));
}

TEST_F(MonteCarloMetricsPanelTest, AtFirstTheFirstBranchsFirstMetricIsAHistogram)
{
    const std::shared_ptr<const MonteCarloResult> result =
        Gui::Test::goldenMetricsResult(kTwoStageCase);
    ASSERT_NE(result, nullptr);
    const MetricsPanelUnderTest test(result);
    EXPECT_EQ(test.panel().selectedRow(), 0);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::APOGEE_ALTITUDE, "Sustainer", PlotType::HISTOGRAM));
    EXPECT_EQ(test.panel().exportName(), "Simulation 1-Sustainer-apogee_altitude");
    EXPECT_EQ(metricColumnOf(test.panel(), TableModel::kMetricColumn),
              (QStringList{QStringLiteral("Apogee (m)"), QStringLiteral("Maximum velocity (m/s)"),
                           QStringLiteral("Maximum Mach number (\u200b)"),
                           QStringLiteral("Maximum acceleration (m/s\u00b2)"),
                           QStringLiteral("Time to apogee (s)"), QStringLiteral("Flight time (s)"),
                           QStringLiteral("Landing velocity (m/s)")}));
}

// --------------------------------------------------------------------------- the controls

TEST_F(MonteCarloMetricsPanelTest, ARowAndAKindOfChartChartTheirMetric)
{
    const std::shared_ptr<const MonteCarloResult> result =
        Gui::Test::goldenMetricsResult(kTwoStageCase);
    ASSERT_NE(result, nullptr);
    MetricsPanelUnderTest test(result);
    test.selectRow(2);
    EXPECT_EQ(test.panel().selectedRow(), 2);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::MAXIMUM_MACH, "Sustainer", PlotType::HISTOGRAM));
    MetricsPanelUnderTest::choose(test.panel().plotTypeCombo(), 1);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::MAXIMUM_MACH, "Sustainer", PlotType::BOX_PLOT));
    // The kind of chart stays for the next row.
    test.selectRow(5);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::FLIGHT_TIME, "Sustainer", PlotType::BOX_PLOT));
    EXPECT_EQ(test.panel().exportName(), "Simulation 1-Sustainer-flight_time");
    MetricsPanelUnderTest::choose(test.panel().plotTypeCombo(), 0);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::FLIGHT_TIME, "Sustainer", PlotType::HISTOGRAM));
}

TEST_F(MonteCarloMetricsPanelTest, ABranchShowsItsMetricsAndSelectsTheFirst)
{
    const std::shared_ptr<const MonteCarloResult> result =
        Gui::Test::goldenMetricsResult(kTwoStageCase);
    ASSERT_NE(result, nullptr);
    MetricsPanelUnderTest test(result);
    test.selectRow(4);
    MetricsPanelUnderTest::choose(test.panel().branchCombo(), 1);
    EXPECT_EQ(selectedBranchNameOf(test.panel()), "Booster");
    EXPECT_EQ(
        test.panel().tableModel().branch().value_or(MonteCarloFlightBranch("", 0, "")).branchName(),
        "Booster");
    EXPECT_EQ(test.panel().selectedRow(), 0);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::APOGEE_ALTITUDE, "Booster", PlotType::HISTOGRAM));
    EXPECT_EQ(test.panel().exportName(), "Simulation 1-Booster-apogee_altitude");
}

TEST_F(MonteCarloMetricsPanelTest, WithoutASelectedRowThePlaceholderShows)
{
    MetricsPanelUnderTest test(Gui::Test::handMadeMetricsResult(), QStringLiteral("Sim A"));
    test.panel().metricTable().clearSelection();
    EXPECT_EQ(test.panel().selectedRow(), -1);
    EXPECT_FALSE(test.panel().plot().hasChart());
    EXPECT_FALSE(test.panel().plot().model().has_value());
    EXPECT_EQ(test.panel().plot().plotWidget().title(),
              QStringLiteral("No flight metric available"));
    EXPECT_EQ(test.panel().exportName(), "Sim A-Rocket-metrics");
}

TEST_F(MonteCarloMetricsPanelTest, AMetricWithoutValidValuesShowsThePlaceholder)
{
    // The time to apogee has a nominal value alone (Java's row without statistics).
    MetricsPanelUnderTest test(Gui::Test::handMadeMetricsResult(), QStringLiteral("Sim A"));
    test.selectRow(2);
    EXPECT_FALSE(test.panel().plot().hasChart());
    EXPECT_EQ(test.panel().plot().plotWidget().title(),
              QStringLiteral("No flight metric available"));
    EXPECT_EQ(test.panel().exportName(), "Sim A-Rocket-time_to_apogee");
    // The apogee's chart again.
    test.selectRow(0);
    EXPECT_TRUE(
        chartsTheMetric(test, MonteCarloMetric::APOGEE_ALTITUDE, "Rocket", PlotType::HISTOGRAM));
}

TEST_F(MonteCarloMetricsPanelTest, WithoutBranchesOrMetricsNothingIsCharted)
{
    // No branch: the combo box empty and disabled, no rows (Java's null branch).
    const MetricsPanelUnderTest none(Gui::Test::branchlessResult(), QStringLiteral("Sim B"));
    EXPECT_EQ(none.panel().branchCombo().count(), 0);
    EXPECT_FALSE(none.panel().branchCombo().isEnabled());
    EXPECT_EQ(none.panel().selectedBranch(), nullptr);
    EXPECT_EQ(none.panel().tableModel().rowCount(), 0);
    EXPECT_FALSE(none.panel().plot().hasChart());
    EXPECT_EQ(none.panel().exportName(), "Sim B-flight-metrics");

    // A branch without metrics: no rows.
    const MetricsPanelUnderTest empty(Gui::Test::metricsFreeResult(), QStringLiteral("Sim C"));
    EXPECT_TRUE(empty.panel().branchCombo().isEnabled());
    EXPECT_EQ(empty.panel().tableModel().rowCount(), 0);
    EXPECT_EQ(empty.panel().selectedRow(), -1);
    EXPECT_FALSE(empty.panel().plot().hasChart());
    EXPECT_EQ(empty.panel().exportName(), "Sim C-Rocket-metrics");
}

TEST_F(MonteCarloMetricsPanelTest, ANullResultIsABug)
{
    EXPECT_THROW(MonteCarloMetricsPanel(QStringLiteral("x"), nullptr), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
