// The windows' requests for the configuration dialog answered, as the application has them
// (ConfigDialogRequests over a WindowManager): in real windows, the dialog of what a double-click
// in the tree or the figure, Edit or an add button asks for; the dialog following the selection
// with the remembered tab; closed before a change of the design and when its window closes; its
// edits still being typed committed before an undo or a redo; the dialog of another window; its
// header menu (ConfigDialogRequestsGolden: against the design-tab pins, goldens/DesignTabPins.h);
// and nothing answered without it.

#include "QtRocket/gui/main/ConfigDialogRequests.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QIcon>
#include <QList>
#include <QMenu>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QString>
#include <QTest>
#include <Qt>
#include <QtCore/qtestsupport_core.h>
#include <QtTypes>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/ConfigDialogHeaderActions.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/ComponentAddButtons.h"
#include "QtRocket/gui/main/ComponentButton.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/SvgExportRequests.h"
#include "QtRocket/gui/main/UndoRedoActions.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/KebabMenu.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/rocket/preset/ComponentPresetDatabase.h"
#include "QtRocket/rocket/preset/ComponentPresetType.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "figure/FigureMouse.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"
#include "rocket/preset/TestPresetDatabase.h"
#include "tree/ProbeDesign.h"
#include "tree/TreeViewMouse.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using LastWindowBehaviour = WindowManager::LastWindowBehaviour;
using Gui::Test::ProbeDesign;

/// The open dialog as "<title>: <main> [<others>] <tab>", or "none" when no dialog is visible.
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
    return text + "] " + QtStrings::toUtf8(dialog->selectedTabName());
}

/// The windows of a window manager whose requests for the configuration dialog are answered
/// (ConfigDialogRequests), over services with OpenRocket's built-in materials and a clipboard of
/// the test's own; what the closed dialogs leave for the next one forgotten (ConfigDialogTest).
class ConfigDialogRequestsTest : public Gui::Test::ConfigDialogTest
{
protected:
    void SetUp() override
    {
        ConfigDialogTest::SetUp();
        m_manager  = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                     LastWindowBehaviour::EXIT);
        m_requests = std::make_unique<ConfigDialogRequests>(*m_manager);
    }

    void TearDown() override
    {
        // The dialog goes with its window.
        m_requests = nullptr;
        m_manager  = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        ConfigDialogTest::TearDown();
    }

    /// Opens a window on the probes' design with one stage (ProbeDesign).
    MainWindow& open()
    {
        return m_manager->addDocument(ProbeDesign::makeDocument(ProbeDesign::Booster::NONE));
    }

    [[nodiscard]] WindowManager& manager() const noexcept { return *m_manager; }
    void                         destroyRequests() noexcept { m_requests = nullptr; }
    void makeRequests() { m_requests = std::make_unique<ConfigDialogRequests>(*m_manager); }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] InMemoryPreferences& preferences() noexcept { return m_services.preferences(); }

    [[nodiscard]] static DesignPanel& panelOf(const MainWindow& window)
    {
        DesignPanel* const panel = window.componentDesignPanel();
        QTROCKET_ASSERT(panel != nullptr);
        return *panel;
    }

    [[nodiscard]] static RocketComponent& find(const MainWindow& window, std::string_view name)
    {
        return ProbeDesign::find(window.document().getRocket(), name);
    }

    /// Selects the components @p names of @p window, in this order.
    static void select(const MainWindow& window, std::initializer_list<std::string_view> names)
    {
        std::vector<RocketComponent*> components;
        for (const std::string_view name : names)
        {
            components.push_back(&find(window, name));
        }
        panelOf(window).selection().setSelectedComponents(components);
    }

    /// A double-click on the row of @p name in @p window's tree, with @p modifiers.
    static void doubleClickRow(const MainWindow& window, std::string_view name,
                               Qt::KeyboardModifiers modifiers = {})
    {
        const ComponentTreeView& tree = panelOf(window).tree();
        const QPoint             center =
            tree.visualRect(tree.componentModel().indexOf(find(window, name))).center();
        Gui::Test::doubleClickAt(*tree.viewport(), center, modifiers);
    }

    /// The open dialog made the active window, for typing into it; whether it is.
    [[nodiscard]] static bool activateDialog()
    {
        ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
        if (dialog == nullptr)
        {
            return false;
        }
        dialog->activateWindow();
        return QTest::qWaitFor([dialog] { return QApplication::activeWindow() == dialog; });
    }

    /// Types @p text into the spin box named @p name of the open dialog, an edit still pending.
    static void typeIntoDialog(const QString& name, const QString& text)
    {
        const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
        ASSERT_NE(dialog, nullptr);
        auto* const spinBox = dialog->findChild<UnitSpinBox*>(name);
        ASSERT_NE(spinBox, nullptr) << QtStrings::toUtf8(name);
        Gui::Test::typeInto(*spinBox, text);
    }

