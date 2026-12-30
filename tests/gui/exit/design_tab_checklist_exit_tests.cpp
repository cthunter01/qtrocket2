// DesignTabChecklistGolden (plan 12.6, E1, the exit criterion of Milestone 5: OpenRocket's Design
// tab complete in QtRocket except 3D; with Milestone 6's surfaces of the 3D views, plan 13.6, E4,
// Milestone 7's Tools items, plan 14.6, and Milestone 8's File items, all of them served): every
// entry of the design-tab inventory
// (tests/data/goldens/gui/design-tab/inventory.json, goldens/DesignTabPins.h: OpenRocket's Design
// tab walked from a real BasicFrame of the designs "new" and "decals") is in QtRocket's windows,
// dialogs and menus, opened as a user opens them, with OpenRocket's text, tooltip, enabled state
// and visibility; or it is labelled in exit/DesignTabChecklistTables.cpp: absent until Milestone 9
// or for good (an absence unlabelled or labelled M5 to M8 fails, and so does a label QtRocket does
// not need), shown otherwise by a decision or a fixed bug (a listed change that does
// not show fails), or a gap of Milestone 5, reported (RecordProperty "milestoneFiveGaps") for the
// orchestrator to decide on. How an entry's counterpart is found: exit/DesignTabChecklist.h. The
// checklist compares a combo box's shown item, not its items: the view combo's items, which
// Milestone 6 gives the 3D views, have a test of their own (O-M6-24).

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QMenu>
#include <QPushButton>
#include <QString>
#include <QToolButton>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "HeadlessView3DBackend.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/app/Application.h"
#include "QtRocket/gui/app/ApplicationContext.h"
#include "QtRocket/gui/app/ApplicationSession.h"
#include "QtRocket/gui/app/DataPaths.h"
#include "QtRocket/gui/configdialog/AppearancePanel.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/FreeformFinSetConfig.h"
#include "QtRocket/gui/configdialog/MaterialComboActions.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/AboutDialog.h"
#include "QtRocket/gui/dialogs/CaptureDesignViewDialog.h"
#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"
#include "QtRocket/gui/dialogs/DisplaySettingsDialog.h"
#include "QtRocket/gui/dialogs/EditDecalDialog.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/dialogs/LicenseDialog.h"
#include "QtRocket/gui/dialogs/PreferencesDialog.h"
#include "QtRocket/gui/dialogs/ScaleDialog.h"
#include "QtRocket/gui/dialogs/TextureCreationDialog.h"
#include "QtRocket/gui/figure/CaliperRibbonPanel.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/settings/SettingsPreferences.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/widgets/BoolCheckBox.h"
#include "QtRocket/gui/widgets/MaterialComboBox.h"
#include "QtRocket/gui/widgets/ThemedToggleButton.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "exit/DesignTabChecklist.h"
#include "exit/DesignTabChecklistTables.h"
#include "exit/OpenDesignWindows.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::DesignTabPins;
using QtRocket::Test::DesignTabSurfacePin;

/// The surfaces each test checks, by their ids, in the inventory's order.
constexpr std::array<std::string_view, 5> kMenuBarSurfaces{
    "new/stage/menubar", "new/body-tube/menubar", "new/nose-cone+body-tube/menubar",
    "new/rocket/menubar", "decals/stage/menubar"};
constexpr std::array<std::string_view, 5> kPopupSurfaces{
    "new/stage/popup", "new/body-tube/popup", "new/nose-cone+body-tube/popup", "new/rocket/popup",
    "decals/body-tube/popup"};
constexpr std::array<std::string_view, 4> kDesignPanelSurfaces{
    "new/stage/design-panel", "new/body-tube/design-panel", "new/nose-cone+body-tube/design-panel",
    "new/rocket/design-panel"};
constexpr std::array<std::string_view, 3>  kDesignViewSurfaces{"new/rocket-panel", "new/calipers",
                                                               "new/caliper-popup"};
constexpr std::array<std::string_view, 1>  kPreferencesSurfaces{"new/preferences"};
constexpr std::array<std::string_view, 12> kDialogSurfaces{"new/dialog/scale",
                                                           "new/dialog/scale-fin",
                                                           "new/dialog/custom-material",
                                                           "new/dialog/display-settings",
                                                           "new/dialog/capture",
                                                           "new/dialog/edit-decal",
                                                           "new/dialog/edit-decal-shared",
                                                           "new/dialog/texture-body-tube",
                                                           "new/dialog/texture-fin-set",
                                                           "new/dialog/about",
                                                           "new/dialog/license",
                                                           "decals/dialog/export-decals"};
/// Milestone 6's: the design view of a window made while "Enable 3D Graphics" is off; the design
/// view switched to "3D Figure" and with the pan mode on, and View settings over that live 3D view
/// (OpenRocket's 3D view, which QtRocket has from Milestone 6's run 4).
constexpr std::array<std::string_view, 4> kDesignView3DSurfaces{
    "new/rocket-panel-3d-disabled", "new/rocket-panel-3d", "new/rocket-panel-3d-pan",
    "new/dialog/display-settings-3d"};
