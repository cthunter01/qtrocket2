#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"

#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QAbstractItemModelTester>
#include <QHeaderView>
#include <QModelIndex>
#include <QString>
#include <QTableView>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableSorter.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"

// The Monte Carlo results dialog's run table (OpenRocket's RunTableModel and its TableRowSorter)
// under QAbstractItemModelTester, and its sort values (OpenRocket bug 157). The dialog's own
// tests (LandingDispersionResultsDialogTests.cpp) read the table through the dialog.

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionRunTableModelTest = Gui::Test::GuiTest;
using Model                              = LandingDispersionRunTableModel;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// Two runs of the body "Main", the second failed, and their nominal trajectory.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> twoRunsResult()
{
    auto settings = MonteCarloSettings::builder(3).runCount(2).build();
    if (!settings.has_value())
    {
        ADD_FAILURE() << settings.error().toString();
        return nullptr;
    }
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(3),
                                      {LandingPoint("main", 0, "Main", -4.0, 2.0)}, 100.0, 20.0,
                                      std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}),
                                    {LandingPoint("main", 0, "Main", 12.0, -5.0)}, 90.0, 19.0,
                                    std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 2, {}), {}, kNaN, kNaN,
                                     std::string("Boom"));
    return std::make_shared<const MonteCarloResult>(*settings, nominal, std::vector{first, second},
                                                    0);
}

[[nodiscard]] const Unit& metres()
{
    return unitGroup(UnitGroupId::DISTANCE).getSIUnit();
}

/// What the cell (@p row, @p column) of @p model sorts by.
[[nodiscard]] QVariant sortValueOf(const Model& model, int row, int column)
{
    return model.index(row, column).data(Model::kSortValueRole);
}

/// Whether the numbers of the row @p row of @p model are empty and sort as nothing.
[[nodiscard]] testing::AssertionResult hasOnlyEmptyNumbers(const Model& model, int row)
{
    for (int column = Model::kEastColumn; column < Model::kColumnCount; ++column)
    {
        if (sortValueOf(model, row, column).isValid() ||
            !model.index(row, column).data().toString().isEmpty())
        {
            return testing::AssertionFailure() << "a number in the column " << column;
        }
    }
    return testing::AssertionSuccess();
}

TEST_F(LandingDispersionRunTableModelTest, TheModelAndItsSorterPassQAbstractItemModelTester)
{
    const std::shared_ptr<const MonteCarloResult> result = twoRunsResult();
    ASSERT_NE(result, nullptr);
    Model                           model(result, metres());
    const QAbstractItemModelTester  tester(&model,
                                           QAbstractItemModelTester::FailureReportingMode::Warning);
    LandingDispersionRunTableSorter sorter(model, nullptr);
    const QAbstractItemModelTester  sorterTester(
        &sorter, QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_EQ(model.rowCount(), 3);
    EXPECT_EQ(model.columnCount(), Model::kColumnCount);
    model.setBody(LandingBody("main", 0, "Main"));
    sorter.toggleSortOrder(Model::kEastColumn);
    sorter.toggleSortOrder(Model::kStatusColumn);
    model.setBody(std::nullopt);
    EXPECT_EQ(sorter.rowCount(), 3);
}

// OpenRocket bug 157: OpenRocket's cells are the formatted texts, which its sorter compares as
// text; QtRocket's hold the values to sort by.
TEST_F(LandingDispersionRunTableModelTest, Bug157TheNumbersSortByTheirValues)
{
    const std::shared_ptr<const MonteCarloResult> result = twoRunsResult();
    ASSERT_NE(result, nullptr);
    Model model(result, metres());
    model.setBody(LandingBody("main", 0, "Main"));
    EXPECT_EQ(sortValueOf(model, 0, Model::kRunColumn), QVariant(0));
    EXPECT_EQ(sortValueOf(model, 2, Model::kRunColumn), QVariant(2));
    EXPECT_FALSE(sortValueOf(model, 0, Model::kStatusColumn).isValid());
    EXPECT_EQ(sortValueOf(model, 1, Model::kEastColumn), QVariant(12.0));
    EXPECT_EQ(sortValueOf(model, 1, Model::kNorthColumn), QVariant(-5.0));
    EXPECT_EQ(sortValueOf(model, 1, Model::kRangeColumn), QVariant(13.0));
    EXPECT_EQ(sortValueOf(model, 0, Model::kMaxAltitudeColumn), QVariant(100.0));
    EXPECT_EQ(sortValueOf(model, 0, Model::kFlightTimeColumn), QVariant(20.0));
    // The failed run's empty cells sort as nothing.
    EXPECT_TRUE(hasOnlyEmptyNumbers(model, 2));
    EXPECT_TRUE(Model::sortsAsText(Model::kStatusColumn));
    EXPECT_FALSE(Model::sortsAsText(Model::kEastColumn));
    EXPECT_FALSE(Model::sortsAsText(Model::kRunColumn));

    // By value: the failed run's empty cell, then -4, then 12.
    LandingDispersionRunTableSorter sorter(model, nullptr);
    sorter.toggleSortOrder(Model::kEastColumn);
    EXPECT_EQ(sorter.modelRow(0), 2);
    EXPECT_EQ(sorter.modelRow(1), 0);
    EXPECT_EQ(sorter.modelRow(2), 1);
    EXPECT_EQ(sorter.modelRow(3), -1);
}

TEST_F(LandingDispersionRunTableModelTest, ARowOutsideTheTableIsABug)
{
    const std::shared_ptr<const MonteCarloResult> result = twoRunsResult();
    ASSERT_NE(result, nullptr);
    const Model model(result, metres());
    EXPECT_EQ(model.run(0).sample().getRunNumber(), 0);
    EXPECT_EQ(model.run(2).sample().getRunNumber(), 2);
    EXPECT_THROW(static_cast<void>(model.run(3)), BugError);
    EXPECT_THROW(static_cast<void>(model.run(-1)), BugError);
    EXPECT_THROW(Model(nullptr, metres()), BugError);
    EXPECT_TRUE(Model::columnToolTip(Model::kColumnCount).isEmpty());
    EXPECT_FALSE(model.index(0, 0).data(Qt::ToolTipRole).isValid());
}

TEST_F(LandingDispersionRunTableModelTest, TheSorterFollowsItsHeader)
{
    const std::shared_ptr<const MonteCarloResult> result = twoRunsResult();
    ASSERT_NE(result, nullptr);
    Model                           model(result, metres());
    LandingDispersionRunTableSorter sorter(model, nullptr);
    QTableView                      view;
    view.setModel(&sorter);
    sorter.connectHeader(*view.horizontalHeader());
    EXPECT_TRUE(view.horizontalHeader()->isSortIndicatorShown());
    EXPECT_EQ(view.horizontalHeader()->sortIndicatorSection(), -1);
    Q_EMIT view.horizontalHeader()->sectionClicked(Model::kFlightTimeColumn);
    EXPECT_EQ(view.horizontalHeader()->sortIndicatorSection(), Model::kFlightTimeColumn);
    EXPECT_EQ(view.horizontalHeader()->sortIndicatorOrder(), Qt::AscendingOrder);
    // The failed run's empty flight time first, then 19 and 20.
    EXPECT_EQ(sorter.modelRow(0), 2);
    EXPECT_EQ(sorter.modelRow(1), 1);
    EXPECT_EQ(sorter.modelRow(2), 0);
    ASSERT_EQ(sorter.sortKeys().keys().size(), 1U);
    EXPECT_THROW(sorter.toggleSortOrder(Model::kColumnCount), BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
