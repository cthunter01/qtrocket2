// Tools > Rocket optimization as the application answers it (OptimizationRequests over a
// WindowManager): the item enabled in every window, those open before the requests were made and
// those opened after; a new Rocket optimization dialog of the window's design over the window at
// every request, deleted once closed; OpenRocket's message and no dialog for a design without
// simulations; the window's close closing its dialogs and stopping their runs (OpenRocket bug 160).
//
// Until run 3's part P4 served the item, the stub kept it disabled and answered nothing (the tests
// KeepsTheItemDisabledInEveryWindow and AnswersNoRequestYet, replaced by
// TheItemIsEnabledInEveryWindow and EveryRequestShowsANewDialogOfTheWindowsDesign).

#include "QtRocket/gui/main/OptimizationRequests.h"

#include <memory>
#include <span>
#include <utility>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QList>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/dialogs/optimization/GeneralOptimizationDialog.h"
#include "QtRocket/gui/dialogs/optimization/OptimizationWorker.h"
#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "dialogs/optimization/OptimizationTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

/// The most turns of the event loop a test waits for something (a failure, never a hang).
constexpr int kMaxTurns = 20000;

/// The windows of a window manager, with or without the requests.
class OptimizationRequestsTest : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        m_requests = nullptr;
        m_manager  = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    [[nodiscard]] WindowManager& manager() const noexcept { return *m_manager; }
    void makeRequests() { m_requests = std::make_unique<OptimizationRequests>(*m_manager); }
    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& scriptedPrompts() noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] Gui::Test::ManualSimulationExecutor& executor() noexcept
    {
        return m_services.executor();
    }

    /// A window of "A simple model rocket" (a failure and a new design when it cannot be loaded).
    [[nodiscard]] MainWindow& simpleModelRocketWindow() const
    {
        std::unique_ptr<OpenRocketDocument> design =
            Gui::Test::loadOptimizationDesign("A simple model rocket.ork");
        return design == nullptr ? manager().newDesign() : manager().addDocument(std::move(design));
    }

private:
    Gui::Test::TestGuiServices            m_services;
    std::unique_ptr<WindowManager>        m_manager{std::make_unique<WindowManager>(
        m_services.services(), WindowManager::LastWindowBehaviour::EXIT)};
    std::unique_ptr<OptimizationRequests> m_requests;
};

/// The Rocket optimization dialogs of @p window.
[[nodiscard]] QList<GeneralOptimizationDialog*> dialogsOf(const MainWindow& window)
{
    return window.findChildren<GeneralOptimizationDialog*>();
}

/// Whether @p dialog is a shown, modeless Rocket optimization dialog of @p window's design over
/// @p window.
[[nodiscard]] testing::AssertionResult isADialogOf(const GeneralOptimizationDialog& dialog,
                                                   const MainWindow&                window)
{
    if (&dialog.baseDocument() != &window.document() || dialog.parentWidget() != &window)
    {
        return testing::AssertionFailure() << "the dialog is another window's";
    }
    if (!dialog.isVisible() || dialog.isModal() ||
        dialog.windowTitle() != QStringLiteral("Rocket optimization"))
    {
        return testing::AssertionFailure() << "the dialog is not shown as OpenRocket's";
    }
    return testing::AssertionSuccess();
}

TEST_F(OptimizationRequestsTest, TheItemIsEnabledInEveryWindow)
{
    const MainWindow& before = manager().newDesign();
    makeRequests();
    const MainWindow& after = manager().newDesign();
    EXPECT_TRUE(before.menus().optimizationAction()->isEnabled());
    EXPECT_TRUE(after.menus().optimizationAction()->isEnabled());
}