private:
    Gui::Test::ConfigDialogServices       m_services;
    OpenRocketClipboard                   m_clipboard;
    std::unique_ptr<WindowManager>        m_manager;
    std::unique_ptr<ConfigDialogRequests> m_requests;
};

/// The comparisons with OpenRocket's walk of its dialogs (the design-tab pins).
using ConfigDialogRequestsGolden = ConfigDialogRequestsTest;

/// The undo description the document's next change would get (the dialog's undo position).
[[nodiscard]] std::optional<std::string> nextUndo(const MainWindow& window)
{
    return window.document().getUndoDetail().nextDescription;
}

// =========================================================================== the requests

TEST_F(ConfigDialogRequestsTest, ADoubleClickInTheTreeOpensTheDialogOfItsComponent)
{
    // DesignPanel: ComponentConfigDialog.showDialog(parent, document, component).
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &window);
    EXPECT_FALSE(dialog->isModal());
    EXPECT_FALSE(dialog->isNewComponent());
    EXPECT_EQ(nextUndo(window), std::optional<std::string>("Modify Body Tube"));
}

TEST_F(ConfigDialogRequestsTest, AShiftOrCtrlDoubleClickOpensTheDialogOfTheSelection)
{
    // The double-clicked component with the other selected ones (multi-component edit).
    const MainWindow& window = open();
    select(window, {"BT2"});
    doubleClickRow(window, "BT1", Qt::ControlModifier);
    EXPECT_EQ(openDialog(), "(Multi-component) Body Tube configuration: BT1 [BT2] General");
    EXPECT_EQ(nextUndo(window), std::optional<std::string>("Modify components"));

    ComponentConfigDialog::disposeDialog();
    select(window, {"NC"});
    doubleClickRow(window, "BT1", Qt::ShiftModifier);
    // A selection of several classes opens on Java's literal tab 1: the Appearance tab.
    EXPECT_EQ(openDialog(), "Multi-component configuration: BT1 [NC] Appearance");
}

TEST_F(ConfigDialogRequestsTest, EditOpensTheDialogOfTheFirstSelectedWithTheOthers)
{
    const MainWindow& window = open();
    select(window, {"BT2", "BT1"});
    window.menus().editAction()->trigger();
    EXPECT_EQ(openDialog(), "(Multi-component) Body Tube configuration: BT2 [BT1] General");
}

TEST_F(ConfigDialogRequestsTest, TheFiguresDoubleClickOpensTheDialog)
{
    // RocketPanel.handleDoubleComponentClick(): a first click selects, a double-click on the
    // selected component opens its dialog.
    const MainWindow& window = open();
    // The window's layouts and its figure settle.
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::processEvents();
    }
    const RocketPanel* const panel = window.componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    RocketFigure&               figure = panel->figure();
    const std::optional<QPoint> pixel  = Gui::Test::figurePixelOf(figure, find(window, "BT2"));
    ASSERT_TRUE(pixel.has_value());
    const QPoint at = pixel.value_or(QPoint());
    Gui::Test::clickAt(figure, at);
    EXPECT_EQ(openDialog(), "none");
    Gui::Test::secondClickAt(figure, at);
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT2 [] General");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &window);
}

TEST_F(ConfigDialogRequestsTest, AnAddButtonOpensTheNewComponentsDialogOnItsFirstTab)
{
    // ComponentButton: showDialog(parentFrame, document, component, false, true): a new component,
    // the tab of the previous dialog not remembered, no undo position of its own.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    const ComponentConfigDialog* const bodyDialog = ComponentConfigDialog::dialog();
    ASSERT_NE(bodyDialog, nullptr);
    bodyDialog->configurator().setSelectedTab(QStringLiteral("Motor"));
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] Motor");

    ComponentButton* const mass =
        panelOf(window).addButtons().button(ComponentKind::MASS_COMPONENT);
    ASSERT_NE(mass, nullptr);
    mass->click();
    QCoreApplication::processEvents();
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_NE(dialog, bodyDialog);
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_TRUE(dialog->isNewComponent());
    EXPECT_EQ(dialog->configurator().selectedTabIndex(), 0);
    const RocketComponent* const added = panelOf(window).selection().selectedComponent();
    ASSERT_NE(added, nullptr);
    EXPECT_EQ(added->kind(), ComponentKind::MASS_COMPONENT);
    EXPECT_EQ(&dialog->configurator().selection()->getMain(), added);
    EXPECT_EQ(window.document().getUndoDescription(),
              std::optional<std::string>("Add Mass Component"));
}

