// The question "Monte Carlo report simulations" (dialogs/print/MonteCarloReportOptionsDialog)
// against OpenRocket's (swing gui/dialogs/MonteCarloReportOptionsPanel.java in a JOptionPane): the
// mouse and the keys in its table, the setup dialogs it opens and what follows when they close, and
// its answers. MonteCarloReportTableModelTests.cpp holds the rules of the table;
// monte_carlo_report_options_golden_tests.cpp compares the panel with OpenRocket's own.

#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QModelIndexList>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QSize>
#include <QSpinBox>
#include <QString>
#include <QStyle>
#include <QStyleOption>
#include <QTest>
#include <QTimer>
#include <QWidget>
#include <Qt>
#include <QtCore/qtestsupport_core.h>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionDialog.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionResultsDialog.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/BugError.h"
#include "RecordingGuardHook.h"
#include "RecordingSimulationDialogs.h"
#include "TestGuiServices.h"
#include "dialogs/print/MonteCarloReportOptionsPins.h"
#include "figure/FigureMouse.h"

namespace QtRocket::Gui
{

namespace
{

using Dialog       = MonteCarloReportOptionsDialog;
using Model        = MonteCarloReportTableModel;
using SetupRequest = SimulationDialogs::LandingDispersionRequest;
using Gui::Test::clickAt;
using Gui::Test::monteCarloReportChosenNames;
using Gui::Test::monteCarloReportResult;
using Gui::Test::monteCarloReportRowLines;
using Gui::Test::monteCarloReportSettings;
using Gui::Test::NextModalDialog;
using Gui::Test::RecordingGuardHook;
using Gui::Test::secondClickAt;
using Gui::Test::sendMouse;
using Gui::Test::TestGuiServices;

using Lines = std::vector<std::string>;

using MonteCarloReportOptionsDialogTest = Gui::Test::GuiTest;

/// A design whose simulations "A", "B", ... have settings of the run counts given, or none, and
/// what the question over it needs. The setup dialogs it opens are recorded, and closed by the
/// test (setups()).
class QuestionCase final
{
public:
    explicit QuestionCase(const std::vector<std::optional<int>>& runs)
      : m_document(OpenRocketDocumentFactory::createNewRocket())
    {
        char name = 'A';
        for (const std::optional<int>& count : runs)
        {
            auto simulation = std::make_shared<Simulation>(m_document->getRocket(), m_preferences);
            simulation->setName(std::string(1, name++));
            if (count.has_value())
            {
                simulation->setLandingDispersionSettings(monteCarloReportSettings(*count));
            }
            m_document->addSimulation(std::move(simulation));
        }
        m_services.simulationDialogs().whileShowingLandingDispersion(
            [this](QWidget* /*parent*/, const SetupRequest& request) {
                m_setups.push_back(request);
            });
    }

    [[nodiscard]] TestGuiServices& services() noexcept { return m_services; }
    [[nodiscard]] QWidget&         window() noexcept { return *m_window; }
    /// The window goes, and every dialog over it.
    void                                          destroyWindow() noexcept { m_window.reset(); }
    [[nodiscard]] const Rocket&                   rocket() const { return m_document->getRocket(); }
    [[nodiscard]] LandingDispersionAnalysisCache& cache() noexcept { return m_cache; }
    [[nodiscard]] std::shared_ptr<Simulation>     simulation(std::size_t index) const
    {
        return m_document->getSimulations().at(index);
    }

    /// The request over the design's window.
    [[nodiscard]] Dialog::Request request()
    {
        return {.document            = m_document.get(),
                .window              = m_window.get(),
                .cache               = &m_cache,
                .pauseBackgroundRuns = [this](bool paused) { m_pauses.push_back(paused); }};
    }

    /// A question of request(), not shown.
    [[nodiscard]] std::unique_ptr<Dialog> dialog()
    {
        return std::make_unique<Dialog>(m_services.services(), request());
    }

    /// The setup dialogs' requests so far.
    [[nodiscard]] const std::vector<SetupRequest>& setups() const noexcept { return m_setups; }
    /// What the window's estimate was told so far.
    [[nodiscard]] const std::vector<bool>& pauses() const noexcept { return m_pauses; }

