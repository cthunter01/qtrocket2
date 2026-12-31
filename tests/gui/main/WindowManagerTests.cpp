#include "QtRocket/gui/main/WindowManager.h"

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QMenuBar>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/dialogs/AboutDialog.h"
#include "QtRocket/gui/dialogs/BugReportDialog.h"
#include "QtRocket/gui/dialogs/LicenseDialog.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/settings/WindowGeometry.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui
{

namespace
{

using Texts               = std::vector<std::string>;
using LastWindowBehaviour = WindowManager::LastWindowBehaviour;
using SaveChangesAnswer   = UserPrompts::SaveChangesAnswer;
using PromptKind          = Gui::Test::ScriptedUserPrompts::Kind;

/// A window manager over test services, made by the test with the behaviour it needs.
class WindowManagerTest : public Test::GuiTest
{
protected:
    void TearDown() override
    {
        // Its windows (and those it still has to delete) before the fixture looks for windows.
        m_manager.reset();
        GuiTest::TearDown();
    }

    /// The manager, made the first time with @p behaviour.
    [[nodiscard]] WindowManager& manager(LastWindowBehaviour behaviour = LastWindowBehaviour::EXIT)
    {
        if (m_manager == nullptr)
        {
            m_manager = std::make_unique<WindowManager>(m_services.services(), behaviour);
        }
        return *m_manager;
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() { return m_services.prompts(); }
    [[nodiscard]] const GuiServices&              services() const { return m_services.services(); }

    /// What the start found, for the services.
    [[nodiscard]] GuiServices::StartupData& startupData() { return m_services.startupData(); }

    /// Destroys the manager.
    void destroyManager() { m_manager.reset(); }

    /// The designs whose saving was asked, in order.
    [[nodiscard]] Texts askedToSave() const
    {
        Texts names;
        for (const Gui::Test::ScriptedUserPrompts::Prompt& prompt : m_services.prompts().prompts())
        {
            if (prompt.kind == PromptKind::SAVE_CHANGES && !prompt.texts.isEmpty())
            {
                names.push_back(QtStrings::toUtf8(prompt.texts.front()));
            }
        }
        return names;
    }

    /// Opens a window on a new document whose rocket is named @p name, so that it is not saved.
    MainWindow& openChanged(std::string_view name)
    {
        std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
        document->getRocket().setName(name);
        return manager().addDocument(std::move(document));
    }

    /// Deletes what was given to deleteLater().
    static void deleteLaterNow()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    /// The rocket names of the manager's windows, in order.
    [[nodiscard]] Texts windowNames()
    {
        Texts names;
        for (const MainWindow* window : manager().windows())
        {
            names.push_back(window->document().getRocket().getName());
        }
        return names;
    }

private:
    Gui::Test::TestGuiServices     m_services;
    std::unique_ptr<WindowManager> m_manager;
};

/// A save hook: records the windows it saves and answers @p saved.
struct RecordingSave
{
    std::vector<MainWindow*>* windows;
    bool                      saved;

    bool operator()(MainWindow& window) const
    {
        windows->push_back(&window);
        return saved;
    }
};

/// A save hook that tries to close and to quit while it runs, and records the answers.
struct ReentrantSave
{
    WindowManager*     manager;
    std::vector<bool>* answers;

    bool operator()(MainWindow& window) const
    {
        answers->push_back(manager->close(window));
        answers->push_back(manager->quit());
        return true;
    }
};

TEST_F(WindowManagerTest, NewDesignOpensAShownReplaceableWindowOfANewRocket)
{
    const QSignalSpy opened(&manager(), &WindowManager::windowOpened);
    const QSignalSpy menusCreated(&manager(), &WindowManager::menusCreated);
    MainWindow&      window = manager().newDesign();

    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&window});
    EXPECT_EQ(manager().windowCount(), 1U);
    EXPECT_TRUE(window.isVisible());
    EXPECT_TRUE(manager().isReplaceable(window));
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Rocket"));
    const OpenRocketDocument& document = window.document();
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(document.getFile().has_value());
    EXPECT_EQ(document.getRocket().getChildCount(), 1U);
    EXPECT_EQ(document.getRocket().getChild(0).getName(), "Sustainer");

    ASSERT_EQ(opened.count(), 1);
    EXPECT_EQ(opened.at(0).at(0).value<MainWindow*>(), &window);
    ASSERT_EQ(menusCreated.count(), 1);
    EXPECT_EQ(menusCreated.at(0).at(0).value<MainMenus*>(), &window.menus());
    EXPECT_EQ(menusCreated.at(0).at(1).value<MainWindow*>(), &window);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(WindowManagerTest, EveryWindowHasADesignPanelWithTheFirstStageSelected)
{
    const MainWindow&  window = manager().newDesign();
    const DesignPanel* panel  = window.componentDesignPanel();
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(window.designPanel(), panel);
    EXPECT_EQ(&panel->mainWindow(), &window);
    EXPECT_EQ(panel->selection().selectedComponent(), &window.document().getRocket().getChild(0));

    // The application's clipboard, unless the manager was given another.
    EXPECT_EQ(&manager().clipboard(), &OpenRocketClipboard::instance());
    OpenRocketClipboard clipboard;
    const WindowManager other(services(), clipboard, LastWindowBehaviour::EXIT);
    EXPECT_EQ(&other.clipboard(), &clipboard);
    EXPECT_EQ(other.lastWindowBehaviour(), LastWindowBehaviour::EXIT);
}

TEST_F(WindowManagerTest, OpensAWindowWithItsSizesSetBeforeItIsShown)
{
    // A window that gets its minimum size as it is shown makes the offscreen platform warn that
    // it cannot pass size limits on, which the program would print at every start.
    const int         before = Gui::Test::ExpectedQtMessage::droppedOffscreenWarnings();
    const MainWindow& window = manager().newDesign();
    EXPECT_TRUE(window.isVisible());
    static_cast<void>(manager().addDocument(OpenRocketDocumentFactory::createNewRocket()));
    EXPECT_EQ(manager().windowCount(), 2U);
    EXPECT_EQ(Gui::Test::ExpectedQtMessage::droppedOffscreenWarnings(), before);
}

TEST_F(WindowManagerTest, NewDesignFromASavedReplaceableWindowTakesItsPlace)
{
    MainWindow& first = manager().newDesign();
    first.move(40, 50);
    const QPoint               place = first.pos();
    const QPointer<MainWindow> replaced(&first);

    MainWindow& second = manager().newDesign(&first);
    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&second});
    EXPECT_EQ(second.pos(), place);
    EXPECT_TRUE(manager().isReplaceable(second));
    EXPECT_TRUE(prompts().prompts().empty());

    // The replaced window is hidden at once and deleted from the event loop.
    ASSERT_FALSE(replaced.isNull());
    EXPECT_FALSE(first.isVisible());
    deleteLaterNow();
    EXPECT_TRUE(replaced.isNull());
}

