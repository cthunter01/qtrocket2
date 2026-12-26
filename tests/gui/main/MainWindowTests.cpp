#include "QtRocket/gui/main/MainWindow.h"

#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QGuiApplication>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QScreen>
#include <QSignalSpy>
#include <QSize>
#include <QSplitter>
#include <QString>
#include <QStyle>
#include <QTabWidget>
#include <QWidget>
#include <QWindow>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/figure/BackgroundSimulation.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/UndoRedoActions.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/WindowGeometry.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationExecutor.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"

namespace QtRocket::Gui
{

namespace
{

/// The requests of a window for the configuration dialog, as texts: "<name> <number of others>
/// new|existing tab|first tab", or "close".
class DialogRequests
{
public:
    explicit DialogRequests(MainWindow& window)
    {
        QObject::connect(
            &window, &MainWindow::configDialogRequested, &window,
            [this](RocketComponent* component, const std::vector<RocketComponent*>& others,
                   bool isNewComponent, bool rememberPreviousTab) {
                add(*component, others.size(), isNewComponent, rememberPreviousTab);
            });
        QObject::connect(&window, &MainWindow::closeConfigDialogRequested, &window,
                         [this] { m_texts.emplace_back("close"); });
    }

    [[nodiscard]] const std::vector<std::string>& texts() const noexcept { return m_texts; }

private:
    void add(const RocketComponent& component, std::size_t others, bool isNewComponent,
             bool rememberPreviousTab)
    {
        m_texts.push_back(component.getName() + " " + std::to_string(others) + " " +
                          (isNewComponent ? "new" : "existing") + " " +
                          (rememberPreviousTab ? "tab" : "first tab"));
    }

    std::vector<std::string> m_texts;
};

/// A window of a new design.
class MainWindowTest : public Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_document = OpenRocketDocumentFactory::createNewRocket();
        m_window   = std::make_unique<MainWindow>(*m_document, m_services.services());
    }

    void TearDown() override
    {
        // The window before its document, both before the fixture looks for windows left.
        m_window.reset();
        m_document.reset();
        GuiTest::TearDown();
    }

    [[nodiscard]] OpenRocketDocument&         document() { return *m_document; }
    [[nodiscard]] Rocket&                     rocket() { return m_document->getRocket(); }
    [[nodiscard]] MainWindow&                 window() { return *m_window; }
    [[nodiscard]] Gui::Test::TestGuiServices& services() { return m_services; }

    /// Destroys the window (before the test's end).
    void destroyWindow() { m_window = nullptr; }

    /// The title as the window shows it, with Qt's modified mark ("*" where the style shows it).
    [[nodiscard]] std::string shownTitle()
    {
        static_cast<void>(m_window->winId());
        return QtStrings::toUtf8(m_window->windowHandle()->title());
    }

    /// The modified mark the style shows in a title.
    [[nodiscard]] std::string_view modifiedMark() const
    {
        return m_window->style()->styleHint(QStyle::SH_TitleBar_ModifyNotification, nullptr,
                                            m_window.get()) != 0
                   ? "*"
                   : "";
    }

private:
    Gui::Test::TestGuiServices          m_services;
    std::unique_ptr<OpenRocketDocument> m_document;
    std::unique_ptr<MainWindow>         m_window;
};

