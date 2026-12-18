#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"

#include <optional>
#include <string>
#include <vector>

#include <QAbstractItemModelTester>
#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "MonteCarloMetricsTestSupport.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "unit/DefaultUnitsGuard.h"

// The "Output summary" table of OpenRocket's Monte Carlo metrics panel (MetricTableModel): its
// rows, texts and units on a hand-made result, under QAbstractItemModelTester. The panel's own
// tests (the golden results, the selection, the chart): MonteCarloMetricsPanelTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloMetricTableModelTest = Gui::Test::GuiTest;
using Model                          = MonteCarloMetricTableModel;

/// The branch "Rocket" of the hand-made result.
[[nodiscard]] MonteCarloFlightBranch rocketBranch()
{
    return {std::string(Gui::Test::kHandMadeBranchId), 0,
            std::string(Gui::Test::kHandMadeBranchName)};
}

/// The chart model of @p model's row @p row; a failure and an empty model without one.
[[nodiscard]] const MonteCarloMetricPlotModel& rowModelOf(const Model& model, int row)
{
    static const MonteCarloMetricPlotModel kNoRow(MonteCarloMetricPlotModel::Input{},
                                                  unitGroup(UnitGroupId::DISTANCE).getSIUnit());
    const MonteCarloMetricPlotModel* const found = model.row(row);
    if (found == nullptr)
    {
        ADD_FAILURE() << "no row " << row;
        return kNoRow;
    }
    return *found;
}

/// The texts of @p model's row @p row.
[[nodiscard]] QStringList metricRowTexts(const Model& model, int row)
{
    QStringList texts;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        texts.push_back(model.index(row, column).data().toString());
    }
    return texts;
}

/// The header texts of @p model's columns.
[[nodiscard]] QStringList metricHeadersOf(const Model& model)
{
    QStringList headers;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        headers.push_back(model.headerData(column, Qt::Horizontal).toString());
    }
    return headers;
}

/// The column tool tips, in the columns' order.
[[nodiscard]] QStringList metricColumnToolTips()
{
    QStringList tips;
    for (int column = 0; column < Model::kColumnCount; ++column)
    {
        tips.push_back(Model::columnToolTip(column));
    }
    return tips;
}

TEST_F(MonteCarloMetricTableModelTest, ItPassesQAbstractItemModelTester)
{
    Model                          model(Gui::Test::handMadeMetricsResult(), "Sim A");
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_EQ(model.columnCount(), 8);
    model.setBranch(rocketBranch());
    EXPECT_EQ(model.rowCount(), 4);
    model.setBranch(std::nullopt);
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_FALSE(model.branch().has_value());
}

TEST_F(MonteCarloMetricTableModelTest, TheHeadersAndToolTipsAreJavas)
{
    Model model(Gui::Test::handMadeMetricsResult(), "Sim A");
    model.setBranch(rocketBranch());
    EXPECT_EQ(
        metricHeadersOf(model),
        (QStringList{QStringLiteral("Metric"), QStringLiteral("Nominal"), QStringLiteral("Mean"),
                     QStringLiteral("Median"), QStringLiteral("Std. dev."), QStringLiteral("P5"),
                     QStringLiteral("P95"), QStringLiteral("Valid runs")}));
    EXPECT_EQ(
        metricColumnToolTips(),
        (QStringList{
            QStringLiteral(
                "Flight output being summarized; its display unit is shown beside its name."),
            QStringLiteral("Value from the unmodified reference simulation."),
            QStringLiteral("Arithmetic mean across valid dispersed runs."),
            QStringLiteral("Middle value across valid dispersed runs."),
            QStringLiteral("Sample standard deviation across valid dispersed runs."),
            QStringLiteral(
                "5th percentile; about 5% of valid dispersed runs are at or below this value."),
            QStringLiteral(
                "95th percentile; about 95% of valid dispersed runs are at or below this value."),
            QStringLiteral("Dispersed runs with a finite value for this metric, out of all "
                           "configured runs.")}));
    EXPECT_TRUE(Model::columnToolTip(8).isEmpty());
    EXPECT_TRUE(Model::columnToolTip(-1).isEmpty());
}

