#include "QtRocket/gui/dialogs/PreferencesDialog.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QDialog>
#include <QDialogButtonBox>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/dialogs/DesignPreferencesPanel.h"
#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/dialogs/GraphicsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/LaunchPreferencesPanel.h"
#include "QtRocket/gui/dialogs/MaterialEditPanel.h"
#include "QtRocket/gui/dialogs/PreferencesStore.h"
#include "QtRocket/gui/dialogs/SimulationPreferencesPanel.h"
#include "QtRocket/gui/dialogs/UIPreferencesPanel.h"
#include "QtRocket/gui/dialogs/UnitsPreferencesPanel.h"
#include "QtRocket/gui/dialogs/WarningsPreferencesPanel.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/settings/UiPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/PreferencesTab.h"
#include "QtRocket/gui/util/ThemeController.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/BindingScope.h"
#include "QtRocket/gui/widgets/ConfigurationComboBox.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
// The complete type of the snapshot, which m_snapshot deletes.
#include "QtRocket/preferences/InMemoryPreferences.h"  // IWYU pragma: keep
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/simulation/LaunchPreferences.h"
#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the dialog's reports (Guard).
QString context()
{
    return QStringLiteral("Preferences");
}

/// The keys and values of a node of the store, in key order.
using NodeEntries = std::vector<std::pair<std::string, std::string>>;

/// The keys and values of the node @p name of @p preferences; none when it does not exist.
[[nodiscard]] NodeEntries nodeEntries(const Preferences& preferences, std::string_view name)
{
    NodeEntries              entries;
    const Preferences* const node = preferences.findNode(name);
    if (node == nullptr)
    {
        return entries;
    }
    for (const std::string& key : node->keys())
    {
        if (std::optional<std::string> value = node->get(key); value.has_value())
        {
            entries.emplace_back(key, std::move(*value));
        }
    }
    return entries;
}

/// The node @p name of @p preferences made to hold exactly @p entries (an empty node holds none:
/// it is not made for none).
void putNodeEntries(Preferences& preferences, std::string_view name, const NodeEntries& entries)
{
    if (entries.empty() && preferences.findNode(name) == nullptr)
    {
        return;
    }
    Preferences& node = preferences.getNode(name);
    node.clear();
    for (const auto& [key, value] : entries)
    {
        node.put(key, value);
    }
}

/// OpenRocket bug 83: every user-defined material taken out of @p materials (the application's),
/// as "Reset all preferences" took them out of the store; the components that use one keep their
/// copy.
void removeUserMaterials(MaterialStorage& materials)
{
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        // Copied first: a removal invalidates the database's references.
        std::vector<Material> userMaterials;
        for (const Material& material : materials.database(type))
        {
            if (material.isUserDefined())
            {
                userMaterials.push_back(material);
            }
        }
        for (const Material& material : userMaterials)
        {
            static_cast<void>(materials.removeMaterial(material));
        }
    }
}

}  // namespace

