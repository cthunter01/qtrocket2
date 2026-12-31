#pragma once

#include <QObject>

class QAction;
class QMenu;
class QMenuBar;

namespace QtRocket::Gui
{

class UndoRedoActions;

/// The menu bar of a design window (BasicFrame.createMenu()) or of the application while no
/// window is open (macOS: DummyFrameMenuOSX), with OpenRocket's items of Milestone 2 in its
/// order. An object of this class fills the menu bar it is a child of and gives access to every
/// menu and item; it does nothing itself. What an item does is connected by whoever owns that
/// behaviour, which also enables the item: New, Close design, Quit and Preferences by the
/// WindowManager; Open, Import > RockSim, Save, Save as and Properties by the file operations
/// (DocumentFileOperations); Open recent and Open example by the menus that fill them
/// (RecentFilesMenu, ExampleDesignsMenu, which the application puts into every window's menus
/// and those of no window); Export as > RockSim and SVG and Print design info by the window
/// (MainWindow, which turns each into a request signal) and the request file that serves it,
/// which enables it (main/RockSimExportRequests, SvgExportRequests and PrintRequests), as the
/// Tools items; Save decal images... by the window's DecalExport, which the WindowManager makes
/// for each window; Export simulation table as CSV file by the WindowManager, which ties it to
/// the window's simulations tab (SimulationPanel::exportSimulationTableAction(), whose enabled
/// state it follows and which it triggers: BasicFrame's createMenuItemFromAction() of
/// getExportSimulationTableAsCSVAction()); Edit, Cut, Copy, Paste, Duplicate, Delete, the items
/// of Select, Scale and the items of Visibility by RocketActions, which also sets their enabled
/// states (and the toggling text and icon of Hide/Show selected); the Tools items by the window
/// (MainWindow, which turns each into a request signal) and the request file that serves it,
/// which enables it; Bug report, License and About by the WindowManager, which shows the dialogs
/// (BugReportDialog, LicenseDialog, AboutDialog). Until then those items are disabled; Undo and
/// Redo are UndoRedoActions'.
///
/// A design window's menus (the same in every window), in OpenRocket's order:
/// - File: New | Open... | Open recent > | Open example > | Import > (RockSim (.rkt)) | --- |
///   Save | Save as... | Export as... > (RockSim (.rkt), ---, SVG (.svg)) | --- |
///   Save decal images... | Print design info... | Export simulation table as CSV file | --- |
///   Properties | Close design | --- | Quit (Export as's two items and Print design info each
///   disabled until the request file that serves it enables it: main/RockSimExportRequests,
///   SvgExportRequests and PrintRequests, through MainWindow's rockSimExportRequested(),
///   svgExportRequested() and printRequested())
/// - Edit: Undo | Redo | --- | Edit | Cut | Copy | Paste | Duplicate | Delete | --- |
///   Select > (Components of same color, Deselect all) | --- | Scale |
///   Visibility > (Hide selected, Show all) | --- | Preferences
/// - Tools: Component analysis | Rocket optimization | Custom expressions (each disabled until the
///   request file that serves it enables it: main/ComponentAnalysisRequests, OptimizationRequests
///   and CustomExpressionRequests, through MainWindow's componentAnalysisRequested(),
///   optimizationRequested() and customExpressionsRequested())
/// - Help: Bug report | --- | License | About
/// The application's menus without a window: File: New | Open... | Open recent > | Open example
/// > | Import > (RockSim (.rkt)) | --- | Quit, and Help: Bug report | --- | License | About.
///
/// Every item has OpenRocket's text (its mnemonic marked: MenuText), icon, keys and description
/// (the accessible description of the Java item, here the status tip), and OpenRocket's tooltip
/// where its action has one (the Edit menu shows them, as Swing does); a stable object name
/// (newAction, openRecentMenu, ...) names it for the code that connects it and for the tests.
/// The keys are window shortcuts: the platform's standard keys where Qt has one (New, Open,
/// Save, Save as, Print, Close, Undo, Redo, Cut, Copy, Paste), Ctrl (on macOS Cmd) with Q (Quit), E
/// (Edit), D (Duplicate) and I (Properties), which no platform binds for every desktop, and the
/// Delete key alone for Delete (the GNOME and X11 schemes' standard Delete keys hold Ctrl+D,
/// Duplicate's). No two items share a key. On macOS, Preferences, Quit and About go to the
/// application menu (their menu roles: OSXSetup's handlers); every other item keeps its place.
///
/// Deviations: OpenRocket's items that QtRocket does not have are left out (Import's and Export
/// as's RASAero II, Export as's Wavefront OBJ, Photo Studio, Guided tours, online Documentation,
/// Debug log, Check for updates, the debug menu and the banana); a separator that would then stand
/// above everything is left out too (Help's first, below Documentation). The RockSim and SVG items
/// show the generic import and export icons (Icons::Id::FILE_IMPORT and FILE_EXPORT; the user's
/// decision for Milestone 8), where OpenRocket shows the logos of RockSim and of SVG
/// (Icons.ROCKSIM, Icons.EXPORT_SVG). Standard keys follow the platform where BasicFrame binds the
/// same keys on every platform (Close is Ctrl+W or Ctrl+F4, Redo see UndoRedoActions); an item
/// whose mnemonic letter is not in its text (Paste: V, Delete: the Delete key) has no mnemonic.
class MainMenus final : public QObject
{
    Q_OBJECT

public:
    /// Fills @p menuBar (the parent) with the menus of a design window; @p undoRedo is the
    /// window's, whose actions go into the Edit menu.
    MainMenus(UndoRedoActions& undoRedo, QMenuBar* menuBar);

