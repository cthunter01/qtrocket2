// The application's opener of the preferences dialog (WindowPreferencesOpener): over the windows of
// a WindowManager, and in the running application (ApplicationSession), where the services' opener
// forwards to it and a material combo box's "Edit materials" opens its window's preferences dialog
// on the Materials tab, the configuration dialog still open behind it.

#include "QtRocket/gui/app/WindowPreferencesOpener.h"

#include <memory>
#include <string_view>
#include <utility>

#include <QCheckBox>
#include <QCoreApplication>
#include <QEvent>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/MaterialTableModel.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/PreferencesOpener.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using Tab = PreferencesTab;

/// Delivers the posted events until the windows are done.
void settleWindows()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::processEvents();
    }
}

/// The first row of the material named @p name on @p page, -1 for none.
[[nodiscard]] int rowOfMaterial(const MaterialEditPanel& page, std::string_view name)
{
    for (int row = 0; row < page.model().rowCount(); ++row)
    {
        if (page.model().material(row).getName() == name)
        {
            return row;
        }
    }
    return -1;
}

/// Two windows of new designs over the test's services, and the opener over them.
class WindowPreferencesOpenerTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    WindowManager::LastWindowBehaviour::EXIT);
        m_first   = &m_manager->newDesign();
        m_second  = &m_manager->newDesign();
        m_opener  = std::make_unique<WindowPreferencesOpener>(*m_manager);
        settleWindows();
    }

    void TearDown() override
    {
        m_opener  = nullptr;
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        GuiTest::TearDown();
    }

    Gui::Test::TestGuiServices               m_services;
    OpenRocketClipboard                      m_clipboard;
    std::unique_ptr<WindowManager>           m_manager;
    std::unique_ptr<WindowPreferencesOpener> m_opener;
    MainWindow*                              m_first  = nullptr;
    MainWindow*                              m_second = nullptr;
};

TEST_F(WindowPreferencesOpenerTest, OpensThePreferencesOverTheWindowOfTheDocumentOnTheTab)
{
    // Java's MaterialComboBox: PreferencesDialog.showPreferences(frame of the document,
    // TAB_MATERIALS).
    m_opener->showPreferences(m_second->document(), Tab::MATERIALS);
    PreferencesDialog* const dialog = m_manager->preferencesDialog();
    ASSERT_NE(dialog, nullptr);
    const QPointer<PreferencesDialog> shown(dialog);
    EXPECT_EQ(dialog->parentWidget(), m_second);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog->tabs()->currentWidget(), dialog->materialsPage());
    dialog->okButton()->click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(shown.isNull());
}

TEST_F(WindowPreferencesOpenerTest, EveryTabOpensOnItsPage)
{
    m_opener->showPreferences(m_first->document(), Tab::UI);
    ASSERT_NE(m_manager->preferencesDialog(), nullptr);
    EXPECT_EQ(m_manager->preferencesDialog()->tabs()->currentWidget(),
              m_manager->preferencesDialog()->page(Tab::UI));
    m_opener->showPreferences(m_first->document(), Tab::GRAPHICS);
    ASSERT_NE(m_manager->preferencesDialog(), nullptr);
    EXPECT_EQ(m_manager->preferencesDialog()->tabs()->currentWidget(),
              m_manager->preferencesDialog()->page(Tab::GRAPHICS));
    m_manager->preferencesDialog()->okButton()->click();
}

TEST_F(WindowPreferencesOpenerTest, ADocumentNoWindowShowsOpensNothing)
{
    const std::unique_ptr<OpenRocketDocument> elsewhere =
        OpenRocketDocumentFactory::createNewRocket();
    m_opener->showPreferences(*elsewhere, Tab::MATERIALS);
    EXPECT_EQ(m_manager->preferencesDialog(), nullptr);
}

TEST_F(WindowPreferencesOpenerTest, ADialogStillOpenIsClosedAsByOkFirst)
{
    // PreferencesDialog.showPreferences() disposes the previous dialog, which stores.
    m_opener->showPreferences(m_first->document(), Tab::GENERAL);
    PreferencesDialog* const first = m_manager->preferencesDialog();
    ASSERT_NE(first, nullptr);
    const QPointer<PreferencesDialog> firstShown(first);
    first->generalPage()->openLastDesign()->click();
    m_opener->showPreferences(m_second->document(), Tab::MATERIALS);
    ASSERT_FALSE(firstShown.isNull());
    EXPECT_TRUE(first->isClosed());
    EXPECT_TRUE(m_services.preferences().isAutoOpenLastDesignOnStartupEnabled());
    const PreferencesDialog* const second = m_manager->preferencesDialog();
    ASSERT_NE(second, nullptr);
    EXPECT_NE(second, firstShown.data());
    EXPECT_EQ(second->parentWidget(), m_second);
    second->okButton()->click();
}

