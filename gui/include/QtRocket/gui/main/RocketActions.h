#pragma once

#include <functional>
#include <optional>
#include <span>
#include <vector>

#include <QAction>
#include <QMenu>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include "QtRocket/gui/main/ComponentEditing.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
// RocketComponent is complete here, not declared: moc's metatype of a signal's
// RocketComponent* checks for completeness, and GCC's -Wsfinae-incomplete rejects a class that
// another moc file of the same compilation sees complete later.
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"

class QPoint;

namespace QtRocket
{
class FlightConfiguration;
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DocumentSelectionModel;
class MainMenus;
class OpenRocketClipboard;
class SimulationPanel;
class UserPrompts;

/// The actions of a design window on its components and simulations (OpenRocket's
/// RocketActions): Edit, Cut, Copy, Paste, Duplicate, Delete, Components of same color, Deselect
/// all, Scale, Move up, Move down, Hide/Show selected, Show all, the stages' Disable/Enable and
/// Export as SVG, with their texts, keys, icons and tooltips, the rules that enable them, and the
/// component tree's popup menu made of them.
///
/// The Edit menu's actions are the window's MainMenus' (Edit, Cut, Copy, Paste, Duplicate,
/// Delete, Components of same color, Deselect all, Scale, Hide selected, Show all), which made
/// them with OpenRocket's texts, keys and icons: this object connects them and sets their enabled
/// states (and the changing text,
/// tooltip and icon of Hide/Show selected). Its own actions are those the Edit menu does not
/// have: Move up and Move down (the buttons beside the tree, DesignPanel), the popup's Hide/Show
/// (ContextMenuToggleVisibilityAction), the stages' Disable/Enable (ToggleActiveAction) and
/// Export as SVG (ExportSVGAction: the popup's and the configuration dialog's kebab menu's; the
/// File menu's Export as > SVG is another action, MainMenus::exportSvgAction()).
///
/// Every action is re-evaluated (updateActions(), Java's updateActions()) when the selection
/// changes (DocumentSelectionModel::changed()), when the clipboard changes and at every change
/// event of the rocket (RocketActions.java:116-176); and Edit, Cut, Copy, Paste, Duplicate and
/// Delete when the simulations table's selection or one of the simulations tab's actions they
/// follow changes (see THE SIMULATIONS). A triggered action works on the selection as it is then;
/// the editing actions are ComponentEditing's (Cut, Copy, Paste, Duplicate, Delete, Move up, Move
/// down), which this object holds.
///
/// The configuration dialog is the window's (configdialog/): this object asks for it by signal
/// (decision O12), editRequested() for Edit, and closeConfigDialogRequested() first where Java's
/// action disposes the dialog (ComponentConfigDialog.disposeDialog()): Edit, Cut, Paste,
/// Duplicate, Delete, Move up and Move down. Copy, Components of same color, Deselect all, Scale,
/// the visibility actions, the stage action and Export as SVG leave it open, as in Java (the
/// dialog's kebab menu shows Scale and Export as SVG: main/ConfigDialogRequests; its Cancel after
/// a scale undoes the scale alone, Java's one document.undo(), O-M5-23).
///
/// The window's tabs are the window's too: after Cut, Copy, Paste, Duplicate and Delete have done
/// their work this object asks for the design tab (designTabRequested(): Java's
/// parentFrame.selectTab(BasicFrame.DESIGN_TAB)), so that an edit made from the Edit menu while
/// another tab is shown shows its result in the component tree. A Paste that fits nowhere asks for
/// it too (Java's pasteComponents() goes on to its end then, selecting nothing); an operation
/// whose rule says no, or that QtRocket's bounds refuse (ComponentEditing), asks for nothing, and
/// the other actions leave the tab as it is, as Java's.
///
/// - Edit (EditAction): enabled when a component is selected; asks for the dialog of the first
///   selected component with the others (editRequested(first, true)).
/// - Components of same color (SelectSameColorAction, RocketActions.java:1009-1084): enabled when
///   exactly one component is selected and it is massive (no rocket, stage, booster set or pod
///   set); selects that component, then every component of the rocket (the Rocket and the stages
///   too, in pre-order) whose appearance is the same (isAppearanceEqual()):
///   componentsOfSameColor().
/// - Deselect all (DeselectAllAction): enabled when a component is selected; selects nothing.
/// - Scale (ScaleAction): always enabled; the scale dialog of the selection over the window
///   (UserPrompts::askScale()), asked one turn of the event loop later (after the menu that
///   triggered it, the Edit menu, the popup or the configuration dialog's kebab, has closed), for
///   the components selected when it was triggered, kept as ids; the choice is applied by
///   util/DesignScaling in one undo step. Nothing is asked when the design window was closed
///   meanwhile (MainWindow::isClosed(): hidden, to be deleted), and nothing is applied when this
///   object (and so its window and design) went, or the window was closed, while the dialog was
///   open. It asks for no dialog to close and for no tab.
/// - Hide/Show selected (ToggleVisibilityAction), enabled when a component is selected: "Hide
///   all" / "Show all" by the Rocket's visibility when the Rocket or every other component is
///   selected, else "Hide selected" when a selected component is visible, "Show selected"
///   otherwise, with the tooltip and the icon (hidden / showing) that go with the text. With the
///   Rocket selected it toggles the Rocket and every component; otherwise it shows the selected
///   components when none of them is visible and hides them otherwise: each one that is not a
///   stage, after which its stage is visible exactly when a component below it is, and so is
///   the Rocket; then each selected stage (a booster set is a stage) with everything below it.
///   With nothing selected the text stays as it was (Java).
/// - The popup's Hide/Show (ContextMenuToggleVisibilityAction): the same, with the texts "Hide"
///   and "Show" by whether a selected component is visible (its tooltip and icon are the menu
///   action's).
/// - Show all (ShowAllComponentsAction): enabled when a component below the Rocket is hidden;
///   shows the Rocket and every component.
/// - Disable/Enable (ToggleActiveAction), for the selected stages (a booster set is one) in the
///   rocket's selected flight configuration: enabled when a stage is selected; "Disable" when a
///   selected stage is active or has no children, disabled then with the tooltip "Cannot disable
///   a stage with no components." for a stage without children and "Cannot disable the only
///   active stage." when no active stage would be left; else "Enable". Triggered, it makes
///   every selected stage active when none is, else inactive (FlightConfiguration::toggleStage()
///   where a stage differs, which sets the stages below it too), then fires one event
///   AEROMASS_CHANGE | MOTOR_CHANGE | TREE_CHANGE_CHILDREN for the configuration, as Java's
///   action and StageSelector do. No undo position (decision O17, as in Java). A selection of
///   stages the force analysis cannot do (an active booster set below two inactive stages) is
///   the user's to make: whoever shows a force analysis then shows its Error.
/// - Export as SVG (ExportSVGAction, RocketActions.java:1337-1386; exportSvgAction()): enabled
///   while a selected component draws a part of the SVG parts export itself or has one below it
///   (SvgRocketPartsExporter::exportsAnyPart(): OpenRocket bug 191, see the deviations).
///   Triggered with a selection it asks for the export of the selected components
///   (svgExportRequested() with their ids in the order of their selection: Java's
///   parentFrame.exportSVGAction(), which reads the tree's selection again); with none it does
///   nothing. It opens nothing itself: the window's part that serves the SVG export answers
///   (main/SvgExportRequests: the options dialog, the file question and the sheet,
///   main/SvgExport), and without it the request goes unanswered, as editRequested() does
///   without main/ConfigDialogRequests. It asks for no dialog to close and for no tab.
/// - The popup menu (contextMenu(), BasicFrame's popupMenu, BasicFrame.java:272-295): Edit, Cut,
///   Copy, Paste, Duplicate, Delete | Select > (Components of same color, Deselect all) | Scale,
///   Hide/Show, Disable/Enable | Export as SVG; Disable/Enable is shown only while every
///   selected component is a stage (popupMenuWillBecomeVisible()).
///
/// THE SIMULATIONS (setSimulationPanel(): the window's "Flight simulations" tab, a
/// SimulationPanel; RocketActions.java:478-1000): while simulations are selected in its table
/// (Java's isSimulationSelected(); the component selection is empty then, as the window keeps
/// the two exclusive: a component selected too is a BugError, Java's IllegalStateException),
/// Edit, Cut, Copy, Paste, Duplicate and Delete do the tab's operation of the same name
/// (SimulationPanel::editSimulation(), cutSimulations(), ...: Java's actionPerformed() of the
/// tab's action) in place of the components', and then ask for the simulations tab
/// (simulationTabRequested(): selectTab(SIMULATION_TAB)); they close no configuration dialog.
/// Each of them is enabled when its component rule or the tab's action of the same name is
/// (Java's clipboardChanged()). The texts and tooltips stay the component ones (OpenRocket's: Cut,
/// Paste and Delete name "components or simulations"). Paste also goes to the simulations
/// without a selected one while the tab is the window's current one and its Paste is enabled
/// (see the deviations), and is enabled for that only then.
///
/// No component pointer is kept: the selection is read when it is needed; nor a simulation.
///
/// It belongs to the selection, its parent (makeChild<RocketActions>(selection, menus,
/// clipboard, prompts)), so that it never outlives it; the menus' actions are watched
/// (QPointer), the popup menu belongs to the selection's view.
///
/// Deviations from OpenRocket:
/// - Export as OBJ is left out of the popup menu (QtRocket exports no Wavefront OBJ): the
///   separator after Disable/Enable is followed by Export as SVG alone.
/// - OpenRocket bug 191: Java's ExportSVGAction is enabled by a list of six kinds
///   (isExportable(), RocketActions.java:1377-1384: centering rings, bulkheads, fin sets,
///   transitions and nose cones, body tubes, rail buttons), fewer than the export draws
///   (SVGRocketPartsExporter.collectRecursive(): every ring component, so inner tubes, tube
///   couplers and engine blocks too, launch lugs and tube fin sets), so that with one of those
///   selected alone the item is disabled although the export would draw the part. QtRocket asks
///   the export itself (SvgRocketPartsExporter::exportsAnyPart()).
/// - Export as SVG shows the generic export icon (Icons::Id::FILE_EXPORT), not OpenRocket's
///   svg-logo.png (the user's decision for Milestone 8: no third-party logo), as the File menu's
///   item.
/// - Scale's dialog opens over the window (U-M5-7; Java's has no parent and opens in the middle of
///   the screen) one turn of the event loop after the action (a modal dialog runs after the menu
///   that started it has closed), and the scale is applied after the dialog has closed, to the
///   selection as it was when the action was triggered, kept as ids (a component removed meanwhile
///   is left out; util/DesignScaling); Java scales the components it was given in the dialog's
///   Scale button.
/// - Components of same color compares the paints of two appearances only; Java's checks for a
///   null paint, which an Appearance here never has, are left out.
/// - Hide/Show and Show all freeze the rocket while they change the components' visibility, so
///   that the rocket fires one change event (GRAPHIC_CHANGE) instead of one for each component
///   it shows or hides (and two more, the stage's and the Rocket's, for each component): the
///   window repaints once, and no listener can change the tree between two changes. The result
///   is the same.
/// - The popup's Disable/Enable item is taken out of the menu and put back before the separator
///   of the exports (prepareContextMenu()), where Java hides the JMenuItem: a hidden QAction
///   would be disabled too (Qt 6), and the action's state is its rule's.
/// - An action whose rule says no does nothing (Java's actions cannot be triggered then, and
///   QActions cannot either).
/// - OpenRocket bug 27 (the Edit menu's half; the tab's is SimulationPanel's): Paste pastes the
///   simulations on the clipboard into the design also while none is selected, when the
///   simulations tab is the window's current one and its Paste is enabled (simulations on the
///   clipboard, and a configuration with motors: an empty list too), as the tab's own Paste does
///   (U-M4-13); Java's Paste reaches the simulations only through a selected one, so it pastes
///   nothing then (its tab's Paste is disabled without a selected row). On another tab, with no
///   simulation selected, Paste stays the components' and is enabled only by their rule, so that
///   it never shows enabled while it would paste nothing.
/// - The states of Edit, Cut, Copy, Paste, Duplicate and Delete follow the tab's actions'
///   (QAction::enabledChanged()) whenever those change, where Java's updateActions() calls the
///   tab's updateActions() first: the same states, in whatever order the rocket's listeners
///   come.
class RocketActions final : public QObject
{
    Q_OBJECT

public:
    /// The actions of the components @p selection (not null) selects, its child, driving the
    /// Edit menu's actions of @p menus (a design window's), with the editing of the selection
    /// through @p clipboard and @p prompts (whose messages have the selection's view as their
    /// parent, the scale dialog the view's window). @p clipboard and @p prompts must outlive this
    /// object; the menus' actions may go first (then they are left alone).
    /// @throws BugError when @p selection is null or @p menus are not a design window's.
    RocketActions(MainMenus& menus, OpenRocketClipboard& clipboard, UserPrompts& prompts,
                  DocumentSelectionModel* selection);
    ~RocketActions() override;