    /// The recorded setup dialog @p index opens or closes, as its pauses say.
    void pause(std::size_t index, bool paused) const
    {
        m_setups.at(index).pauseBackgroundRuns(paused);
    }

private:
    InMemoryPreferences                 m_preferences;
    std::unique_ptr<OpenRocketDocument> m_document;
    LandingDispersionAnalysisCache      m_cache;
    TestGuiServices                     m_services;
    std::unique_ptr<QWidget>            m_window{std::make_unique<QWidget>()};
    std::vector<SetupRequest>           m_setups;
    std::vector<bool>                   m_pauses;
};

/// Shows @p dialog and waits until it has the focus.
[[nodiscard]] bool show(Dialog& dialog)
{
    dialog.show();
    return QTest::qWaitForWindowExposed(&dialog) && QTest::qWaitForWindowActive(&dialog);
}

/// The cell of @p dialog's table at @p row and @p column, in its viewport.
[[nodiscard]] QRect cellOf(const Dialog& dialog, int row, int column)
{
    return dialog.table().visualRect(dialog.model().index(row, column));
}

/// The middle of the check box of the Include cell of @p row.
[[nodiscard]] QPoint boxOf(const Dialog& dialog, int row)
{
    const MonteCarloTableView& table = dialog.table();
    QStyleOptionViewItem       option;
    option.initFrom(&table);
    option.widget = &table;
    option.rect   = cellOf(dialog, row, Model::kIncludeColumn);
    option.features |= QStyleOptionViewItem::HasCheckIndicator;
    option.viewItemPosition = QStyleOptionViewItem::Beginning;
    return table.style()
        ->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, &table)
        .center();
}

/// A place in the Include cell of @p row beside the check box.
[[nodiscard]] QPoint besideTheBox(const Dialog& dialog, int row)
{
    return cellOf(dialog, row, Model::kIncludeColumn).bottomRight() - QPoint(3, 3);
}

/// Selects the row @p row of @p dialog's table.
void selectRow(const Dialog& dialog, int row)
{
    dialog.table().setRowSelection(row);
}

/// The selected rows of @p dialog's table.
[[nodiscard]] std::vector<int> selectedRowsOf(const Dialog& dialog)
{
    std::vector<int> rows;
    for (const QModelIndex& index : dialog.table().selectionModel()->selectedRows())
    {
        rows.push_back(index.row());
    }
    return rows;
}

void setTick(const Dialog& dialog, int row, bool ticked)
{
    dialog.model().setData(dialog.model().index(row, Model::kIncludeColumn),
                           static_cast<int>(ticked ? Qt::Checked : Qt::Unchecked),
                           Qt::CheckStateRole);
}

/// Asks the question of @p question over its window and lets @p action answer it.
[[nodiscard]] std::optional<Lines> ask(QuestionCase& question, std::function<void(Dialog&)> action)
{
    const NextModalDialog next([action = std::move(action)](QWidget& widget) {
        auto* const dialog = qobject_cast<Dialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        action(*dialog);
    });
    const std::optional<std::vector<std::shared_ptr<Simulation>>> answer =
        Dialog::ask(&question.window(), question.services().services(), question.request());
    EXPECT_TRUE(next.acted());
    if (!answer.has_value())
    {
        return std::nullopt;
    }
    Lines names;
    for (const std::shared_ptr<Simulation>& simulation : *answer)
    {
        names.push_back(simulation->getName());
    }
    return names;
}

// --------------------------------------------------------------------------------- what it is

TEST_F(MonteCarloReportOptionsDialogTest, IsMadeAsJavasQuestion)
{
    QuestionCase                  two({40, std::nullopt});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Monte Carlo report simulations"));
    EXPECT_EQ(dialog->objectName(), QStringLiteral("MonteCarloReportOptionsDialog"));
    const MonteCarloTableView& table = dialog->table();
    EXPECT_EQ(table.objectName(), QStringLiteral("table"));
    EXPECT_EQ(table.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(table.selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_EQ(table.editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_TRUE(table.verticalHeader()->isHidden());
    EXPECT_EQ(dialog->configureButton().objectName(), QStringLiteral("configureButton"));
    EXPECT_EQ(dialog->configureButton().text(), QStringLiteral("Configure\u2026"));
    EXPECT_FALSE(dialog->configureButton().isEnabled());
    EXPECT_FALSE(dialog->configureButton().autoDefault());
    EXPECT_TRUE(dialog->okButton().isDefault());
    // pack().
    EXPECT_EQ(dialog->size(), dialog->sizeHint());
}

TEST_F(MonteCarloReportOptionsDialogTest, ALargerSizeGoesIntoTheTable)
{
    QuestionCase                  two({40, std::nullopt});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    EXPECT_TRUE(dialog->okButton().hasFocus());
    const MonteCarloTableView& table  = dialog->table();
    const QSize                packed = table.size();
    const int                  names  = table.columnWidth(Model::kSimulationColumn);
    EXPECT_EQ(table.parentWidget()->size(), Dialog::kPanelSize);
    dialog->resize(dialog->size() + QSize(100, 80));
    EXPECT_EQ(table.size(), packed + QSize(100, 80));
    EXPECT_EQ(table.columnWidth(Model::kIncludeColumn), Dialog::kIncludeColumnWidth);
    EXPECT_EQ(table.columnWidth(Model::kSimulationColumn), names + 100);
}

TEST_F(MonteCarloReportOptionsDialogTest, NeedsADesignAWindowAndACache)
{
    QuestionCase       one({40});
    const GuiServices& services = one.services().services();
    Dialog::Request    request  = one.request();
    request.document            = nullptr;
    EXPECT_THROW(const Dialog dialog(services, request), BugError);
    request        = one.request();
    request.window = nullptr;
    EXPECT_THROW(const Dialog dialog(services, request), BugError);
    request       = one.request();
    request.cache = nullptr;
    EXPECT_THROW(const Dialog dialog(services, request), BugError);
}

TEST_F(MonteCarloReportOptionsDialogTest, ConfigureIsEnabledWhileARowIsSelected)
{
    QuestionCase                  two({40, std::nullopt});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    selectRow(*dialog, 1);
    EXPECT_TRUE(dialog->configureButton().isEnabled());
    dialog->table().clearSelection();
    EXPECT_FALSE(dialog->configureButton().isEnabled());
    dialog->configureButton().click();
    QCoreApplication::processEvents();
    EXPECT_TRUE(two.setups().empty());
}

// --------------------------------------------------------------------------- mouse and keyboard

TEST_F(MonteCarloReportOptionsDialogTest, AClickInAnIncludeCellTogglesItOnce)
{
    QuestionCase                  two({40, 50});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    QWidget& viewport = *dialog->table().viewport();
    ASSERT_NE(boxOf(*dialog, 0), besideTheBox(*dialog, 0));

    clickAt(viewport, besideTheBox(*dialog, 1));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{1});
    EXPECT_TRUE(dialog->configureButton().isEnabled());

    clickAt(viewport, boxOf(*dialog, 0));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{});
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{0});

    // A selected row's too.
    clickAt(viewport, boxOf(*dialog, 0));
    clickAt(viewport, besideTheBox(*dialog, 1), Qt::LeftButton, Qt::ControlModifier);
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{1});
}

