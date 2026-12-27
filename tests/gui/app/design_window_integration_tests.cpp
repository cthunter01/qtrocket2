// The design windows of the running application (ApplicationSession, as main() makes it, with the
// test's questions) and what runs 1 to 3 left to connect: File > Properties and the examples
// asking for the rocket's configuration dialog, Save as with the "Save Design Info" dialog (the
// application's own, answered by NextModalDialog; the user's decisions R3-1 and R3-3), the edits
// of the configuration dialog committed before a save, and components dragged or pasted from one
// window into another with their decal images; and Milestone 8's RockSim import in the running
// application: a .rkt of the command line, the recent files it and its Save as lead, its Open
// recent item in the next session and the reopening of the last design at the start (the import
// in a window, way by way: main/rocksim_import_tests.cpp).

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/configdialog/RocketConfig.h"
#include "QtRocket/gui/dialogs/SaveDesignInfoDialog.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/RecentFiles.h"
#include "QtRocket/gui/main/WidgetUserPrompts.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "file/DesignFileEnvironment.h"
#include "main/FileMenusTestSupport.h"
#include "tree/ProbeDesign.h"
#include "tree/TreeEditingSupport.h"
#include "tree/TreeViewMouse.h"

namespace QtRocket::Gui
{

namespace
{

using Behaviour  = WindowManager::LastWindowBehaviour;
using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;
using Gui::Test::ProbeDesign;

/// The questions of the running application: the test's script (ScriptedUserPrompts), but for the
/// "Save Design Info" dialog, which is the application's own (WidgetUserPrompts).
class DesignInformationPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    explicit DesignInformationPrompts(UserPrompts& delegate) noexcept
      : ForwardingUserPrompts(delegate)
    {
    }

    void editDesignInformation(QWidget* parent, const GuiServices& services,
                               OpenRocketDocument& document) override
    {
        m_widgets.editDesignInformation(parent, services, document);
    }

private:
    WidgetUserPrompts m_widgets;
};

/// What the "Save Design Info" dialog showed, and how NextModalDialog answered it.
struct DesignInformationAnswer
{
    enum class Button
    {
        OK,
        CANCEL,
    };

    Button button        = Button::OK;
    bool   dontShowAgain = false;
    /// What it showed: the design name field, and whether the tree had the rocket selected.
    QString*                      designName     = nullptr;
    bool*                         rocketSelected = nullptr;
    const DocumentSelectionModel* selection      = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<SaveDesignInfoDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        *designName                           = dialog->panel().nameField().text();
        const RocketComponent* const selected = selection->selectedComponent();
        *rocketSelected = selected != nullptr && selected->kind() == ComponentKind::ROCKET;
        QTest::keyClicks(&dialog->panel().designerArea(), QStringLiteral("Ann"));
        if (dontShowAgain)
        {
            dialog->dontShowAgainBox().click();
        }
        if (button == Button::OK)
        {
            dialog->okButton().click();
        }
        else
        {
            dialog->cancelButton().click();
        }
    }
};

/// The titles of the windows shown while it lives, in the order they were shown (an event filter
/// of the application).
class ShownWindows final : public QObject
{
public:
    ShownWindows() { QCoreApplication::instance()->installEventFilter(this); }
    ~ShownWindows() override { QCoreApplication::instance()->removeEventFilter(this); }
    ShownWindows(const ShownWindows&)            = delete;
    ShownWindows& operator=(const ShownWindows&) = delete;
    ShownWindows(ShownWindows&&)                 = delete;
    ShownWindows& operator=(ShownWindows&&)      = delete;