PreferencesDialog::PreferencesDialog(const GuiServices& services, OpenRocketDocument& document,
                                     RocketPanels                         rocketPanels,
                                     GeneralPreferencesPanel::Environment general,
                                     PreferencesTab selectedTab, QWidget* parent)
  : QDialog(parent),
    m_preferences(&services.preferences()),
    m_prompts(&services.prompts()),
    m_materials(&services.materials()),
    m_themeController(services.themeController()),
    m_document(&document),
    m_rocketPanels(std::move(rocketPanels)),
    m_general(std::move(general)),
    // Before the snapshot: the adapter stores the average wind it loads (see the class comment).
    m_launchPreferences(std::make_shared<LaunchPreferences>(services.preferences())),
    // Java keeps a rollback point before it makes the pages.
    m_snapshot(PreferencesStore::snapshot(services.preferences())),
    m_tabs(makeChild<QTabWidget>(this))
{
    setObjectName(QStringLiteral("preferencesDialog"));
    //: pref.dlg.title.Preferences
    setWindowTitle(tr("Preferences"));
    // Dialog.ModalityType.APPLICATION_MODAL.
    setWindowModality(Qt::ApplicationModal);

    // MigLayout("fill, gap unrel", "[grow]", "[grow][]"): the tabs take the space, the buttons
    // below them at the right.
    auto* layout = makeChild<QVBoxLayout>(this);
    m_tabs->setObjectName(QStringLiteral("tabbedPane"));
    layout->addWidget(m_tabs, 1);
    buildPages(selectedTab);

    // MigLayout's button tags (cancel, apply, ok) order the buttons as the platform does;
    // QDialogButtonBox does so by their roles.
    auto* buttons = makeChild<QDialogButtonBox>(this);
    buttons->setObjectName(QStringLiteral("buttons"));
    //: dlg.but.cancel
    m_cancel = buttons->addButton(tr("Cancel"), QDialogButtonBox::RejectRole);
    m_cancel->setObjectName(QStringLiteral("cancelButton"));
    //: SimulationConfigDialog.btn.Cancel.ttip
    m_cancel->setToolTip(tr("Discard changes and close the dialog"));
    connect(m_cancel, &QPushButton::clicked, this,
            guarded([this] { static_cast<void>(cancel()); }, context()));
    //: dlg.but.apply
    m_apply = buttons->addButton(tr("Apply"), QDialogButtonBox::ApplyRole);
    m_apply->setObjectName(QStringLiteral("applyButton"));
    //: PreferencesDialog.btn.Apply.ttip
    m_apply->setToolTip(tr("Apply changes without closing the dialog"));
    connect(m_apply, &QPushButton::clicked, this, guarded([this] { applyChanges(); }, context()));
    //: dlg.but.ok
    m_ok = buttons->addButton(tr("OK"), QDialogButtonBox::AcceptRole);
    m_ok->setObjectName(QStringLiteral("okButton"));
    //: SimulationConfigDialog.btn.OK.ttip
    m_ok->setToolTip(tr("Keep changes and close the dialog"));
    // GUIUtil.setDisposableDialogOptions(this, okButton): OK is the default button.
    m_ok->setDefault(true);
    connect(m_ok, &QPushButton::clicked, this, guarded([this] { accept(); }, context()));
    layout->addWidget(buttons);
}

PreferencesDialog::~PreferencesDialog() = default;

PreferencesDialog& PreferencesDialog::showPreferences(const GuiServices&  services,
                                                      OpenRocketDocument& document,
                                                      RocketPanels        rocketPanels,
                                                      GeneralPreferencesPanel::Environment general,
                                                      QWidget& parent, PreferencesTab selectedTab)
{
    auto* dialog = makeChild<PreferencesDialog>(
        &parent, services, document, std::move(rocketPanels), std::move(general), selectedTab);
    connect(dialog, &QDialog::finished, dialog, &QObject::deleteLater);
    dialog->show();
    return *dialog;
}

void PreferencesDialog::storeAndApplyPreferences(Preferences&                  preferences,
                                                 std::span<RocketPanel* const> rocketPanels)
{
    preferences.storeDefaultUnits();
    refreshRocketPanels(rocketPanels);
}

void PreferencesDialog::refreshRocketPanels(std::span<RocketPanel* const> rocketPanels)
{
    for (RocketPanel* panel : rocketPanels)
    {
        if (panel == nullptr)
        {
            continue;
        }
        panel->updateExtras();
        panel->updateFigures();
        panel->updateRulers();
        // The names of the flight configurations, which no event tells of a change of the
        // default name (ConfigurationComboBox).
        panel->configurationSelector().refresh();
        // OpenRocket bug 123: Java's open 3D views keep the live settings the Graphics page gave
        // them after Cancel or Reset all, whose store fires no change; they read the store again.
        if (View3D* const view = panel->view3D(); view != nullptr)
        {
            view->refreshFromPreferences();
        }
    }
}

