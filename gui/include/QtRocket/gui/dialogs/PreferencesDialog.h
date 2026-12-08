#pragma once

#include <functional>
#include <memory>
#include <span>
#include <vector>

#include <QDialog>
#include <QObject>

#include "QtRocket/gui/dialogs/GeneralPreferencesPanel.h"
#include "QtRocket/gui/util/PreferencesTab.h"

class QPushButton;
class QTabWidget;
class QWidget;

namespace QtRocket
{
class InMemoryPreferences;
class LaunchPreferences;
class MaterialStorage;
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class BindingScope;
class DesignPreferencesPanel;
class GraphicsPreferencesPanel;
class GuiServices;
class LaunchPreferencesPanel;
class MaterialEditPanel;
class RocketPanel;
class SimulationPreferencesPanel;
class ThemeController;
class UIPreferencesPanel;
class UnitsPreferencesPanel;
class UserPrompts;
class WarningsPreferencesPanel;

/// OpenRocket's preferences dialog (PreferencesDialog): modal for the whole application, titled
/// "Preferences", with the tabs General, UI, Design, Simulation, Warnings, Launch, Units, Materials
/// and Graphics (GeneralPreferencesPanel, UIPreferencesPanel, DesignPreferencesPanel,
/// SimulationPreferencesPanel, WarningsPreferencesPanel, LaunchPreferencesPanel,
/// UnitsPreferencesPanel, MaterialEditPanel, GraphicsPreferencesPanel) in Java's order
/// (PreferencesDialog.java:78-110: TAB_GENERAL 0 to TAB_GRAPHICS 8, util/PreferencesTab), each with
/// Java's tooltip, and the buttons Cancel, Apply and OK in the platform's order (MigLayout's button
/// tags; QDialogButtonBox's roles). The dialog belongs to a design window: its Materials page is
/// over that window's design (Java's parent.getRocketPanel().getDocument()) and the application's
/// materials, its UI page applies the theme through the services' ThemeController.
///
/// The pages write the preferences (and the process-wide default units) at once; the UI page
/// applies a chosen theme at once and the Materials page writes the application's materials at
/// once (which the store follows: ApplicationContext's storeUserMaterialChanges()). A snapshot of
/// the whole store is taken when the dialog opens and after every Apply:
/// - Apply stores the default units and refreshes the design view of every design window
///   (storeAndApplyPreferences()), then takes a new snapshot: a later Cancel goes back to here.
/// - OK, and so the Escape key and the close button too (Java disposes the dialog on Escape and on
///   closing, and its windowClosed listener stores), resolves the Simulation page's seed
///   (SimulationPreferencesPanel::prepareForSave()), stores and refreshes as Apply does and closes
///   the dialog. (Apply leaves the seed's field as it is, as Java's.)
/// - Cancel asks "Discard Preference Changes" (UserPrompts::askDiscardChanges(),
///   PREFERENCE_CHANGES) unless "Show confirmation dialog when discarding preferences" is off
///   ("Don't ask me again" turns it off whatever the answer); on discarding, the snapshot is
///   restored (PreferencesStore::restore()) but for the user materials (the node "userMaterials"
///   is kept as it is at the Cancel: OpenRocket bug 82, below), the default units are reset and
///   loaded from it (UnitGroup::resetDefaultUnits(), Preferences::loadDefaultUnits()), the theme
///   the restored store holds is applied again when another one is in force
///   (ThemeController::applyTheme(UiPreferences::theme()): OpenRocket bug 95, below), every design
///   view is refreshed and the dialog closes.
/// Whichever way it closes, the confirmation's preference keeps the value it had at the end
/// (Java writes it back after the snapshot is restored, so it survives a Cancel).
///
/// The fields' pending edits are committed before Apply and OK (BindingScope::commitAll(), and the
/// Graphics page's drag sensitivity, GraphicsPreferencesPanel::commitEdits(): a button that takes
/// no focus leaves them pending on macOS); when the dialog closes the scope and the Graphics page
/// are released (GraphicsPreferencesPanel::release()), so that a late commit stores nothing and
/// reaches no 3D view.
///
/// "Reset all preferences" on the General page empties the store and resets the default units;
/// then the dialog does what Java's PreferencesDialog.showPreferences() does to the open dialog
/// (reopen()): it is closed as by OK, the user-defined materials go from the application's
/// materials (OpenRocket bug 83, below), the theme of the reset store (Auto) is applied when
/// another one is in force (OpenRocket bug 96, below), and it is shown anew on the General tab,
/// with new pages (every page: the UI page shows the reset store, the Materials page a new
/// snapshot of the materials) and a new snapshot. Each General page is made in the dialog's
/// General environment (the default directories of the user's files and the open documents:
/// GeneralPreferencesPanel::Environment), and so is each Materials page (its open designs are the
/// General environment's).
///
/// The Launch page edits the launch preferences through the core's adapter (LaunchPreferences),
/// which the dialog makes before it takes its snapshot (and again, after the reset, before the
/// new snapshot): the adapter loads the average wind from the preferences and stores what it
/// loaded (its wind keys, where they differ from what the store holds), as Java's preferences
/// load their wind model once and store it; so a Cancel keeps what it stored, as Java's import of
/// its snapshot keeps it.
///
/// The design views are those of rocketPanels(), asked whenever they are refreshed (the
/// WindowManager gives every window's; none in a test). A design view's refresh is
/// refreshRocketPanels(): Java's refreshParentFrame() and the configuration combo box's names,
/// and the live settings of the window's 3D view, once made (View3D::refreshFromPreferences():
/// MSAA, "Disable shadows and post-processing during 3D interaction" and the drag sensitivity
/// read from the store again; OpenRocket bug 123, below).
///
/// The Graphics page's drag sensitivity reaches every open 3D view at each change
/// (GraphicsPreferencesPanel::dragSensitivityChanged(): applyDragSensitivityToOpenViews() over
/// rocketPanels(), Java's GraphicsPreferencesPanel.applyDragSensitivityToOpenViews(), which walks
/// every window for its RocketPanel's RocketFigure3d); MSAA and the reduce-effects flag reach them
/// through the store's changed() (View3D's own listener).
///
/// The dialog opens on the tab it is given (util/PreferencesTab, Java's TAB_* values, each of
/// which has its page; a value outside them opens on General).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 82: Cancel keeps the user materials as they are (the node "userMaterials" of
///   the store as it is at the Cancel), as the Materials page changed the application's materials
///   and the designs at once and no Cancel undoes that. Java imports the snapshot over the store,
///   which puts the user materials of the dialog's opening back in the store while the
///   application lists the page's: a material deleted on the page comes back at the next start,
///   and one added there can be lost then (it reused a deleted one's key).
/// - OpenRocket bug 83: "Reset all preferences" also takes the user-defined materials out of the
///   application's materials (the components that use one keep their copy; nothing is converted
///   to a document material), so that the application lists what the reset store holds. The
///   design's own (document) materials stay as they are, as Java's reset leaves them: the new
///   Materials page still lists a user-defined one the design holds (one added to the design
///   alone, or one in use that the page's Delete or Revert all moved into it), and Revert all
///   stays enabled while it does.
///   Java empties the store only: the application, and the new Materials page, list the user
///   materials until the next start.
/// - OpenRocket bug 95: Cancel applies the restored theme again (UiPreferences::theme() of the
///   restored store), as the UI page applied the one it chose at once. Java leaves the chosen
///   theme on screen though the store holds the old one again.
/// - OpenRocket bug 96: "Reset all preferences" applies the theme of the reset store (Auto). Java
///   leaves the old theme on screen until the next start.
/// - OpenRocket bug 123: Cancel and "Reset all preferences" leave no open 3D view with the
///   discarded MSAA, "Disable shadows and post-processing during 3D interaction" or drag
///   sensitivity (the Graphics page applies them to the views at once): the design views'
///   refresh (refreshRocketPanels(), which both end with) has every window's 3D view read them
///   from the restored or reset store again. Java imports its snapshot (or clears the store)
///   without a change event, and its open views keep the discarded drag sensitivity until they
///   are made again, and the discarded MSAA and reduce-effects flag until the next change event
///   of the application's preferences (GLScenePanel's graphics preferences listener reads both at
///   every one). (Apply and OK refresh the views as well, which changes nothing there.)
/// - Java's dead Display page (pref.dlg.tab.Colors, commented out in PreferencesDialog.java) is
///   left out.
/// - "Reset all preferences" does not resolve the old Simulation page's seed (prepareForSave()):
///   Java's old dialog does it in its windowClosed listener, which runs after the new dialog has
///   read the store and taken its snapshot, so that its new page shows an unfixed seed while the
///   store holds the old page's fixed one until the new dialog's OK unfixes it or its Cancel
///   restores the snapshot; here the reset store is what the new pages show and keep.
/// - Apply, OK and Cancel refresh the design view of every design window (Java: the parent frame
///   only), and also the names of the flight configurations in each view's combo box, which a
///   change of the default configuration name or the motor naming preference does not tell
///   (ConfigurationComboBox::refresh()).
/// - Cancel resets the default units before it loads them from the snapshot (the user's decision
///   U4): Java only loads them, which leaves a unit changed on the Units page in force when the
///   snapshot holds no units (a store that was never applied).
/// - Cancel restores the store exactly (PreferencesStore), but for the user materials (OpenRocket
///   bug 82, above): a key or node made after the snapshot is removed, where Java's import of its
///   snapshot file keeps it.
/// - Reset all preferences keeps this dialog (with new pages and a new snapshot) where Java
///   disposes it and opens a new one; what the user sees and the preferences are the same.
/// - Java's dialog is one for the application (showPreferences() disposes the previous one);
///   here whoever opens the dialog keeps it (the WindowManager closes its previous one as Java
///   does), so the application has no global dialog.
/// - showPreferences() returns as soon as the dialog is shown (Java's setVisible() of the modal
///   dialog returns once it is closed): no event loop of its own runs under the menu item.
/// - A dialog destroyed while it is open neither stores nor restores anything: the pages' changes
///   stay as made. The WindowManager closes a dialog as by OK before its window closes (Java's
///   dialog, owned by its frame, is disposed with it and stores), as a window can close while
///   the dialog is open (macOS: a design file opened from the Finder in place of a New design,
///   the Dock's Quit).
class PreferencesDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The design views to refresh, asked each time (see the class comment).
    using RocketPanels = std::function<std::vector<RocketPanel*>()>;