TEST_F(MonteCarloReportOptionsDialogTest, ADoubleClickTogglesTwice)
{
    QuestionCase                  one({40});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    ASSERT_TRUE(show(*dialog));
    QWidget& viewport = *dialog->table().viewport();
    for (const QPoint place : {boxOf(*dialog, 0), besideTheBox(*dialog, 0)})
    {
        clickAt(viewport, place);
        EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{});
        secondClickAt(viewport, place);
        EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    }
}

TEST_F(MonteCarloReportOptionsDialogTest, AClickElsewhereTogglesNothing)
{
    QuestionCase                  two({40, 50});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    QWidget& viewport = *dialog->table().viewport();
    for (int column = Model::kSimulationColumn; column < Model::kColumnCount; ++column)
    {
        clickAt(viewport, cellOf(*dialog, 1, column).center());
        EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{1});
    }
    // Another button, and the empty part of the table.
    clickAt(viewport, boxOf(*dialog, 0), Qt::RightButton);
    clickAt(viewport, QPoint(10, viewport.height() - 5));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
}

TEST_F(MonteCarloReportOptionsDialogTest, APressReleasedInAnotherCellTogglesNothing)
{
    QuestionCase                  three({40, 50, 60});
    const std::unique_ptr<Dialog> dialog = three.dialog();
    ASSERT_TRUE(show(*dialog));
    QWidget&   viewport = *dialog->table().viewport();
    const auto drag     = [&viewport](QPoint from, QPoint to) {
        sendMouse(viewport, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseMove, (from + to) / 2, Qt::NoButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    };
    drag(besideTheBox(*dialog, 0), besideTheBox(*dialog, 2));
    // The row pressed, not those passed.
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{0});
    drag(boxOf(*dialog, 0), cellOf(*dialog, 0, Model::kSimulationColumn).center());
    drag(cellOf(*dialog, 1, Model::kSimulationColumn).center(), boxOf(*dialog, 1));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B", "C"}));
    // A press that wanders within its cell is a click, and the next click is one as well.
    drag(boxOf(*dialog, 2), besideTheBox(*dialog, 2));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
    clickAt(viewport, boxOf(*dialog, 0));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"B"});
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{0});
}