    RocketActions(const RocketActions&)            = delete;
    RocketActions& operator=(const RocketActions&) = delete;
    RocketActions(RocketActions&&)                 = delete;
    RocketActions& operator=(RocketActions&&)      = delete;

    [[nodiscard]] DocumentSelectionModel& selection() const noexcept { return *m_selection; }

    /// The window's simulations tab, whose operations Edit, Cut, Copy, Paste, Duplicate and
    /// Delete do while simulations are selected (see THE SIMULATIONS), and what tells whether it
    /// is the window's current tab (@p isCurrentTab; an empty function says it never is). Whoever
    /// calls this calls updateActions() whenever what @p isCurrentTab tells changes (the
    /// WindowManager: at every change of the window's tab). Null (the default) for none: then
    /// every action is the components' alone. The panel may go first (then it is left alone).
    void setSimulationPanel(SimulationPanel* panel, std::function<bool()> isCurrentTab);
    /// The simulations tab set by setSimulationPanel(), or null.
    [[nodiscard]] SimulationPanel* simulationPanel() const noexcept;

    /// Whether simulations are selected in the simulations tab's table (Java's
    /// isSimulationSelected()): then Edit, Cut, Copy, Paste, Duplicate and Delete act on them.
    /// @throws BugError when components are selected too (Java's IllegalStateException "Both
    ///         simulation and component selected")
    [[nodiscard]] bool isSimulationSelected() const;
    /// The editing of the selection (Cut, Copy, Paste, Duplicate, Delete, Move up, Move down).
    [[nodiscard]] ComponentEditing& editing() noexcept { return m_editing; }