    /// Fills @p menuBar (the parent) with the menus of the application without a window: File
    /// with New, Open..., Open recent, Open example, Import and Quit, and Help
    /// (DummyFrameMenuOSX). The design window's other items (Edit's and Tools' included) are null.
    explicit MainMenus(QMenuBar* menuBar);

    /// Whether these are a design window's menus (not the application's without a window).
    [[nodiscard]] bool isDesignWindowMenus() const noexcept { return m_editMenu != nullptr; }

    /// The menu bar the menus are in (the parent).
    [[nodiscard]] QMenuBar* menuBar() const noexcept { return m_menuBar; }

    // ----------------------------------------------------------------------------- File

    [[nodiscard]] QMenu*   fileMenu() const noexcept { return m_fileMenu; }
    [[nodiscard]] QAction* newAction() const noexcept { return m_new; }
    [[nodiscard]] QAction* openAction() const noexcept { return m_open; }
    /// The submenu of the recent files (MRUDesignFileAction): empty and disabled until a
    /// RecentFilesMenu fills it.
    [[nodiscard]] QMenu* openRecentMenu() const noexcept { return m_openRecent; }
    /// The submenu of the example designs (ExampleDesignFileAction): empty and disabled until an
    /// ExampleDesignsMenu fills it.
    [[nodiscard]] QMenu* openExampleMenu() const noexcept { return m_openExample; }
    /// File > Import ("importMenu"; BasicFrame.java:1149-1152's main.menu.file.import, no
    /// mnemonic, icon FILE_IMPORT): the submenu of the designs of other programs, enabled. In the
    /// menus of no window too (BasicFrame.addFileCreateAndOpenMenuItems()).
    [[nodiscard]] QMenu* importMenu() const noexcept { return m_importMenu; }
    /// Import > RockSim (.rkt) ("importRockSimAction"; BasicFrame.java:1167-1176's
    /// main.menu.file.import.RockSim, no mnemonic or key, icon FILE_IMPORT):
    /// DocumentFileOperations::importRockSimAction(), which also enables it, as Open.
    [[nodiscard]] QAction* importRockSimAction() const noexcept { return m_importRockSim; }
    [[nodiscard]] QAction* saveAction() const noexcept { return m_save; }
    [[nodiscard]] QAction* saveAsAction() const noexcept { return m_saveAs; }
    /// File > Export as... ("exportAsMenu"; BasicFrame.java:554-556's main.menu.file.exportAs, no
    /// mnemonic, icon FILE_EXPORT): the submenu of the exports, enabled; null in the menus of no
    /// window, as its items.
    [[nodiscard]] QMenu* exportAsMenu() const noexcept { return m_exportAsMenu; }
    /// Export as > RockSim (.rkt) ("exportRockSimAction"; BasicFrame.java:570-578's
    /// main.menu.file.exportAs.RockSim, no mnemonic or key, icon FILE_EXPORT): the design saved as
    /// a RockSim file (main/RockSimExportRequests, which serves it and enables it).
    [[nodiscard]] QAction* exportRockSimAction() const noexcept { return m_exportRockSim; }
    /// Export as > SVG (.svg) ("exportSvgAction"; BasicFrame.java:600-609's
    /// main.menu.file.exportAs.SVGProfiles, no mnemonic or key, icon FILE_EXPORT): the components'
    /// profiles as an SVG sheet (main/SvgExportRequests, which serves it and enables it).
    [[nodiscard]] QAction* exportSvgAction() const noexcept { return m_exportSvg; }
    /// File > Save decal images... ("exportDecalAction"; BasicFrame's main.menu.file.exportDecal,
    /// no mnemonic or key, as Java's): the design's decals saved to files (main/DecalExport, which
    /// also enables it).
    [[nodiscard]] QAction* exportDecalAction() const noexcept { return m_exportDecal; }
    /// File > Print design info... ("printAction"; BasicFrame.java:639-650's
    /// main.menu.file.print, mnemonic P, the platform's Print keys, icon FILE_PRINT): the
    /// Print design info dialog (main/PrintRequests, which serves it and enables it).
    [[nodiscard]] QAction* printAction() const noexcept { return m_print; }
    /// File > Export simulation table as CSV file ("exportSimulationTableAction"; no key, no
    /// status tip, as Java's action has none): the simulations tab's export of its table.
    [[nodiscard]] QAction* exportSimulationTableAction() const noexcept
    {
        return m_exportSimulationTable;
    }
    /// File > Properties: the rocket's configuration dialog.
    [[nodiscard]] QAction* propertiesAction() const noexcept { return m_properties; }
    [[nodiscard]] QAction* closeAction() const noexcept { return m_close; }
    [[nodiscard]] QAction* quitAction() const noexcept { return m_quit; }

