// Tools > Component analysis as the running application answers it (ComponentAnalysisRequests,
// made and owned by the ApplicationSession, as main() makes it, with the test's questions): the
// item enabled in every window, the application's one component analysis dialog shown over the
// window that asks, moved by another window's request, closed by its own window's close only
// (OpenRocket bug 133), and what it keeps for the next dialog: the settings of the same design,
// the sweep ranges of every design.
//
// Until run 2's part G5 served the item, the stub kept it disabled and answered nothing (the tests
// KeepsTheItemDisabledInEveryWindow and AnswersNoRequestYet, replaced by
// TheItemIsEnabledInEveryWindow and TheItemShowsTheDialogOfItsWindowsDesign).

#include "QtRocket/gui/main/ComponentAnalysisRequests.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <utility>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QString>
#include <QTabWidget>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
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
class ComponentAnalysisRequestsTest : public Gui::Test::GuiTest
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
        // The windows (the dialog with them), the documents and the services go first.
        endSession();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    /// Ends the application: its requests (closing the dialog), windows and services.
    void endSession()
    {
        m_session = nullptr;
        m_first   = nullptr;
        m_second  = nullptr;
        m_prompts = nullptr;
    }

    [[nodiscard]] ApplicationSession&        session() const { return *m_session; }
    [[nodiscard]] ComponentAnalysisRequests& requests() const
    {
        return m_session->componentAnalysisRequests();
    }
    [[nodiscard]] MainWindow&                           first() const { return *m_first; }
    [[nodiscard]] MainWindow&                           second() const { return *m_second; }
    [[nodiscard]] const Gui::Test::ScriptedUserPrompts& prompts() const { return *m_prompts; }

    /// Chooses Tools > Component analysis in @p window; the dialog shown, or null (with a test
    /// failure) when none is.
    [[nodiscard]] ComponentAnalysisDialog* request(const MainWindow& window) const
    {
        window.menus().componentAnalysisAction()->trigger();
        ComponentAnalysisDialog* const dialog = requests().dialog();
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

/// The component analysis dialogs that show.
[[nodiscard]] std::size_t visibleComponentAnalysisDialogs()
{
    std::size_t count = 0;
    for (const QWidget* const widget : QApplication::topLevelWidgets())
    {
        if (qobject_cast<const ComponentAnalysisDialog*>(widget) != nullptr && widget->isVisible())
        {
            ++count;
        }
    }
    return count;
}

/// The dialog @p dialog guards, which is still there (through a raw pointer: GCC's -O3
/// -Wnull-dereference takes QPointer's operator-> into an inline accessor for a possible null).
[[nodiscard]] const ComponentAnalysisDialog& stillThere(
    const QPointer<ComponentAnalysisDialog>& dialog)
{
    const ComponentAnalysisDialog* const pointer = dialog.data();
    QTROCKET_ASSERT(pointer != nullptr);
    return *pointer;
}

/// Gives @p dialog's General tab settings other than the defaults: the wind direction 1 rad
/// (which turns Worst off) and the Plot / Export tab selected.
void changeTheSettingsOf(const ComponentAnalysisDialog& dialog)
{
    DoubleBinding& theta = *dialog.generalPanel().thetaBinding();
    theta.setValue(1.0);
    dialog.tabs().setCurrentIndex(1);
}

/// Sets the maximum of @p dialog's sweep range to @p maximum (the Plot / Export tab's Mach number,
/// the parameter selected at first).
void setTheMachSweepsMaximum(const ComponentAnalysisDialog& dialog, double maximum)
{
    DoubleBinding& binding = *dialog.plotExportPanel().maxBinding();
    binding.setValue(maximum);
}

/// The Mach number's sweep range.
[[nodiscard]] const CADomainDataType& machDomain()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

TEST_F(ComponentAnalysisRequestsTest, TheItemIsEnabledInEveryWindow)
{
    // The first window was open before the second (made at the start), the second opened after
    // the requests were made (WindowManager::windowOpened()).
    EXPECT_TRUE(first().menus().componentAnalysisAction()->isEnabled());
    EXPECT_TRUE(second().menus().componentAnalysisAction()->isEnabled());
}

TEST_F(ComponentAnalysisRequestsTest, TheItemShowsTheDialogOfItsWindowsDesign)
{
    // ComponentAnalysisDialog.showDialog(document, rocketpanel): modeless, owned by the window.
    EXPECT_EQ(requests().dialog(), nullptr);
    const ComponentAnalysisDialog* const dialog = request(second());
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_FALSE(dialog->isModal());
    EXPECT_EQ(dialog->parentWidget(), &second());
    EXPECT_EQ(&dialog->document(), &second().document());
    EXPECT_EQ(dialog->rocketPanel(), second().componentRocketPanel());
    EXPECT_EQ(visibleComponentAnalysisDialogs(), 1U);
    // A design without kept settings: the defaults (Worst on, the General tab).
    EXPECT_TRUE(dialog->generalPanel().worstToggle().isChecked());
    EXPECT_EQ(dialog->tabs().currentIndex(), 0);
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ComponentAnalysisRequestsTest, ARequestOfAnotherWindowMovesTheOneDialog)
{
    // Java's showDialog(): the dialog of the first window disposed (keeping its settings), the
    // second window's shown; the sweep ranges, Java's statics, go along to any design.
    const QPointer<ComponentAnalysisDialog> firstDialog = request(first());
    ASSERT_FALSE(firstDialog.isNull());
    setTheMachSweepsMaximum(stillThere(firstDialog), 3.0);
    const ComponentAnalysisDialog* const secondDialog = request(second());
    ASSERT_NE(secondDialog, nullptr);
    ASSERT_FALSE(firstDialog.isNull());
    EXPECT_NE(secondDialog, firstDialog.data());
    EXPECT_TRUE(stillThere(firstDialog).isClosed());
    EXPECT_FALSE(stillThere(firstDialog).isVisible());
    EXPECT_EQ(secondDialog->parentWidget(), &second());
    EXPECT_TRUE(secondDialog->isVisible());
    EXPECT_EQ(visibleComponentAnalysisDialogs(), 1U);
    EXPECT_EQ(requests().retainedDocument(), &first().document());
    EXPECT_EQ(requests().ranges().of(machDomain()).getMax(), 3.0);
    EXPECT_EQ(secondDialog->ranges().of(machDomain()).getMax(), 3.0);
    // The closed dialog is deleted later.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(firstDialog.isNull());
}

TEST_F(ComponentAnalysisRequestsTest, ClosingAnotherWindowKeepsTheDialogAndItsDesignsSettings)
{
    // OpenRocket bug 133: BasicFrame.closeAction() calls ComponentAnalysisDialog.hideDialog()
    // whichever window closes, which closes the dialog of another window's design and forgets the
    // settings kept for it. The second window's dialog, closed with Close, keeps its settings;
    // the dialog shown again starts from them; closing the first window leaves both alone.
    const ComponentAnalysisDialog* const kept = request(second());
    ASSERT_NE(kept, nullptr);
    changeTheSettingsOf(*kept);
    kept->closeButton().click();
    ASSERT_EQ(requests().retainedDocument(), &second().document());
    const QPointer<ComponentAnalysisDialog> dialog = request(second());
    ASSERT_FALSE(dialog.isNull());

    closeWindow(first());
    ASSERT_FALSE(dialog.isNull());
    EXPECT_EQ(requests().dialog(), dialog.data());
    EXPECT_FALSE(stillThere(dialog).isClosed());
    EXPECT_TRUE(stillThere(dialog).isVisible());
    EXPECT_EQ(requests().retainedDocument(), &second().document());
    EXPECT_TRUE(requests().retainedSettings().has_value());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_FALSE(dialog.isNull());
}

TEST_F(ComponentAnalysisRequestsTest, ClosingItsWindowClosesTheDialogKeepingNoSettings)
{
    // Java's hideDialog() for the window's own dialog: closed without keeping its settings, and
    // those kept for the window's design forgotten; the sweep ranges stay (Java's statics).
    const ComponentAnalysisDialog* const earlier = request(first());
    ASSERT_NE(earlier, nullptr);
    earlier->closeButton().click();
    ASSERT_EQ(requests().retainedDocument(), &first().document());
    const QPointer<ComponentAnalysisDialog> dialog = request(first());
    ASSERT_FALSE(dialog.isNull());
    changeTheSettingsOf(stillThere(dialog));
    setTheMachSweepsMaximum(stillThere(dialog), 3.0);
    const QSignalSpy finished(dialog.data(), &QDialog::finished);

    closeWindow(first());
    EXPECT_EQ(finished.count(), 1);
    ASSERT_FALSE(dialog.isNull());
    EXPECT_TRUE(stillThere(dialog).isClosed());
    EXPECT_FALSE(stillThere(dialog).isVisible());
    EXPECT_FALSE(stillThere(dialog).retainsSettingsOnClose());
    EXPECT_EQ(requests().dialog(), nullptr);
    EXPECT_EQ(requests().retainedDocument(), nullptr);
    EXPECT_FALSE(requests().retainedSettings().has_value());
    EXPECT_EQ(requests().ranges().of(machDomain()).getMax(), 3.0);
    EXPECT_EQ(visibleComponentAnalysisDialogs(), 0U);
}

TEST_F(ComponentAnalysisRequestsTest, TheSettingsAreKeptForTheNextDialogOfTheSameDesign)
{
    // Java's DialogSettings of retainedDocument: kept at a close, for the same design only, in
    // place of another design's.
    const ComponentAnalysisDialog* const dialog = request(first());
    ASSERT_NE(dialog, nullptr);
    changeTheSettingsOf(*dialog);
    const ComponentAnalysisDialog::Settings kept = dialog->settings();
    EXPECT_FALSE(kept.general.worstSelected);
    dialog->closeButton().click();
    EXPECT_EQ(requests().retainedDocument(), &first().document());
    EXPECT_EQ(requests().retainedSettings(), std::optional(kept));

    const ComponentAnalysisDialog* const again = request(first());
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->settings(), kept);
    EXPECT_EQ(again->tabs().currentIndex(), 1);
    EXPECT_FALSE(again->generalPanel().worstToggle().isChecked());

    // Another design's dialog starts from the defaults; its close keeps its settings in place of
    // the first design's, whose next dialog then starts from the defaults too.
    const ComponentAnalysisDialog* const other = request(second());
    ASSERT_NE(other, nullptr);
    EXPECT_TRUE(other->settings().general.worstSelected);
    EXPECT_EQ(other->tabs().currentIndex(), 0);
    other->closeButton().click();
    EXPECT_EQ(requests().retainedDocument(), &second().document());
    const ComponentAnalysisDialog* const fresh = request(first());
    ASSERT_NE(fresh, nullptr);
    EXPECT_TRUE(fresh->settings().general.worstSelected);
    EXPECT_EQ(fresh->tabs().currentIndex(), 0);
}