TEST_F(WindowManagerTest, NewDesignFromAChangedWindowCascadesBesideIt)
{
    MainWindow& first = manager().newDesign();
    first.document().getRocket().setName("Mars");

    MainWindow& second = manager().newDesign(&first);
    EXPECT_EQ(manager().windows(), (std::vector<MainWindow*>{&first, &second}));
    EXPECT_EQ(second.pos(),
              first.pos() + QPoint(WindowGeometry::kCascadeOffset, WindowGeometry::kCascadeOffset));
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(WindowManagerTest, AReplaceableWindowSavedAgainIsReplaced)
{
    // As in Java: replaceable for good, replaced whenever its design is saved.
    MainWindow& first = manager().newDesign();
    first.document().getRocket().setName("Mars");
    first.document().setSaved(true);

    MainWindow& second = manager().newDesign(&first);
    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&second});
}

TEST_F(WindowManagerTest, AddedDocumentsWindowIsNotReplaceable)
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    MainWindow&                         loaded   = manager().addDocument(std::move(document));
    EXPECT_FALSE(manager().isReplaceable(loaded));
    EXPECT_TRUE(loaded.document().isSaved());

    MainWindow& next = manager().newDesign(&loaded);
    EXPECT_EQ(manager().windows(), (std::vector<MainWindow*>{&loaded, &next}));
}