void PreferencesDialog::applyDragSensitivityToOpenViews(std::span<RocketPanel* const> rocketPanels,
                                                        float                         sensitivity)
{
    for (const RocketPanel* const panel : rocketPanels)
    {
        View3D* const view = panel != nullptr ? panel->view3D() : nullptr;
        if (view != nullptr)
        {
            view->setDragRotationSensitivity(sensitivity);
        }
    }
}

void PreferencesDialog::applyChanges()
{
    if (m_closed)
    {
        return;
    }
    commitPendingEdits();
    storeAndApplyPreferences(*m_preferences, rocketPanels());
    // The rollback point of a later Cancel.
    m_snapshot = PreferencesStore::snapshot(*m_preferences);
}

bool PreferencesDialog::cancel()
{
    if (m_closed)
    {
        return false;
    }
    if (!m_preferences->isShowDiscardPreferencesConfirmation())
    {
        closeDialog(false);
        return true;
    }
    // The question runs an event loop, in which the dialog may go.
    const QPointer<PreferencesDialog> self(this);
    const UserPrompts::DiscardAnswer  answer =
        m_prompts->askDiscardChanges(this, UserPrompts::DiscardQuestion::PREFERENCE_CHANGES);
    if (self.isNull() || m_closed)
    {
        return false;
    }
    // Java turns the confirmation off as soon as "Don't ask me again" is ticked.
    if (answer.doNotAskAgain)
    {
        m_preferences->setShowDiscardPreferencesConfirmation(false);
    }
    if (!answer.discard)
    {
        return false;
    }
    closeDialog(false);
    return true;
}

void PreferencesDialog::accept()
{
    if (m_closed)
    {
        return;
    }
    commitPendingEdits();
    closeDialog(true);
}

void PreferencesDialog::reject()
{
    // Java: the Escape key and the close button dispose the dialog, which stores (storePreferences
    // is still true).
    accept();
}

void PreferencesDialog::reopen()
{
    if (m_closed)
    {
        return;
    }
    // Java: showPreferences() disposes this dialog (its windowClosed listener stores) and makes a
    // new one, which takes its snapshot first. The old Simulation page's seed is not resolved
    // (see the class comment).
    finishSession(true, false);
    // OpenRocket bug 83: Java's clearPreferences() empties the store only, and the application
    // lists the user materials until the next start; here they go now, as from the store.
    removeUserMaterials(*m_materials);
    // OpenRocket bug 96: Java leaves the old theme on screen; the reset store's is applied.
    applyStoredTheme();
    while (m_tabs->count() > 0)
    {
        QWidget* const oldPage = m_tabs->widget(0);
        m_tabs->removeTab(0);
        // Not at once: the General page's button is still in its clicked().
        oldPage->deleteLater();
    }
    // The old Launch page keeps its launch preferences until it goes; the new pages get new ones,
    // of the reset store.
    m_launchPreferences = std::make_shared<LaunchPreferences>(*m_preferences);
    m_snapshot          = PreferencesStore::snapshot(*m_preferences);
    buildPages(PreferencesTab::GENERAL);
}