    // ----------------------------------------------------------------------------- Edit

    [[nodiscard]] QMenu*   editMenu() const noexcept { return m_editMenu; }
    [[nodiscard]] QAction* undoAction() const noexcept { return m_undo; }
    [[nodiscard]] QAction* redoAction() const noexcept { return m_redo; }
    /// Edit > Edit: the configuration dialog of the selected components.
    [[nodiscard]] QAction* editAction() const noexcept { return m_edit; }
    [[nodiscard]] QAction* cutAction() const noexcept { return m_cut; }
    [[nodiscard]] QAction* copyAction() const noexcept { return m_copy; }
    [[nodiscard]] QAction* pasteAction() const noexcept { return m_paste; }
    [[nodiscard]] QAction* duplicateAction() const noexcept { return m_duplicate; }
    [[nodiscard]] QAction* deleteAction() const noexcept { return m_delete; }
    [[nodiscard]] QMenu*   selectMenu() const noexcept { return m_selectMenu; }
    /// Select > Components of same color ("selectSameColorAction"; RocketActions'
    /// SelectSameColorAction, no icon, as Java's).
    [[nodiscard]] QAction* selectSameColorAction() const noexcept { return m_selectSameColor; }
    [[nodiscard]] QAction* deselectAllAction() const noexcept { return m_deselectAll; }
    /// Edit > Scale ("scaleAction"; RocketActions' ScaleAction): the scale dialog of the selection.
    /// The configuration dialog's kebab menu shows it too (main/ConfigDialogRequests).
    [[nodiscard]] QAction* scaleAction() const noexcept { return m_scale; }
    [[nodiscard]] QMenu*   visibilityMenu() const noexcept { return m_visibilityMenu; }
    /// Hide selected / Show selected / Hide all / Show all (RocketActions'
    /// ToggleVisibilityAction sets the text as the selection asks).
    [[nodiscard]] QAction* toggleVisibilityAction() const noexcept { return m_toggleVisibility; }
    [[nodiscard]] QAction* showAllComponentsAction() const noexcept { return m_showAll; }
    [[nodiscard]] QAction* preferencesAction() const noexcept { return m_preferences; }

    // ----------------------------------------------------------------------------- Tools

    /// The Tools menu ("toolsMenu"; main.menu.tools, no mnemonic and no description, as
    /// BasicFrame's); null in the menus of no window.
    [[nodiscard]] QMenu* toolsMenu() const noexcept { return m_toolsMenu; }
    /// Tools > Component analysis ("componentAnalysisAction"; main.menu.tools.componentAnalysis,
    /// mnemonic C, no icon or key): the component analysis dialog (main/ComponentAnalysisRequests,
    /// which enables it).
    [[nodiscard]] QAction* componentAnalysisAction() const noexcept { return m_componentAnalysis; }
    /// Tools > Rocket optimization ("optimizationAction"; main.menu.tools.optimization, mnemonic
    /// O, no icon or key): the optimizer's dialog (main/OptimizationRequests, which enables it).
    [[nodiscard]] QAction* optimizationAction() const noexcept { return m_optimization; }
    /// Tools > Custom expressions ("customExpressionsAction"; main.menu.tools.customExpressions,
    /// mnemonic E, no icon or key): the custom expressions dialog (main/CustomExpressionRequests,
    /// which enables it).
    [[nodiscard]] QAction* customExpressionsAction() const noexcept { return m_customExpressions; }