TEST_F(WindowManagerTest, AddedDocumentTakesThePlaceOfASavedReplaceableWindow)
{
    MainWindow& first = manager().newDesign();
    MainWindow& added = manager().addDocument(OpenRocketDocumentFactory::createNewRocket(), &first);
    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&added});
}

TEST_F(WindowManagerTest, ClosingASavedWindowAsksNothingAndEndsTheApplication)
{
    const QSignalSpy           exits(&manager(), &WindowManager::exitRequested);
    MainWindow&                window = manager().newDesign();
    const QPointer<MainWindow> closed(&window);

    EXPECT_TRUE(manager().close(window));
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_EQ(exits.count(), 1);
    EXPECT_EQ(manager().noWindowMenuBar(), nullptr);
    deleteLaterNow();
    EXPECT_TRUE(closed.isNull());
}

TEST_F(WindowManagerTest, ClosingAChangedWindowAsksAndDiscards)
{
    const QSignalSpy exits(&manager(), &WindowManager::exitRequested);
    MainWindow&      window = openChanged("Mars");
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);

    EXPECT_TRUE(manager().close(window));
    EXPECT_EQ(askedToSave(), Texts{"Mars"});
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_EQ(exits.count(), 1);
}

TEST_F(WindowManagerTest, CancelKeepsTheWindow)
{
    const QSignalSpy exits(&manager(), &WindowManager::exitRequested);
    MainWindow&      window = openChanged("Mars");
    prompts().answerSaveChanges(SaveChangesAnswer::CANCEL);

    EXPECT_FALSE(manager().close(window));
    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&window});
    EXPECT_TRUE(window.isVisible());
    EXPECT_EQ(exits.count(), 0);

    // It can be closed again.
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);
    EXPECT_TRUE(manager().close(window));
    EXPECT_EQ(askedToSave(), (Texts{"Mars", "Mars"}));
}

TEST_F(WindowManagerTest, SaveWithoutASaveHookSaysSoAndKeepsTheWindow)
{
    MainWindow& window = openChanged("Mars");
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);

    EXPECT_FALSE(manager().close(window));
    EXPECT_EQ(manager().windowCount(), 1U);
    const std::vector<Gui::Test::ScriptedUserPrompts::Prompt>& asked = prompts().prompts();
    ASSERT_EQ(asked.size(), 2U);
    EXPECT_EQ(asked.at(1).kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked.at(1).title, QStringLiteral("Design not saved"));
    EXPECT_EQ(asked.at(1).texts,
              (QStringList{
                  QStringLiteral("WARNING"),
                  QStringLiteral("Saving designs is not available in this version of QtRocket.")}));
}

TEST_F(WindowManagerTest, SaveGoesThroughTheSaveHook)
{
    std::vector<MainWindow*> saved;
    manager().setSaveHook(RecordingSave{.windows = &saved, .saved = false});
    MainWindow& window = openChanged("Mars");

    // A save that fails (or is cancelled) keeps the window.
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    EXPECT_FALSE(manager().close(window));
    EXPECT_EQ(saved, std::vector<MainWindow*>{&window});
    EXPECT_EQ(manager().windowCount(), 1U);

    manager().setSaveHook(RecordingSave{.windows = &saved, .saved = true});
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    EXPECT_TRUE(manager().close(window));
    EXPECT_EQ(saved.size(), 2U);
    EXPECT_EQ(manager().windowCount(), 0U);
}