TEST_F(ConfigDialogRequestsTest, AnAddButtonOfAKindWithPresetsOpensThePartsLibrary)
{
    // With the application's default (AutoOpenPartsLibrary, which the test services turn off):
    // ComponentButton's showDialog(..., true) for a body tube, then the dialog's parts library
    // (ComponentConfigDialog.showDialog(), selectPreset()'s invokeLater), for the new tube.
    preferences().putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, true);
    // "Add to the end": no question where to put the tube.
    preferences().putInt(PreferenceKeys::kBodyComponentInsertPositionKey, 2);
    const MainWindow& window = open();
    // The dialog of BT1 open (the selection changes while a dialog is visible).
    doubleClickRow(window, "BT1");
    ASSERT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    ComponentButton* const tube = panelOf(window).addButtons().button(ComponentKind::BODY_TUBE);
    ASSERT_NE(tube, nullptr);
    ASSERT_TRUE(tube->isEnabled());
    prompts().answerPreset({.outcome = UserPrompts::PresetOutcome::CLOSED, .preset = nullptr});
    tube->click();
    EXPECT_TRUE(QTest::qWaitFor([this] { return !prompts().presetRequests().empty(); }));
    ASSERT_EQ(prompts().presetRequests().size(), 1U);
    EXPECT_EQ(prompts().presetRequests().front().componentKind, ComponentKind::BODY_TUBE);
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_TRUE(dialog->isNewComponent());
    const RocketComponent* const added = panelOf(window).selection().selectedComponent();
    ASSERT_NE(added, nullptr);
    EXPECT_EQ(&dialog->configurator().selection()->getMain(), added);
    EXPECT_EQ(added->kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ(added->getPresetComponent(), nullptr);
    EXPECT_EQ(window.document().getUndoDescription(), std::optional<std::string>("Add Body Tube"));
}

TEST_F(ConfigDialogRequestsTest, CancelAfterThePartsLibrarysPresetRemovesTheNewComponent)
{
    // The add button, the parts library opened for the new tube with a preset chosen, then
    // Cancel, which removes the tube (bug 15 of the plan's section 10.3, fixed: OpenRocket's one
    // undo leaves it), in a window whose tree, figure and undo actions follow every step.
    preferences().putBoolean(GuiPreferenceKeys::kAutoOpenPartsLibrary, true);
    preferences().putInt(PreferenceKeys::kBodyComponentInsertPositionKey, 2);
    const ComponentPresetDatabase database = QtRocket::Test::smallPresetDatabase();
    const std::vector<std::shared_ptr<const ComponentPreset>> tubes =
        database.listForType(ComponentPresetType::BODY_TUBE);
    ASSERT_GT(tubes.size(), 7U);
    const MainWindow&                window = open();
    const std::optional<std::string> before = window.document().getUndoDescription();
    ComponentButton* const tube = panelOf(window).addButtons().button(ComponentKind::BODY_TUBE);
    ASSERT_NE(tube, nullptr);
    prompts().answerPreset({.outcome = UserPrompts::PresetOutcome::CHOSEN, .preset = tubes.at(7)});
    tube->click();
    EXPECT_TRUE(QTest::qWaitFor([this] { return !prompts().presetRequests().empty(); }));
    // The focus move a chosen preset queues.
    QCoreApplication::processEvents();
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    const RocketComponent& added = dialog->configurator().selection()->getMain();
    const Uuid             id    = added.getId();
    ASSERT_NE(added.getPresetComponent(), nullptr);
    EXPECT_EQ(added.getPresetComponent()->getPartNo(), "85865");
    EXPECT_EQ(panelOf(window).selection().selectedComponent(), &added);
    EXPECT_EQ(window.document().getUndoDescription(),
              std::optional<std::string>("Use Preset Body Tube"));

    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog->cancel();
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    EXPECT_EQ(window.document().getRocket().findComponent(id), nullptr);
    EXPECT_EQ(window.document().getUndoDescription(), before);
    EXPECT_EQ(window.document().getRedoDescription(), std::optional<std::string>("Add Body Tube"));
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "none");
}

// =========================================================================== the selection

TEST_F(ConfigDialogRequestsTest, TheDialogFollowsTheSelectionWithTheRememberedTab)
{
    // DesignPanel's selection listener: disposeDialog(), then showDialog() for the first selected
    // component with the others, remembering the tab; one turn of the event loop later.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    ComponentConfigDialog* const firstDialog = ComponentConfigDialog::dialog();
    ASSERT_NE(firstDialog, nullptr);
    firstDialog->configurator().setSelectedTab(QStringLiteral("Motor"));
    const QPointer<ComponentConfigDialog> first(firstDialog);

    select(window, {"BT2"});
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] Motor");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT2 [] Motor");
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(first.isNull());

    select(window, {"BT1", "BT2"});
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "(Multi-component) Body Tube configuration: BT1 [BT2] Motor");

    // A nose cone has no Motor tab: its first.
    select(window, {"NC"});
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Nose Cone configuration: NC [] General");
    EXPECT_EQ(nextUndo(window), std::optional<std::string>("Modify Nose Cone"));

    // Nothing selected: the dialog stays.
    panelOf(window).selection().clearComponentSelection();
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Nose Cone configuration: NC [] General");
}