    [[nodiscard]] const std::vector<std::string>& titles() const noexcept { return m_titles; }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show)
        {
            if (const auto* const widget = qobject_cast<const QWidget*>(watched);
                widget != nullptr && widget->isWindow())
            {
                m_titles.push_back(QtStrings::toUtf8(widget->windowTitle()));
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::vector<std::string> m_titles;
};

/// The open configuration dialog as "<title>: <main> [<others>]", or "none".
[[nodiscard]] std::string openDialog()
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr || !dialog->isVisible())
    {
        return "none";
    }
    const ComponentSelection& selection = *dialog->configurator().selection();
    std::string               text =
        QtStrings::toUtf8(dialog->windowTitle()) + ": " + selection.getMain().getName() + " [";
    bool first = true;
    for (const RocketComponent* const other : selection.getOthers())
    {
        text += (first ? "" : ", ") + other->getName();
        first = false;
    }
    return text + "]";
}

/// The running application, started as main() starts it (with the platform's data directory of
/// the build tree, a preferences file of the test's own and the test's questions), and the
/// configuration dialog's state forgotten before and after (ConfigDialogTest's rule).
class DesignWindowIntegrationTest : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
        start({});
    }

    void TearDown() override
    {
        stop();
        GuiTest::TearDown();
    }

    /// Ends the running application and starts it again over the same preferences file, with the
    /// design files @p files as its command line: the user's next session.
    void restart(const std::vector<std::filesystem::path>& files = {})
    {
        stop();
        start(files);
    }

    [[nodiscard]] ApplicationSession&             session() const { return *m_session; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_scripted; }
    [[nodiscard]] Preferences&                    preferences() const
    {
        return m_session->context().services().preferences();
    }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

    /// The window the application started with (a New design).
    [[nodiscard]] MainWindow& firstWindow() const
    {
        QTROCKET_ASSERT(m_session->windows().windowCount() > 0);
        return *m_session->windows().windows().front();
    }

    /// A window opened on the probes' design (ProbeDesign, one stage).
    [[nodiscard]] MainWindow& openProbeDesign() const
    {
        return m_session->windows().addDocument(
            ProbeDesign::makeDocument(ProbeDesign::Booster::NONE));
    }

    /// The answer of the next Save As's file question: @p name in the test's directory.
    void answerSaveAs(const std::string& name)
    {
        m_scripted.answerSaveFile(UserPrompts::SaveFileAnswer{.file = m_directory.resolve(name),
                                                              .directory = m_directory.path(),
                                                              .saveSimulationData = std::nullopt});
    }

    /// The design saved as @p name in the test's directory, loaded again; null (with a test
    /// failure) when it cannot be.
    [[nodiscard]] std::unique_ptr<OpenRocketDocument> reload(const std::string& name) const
    {
        const QtRocket::Test::DesignFileEnvironment environment;
        Result<LoadedDocument>                      loaded =
            GeneralRocketLoader(environment.context()).load(m_directory.resolve(name));
        EXPECT_TRUE(loaded.has_value()) << (loaded.has_value() ? "" : loaded.error().message);
        return loaded.has_value() ? std::move(loaded->document) : nullptr;
    }

    [[nodiscard]] static DesignPanel& panelOf(const MainWindow& window)
    {
        DesignPanel* const panel = window.componentDesignPanel();
        QTROCKET_ASSERT(panel != nullptr);
        return *panel;
    }

    /// Opens the rocket's dialog of @p window (File > Properties) and types @p name over its name,
    /// without Enter: the edit is still pending.
    static void typeTheRocketsName(const MainWindow& window, const QString& name)
    {
        window.menus().propertiesAction()->trigger();
        const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
        ASSERT_NE(dialog, nullptr);
        QLineEdit& field = dialog->configurator().nameField();
        field.selectAll();
        QTest::keyClicks(&field, name);
    }

    /// A copy of OpenRocket's RockSim test file @p name (tests/data/rkt) in the test's directory.
    [[nodiscard]] std::filesystem::path copyRockSimDesign(const std::string& name) const
    {
        return m_directory.copy(QtRocket::Test::testDataDir() / "rkt" / name, name);
    }