TEST_F(WindowManagerTest, AWindowIsNotClosedTwiceWhileItsQuestionRuns)
{
    std::vector<bool> answers;
    manager().setSaveHook(ReentrantSave{.manager = &manager(), .answers = &answers});
    MainWindow& window = openChanged("Mars");
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);

    EXPECT_TRUE(manager().close(window));
    // Neither a close of the window being closed nor a quit, which would close it too.
    EXPECT_EQ(answers, (std::vector<bool>{false, false}));
    EXPECT_EQ(manager().windowCount(), 0U);
}

TEST_F(WindowManagerTest, TheCloseButtonAndCloseDesignClose)
{
    MainWindow& first  = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    MainWindow& second = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());

    EXPECT_FALSE(first.close());  // the window asks the manager instead
    EXPECT_EQ(manager().windows(), std::vector<MainWindow*>{&second});

    second.menus().closeAction()->trigger();
    EXPECT_EQ(manager().windowCount(), 0U);
}

TEST_F(WindowManagerTest, NewOpensANewDesignInThePlaceOfAReplaceableWindow)
{
    const MainWindow& first = manager().newDesign();
    first.menus().newAction()->trigger();
    ASSERT_EQ(manager().windowCount(), 1U);
    EXPECT_NE(manager().windows().front(), &first);
}

TEST_F(WindowManagerTest, QuitClosesTheWindowsLastFirst)
{
    const QSignalSpy exits(&manager(), &WindowManager::exitRequested);
    static_cast<void>(openChanged("A"));
    static_cast<void>(openChanged("B"));
    static_cast<void>(openChanged("C"));
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);

    EXPECT_TRUE(manager().quit());
    EXPECT_EQ(askedToSave(), (Texts{"C", "B", "A"}));
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_EQ(exits.count(), 1);
}

TEST_F(WindowManagerTest, QuitStopsAtAWindowThatStaysOpen)
{
    const QSignalSpy exits(&manager(), &WindowManager::exitRequested);
    static_cast<void>(openChanged("A"));
    static_cast<void>(openChanged("B"));
    static_cast<void>(openChanged("C"));
    prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);
    prompts().answerSaveChanges(SaveChangesAnswer::CANCEL);

    EXPECT_FALSE(manager().quit());
    EXPECT_EQ(askedToSave(), (Texts{"C", "B"}));
    // The windows closed before stay closed.
    EXPECT_EQ(windowNames(), (Texts{"A", "B"}));
    EXPECT_EQ(exits.count(), 0);
}

TEST_F(WindowManagerTest, QuitItemQuits)
{
    const QSignalSpy  exits(&manager(), &WindowManager::exitRequested);
    const MainWindow& first = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    static_cast<void>(manager().addDocument(OpenRocketDocumentFactory::createNewRocket()));

    first.menus().quitAction()->trigger();
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_EQ(exits.count(), 1);
}

TEST_F(WindowManagerTest, KeepsRunningWithTheMenusOfNoWindow)
{
    WindowManager&   keeping = manager(LastWindowBehaviour::KEEP_RUNNING);
    const QSignalSpy exits(&keeping, &WindowManager::exitRequested);
    const QSignalSpy menusCreated(&keeping, &WindowManager::menusCreated);
    EXPECT_EQ(keeping.lastWindowBehaviour(), LastWindowBehaviour::KEEP_RUNNING);
    EXPECT_TRUE(keeping.close(keeping.newDesign()));
    EXPECT_EQ(exits.count(), 0);

    // DummyFrameMenuOSX.
    const QMenuBar* const  bar   = keeping.noWindowMenuBar();
    const MainMenus* const menus = keeping.noWindowMenus();
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(menus, nullptr);
    EXPECT_EQ(bar->parent(), nullptr);
    EXPECT_FALSE(bar->isVisible());
    EXPECT_FALSE(menus->isDesignWindowMenus());
    ASSERT_EQ(menusCreated.count(), 2);
    EXPECT_EQ(menusCreated.at(1).at(0).value<MainMenus*>(), menus);
    EXPECT_EQ(menusCreated.at(1).at(1).value<MainWindow*>(), nullptr);

    // Its New opens a window; the menu bar stays as it is when that one closes too.
    menus->newAction()->trigger();
    ASSERT_EQ(keeping.windowCount(), 1U);
    EXPECT_TRUE(keeping.close(*keeping.windows().front()));
    EXPECT_EQ(keeping.noWindowMenuBar(), bar);
    EXPECT_EQ(menusCreated.count(), 3);

    // Its Quit quits.
    menus->quitAction()->trigger();
    EXPECT_EQ(exits.count(), 1);
}

