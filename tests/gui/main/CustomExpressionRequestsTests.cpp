// Tools > Custom expressions as the running application answers it (CustomExpressionRequests,
// made and owned by the ApplicationSession, as main() makes it, with the test's questions): the
// item enabled in every window, each window's one custom expressions dialog shown over it (made at
// its first request, shown again at the next), made anew after it closed, and closed with its
// window only.
//
// Until run 3's part E3 served the item, the stub kept it disabled and answered nothing (the tests
// KeepsTheItemDisabledInEveryWindow and AnswersNoRequestYet over a WindowManager, replaced by
// TheItemIsEnabledInEveryWindow and TheItemShowsTheDialogOfItsWindowsDesign: the item's request now
// shows a dialog, which the stub's tests asserted it did not).

#include "QtRocket/gui/main/CustomExpressionRequests.h"

#include <cstddef>
#include <memory>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QWidget>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionDialog.h"
#include "QtRocket/gui/dialogs/customexpression/CustomExpressionPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/BugError.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

/// The running application (ApplicationSession over the build tree's data, a preferences file of
/// the test's own and the test's questions), with its first window (a New design) and a second
/// one on a New design of its own.
class CustomExpressionRequestsTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        auto prompts     = std::make_unique<Gui::Test::ScriptedUserPrompts>();
        m_prompts        = prompts.get();
        auto preferences = std::make_unique<SettingsPreferences>(
            QtStrings::fromPath(m_directory.resolve("QtRocket.ini")));
        // No window runs a simulation on its own (GuiTestSupport.h).
        preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        auto context = std::make_unique<ApplicationContext>(
            std::move(preferences), DataPaths::forApplication(), std::move(prompts));
        ApplicationSession::Options options;
        options.lastWindowBehaviour    = WindowManager::LastWindowBehaviour::EXIT;
        Application* const application = Application::current();
        QTROCKET_ASSERT(application != nullptr);
        m_session = std::make_unique<ApplicationSession>(*application, std::move(context), options);
        QTROCKET_ASSERT(m_session->windows().windowCount() == 1);
        m_first  = m_session->windows().windows().front();
        m_second = &m_session->windows().newDesign();
    }

    void TearDown() override
    {
        // The windows (the dialogs with them), the documents and the services go first.
        endSession();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// Ends the application: its requests, windows (the dialogs with them) and services.
    void endSession()
    {
        m_session = nullptr;
        m_first   = nullptr;
        m_second  = nullptr;
        m_prompts = nullptr;
    }

    [[nodiscard]] CustomExpressionRequests& requests() const
    {
        return m_session->customExpressionRequests();
    }
    [[nodiscard]] MainWindow&                           first() const { return *m_first; }
    [[nodiscard]] MainWindow&                           second() const { return *m_second; }
    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const { return *m_prompts; }

    /// Chooses Tools > Custom expressions in @p window; the dialog of @p window then, or null
    /// (with a test failure) when it has none.
    [[nodiscard]] CustomExpressionDialog* request(const MainWindow& window) const
    {
        window.menus().customExpressionsAction()->trigger();
        CustomExpressionDialog* const dialog = requests().dialog(window);
        EXPECT_NE(dialog, nullptr);
        return dialog;
    }

    /// Closes @p window as its close button does (WindowManager::close(), no question: a New
    /// design is saved).
    void closeWindow(MainWindow& window) const { ASSERT_TRUE(m_session->windows().close(window)); }

private:
    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts*     m_prompts{nullptr};
    std::unique_ptr<ApplicationSession> m_session;
    MainWindow*                         m_first{nullptr};
    MainWindow*                         m_second{nullptr};
};

/// The custom expressions dialogs that show.
[[nodiscard]] std::size_t visibleCustomExpressionDialogs()
{
    std::size_t count = 0;
    for (const QWidget* const widget : QApplication::topLevelWidgets())
    {
        if (qobject_cast<const CustomExpressionDialog*>(widget) != nullptr && widget->isVisible())
        {
            ++count;
        }
    }
    return count;
}

/// The dialog @p dialog guards, which is still there (through a raw pointer: GCC's -O3
/// -Wnull-dereference takes QPointer's operator-> into an inline accessor for a possible null).
[[nodiscard]] const CustomExpressionDialog& stillThere(
    const QPointer<CustomExpressionDialog>& dialog)
{
    const CustomExpressionDialog* const pointer = dialog.data();
    QTROCKET_ASSERT(pointer != nullptr);
    return *pointer;
}

TEST_F(CustomExpressionRequestsTest, TheItemIsEnabledInEveryWindow)
{
    // The first window was open before the requests were made (at the start), the second opened
    // after (WindowManager::windowOpened()).
    EXPECT_TRUE(first().menus().customExpressionsAction()->isEnabled());
    EXPECT_TRUE(second().menus().customExpressionsAction()->isEnabled());
}