/// The running application, started as main() starts it (the build tree's data, a preferences
/// file of the test's own, the test's questions), with the configuration dialog's state
/// forgotten before and after.
class WindowPreferencesOpenerSessionTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
        auto preferences = std::make_unique<SettingsPreferences>(
            QtStrings::fromPath(m_directory.resolve("QtRocket.ini")));
        // No window runs a simulation on its own (GuiTestSupport.h).
        preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        auto context = std::make_unique<ApplicationContext>(
            std::move(preferences), DataPaths::forApplication(),
            std::make_unique<Gui::Test::ForwardingUserPrompts>(m_scripted));
        ApplicationSession::Options options;
        options.lastWindowBehaviour    = WindowManager::LastWindowBehaviour::EXIT;
        Application* const application = Application::current();
        QTROCKET_ASSERT(application != nullptr);
        m_session = std::make_unique<ApplicationSession>(*application, std::move(context), options);
    }

    void TearDown() override
    {
        m_session = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        OpenRocketClipboard::instance().clear();
        ComponentConfigDialog::forgetPreviousDialogs();
        GuiTest::TearDown();
    }

    [[nodiscard]] ApplicationSession& session() const { return *m_session; }

    /// The window the application started with (a New design).
    [[nodiscard]] MainWindow& firstWindow() const
    {
        QTROCKET_ASSERT(m_session->windows().windowCount() > 0);
        return *m_session->windows().windows().front();
    }

private:
    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts      m_scripted;
    std::unique_ptr<ApplicationSession> m_session;
};

TEST_F(WindowPreferencesOpenerSessionTest, TheServicesOpenerOpensTheWindowsPreferences)
{
    // The context's opener (which every copy of the services hands out) forwards to the
    // session's, over its windows.
    const GuiServices& services = session().context().services();
    EXPECT_EQ(services.preferencesOpener(), &session().context().preferencesOpener());
    ASSERT_NE(services.preferencesOpener(), nullptr);
    services.preferencesOpener()->showPreferences(firstWindow().document(), Tab::UI);
    const PreferencesDialog* const dialog = session().windows().preferencesDialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &firstWindow());
    EXPECT_EQ(dialog->tabs()->currentWidget(), dialog->page(Tab::UI));
    dialog->okButton()->click();
}

TEST_F(WindowPreferencesOpenerSessionTest, EditMaterialsOpensTheWindowsMaterialsTab)
{
    // A body tube's configuration dialog in the first of two windows: its material combo box's
    // "Edit materials" opens the preferences dialog over that window on Materials, over its
    // design (whose document material the page lists), the configuration dialog still open
    // behind it (Java: PreferencesDialog.showPreferences(frame, TAB_MATERIALS)).
    MainWindow&         window   = firstWindow();
    const MainWindow&   other    = session().windows().newDesign();
    OpenRocketDocument& document = window.document();
    ASSERT_NE(&other, &window);
    document.getDocumentMaterials().addMaterial(
        Material::newMaterial(Material::Type::BULK, "Material of the first design", 321.0,
                              MaterialGroup::CUSTOM, true, true));
    BodyTube& tube = document.getRocket().getChild(0).addChild(std::make_unique<BodyTube>());
    ComponentConfigDialog::showDialog(window, session().context().services(), document, tube);
    // A raw pointer for the calls (GCC's -Wnull-dereference on QPointer's operator->), the
    // QPointer to see that the dialog stays.
    const ComponentConfigDialog* const configuration = ComponentConfigDialog::dialog();
    ASSERT_NE(configuration, nullptr);
    const QPointer<const ComponentConfigDialog> stays(configuration);
    const auto* const                           combo =
        configuration->findChild<MaterialComboBox*>(QStringLiteral("Material"));
    ASSERT_NE(combo, nullptr);

    combo->editMaterialsButton().click();
    // The combo box asks once its popup has closed (a zero-time timer).
    QCoreApplication::processEvents();
    PreferencesDialog* const dialog = session().windows().preferencesDialog();
    ASSERT_NE(dialog, nullptr);
    const QPointer<PreferencesDialog> shown(dialog);
    EXPECT_EQ(dialog->parentWidget(), &window);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog->tabs()->currentWidget(), dialog->materialsPage());
    const int row = rowOfMaterial(*dialog->materialsPage(), "Material of the first design");
    ASSERT_GE(row, 0);
    EXPECT_EQ(dialog->materialsPage()->model().cellText(row, MaterialTableModel::kScopeColumn),
              QStringLiteral("Document"));
    ASSERT_FALSE(stays.isNull());
    EXPECT_TRUE(configuration->isVisible());
    EXPECT_EQ(ComponentConfigDialog::dialog(), configuration);

    dialog->okButton()->click();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(shown.isNull());
    ASSERT_FALSE(stays.isNull());
    EXPECT_TRUE(configuration->isVisible());
}

}  // namespace

}  // namespace QtRocket::Gui