/// A NextModalDialog's action: records the Help dialog shown (its object name, whether it is a
/// Bug report, License or About dialog modal over @p parent, and whether it came after the item's
/// action had returned, as @p queued tells) and closes it.
struct RecordHelpDialog
{
    QWidget*                  parent;
    const bool*               queued;
    std::vector<std::string>* shown;

    void operator()(QWidget& dialog) const
    {
        const bool ofHelp = qobject_cast<BugReportDialog*>(&dialog) != nullptr ||
                            qobject_cast<LicenseDialog*>(&dialog) != nullptr ||
                            qobject_cast<AboutDialog*>(&dialog) != nullptr;
        shown->push_back(QtStrings::toUtf8(dialog.objectName()) +
                         (ofHelp && dialog.parentWidget() == parent && dialog.isModal()
                              ? " over its window"
                              : " elsewhere") +
                         (*queued ? " after the item" : " inside the item"));
        dialog.close();
    }
};

/// Triggers @p item and lets the event loop turn once (the dialog's queued start); what
/// RecordHelpDialog recorded of the dialog it showed over @p parent.
[[nodiscard]] Texts helpDialogOf(QAction& item, QWidget* parent)
{
    Texts                            shown;
    bool                             queued = false;
    const Gui::Test::NextModalDialog close(
        RecordHelpDialog{.parent = parent, .queued = &queued, .shown = &shown});
    item.trigger();
    queued = true;
    QCoreApplication::processEvents();
    EXPECT_TRUE(close.acted());
    return shown;
}

/// Records every dialog shown while it lives (an event filter of the application: also one
/// destroyed at once, with a parent deleted in its event loop) by its object name, and closes
/// every modal dialog that stays open (it looks every millisecond from the event loop): for the
/// tests in which no dialog may open, so that one that does fails the test instead of blocking it.
class DialogWatch final : public QObject
{
public:
    DialogWatch()
    {
        QApplication::instance()->installEventFilter(this);
        m_timer.setInterval(std::chrono::milliseconds(1));
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [] {
            if (QWidget* const dialog = QApplication::activeModalWidget(); dialog != nullptr)
            {
                dialog->close();
            }
        });
        m_timer.start();
    }
    ~DialogWatch() override { QApplication::instance()->removeEventFilter(this); }
    DialogWatch(const DialogWatch&)            = delete;
    DialogWatch& operator=(const DialogWatch&) = delete;
    DialogWatch(DialogWatch&&)                 = delete;
    DialogWatch& operator=(DialogWatch&&)      = delete;

    /// The dialogs shown so far.
    [[nodiscard]] const Texts& shown() const noexcept { return m_shown; }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show && qobject_cast<QDialog*>(watched) != nullptr)
        {
            m_shown.push_back(QtStrings::toUtf8(watched->objectName()));
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QTimer m_timer;
    Texts  m_shown;
};

TEST_F(WindowManagerTest, HelpItemsShowTheirDialogsOverTheirWindow)
{
    // BasicFrame.generateHelpMenu(): BugReportDialog.showBugReportDialog(parent), new
    // LicenseDialog(parent), new AboutDialog(parent).
    MainWindow&      window = manager().newDesign();
    const MainMenus& menus  = window.menus();
    EXPECT_TRUE(menus.bugReportAction()->isEnabled());
    EXPECT_TRUE(menus.licenseAction()->isEnabled());
    EXPECT_TRUE(menus.aboutAction()->isEnabled());
    EXPECT_EQ(helpDialogOf(*menus.bugReportAction(), &window),
              Texts{"bugReportDialog over its window after the item"});
    EXPECT_EQ(helpDialogOf(*menus.licenseAction(), &window),
              Texts{"licenseDialog over its window after the item"});
    EXPECT_EQ(helpDialogOf(*menus.aboutAction(), &window),
              Texts{"aboutDialog over its window after the item"});
}