TEST_F(ComponentAnalysisRequestsTest, ARequestWhileItsDialogIsOpenShowsItAgainWithItsSettings)
{
    // Java disposes the open dialog and makes the new one before the disposed one's windowClosed
    // listener keeps its settings (dispose() posts WINDOW_CLOSED): its new dialog starts from the
    // settings kept before, here the defaults, and the listener then loses track of the new
    // dialog, which the next request leaves open (tools/openrocket-probes/
    // component-analysis-requests, its step 3; an OpenRocket bug found while porting, unnumbered).
    // QtRocket closes the open dialog first, keeping its settings, and shows the new one from them.
    const QPointer<ComponentAnalysisDialog> dialog = request(first());
    ASSERT_FALSE(dialog.isNull());
    changeTheSettingsOf(stillThere(dialog));
    const ComponentAnalysisDialog::Settings settings = stillThere(dialog).settings();

    const ComponentAnalysisDialog* const again = request(first());
    ASSERT_NE(again, nullptr);
    ASSERT_FALSE(dialog.isNull());
    EXPECT_NE(again, dialog.data());
    EXPECT_TRUE(stillThere(dialog).isClosed());
    EXPECT_EQ(again->settings(), settings);
    EXPECT_EQ(visibleComponentAnalysisDialogs(), 1U);
}