    /// The dialog over the preferences of @p services (the application's store: a
    /// SettingsPreferences, or a test's InMemoryPreferences), asking through its prompts, with
    /// its application materials (the Materials page's) and its ThemeController (the UI page's,
    /// Cancel's and Reset all's; none: a theme is stored, applied by nobody), for the design
    /// window whose design is @p document (the Materials page's), with the General page in
    /// @p general (whose open documents are the Materials page's open designs too), on the tab
    /// @p selectedTab. Not shown yet. The objects of @p services and @p document must outlive it.
    /// @throws BugError for a store of another kind (PreferencesStore)
    PreferencesDialog(const GuiServices& services, OpenRocketDocument& document,
                      RocketPanels rocketPanels, GeneralPreferencesPanel::Environment general,
                      PreferencesTab selectedTab, QWidget* parent);
    ~PreferencesDialog() override;
    PreferencesDialog(const PreferencesDialog&)            = delete;
    PreferencesDialog& operator=(const PreferencesDialog&) = delete;
    PreferencesDialog(PreferencesDialog&&)                 = delete;
    PreferencesDialog& operator=(PreferencesDialog&&)      = delete;

    /// Java's showPreferences(): makes the dialog (the constructor's arguments) as a child of
    /// @p parent, shows it modal for the application and returns at once (Java's setVisible()
    /// returns when it is closed); the dialog is deleted once it is closed.
    static PreferencesDialog& showPreferences(const GuiServices&                   services,
                                              OpenRocketDocument&                  document,
                                              RocketPanels                         rocketPanels,
                                              GeneralPreferencesPanel::Environment general,
                                              QWidget&                             parent,
                                              PreferencesTab selectedTab = PreferencesTab::GENERAL);