/// The design view surfaces whose view combo box TheViewCombosItemsAreOpenRockets compares: with
/// the 3D views offered (the side view chosen), without them, switched to "3D Figure", and so with
/// the pan mode on.
constexpr std::array<std::string_view, 4> kViewComboSurfaces{
    "new/rocket-panel", "new/rocket-panel-3d-disabled", "new/rocket-panel-3d",
    "new/rocket-panel-3d-pan"};
/// How the inventory records the view combo box's separator: the text of OpenRocket's entry
/// RocketPanel.VIEW_TYPE.SEPARATOR, which its SeparatorComboBoxRenderer draws as a line.
constexpr std::string_view kViewComboSeparator = "__SEPARATOR__";

/// The inventory (a failure and null when it cannot be read).
[[nodiscard]] const DesignTabPins* inventory()
{
    const Result<DesignTabPins>& pins = QtRocket::Test::designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return nullptr;
    }
    return &*pins;
}

/// The inventory's surface @p id (a failure and null for none).
[[nodiscard]] const DesignTabSurfacePin* surfaceOf(std::string_view id)
{
    const DesignTabPins* const       pins    = inventory();
    const DesignTabSurfacePin* const surface = pins != nullptr ? pins->find(id) : nullptr;
    if (pins != nullptr && surface == nullptr)
    {
        ADD_FAILURE() << "no surface " << id;
    }
    return surface;
}