TEST_F(MainWindowTest, HoldsTheDesignTabAboveTheRocketPanel)
{
    const QSplitter& splitter = *window().splitter();
    EXPECT_EQ(window().centralWidget(), &splitter);
    EXPECT_EQ(splitter.objectName(), QStringLiteral("splitPane"));
    EXPECT_EQ(splitter.orientation(), Qt::Vertical);
    ASSERT_EQ(splitter.count(), 2);
    EXPECT_EQ(splitter.widget(0), window().tabs());
    EXPECT_EQ(splitter.widget(1), window().rocketPanel());
    EXPECT_FALSE(splitter.childrenCollapsible());

    // BasicFrame's tabs: "Rocket design", "Motors & Configuration" (its "&" doubled, so that Qt
    // shows it) and "Flight simulations", the design tab the current one.
    const QTabWidget& tabs = *window().tabs();
    EXPECT_EQ(tabs.objectName(), QStringLiteral("tabbedPane"));
    ASSERT_EQ(tabs.count(), 3);
    EXPECT_EQ(tabs.tabText(MainWindow::kDesignTab), QStringLiteral("Rocket design"));
    EXPECT_EQ(tabs.widget(MainWindow::kDesignTab), window().designPanel());
    EXPECT_EQ(tabs.tabText(MainWindow::kFlightConfigurationTab),
              QStringLiteral("Motors && Configuration"));
    EXPECT_EQ(tabs.widget(MainWindow::kFlightConfigurationTab),
              window().flightConfigurationPanel());
    EXPECT_EQ(tabs.tabText(MainWindow::kSimulationTab), QStringLiteral("Flight simulations"));
    EXPECT_EQ(tabs.widget(MainWindow::kSimulationTab), window().simulationPanel());
    EXPECT_EQ(tabs.currentIndex(), MainWindow::kDesignTab);
    EXPECT_EQ(window().selectedTab(), MainWindow::kDesignTab);
    EXPECT_EQ(window().designPanel()->objectName(), QStringLiteral("designPanel"));
    EXPECT_EQ(window().flightConfigurationPanel()->objectName(),
              QStringLiteral("flightConfigurationPanel"));
    EXPECT_EQ(window().simulationPanel()->objectName(), QStringLiteral("simulationPanel"));
    EXPECT_EQ(window().rocketPanel()->objectName(), QStringLiteral("rocketPanel"));

    EXPECT_EQ(&window().document(), &document());
    EXPECT_TRUE(window().menus().isDesignWindowMenus());
    EXPECT_EQ(window().menus().undoAction(), window().undoRedoActions().undoAction());
    EXPECT_FALSE(window().windowIcon().isNull());
}

TEST_F(MainWindowTest, TitleIsTheRocketsNameAndTheFilesName)
{
    EXPECT_EQ(QtStrings::toUtf8(window().windowTitle()), "[*]Rocket");
    EXPECT_FALSE(window().isWindowModified());
    EXPECT_TRUE(window().windowFilePath().isEmpty());
    EXPECT_EQ(shownTitle(), "Rocket");

    const std::filesystem::path file = pathFromUtf8("designs/My rocket.ork");
    document().setFile(file);
    // setFile() tells nothing: whoever calls it renews the title.
    EXPECT_EQ(QtStrings::toUtf8(window().windowTitle()), "[*]Rocket");
    window().refreshTitle();
    EXPECT_EQ(QtStrings::toUtf8(window().windowTitle()), "[*]Rocket (My rocket.ork)");
    // Qt keeps the window's file path with the platform's separators (backslashes on Windows).
    EXPECT_EQ(QDir::fromNativeSeparators(window().windowFilePath()),
              QDir::fromNativeSeparators(QtStrings::fromPath(file)));
    EXPECT_EQ(shownTitle(), "Rocket (My rocket.ork)");
    EXPECT_EQ(MainWindow::titleFor(document()), QStringLiteral("[*]Rocket (My rocket.ork)"));
}

TEST_F(MainWindowTest, TitleFollowsTheRocketsEditsUndoAndSave)
{
    document().addUndoPosition("Rename");
    rocket().setName("Mars");
    EXPECT_EQ(QtStrings::toUtf8(window().windowTitle()), "[*]Mars");
    EXPECT_TRUE(window().isWindowModified());
    EXPECT_EQ(shownTitle(), std::string(modifiedMark()) + "Mars");

    // Undo never makes a design saved again.
    window().menus().undoAction()->trigger();
    EXPECT_EQ(QtStrings::toUtf8(window().windowTitle()), "[*]Rocket");
    EXPECT_TRUE(window().isWindowModified());

    // setSaved() tells nothing either.
    document().setSaved(true);
    EXPECT_TRUE(window().isWindowModified());
    window().refreshTitle();
    EXPECT_FALSE(window().isWindowModified());
    EXPECT_EQ(shownTitle(), "Rocket");
}