TEST_F(WindowManagerTest, TheMenusOfNoWindowShowTheHelpDialogsWithoutAParent)
{
    // DummyFrameMenuOSX's Help (BasicFrame.generateHelpMenu(menubar, dummy frame)).
    WindowManager& keeping = manager(LastWindowBehaviour::KEEP_RUNNING);
    EXPECT_TRUE(keeping.close(keeping.newDesign()));
    const MainMenus* const menus = keeping.noWindowMenus();
    ASSERT_NE(menus, nullptr);
    EXPECT_EQ(helpDialogOf(*menus->bugReportAction(), nullptr),
              Texts{"bugReportDialog over its window after the item"});
    EXPECT_EQ(helpDialogOf(*menus->licenseAction(), nullptr),
              Texts{"licenseDialog over its window after the item"});
    EXPECT_EQ(helpDialogOf(*menus->aboutAction(), nullptr),
              Texts{"aboutDialog over its window after the item"});
}

TEST_F(WindowManagerTest, TheBugReportKnowsTheServicesAndAnErrorMeanwhileReachesTheHook)
{
    // Opened from the Help menu, no error dialog waits for an answer: an error shows its own.
    startupData().motorDatabaseVersion         = 20261231;
    const MainWindow&                   window = manager().newDesign();
    const Gui::Test::RecordingGuardHook hook;
    QString                             report;
    const Gui::Test::NextModalDialog    close([&report](QWidget& shown) {
        const auto* const dialog = qobject_cast<BugReportDialog*>(&shown);
        ASSERT_NE(dialog, nullptr);
        report = dialog->reportText();
        Guard::reportErrorCondition(QStringLiteral("while the user writes"));
        shown.close();
    });
    window.menus().bugReportAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_TRUE(report.contains(QStringLiteral("\nMotor database version: 20261231\n")));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().message, QStringLiteral("while the user writes"));
}

TEST_F(WindowManagerTest, AWindowClosedBeforeItsHelpDialogShowsNone)
{
    // The item's window closed (hidden, not yet deleted) before the queued dialog starts.
    const DialogWatch watch;
    MainWindow&       closed = manager().newDesign();
    static_cast<void>(manager().newDesign());
    closed.menus().aboutAction()->trigger();
    EXPECT_TRUE(manager().close(closed));
    QCoreApplication::processEvents();

    // Deleted before it: the queued start goes with it.
    MainWindow& deleted = *manager().windows().front();
    deleted.menus().bugReportAction()->trigger();
    deleted.menus().licenseAction()->trigger();
    EXPECT_TRUE(manager().close(deleted));
    deleteLaterNow();
    QCoreApplication::processEvents();
    EXPECT_EQ(watch.shown(), Texts{});
}

TEST_F(WindowManagerTest, AWindowClosedBeforeItsQueuedQuestionsAsksNone)
{
    // Save decal images and Scale ask one turn of the event loop after their item too; a window
    // closed meanwhile (hidden, not yet deleted: MainWindow::isClosed()) asks nothing, as its Help
    // items (a review's finding: they asked over the closed window).
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    static_cast<void>(document->getDecalImage(
        std::make_shared<QtRocket::Test::MemoryAttachment>("decals/small.png", "png")));
    document->setSaved(true);
    MainWindow& closed = manager().addDocument(std::move(document));
    static_cast<void>(manager().newDesign());
    ASSERT_TRUE(closed.menus().exportDecalAction()->isEnabled());
    EXPECT_FALSE(closed.isClosed());
    closed.menus().exportDecalAction()->trigger();
    closed.menus().scaleAction()->trigger();
    EXPECT_TRUE(manager().close(closed));
    EXPECT_TRUE(closed.isClosed());
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

/// Prompts that run a hook in the next scale question, then answer it as the script says.
class HookedScalePrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    explicit HookedScalePrompts(UserPrompts& delegate) : ForwardingUserPrompts(delegate) { }

    /// Runs @p hook in the next scale question, before its answer.
    void setHook(std::function<void()> hook) { m_hook = std::move(hook); }

    [[nodiscard]] std::optional<ScaleChoice> askScale(QWidget* /*parent*/,
                                                      const ScaleRequest& request) override
    {
        if (m_hook)
        {
            std::exchange(m_hook, {})();
        }
        return delegate().askScale(nullptr, request);
    }

private:
    std::function<void()> m_hook;
};