private:
    /// Starts the application as main() starts it, with @p files as the command line's.
    void start(const std::vector<std::filesystem::path>& files)
    {
        auto prompts     = std::make_unique<DesignInformationPrompts>(m_scripted);
        auto preferences = std::make_unique<SettingsPreferences>(
            QtStrings::fromPath(m_directory.resolve("QtRocket.ini")));
        // No window runs a simulation on its own (GuiTestSupport.h).
        preferences->putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        auto context = std::make_unique<ApplicationContext>(
            std::move(preferences), DataPaths::forApplication(), std::move(prompts));
        ApplicationSession::Options options;
        options.files                  = files;
        options.lastWindowBehaviour    = Behaviour::EXIT;
        Application* const application = Application::current();
        QTROCKET_ASSERT(application != nullptr);
        m_session = std::make_unique<ApplicationSession>(*application, std::move(context), options);
    }

    /// Ends the application: the windows, the documents and the services go, and the
    /// application's component clipboard and the configuration dialog's state are left empty.
    void stop()
    {
        m_session = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        OpenRocketClipboard::instance().clear();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts      m_scripted;
    std::unique_ptr<ApplicationSession> m_session;
};

// =========================================================================== the rocket's dialog

TEST_F(DesignWindowIntegrationTest, FilePropertiesOpensTheRocketsDialog)
{
    // BasicFrame: ComponentConfigDialog.showDialog(BasicFrame.this, document, rocket).
    const MainWindow& window = firstWindow();
    window.menus().propertiesAction()->trigger();
    EXPECT_EQ(openDialog(), "Rocket configuration: Rocket []");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &window);
    EXPECT_EQ(window.document().getUndoDetail().nextDescription,
              std::optional<std::string>("Modify Rocket"));
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(DesignWindowIntegrationTest, AnExampleOpensWithItsRocketsDialog)
{
    // ExampleDesignFileAction, BasicFrame.open(URL, parent): the window, then (invokeLater) the
    // rocket's dialog over it.
    const MainWindow& start   = firstWindow();
    QAction* const    example = Gui::Test::menuItem(*start.menus().openExampleMenu(),
                                                    QStringLiteral("A simple model rocket"));
    ASSERT_NE(example, nullptr);
    example->trigger();
    ASSERT_EQ(session().windows().windowCount(), 1U);  // the New design was replaced
    const MainWindow& window = firstWindow();
    EXPECT_NE(&window, &start);
    EXPECT_EQ(openDialog(), "none");
    QCoreApplication::processEvents();
    const std::string rocket = window.document().getRocket().getName();
    EXPECT_EQ(openDialog(), "Rocket configuration: " + rocket + " []");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &window);
    EXPECT_TRUE(prompts().prompts().empty());
}

// =========================================================================== Save as