TEST_F(MainWindowTest, TitleShowsAModifiedMarkOfTheNameAsItIs)
{
    rocket().setName("A[*]B");
    EXPECT_EQ(MainWindow::titleFor(document()), QStringLiteral(u"[*]A[*\u200B]B"));
    EXPECT_EQ(shownTitle(), std::string(modifiedMark()) + "A[*\u200B]B");
    document().setSaved(true);
    window().refreshTitle();
    EXPECT_EQ(shownTitle(), "A[*\u200B]B");
}

TEST_F(MainWindowTest, PanelsTakeThePlacesOfThePlaceholders)
{
    const QPointer<QWidget> designPlaceholder        = window().designPanel();
    const QPointer<QWidget> configurationPlaceholder = window().flightConfigurationPanel();
    const QPointer<QWidget> simulationPlaceholder    = window().simulationPanel();
    const QPointer<QWidget> rocketPlaceholder        = window().rocketPanel();
    auto* const             design                   = makeChild<QWidget>(&window());
    window().setDesignPanel(design);
    EXPECT_EQ(window().designPanel(), design);
    ASSERT_EQ(window().tabs()->count(), 3);
    EXPECT_EQ(window().tabs()->widget(0), design);
    EXPECT_EQ(window().tabs()->tabText(0), QStringLiteral("Rocket design"));
    EXPECT_EQ(window().tabs()->currentIndex(), 0);

    auto* const configuration = makeChild<QWidget>(&window());
    window().setFlightConfigurationPanel(configuration);
    EXPECT_EQ(window().flightConfigurationPanel(), configuration);
    ASSERT_EQ(window().tabs()->count(), 3);
    EXPECT_EQ(window().tabs()->widget(1), configuration);
    EXPECT_EQ(window().tabs()->tabText(1), QStringLiteral("Motors && Configuration"));
    // The current tab stays the current one.
    EXPECT_EQ(window().tabs()->currentIndex(), 0);

    auto* const simulations = makeChild<QWidget>(&window());
    window().setSimulationPanel(simulations);
    EXPECT_EQ(window().simulationPanel(), simulations);
    ASSERT_EQ(window().tabs()->count(), 3);
    EXPECT_EQ(window().tabs()->widget(2), simulations);
    EXPECT_EQ(window().tabs()->tabText(2), QStringLiteral("Flight simulations"));
    EXPECT_EQ(window().tabs()->currentIndex(), 0);

    auto* const rocketPanel = makeChild<QWidget>(&window());
    window().setRocketPanel(rocketPanel);
    EXPECT_EQ(window().rocketPanel(), rocketPanel);
    EXPECT_EQ(window().splitter()->widget(1), rocketPanel);
    EXPECT_EQ(window().splitter()->widget(0), window().tabs());

    // The placeholders go when the event loop deletes them.
    EXPECT_FALSE(designPlaceholder.isNull());
    EXPECT_FALSE(configurationPlaceholder.isNull());
    EXPECT_FALSE(simulationPlaceholder.isNull());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(designPlaceholder.isNull());
    EXPECT_TRUE(configurationPlaceholder.isNull());
    EXPECT_TRUE(simulationPlaceholder.isNull());
    EXPECT_TRUE(rocketPlaceholder.isNull());
}

TEST_F(MainWindowTest, APanelTakesItsPlaceWhileItsTabIsTheCurrentOneAndTheTabStays)
{
    window().selectTab(MainWindow::kFlightConfigurationTab);
    const QSignalSpy changes(window().tabs(), &QTabWidget::currentChanged);
    auto* const      configuration = makeChild<QWidget>(&window());
    window().setFlightConfigurationPanel(configuration);
    EXPECT_EQ(window().selectedTab(), MainWindow::kFlightConfigurationTab);
    EXPECT_EQ(window().tabs()->currentWidget(), configuration);

    auto* const design = makeChild<QWidget>(&window());
    window().setDesignPanel(design);
    EXPECT_EQ(window().selectedTab(), MainWindow::kFlightConfigurationTab);
    EXPECT_EQ(window().tabs()->currentWidget(), configuration);
    EXPECT_EQ(window().tabs()->widget(MainWindow::kDesignTab), design);
    // A panel already in a tab is no new one, and the same panel again changes nothing.
    EXPECT_THROW(window().setFlightConfigurationPanel(design), BugError);
    EXPECT_THROW(window().setDesignPanel(nullptr), BugError);
    window().setDesignPanel(design);
    EXPECT_EQ(window().tabs()->widget(MainWindow::kDesignTab), design);
    // Removing the current tab made another current for a moment.
    EXPECT_FALSE(changes.isEmpty());
    EXPECT_EQ(window().selectedTab(), MainWindow::kFlightConfigurationTab);
}