    // ------------------------------------------------------------------- the actions

    /// Edit (getEditAction()), the Edit menu's.
    [[nodiscard]] QAction* editAction() const noexcept { return m_edit; }
    [[nodiscard]] QAction* cutAction() const noexcept { return m_cut; }
    [[nodiscard]] QAction* copyAction() const noexcept { return m_copy; }
    [[nodiscard]] QAction* pasteAction() const noexcept { return m_paste; }
    [[nodiscard]] QAction* duplicateAction() const noexcept { return m_duplicate; }
    [[nodiscard]] QAction* deleteAction() const noexcept { return m_delete; }
    [[nodiscard]] QAction* deselectAllAction() const noexcept { return m_deselectAll; }
    /// Components of same color, the Edit menu's Select item.
    [[nodiscard]] QAction* selectSameColorAction() const noexcept { return m_selectSameColor; }
    /// Scale, the Edit menu's item (and the configuration dialog's kebab menu's).
    [[nodiscard]] QAction* scaleAction() const noexcept { return m_scale; }
    /// Move up ("moveUpAction"), this object's.
    [[nodiscard]] QAction* moveUpAction() const noexcept { return m_moveUp; }
    /// Move down ("moveDownAction"), this object's.
    [[nodiscard]] QAction* moveDownAction() const noexcept { return m_moveDown; }
    /// Hide/Show selected, the Edit menu's Visibility item.
    [[nodiscard]] QAction* toggleVisibilityAction() const noexcept { return m_toggleVisibility; }
    /// The popup's Hide/Show ("toggleVisibilityContextMenuAction"), this object's.
    [[nodiscard]] QAction* toggleVisibilityContextMenuAction() const noexcept
    {
        return m_contextToggleVisibility;
    }
    /// Show all, the Edit menu's Visibility item.
    [[nodiscard]] QAction* showAllComponentsAction() const noexcept { return m_showAll; }
    /// Disable/Enable ("toggleActiveAction"), this object's.
    [[nodiscard]] QAction* toggleActiveAction() const noexcept { return m_toggleActive; }
    /// Export as SVG (.svg) ("exportSvgSelectionAction": getExportSVGAction()), this object's:
    /// the popup's item and the configuration dialog's kebab menu's. The File menu's Export as >
    /// SVG is MainMenus::exportSvgAction(), another action.
    [[nodiscard]] QAction* exportSvgAction() const noexcept { return m_exportSvg; }