/// Makes @p dialog so high that its table's last row shows three quarters of its height: that row.
[[nodiscard]] int cutOffTheLastRow(Dialog& dialog)
{
    const MonteCarloTableView& table  = dialog.table();
    const int                  row    = cellOf(dialog, 0, Model::kIncludeColumn).height();
    const int                  height = table.viewport()->height();
    const int                  rows   = height / row;
    dialog.resize(dialog.width(), dialog.height() + (rows * row) + (row * 3 / 4) - height);
    EXPECT_EQ(table.viewport()->height(), (rows * row) + (row * 3 / 4));
    return rows;
}

/// Whether a click in the Include cell of the row @p row of @p dialog left the simulations
/// @p chosen chosen, that row alone selected and its cell where it was, @p place.
[[nodiscard]] testing::AssertionResult isLeftWith(const Dialog& dialog, int row, const QRect& place,
                                                  const Lines& chosen)
{
    if (selectedRowsOf(dialog) != std::vector<int>{row})
    {
        return testing::AssertionFailure() << "the selected row is another one than " << row;
    }
    const int top = cellOf(dialog, row, Model::kIncludeColumn).top();
    if (top != place.top())
    {
        return testing::AssertionFailure() << "the row is at " << top << ", not " << place.top();
    }
    if (monteCarloReportChosenNames(dialog.model()) != chosen)
    {
        return testing::AssertionFailure() << "other simulations are chosen";
    }
    return testing::AssertionSuccess();
}

/// Clicks twice in the Include cell of the row @p row of @p dialog, whose rows are all ticked at
/// first and which shows in part: each click toggles that row, selects it and scrolls nothing.
void expectClicksOnACutOffRow(const Dialog& dialog, int row)
{
    QWidget&    viewport = *dialog.table().viewport();
    const QRect cell     = cellOf(dialog, row, Model::kIncludeColumn);
    ASSERT_FALSE(viewport.rect().contains(cell));
    // On the box and beside it.
    const QPoint beside(cell.right() - 3, cell.center().y());
    const Lines  all   = monteCarloReportChosenNames(dialog.model());
    Lines        fewer = all;
    fewer.erase(fewer.begin() + row);
    for (const QPoint place : {boxOf(dialog, row), beside})
    {
        selectRow(dialog, row - 1);
        clickAt(viewport, place);
        EXPECT_TRUE(isLeftWith(dialog, row, cell, fewer));
        secondClickAt(viewport, place);
        EXPECT_TRUE(isLeftWith(dialog, row, cell, all));
    }
}

TEST_F(MonteCarloReportOptionsDialogTest, AClickOnARowCutOffAtTheEdgeIsThatRows)
{
    // macOS scrolls by pixels.
    for (const QAbstractItemView::ScrollMode mode :
         {QAbstractItemView::ScrollPerItem, QAbstractItemView::ScrollPerPixel})
    {
        SCOPED_TRACE(static_cast<int>(mode));
        QuestionCase                  many(std::vector<std::optional<int>>(20, 40));
        const std::unique_ptr<Dialog> dialog = many.dialog();
        dialog->table().setVerticalScrollMode(mode);
        ASSERT_TRUE(show(*dialog));
        const int row = cutOffTheLastRow(*dialog);
        expectClicksOnACutOffRow(*dialog, row);
        // Its simulation is the one Configure is for.
        dialog->configureButton().click();
        QCoreApplication::processEvents();
        ASSERT_EQ(many.setups().size(), 1U);
        EXPECT_EQ(many.setups().at(0).simulation, many.simulation(static_cast<std::size_t>(row)));
    }
}

TEST_F(MonteCarloReportOptionsDialogTest, SpaceTogglesTheCurrentIncludeCell)
{
    QuestionCase                  two({40, 50});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    MonteCarloTableView& table = dialog->table();
    table.setFocus();
    table.setCurrentIndex(dialog->model().index(1, Model::kIncludeColumn));
    QTest::keyClick(&table, Qt::Key_Space);
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    QTest::keyClick(&table, Qt::Key_Space);
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
    table.setCurrentIndex(dialog->model().index(1, Model::kStatusColumn));
    QTest::keyClick(&table, Qt::Key_Space);
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
}