/// Delivers the posted events until the windows and the dialogs are done.
void settle()
{
    constexpr int kPasses = 4;
    for (int pass = 0; pass < kPasses; ++pass)
    {
        QCoreApplication::processEvents();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// "A simple model rocket" as the inventory's design "decals" (with its two decal images).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> decalsDesign()
{
    const QtRocket::Test::DesignFileEnvironment environment;
    Result<LoadedDocument>                      loaded =
        GeneralRocketLoader(environment.context())
            .load(QtRocket::Test::dataDir() / "examples" / "A simple model rocket.ork");
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().message;
        return nullptr;
    }
    return std::move(loaded->document);
}

/// The design panel of @p window.
[[nodiscard]] DesignPanel& designPanelOf(const MainWindow& window)
{
    DesignPanel* const panel = window.componentDesignPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The design view of @p window.
[[nodiscard]] RocketPanel& rocketPanelOf(const MainWindow& window)
{
    RocketPanel* const panel = window.componentRocketPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// The component of @p window's design whose class is @p javaClass (the inventory's name of a
/// configuration dialog's surface: "BodyTube"), the first in tree order, or null.
[[nodiscard]] RocketComponent* componentOfClass(const MainWindow& window,
                                                std::string_view  javaClass)
{
    Rocket& rocket = window.document().getRocket();
    if (javaClass == "Rocket")
    {
        return &rocket;
    }
    for (RocketComponent* const component : rocket.getAllChildren())
    {
        if (QtRocket::className(component->kind()) == javaClass)
        {
            return component;
        }
    }
    return nullptr;
}

/// The selection of the inventory's window surface @p id ("new/body-tube/popup": "body-tube").
[[nodiscard]] std::string_view selectionOf(std::string_view id)
{
    const std::size_t first = id.find('/');
    const std::size_t last  = id.rfind('/');
    return id.substr(first + 1, last - first - 1);
}

/// The components of @p window that a selection of the inventory's surfaces names: of the design
/// "new" (a stage of a nose cone, a body tube and a transition) "stage", "body-tube",
/// "nose-cone+body-tube" and "rocket"; of "decals" (A simple model rocket) "stage" and "body-tube".
[[nodiscard]] std::vector<RocketComponent*> selectionNamed(const MainWindow& window,
                                                           std::string_view  name)
{
    Rocket&          rocket = window.document().getRocket();
    RocketComponent& stage  = rocket.getChild(0);
    if (name == "stage")
    {
        return {&stage};
    }
    if (name == "body-tube")
    {
        return {componentOfClass(window, "BodyTube")};
    }
    if (name == "nose-cone+body-tube")
    {
        return {componentOfClass(window, "NoseCone"), componentOfClass(window, "BodyTube")};
    }
    return {&rocket};
}

/// Selects @p components in @p window, as its tree does.
void select(const MainWindow& window, const std::vector<RocketComponent*>& components)
{
    designPanelOf(window).selection().setSelectedComponents(components);
    QCoreApplication::processEvents();
}

/// Opens the configuration dialog of @p components of @p window as its Edit does, with no tab
/// remembered from an earlier dialog (the inventory's probe opens each as it opens first): the
/// dialog, or null with a failure.
[[nodiscard]] ComponentConfigDialog* editSelection(const MainWindow&                    window,
                                                   const std::vector<RocketComponent*>& components)
{
    ComponentConfigDialog::disposeDialog();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ComponentConfigDialog::forgetPreviousDialogs();
    select(window, components);
    window.menus().editAction()->trigger();
    settle();
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    if (dialog == nullptr)
    {
        ADD_FAILURE() << "no configuration dialog for " << components.front()->getName();
    }
    return dialog;
}

/// The walk of the tree's popup of @p window with @p selection selected, prepared as it is before
/// it shows.
[[nodiscard]] Gui::Test::ChecklistWalk popupWalk(const MainWindow&                    window,
                                                 const std::vector<RocketComponent*>& selection)
{
    select(window, selection);
    RocketActions& actions = designPanelOf(window).rocketActions();
    actions.prepareContextMenu();
    return Gui::Test::checklistMenuWalk(*actions.contextMenu());
}

/// The walk of @p window's design panel: the tree, its buttons and "Add new component" (not the
/// design view beside them).
[[nodiscard]] Gui::Test::ChecklistWalk designPanelWalk(const MainWindow& window)
{
    const std::array<const QWidget*, 1> excluded{window.componentRocketPanel()};
    return Gui::Test::checklistWalk(designPanelOf(window), excluded);
}

/// The components of the configuration dialog surface @p id in @p window ("new/config/BodyTube":
/// the first body tube; "new/config/NoseCone+BodyTube": the nose cone and the body tube); none,
/// with a failure, for a class the design lacks.
[[nodiscard]] std::vector<RocketComponent*> configComponents(const MainWindow& window,
                                                             std::string_view  id)
{
    const std::string_view        classes = id.substr(id.rfind('/') + 1);
    std::vector<RocketComponent*> components;
    std::size_t                   start = 0;
    while (start <= classes.size())
    {
        const std::size_t      end       = std::min(classes.find('+', start), classes.size());
        const std::string_view javaClass = classes.substr(start, end - start);
        components.push_back(componentOfClass(window, javaClass));
        if (components.back() == nullptr)
        {
            ADD_FAILURE() << "no component of the class " << javaClass;
            return {};
        }
        start = end + 1;
    }
    return components;
}

/// The scale question @p action asks of @p prompts (answered with Cancel), or nullopt with a
/// failure.
[[nodiscard]] std::optional<UserPrompts::ScaleRequest> scaleRequestOf(
    QAction& action, Gui::Test::ScriptedUserPrompts& prompts)
{
    const std::size_t before = prompts.scaleRequests().size();
    prompts.answerScale(std::nullopt);
    action.trigger();
    settle();
    if (prompts.scaleRequests().size() != before + 1)
    {
        ADD_FAILURE() << "no scale question from " << QtStrings::toUtf8(action.text());
        return std::nullopt;
    }
    return prompts.scaleRequests().back();
}

/// The texture creation question that the outside section's Create texture of the Appearance tab
/// of the dialog of @p window's first component of the class @p javaClass asks of @p prompts
/// (answered with Cancel; "Use default appearance" unticked before, as Create texture needs an
/// appearance of the component's own), the dialog cancelled after (its undo replaces every
/// component); or nullopt with a failure.
[[nodiscard]] std::optional<UserPrompts::TextureCreationRequest> textureRequestOf(
    const MainWindow& window, std::string_view javaClass, Gui::Test::ScriptedUserPrompts& prompts)
{
    RocketComponent* const             component = componentOfClass(window, javaClass);
    const ComponentConfigDialog* const dialog =
        component != nullptr ? editSelection(window, {component}) : nullptr;
    const AppearancePanel* const appearance =
        dialog != nullptr ? dialog->configurator().appearancePanel() : nullptr;
    if (appearance == nullptr)
    {
        ADD_FAILURE() << "no Appearance tab for a " << javaClass;
        return std::nullopt;
    }
    const AppearancePanel::Section& outside = appearance->section(AppearancePanel::Side::OUTSIDE);
    outside.useDefault->click();
    const std::size_t before = prompts.textureCreationRequests().size();
    prompts.answerTextureCreation(std::nullopt);
    outside.createTexture->click();
    settle();
    prompts.answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    dialog->configurator().cancelButton().click();
    settle();
    if (prompts.textureCreationRequests().size() != before + 1)
    {
        ADD_FAILURE() << "no texture creation question for a " << javaClass;
        return std::nullopt;
    }
    return prompts.textureCreationRequests().back();
}

/// Chooses @p type in the view combo box of @p panel as the user does (go3D() or go2D()), then
/// settles; a failure when the combo box does not offer it.
void chooseView(const RocketPanel& panel, DesignViewType type)
{
    const int index = panel.viewSelector().findText(RocketPanel::viewTypeText(type));
    ASSERT_GE(index, 0) << QtStrings::toUtf8(RocketPanel::viewTypeText(type));
    Gui::Test::chooseItem(panel.viewSelector(), index);
    settle();
}

/// Whether the item @p index of @p combo is Qt's separator item (QComboBox::insertSeparator(): its
/// accessible description "separator").
[[nodiscard]] bool isSeparatorItem(const QComboBox& combo, int index)
{
    return combo.itemData(index, Qt::AccessibleDescriptionRole).toString() ==
           QStringLiteral("separator");
}

/// Whether the item @p index of @p combo can be chosen: enabled and selectable in its model.
[[nodiscard]] bool isChoosableItem(const QComboBox& combo, int index)
{
    const QAbstractItemModel& model = *combo.model();
    const Qt::ItemFlags       flags =
        model.flags(model.index(index, combo.modelColumn(), combo.rootModelIndex()));
    return flags.testFlag(Qt::ItemIsEnabled) && flags.testFlag(Qt::ItemIsSelectable);
}

/// The items of @p combo as the inventory records a combo box's items: each item's text as the
/// checklist compares texts, the separator item as OpenRocket's separator entry
/// (kViewComboSeparator).
[[nodiscard]] std::vector<std::string> comboItemsOf(const QComboBox& combo)
{
    std::vector<std::string> items;
    items.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        items.push_back(isSeparatorItem(combo, index)
                            ? std::string(kViewComboSeparator)
                            : Gui::Test::checklistText(QtStrings::toUtf8(combo.itemText(index))));
    }
    return items;
}

/// Whether each item of @p combo can be chosen (isChoosableItem()).
[[nodiscard]] std::vector<bool> choosableItemsOf(const QComboBox& combo)
{
    std::vector<bool> choosable;
    choosable.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        choosable.push_back(isChoosableItem(combo, index));
    }
    return choosable;
}

/// Whether each of @p items can be chosen in OpenRocket: every view but the separator, which its
/// combo box's model ignores (setSelectedItem()).
[[nodiscard]] std::vector<bool> choosableInventoryItems(const std::vector<std::string>& items)
{
    std::vector<bool> choosable;
    choosable.reserve(items.size());
    for (const std::string& item : items)
    {
        choosable.push_back(item != kViewComboSeparator);
    }
    return choosable;
}

/// The view combo box's entry of the inventory's design view surface @p surface (the ribbon's
/// "cell 0 1", its id "<surface>/combo:RocketPanel.FigTypeAct.<view>"), or null with a failure.
[[nodiscard]] const QtRocket::Test::SwingEntryPin* viewComboEntryOf(
    const DesignTabSurfacePin& surface)
{
    const std::string prefix = surface.id + "/combo:RocketPanel.FigTypeAct.";
    for (const QtRocket::Test::SwingEntryPin& entry : surface.entries)
    {
        if (entry.kind == QtRocket::Test::SwingEntryKind::COMBO && entry.id.starts_with(prefix))
        {
            return &entry;
        }
    }
    ADD_FAILURE() << "no view combo box in " << surface.id;
    return nullptr;
}

/// Expects the view combo box of @p panel to offer the items of the inventory's design view
/// surface @p id in its order, the separator alone not choosable, with its chosen item.
void expectViewComboItems(std::string_view id, const RocketPanel& panel)
{
    const DesignTabSurfacePin* const           surface = surfaceOf(id);
    const QtRocket::Test::SwingEntryPin* const entry =
        surface != nullptr ? viewComboEntryOf(*surface) : nullptr;
    if (entry == nullptr)
    {
        return;
    }
    const QComboBox& combo = panel.viewSelector();
    EXPECT_EQ(comboItemsOf(combo), entry->items) << id;
    EXPECT_EQ(choosableItemsOf(combo), choosableInventoryItems(entry->items)) << id;
    EXPECT_EQ(std::optional<int>(combo.currentIndex()), entry->selectedIndex) << id;
}

/// Windows of the running application's services but with the tests' 3D backend
/// (HeadlessView3DBackend over the application's preferences: the 3D views offered by its "Enable
/// 3D Graphics", available, their surfaces headless, no OpenGL), made as the application makes its
/// windows (OpenDesignWindows: a WindowManager of their own). OpenRocket's inventory walked its
/// live 3D view; on the offscreen platform the application's own backend finds no OpenGL
/// (DesktopView3DBackend), so the 3D view of the application's windows shows its failure panel and
/// View settings' 3D settings wait for a live view.
class Live3DWindows
{
public:
    /// The windows over @p services, which must outlive them.
    explicit Live3DWindows(const GuiServices& services)
      : m_backend(services.preferences()),
        m_services(withBackend(services, m_backend)),
        m_windows(m_services)
    {
    }

    /// A window of the inventory's design "new", settled.
    [[nodiscard]] MainWindow& addNewDesign() const
    {
        MainWindow& window = m_windows.windows().addDocument(Gui::Test::designTabNewDesign());
        settle();
        return window;
    }

    /// The windows' services.
    [[nodiscard]] const GuiServices& services() const noexcept { return m_services; }

private:
    /// @p services with @p backend for their 3D backend.
    [[nodiscard]] static GuiServices withBackend(GuiServices services, View3DBackend& backend)
    {
        services.setView3DBackend(&backend);
        return services;
    }

    Gui::Test::HeadlessView3DBackend m_backend;
    GuiServices                      m_services;
    Gui::Test::OpenDesignWindows     m_windows;
};

/// The running application, started as main() starts it (the platform's data directory of the build
/// tree, a preferences file of the test's own, the test's questions: ScriptedUserPrompts through a
/// ForwardingUserPrompts, so that the test keeps it), with the windows of the inventory's designs;
/// and the check of the surfaces against what they show (the configuration dialog's state forgotten
/// before and after, ConfigDialogTest's rule).
class DesignTabChecklistGolden : public Gui::Test::ConfigDialogTest
{
protected:
    void SetUp() override
    {
        ConfigDialogTest::SetUp();
        auto prompts     = std::make_unique<Gui::Test::ForwardingUserPrompts>(m_scripted);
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
        m_new     = &m_session->windows().addDocument(Gui::Test::designTabNewDesign());
        settle();
    }

    void TearDown() override
    {
        // The windows, the documents and the services go first (the windows with the tests' 3D
        // backend before the services they share); the application's component clipboard is left
        // empty.
        ComponentConfigDialog::disposeDialog();
        m_live3D  = nullptr;
        m_session = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        OpenRocketClipboard::instance().clear();
        ConfigDialogTest::TearDown();
    }

    /// The window of the design "new".
    [[nodiscard]] MainWindow& newWindow() const noexcept { return *m_new; }

    /// The window of the design "decals", opened at the first call (null, with a failure, when the
    /// design cannot be loaded).
    [[nodiscard]] MainWindow* decalsWindow()
    {
        if (m_decals == nullptr)
        {
            std::unique_ptr<OpenRocketDocument> document = decalsDesign();
            if (document == nullptr)
            {
                return nullptr;
            }
            m_decals = &m_session->windows().addDocument(std::move(document));
            settle();
        }
        return m_decals;
    }

    /// The window of the inventory's design of the surface @p id ("new/..." or "decals/...").
    [[nodiscard]] MainWindow* windowOf(std::string_view id)
    {
        return id.starts_with("decals/") ? decalsWindow() : m_new;
    }

    /// A window of the design "new" made while the Graphics page's "Enable 3D Graphics" is off (as
    /// a user leaves it; the preference removed again after: a window reads it once, when it is
    /// made, O-M6-22), settled.
    [[nodiscard]] MainWindow& newWindowWithout3D()
    {
        Preferences& preferences = services().preferences();
        preferences.putBoolean(PreferenceKeys::kOpenglEnabled, false);
        MainWindow& window = manager().addDocument(Gui::Test::designTabNewDesign());
        settle();
        preferences.remove(PreferenceKeys::kOpenglEnabled);
        return window;
    }

    /// The window of the design "new" whose 3D view is live (Live3DWindows), made at the first
    /// call.
    [[nodiscard]] MainWindow& newWindowWithLive3D()
    {
        if (m_live3D == nullptr)
        {
            m_live3D       = std::make_unique<Live3DWindows>(services());
            m_live3DWindow = &m_live3D->addNewDesign();
        }
        return *m_live3DWindow;
    }

    /// The services of newWindowWithLive3D()'s window (made by it).
    [[nodiscard]] const GuiServices& live3DServices() const
    {
        QTROCKET_ASSERT(m_live3D != nullptr);
        return m_live3D->services();
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_scripted; }
    [[nodiscard]] const GuiServices&              services() const noexcept
    {
        return m_session->context().services();
    }
    [[nodiscard]] WindowManager& manager() const noexcept { return m_session->windows(); }

    /// Checks the inventory's surface @p id against @p walk, adding to the test's report.
    void check(std::string_view id, const Gui::Test::ChecklistWalk& walk)
    {
        const DesignTabSurfacePin* const surface = surfaceOf(id);
        if (surface != nullptr)
        {
            m_report.add(Gui::Test::checkSurface(*surface, walk, m_tables));
        }
    }

    /// Checks the inventory's window surface @p id against @p window: its title and modality, then
    /// its widgets.
    void checkWindow(std::string_view id, const QWidget& window)
    {
        const DesignTabSurfacePin* const surface = surfaceOf(id);
        if (surface != nullptr)
        {
            m_report.add(Gui::Test::checkSurfaceTitle(*surface, window, m_tables));
            m_report.add(
                Gui::Test::checkSurface(*surface, Gui::Test::checklistWalk(window), m_tables));
        }
    }

    /// Checks the menu bars of kMenuBarSurfaces, each window with the surface's selection.
    void checkMenuBars()
    {
        for (const std::string_view id : kMenuBarSurfaces)
        {
            const MainWindow* const window = windowOf(id);
            ASSERT_NE(window, nullptr) << id;
            select(*window, selectionNamed(*window, selectionOf(id)));
            check(id, Gui::Test::checklistMenuBarWalk(*window->menus().menuBar()));
        }
    }

    /// Checks the tree's popups of kPopupSurfaces.
    void checkPopups()
    {
        for (const std::string_view id : kPopupSurfaces)
        {
            const MainWindow* const window = windowOf(id);
            ASSERT_NE(window, nullptr) << id;
            check(id, popupWalk(*window, selectionNamed(*window, selectionOf(id))));
        }
    }

    /// Checks the design panels of kDesignPanelSurfaces.
    void checkDesignPanels()
    {
        for (const std::string_view id : kDesignPanelSurfaces)
        {
            select(newWindow(), selectionNamed(newWindow(), selectionOf(id)));
            check(id, designPanelWalk(newWindow()));
        }
    }

    /// Checks the configuration dialog of every surface of the kind "config-dialog".
    void checkConfigDialogs()
    {
        const DesignTabPins* const pins = inventory();
        ASSERT_NE(pins, nullptr);
        for (const DesignTabSurfacePin* const surface : pins->ofKind("config-dialog"))
        {
            const MainWindow* const window = windowOf(surface->id);
            ASSERT_NE(window, nullptr) << surface->id;
            const std::vector<RocketComponent*> components = configComponents(*window, surface->id);
            ASSERT_FALSE(components.empty()) << surface->id;
            const ComponentConfigDialog* const dialog = editSelection(*window, components);
            ASSERT_NE(dialog, nullptr) << surface->id;
            checkWindow(surface->id, *dialog);
        }
        ComponentConfigDialog::disposeDialog();
    }

    /// Checks the scale dialogs of Edit > Scale (the body tube selected) and of the freeform fin
    /// set's Point Actions > Scale Fin.
    void checkScaleDialogs()
    {
        MainWindow& window = newWindow();
        select(window, selectionNamed(window, "body-tube"));
        const std::optional<UserPrompts::ScaleRequest> scale =
            scaleRequestOf(*window.menus().scaleAction(), prompts());
        if (!scale.has_value())
        {
            return;
        }
        checkWindow("new/dialog/scale", ScaleDialog(*scale, &window));

        RocketComponent* const freeform = componentOfClass(window, "FreeformFinSet");
        ASSERT_NE(freeform, nullptr);
        const ComponentConfigDialog* const dialog = editSelection(window, {freeform});
        ASSERT_NE(dialog, nullptr);
        auto* const config = dynamic_cast<FreeformFinSetConfig*>(&dialog->configurator());
        ASSERT_NE(config, nullptr);
        const std::optional<UserPrompts::ScaleRequest> scaleFin =
            scaleRequestOf(config->scaleFinAction(), prompts());
        if (!scaleFin.has_value())
        {
            return;
        }
        checkWindow("new/dialog/scale-fin", ScaleDialog(*scaleFin, &window));
        ComponentConfigDialog::disposeDialog();
        settle();
    }

    /// Checks the custom material dialog of the body tube's material combo's Add custom material.
    void checkCustomMaterialDialog()
    {
        MainWindow&            window = newWindow();
        RocketComponent* const tube   = componentOfClass(window, "BodyTube");
        ASSERT_NE(tube, nullptr);
        const ComponentConfigDialog* const dialog = editSelection(window, {tube});
        ASSERT_NE(dialog, nullptr);
        const auto* const combo =
            dialog->findChild<const MaterialComboBox*>(QStringLiteral("Material"));
        ASSERT_NE(combo, nullptr);
        checkWindow("new/dialog/custom-material",
                    CustomMaterialDialog(
                        MaterialComboActions::customMaterialRequest(*combo->binding()), &window));
        ComponentConfigDialog::disposeDialog();
        settle();
    }

    /// Checks Create texture's dialogs of the body tube and of the trapezoidal fin set.
    void checkTextureDialogs()
    {
        MainWindow&                                              window = newWindow();
        const std::optional<UserPrompts::TextureCreationRequest> tubeTexture =
            textureRequestOf(window, "BodyTube", prompts());
        if (!tubeTexture.has_value())
        {
            return;
        }
        checkWindow("new/dialog/texture-body-tube",
                    TextureCreationDialog(*tubeTexture, prompts(), &window));
        const std::optional<UserPrompts::TextureCreationRequest> finTexture =
            textureRequestOf(window, "TrapezoidFinSet", prompts());
        if (!finTexture.has_value())
        {
            return;
        }
        checkWindow("new/dialog/texture-fin-set",
                    TextureCreationDialog(*finTexture, prompts(), &window));
    }

    /// Expects the test's report to have no failure, and records its counts and the gaps of
    /// Milestone 5 it found.
    void expectChecklistDone()
    {
        std::string failures;
        for (const std::string& failure : m_report.failures)
        {
            failures += "\n  " + failure;
        }
        EXPECT_TRUE(m_report.failures.empty())
            << m_report.failures.size() << " failures:" << failures;
        std::string gaps;
        for (const std::string& gap : m_report.gaps)
        {
            gaps += (gaps.empty() ? "" : "; ") + gap;
        }
        std::string absent;
        for (const auto& [label, count] : m_report.absent)
        {
            absent += (absent.empty() ? "" : ", ") + label + " " + std::to_string(count);
        }
        RecordProperty("present", static_cast<int>(m_report.present));
        RecordProperty("changed", static_cast<int>(m_report.changed));
        RecordProperty("absent", absent);
        RecordProperty("milestoneFiveGaps", gaps);
    }

private:
    QtRocket::Test::TempDir             m_directory;
    Gui::Test::ScriptedUserPrompts      m_scripted;
    std::unique_ptr<ApplicationSession> m_session;
    MainWindow*                         m_new    = nullptr;
    MainWindow*                         m_decals = nullptr;
    std::unique_ptr<Live3DWindows>      m_live3D;
    MainWindow*                         m_live3DWindow = nullptr;
    Gui::Test::ChecklistTables          m_tables       = Gui::Test::designTabChecklistTables();
    Gui::Test::ChecklistReport          m_report;
};

/// The surfaces the tests check by their lists, sorted.
[[nodiscard]] std::vector<std::string_view> checkedSurfaces()
{
    std::vector<std::string_view> checked;
    for (const std::span<const std::string_view> surfaces :
         {std::span<const std::string_view>(kMenuBarSurfaces),
          std::span<const std::string_view>(kPopupSurfaces),
          std::span<const std::string_view>(kDesignPanelSurfaces),
          std::span<const std::string_view>(kDesignViewSurfaces),
          std::span<const std::string_view>(kDesignView3DSurfaces),
          std::span<const std::string_view>(kPreferencesSurfaces),
          std::span<const std::string_view>(kDialogSurfaces)})
    {
        checked.insert(checked.end(), surfaces.begin(), surfaces.end());
    }
    std::ranges::sort(checked);
    return checked;
}

/// The inventory's surfaces but the configuration dialogs (which their test takes from the
/// inventory itself), by id, sorted.
[[nodiscard]] std::vector<std::string_view> inventorySurfacesButConfigDialogs(
    const DesignTabPins& pins)
{
    std::vector<std::string_view> ids;
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        if (surface.kind != "config-dialog")
        {
            ids.emplace_back(surface.id);
        }
    }
    std::ranges::sort(ids);
    return ids;
}