    // ----------------------------------------------------------------------------- Help

    [[nodiscard]] QMenu* helpMenu() const noexcept { return m_helpMenu; }
    /// Help > Bug report ("bugReportAction"; main.menu.help.bugReport, mnemonic B, no key, icon
    /// HELP_BUG_REPORT): the text of a bug report. In the menus of no window too.
    [[nodiscard]] QAction* bugReportAction() const noexcept { return m_bugReport; }
    /// Help > License ("licenseAction"; main.menu.help.license, mnemonic L, no key, icon
    /// HELP_LICENSE): the License dialog. In the menus of no window too.
    [[nodiscard]] QAction* licenseAction() const noexcept { return m_license; }
    /// Help > About ("aboutAction"; main.menu.help.about, mnemonic A, no key, icon HELP_ABOUT,
    /// QAction::AboutRole: on macOS the application menu's About): the About dialog. In the menus
    /// of no window too.
    [[nodiscard]] QAction* aboutAction() const noexcept { return m_about; }

private:
    /// The File menu, empty.
    void addFileMenu();
    /// File's first items (BasicFrame.addFileCreateAndOpenMenuItems()).
    void addCreateAndOpenItems();
    /// File's Import submenu, the last of the first items.
    void addImportMenu();
    /// File's Quit.
    void addQuitItem();
    /// The rest of a design window's File menu, after the create and open items.
    void addSaveAndCloseItems();
    /// File's Export as submenu.
    void addExportAsMenu();
    /// File's Save decal images..., Print design info... and Export simulation table as CSV file.
    void addDecalPrintAndTableItems();
    /// The Edit menu.
    void addEditMenu(UndoRedoActions& undoRedo);
    /// The Edit menu's items of the component actions (RocketActions').
    void addComponentItems();
    /// Edit's Select submenu.
    void addSelectMenu();
    /// Edit's Scale.
    void addScaleItem();
    /// Edit's Visibility submenu.
    void addVisibilityMenu();
    /// The Tools menu.
    void addToolsMenu();
    /// The Help menu.
    void addHelpMenu();

    QMenuBar* m_menuBar;
    QMenu*    m_fileMenu{nullptr};
    QAction*  m_new{nullptr};
    QAction*  m_open{nullptr};
    QMenu*    m_openRecent{nullptr};
    QMenu*    m_openExample{nullptr};
    QMenu*    m_importMenu{nullptr};
    QAction*  m_importRockSim{nullptr};
    QAction*  m_save{nullptr};
    QAction*  m_saveAs{nullptr};
    QMenu*    m_exportAsMenu{nullptr};
    QAction*  m_exportRockSim{nullptr};
    QAction*  m_exportSvg{nullptr};
    QAction*  m_exportDecal{nullptr};
    QAction*  m_print{nullptr};
    QAction*  m_exportSimulationTable{nullptr};
    QAction*  m_properties{nullptr};
    QAction*  m_close{nullptr};
    QAction*  m_quit{nullptr};
    QMenu*    m_editMenu{nullptr};
    QAction*  m_undo{nullptr};
    QAction*  m_redo{nullptr};
    QAction*  m_edit{nullptr};
    QAction*  m_cut{nullptr};
    QAction*  m_copy{nullptr};
    QAction*  m_paste{nullptr};
    QAction*  m_duplicate{nullptr};
    QAction*  m_delete{nullptr};
    QMenu*    m_selectMenu{nullptr};
    QAction*  m_selectSameColor{nullptr};
    QAction*  m_deselectAll{nullptr};
    QAction*  m_scale{nullptr};
    QMenu*    m_visibilityMenu{nullptr};
    QAction*  m_toggleVisibility{nullptr};
    QAction*  m_showAll{nullptr};
    QAction*  m_preferences{nullptr};
    QMenu*    m_toolsMenu{nullptr};
    QAction*  m_componentAnalysis{nullptr};
    QAction*  m_optimization{nullptr};
    QAction*  m_customExpressions{nullptr};
    QMenu*    m_helpMenu{nullptr};
    QAction*  m_bugReport{nullptr};
    QAction*  m_license{nullptr};
    QAction*  m_about{nullptr};
};

}  // namespace QtRocket::Gui