TEST_F(MainWindowTest, SelectTabMakesATabTheCurrentOne)
{
    const QSignalSpy changes(window().tabs(), &QTabWidget::currentChanged);
    window().selectTab(MainWindow::kFlightConfigurationTab);
    EXPECT_EQ(window().selectedTab(), MainWindow::kFlightConfigurationTab);
    EXPECT_EQ(window().tabs()->currentWidget(), window().flightConfigurationPanel());
    // The tab that is the current one already: no change (JTabbedPane.setSelectedIndex()).
    window().selectTab(MainWindow::kFlightConfigurationTab);
    window().selectTab(MainWindow::kDesignTab);
    EXPECT_EQ(window().selectedTab(), MainWindow::kDesignTab);
    EXPECT_EQ(changes.count(), 2);
    window().selectTab(MainWindow::kSimulationTab);
    EXPECT_EQ(window().tabs()->currentWidget(), window().simulationPanel());
    window().selectTab(MainWindow::kDesignTab);
    EXPECT_EQ(changes.count(), 4);
    // Java's IndexOutOfBoundsException.
    EXPECT_THROW(window().selectTab(-1), BugError);
    EXPECT_THROW(window().selectTab(3), BugError);
    EXPECT_EQ(window().selectedTab(), MainWindow::kDesignTab);
}

TEST_F(MainWindowTest, OpensAt90PercentOfTheScreenWithTheDividerAt40Percent)
{
    const QSize screen = QGuiApplication::primaryScreen()->size();
    EXPECT_EQ(window().size(), QSize(screen.width() * 9 / 10, screen.height() * 9 / 10));

    window().show();
    ASSERT_TRUE(window().isVisible());
    const QList<int> sizes  = window().splitter()->sizes();
    const int        length = window().splitter()->height() - window().splitter()->handleWidth();
    ASSERT_EQ(sizes.size(), 2);
    EXPECT_EQ(sizes.at(0), static_cast<int>(length * MainWindow::kDividerLocation));
    EXPECT_EQ(sizes.at(0) + sizes.at(1), length);
}

TEST_F(MainWindowTest, EachSideOfTheDividerTakesHalfOfAChangeOfTheHeight)
{
    // JSplitPane.setResizeWeight(0.5).
    window().show();
    ASSERT_TRUE(window().isVisible());
    const QList<int> before       = window().splitter()->sizes();
    const int        heightBefore = window().splitter()->height();
    window().resize(window().width(), window().height() - 100);
    const QList<int> after  = window().splitter()->sizes();
    const int        change = window().splitter()->height() - heightBefore;
    ASSERT_EQ(before.size(), 2);
    ASSERT_EQ(after.size(), 2);
    ASSERT_LT(change, -50);
    EXPECT_NEAR(after.at(0) - before.at(0), change / 2.0, 1.0);
    EXPECT_NEAR(after.at(1) - before.at(1), change / 2.0, 1.0);
}

TEST_F(MainWindowTest, ASideKeepsItsMinimumHeightAndTheOtherTakesTheRestOfAChange)
{
    // BasicSplitPaneUI.distributeSpace(): the side that would go below its minimum takes what it
    // lacks from the other one.
    window().show();
    ASSERT_TRUE(window().isVisible());
    const QList<int> before = window().splitter()->sizes();
    ASSERT_EQ(before.size(), 2);
    window().rocketPanel()->setMinimumHeight(before.at(1) - 20);
    const int heightBefore = window().splitter()->height();
    window().resize(window().width(), window().height() - 100);
    const int        change = window().splitter()->height() - heightBefore;
    const QList<int> after  = window().splitter()->sizes();
    ASSERT_EQ(after.size(), 2);
    ASSERT_LT(change, -50);
    EXPECT_EQ(after.at(1), before.at(1) - 20);
    EXPECT_EQ(after.at(0), before.at(0) + change + 20);
}