TEST_F(DesignWindowIntegrationTest, SaveAsShowsTheDesignInformationThenTheFileChooser)
{
    // BasicFrame.saveAsAction(): showSaveRocketInfoDialog() with the rocket selected in the tree
    // and its name shown (the user's decision R3-1), then the file.
    const MainWindow& window = firstWindow();
    ASSERT_TRUE(preferences().isShowSaveRocketInfo());
    QString                          designName;
    bool                             rocketSelected = false;
    const Gui::Test::NextModalDialog answer{
        DesignInformationAnswer{.button         = DesignInformationAnswer::Button::OK,
                                .dontShowAgain  = false,
                                .designName     = &designName,
                                .rocketSelected = &rocketSelected,
                                .selection      = &panelOf(window).selection()}};
    answerSaveAs("info.ork");
    window.menus().saveAsAction()->trigger();
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(designName, QStringLiteral("Rocket"));
    EXPECT_TRUE(rocketSelected);
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(window.document().getFile(), std::optional(directory().resolve("info.ork")));
    const std::unique_ptr<OpenRocketDocument> saved = reload("info.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getDesigner(), "Ann");
    EXPECT_TRUE(preferences().isShowSaveRocketInfo());
}

TEST_F(DesignWindowIntegrationTest, ACancelOfTheDesignInformationGoesOnToTheFileChooser)
{
    // The user's decision R3-3, OpenRocket's: Save as does not look at how the dialog closed, and
    // its Cancel undoes nothing.
    const MainWindow&                window = firstWindow();
    QString                          designName;
    bool                             rocketSelected = false;
    const Gui::Test::NextModalDialog answer{
        DesignInformationAnswer{.button         = DesignInformationAnswer::Button::CANCEL,
                                .dontShowAgain  = false,
                                .designName     = &designName,
                                .rocketSelected = &rocketSelected,
                                .selection      = &panelOf(window).selection()}};
    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    answerSaveAs("cancelled.ork");
    window.menus().saveAsAction()->trigger();
    EXPECT_TRUE(answer.acted());
    ASSERT_EQ(prompts().prompts().size(), 2U);
    EXPECT_EQ(prompts().prompts().at(0).kind, PromptKind::DISCARD_CHANGES);
    EXPECT_EQ(prompts().prompts().at(1).kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(window.document().getRocket().getDesigner(), "Ann");
    const std::unique_ptr<OpenRocketDocument> saved = reload("cancelled.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getDesigner(), "Ann");
}

TEST_F(DesignWindowIntegrationTest, DontShowThisDialogAgainLeavesItOutOfTheNextSaveAs)
{
    const MainWindow& window = firstWindow();
    QString           designName;
    bool              rocketSelected = false;
    {
        const Gui::Test::NextModalDialog answer{
            DesignInformationAnswer{.button         = DesignInformationAnswer::Button::OK,
                                    .dontShowAgain  = true,
                                    .designName     = &designName,
                                    .rocketSelected = &rocketSelected,
                                    .selection      = &panelOf(window).selection()}};
        answerSaveAs("first.ork");
        window.menus().saveAsAction()->trigger();
        EXPECT_TRUE(answer.acted());
    }
    EXPECT_FALSE(preferences().isShowSaveRocketInfo());
    // No dialog: the file only.
    answerSaveAs("second.ork");
    window.menus().saveAsAction()->trigger();
    ASSERT_EQ(prompts().prompts().size(), 2U);
    EXPECT_EQ(prompts().prompts().at(1).kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(window.document().getFile(), std::optional(directory().resolve("second.ork")));
}

TEST_F(DesignWindowIntegrationTest, SaveAsShowsTheRocketInTheOpenDialog)
{
    // The rocket selected for the design information: the open configuration dialog follows the
    // selection (DesignPanel) at once, before the modal dialog shows, as in OpenRocket
    // (BasicFrame.showSaveRocketInfoDialog(): setSelectedComponent(rocket), whose listener shows
    // the rocket's dialog, then the modal JDialog), which then stands above it.
    const MainWindow& window = firstWindow();
    window.menus().editAction()->trigger();
    EXPECT_EQ(openDialog(), "Stage configuration: Sustainer []");
    QString                          designName;
    bool                             rocketSelected = false;
    const Gui::Test::NextModalDialog answer{
        DesignInformationAnswer{.button         = DesignInformationAnswer::Button::OK,
                                .dontShowAgain  = false,
                                .designName     = &designName,
                                .rocketSelected = &rocketSelected,
                                .selection      = &panelOf(window).selection()}};
    answerSaveAs("open.ork");
    std::vector<std::string> shown;
    {
        const ShownWindows windows;
        window.menus().saveAsAction()->trigger();
        shown = windows.titles();
    }
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(shown, (std::vector<std::string>{"Rocket configuration", "Save Design Info"}));
    QCoreApplication::processEvents();
    // Opened before the designer was typed in the design information, which modified it.
    EXPECT_EQ(openDialog(), "*Rocket configuration: Rocket []");
    EXPECT_EQ(window.document().getRocket().getDesigner(), "Ann");
}

TEST_F(DesignWindowIntegrationTest, SaveCommitsTheEditStillBeingTypedInTheDialog)
{
    // A menu item (or the macOS menu bar, which takes no focus) leaves the dialog's edit pending:
    // it is committed before the save.
    preferences().setShowSaveRocketInfo(false);
    const MainWindow& window = firstWindow();
    typeTheRocketsName(window, QStringLiteral("Mars"));
    EXPECT_EQ(window.document().getRocket().getName(), "Rocket");
    answerSaveAs("mars.ork");
    window.menus().saveAction()->trigger();
    EXPECT_EQ(window.document().getRocket().getName(), "Mars");
    const std::unique_ptr<OpenRocketDocument> saved = reload("mars.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getName(), "Mars");
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Mars (mars.ork)"));
}

TEST_F(DesignWindowIntegrationTest, SaveOfADesignWithAFileCommitsTheEditStillBeingTyped)
{
    // Save writes a design that has a file at once (BasicFrame.saveAction()): its own commit.
    preferences().setShowSaveRocketInfo(false);
    const MainWindow& window = firstWindow();
    answerSaveAs("venus.ork");
    window.menus().saveAsAction()->trigger();
    ASSERT_EQ(window.document().getFile(), std::optional(directory().resolve("venus.ork")));
    typeTheRocketsName(window, QStringLiteral("Venus"));
    EXPECT_TRUE(window.document().isSaved());
    window.menus().saveAction()->trigger();
    // The file was asked for once, by Save as.
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(window.document().getRocket().getName(), "Venus");
    const std::unique_ptr<OpenRocketDocument> saved = reload("venus.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getName(), "Venus");
    EXPECT_TRUE(window.document().isSaved());
}

TEST_F(DesignWindowIntegrationTest, SaveAsCommitsTheEditStillBeingTyped)
{
    preferences().setShowSaveRocketInfo(false);
    const MainWindow& window = firstWindow();
    typeTheRocketsName(window, QStringLiteral("Juno"));
    answerSaveAs("juno.ork");
    window.menus().saveAsAction()->trigger();
    EXPECT_EQ(window.document().getRocket().getName(), "Juno");
    const std::unique_ptr<OpenRocketDocument> saved = reload("juno.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getName(), "Juno");
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Juno (juno.ork)"));
}

// =========================================================================== between windows

TEST_F(DesignWindowIntegrationTest, AComponentDraggedIntoAnotherWindowIsCopiedWithItsDecal)
{
    // A drop from another document is a copy (ComponentTreeTransferHandler); its decal images
    // come along (DecalRegistry, decision of plan 9.4).
    const MainWindow& source = openProbeDesign();
    const MainWindow& target = openProbeDesign();
    Gui::Test::giveDecal(source.document(), ProbeDesign::find(source.document().getRocket(), "BT1"),
                         "decals/flame.png");
    ASSERT_TRUE(Gui::Test::decalListOf(target.document()).empty());

    const ComponentTreeModel&        sourceModel = panelOf(source).treeModel();
    const std::unique_ptr<QMimeData> data(sourceModel.mimeData(
        {sourceModel.indexOf(ProbeDesign::find(source.document().getRocket(), "BT1"))}));
    ASSERT_NE(data, nullptr);
    const ComponentTreeView& tree = panelOf(target).tree();
    const QModelIndex        stage =
        tree.componentModel().indexOf(target.document().getRocket().getChild(0));
    const QRect               row = tree.visualRect(stage);
    const Gui::Test::ViewDrop drop =
        Gui::Test::dropAt(*tree.viewport(), *data, row.center(), Qt::ShiftModifier);
    EXPECT_TRUE(drop.dropAccepted);
    EXPECT_EQ(drop.dropAction, Qt::CopyAction);

    EXPECT_EQ(ProbeDesign::plainTree(target.document().getRocket()),
              "Rocket[Sustainer[BT1[IT[EB], CR1, Fins], NC, BT1[IT[EB], CR1, Fins], BT2[Chute]]]");
    EXPECT_EQ(ProbeDesign::plainTree(source.document().getRocket()),
              "Rocket[Sustainer[NC, BT1[IT[EB], CR1, Fins], BT2[Chute]]]");
    EXPECT_EQ(Gui::Test::decalListOf(target.document()),
              std::vector<std::string>{"decals/flame.png"});
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(DesignWindowIntegrationTest, AComponentPastedIntoAnotherWindowBringsItsDecal)
{
    // The application's component clipboard (OpenRocketClipboard) serves every window.
    const MainWindow& source = openProbeDesign();
    const MainWindow& target = openProbeDesign();
    RocketComponent&  tube   = ProbeDesign::find(source.document().getRocket(), "BT2");
    Gui::Test::giveDecal(source.document(), tube, "decals/stripe.png");
    panelOf(source).selection().setSelectedComponent(tube);
    source.menus().copyAction()->trigger();
    EXPECT_FALSE(OpenRocketClipboard::instance().isEmpty());

    panelOf(target).selection().setSelectedComponent(
        ProbeDesign::find(target.document().getRocket(), "NC"));
    ASSERT_TRUE(target.menus().pasteAction()->isEnabled());
    target.menus().pasteAction()->trigger();
    EXPECT_EQ(ProbeDesign::plainTree(target.document().getRocket()),
              "Rocket[Sustainer[NC, BT2[Chute], BT1[IT[EB], CR1, Fins], BT2[Chute]]]");
    EXPECT_EQ(Gui::Test::decalListOf(target.document()),
              std::vector<std::string>{"decals/stripe.png"});
    EXPECT_TRUE(prompts().prompts().empty());
}

// ======================================================================== the RockSim import

/// Whether @p window's design is the RockSim design of @p file as the one open() of the
/// application leaves an import (OpenFileWorker.java:76-77, RockSimLoader.java:63-64): with that
/// file, saved, of the type ROCKSIM, without an undo history.
void expectTheImportOf(const MainWindow& window, const std::filesystem::path& file)
{
    const OpenRocketDocument& document = window.document();
    EXPECT_EQ(document.getFile(), std::optional(file));
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(document.isUndoAvailable());
    EXPECT_EQ(document.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM);
    EXPECT_EQ(document.getRocket().getName(), "Airplane Look-A-Like Design");
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Airplane Look-A-Like Design (") +
                                        QtStrings::fromPath(file.filename()) + QStringLiteral(")"));
}

TEST_F(DesignWindowIntegrationTest, ARockSimDesignOfTheCommandLineIsImportedAndLeadsTheRecentFiles)
{
    // SwingStartup.handleCommandLine(): BasicFrame.open(file, null) for each file, the one open()
    // of File > Open and Import > RockSim, which puts the file on top of the recent files
    // (BasicFrame.java:1586-1593); no New design opens when a file did.
    preferences().setShowSaveRocketInfo(false);
    answerSaveAs("earlier.ork");
    firstWindow().menus().saveAsAction()->trigger();
    const QString earlier = QtStrings::fromPath(directory().resolve("earlier.ork"));
    ASSERT_EQ(session().recentFiles().files(), QStringList{earlier});
    const std::filesystem::path rkt = copyRockSimDesign("TubeFins1.rkt");

    restart({rkt});
    ASSERT_EQ(session().windows().windowCount(), 1U);
    const MainWindow& window = firstWindow();
    expectTheImportOf(window, rkt);
    EXPECT_FALSE(session().windows().isReplaceable(window));
    const QStringList recent{QtStrings::fromPath(rkt), earlier};
    EXPECT_EQ(session().recentFiles().files(), recent);
    EXPECT_EQ(Gui::Test::menuTexts(*window.menus().openRecentMenu()), recent);
    // The file question of the Save as, and nothing of the import.
    EXPECT_EQ(prompts().prompts().size(), 1U);
}

TEST_F(DesignWindowIntegrationTest, OpenRecentImportsTheRockSimDesignAgainInTheNextSession)
{
    // MRUDesignFileAction: BasicFrame.open(new File(file), parent), the same open(): the item of
    // a RockSim design imports it again, in place of the New design the session started with.
    const std::filesystem::path rkt = copyRockSimDesign("TubeFins1.rkt");
    restart({rkt});
    const QString recent = QtStrings::fromPath(rkt);
    ASSERT_EQ(session().recentFiles().files(), QStringList{recent});

    restart();
    ASSERT_EQ(session().windows().windowCount(), 1U);
    ASSERT_TRUE(session().windows().isReplaceable(firstWindow()));
    EXPECT_EQ(session().recentFiles().files(), QStringList{recent});
    QAction* const item = Gui::Test::menuItem(*firstWindow().menus().openRecentMenu(), recent);
    ASSERT_NE(item, nullptr);
    item->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    ASSERT_EQ(session().windows().windowCount(), 1U);
    expectTheImportOf(firstWindow(), rkt);
    EXPECT_EQ(session().recentFiles().files(), QStringList{recent});
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(DesignWindowIntegrationTest, TheStartReopensALastDesignThatIsARockSimDesign)
{
    // BasicFrame.reopen() with "Open last design file on startup": open(lastFile, null), the
    // same open() again; the last design is the import of the session before.
    const std::filesystem::path rkt = copyRockSimDesign("TubeFins1.rkt");
    preferences().setAutoOpenLastDesignOnStartup(true);
    ASSERT_TRUE(session().openFiles({rkt}, &firstWindow()));

    restart();
    ASSERT_EQ(session().windows().windowCount(), 1U);
    expectTheImportOf(firstWindow(), rkt);
    EXPECT_EQ(session().recentFiles().files(), QStringList{QtStrings::fromPath(rkt)});
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(DesignWindowIntegrationTest, SaveOfAnImportedRockSimDesignPutsItsOrkOnTopOfTheRecentFiles)
{
    // BasicFrame.saveAction() of a RockSim design is saveAsAction() (BasicFrame.java:1703-1706):
    // the application's own "Save Design Info" dialog with the import's name, the file, and
    // after the save MRUDesignFile.addFile() of the .ork (2179-2180); the design is an OpenRocket
    // design then, which the next Save writes without a question.
    const std::filesystem::path rkt = copyRockSimDesign("TubeFins1.rkt");
    restart({rkt});
    const MainWindow& window = firstWindow();
    expectTheImportOf(window, rkt);
    ASSERT_TRUE(preferences().isShowSaveRocketInfo());

    QString designName;
    bool    rocketSelected = false;
    {
        const Gui::Test::NextModalDialog answer{
            DesignInformationAnswer{.button         = DesignInformationAnswer::Button::OK,
                                    .dontShowAgain  = false,
                                    .designName     = &designName,
                                    .rocketSelected = &rocketSelected,
                                    .selection      = &panelOf(window).selection()}};
        answerSaveAs("imported.ork");
        window.menus().saveAction()->trigger();
        EXPECT_TRUE(answer.acted());
    }
    EXPECT_EQ(designName, QStringLiteral("Airplane Look-A-Like Design"));
    EXPECT_TRUE(rocketSelected);
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, PromptKind::SAVE_FILE);

    const std::filesystem::path ork = directory().resolve("imported.ork");
    EXPECT_EQ(window.document().getFile(), std::optional(ork));
    EXPECT_EQ(window.document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_EQ(window.windowTitle(),
              QStringLiteral("[*]Airplane Look-A-Like Design (imported.ork)"));
    const QStringList recent{QtStrings::fromPath(ork), QtStrings::fromPath(rkt)};
    EXPECT_EQ(session().recentFiles().files(), recent);
    EXPECT_EQ(Gui::Test::menuTexts(*window.menus().openRecentMenu()), recent);
    const std::unique_ptr<OpenRocketDocument> saved = reload("imported.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getName(), "Airplane Look-A-Like Design");
    EXPECT_EQ(saved->getRocket().getDesigner(), "Ann");

    // The next Save: no dialog, no question, and the recent files as they were.
    window.document().getRocket().setName("Renamed");
    window.menus().saveAction()->trigger();
    EXPECT_EQ(prompts().prompts().size(), 1U);
    EXPECT_TRUE(window.document().isSaved());
    const std::unique_ptr<OpenRocketDocument> again = reload("imported.ork");
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->getRocket().getName(), "Renamed");
    EXPECT_EQ(session().recentFiles().files(), recent);
}

}  // namespace

}  // namespace QtRocket::Gui