TEST_F(CustomExpressionRequestsTest, TheItemShowsTheDialogOfItsWindowsDesign)
{
    // BasicFrame's item: new CustomExpressionDialog(document, frame).setVisible(true), modeless,
    // owned by the window.
    EXPECT_EQ(requests().dialog(second()), nullptr);
    const CustomExpressionDialog* const dialog = request(second());
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_FALSE(dialog->isModal());
    EXPECT_EQ(dialog->parentWidget(), &second());
    EXPECT_EQ(&dialog->document(), &second().document());
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Custom Expressions"));
    EXPECT_EQ(requests().dialog(first()), nullptr);
    EXPECT_EQ(visibleCustomExpressionDialogs(), 1U);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(CustomExpressionRequestsTest, ARequestWhileItsDialogIsOpenShowsThatDialog)
{
    // One dialog per window (plan 14.2; OpenRocket opens another at every request), raised over
    // the others: the offscreen platform cannot, and says so.
    const CustomExpressionDialog* const dialog = request(first());
    ASSERT_NE(dialog, nullptr);
    const Gui::Test::ExpectedQtMessage raised(QStringLiteral("does not support raise\\(\\)"));
    EXPECT_EQ(request(first()), dialog);
    EXPECT_EQ(requests().showDialog(first()), dialog);
    EXPECT_EQ(raised.count(), 2);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(visibleCustomExpressionDialogs(), 1U);
}

TEST_F(CustomExpressionRequestsTest, EachWindowHasADialogOfItsOwn)
{
    const CustomExpressionDialog* const firstDialog  = request(first());
    const CustomExpressionDialog* const secondDialog = request(second());
    ASSERT_NE(firstDialog, nullptr);
    ASSERT_NE(secondDialog, nullptr);
    EXPECT_NE(firstDialog, secondDialog);
    EXPECT_EQ(firstDialog->parentWidget(), &first());
    EXPECT_EQ(&firstDialog->document(), &first().document());
    EXPECT_EQ(secondDialog->parentWidget(), &second());
    EXPECT_EQ(&secondDialog->document(), &second().document());
    EXPECT_TRUE(firstDialog->isVisible());
    EXPECT_TRUE(secondDialog->isVisible());
    EXPECT_EQ(visibleCustomExpressionDialogs(), 2U);
}

TEST_F(CustomExpressionRequestsTest, ClosingAWindowClosesItsDialogAndNoOther)
{
    // BasicFrame.closeAction() disposes the frame with the dialogs it owns.
    const QPointer<CustomExpressionDialog> firstDialog  = request(first());
    const QPointer<CustomExpressionDialog> secondDialog = request(second());
    ASSERT_FALSE(firstDialog.isNull());
    ASSERT_FALSE(secondDialog.isNull());
    closeWindow(first());
    ASSERT_FALSE(firstDialog.isNull());
    EXPECT_FALSE(stillThere(firstDialog).isVisible());
    ASSERT_FALSE(secondDialog.isNull());
    EXPECT_TRUE(stillThere(secondDialog).isVisible());
    EXPECT_EQ(requests().dialog(second()), secondDialog.data());
    EXPECT_EQ(visibleCustomExpressionDialogs(), 1U);
    // The closed dialog goes later (with its close, or with its window).
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(firstDialog.isNull());
    EXPECT_FALSE(secondDialog.isNull());
}

TEST_F(CustomExpressionRequestsTest, AClosedDialogIsMadeAnewAtTheNextRequest)
{
    // Its Close (DISPOSE_ON_CLOSE): the window has no dialog from then on, the dialog is deleted
    // later, and the next request makes another.
    const QPointer<CustomExpressionDialog> closed = request(second());
    ASSERT_FALSE(closed.isNull());
    stillThere(closed).panel().closeButton().click();
    EXPECT_EQ(requests().dialog(second()), nullptr);
    ASSERT_FALSE(closed.isNull());
    EXPECT_FALSE(stillThere(closed).isVisible());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(closed.isNull());

    const CustomExpressionDialog* const made = request(second());
    ASSERT_NE(made, nullptr);
    EXPECT_TRUE(made->isVisible());
    EXPECT_EQ(made->parentWidget(), &second());
    EXPECT_EQ(visibleCustomExpressionDialogs(), 1U);
}

TEST_F(CustomExpressionRequestsTest, TheEndOfTheApplicationTakesTheDialogsAlong)
{
    // The requests go before the windows (ApplicationSession), which take their dialogs along.
    const QPointer<CustomExpressionDialog> firstDialog  = request(first());
    const QPointer<CustomExpressionDialog> secondDialog = request(second());
    ASSERT_FALSE(firstDialog.isNull());
    ASSERT_FALSE(secondDialog.isNull());
    endSession();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(firstDialog.isNull());
    EXPECT_TRUE(secondDialog.isNull());
}

}  // namespace

}  // namespace QtRocket::Gui
