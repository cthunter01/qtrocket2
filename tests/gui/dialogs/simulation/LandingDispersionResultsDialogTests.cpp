#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QByteArray>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLatin1Char>
#include <QModelIndex>
#include <QModelIndexList>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QTableView>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtGlobal>

#include <gtest/gtest.h>
#include <rocketplot/Axis.h>
#include <rocketplot/PlotWidget.h>
#include <rocketplot/Range.h>

#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "MonteCarloMetricsTestSupport.h"
#include "QtRocket/file/LandingDispersionCsvExport.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableSorter.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloMetricsPanel.h"
#include "QtRocket/gui/plot/LandingDispersionPlot.h"
#include "QtRocket/gui/plot/MonteCarloMetricPlot.h"
#include "QtRocket/gui/plot/PlotExport.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/HeaderToolTipTable.h"
#include "QtRocket/plot/LandingDispersionPlotModel.h"
#include "QtRocket/plot/MonteCarloMetricPlotModel.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "goldens/GoldenMonteCarlo.h"
#include "unit/DefaultUnitsGuard.h"

// OpenRocket's Monte Carlo results dialog (swing gui/simulation/LandingDispersionResultsDialog):
// its landing tab (the body, the chart, the summary, the run table sorted by value: OpenRocket
// bug 157) and its exports, on hand-made results and on OpenRocket's own results of the
// monte-carlo goldens (GoldenMonteCarloCase::result()), never on a fresh flight. The chart itself:
// tests/gui/plot/LandingDispersionPlotTests.cpp.

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionResultsDialogTest = Gui::Test::GuiTest;
using RunModel                           = LandingDispersionRunTableModel;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// How far a zoomed span may be from the factor times the span before: rocketplot keeps the chart
/// to scale, and widens one axis a little when the new tick labels change the plot area.
constexpr double kZoomTolerance = 0.03;

/// The settings of @p runs runs with the seed @p seed; a failure is a failed test.
[[nodiscard]] MonteCarloSettings resultSettings(int runs, std::int32_t seed)
{
    auto built = MonteCarloSettings::builder(seed).runCount(runs).build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(0).build().value();
    }
    return *built;
}

/// A landing of the body "Main".
[[nodiscard]] LandingPoint mainLanding(double east, double north)
{
    return {"main", 0, "Main", east, north};
}

/// Three runs of the body "Main": the nominal one at (1, -2), run 1 at (10.5, 3), run 2 at
/// (9.2, -1), run 3 failed ("Motor CATO"); 1234 ms, the seed 42.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> threeRunsResult()
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(42), {mainLanding(1.0, -2.0)},
                                      120.5, 30.25, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 11, {}), {mainLanding(10.5, 3.0)}, 110.0,
                                    29.0, std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 12, {}), {mainLanding(9.2, -1.0)}, 125.25,
                                     31.5, std::nullopt);
    const MonteCarloRunResult third(MonteCarloSample(3, 13, {}), {}, kNaN, kNaN,
                                    std::string("Motor CATO"));
    return std::make_shared<const MonteCarloResult>(resultSettings(3, 42), nominal,
                                                    std::vector{first, second, third}, 1234);
}

/// Two runs of "Main" at (3, 4) and (-3, -4), its nominal landing at (0, 5).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> symmetricResult()
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(5), {mainLanding(0.0, 5.0)}, 50.0,
                                      10.0, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}), {mainLanding(3.0, 4.0)}, 50.0, 10.0,
                                    std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 2, {}), {mainLanding(-3.0, -4.0)}, 50.0,
                                     10.0, std::nullopt);
    return std::make_shared<const MonteCarloResult>(resultSettings(2, 5), nominal,
                                                    std::vector{first, second}, 0);
}

/// A result in which nothing landed: two runs without landing points, the second failed.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> nothingLandedResult()
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(9), {}, 5.0, 2.0, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}), {}, 5.0, 2.0, std::nullopt);
    const MonteCarloRunResult second(MonteCarloSample(2, 2, {}), {}, kNaN, kNaN,
                                     std::string("Out of range"));
    return std::make_shared<const MonteCarloResult>(resultSettings(2, 9), nominal,
                                                    std::vector{first, second}, 0);
}

/// OpenRocket's own result of the golden case @p name; null, with a failure, without it.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> goldenResult(std::string_view name)
{
    const Result<QtRocket::Test::GoldenMonteCarloCase> golden =
        QtRocket::Test::loadGoldenMonteCarloCase(name);
    if (!golden.has_value())
    {
        ADD_FAILURE() << golden.error().toString();
        return nullptr;
    }
    return std::make_shared<const MonteCarloResult>(golden->result());
}

/// A dialog of @p result of the simulation "Sim A" over the test's services.
class ResultsDialogUnderTest
{
public:
    explicit ResultsDialogUnderTest(std::shared_ptr<const MonteCarloResult> result,
                                    QString simulationName = QStringLiteral("Sim A"))
      : m_dialog(m_services.services(), std::move(simulationName), std::move(result))
    {
    }