/// Every surface of the inventory.
[[nodiscard]] std::vector<const DesignTabSurfacePin*> allSurfaces(const DesignTabPins& pins)
{
    std::vector<const DesignTabSurfacePin*> surfaces;
    surfaces.reserve(pins.surfaces.size());
    for (const DesignTabSurfacePin& surface : pins.surfaces)
    {
        surfaces.push_back(&surface);
    }
    return surfaces;
}

/// The rows of @p tables' absences labelled otherwise than with the milestone still to come (9) or
/// "out" (Gui::Test::kChecklistAbsenceLabels), each as "<pattern>: <label>": every row, also one no
/// checked surface reaches. Milestones 5 to 8 are done: what they should have and lack is a gap of
/// Milestone 5 or a defect, never an expected absence (DesignTabChecklist itself fails an absent
/// entry whose row has another label, "M5" to "M8" among them, outside the gaps).
[[nodiscard]] std::vector<std::string> absencesOfFinishedMilestones(
    const Gui::Test::ChecklistTables& tables)
{
    std::vector<std::string> rows;
    for (const Gui::Test::ChecklistAbsence& row : tables.absent)
    {
        if (std::ranges::find(Gui::Test::kChecklistAbsenceLabels, row.milestone) ==
            Gui::Test::kChecklistAbsenceLabels.end())
        {
            rows.push_back(std::string(row.pattern) + ": " + std::string(row.milestone));
        }
    }
    return rows;
}