    // ------------------------------------------------------------------- the popup menu

    /// The component tree's popup menu ("componentTreePopupMenu").
    [[nodiscard]] QMenu* contextMenu() const noexcept { return m_contextMenu; }

    /// Shows the popup menu at @p globalPosition (BasicFrame.doComponentTreePopup()): connect
    /// ComponentTreeView::contextMenuRequested() to it.
    void showContextMenu(const QPoint& globalPosition);

    /// Makes the popup menu's items what the selection asks for (popupMenuWillBecomeVisible()):
    /// Disable/Enable, after Hide/Show and before the separator of the exports, is there only
    /// while every selected component is a stage. The menu does it each time before it shows.
    void prepareContextMenu();

    // ------------------------------------------------------------------- the rules

    /// Re-evaluates every action for the selection, the clipboard and the rocket as they are now
    /// (updateActions()).
    void updateActions();

    /// Whether @p selection counts as the whole rocket @p rocket for Hide/Show
    /// (ToggleVisibilityAction.isRocketSelected()): the Rocket is among it, or it has as many
    /// components as there are below the Rocket.
    [[nodiscard]] static bool isRocketSelected(const Rocket&                           rocket,
                                               std::span<const RocketComponent* const> selection);

    /// Why the stages among @p selection cannot be disabled in @p configuration of @p rocket
    /// (getCannotDisableReason()): "Cannot disable a stage with no components." when one has no
    /// children, "Cannot disable the only active stage." when no stage of the rocket (a booster
    /// set counts) would stay active; nullopt when they can.
    [[nodiscard]] static std::optional<QString> cannotDisableReason(
        const Rocket& rocket, const FlightConfiguration& configuration,
        std::span<const RocketComponent* const> selection);