    [[nodiscard]] LandingDispersionResultsDialog&       dialog() noexcept { return m_dialog; }
    [[nodiscard]] const LandingDispersionResultsDialog& dialog() const noexcept { return m_dialog; }
    [[nodiscard]] Gui::Test::TestGuiServices&           services() noexcept { return m_services; }

    /// The texts of the run table's column @p column in the view's order.
    [[nodiscard]] QStringList column(int column) const
    {
        const QAbstractItemModel& view = m_dialog.runSorter();
        QStringList               texts;
        for (int row = 0; row < view.rowCount(); ++row)
        {
            texts.push_back(view.index(row, column).data(Qt::DisplayRole).toString());
        }
        return texts;
    }

    /// The texts of the run table's row @p row as the view shows it.
    [[nodiscard]] QStringList row(int row) const
    {
        const QAbstractItemModel& view = m_dialog.runSorter();
        QStringList               texts;
        for (int column = 0; column < view.columnCount(); ++column)
        {
            texts.push_back(view.index(row, column).data(Qt::DisplayRole).toString());
        }
        return texts;
    }

    /// A click on the header of @p column.
    void clickHeader(int column)
    {
        Q_EMIT m_dialog.runTable().horizontalHeader()->sectionClicked(column);
    }

private:
    Gui::Test::TestGuiServices     m_services;
    LandingDispersionResultsDialog m_dialog;
};

/// The run column's texts of the rows in the order given.
[[nodiscard]] QStringList runs(std::initializer_list<const char*> names)
{
    QStringList texts;
    for (const char* const name : names)
    {
        texts.push_back(QString::fromLatin1(name));
    }
    return texts;
}

/// A save answer of the file @p name in @p directory.
[[nodiscard]] UserPrompts::SaveFileAnswer saveAnswerIn(const QtRocket::Test::TempDir& directory,
                                                       std::string_view               name)
{
    return {.file               = directory.resolve(pathFromUtf8(name)),
            .directory          = directory.path(),
            .saveSimulationData = std::nullopt,
            .selectedNameFilter = {}};
}

/// What LandingDispersionCsvExport writes for @p result.
[[nodiscard]] std::string exportedCsvText(const MonteCarloResult& result)
{
    std::ostringstream text;
    const Result<void> written = LandingDispersionCsvExport::write(text, result);
    EXPECT_TRUE(written.has_value());
    return text.str();
}

/// Whether @p button is one of the chart's controls: an icon that takes no focus
/// (createChartButton()).
[[nodiscard]] testing::AssertionResult isChartButton(const QPushButton& button)
{
    if (button.focusPolicy() != Qt::NoFocus || button.icon().isNull() || button.autoDefault())
    {
        return testing::AssertionFailure()
               << QtStrings::toUtf8(button.objectName()) << " takes the focus or has no icon";
    }
    return testing::AssertionSuccess();
}

/// The header texts of @p model's columns.
[[nodiscard]] QStringList headersOf(const QAbstractItemModel& model)
{
    QStringList headers;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        headers.push_back(model.headerData(column, Qt::Horizontal).toString());
    }
    return headers;
}

/// The tool tips @p table's header shows over each of its columns.
[[nodiscard]] QStringList headerToolTipsOf(const HeaderToolTipTable& table)
{
    const QHeaderView& header = *table.horizontalHeader();
    QStringList        tips;
    for (int column = 0; column < header.count(); ++column)
    {
        tips.push_back(table.headerToolTipAt(header.sectionPosition(column) + 2));
    }
    return tips;
}

/// Chooses the body @p index of @p result in @p dialog's combo box and tells whether the dialog
/// shows it: the chart of its landings, its summary, its table.
[[nodiscard]] testing::AssertionResult showsTheBody(const LandingDispersionResultsDialog& dialog,
                                                    const MonteCarloResult& result, int index)
{
    dialog.bodyCombo().setCurrentIndex(index);
    const LandingBody  body     = result.getLandingBodies().at(static_cast<std::size_t>(index));
    const LandingBody* selected = dialog.selectedBody();
    if (selected == nullptr || selected->bodyId() != body.bodyId())
    {
        return testing::AssertionFailure() << "another body chosen than " << body.branchName();
    }
    // The chart of the body.
    const LandingDispersionPlotModel& model = dialog.plot().model();
    if (!model.body().has_value() ||
        model.body().value_or(LandingBody(9, "none")).bodyId() != body.bodyId() ||
        model.landingPoints().size() != result.getLandingPoints(body.bodyId()).size())
    {
        return testing::AssertionFailure() << "the chart of another body";
    }
    // Its summary.
    const QString summary = dialog.summaryArea().toPlainText();
    if (!summary.startsWith(QtStrings::fromUtf8(body.branchName()) + QLatin1Char('\n')) ||
        summary != LandingDispersionResultsDialog::summaryText(
                       model, result, unitGroup(UnitGroupId::DISTANCE).getDefaultUnit()))
    {
        return testing::AssertionFailure() << "the summary " << QtStrings::toUtf8(summary);
    }
    // Its table: the body's landing of run 1, in metres.
    const LandingPoint* const landing =
        result.getRunResults().front().getLandingPoint(body.bodyId());
    const QModelIndex east = dialog.runModel().index(1, RunModel::kEastColumn);
    if (!dialog.runModel().body().has_value() || landing == nullptr ||
        east.data(RunModel::kSortValueRole).toDouble() != landing->east() ||
        dialog.runModel().index(1, RunModel::kStatusColumn).data().toString() !=
            QStringLiteral("Success"))
    {
        return testing::AssertionFailure() << "the table of another body";
    }
    return testing::AssertionSuccess();
}