TEST_F(ConfigDialogRequestsTest, WhileTheDialogIsVisibleADoubleClickSelectsOnly)
{
    // DesignPanel: no edit while ComponentConfigDialog.isDialogVisible(); the selection's change
    // opens the dialog again for the row.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(ComponentConfigDialog::isDialogVisible());
    doubleClickRow(window, "NC");
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Nose Cone configuration: NC [] General");
}

TEST_F(ConfigDialogRequestsTest, TheDialogFollowsTheSelectionOfAnotherWindow)
{
    // The dialog is the application's: another window's selection opens it there.
    const MainWindow& first  = open();
    const MainWindow& second = open();
    doubleClickRow(first, "BT1");
    const ComponentConfigDialog* dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &first);

    select(second, {"BT2"});
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT2 [] General");
    dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(dialog->parentWidget(), &second);
    EXPECT_EQ(&dialog->configurator().selection()->getMain(), &find(second, "BT2"));
}

// =========================================================================== changes and undo

TEST_F(ConfigDialogRequestsTest, AChangeOfTheDesignClosesTheDialogKeepingItsEdit)
{
    // RocketActions: ComponentConfigDialog.disposeDialog() before the duplicate; the edit still
    // being typed is committed first.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    EXPECT_NE(find(window, "BT1").getLength(), 0.05);
    window.menus().duplicateAction()->trigger();
    EXPECT_EQ(openDialog(), "none");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "none");
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
    const RocketComponent* const copy = panelOf(window).selection().selectedComponent();
    ASSERT_NE(copy, nullptr);
    EXPECT_NE(copy, &find(window, "BT1"));
    EXPECT_DOUBLE_EQ(copy->getLength(), 0.05);
}

TEST_F(ConfigDialogRequestsTest, AnUndoCommitsTheEditBeingTypedThenClosesTheDialog)
{
    // The undo replaces every component (Rocket::loadFrom()): the dialog closes in its event and
    // touches none of them afterwards (AddressSanitizer). The edit typed in it was committed
    // first, so the undo takes it back with the dialog's step, and a redo brings it again.
    const MainWindow& window = open();
    const double      length = find(window, "BT1").getLength();
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    const QPointer<ComponentConfigDialog> dialog(ComponentConfigDialog::dialog());
    window.undoRedoActions().undoAction()->trigger();
    EXPECT_EQ(openDialog(), "none");
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(dialog.isNull());
    EXPECT_EQ(find(window, "BT1").getLength(), length);
    EXPECT_EQ(window.document().getRedoDescription(),
              std::optional<std::string>("Modify Body Tube"));

    window.undoRedoActions().redoAction()->trigger();
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
}

TEST_F(ConfigDialogRequestsTest, ARedoWhoseHistoryTheTypedEditRemovesDoesNothing)
{
    // A change removes the redo history: the edit committed before the redo stays, and the redo
    // is not there any more (no undo error).
    const MainWindow& window = open();
    window.document().addUndoPosition("Rename");
    window.document().getRocket().setName("Mars");
    window.undoRedoActions().undoAction()->trigger();
    ASSERT_TRUE(window.document().isRedoAvailable());
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(window.document().isRedoAvailable());
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    window.undoRedoActions().redoAction()->trigger();
    QCoreApplication::processEvents();
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
    EXPECT_EQ(window.document().getRocket().getName(), "Rocket");
    EXPECT_FALSE(window.document().isRedoAvailable());
    EXPECT_FALSE(window.undoRedoActions().redoAction()->isEnabled());
    EXPECT_EQ(openDialog(), "*Body Tube configuration: BT1 [] General");
}

TEST_F(ConfigDialogRequestsTest, ClosingTheWindowClosesTheDialogFirst)
{
    // BasicFrame.closeAction(): ComponentConfigDialog.disposeDialog() before the question whether
    // to save; the edit still being typed is committed.
    MainWindow& window = open();
    window.document().setSaved(false);
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::CANCEL);
    EXPECT_FALSE(manager().close(window));
    EXPECT_EQ(openDialog(), "none");
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
}