    /// Java's storeAndApplyPreferences(): stores the default units (Preferences::
    /// storeDefaultUnits()) and refreshes @p rocketPanels (refreshRocketPanels()).
    static void storeAndApplyPreferences(Preferences&                  preferences,
                                         std::span<RocketPanel* const> rocketPanels);

    /// Java's refreshParentFrame() for each of @p rocketPanels (null ones skipped):
    /// RocketPanel::updateExtras(), updateFigures() and updateRulers(), then the configuration
    /// combo box's names (ConfigurationComboBox::refresh()), then the window's 3D view, once made
    /// (RocketPanel::view3D()), reads its live settings from the store again
    /// (View3D::refreshFromPreferences(); OpenRocket bug 123).
    static void refreshRocketPanels(std::span<RocketPanel* const> rocketPanels);

    /// Java's GraphicsPreferencesPanel.applyDragSensitivityToOpenViews(sensitivity): the 3D view
    /// of each of @p rocketPanels (null ones and those without a 3D view skipped) takes
    /// @p sensitivity (View3D::setDragRotationSensitivity(), which does nothing before its scene
    /// is made).
    static void applyDragSensitivityToOpenViews(std::span<RocketPanel* const> rocketPanels,
                                                float                         sensitivity);

    [[nodiscard]] QTabWidget*                 tabs() const noexcept { return m_tabs; }
    [[nodiscard]] GeneralPreferencesPanel*    generalPage() const noexcept { return m_generalPage; }
    [[nodiscard]] UIPreferencesPanel*         uiPage() const noexcept { return m_ui; }
    [[nodiscard]] DesignPreferencesPanel*     designPage() const noexcept { return m_design; }
    [[nodiscard]] SimulationPreferencesPanel* simulationPage() const noexcept
    {
        return m_simulation;
    }
    [[nodiscard]] WarningsPreferencesPanel* warningsPage() const noexcept { return m_warnings; }
    [[nodiscard]] LaunchPreferencesPanel*   launchPage() const noexcept { return m_launch; }
    [[nodiscard]] UnitsPreferencesPanel*    unitsPage() const noexcept { return m_units; }
    [[nodiscard]] MaterialEditPanel* materialsPage() const noexcept { return m_materialsPage; }
    [[nodiscard]] GraphicsPreferencesPanel* graphicsPage() const noexcept { return m_graphics; }
    /// The page of @p tab (null for a value outside PreferencesTab's).
    [[nodiscard]] QWidget*     page(PreferencesTab tab) const;
    [[nodiscard]] QPushButton* cancelButton() const noexcept { return m_cancel; }
    [[nodiscard]] QPushButton* applyButton() const noexcept { return m_apply; }
    [[nodiscard]] QPushButton* okButton() const noexcept { return m_ok; }
    /// The snapshot Cancel goes back to.
    [[nodiscard]] const InMemoryPreferences& snapshot() const noexcept { return *m_snapshot; }
    /// Whether the dialog was closed (by OK, Cancel, Escape or its close button).
    [[nodiscard]] bool isClosed() const noexcept { return m_closed; }