TEST_F(MainWindowTest, RemembersItsGeometryAsMainWindow)
{
    window().show();
    ASSERT_TRUE(window().isVisible());
    window().move(40, 50);
    const Preferences* const windows =
        services().preferences().findNode(GuiPreferenceKeys::kNodeWindows);
    ASSERT_NE(windows, nullptr);
    EXPECT_EQ(windows->keys(),
              std::vector<std::string>{WindowGeometry::key(QStringLiteral("MainWindow"))});
}

TEST_F(MainWindowTest, ClosingAsksInsteadOfClosing)
{
    window().show();
    ASSERT_TRUE(window().isVisible());
    const QSignalSpy closeRequested(&window(), &MainWindow::closeRequested);
    EXPECT_FALSE(window().close());
    EXPECT_EQ(closeRequested.count(), 1);
    EXPECT_TRUE(window().isVisible());
}

TEST_F(MainWindowTest, RequestsForTheConfigurationDialogComeOutAsSignals)
{
    const DialogRequests                requests(window());
    RocketComponent&                    stage = rocket().getChild(0);
    const std::vector<RocketComponent*> both{&stage, &rocket()};
    window().requestConfigDialog(rocket());
    window().requestConfigDialog(stage, both, true, false);
    window().requestConfigDialogClose();
    EXPECT_EQ(requests.texts(), (std::vector<std::string>{"Rocket 0 existing tab",
                                                          "Sustainer 2 new first tab", "close"}));
}

TEST_F(MainWindowTest, RequestsTheConfigurationDialogOfItsOwnComponentsOnly)
{
    const DialogRequests                      requests(window());
    RocketComponent&                          stage = rocket().getChild(0);
    const std::unique_ptr<OpenRocketDocument> other = OpenRocketDocumentFactory::createNewRocket();
    EXPECT_THROW(window().requestConfigDialog(other->getRocket()), BugError);
    const std::vector<RocketComponent*> foreign{&other->getRocket().getChild(0)};
    EXPECT_THROW(window().requestConfigDialog(stage, foreign), BugError);
    const std::vector<RocketComponent*> none{nullptr};
    EXPECT_THROW(window().requestConfigDialog(stage, none), BugError);
    EXPECT_TRUE(requests.texts().empty());
}

/// Triggers each of the Tools items of @p menus once.
void triggerEveryToolsItem(const MainMenus& menus)
{
    menus.componentAnalysisAction()->trigger();
    menus.optimizationAction()->trigger();
    menus.customExpressionsAction()->trigger();
}

/// Enables the Tools items of @p menus, as their request files do.
void enableEveryToolsItem(const MainMenus& menus)
{
    menus.componentAnalysisAction()->setEnabled(true);
    menus.optimizationAction()->setEnabled(true);
    menus.customExpressionsAction()->setEnabled(true);
}

TEST_F(MainWindowTest, TheToolsItemsComeOutAsRequestsTheirRequestFilesAnswer)
{
    // Disabled, as nothing serves them here: a trigger does nothing.
    const MainMenus& menus = window().menus();
    const QSignalSpy componentAnalysis(&window(), &MainWindow::componentAnalysisRequested);
    const QSignalSpy optimization(&window(), &MainWindow::optimizationRequested);
    const QSignalSpy customExpressions(&window(), &MainWindow::customExpressionsRequested);
    triggerEveryToolsItem(menus);
    EXPECT_EQ(componentAnalysis.count() + optimization.count() + customExpressions.count(), 0);
    // Enabled, as a request file does: each item its own request.
    enableEveryToolsItem(menus);
    QAction* const analysisItem    = menus.componentAnalysisAction();
    QAction* const optimizerItem   = menus.optimizationAction();
    QAction* const expressionsItem = menus.customExpressionsAction();
    analysisItem->trigger();
    EXPECT_EQ(componentAnalysis.count(), 1);
    EXPECT_EQ(optimization.count() + customExpressions.count(), 0);
    optimizerItem->trigger();
    expressionsItem->trigger();
    expressionsItem->trigger();
    EXPECT_EQ(componentAnalysis.count(), 1);
    EXPECT_EQ(optimization.count(), 1);
    EXPECT_EQ(customExpressions.count(), 2);
}