void PreferencesDialog::buildPages(PreferencesTab selectedTab)
{
    m_scope = std::make_unique<BindingScope>(*this, nullptr);

    m_generalPage =
        makeChild<GeneralPreferencesPanel>(m_tabs, *m_preferences, *m_prompts, m_general);
    //: pref.dlg.tab.General
    m_tabs->addTab(m_generalPage, tr("General"));
    //: pref.dlg.tab.General.ttip
    m_tabs->setTabToolTip(m_tabs->indexOf(m_generalPage), tr("Miscellaneous options"));
    connect(m_generalPage, &GeneralPreferencesPanel::preferencesCleared, this,
            guarded([this] { reopen(); }, context()));

    // UI options: the default font size is the application font's (the size the start applied,
    // if any, as OpenRocket's defaultFont).
    m_ui = makeChild<UIPreferencesPanel>(m_tabs, *m_preferences, m_themeController, *m_scope,
                                         UIPreferencesPanel::applicationFontSize());
    //: pref.dlg.tab.UI
    m_tabs->addTab(m_ui, tr("UI"));
    //: pref.dlg.tab.UI.ttip
    m_tabs->setTabToolTip(m_tabs->indexOf(m_ui), tr("Options related to the user interface."));

    m_design = makeChild<DesignPreferencesPanel>(m_tabs, *m_preferences, *m_scope);
    //: pref.dlg.tab.Design
    m_tabs->addTab(m_design, tr("Design"));
    // Java's tooltip of this tab is its title again.
    //: pref.dlg.tab.Design
    m_tabs->setTabToolTip(m_tabs->indexOf(m_design), tr("Design"));
    connect(m_design, &DesignPreferencesPanel::showMarkersChanged, this,
            guarded([this] { updateFigures(); }, context()));

    m_simulation = makeChild<SimulationPreferencesPanel>(m_tabs, *m_preferences, *m_scope);
    //: pref.dlg.tab.Simulation
    m_tabs->addTab(m_simulation, tr("Simulation"));
    //: pref.dlg.tab.Simulation
    m_tabs->setTabToolTip(m_tabs->indexOf(m_simulation), tr("Simulation"));

    // Warning threshold defaults
    m_warnings = makeChild<WarningsPreferencesPanel>(m_tabs, *m_preferences, *m_scope);
    //: SimulationConfigDialog.tab.Warnings
    m_tabs->addTab(m_warnings, tr("Warnings"));
    //: SimulationConfigDialog.tab.Warnings
    m_tabs->setTabToolTip(m_tabs->indexOf(m_warnings), tr("Warnings"));

    // Launch options
    m_launch = makeChild<LaunchPreferencesPanel>(m_tabs, m_launchPreferences, *m_prompts, *m_scope);
    //: pref.dlg.tab.Launch
    m_tabs->addTab(m_launch, tr("Launch"));
    //: pref.dlg.tab.Launch
    m_tabs->setTabToolTip(m_tabs->indexOf(m_launch), tr("Launch"));

    m_units = makeChild<UnitsPreferencesPanel>(m_tabs, *m_preferences);
    //: pref.dlg.tab.Units
    m_tabs->addTab(m_units, tr("Units"));
    //: pref.dlg.tab.Defaultunits
    m_tabs->setTabToolTip(m_tabs->indexOf(m_units), tr("Default units"));

    // Materials and Custom materials: over the design of the dialog's window, the open designs
    // those of the General page's environment.
    m_materialsPage = makeChild<MaterialEditPanel>(m_tabs, *m_document, *m_materials, *m_prompts,
                                                   m_general.openDocuments);
    //: pref.dlg.tab.Materials
    m_tabs->addTab(m_materialsPage, tr("Materials"));
    //: pref.dlg.tab.Custommaterials
    m_tabs->setTabToolTip(m_tabs->indexOf(m_materialsPage), tr("Custom materials"));

    // Graphics selection
    m_graphics = makeChild<GraphicsPreferencesPanel>(m_tabs, *m_preferences, *m_prompts);
    connect(m_graphics, &GraphicsPreferencesPanel::dragSensitivityChanged, this,
            guarded(
                [this](float sensitivity) {
                    applyDragSensitivityToOpenViews(rocketPanels(), sensitivity);
                },
                context()));
    //: pref.dlg.tab.Graphics
    m_tabs->addTab(m_graphics, tr("Graphics"));
    //: pref.dlg.tab.Graphics
    m_tabs->setTabToolTip(m_tabs->indexOf(m_graphics), tr("Graphics"));

    QWidget* const selected = page(selectedTab);
    m_tabs->setCurrentWidget(selected != nullptr ? selected : m_generalPage);
}