    /// Apply (Java: applyChanges()).
    void applyChanges();
    /// Cancel: asks first unless the confirmation is off (see the class comment); true when the
    /// dialog was closed.
    bool cancel();
    /// OK (Java: closeDialog(true)).
    void accept() override;
    /// Escape and the close button: as OK (see the class comment).
    void reject() override;
    /// What "Reset all preferences" asks of the dialog (Java: showPreferences() of the open
    /// dialog's parent): closed as by OK, the user-defined materials taken out of the
    /// application's materials (OpenRocket bug 83) and the stored theme applied (OpenRocket bug
    /// 96), then shown anew on the General tab with new pages and a new snapshot.
    void reopen();

private:
    /// Makes the pages (and the binding scope of their fields) on @p selectedTab.
    void buildPages(PreferencesTab selectedTab);
    /// The pending edits committed before Apply and OK (see the class comment).
    void commitPendingEdits();
    /// Java's windowClosed listener: resolves the Simulation page's seed (unless the session ends
    /// for a reset: @p resolveSeed false, see the class comment), stores and refreshes (@p store),
    /// or restores the snapshot and the units and refreshes; then writes the confirmation's
    /// preference back.
    void finishSession(bool store, bool resolveSeed = true);
    /// Java's closeDialog(): finishSession(@p store), then closes.
    void closeDialog(bool store);
    /// The design views now (rocketPanels()).
    [[nodiscard]] std::vector<RocketPanel*> rocketPanels() const;
    /// The figure of every design view brought up to date (the Design page's markers).
    void updateFigures() const;
    /// The theme the store holds (UiPreferences::theme()) applied, when the dialog has a
    /// ThemeController and another theme is in force (OpenRocket bugs 95 and 96).
    void applyStoredTheme() const;

    Preferences* m_preferences;
    UserPrompts* m_prompts;
    /// The application's materials (the Materials page's, and Reset all's: OpenRocket bug 83).
    MaterialStorage* m_materials;
    /// What applies the theme, or null.
    ThemeController* m_themeController;
    /// The design of the dialog's window (the Materials page's).
    OpenRocketDocument*                  m_document;
    RocketPanels                         m_rocketPanels;
    GeneralPreferencesPanel::Environment m_general;
    /// The Launch page's launch preferences, made before the snapshot (see the class comment).
    std::shared_ptr<LaunchPreferences>   m_launchPreferences;
    std::unique_ptr<InMemoryPreferences> m_snapshot;
    std::unique_ptr<BindingScope>        m_scope;
    QTabWidget*                          m_tabs{nullptr};
    GeneralPreferencesPanel*             m_generalPage{nullptr};
    UIPreferencesPanel*                  m_ui{nullptr};
    DesignPreferencesPanel*              m_design{nullptr};
    SimulationPreferencesPanel*          m_simulation{nullptr};
    WarningsPreferencesPanel*            m_warnings{nullptr};
    LaunchPreferencesPanel*              m_launch{nullptr};
    UnitsPreferencesPanel*               m_units{nullptr};
    MaterialEditPanel*                   m_materialsPage{nullptr};
    GraphicsPreferencesPanel*            m_graphics{nullptr};
    QPushButton*                         m_cancel{nullptr};
    QPushButton*                         m_apply{nullptr};
    QPushButton*                         m_ok{nullptr};
    bool                                 m_closed{false};
};

}  // namespace QtRocket::Gui