TEST_F(MainWindowTest, TheExportsAndPrintComeOutAsRequestsTheirRequestFilesAnswer)
{
    // File > Export as > RockSim and SVG and File > Print design info, as the Tools items.
    // Disabled, as nothing serves them here: a trigger does nothing.
    const MainMenus& menus = window().menus();
    const QSignalSpy rockSim(&window(), &MainWindow::rockSimExportRequested);
    const QSignalSpy svg(&window(), &MainWindow::svgExportRequested);
    const QSignalSpy print(&window(), &MainWindow::printRequested);
    QAction* const   rockSimItem = menus.exportRockSimAction();
    QAction* const   svgItem     = menus.exportSvgAction();
    QAction* const   printItem   = menus.printAction();
    rockSimItem->trigger();
    svgItem->trigger();
    printItem->trigger();
    EXPECT_EQ(rockSim.count() + svg.count() + print.count(), 0);
    // Enabled, as a request file does: each item its own request.
    rockSimItem->setEnabled(true);
    svgItem->setEnabled(true);
    printItem->setEnabled(true);
    rockSimItem->trigger();
    EXPECT_EQ(rockSim.count(), 1);
    EXPECT_EQ(svg.count() + print.count(), 0);
    svgItem->trigger();
    printItem->trigger();
    printItem->trigger();
    EXPECT_EQ(rockSim.count(), 1);
    EXPECT_EQ(svg.count(), 1);
    EXPECT_EQ(print.count(), 2);
}

TEST_F(MainWindowTest, MarkedClosedItTellsItOnce)
{
    const QSignalSpy closed(&window(), &MainWindow::closed);
    EXPECT_FALSE(window().isClosed());
    window().markClosed();
    EXPECT_TRUE(window().isClosed());
    EXPECT_EQ(closed.count(), 1);
    window().markClosed();
    EXPECT_EQ(closed.count(), 1);
}

TEST_F(MainWindowTest, HasNoComponentDesignPanelOfItsOwn)
{
    // The WindowManager puts a DesignPanel in (DesignPanelTests); a placeholder or another
    // widget is none.
    EXPECT_EQ(window().componentDesignPanel(), nullptr);
    window().setDesignPanel(makeChild<QWidget>(&window()));
    EXPECT_EQ(window().componentDesignPanel(), nullptr);
}

TEST_F(MainWindowTest, HasNoComponentSimulationPanelOfItsOwn)
{
    // The WindowManager puts a SimulationPanel in (simulations_window_tests); a placeholder or
    // another widget is none, its table follows no refresh, and choosing its tab then gives
    // nothing the spotlight and runs nothing.
    EXPECT_EQ(window().componentSimulationPanel(), nullptr);
    window().refreshSimulationTable();
    window().setSimulationPanel(makeChild<QWidget>(&window()));
    EXPECT_EQ(window().componentSimulationPanel(), nullptr);
    window().selectTab(MainWindow::kSimulationTab);
    window().selectTab(MainWindow::kDesignTab);
    EXPECT_EQ(window().selectedTab(), MainWindow::kDesignTab);
    EXPECT_TRUE(services().prompts().runSimulationsQuestions().empty());
}