    /// Whether Components of same color counts @p first and @p second as of the same colour
    /// (SelectSameColorAction.isAppearanceEqual()): both have an appearance of their own, or both
    /// have none (RocketComponent::getAppearance()), and the red, green and blue of their paints,
    /// that of their default (DefaultAppearance::of()) for a component without one, are equal; the
    /// alpha is not compared.
    [[nodiscard]] static bool isAppearanceEqual(const RocketComponent& first,
                                                const RocketComponent& second);

    /// What Components of same color selects for @p component of @p rocket
    /// (getComponentsSameColor()): @p component, then every other component of @p rocket, the
    /// Rocket included, in pre-order, that isAppearanceEqual() to it.
    [[nodiscard]] static std::vector<RocketComponent*> componentsOfSameColor(
        Rocket& rocket, RocketComponent& component);

Q_SIGNALS:
    /// Edit was triggered: open the configuration dialog of @p component (never null), the
    /// first selected one, for the whole selection (@p withSelection is always true here; the
    /// signal is the one of ComponentTreeView::editRequested(), so that one slot serves both).
    /// The pointer is valid during the emission only: connect directly.
    void editRequested(QtRocket::RocketComponent* component, bool withSelection);

    /// An action is about to change the design and the configuration dialog is to close first
    /// (ComponentConfigDialog.disposeDialog()): connect directly.
    void closeConfigDialogRequested();

    /// Cut, Copy, Paste, Duplicate or Delete did its work: the window is to show its design tab
    /// (BasicFrame.selectTab(DESIGN_TAB)).
    void designTabRequested();

    /// Edit, Cut, Copy, Paste, Duplicate or Delete did the simulations tab's operation: the
    /// window is to show its simulations tab (BasicFrame.selectTab(SIMULATION_TAB)).
    void simulationTabRequested();

    /// Export as SVG was triggered with a selection (BasicFrame.exportSVGAction()): the SVG
    /// parts export of the components @p componentIds, the selected ones in the order of their
    /// selection (never empty), is to be asked for (main/SvgExportRequests; it runs an event
    /// loop, so whoever answers queues it to a later turn). Emitted while the menu that
    /// triggered the action closes.
    void svgExportRequested(const std::vector<QtRocket::Uuid>& componentIds);

private:
    /// Makes the actions this object owns.
    void createOwnActions();
    /// Connects the actions to what they do.
    void connectActions();
    /// Makes the popup menu.
    void createContextMenu();