// ------------------------------------------------------------------------------------ layout

TEST_F(LandingDispersionResultsDialogTest, ItIsOpenRocketsWindow)
{
    ResultsDialogUnderTest                test(threeRunsResult());
    const LandingDispersionResultsDialog& dialog = test.dialog();
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Monte Carlo results \u2014 Sim A"));
    EXPECT_EQ(dialog.objectName(), QStringLiteral("LandingDispersionResultsDialog"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.size(), QSize(900, 680));
    EXPECT_EQ(dialog.minimumSize(), QSize(700, 520));
    // The landing tab, then the metrics panel's (the metrics panel's own tests:
    // MonteCarloMetricsPanelTests.cpp).
    ASSERT_EQ(dialog.resultTabs().count(), 2);
    EXPECT_EQ(dialog.resultTabs().tabText(0), QStringLiteral("Landing dispersion"));
    EXPECT_EQ(dialog.resultTabs().tabText(1), QStringLiteral("Flight metrics"));
    EXPECT_EQ(dialog.resultTabs().widget(LandingDispersionResultsDialog::kMetricsTab),
              &dialog.metricsPanel());
    EXPECT_EQ(dialog.metricsPanel().objectName(), QStringLiteral("metricsPanel"));
    EXPECT_EQ(dialog.metricsPanel().simulationName(), QStringLiteral("Sim A"));
    EXPECT_EQ(&dialog.metricsPanel().monteCarloResult(), &dialog.monteCarloResult());
    EXPECT_EQ(dialog.resultTabs().objectName(), QStringLiteral("resultTabs"));

    EXPECT_EQ(dialog.seedLabel().text(), QStringLiteral("Seed: 42"));
    EXPECT_EQ(dialog.runtimeLabel().text(), QStringLiteral("Analysis runtime: 1.2 s"));
    EXPECT_EQ(dialog.runtimeLabel().toolTip(),
              QStringLiteral(
                  "Wall-clock time for the nominal trajectory and all 3 dispersed trajectories"));
    EXPECT_EQ(dialog.exportPlotButton().text(), QStringLiteral("Export plot\u2026"));
    EXPECT_EQ(dialog.exportRunsButton().text(), QStringLiteral("Export all runs as CSV\u2026"));
    EXPECT_EQ(dialog.exportRunsButton().toolTip(),
              QStringLiteral("Export the nominal and dispersed runs, sampled inputs, flight "
                             "metrics, branch details, failures, and seeds to a CSV file."));
    EXPECT_EQ(dialog.closeButton().text(), QStringLiteral("Close"));
    EXPECT_TRUE(dialog.closeButton().isDefault());
    EXPECT_FALSE(dialog.exportPlotButton().autoDefault());
    EXPECT_FALSE(dialog.exportRunsButton().autoDefault());

    EXPECT_EQ(dialog.zoomInButton().toolTip(), QStringLiteral("Zoom in"));
    EXPECT_EQ(dialog.fitButton().toolTip(), QStringLiteral("Fit all landings"));
    EXPECT_EQ(dialog.zoomOutButton().toolTip(), QStringLiteral("Zoom out"));
    EXPECT_TRUE(isChartButton(dialog.zoomInButton()));
    EXPECT_TRUE(isChartButton(dialog.fitButton()));
    EXPECT_TRUE(isChartButton(dialog.zoomOutButton()));
    const auto* const help = dialog.findChild<QLabel*>(QStringLiteral("chartHelp"));
    ASSERT_NE(help, nullptr);
    EXPECT_EQ(help->text(), QStringLiteral("Drag to pan; use the mouse wheel or buttons to zoom."));
    const auto* const body = dialog.findChild<QLabel*>(QStringLiteral("bodyLabel"));
    ASSERT_NE(body, nullptr);
    EXPECT_EQ(body->text(), QStringLiteral("Landing body:"));
    EXPECT_GE(dialog.bodyCombo().minimumWidth(), 220);
    EXPECT_TRUE(dialog.summaryArea().isReadOnly());
}

TEST_F(LandingDispersionResultsDialogTest, TheRunTableShowsEveryTrajectoryOfTheBody)
{
    const ResultsDialogUnderTest test(threeRunsResult());
    const QAbstractItemModel&    model   = test.dialog().runModel();
    const QStringList            headers = headersOf(model);
    EXPECT_EQ(headers, (QStringList{QStringLiteral("Run"), QStringLiteral("Status"),
                                    QStringLiteral("East (m)"), QStringLiteral("North (m)"),
                                    QStringLiteral("Range (m)"), QStringLiteral("Max altitude (m)"),
                                    QStringLiteral("Flight time (s)")}));
    EXPECT_EQ(test.row(0),
              (QStringList{QStringLiteral("Nominal"), QStringLiteral("Success"),
                           QStringLiteral("1"), QStringLiteral("-2"), QStringLiteral("2.24"),
                           QStringLiteral("120.5"), QStringLiteral("30.25")}));
    EXPECT_EQ(test.row(1),
              (QStringList{QStringLiteral("1"), QStringLiteral("Success"), QStringLiteral("10.5"),
                           QStringLiteral("3"), QStringLiteral("10.92"), QStringLiteral("110"),
                           QStringLiteral("29")}));
    EXPECT_EQ(test.row(3), (QStringList{QStringLiteral("3"), QStringLiteral("Failed: Motor CATO"),
                                        QString(), QString(), QString(), QString(), QString()}));
    EXPECT_FALSE(model.flags(model.index(0, 0)).testFlag(Qt::ItemIsEditable));
    // No row numbers (a JTable has no row header); rows are selected whole.
    EXPECT_TRUE(test.dialog().runTable().verticalHeader()->isHidden());
    EXPECT_EQ(test.dialog().runTable().selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(test.dialog().runTable().editTriggers(), QAbstractItemView::NoEditTriggers);
}

TEST_F(LandingDispersionResultsDialogTest, TheHeadersToolTipsDescribeTheColumns)
{
    const ResultsDialogUnderTest test(threeRunsResult());
    const QStringList            tips = headerToolTipsOf(test.dialog().runTable());
    EXPECT_EQ(
        tips,
        (QStringList{
            QStringLiteral("Nominal reference trajectory or dispersed-run number."),
            QStringLiteral("Landing outcome for the selected body, including a failure reason "
                           "when available."),
            QStringLiteral(
                "Landing displacement east of the launch pad; negative values are west."),
            QStringLiteral(
                "Landing displacement north of the launch pad; negative values are south."),
            QStringLiteral("Horizontal distance from the launch pad to the landing point."),
            QStringLiteral("Maximum altitude reached during the run."),
            QStringLiteral("Total simulated flight time for the run.")}));
}

// ------------------------------------------------------------------------------ bug 157

// OpenRocket bug 157: OpenRocket sorts the numbers as text, "10.5" before "9.2" (runs Nominal,
// 1, 2 by East ascending after the empty cell); QtRocket sorts them by value.
TEST_F(LandingDispersionResultsDialogTest, Bug157TheNumbersSortByValue)
{
    ResultsDialogUnderTest test(threeRunsResult());
    test.clickHeader(RunModel::kEastColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "Nominal", "2", "1"}));
    EXPECT_EQ(test.column(RunModel::kEastColumn),
              (QStringList{QString(), QStringLiteral("1"), QStringLiteral("9.2"),
                           QStringLiteral("10.5")}));
    // Descending: the empty cell last.
    test.clickHeader(RunModel::kEastColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"1", "2", "Nominal", "3"}));

    // The range: 2.24, 9.25, 10.92 (text order: 10.92, 2.24, 9.25).
    test.clickHeader(RunModel::kRangeColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "Nominal", "2", "1"}));
    // The flight time: 29, 30.25, 31.5; the maximum altitude: 110, 120.5, 125.25.
    test.clickHeader(RunModel::kFlightTimeColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "1", "Nominal", "2"}));
    test.clickHeader(RunModel::kMaxAltitudeColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "1", "Nominal", "2"}));
    // The north: -2, -1, 3 (by value: a minus sorts as a number, not as a character).
    test.clickHeader(RunModel::kNorthColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "Nominal", "2", "1"}));
}