TEST_F(MainWindowTest, AbandonsTheJobsOfItsSimulationsAsItGoes)
{
    // SimulationExecutor's lifetimes: the window's jobs (the run dialog's, the design view's
    // estimate) are abandoned as it is destroyed, so that none of their callbacks reaches the
    // objects of a window that is gone; another window's job goes on.
    // The runs are of the new design, which has no motor: the one that runs ends at once.
    Gui::Test::ManualSimulationExecutor& executor = services().executor();
    executor.setMode(Gui::Test::ManualSimulationExecutor::Mode::STEPPED);
    const Simulation         simulation(rocket());
    std::vector<std::string> finished;
    const auto               submit = [&executor, &simulation, &finished](const QObject* owner,
                                                                          std::string    name) {
        return executor.submit(
            owner, std::make_shared<SimulationRun>(simulation), nullptr, {}, std::stop_source{},
            {.progressed = {},
             .finished   = [&finished, label = std::move(name)](const std::exception_ptr&) {
                 finished.push_back(label);
             }});
    };
    const SimulationExecutor::JobId own   = submit(&window(), "own");
    const SimulationExecutor::JobId other = submit(nullptr, "other");
    destroyWindow();
    EXPECT_EQ(executor.abandonedJobs(), std::vector<SimulationExecutor::JobId>{own});
    EXPECT_FALSE(executor.isPending(own));
    EXPECT_TRUE(executor.isPending(other));
    EXPECT_EQ(executor.runAll(), 1U);
    EXPECT_EQ(finished, std::vector<std::string>{"other"});
}

TEST_F(MainWindowTest, TellsTheDesignViewsEstimateTheCurrentTabAndItsPauses)
{
    // The estimate of the flight of a RocketPanel below the tabs: whether the Flight simulations
    // tab is the current one (Java's RocketPanel asks BasicFrame.getSelectedTab() at each
    // updateExtras()), and paused while a pause of the window lasts (O-M4-16), counted. A pause
    // that began before the panel came holds it as it comes.
    window().pauseBackgroundRuns(true);
    window().selectTab(MainWindow::kSimulationTab);
    auto* const panel = makeChild<RocketPanel>(&window(), document(), services().preferences());
    window().setRocketPanel(panel);
    ASSERT_EQ(window().componentRocketPanel(), panel);
    const BackgroundSimulation& estimate = panel->backgroundSimulation();
    EXPECT_TRUE(estimate.isSimulationsTabSelected());
    EXPECT_TRUE(estimate.isPaused());
    // The settings dialog's OK runs while the dialog is open: a pause within a pause.
    window().pauseBackgroundRuns(true);
    EXPECT_EQ(window().backgroundRunPauses(), 2);
    window().pauseBackgroundRuns(false);
    EXPECT_TRUE(estimate.isPaused());
    window().pauseBackgroundRuns(false);
    EXPECT_EQ(window().backgroundRunPauses(), 0);
    EXPECT_FALSE(estimate.isPaused());
    EXPECT_THROW(window().pauseBackgroundRuns(false), BugError);
    EXPECT_EQ(window().backgroundRunPauses(), 0);
    // Each change of the current tab.
    window().selectTab(MainWindow::kDesignTab);
    EXPECT_FALSE(estimate.isSimulationsTabSelected());
    window().selectTab(MainWindow::kFlightConfigurationTab);
    EXPECT_FALSE(estimate.isSimulationsTabSelected());
    window().selectTab(MainWindow::kSimulationTab);
    EXPECT_TRUE(estimate.isSimulationsTabSelected());
}

TEST_F(MainWindowTest, PausesAndCancelsNothingWithoutADesignView)
{
    // A placeholder below the tabs: the pauses are counted, nothing is cancelled.
    EXPECT_EQ(window().componentRocketPanel(), nullptr);
    window().pauseBackgroundRuns(true);
    EXPECT_EQ(window().backgroundRunPauses(), 1);
    window().cancelBackgroundRuns({});
    window().pauseBackgroundRuns(false);
    EXPECT_EQ(window().backgroundRunPauses(), 0);
}

TEST_F(MainWindowTest, HasNoComponentFlightConfigurationPanelOfItsOwn)
{
    // The WindowManager puts a FlightConfigurationPanel in (flight_configuration_window_tests); a
    // placeholder or another widget is none, and choosing its tab then gives nothing the
    // spotlight.
    EXPECT_EQ(window().componentFlightConfigurationPanel(), nullptr);
    window().setFlightConfigurationPanel(makeChild<QWidget>(&window()));
    EXPECT_EQ(window().componentFlightConfigurationPanel(), nullptr);
    window().selectTab(MainWindow::kFlightConfigurationTab);
    window().selectTab(MainWindow::kDesignTab);
    EXPECT_EQ(window().selectedTab(), MainWindow::kDesignTab);
}

}  // namespace

}  // namespace QtRocket::Gui