TEST_F(ConfigDialogRequestsTest, AnEditBeingTypedInASavedDesignIsAskedAboutOnClosing)
{
    // The dialog is closed, committing the edit, before the window looks whether its design is
    // saved: the edit makes it unsaved, so the question comes (OpenRocket closes a saved design
    // and loses the edit; the edit is committed as before a save or an undo).
    MainWindow& window = open();
    window.document().setSaved(true);
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    ASSERT_TRUE(window.document().isSaved());
    prompts().answerSaveChanges(UserPrompts::SaveChangesAnswer::CANCEL);
    EXPECT_FALSE(manager().close(window));
    ASSERT_EQ(prompts().prompts().size(), 1U);
    EXPECT_EQ(prompts().prompts().front().kind, Gui::Test::ScriptedUserPrompts::Kind::SAVE_CHANGES);
    EXPECT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(openDialog(), "none");
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
    EXPECT_FALSE(window.document().isSaved());
}

TEST_F(ConfigDialogRequestsTest, ASavedDesignWithoutAnEditClosesWithoutAQuestion)
{
    MainWindow& window = open();
    window.document().setSaved(true);
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(ComponentConfigDialog::isDialogVisible());
    ASSERT_TRUE(window.document().isSaved());
    EXPECT_TRUE(manager().close(window));
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_EQ(openDialog(), "none");
}

// =========================================================================== the header menu

/// The header actions installed for @p window as "<object name>" each, "---" for a separator,
/// with "!" before one that is neither the window's Scale nor the Export as SVG of its
/// RocketActions (the File menu's Export as > SVG would be one).
[[nodiscard]] std::vector<std::string> headerActionNames(const MainWindow& window)
{
    const DesignPanel* const panel = window.componentDesignPanel();
    const QAction* const     scale = window.menus().scaleAction();
    const QAction* const     exportSvg =
        panel != nullptr ? panel->rocketActions().exportSvgAction() : nullptr;
    std::vector<std::string> names;
    for (const QAction* const action : ConfigDialogHeaderActions::of(window))
    {
        const bool known = action->isSeparator() || action == scale || action == exportSvg;
        names.push_back(std::string(known ? "" : "!") +
                        (action->isSeparator() ? "---" : QtStrings::toUtf8(action->objectName())));
    }
    return names;
}

TEST_F(ConfigDialogRequestsTest, TheDialogsHeaderMenuHoldsTheWindowsScaleAndExportAsSvg)
{
    // RocketComponentConfig.createHeaderActionMenu() (RocketComponentConfig.java:251-256): the
    // owner BasicFrame's RocketActions' Scale, a separator and its Export as SVG (the popup's
    // action, never the File menu's Export as > SVG); Java's Export as OBJ is not in QtRocket.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    const KebabMenu* const menu = dialog->configurator().headerMenu();
    ASSERT_NE(menu, nullptr);
    const QAction* const  scale     = window.menus().scaleAction();
    const QAction* const  exportSvg = panelOf(window).rocketActions().exportSvgAction();
    const QList<QAction*> shown     = menu->popupMenu().actions();
    ASSERT_EQ(shown.size(), 3);
    EXPECT_EQ(shown.at(0), scale);
    EXPECT_TRUE(shown.at(1)->isSeparator());
    EXPECT_EQ(shown.at(1)->parent(), &window);
    EXPECT_EQ(shown.at(2), exportSvg);
    EXPECT_NE(exportSvg, window.menus().exportSvgAction());
    EXPECT_EQ(shown, ConfigDialogHeaderActions::of(window));
    EXPECT_EQ(scale->text(), QStringLiteral("Scale"));
    EXPECT_EQ(scale->toolTip(), QStringLiteral("Scale parts of the rocket design"));
    EXPECT_FALSE(scale->icon().isNull());
    EXPECT_TRUE(scale->isEnabled());
    EXPECT_EQ(exportSvg->text(), QStringLiteral("Export as SVG (.svg)"));
    EXPECT_EQ(exportSvg->toolTip(),
              QStringLiteral("Export the selected components as an SVG file."));
    EXPECT_FALSE(exportSvg->icon().isNull());
    // Each window hands its own in, those opened later too.
    const MainWindow&              second = open();
    const std::vector<std::string> names{"scaleAction", "---", "exportSvgSelectionAction"};
    EXPECT_EQ(headerActionNames(second), names);
    EXPECT_EQ(headerActionNames(window), names);
    EXPECT_NE(ConfigDialogHeaderActions::of(second), ConfigDialogHeaderActions::of(window));
}

/// The item at @p index of the header menu of the open configuration dialog, or null when no
/// dialog is open or its menu has no such item.
[[nodiscard]] QAction* headerMenuItem(qsizetype index)
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    const KebabMenu* const menu = dialog != nullptr ? dialog->configurator().headerMenu() : nullptr;
    if (menu == nullptr || menu->popupMenu().actions().size() <= index)
    {
        return nullptr;
    }
    return menu->popupMenu().actions().at(index);
}