// ----------------------------------------------------------------------------------------
// tests

TEST_F(DesignTabChecklistGolden, TheMenusOfEverySelectionAreOpenRockets)
{
    // BasicFrame's menu bar of the design "new" with each of the inventory's four selections, and
    // of "A simple model rocket" (Save decal images... enabled).
    checkMenuBars();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, ThePopupsOfEverySelectionAreOpenRockets)
{
    // The component tree's popup, as it becomes visible, of the same selections and of the body
    // tube of "A simple model rocket".
    checkPopups();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, TheDesignPanelOfEverySelectionIsOpenRockets)
{
    // The tree, the buttons below it and "Add new component", their states per selection.
    checkDesignPanels();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, TheDesignViewsRibbonFooterAndCalipersAreOpenRockets)
{
    // The ribbon, the rotation control and the footer; the caliper panel with the calipers on; the
    // position popup of caliper 1.
    const RocketPanel& panel = rocketPanelOf(newWindow());
    check(kDesignViewSurfaces[0], Gui::Test::checklistWalk(panel));
    panel.showCalipersButton().click();
    QCoreApplication::processEvents();
    check(kDesignViewSurfaces[1], Gui::Test::checklistWalk(panel.caliperRibbonPanel()));
    const Gui::Test::OffscreenPopupWarnings popupWarnings;
    panel.caliperRibbonPanel().diamondButton(1).click();
    QMenu* const popup = panel.caliperRibbonPanel().positionPopup();
    ASSERT_NE(popup, nullptr);
    check(kDesignViewSurfaces[2], Gui::Test::checklistMenuWalk(*popup));
    popup->hide();
    settle();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, TheDesignViewsOfTheThreeDViewsAreOpenRockets)
{
    // Milestone 6. The design view of a window made while the Graphics page's "Enable 3D Graphics"
    // is off: OpenRocket's view combo offers the 2D views alone (its items:
    // TheViewCombosItemsAreOpenRockets); the rest is the design view's.
    check(kDesignView3DSurfaces[0], Gui::Test::checklistWalk(rocketPanelOf(newWindowWithout3D())));
    // As the inventory's probe goes (DesignTabInventoryProbe.live3DSurfaces()): a window of the
    // design "new" switched to "3D Figure" in its view combo box, its 3D view live; the pan mode's
    // toggle clicked; clicked again, and View settings over the live 3D view, as the window makes
    // it (its design view and services: its 3D settings live, without the hints).
    MainWindow&        window = newWindowWithLive3D();
    const RocketPanel& panel  = rocketPanelOf(window);
    chooseView(panel, DesignViewType::FIGURE_3D);
    ASSERT_TRUE(panel.is3D());
    ASSERT_NE(panel.view3D(), nullptr);
    ASSERT_TRUE(panel.view3D()->isLive());
    check(kDesignView3DSurfaces[1], Gui::Test::checklistWalk(panel));
    panel.panViewButton().click();
    settle();
    ASSERT_TRUE(panel.isPanViewModeActive());
    check(kDesignView3DSurfaces[2], Gui::Test::checklistWalk(panel));
    panel.panViewButton().click();
    settle();
    ASSERT_FALSE(panel.isPanViewModeActive());
    checkWindow(kDesignView3DSurfaces[3],
                DisplaySettingsDialog(rocketPanelOf(window), live3DServices(), &window));
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, TheViewCombosItemsAreOpenRockets)
{
    // O-M6-24: the checklist compares a combo box's shown item, not its items. The view combo
    // box's, in their order, with the separator that cannot be chosen and the chosen item: of the
    // window of the design "new" over the preferences the application starts with ("Enable 3D
    // Graphics" on: the three 2D views, the separator and the three 3D views, the side view
    // chosen), of a window made while "Enable 3D Graphics" is off (the three 2D views), and of a
    // window switched to "3D Figure" (chosen), also with the pan mode on.
    expectViewComboItems(kViewComboSurfaces[0], rocketPanelOf(newWindow()));
    expectViewComboItems(kViewComboSurfaces[1], rocketPanelOf(newWindowWithout3D()));
    const RocketPanel& panel = rocketPanelOf(newWindowWithLive3D());
    chooseView(panel, DesignViewType::FIGURE_3D);
    expectViewComboItems(kViewComboSurfaces[2], panel);
    panel.panViewButton().click();
    settle();
    ASSERT_TRUE(panel.isPanViewModeActive());
    expectViewComboItems(kViewComboSurfaces[3], panel);
}