TEST_F(LandingDispersionResultsDialogTest, TheRunSortsByNumberAndTheStatusByText)
{
    ResultsDialogUnderTest test(threeRunsResult());
    // The model's order at first.
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"Nominal", "1", "2", "3"}));
    EXPECT_TRUE(test.dialog().runSorter().sortKeys().keys().empty());

    test.clickHeader(RunModel::kRunColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"Nominal", "1", "2", "3"}));
    test.clickHeader(RunModel::kRunColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "2", "1", "Nominal"}));
    EXPECT_EQ(test.dialog().runTable().horizontalHeader()->sortIndicatorSection(),
              RunModel::kRunColumn);
    EXPECT_EQ(test.dialog().runTable().horizontalHeader()->sortIndicatorOrder(),
              Qt::DescendingOrder);

    // "Failed: ..." before "Success"; equal texts keep the previous key's order (the run's,
    // descending), Java's secondary sort key.
    test.clickHeader(RunModel::kStatusColumn);
    EXPECT_EQ(test.column(RunModel::kRunColumn), runs({"3", "2", "1", "Nominal"}));
    EXPECT_EQ(test.column(RunModel::kStatusColumn).front(), QStringLiteral("Failed: Motor CATO"));
}

// ---------------------------------------------------------------------------- the bodies