TEST_F(ConfigDialogRequestsTest, TheHeaderMenusExportAsSvgFollowsTheWindowsSelection)
{
    // The action is the window's, enabled by RocketActions' rule for the selection (OpenRocket
    // bug 191's): the dialog's own component after a double-click. A parachute draws no part:
    // its dialog shows the item disabled; a body tube's, and an engine block's (bug 191), enabled.
    const MainWindow&    window    = open();
    const QAction* const exportSvg = panelOf(window).rocketActions().exportSvgAction();
    doubleClickRow(window, "Chute");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Parachute configuration: Chute [] General");
    EXPECT_EQ(headerMenuItem(2), exportSvg);
    EXPECT_FALSE(exportSvg->isEnabled());
    // Scale is there for every component.
    EXPECT_EQ(headerMenuItem(0), window.menus().scaleAction());
    EXPECT_TRUE(window.menus().scaleAction()->isEnabled());

    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    doubleClickRow(window, "BT1");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    EXPECT_EQ(headerMenuItem(2), exportSvg);
    EXPECT_TRUE(exportSvg->isEnabled());

    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    doubleClickRow(window, "EB");
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Engine Block configuration: EB [] General");
    EXPECT_EQ(headerMenuItem(2), exportSvg);
    EXPECT_TRUE(exportSvg->isEnabled());
}

/// A line of a header menu: @p indent, @p kind, then " <text>" and " (<tooltip>)" unless empty,
/// and " [icon]" when the entry has an icon.
[[nodiscard]] std::string headerMenuLine(std::string_view indent, std::string_view kind,
                                         const std::string& text, const std::string& tooltip,
                                         bool icon)
{
    std::string line = std::string(indent) + std::string(kind);
    if (!text.empty())
    {
        line += " " + text;
    }
    if (!tooltip.empty())
    {
        line += " (" + tooltip + ")";
    }
    return line + (icon ? " [icon]" : "");
}

/// The entries of OpenRocket's header menu that QtRocket leaves out (O-M5-18): Export as OBJ
/// alone (QtRocket exports no OBJ), by the end of its id.
constexpr std::array<std::string_view, 1> kLeftOutHeaderEntries{
    "/item:RocketActions.ExportOBJAct.ExportOBJ"};

/// The header menu of the design-tab pins' configuration dialog @p surface ("new/config/BodyTube":
/// OpenRocket's dialog of a design window): the kebab ("KEBAB [icon]") and each of its items
/// ("  ITEM <text> (<tooltip>) [icon]"), without the left-out entries, of which it counts the
/// ones it left out into @p leftOut; no lines when the dialog has no header menu (the Rocket's).
[[nodiscard]] std::vector<std::string> pinnedHeaderMenuLines(std::string_view surface,
                                                             std::size_t&     leftOut)
{
    const Result<QtRocket::Test::DesignTabPins>& pins = QtRocket::Test::designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return {};
    }
    const QtRocket::Test::DesignTabSurfacePin* const pinned = pins->find(surface);
    if (pinned == nullptr)
    {
        ADD_FAILURE() << "no surface " << surface;
        return {};
    }
    const std::string        kebab = std::string(surface) + "/kebab:";
    std::vector<std::string> lines;
    for (const QtRocket::Test::SwingEntryPin& entry : pinned->entries)
    {
        if (entry.id == kebab)
        {
            lines.push_back(headerMenuLine("", "KEBAB", "", "", entry.icon));
        }
        else if (entry.id.starts_with(kebab + "/"))
        {
            const std::string_view item = std::string_view(entry.id).substr(kebab.size());
            if (std::ranges::find(kLeftOutHeaderEntries, item) != kLeftOutHeaderEntries.end())
            {
                ++leftOut;
                continue;
            }
            lines.push_back(headerMenuLine("  ", QtRocket::Test::swingEntryKindName(entry.kind),
                                           entry.text.value_or(""), entry.tip.value_or(""),
                                           entry.icon));
        }
    }
    return lines;
}