    /// Edit (EditAction.actionPerformed()).
    void edit();
    /// When simulations are selected (and for Paste, see the deviations: @p paste), does
    /// @p operation of the simulations tab, then asks for the tab; whether it did (Java's
    /// isSimulationSelected() branch of each action).
    bool runOnSimulations(const std::function<void(SimulationPanel& panel)>& operation,
                          bool                                               paste = false);
    /// Whether the simulations table has a selection (no check of the components: for the
    /// rules, which may run while the window makes the two selections exclusive again).
    [[nodiscard]] bool hasSimulationSelection() const;
    /// Whether Paste goes to the simulations without a selected one (see the deviations).
    [[nodiscard]] bool pastesIntoSimulationTab() const;
    /// Components of same color (SelectSameColorAction.actionPerformed()).
    void selectSameColor();
    /// Deselect all.
    void deselectAll();
    /// Scale (ScaleAction.actionPerformed()): the selection's ids kept, and askScale() of them
    /// queued for the next turn of the event loop.
    void scale();
    /// The scale dialog over the components @p selection names (Scale's second half), then the
    /// scale of the choice (see the class comment).
    void askScale(const std::vector<Uuid>& selection);
    /// Whether the window of the actions' view is a design window that was closed
    /// (MainWindow::isClosed()).
    [[nodiscard]] bool isWindowClosed() const;
    /// Runs @p operation of the editing (one of Cut, Paste, Duplicate, Delete, Move up, Move
    /// down) when @p allowed, after asking for the configuration dialog to close; whether it did
    /// its work (false when not allowed).
    bool runClosingDialog(bool allowed, bool (ComponentEditing::*operation)());
    /// Copy, then the design tab when it copied.
    void copy();
    /// Paste, then the design tab when it pasted or nothing fitted (see the class comment).
    void paste();
    /// Hide/Show (ToggleVisibilityAction.actionPerformed()).
    void toggleVisibility();
    /// Show all.
    void showAll();
    /// Disable/Enable (ToggleActiveAction.actionPerformed()).
    void toggleActive();
    /// Export as SVG (ExportSVGAction.actionPerformed()).
    void exportSvg();

    /// The enabled states of Edit, Cut, Copy, Paste, Duplicate and Delete: the components' rule
    /// or the simulations tab's action.
    void updateEditActions();
    /// The text, tooltip, icon and enabled state of Hide/Show selected and the popup's Hide/Show.
    void updateVisibilityActions();
    /// The text, tooltip, icon and enabled state of Disable/Enable.
    void updateToggleActiveAction();
    /// The enabled state of Export as SVG (ExportSVGAction.clipboardChanged(), with QtRocket's
    /// rule: OpenRocket bug 191).
    void updateExportSvgAction();
    /// The rocket's change event.
    void rocketChanged(const ComponentChangeEvent& event);

    DocumentSelectionModel*   m_selection;
    UserPrompts*              m_prompts;
    ComponentEditing          m_editing;
    QPointer<QAction>         m_edit;
    QPointer<QAction>         m_cut;
    QPointer<QAction>         m_copy;
    QPointer<QAction>         m_paste;
    QPointer<QAction>         m_duplicate;
    QPointer<QAction>         m_delete;
    QPointer<QAction>         m_selectSameColor;
    QPointer<QAction>         m_deselectAll;
    QPointer<QAction>         m_scale;
    QPointer<QAction>         m_toggleVisibility;
    QPointer<QAction>         m_showAll;
    QAction*                  m_moveUp{nullptr};
    QAction*                  m_moveDown{nullptr};
    QAction*                  m_contextToggleVisibility{nullptr};
    QAction*                  m_toggleActive{nullptr};
    QAction*                  m_exportSvg{nullptr};
    QPointer<QMenu>           m_contextMenu;
    QPointer<SimulationPanel> m_simulationPanel;
    std::function<bool()>     m_isSimulationTabCurrent;
    /// The popup's separator before Export as SVG, the menu's own: Disable/Enable goes before it.
    QPointer<QAction> m_exportSeparator;
    /// The connections to the simulations tab's table and actions.
    std::vector<QMetaObject::Connection>    m_simulationConnections;
    ComponentChangeSignal::ScopedConnection m_rocketChanges;
};

}  // namespace QtRocket::Gui