QWidget* PreferencesDialog::page(PreferencesTab tab) const
{
    // Java's TAB_GENERAL to TAB_GRAPHICS.
    const std::array<std::pair<PreferencesTab, QWidget*>, 9> pages{{
        {PreferencesTab::GENERAL, m_generalPage},
        {PreferencesTab::UI, m_ui},
        {PreferencesTab::DESIGN, m_design},
        {PreferencesTab::SIMULATION, m_simulation},
        {PreferencesTab::WARNINGS, m_warnings},
        {PreferencesTab::LAUNCH, m_launch},
        {PreferencesTab::UNITS, m_units},
        {PreferencesTab::MATERIALS, m_materialsPage},
        {PreferencesTab::GRAPHICS, m_graphics},
    }};
    for (const auto& [pageTab, pageWidget] : pages)
    {
        if (pageTab == tab)
        {
            return pageWidget;
        }
    }
    return nullptr;
}

void PreferencesDialog::commitPendingEdits()
{
    m_scope->commitAll();
    // The Graphics page's drag sensitivity, which no binding holds.
    static_cast<void>(m_graphics->commitEdits());
}

void PreferencesDialog::finishSession(bool store, bool resolveSeed)
{
    // A late commit of a field (the focus leaving it as the dialog hides) stores nothing now: the
    // bindings' fields, and the Graphics page's drag sensitivity, which would otherwise store a
    // discarded value into the restored store and give it to the open 3D views (OpenRocket bug
    // 123's fix undone).
    m_scope->release();
    m_graphics->release();
    // "We don't want to lose the preference for the confirmation dialog".
    const bool showDiscardConfirmation = m_preferences->isShowDiscardPreferencesConfirmation();
    if (store)
    {
        if (resolveSeed)
        {
            m_simulation->prepareForSave();
        }
        storeAndApplyPreferences(*m_preferences, rocketPanels());
    }
    else
    {
        // OpenRocket bug 82: Java's import of the snapshot puts the user materials of the opening
        // back in the store, while the application and the designs keep the Materials page's
        // changes (a deleted material comes back at the next start, an added one can be lost);
        // here the node stays as it is now, as the application's materials are.
        const NodeEntries userMaterials =
            nodeEntries(*m_preferences, PreferenceKeys::kUserMaterialsNode);
        PreferencesStore::restore(*m_preferences, *m_snapshot);
        putNodeEntries(*m_preferences, PreferenceKeys::kUserMaterialsNode, userMaterials);
        // U4: the units of the snapshot, also where it holds none (Java only loads them).
        UnitGroup::resetDefaultUnits();
        m_preferences->loadDefaultUnits();
        // OpenRocket bug 95: Java leaves the theme the UI page applied on screen, though the
        // store holds the snapshot's again.
        applyStoredTheme();
        refreshRocketPanels(rocketPanels());
    }
    m_preferences->setShowDiscardPreferencesConfirmation(showDiscardConfirmation);
}

void PreferencesDialog::closeDialog(bool store)
{
    if (m_closed)
    {
        return;
    }
    // First: hiding the dialog calls reject() again.
    m_closed = true;
    finishSession(store);
    QDialog::done(store ? QDialog::Accepted : QDialog::Rejected);
}

std::vector<RocketPanel*> PreferencesDialog::rocketPanels() const
{
    return m_rocketPanels ? m_rocketPanels() : std::vector<RocketPanel*>{};
}

void PreferencesDialog::applyStoredTheme() const
{
    if (m_themeController == nullptr)
    {
        return;
    }
    const ThemeController::Theme stored = UiPreferences::theme(*m_preferences);
    if (m_themeController->currentTheme() != stored)
    {
        m_themeController->applyTheme(stored);
    }
}

void PreferencesDialog::updateFigures() const
{
    // Java: updateFigures() of every BasicFrame's rocket panel.
    for (RocketPanel* panel : rocketPanels())
    {
        if (panel != nullptr)
        {
            panel->updateFigures();
        }
    }
}

}  // namespace QtRocket::Gui