/// The header menu of the open configuration dialog in the form of pinnedHeaderMenuLines() (an
/// item's text as it is: OpenRocket's Scale has no mnemonic, nor has QtRocket's): none when it has
/// no visible one; "none open" when no dialog is open.
[[nodiscard]] std::vector<std::string> headerMenuLines()
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr)
    {
        return {"none open"};
    }
    const KebabMenu* const menu = dialog->configurator().headerMenu();
    if (menu == nullptr || !menu->isVisibleTo(dialog))
    {
        return {};
    }
    std::vector<std::string> lines{headerMenuLine("", "KEBAB", "", "", !menu->icon().isNull())};
    for (const QAction* const action : menu->popupMenu().actions())
    {
        lines.push_back(action->isSeparator()
                            ? headerMenuLine("  ", "SEPARATOR", "", "", false)
                            : headerMenuLine("  ", "ITEM", QtStrings::toUtf8(action->text()),
                                             QtStrings::toUtf8(action->toolTip()),
                                             !action->icon().isNull()));
    }
    return lines;
}

/// Appends @p lines to @p all, each as "<surface>: <line>", or "<surface>: none" when there is
/// none.
void appendSurfaceLines(std::vector<std::string>& all, std::string_view surface,
                        const std::vector<std::string>& lines)
{
    if (lines.empty())
    {
        all.push_back(std::string(surface) + ": none");
    }
    for (const std::string& line : lines)
    {
        all.push_back(std::string(surface) + ": " + line);
    }
}

/// The components of the probes' design and the design-tab pins' dialogs of their classes.
constexpr std::array<std::pair<std::string_view, std::string_view>, 9> kHeaderMenuDialogs{{
    {"Rocket", "new/config/Rocket"},
    {"Sustainer", "new/config/AxialStage"},
    {"NC", "new/config/NoseCone"},
    {"BT1", "new/config/BodyTube"},
    {"IT", "new/config/InnerTube"},
    {"EB", "new/config/EngineBlock"},
    {"CR1", "new/config/CenteringRing"},
    {"Fins", "new/config/TrapezoidFinSet"},
    {"Chute", "new/config/Parachute"},
}};

TEST_F(ConfigDialogRequestsGolden, TheHeaderMenuIsOpenRocketsButForExportAsObj)
{
    // RocketComponentConfig.createHeaderActionMenu() as the design-tab pins walked it in the
    // dialog of each kind: the kebab with Scale (the Rocket's dialog has none), the separator
    // and Export as SVG; Export as OBJ between them is not in QtRocket (O-M5-18). The lines
    // carry no enabled state (the pins' walk kept the stage selected: the checklist's rows).
    const MainWindow&        window  = open();
    std::size_t              leftOut = 0;
    std::vector<std::string> shown;
    std::vector<std::string> pinned;
    for (const auto& [name, surface] : kHeaderMenuDialogs)
    {
        ComponentConfigDialog::disposeDialog();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        doubleClickRow(window, name);
        QCoreApplication::processEvents();
        appendSurfaceLines(shown, surface, headerMenuLines());
        appendSurfaceLines(pinned, surface, pinnedHeaderMenuLines(surface, leftOut));
    }
    EXPECT_EQ(shown, pinned);
    // The one entry left out of each of the eight dialogs that have the menu.
    EXPECT_EQ(leftOut, kHeaderMenuDialogs.size() - 1);
}

/// The scale of the selected components alone by @p multiplier, their masses and not their
/// offsets.
[[nodiscard]] UserPrompts::ScaleChoice componentScale(double multiplier)
{
    return {.scope        = UserPrompts::ScaleScope::SELECTION,
            .multiplier   = multiplier,
            .scaleMass    = true,
            .scaleOffsets = false};
}

/// Chooses @p item in the header menu of the open dialog as a user does: the menu shown, the
/// item clicked (which closes the menu); whether it was there to choose.
[[nodiscard]] bool chooseInTheHeaderMenu(QAction* item)
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    KebabMenu* const menu = dialog != nullptr ? dialog->configurator().headerMenu() : nullptr;
    if (menu == nullptr)
    {
        return false;
    }
    QMenu&                                  popup = menu->popupMenu();
    const Gui::Test::OffscreenPopupWarnings warnings;
    menu->showPopup();
    if (!popup.isVisible() || !popup.actions().contains(item))
    {
        popup.hide();
        return false;
    }
    QTest::mouseClick(&popup, Qt::LeftButton, Qt::NoModifier, popup.actionGeometry(item).center());
    return !popup.isVisible();
}

/// Chooses Scale in the header menu of the open dialog of @p window (chooseInTheHeaderMenu()).
[[nodiscard]] bool chooseScaleInTheHeaderMenu(const MainWindow& window)
{
    return chooseInTheHeaderMenu(window.menus().scaleAction());
}