TEST_F(ComponentAnalysisRequestsTest, ARequestReadsItsDesignsSettingsBeforeTheOpenDialogKeepsItsOwn)
{
    // Java's new dialog reads `document == retainedDocument ? retainedSettings : null` in its
    // constructor, before the windowClosed listener of the dialog showDialog() disposed keeps
    // that dialog's settings (dispose() posts WINDOW_CLOSED): the second design's kept settings
    // come back although the first design's dialog was open, and only then are the first
    // design's kept in their place.
    const ComponentAnalysisDialog* const closed = request(second());
    ASSERT_NE(closed, nullptr);
    changeTheSettingsOf(*closed);
    const ComponentAnalysisDialog::Settings kept = closed->settings();
    closed->closeButton().click();
    ASSERT_EQ(requests().retainedDocument(), &second().document());
    const QPointer<ComponentAnalysisDialog> replaced = request(first());
    ASSERT_FALSE(replaced.isNull());
    const ComponentAnalysisDialog::Settings replacedSettings = stillThere(replaced).settings();

    const ComponentAnalysisDialog* const dialog = request(second());
    ASSERT_NE(dialog, nullptr);
    ASSERT_FALSE(replaced.isNull());
    EXPECT_TRUE(stillThere(replaced).isClosed());
    EXPECT_EQ(dialog->settings(), kept);
    EXPECT_FALSE(dialog->generalPanel().worstToggle().isChecked());
    EXPECT_EQ(dialog->tabs().currentIndex(), 1);
    EXPECT_EQ(requests().retainedDocument(), &first().document());
    EXPECT_EQ(requests().retainedSettings(), std::optional(replacedSettings));
}

TEST_F(ComponentAnalysisRequestsTest, TheEndOfTheApplicationClosesTheDialogBeforeTheWindows)
{
    // The requests go before the windows (ApplicationSession): the dialog closes then, keeping
    // nothing, as BasicFrame's quit closes it with its window.
    const ComponentAnalysisDialog* const dialog = request(first());
    ASSERT_NE(dialog, nullptr);
    const QSignalSpy finished(dialog, &QDialog::finished);
    endSession();
    EXPECT_EQ(finished.count(), 1);
}

}  // namespace

}  // namespace QtRocket::Gui