TEST_F(LandingDispersionResultsDialogTest, TheBodyComboSwitchesTheChartSummaryAndTable)
{
    const std::shared_ptr<const MonteCarloResult> result = goldenResult("two-stage-high-power");
    ASSERT_NE(result, nullptr);
    ResultsDialogUnderTest                test(result, QStringLiteral("Simulation 1"));
    const LandingDispersionResultsDialog& dialog = test.dialog();
    const QComboBox&                      combo  = dialog.bodyCombo();
    ASSERT_EQ(combo.count(), 2);
    EXPECT_TRUE(combo.isEnabled());
    EXPECT_EQ(combo.itemText(0), QStringLiteral("Sustainer"));
    EXPECT_EQ(combo.itemText(1), QStringLiteral("Booster"));
    EXPECT_EQ(dialog.seedLabel().text(), QStringLiteral("Seed: 13579"));

    EXPECT_TRUE(showsTheBody(dialog, *result, 0));
    EXPECT_TRUE(showsTheBody(dialog, *result, 1));
    EXPECT_TRUE(showsTheBody(dialog, *result, 0));
    EXPECT_EQ(dialog.plot().model().title(), "Landing dispersion \xE2\x80\x94 Simulation 1");
}

TEST_F(LandingDispersionResultsDialogTest, WithoutABodyItSaysNothingLanded)
{
    const ResultsDialogUnderTest          test(nothingLandedResult());
    const LandingDispersionResultsDialog& dialog = test.dialog();
    EXPECT_EQ(dialog.bodyCombo().count(), 0);
    EXPECT_FALSE(dialog.bodyCombo().isEnabled());
    EXPECT_EQ(dialog.selectedBody(), nullptr);
    EXPECT_FALSE(dialog.plot().model().body().has_value());
    EXPECT_EQ(dialog.summaryArea().toPlainText(),
              QStringLiteral("No simulated body reached a recorded ground-hit event. Inspect the "
                             "run-status table and input ranges."));
    EXPECT_EQ(
        test.column(RunModel::kStatusColumn),
        (QStringList{QStringLiteral("No landing for body"), QStringLiteral("No landing for body"),
                     QStringLiteral("Failed: Out of range")}));
    EXPECT_EQ(test.column(RunModel::kMaxAltitudeColumn),
              (QStringList{QStringLiteral("5"), QStringLiteral("5"), QString()}));
}

// ------------------------------------------------------------------------------- summary

TEST_F(LandingDispersionResultsDialogTest, TheSummaryIsJavasText)
{
    const ResultsDialogUnderTest test(symmetricResult());
    const QString                expected = QStringLiteral(
        "Main\n----\n\n"
        "Dispersed landings: 2 / 2\n"
        "Missing or failed landings: 0\n\n"
        "Nominal landing\n"
        "East 0 m, north 5 m\n"
        "Range from pad: 5 m\n\n"
        "Mean dispersed landing\n"
        "East 0 m, north 0 m\n"
        "Range from pad: 0 m\n"
        "Bearing: 0\u00b0 clockwise from north\n\n"
        "Empirical R50 about mean: 5 m\n"
        "Empirical R90 about mean: 5 m\n"
        "Empirical R95 about mean: 5 m\n\n"
        "Full covariance-ellipse axes\n"
        "1\u03c3: 14.14 \u00d7 0 m, bearing 36.87\u00b0\n"
        "2\u03c3: 28.28 \u00d7 0 m, bearing 36.87\u00b0\n"
        "3\u03c3: 42.43 \u00d7 0 m, bearing 36.87\u00b0\n\n"
        "For a bivariate normal cloud, 1\u03c3/2\u03c3/3\u03c3 ellipses contain about "
        "39.3%/86.5%/98.9%.\nFor non-Gaussian clouds they are descriptive; use the empirical "
        "radii for containment.");
    EXPECT_EQ(test.dialog().summaryArea().toPlainText(), expected);
}

TEST_F(LandingDispersionResultsDialogTest, TheSummaryOfABodyThatNeverLandedSaysSo)
{
    // The body "Main" failed in the nominal trajectory and never landed in a run.
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(0), {mainLanding(1.0, 1.0)},
                                      {LandingBodyFailure("main", 0, "Main", "Broke")}, {}, kNaN,
                                      kNaN, std::nullopt);
    const MonteCarloRunResult first(MonteCarloSample(1, 1, {}), {}, kNaN, kNaN,
                                    std::string("Failed run"));
    const MonteCarloRunResult second(MonteCarloSample(2, 2, {}), {}, 7.0, 3.0, std::nullopt);
    const auto result = std::make_shared<const MonteCarloResult>(resultSettings(2, 0), nominal,
                                                                 std::vector{first, second}, 0);
    const ResultsDialogUnderTest test(result);
    EXPECT_EQ(test.dialog().summaryArea().toPlainText(),
              QStringLiteral("Main\n----\n\n"
                             "Dispersed landings: 0 / 2\n"
                             "Missing or failed landings: 2\n\n"
                             "Nominal trajectory has no landing point.\n\n"
                             "No dispersed run produced a landing for this body."));
    EXPECT_EQ(test.column(RunModel::kStatusColumn),
              (QStringList{QStringLiteral("Failed: Broke"), QStringLiteral("Failed: Failed run"),
                           QStringLiteral("No landing for body")}));
}