TEST_F(MonteCarloReportOptionsDialogTest, EnterInTheTableMovesAndDoesNotPressOk)
{
    QuestionCase                  two({40, 50});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    MonteCarloTableView& table = dialog->table();
    table.setFocus();
    table.setCurrentIndex(dialog->model().index(0, Model::kIncludeColumn));
    QTest::keyClick(&table, Qt::Key_Return);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(table.currentIndex(), dialog->model().index(1, Model::kIncludeColumn));
}

// --------------------------------------------------------------------------- the setup dialogs

TEST_F(MonteCarloReportOptionsDialogTest, ATickWithoutSettingsOpensTheSetupDialog)
{
    QuestionCase                  two({40, std::nullopt});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    ASSERT_TRUE(show(*dialog));
    clickAt(*dialog->table().viewport(), boxOf(*dialog, 1));
    // Not from inside the click.
    EXPECT_TRUE(two.setups().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(two.setups().size(), 1U);

    // Over the design's window, with its document, its results and its estimate's pause.
    const auto& recorded = two.services().simulationDialogs().requests().at(0);
    EXPECT_EQ(recorded.parent, &two.window());
    EXPECT_EQ(recorded.document, two.request().document);
    EXPECT_EQ(recorded.cache, two.request().cache);
    EXPECT_EQ(two.setups().at(0).simulation, two.simulation(1));

    two.simulation(1)->setLandingDispersionSettings(monteCarloReportSettings(60));
    two.pause(0, true);
    // While the setup dialog is open nothing happens here.
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    EXPECT_EQ(two.pauses(), std::vector<bool>{true});
    two.pause(0, false);
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), (Lines{"A", "B"}));
    EXPECT_EQ(two.pauses(), (std::vector<bool>{true, false}));
    EXPECT_EQ(selectedRowsOf(*dialog), std::vector<int>{1});
    EXPECT_TRUE(dialog->configureButton().isEnabled());
}

TEST_F(MonteCarloReportOptionsDialogTest, ASetupDialogClosedWithoutSettingsLeavesTheRowUnticked)
{
    QuestionCase                  one({std::nullopt});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    setTick(*dialog, 0, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(one.setups().size(), 1U);
    one.pause(0, true);
    one.pause(0, false);
    EXPECT_EQ(dialog->model().index(0, Model::kIncludeColumn).data(Qt::CheckStateRole).toInt(),
              static_cast<int>(Qt::Unchecked));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{});
}

TEST_F(MonteCarloReportOptionsDialogTest, ConfigureOpensTheSelectedRowsSetupDialog)
{
    QuestionCase                  two({40, 50});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    dialog->show();
    setTick(*dialog, 1, false);
    selectRow(*dialog, 1);
    dialog->configureButton().click();
    QCoreApplication::processEvents();
    ASSERT_EQ(two.setups().size(), 1U);
    EXPECT_EQ(two.setups().at(0).simulation, two.simulation(1));
    two.pause(0, true);
    two.simulation(1)->setLandingDispersionSettings(monteCarloReportSettings(70));
    two.pause(0, false);
    // It had settings: its new ones leave it unticked.
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    EXPECT_EQ(dialog->model().index(1, Model::kRunsColumn).data().toString(), QStringLiteral("70"));
}