TEST_F(MonteCarloMetricTableModelTest, TheRowsAreTheBranchsMetricsWithJavasTexts)
{
    Model model(Gui::Test::handMadeMetricsResult(), "Sim A");
    model.setBranch(rocketBranch());
    ASSERT_EQ(model.rowCount(), 4);
    // The apogee of runs 1-3 (run 4 failed): mean 100.1667, sample deviation 10.0042, the nearest
    // ranks of 5 % and 95 % of three values the first and the last.
    EXPECT_EQ(
        metricRowTexts(model, 0),
        (QStringList{QStringLiteral("Apogee (m)"), QStringLiteral("100"), QStringLiteral("100.167"),
                     QStringLiteral("100.5"), QStringLiteral("10.004"), QStringLiteral("90"),
                     QStringLiteral("110"), QStringLiteral("3 / 4")}));
    EXPECT_EQ(
        metricRowTexts(model, 1),
        (QStringList{QStringLiteral("Maximum velocity (m/s)"), QStringLiteral("50"),
                     QStringLiteral("48.375"), QStringLiteral("48.375"), QStringLiteral("4.066"),
                     QStringLiteral("45.5"), QStringLiteral("51.25"), QStringLiteral("2 / 4")}));
    // The nominal value alone: no statistics.
    EXPECT_EQ(metricRowTexts(model, 2),
              (QStringList{QStringLiteral("Time to apogee (s)"), QStringLiteral("12"), QString(),
                           QString(), QString(), QString(), QString(), QStringLiteral("0 / 4")}));
    // One value and no nominal value: no deviation of one value.
    EXPECT_EQ(metricRowTexts(model, 3),
              (QStringList{QStringLiteral("Flight time (s)"), QString(), QStringLiteral("20"),
                           QStringLiteral("20"), QStringLiteral("0"), QStringLiteral("20"),
                           QStringLiteral("20"), QStringLiteral("1 / 4")}));
}

TEST_F(MonteCarloMetricTableModelTest, EachRowIsItsMetricsChartModel)
{
    Model model(Gui::Test::handMadeMetricsResult(), "Sim A");
    model.setBranch(rocketBranch());
    ASSERT_NE(model.row(0), nullptr);
    const MonteCarloMetricPlotModel& apogee = rowModelOf(model, 0);
    EXPECT_EQ(apogee.metric(), MonteCarloMetric::APOGEE_ALTITUDE);
    EXPECT_EQ(apogee.branchName(), "Rocket");
    EXPECT_EQ(apogee.values(), (std::vector<double>{90.0, 110.0, 100.5}));
    EXPECT_EQ(apogee.nominal(), 100.0);
    EXPECT_EQ(apogee.exportName(), "Sim A-Rocket-apogee_altitude");
    EXPECT_TRUE(apogee.hasChart());
    // The chart's texts are the GUI's.
    EXPECT_EQ(apogee.title(MonteCarloMetricPlotModel::PlotType::HISTOGRAM),
              "Monte Carlo histogram \xE2\x80\x94 Apogee");
    const MonteCarloMetricPlotModel& timeToApogee = rowModelOf(model, 2);
    EXPECT_FALSE(timeToApogee.statistics().has_value());
    EXPECT_FALSE(timeToApogee.hasChart());
    EXPECT_EQ(model.row(4), nullptr);
    EXPECT_EQ(model.row(-1), nullptr);
}

TEST_F(MonteCarloMetricTableModelTest, TheUnitsAreTheDefaultsWhenTheBranchIsSet)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("ft"));
    Model model(Gui::Test::handMadeMetricsResult(), "Sim A");
    model.setBranch(rocketBranch());
    // 100 m is 328.084 ft; 90 m 295.276 ft.
    EXPECT_EQ(model.index(0, Model::kMetricColumn).data().toString(),
              QStringLiteral("Apogee (ft)"));
    EXPECT_EQ(model.index(0, Model::kNominalColumn).data().toString(), QStringLiteral("328.084"));
    EXPECT_EQ(model.index(0, Model::kP5Column).data().toString(), QStringLiteral("295.276"));
    EXPECT_EQ(rowModelOf(model, 0).unitSymbol(), "ft");

    // A unit changed later shows when the branch is set again (Java reads it in setBranch()).
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("m"));
    EXPECT_EQ(model.index(0, Model::kMetricColumn).data().toString(),
              QStringLiteral("Apogee (ft)"));
    model.setBranch(rocketBranch());
    EXPECT_EQ(model.index(0, Model::kMetricColumn).data().toString(), QStringLiteral("Apogee (m)"));
}

TEST_F(MonteCarloMetricTableModelTest, NothingIsEditableAndABranchWithoutMetricsHasNoRow)
{
    Model model(Gui::Test::handMadeMetricsResult(), "Sim A");
    model.setBranch(rocketBranch());
    const Qt::ItemFlags flags = model.flags(model.index(0, 0));
    EXPECT_TRUE(flags.testFlag(Qt::ItemIsSelectable));
    EXPECT_TRUE(flags.testFlag(Qt::ItemIsEnabled));
    EXPECT_FALSE(flags.testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(model.index(0, 0).data(Qt::ToolTipRole).isValid());

    Model empty(Gui::Test::metricsFreeResult(), "Sim B");
    empty.setBranch(rocketBranch());
    EXPECT_EQ(empty.rowCount(), 0);
}

TEST_F(MonteCarloMetricTableModelTest, ANullResultIsABug)
{
    EXPECT_THROW(Model(nullptr, "x"), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