TEST_F(LandingDispersionResultsDialogTest, TheDistancesAreInTheDefaultUnit)
{
    const QtRocket::Test::DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("ft"));
    const ResultsDialogUnderTest test(symmetricResult());
    const QString                summary = test.dialog().summaryArea().toPlainText();
    // 5 m is 16.4 ft.
    EXPECT_TRUE(summary.contains(QStringLiteral("East 0 ft, north 16.4 ft\n")))
        << QtStrings::toUtf8(summary);
    EXPECT_EQ(test.dialog().runModel().headerData(RunModel::kEastColumn, Qt::Horizontal),
              QStringLiteral("East (ft)"));
    EXPECT_EQ(
        test.column(RunModel::kNorthColumn),
        (QStringList{QStringLiteral("16.4"), QStringLiteral("13.12"), QStringLiteral("-13.12")}));
    EXPECT_EQ(test.dialog().plot().model().unitSymbol(), "ft");
}

// ---------------------------------------------------------------------------------- chart

/// The span of the landing chart's x axis in @p dialog.
[[nodiscard]] double chartSpanOf(const LandingDispersionResultsDialog& dialog)
{
    const rocketplot::Range range = dialog.plot().plotWidget().xAxis()->range();
    return range.max - range.min;
}

TEST_F(LandingDispersionResultsDialogTest, TheZoomButtonsZoomTheChart)
{
    ResultsDialogUnderTest test(threeRunsResult());
    test.dialog().show();
    QCoreApplication::processEvents();
    // Shown, the chart fits all landings where the dialog's layouts put it (Java's pending fit,
    // invokeLater(): the layouts resize the chart more than once while the dialog shows).
    const rocketplot::PlotWidget&            chart = test.dialog().plot().plotWidget();
    const QSizeF                             area  = chart.plotArea().size();
    const LandingDispersionPlotModel::Ranges fit =
        test.dialog().plot().model().fittedRanges(area.width() / area.height());
    const double fitted = chartSpanOf(test.dialog());
    EXPECT_NEAR(fitted, fit.x.upper - fit.x.lower, fitted * 1e-9);

    QTest::mouseClick(&test.dialog().zoomInButton(), Qt::LeftButton);
    EXPECT_NEAR(chartSpanOf(test.dialog()), fitted * 0.8, fitted * kZoomTolerance);
    QTest::mouseClick(&test.dialog().fitButton(), Qt::LeftButton);
    EXPECT_NEAR(chartSpanOf(test.dialog()), fitted, fitted * 1e-9);
    QTest::mouseClick(&test.dialog().zoomOutButton(), Qt::LeftButton);
    EXPECT_NEAR(chartSpanOf(test.dialog()), fitted / 0.8, fitted * kZoomTolerance);
    // A shown chart is exported at its size.
    EXPECT_EQ(test.dialog().plot().exportSize(), chart.size());
    test.dialog().close();
}

// ------------------------------------------------------------------------------- the keys

/// Whether @p table selects exactly the rows @p rows (of the view) and leads the cell of the row
/// @p leadRow and the model column @p leadColumn (JTable's lead: the current index).
[[nodiscard]] testing::AssertionResult selectsAndLeads(const QTableView&       table,
                                                       const std::vector<int>& rows, int leadRow,
                                                       int leadColumn)
{
    std::vector<int> selected;
    for (const QModelIndex& index : table.selectionModel()->selectedRows())
    {
        selected.push_back(index.row());
    }
    std::ranges::sort(selected);
    const QModelIndex lead = table.currentIndex();
    if (selected != rows || lead.row() != leadRow || lead.column() != leadColumn)
    {
        testing::AssertionResult failure = testing::AssertionFailure();
        failure << "rows selected:";
        for (const int row : selected)
        {
            failure << " " << row;
        }
        return failure << "; the lead at row " << lead.row() << ", column " << lead.column();
    }
    return testing::AssertionSuccess();
}

TEST_F(LandingDispersionResultsDialogTest, EnterInTheRunTableMovesToAnotherCellAndClosesNothing)
{
    ResultsDialogUnderTest test(threeRunsResult());
    test.dialog().show();
    QTableView& table = test.dialog().runTable();
    // Nothing selected at first: Enter selects the first row (no lead column: the first cell), and
    // the default button Close is not pressed.
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(test.dialog().isVisible());
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, RunModel::kRunColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsAndLeads(table, {1}, 1, RunModel::kRunColumn));
    QTest::keyClick(&table, Qt::Key_Return, Qt::ShiftModifier);
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, RunModel::kRunColumn));
    // Typed text searches nothing (a JTable's keys): the run "3" is not selected.
    QTest::keyClick(&table, Qt::Key_3);
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, RunModel::kRunColumn));
    // Several rows selected: the lead moves through them, down the column and on to the next one,
    // and the selection stays.
    QItemSelectionModel& selection = *table.selectionModel();
    selection.select(table.model()->index(1, 0),
                     QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    selection.select(table.model()->index(2, 0),
                     QItemSelectionModel::Select | QItemSelectionModel::Rows);
    selection.setCurrentIndex(table.model()->index(1, 0), QItemSelectionModel::NoUpdate);
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsAndLeads(table, {1, 2}, 2, RunModel::kRunColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsAndLeads(table, {1, 2}, 1, RunModel::kStatusColumn));
    EXPECT_TRUE(test.dialog().isVisible());
    test.dialog().close();
}