TEST_F(MonteCarloReportOptionsDialogTest, OneSetupDialogAtATime)
{
    QuestionCase                  two({std::nullopt, std::nullopt});
    const std::unique_ptr<Dialog> dialog = two.dialog();
    dialog->show();
    setTick(*dialog, 0, true);
    setTick(*dialog, 1, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(two.setups().size(), 1U);
    EXPECT_EQ(two.setups().at(0).simulation, two.simulation(0));
    two.pause(0, true);
    setTick(*dialog, 1, true);
    selectRow(*dialog, 1);
    dialog->configureButton().click();
    QCoreApplication::processEvents();
    EXPECT_EQ(two.setups().size(), 1U);
    // Closed: the next one may open.
    two.pause(0, false);
    setTick(*dialog, 1, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(two.setups().size(), 2U);
    EXPECT_EQ(two.setups().at(1).simulation, two.simulation(1));
}

TEST_F(MonteCarloReportOptionsDialogTest, TheQuestionMayGoBeforeItsSetupDialog)
{
    QuestionCase            one({std::nullopt});
    std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    setTick(*dialog, 0, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(one.setups().size(), 1U);
    one.pause(0, true);
    dialog.reset();
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(60));
    one.pause(0, false);
    // The window's estimate goes on all the same.
    EXPECT_EQ(one.pauses(), (std::vector<bool>{true, false}));
}

TEST_F(MonteCarloReportOptionsDialogTest, TheWindowsPauseMayEndTheQuestion)
{
    QuestionCase            one({std::nullopt});
    std::unique_ptr<Dialog> dialog;
    Dialog::Request         request = one.request();
    request.pauseBackgroundRuns     = [&dialog](bool paused) {
        if (!paused)
        {
            dialog.reset();
        }
    };
    dialog = std::make_unique<Dialog>(one.services().services(), std::move(request));
    dialog->show();
    setTick(*dialog, 0, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(one.setups().size(), 1U);
    one.pause(0, true);
    one.pause(0, false);
    EXPECT_EQ(dialog, nullptr);
}

TEST_F(MonteCarloReportOptionsDialogTest, AWindowWithoutAPauseIsServedToo)
{
    QuestionCase    one({std::nullopt});
    Dialog::Request request     = one.request();
    request.pauseBackgroundRuns = {};
    Dialog dialog(one.services().services(), std::move(request));
    dialog.show();
    setTick(dialog, 0, true);
    QCoreApplication::processEvents();
    ASSERT_EQ(one.setups().size(), 1U);
    one.pause(0, true);
    one.simulation(0)->setLandingDispersionSettings(monteCarloReportSettings(60));
    one.pause(0, false);
    EXPECT_EQ(monteCarloReportChosenNames(dialog.model()), Lines{"A"});
}

TEST_F(MonteCarloReportOptionsDialogTest, AClosedQuestionOpensNoSetupDialog)
{
    QuestionCase                  one({std::nullopt});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    setTick(*dialog, 0, true);
    // Escape before the turn of the event loop that would open it.
    dialog->reject();
    QCoreApplication::processEvents();
    EXPECT_TRUE(one.setups().empty());
}

TEST_F(MonteCarloReportOptionsDialogTest, ServicesWithoutSimulationDialogsOpenNone)
{
    QuestionCase one({std::nullopt});
    GuiServices  services = one.services().services();
    services.setSimulationDialogs(nullptr);
    Dialog dialog(services, one.request());
    dialog.show();
    for (int time = 0; time < 2; ++time)
    {
        setTick(dialog, 0, true);
        QCoreApplication::processEvents();
    }
    EXPECT_TRUE(one.setups().empty());
    EXPECT_TRUE(one.pauses().empty());
    EXPECT_EQ(monteCarloReportChosenNames(dialog.model()), Lines{});
}

TEST_F(MonteCarloReportOptionsDialogTest, ASetupDialogThatFailsIsReportedAndLeavesTheQuestionUsable)
{
    QuestionCase                  one({std::nullopt});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    int                      calls = 0;
    const RecordingGuardHook reports;
    one.services().simulationDialogs().whileShowingLandingDispersion(
        [&calls](QWidget* /*parent*/, const SetupRequest& /*request*/) {
            ++calls;
            throw std::runtime_error("no setup dialog");
        });
    for (int time = 0; time < 2; ++time)
    {
        setTick(*dialog, 0, true);
        QCoreApplication::processEvents();
    }
    EXPECT_EQ(calls, 2);
    EXPECT_EQ(reports.failures().size(), 2U);
}

/// Shows the real setup dialog for the requests of @p question and calls @p action with it.
void showTheRealSetupDialog(QuestionCase&                                 question,
                            std::function<void(LandingDispersionDialog&)> action)
{
    question.services().simulationDialogs().whileShowingLandingDispersion(
        [&question, action = std::move(action)](QWidget* parent, const SetupRequest& request) {
            ASSERT_NE(parent, nullptr);
            action(LandingDispersionDialog::showDialog(question.services().services(),
                                                       request.simulation, *request.cache,
                                                       request.pauseBackgroundRuns, *parent));
        });
}

TEST_F(MonteCarloReportOptionsDialogTest, TheRealSetupDialogChangedAndClosedTicksTheRow)
{
    QuestionCase                  one({std::nullopt});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    showTheRealSetupDialog(one, [](const LandingDispersionDialog& setup) {
        setup.runCountSpinner().setValue(120);
        setup.closeButton().click();
    });
    setTick(*dialog, 0, true);
    QCoreApplication::processEvents();
    EXPECT_EQ(one.pauses(), (std::vector<bool>{true, false}));
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{"A"});
    EXPECT_EQ(dialog->model().index(0, Model::kRunsColumn).data().toString(),
              QStringLiteral("120"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST_F(MonteCarloReportOptionsDialogTest, TheRealSetupDialogClosedUnchangedStoresNothing)
{
    QuestionCase                  one({std::nullopt});
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    showTheRealSetupDialog(
        one, [](const LandingDispersionDialog& setup) { setup.closeButton().click(); });
    setTick(*dialog, 0, true);
    QCoreApplication::processEvents();
    EXPECT_EQ(one.pauses(), (std::vector<bool>{true, false}));
    EXPECT_FALSE(one.simulation(0)->getLandingDispersionSettings().has_value());
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{});
    EXPECT_EQ(dialog->model().index(0, Model::kStatusColumn).data().toString(),
              QStringLiteral("Not configured"));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// A window's pause whose estimate cannot go on: PauseBackgroundRuns.
void failToGoOn(bool paused)
{
    if (!paused)
    {
        throw std::runtime_error("no estimate");
    }
}

TEST_F(MonteCarloReportOptionsDialogTest, AWindowsPauseThatThrowsLeavesTheQuestionUsable)
{
    QuestionCase    one({std::nullopt});
    Dialog::Request request     = one.request();
    request.pauseBackgroundRuns = failToGoOn;
    Dialog dialog(one.services().services(), std::move(request));
    dialog.show();
    int setups = 0;
    showTheRealSetupDialog(one, [&setups](const LandingDispersionDialog& setup) {
        ++setups;
        setup.runCountSpinner().setValue(120);
        setup.closeButton().click();
    });
    const RecordingGuardHook reports;
    setTick(dialog, 0, true);
    QCoreApplication::processEvents();
    // The estimate's failure is reported, and the question goes on: the row is ticked, and the
    // next setup dialog opens.
    ASSERT_EQ(reports.failures().size(), 1U);
    EXPECT_EQ(reports.failures().front().message, QStringLiteral("no estimate"));
    EXPECT_EQ(monteCarloReportChosenNames(dialog.model()), Lines{"A"});
    selectRow(dialog, 0);
    dialog.configureButton().click();
    QCoreApplication::processEvents();
    EXPECT_EQ(setups, 2);
    EXPECT_EQ(reports.failures().size(), 2U);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// The results dialog over @p window; null without one.
[[nodiscard]] LandingDispersionResultsDialog* resultsOver(const QWidget& window)
{
    return window.findChild<LandingDispersionResultsDialog*>();
}

/// Ticks the one row of @p dialog, over @p one, whose setup dialog plots the cached results and
/// closes; waits until they are open. Between the two the row's setup dialog is asked for again.
/// The number of setup dialogs that opened.
[[nodiscard]] int tickAndPlotTheCachedResults(QuestionCase& one, const Dialog& dialog)
{
    int setups = 0;
    showTheRealSetupDialog(one, [&setups](const LandingDispersionDialog& setup) {
        ++setups;
        setup.plotCachedButton().click();
    });
    setTick(dialog, 0, true);
    std::optional<bool> between;
    QTimer::singleShot(0, &dialog, [&one, &dialog, &between] {
        // The setup dialog has stored its settings and closed, and the results are not open yet.
        between = one.simulation(0)->getLandingDispersionSettings().has_value() &&
                  resultsOver(one.window()) == nullptr;
        selectRow(dialog, 0);
        dialog.configureButton().click();
    });
    EXPECT_TRUE(QTest::qWaitFor([&one] { return resultsOver(one.window()) != nullptr; }));
    QCoreApplication::processEvents();
    EXPECT_EQ(between, std::optional<bool>(true));
    return setups;
}

TEST_F(MonteCarloReportOptionsDialogTest, TheResultsDialogsCloseEndsTheConfiguration)
{
    // Java's setVisible(true) of the setup dialog returns once the results dialog it opened closes.
    QuestionCase one({std::nullopt});
    one.cache().put(one.simulation(0), monteCarloReportResult(40));
    const std::unique_ptr<Dialog> dialog = one.dialog();
    dialog->show();
    // The second request is ignored until the results are closed.
    EXPECT_EQ(tickAndPlotTheCachedResults(one, *dialog), 1);
    ASSERT_NE(resultsOver(one.window()), nullptr);
    EXPECT_EQ(one.pauses(), std::vector<bool>{true});
    EXPECT_EQ(monteCarloReportChosenNames(dialog->model()), Lines{});
    resultsOver(one.window())->closeButton().click();
    EXPECT_EQ(one.pauses(), (std::vector<bool>{true, false}));
    EXPECT_EQ(monteCarloReportRowLines(dialog->model()),
              Lines{"[x] A | [No motors] | 40 | Cached"});
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// NextModalDialog's actions: Preview of the print dialog, and a tick in the question's first row.
void clickPreview(QWidget& widget)
{
    auto* const printDialog = qobject_cast<PrintDialog*>(&widget);
    ASSERT_NE(printDialog, nullptr);
    printDialog->previewButton().click();
}
void tickTheFirstRow(QWidget& widget)
{
    auto* const question = qobject_cast<Dialog*>(&widget);
    ASSERT_NE(question, nullptr);
    setTick(*question, 0, true);
}

TEST_F(MonteCarloReportOptionsDialogTest, TheWindowMayGoUnderEveryDialog)
{
    // The print dialog, whose handler asks the question, in which a tick opens the real setup
    // dialog; and with that one open the window goes.
    QuestionCase one({std::nullopt});
    showTheRealSetupDialog(one, [&one](const LandingDispersionDialog& setup) {
        EXPECT_EQ(QApplication::activeModalWidget(), &setup);
        QTimer::singleShot(0, QCoreApplication::instance(), [&one] { one.destroyWindow(); });
    });
    const NextModalDialog user(clickPreview);
    std::optional<bool>   answered;
    bool                  gone = false;
    PrintDialog::showDialog(
        one.rocket(), one.services().services(), PaperSize::A4,
        [&one, &answered, &gone](PrintDialog& printDialog, const PrintDialog::Request&) {
            const QPointer<PrintDialog> self(&printDialog);
            const NextModalDialog       tick(tickTheFirstRow);
            answered =
                Dialog::ask(&printDialog, one.services().services(), one.request()).has_value();
            gone = self.isNull();
            return true;
        },
        one.window());
    EXPECT_TRUE(user.acted());
    EXPECT_EQ(answered, std::optional<bool>(false));
    EXPECT_TRUE(gone);
}

// --------------------------------------------------------------------------------- the answers

TEST_F(MonteCarloReportOptionsDialogTest, OkGivesTheTickedOnesInTheDesignsOrder)
{
    QuestionCase three({40, std::nullopt, 60});
    EXPECT_EQ(ask(three,
                  [](const Dialog& dialog) {
                      EXPECT_TRUE(dialog.isModal());
                      dialog.okButton().click();
                  }),
              (std::optional<Lines>({"A", "C"})));
    EXPECT_EQ(ask(three,
                  [](const Dialog& dialog) {
                      setTick(dialog, 0, false);
                      setTick(dialog, 2, false);
                      setTick(dialog, 2, true);
                      setTick(dialog, 0, true);
                      dialog.okButton().click();
                  }),
              (std::optional<Lines>({"A", "C"})));
}

TEST_F(MonteCarloReportOptionsDialogTest, AnEmptyChoiceIsAnAnswer)
{
    QuestionCase one({40});
    EXPECT_EQ(ask(one,
                  [](const Dialog& dialog) {
                      setTick(dialog, 0, false);
                      dialog.okButton().click();
                  }),
              std::optional<Lines>(Lines{}));
    QuestionCase none({});
    EXPECT_EQ(ask(none, [](const Dialog& dialog) { dialog.okButton().click(); }),
              std::optional<Lines>(Lines{}));
}

TEST_F(MonteCarloReportOptionsDialogTest, CancelEscapeAndTheCloseButtonGiveNoAnswer)
{
    QuestionCase one({40});
    EXPECT_EQ(ask(one, [](const Dialog& dialog) { dialog.cancelButton().click(); }), std::nullopt);
    EXPECT_EQ(ask(one,
                  [](Dialog& dialog) {
                      dialog.table().setFocus();
                      QTest::keyClick(&dialog.table(), Qt::Key_Escape);
                      EXPECT_FALSE(dialog.isVisible());
                  }),
              std::nullopt);
    EXPECT_EQ(ask(one, [](Dialog& dialog) { dialog.close(); }), std::nullopt);
}

TEST_F(MonteCarloReportOptionsDialogTest, AParentThatGoesGivesNoAnswer)
{
    QuestionCase          one({40});
    auto                  parent = std::make_unique<QWidget>();
    const NextModalDialog next([&parent](QWidget& /*widget*/) { parent.reset(); });
    EXPECT_EQ(Dialog::ask(parent.get(), one.services().services(), one.request()), std::nullopt);
    EXPECT_TRUE(next.acted());
}

}  // namespace

}  // namespace QtRocket::Gui