TEST_F(WindowManagerTest, AWindowClosedDuringItsScaleQuestionScalesNothing)
{
    // The window marked closed while the scale dialog is open, as close() marks it (which then
    // deletes it later, perhaps within this turn of the event loop): the choice is not applied.
    HookedScalePrompts prompts(this->prompts());
    WindowManager      closing(services().withPrompts(prompts), LastWindowBehaviour::EXIT);
    MainWindow&        window = closing.newDesign();
    const BodyTube&    tube =
        window.document().getRocket().getChild(0).addChild(std::make_unique<BodyTube>());
    const double length = tube.getLength();
    window.componentDesignPanel()->selection().setSelectedComponent(tube);
    prompts.setHook([&window] { window.markClosed(); });
    this->prompts().answerScale(
        UserPrompts::ScaleChoice{.scope        = UserPrompts::ScaleScope::SELECTION,
                                 .multiplier   = 2.0,
                                 .scaleMass    = true,
                                 .scaleOffsets = true});
    window.menus().scaleAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_EQ(this->prompts().scaleRequests().size(), 1U);
    EXPECT_EQ(tube.getLength(), length);
}

TEST_F(WindowManagerTest, QuitEndsTheApplicationAlsoWhenItWouldKeepRunning)
{
    WindowManager&   keeping = manager(LastWindowBehaviour::KEEP_RUNNING);
    const QSignalSpy exits(&keeping, &WindowManager::exitRequested);
    static_cast<void>(keeping.newDesign());

    EXPECT_TRUE(keeping.quit());
    EXPECT_EQ(exits.count(), 1);
    EXPECT_EQ(keeping.noWindowMenuBar(), nullptr);
}

TEST_F(WindowManagerTest, FindsTheWindowOfARocket)
{
    const MainWindow& first  = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    const MainWindow& second = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    EXPECT_EQ(manager().findWindow(first.document().getRocket()), &first);
    EXPECT_EQ(manager().findWindow(second.document().getRocket()), &second);
    const std::unique_ptr<OpenRocketDocument> other = OpenRocketDocumentFactory::createNewRocket();
    EXPECT_EQ(manager().findWindow(other->getRocket()), nullptr);
}

TEST_F(WindowManagerTest, DestroysItsWindowsWithIt)
{
    MainWindow& stillOpen = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    MainWindow& closing   = manager().addDocument(OpenRocketDocumentFactory::createNewRocket());
    const QPointer<MainWindow> openWindow(&stillOpen);
    const QPointer<MainWindow> closedWindow(&closing);
    EXPECT_TRUE(manager().close(closing));

    destroyManager();
    EXPECT_TRUE(openWindow.isNull());
    EXPECT_TRUE(closedWindow.isNull());
}

TEST_F(WindowManagerTest, PlatformKeepsRunningOnMacOsOnly)
{
#ifdef __APPLE__
    EXPECT_EQ(WindowManager::platformLastWindowBehaviour(), LastWindowBehaviour::KEEP_RUNNING);
#else
    EXPECT_EQ(WindowManager::platformLastWindowBehaviour(), LastWindowBehaviour::EXIT);
#endif
}

}  // namespace

}  // namespace QtRocket::Gui