TEST_F(LandingDispersionResultsDialogTest, EnterInTheMetricsTableMovesToAnotherCellAndClosesNothing)
{
    ResultsDialogUnderTest test(Gui::Test::handMadeMetricsResult());
    test.dialog().show();
    test.dialog().resultTabs().setCurrentIndex(LandingDispersionResultsDialog::kMetricsTab);
    const MonteCarloMetricsPanel& panel = test.dialog().metricsPanel();
    QTableView&                   table = panel.metricTable();
    // The first row is selected without a lead column (setRowSelectionInterval(0, 0)): the first
    // Enter leads its first cell, the next one goes down, and the chart follows the row.
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(test.dialog().isVisible());
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, MonteCarloMetricTableModel::kMetricColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(selectsAndLeads(table, {1}, 1, MonteCarloMetricTableModel::kMetricColumn));
    EXPECT_EQ(panel.selectedRow(), 1);
    QTest::keyClick(&table, Qt::Key_Enter, Qt::KeypadModifier | Qt::ShiftModifier);
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, MonteCarloMetricTableModel::kMetricColumn));
    // Typed text searches nothing.
    QTest::keyClick(&table, Qt::Key_T);
    EXPECT_TRUE(selectsAndLeads(table, {0}, 0, MonteCarloMetricTableModel::kMetricColumn));
    EXPECT_TRUE(test.dialog().isVisible());
    test.dialog().close();
}

// -------------------------------------------------------------------------------- exports

TEST_F(LandingDispersionResultsDialogTest, ExportAllRunsWritesTheCsvExport)
{
    const std::shared_ptr<const MonteCarloResult> result = threeRunsResult();
    ResultsDialogUnderTest                        test(result, QStringLiteral("Sim A/1"));
    const QtRocket::Test::TempDir                 directory;
    const QtRocket::Test::TempDir                 elsewhere;
    test.services().preferences().setDefaultDirectory(elsewhere.path());
    // A name without the suffix: forceExtension(file, "csv").
    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "runs"));
    EXPECT_TRUE(test.dialog().exportCsv());

    ASSERT_EQ(test.services().prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request =
        test.services().prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Export Monte Carlo runs"));
    EXPECT_EQ(request.nameFilters, QStringList{FileNames::csvFilter()});
    EXPECT_EQ(request.directory, elsewhere.path());
    EXPECT_EQ(request.fileName, QStringLiteral("Sim-A-1-monte-carlo.csv"));
    EXPECT_TRUE(request.refuseIllegalNames);
    EXPECT_FALSE(request.csvOptions.has_value());

    const Result<std::string> written = readTextFile(directory.resolve("runs.csv"));
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(*written, exportedCsvText(*result));
    // Nothing else asked; the default directory left as it is.
    EXPECT_EQ(test.services().prompts().prompts().size(), 1U);
    EXPECT_EQ(test.services().preferences().getDefaultDirectory(), std::optional(elsewhere.path()));
}

TEST_F(LandingDispersionResultsDialogTest, ExportAllRunsAsksBeforeReplacingAFile)
{
    ResultsDialogUnderTest        test(threeRunsResult());
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.write("runs.csv", "old");
    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "runs.csv"));
    test.services().prompts().answerOverwrite(false);
    EXPECT_FALSE(test.dialog().exportCsv());
    const Result<std::string> kept = readTextFile(file);
    ASSERT_TRUE(kept.has_value());
    EXPECT_EQ(*kept, "old");

    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "runs.csv"));
    test.services().prompts().answerOverwrite(true);
    EXPECT_TRUE(test.dialog().exportCsv());
    const Result<std::string> replaced = readTextFile(file);
    ASSERT_TRUE(replaced.has_value());
    EXPECT_EQ(*replaced, exportedCsvText(test.dialog().monteCarloResult()));
}

TEST_F(LandingDispersionResultsDialogTest, AFailedCsvExportShowsJavasError)
{
    ResultsDialogUnderTest        test(threeRunsResult());
    const QtRocket::Test::TempDir directory;
    // A folder that does not exist: the file cannot be opened.
    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "missing/runs.csv"));
    EXPECT_FALSE(test.dialog().exportCsv());
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& prompts =
        test.services().prompts().prompts();
    ASSERT_EQ(prompts.size(), 2U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts.back();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Export failed"));
    ASSERT_EQ(message.texts.size(), 2);
    EXPECT_EQ(message.texts.front(), QStringLiteral("ERROR"));
    EXPECT_TRUE(
        message.texts.back().startsWith(QStringLiteral("Could not write the Monte Carlo CSV: ")))
        << QtStrings::toUtf8(message.texts.back());
}