TEST_F(OptimizationRequestsTest, EveryRequestShowsANewDialogOfTheWindowsDesign)
{
    // BasicFrame's item: new GeneralOptimizationDialog(document, frame).setVisible(true), at
    // every request.
    MainWindow& window = simpleModelRocketWindow();
    makeRequests();
    Q_EMIT window.optimizationRequested();
    Q_EMIT window.optimizationRequested();
    const QList<GeneralOptimizationDialog*> dialogs = dialogsOf(window);
    ASSERT_EQ(dialogs.size(), 2);
    EXPECT_TRUE(isADialogOf(*dialogs[0], window));
    EXPECT_TRUE(isADialogOf(*dialogs[1], window));
    EXPECT_NE(&dialogs[0]->workingCopy(), &dialogs[1]->workingCopy());
    EXPECT_TRUE(prompts().prompts().empty());

    // A dialog closed is deleted (DISPOSE_ON_CLOSE).
    const QPointer<GeneralOptimizationDialog> first(dialogs[0]);
    first->closeButton().click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(first.isNull());
    EXPECT_EQ(dialogsOf(window).size(), 1);
}

TEST_F(OptimizationRequestsTest, ADesignWithoutSimulationsGetsTheMessageAndNoDialog)
{
    MainWindow& window = manager().newDesign();
    makeRequests();
    Q_EMIT window.optimizationRequested();
    EXPECT_TRUE(dialogsOf(window).isEmpty());
    ASSERT_EQ(prompts().prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts().prompts().front();
    EXPECT_EQ(message.kind, Gui::Test::ScriptedUserPrompts::Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("No simulations"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("INFORMATION"),
                           QStringLiteral("No simulations created yet to optimize")}));
}

/// Starts a run of @p dialog that asks for a flight (the nose cone's length, the apogee
/// maximized) and turns the event loop until a flight waits on @p executor (STEPPED); whether
/// one does.
[[nodiscard]] bool startAFlightRunOf(const GeneralOptimizationDialog&     dialog,
                                     Gui::Test::ManualSimulationExecutor& executor)
{
    executor.setMode(Gui::Test::ManualSimulationExecutor::Mode::STEPPED);
    const std::shared_ptr<SimulationModifier> length = Gui::Test::optimizationModifierOf(
        dialog.treeModel().modifiers(),
        Gui::Test::componentNamed(dialog.workingCopy(), "Nose cone"), "Length");
    if (length == nullptr || !dialog.tableModel().addModifiers(std::span(&length, 1)))
    {
        return false;
    }
    dialog.startButton().click();
    for (int turn = 0; turn < kMaxTurns && executor.submittedJobs().empty(); ++turn)
    {
        QCoreApplication::processEvents();
    }
    return dialog.isRunning() && !executor.submittedJobs().empty();
}

/// Whether @p dialog is there, closed, hidden and without a worker (its run stopped).
[[nodiscard]] testing::AssertionResult isClosedWithoutAWorker(
    const GeneralOptimizationDialog* dialog)
{
    if (dialog == nullptr)
    {
        return testing::AssertionFailure() << "the dialog is gone already";
    }
    if (!dialog->isClosed() || dialog->isVisible() || dialog->worker() != nullptr)
    {
        return testing::AssertionFailure() << "the dialog is open, or has a worker";
    }
    return testing::AssertionSuccess();
}

TEST_F(OptimizationRequestsTest, ClosingTheWindowClosesItsDialogsAndStopsTheirRuns)
{
    // OpenRocket bug 160: Java's window close disposes the dialog and leaves its run going.
    MainWindow& window = simpleModelRocketWindow();
    makeRequests();
    Q_EMIT window.optimizationRequested();
    const QList<GeneralOptimizationDialog*> dialogs = dialogsOf(window);
    ASSERT_EQ(dialogs.size(), 1);
    const QPointer<GeneralOptimizationDialog> dialog(dialogs.front());
    ASSERT_TRUE(startAFlightRunOf(*dialogs.front(), executor()));
    const auto submitted = executor().submittedJobs().size();

    // The settled design is not saved: its window asks, and the test discards it.
    scriptedPrompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::DISCARD);
    EXPECT_TRUE(manager().close(window));
    EXPECT_TRUE(isClosedWithoutAWorker(dialog.data()));
    EXPECT_EQ(executor().abandonedJobs().size(), submitted);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(dialog.isNull());
    EXPECT_EQ(executor().submittedJobs().size(), submitted);
    // Nothing but the window's question.
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, Gui::Test::ScriptedUserPrompts::Kind::SAVE_CHANGES);
}

}  // namespace

}  // namespace QtRocket::Gui