TEST_F(DesignTabChecklistGolden, TheConfigurationDialogsOfEveryKindAreOpenRockets)
{
    // Each kind's dialog as the tree's Edit opens it, the mixed edit's (on tab index 1) and the
    // body tube's of "A simple model rocket" (its decals in the texture list): the header with the
    // preset row and the kebab menu, the tabs, the Appearance tab in full, the material combo
    // boxes' buttons, the fin editor's Point Actions, the bottom row.
    checkConfigDialogs();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, ThePreferencesDialogIsOpenRockets)
{
    // Edit > Preferences: the tabs, the UI, Materials and Graphics pages, the buttons.
    newWindow().menus().preferencesAction()->trigger();
    settle();
    PreferencesDialog* const dialog = manager().preferencesDialog();
    ASSERT_NE(dialog, nullptr);
    checkWindow(kPreferencesSurfaces[0], *dialog);
    dialog->reject();
    settle();
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, TheDialogsOfTheDesignTabAreOpenRockets)
{
    // Each dialog as the window asks for it (its request the one the window made, where it asks
    // through the questions): Edit > Scale... with the body tube selected and the freeform fin
    // set's Scale Fin, the body tube's material combo's Add custom material, View settings,
    // Capture, the decal editor's question for a decal used once and twice, Create texture of the
    // body tube and of a fin set, About and License, and Save decal images... of "A simple model
    // rocket".
    checkScaleDialogs();
    checkCustomMaterialDialog();
    MainWindow& window = newWindow();
    checkWindow("new/dialog/display-settings",
                DisplaySettingsDialog(rocketPanelOf(window), services(), &window));
    checkWindow("new/dialog/capture", CaptureDesignViewDialog(&window));
    checkWindow("new/dialog/edit-decal",
                EditDecalDialog({.askForEditor = true, .usageCount = 1, .editorDirectory = {}},
                                prompts(), &window));
    checkWindow("new/dialog/edit-decal-shared",
                EditDecalDialog({.askForEditor = true, .usageCount = 2, .editorDirectory = {}},
                                prompts(), &window));
    checkTextureDialogs();
    checkWindow("new/dialog/about", AboutDialog(&window));
    checkWindow("new/dialog/license", LicenseDialog(&window));
    MainWindow* const decals = decalsWindow();
    ASSERT_NE(decals, nullptr);
    checkWindow("decals/dialog/export-decals",
                ExportDecalSelectionDialog(decals->document().getDecalList(), prompts(), decals));
    expectChecklistDone();
}

TEST_F(DesignTabChecklistGolden, ChecksEverySurfaceOfTheInventoryOnce)
{
    // The surfaces of the tests above are the inventory's, each once; every row of the tables names
    // an entry (or a surface) of the inventory, and every absence is labelled with a milestone to
    // come or "out" (no Milestone 6 row comes back: every 3D surface is walked; nor a Milestone 7
    // one: the Tools menu's three items are served).
    const DesignTabPins* const pins = inventory();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(checkedSurfaces(), inventorySurfacesButConfigDialogs(*pins));
    EXPECT_EQ(Gui::Test::unmatchedChecklistRows(allSurfaces(*pins),
                                                Gui::Test::designTabChecklistTables()),
              std::vector<std::string>{});
    EXPECT_EQ(absencesOfFinishedMilestones(Gui::Test::designTabChecklistTables()),
              std::vector<std::string>{});
}

}  // namespace

}  // namespace QtRocket::Gui