TEST_F(LandingDispersionResultsDialogTest, ExportPlotWritesTheChartScaledUp)
{
    ResultsDialogUnderTest        test(threeRunsResult(), QStringLiteral("Sim A"));
    const QtRocket::Test::TempDir directory;
    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "chart"));
    // Never shown: Java's fallback size, 800 x 600, at exportScale(800) = 3.
    EXPECT_TRUE(test.dialog().exportPlot());

    ASSERT_EQ(test.services().prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request =
        test.services().prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Export Monte Carlo plot"));
    EXPECT_EQ(request.nameFilters, QStringList{FileNames::pngFilter()});
    EXPECT_EQ(request.fileName, QStringLiteral("Sim-A-Main-landing-dispersion.png"));
    EXPECT_TRUE(request.refuseIllegalNames);

    const Gui::Test::ImageReadback image = Gui::Test::readImageFile(directory.resolve("chart.png"));
    ASSERT_TRUE(image.valid) << QtStrings::toUtf8(image.error);
    EXPECT_EQ(image.format, QByteArray("png"));
    EXPECT_EQ(image.size, QSize(2400, 1800));
    const auto dotsPerMeter =
        static_cast<int>(std::lround(PlotExport::kDevicePixelsPerInch * 3 / 0.0254));
    EXPECT_EQ(image.image.dotsPerMeterX(), dotsPerMeter);
}

TEST_F(LandingDispersionResultsDialogTest, ExportPlotOnTheMetricsTabWritesTheMetricChart)
{
    const std::shared_ptr<const MonteCarloResult> result = goldenResult("two-stage-high-power");
    ASSERT_NE(result, nullptr);
    ResultsDialogUnderTest        test(result, QStringLiteral("Simulation 1"));
    const QtRocket::Test::TempDir directory;
    test.dialog().resultTabs().setCurrentIndex(LandingDispersionResultsDialog::kMetricsTab);
    // The booster's maximum velocity as a box plot.
    test.dialog().metricsPanel().branchCombo().setCurrentIndex(1);
    test.dialog().metricsPanel().metricTable().selectRow(1);
    test.dialog().metricsPanel().plotTypeCombo().setCurrentIndex(1);
    test.services().prompts().answerSaveFile(saveAnswerIn(directory, "metric"));
    EXPECT_TRUE(test.dialog().exportPlot());

    ASSERT_EQ(test.services().prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request =
        test.services().prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Export Monte Carlo plot"));
    EXPECT_EQ(request.nameFilters, QStringList{FileNames::pngFilter()});
    EXPECT_EQ(request.fileName, QStringLiteral("Simulation-1-Booster-maximum_velocity.png"));

    // Never shown: Java's fallback size, 800 x 600, at exportScale(800) = 3.
    const Gui::Test::ImageReadback image =
        Gui::Test::readImageFile(directory.resolve("metric.png"));
    ASSERT_TRUE(image.valid) << QtStrings::toUtf8(image.error);
    EXPECT_EQ(image.size, QSize(2400, 1800));
    EXPECT_EQ(test.dialog().metricsPanel().plot().plotType(),
              MonteCarloMetricPlotModel::PlotType::BOX_PLOT);
}

// ------------------------------------------------------------------------------ show, close

/// Whether @p dialog (which may be null) is shown as a window of its own over @p window, modal to
/// the application.
[[nodiscard]] testing::AssertionResult isShownModalOver(
    const LandingDispersionResultsDialog* dialog, const QWidget& window)
{
    if (dialog == nullptr)
    {
        return testing::AssertionFailure() << "no dialog";
    }
    if (!dialog->isVisible() || dialog->parentWidget() != &window || !dialog->isWindow() ||
        dialog->windowModality() != Qt::ApplicationModal)
    {
        return testing::AssertionFailure() << "not shown as a modal window over the window";
    }
    return testing::AssertionSuccess();
}

/// Closes @p dialog (which may be null) with its Close button.
void clickClose(const LandingDispersionResultsDialog* dialog)
{
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "no dialog";
        return;
    }
    QTest::mouseClick(&dialog->closeButton(), Qt::LeftButton);
}

TEST_F(LandingDispersionResultsDialogTest, ShowResultsShowsItModalAndCloseDeletesIt)
{
    QWidget                                        window;
    const Gui::Test::TestGuiServices               services;
    const QPointer<LandingDispersionResultsDialog> dialog(
        &LandingDispersionResultsDialog::showResults(services.services(), QStringLiteral("Sim A"),
                                                     threeRunsResult(), window));
    EXPECT_TRUE(isShownModalOver(dialog.data(), window));
    clickClose(dialog.data());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(dialog.isNull());
}

TEST_F(LandingDispersionResultsDialogTest, ANullResultIsABug)
{
    const Gui::Test::TestGuiServices services;
    EXPECT_THROW(LandingDispersionResultsDialog(services.services(), QStringLiteral("x"), nullptr),
                 BugError);
}

}  // namespace

}  // namespace QtRocket::Gui