TEST_F(ConfigDialogRequestsTest, ExportAsSvgChosenInTheHeaderMenuAsksForTheExportOfTheSelection)
{
    // RocketActions' ExportSVGAction from the dialog: BasicFrame.exportSVGAction() of the
    // window's selection, the dialog's component; answered by the application's
    // SvgExportRequests one turn of the event loop later, over the window. The dialog stays
    // open, and nothing of the design changes.
    const MainWindow&       window = open();
    const SvgExportRequests exports(manager());
    doubleClickRow(window, "BT1");
    ASSERT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    prompts().answerSvgExportOptions(std::nullopt);
    ASSERT_TRUE(chooseInTheHeaderMenu(panelOf(window).rocketActions().exportSvgAction()));
    EXPECT_TRUE(prompts().prompts().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(prompts().svgExportOptionsQuestions().size(), 1U);
    EXPECT_EQ(prompts().svgExportOptionsQuestions().front().document, &window.document());
    EXPECT_EQ(prompts().svgExportOptionsQuestions().front().initialSelection,
              std::vector<Uuid>{find(window, "BT1").getId()});
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    EXPECT_EQ(nextUndo(window), std::optional<std::string>("Modify Body Tube"));
}

TEST_F(ConfigDialogRequestsTest, ADisabledExportAsSvgInTheHeaderMenuAsksNothing)
{
    // A parachute's dialog: the item is there, disabled; a click on it does nothing.
    const MainWindow&       window = open();
    const SvgExportRequests exports(manager());
    doubleClickRow(window, "Chute");
    ASSERT_EQ(openDialog(), "Parachute configuration: Chute [] General");
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    KebabMenu* const                   menu   = dialog->configurator().headerMenu();
    ASSERT_NE(menu, nullptr);
    QAction* const item = panelOf(window).rocketActions().exportSvgAction();
    {
        const Gui::Test::OffscreenPopupWarnings warnings;
        menu->showPopup();
        ASSERT_TRUE(menu->popupMenu().isVisible());
        QTest::mouseClick(&menu->popupMenu(), Qt::LeftButton, Qt::NoModifier,
                          menu->popupMenu().actionGeometry(item).center());
        menu->popupMenu().hide();
    }
    QCoreApplication::processEvents();
    EXPECT_TRUE(prompts().prompts().empty());
}

TEST_F(ConfigDialogRequestsTest, CancelAfterAScaleFromTheHeaderMenuUndoesTheScaleAlone)
{
    // O-M5-23 (G5): the dialog's Cancel does OpenRocket's one document.undo()
    // (RocketComponentConfig.java:350-380), which takes back the scale chosen in the dialog's
    // header menu and keeps the dialog's earlier edits; the scale (DesignScaling::apply()) is one
    // undo step.
    const MainWindow& window = open();
    doubleClickRow(window, "BT1");
    ASSERT_TRUE(activateDialog());
    typeIntoDialog(QStringLiteral("Length"), QStringLiteral("5"));
    ASSERT_TRUE(ComponentConfigDialog::commitPendingEdits());
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);

    prompts().answerScale(componentScale(2));
    ASSERT_TRUE(chooseScaleInTheHeaderMenu(window));
    // Asked once the menu has closed, for the window's selection.
    EXPECT_TRUE(prompts().scaleRequests().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(prompts().scaleRequests().size(), 1U);
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.1);
    EXPECT_EQ(window.document().getUndoDescription(),
              std::optional<std::string>("Scale component"));
    // The dialog stays open, its title marked.
    EXPECT_EQ(openDialog(), "*Body Tube configuration: BT1 [] General");

    prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog->cancel();
    EXPECT_EQ(ComponentConfigDialog::dialog(), nullptr);
    EXPECT_DOUBLE_EQ(find(window, "BT1").getLength(), 0.05);
    EXPECT_EQ(window.document().getUndoDescription(),
              std::optional<std::string>("Modify Body Tube"));
    EXPECT_EQ(window.document().getRedoDescription(),
              std::optional<std::string>("Scale component"));
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "none");
}

// =========================================================================== without it

TEST_F(ConfigDialogRequestsTest, ItAnswersTheWindowsOpenWhenItIsMade)
{
    // Those open when it is made (the class comment), as those opened later.
    destroyRequests();
    const MainWindow& window = open();
    makeRequests();
    doubleClickRow(window, "BT1");
    EXPECT_EQ(openDialog(), "Body Tube configuration: BT1 [] General");
    // The design panel learnt whether the dialog is visible: the dialog follows the selection.
    select(window, {"NC"});
    QCoreApplication::processEvents();
    EXPECT_EQ(openDialog(), "Nose Cone configuration: NC [] General");
}

TEST_F(ConfigDialogRequestsTest, WithoutItTheRequestsGoUnanswered)
{
    const MainWindow& window = open();
    destroyRequests();
    doubleClickRow(window, "BT1");
    EXPECT_EQ(openDialog(), "none");
    window.menus().editAction()->trigger();
    EXPECT_EQ(openDialog(), "none");
}

}  // namespace

}  // namespace QtRocket::Gui
