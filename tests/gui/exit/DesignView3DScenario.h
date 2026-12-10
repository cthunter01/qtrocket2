#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QSize>

#include "HeadlessView3DBackend.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "exit/DesignTabScenario.h"
#include "goldens/GoldenGuiReference.h"

class QComboBox;

namespace QtRocket
{
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class DisplaySettingsDialog;
class GraphicsPreferencesPanel;
class MainWindow;
class PreferencesDialog;
class RocketPanel;
class View3D;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

class OpenDesignWindows;

/// The scenario of the design view's 3D view of Milestone 6's exit (plan section 13.6 E7, the exit
/// suite DesignView3DExitGolden) done in QtRocket's GUI as a user does it: the steps of
/// tests/data/goldens/gui/design-view-3d/scenario.json (schema version 5, kGuiDesignView3DScenario,
/// parseGuiScenario() of tests/core/goldens/GoldenGuiReference.h), in the running application,
/// through what a user reaches: the design view's view combo box, its zoom controls, its pan
/// toggle and its View settings, the mouse and the keys on its 3D view, the Edit and File menus,
/// the Preferences dialog's Graphics page and the widgets of the dialogs they open. No step calls
/// a setter of the core or an operation behind the widgets itself.
///
/// The window: the application's own 3D backend (DesktopView3DBackend of ApplicationContext) has
/// no OpenGL on the offscreen platform, so every 3D view of the application's windows would show
/// its failure panel. The scenario's design is therefore opened through File > Open of a New
/// design's window of windows of its own (OpenDesignWindows: a WindowManager of their own, made as
/// the application makes its windows, with their own file operations and configuration dialog
/// requests) over a copy of the application's services whose 3D backend is the tests'
/// HeadlessView3DBackend (over the application's preferences: the 3D views offered by "Enable 3D
/// Graphics" at every question, available, the surfaces headless, no OpenGL); the application's
/// start window (its New design) is then closed (File > Close design), so that the design's
/// window is the only one, as OpenRocket's File > Open replaced the start's window. File > New
/// and Edit > Preferences of the design's window go through its own WindowManager. The figure
/// holder of the window's design view is sized as a user sizes the window (sizeFigureHolder():
/// the window resized, the split pane's divider moved) to the 3D view's size of OpenRocket's
/// reference (the constructor's @p canvas), so that the headless 3D view has that size.
///
/// How each step of the design view is done (OpenRocket's tool, tools/openrocket-gui-reference,
/// does the same with OpenRocket's own RocketPanel, its live 3D view and its dialogs; its README
/// describes the steps, "Version 5"):
/// - selectView: the view combo box brought into view, its item of the step's text chosen
///   (Test::chooseItem(): its popup's choice); a view the combo box shows already, or one it does
///   not offer, is refused; after a 3D view the design view must show its live 3D view (not the
///   failure panel), after a 2D view the 2D figure;
/// - click3D: a click of the left button (FigureMouse.h's clickAt(): a press and a release) on the
///   3D view's surface at a point where the 3D view picks the step's component
///   (RocketPanel3DTestSupport.h's scenePointOf(), through the camera of the view's last frame), or
///   for a click on nothing at a point where it picks nothing (emptyScenePointOf()), with Shift or
///   Ctrl held as the step says (Ctrl is the Command key on macOS, as Qt maps it); a double click
///   adds the second click (secondClickAt(): Qt's double-click event and its release), which opens
///   the configuration dialog: its panel's class and component are noted for the record, then its
///   OK clicked. Refused: a click while no live 3D view shows, a component that no point of the 3D
///   view picks (hidden inside another one), a key held for a click on nothing or a double click,
///   a double click on nothing, a double click's dialog closed otherwise than with ok, a double
///   click that opens no configuration dialog or whose dialog stays open;
/// - zoomLevel: the zoom selector's combo box (ScaleSelector) its item of the step's text chosen;
///   a level it shows already is refused; zoomToFit: a click on its Zoom to fit button;
/// - panView: a click on the pan toggle (RocketPanel::panViewButton()) when it is not in the step's
///   state (refused otherwise), which must then be its state;
/// - key "F": the key pressed and released on the 3D view's surface (View3DMouse.h's sendKey():
///   OpenRocket's tool dispatches it to its canvas), which fits the view again; key "Escape": the
///   key clicked on the 3D view's surface, its window made the active one first (the pan mode's
///   Escape is a shortcut of the window: RocketPanel::snapModeEscape()), refused while the pan
///   mode is off; both need a live 3D view;
/// - graphics: Edit > Preferences of the design's window (a dialog that does not block), a click on
///   its Graphics tab, the page's edits in their order (a check box by its object name, the page's
///   local variable, clicked into the step's state; the level of detail's item of its RenderQuality
///   name chosen; the drag sensitivity's text typed over the spinner and committed with Enter, as
///   OpenRocket's tool types and commits it), then OK (Preferences' Cancel is refused: OpenRocket
///   bug 123). A control that is not shown or disabled, a state or an item it shows already, a
///   sensitivity it shows already and a text the spinner refuses (outside 0.05 to 5: OpenRocket bug
///   124) are refused;
/// - newWindow: File > New of the design's window; the view combo box's items of the window it
///   made (which asks the 3D backend whether it offers the 3D views when it is made) are noted for
///   the record, then that window is closed (File > Close design);
/// - viewSettings: DesignTabScenario's, with the edits of the 3D controls of version 5
/// (displayEdit():
///   each control brought into view first, its tab clicked): the colour buttons color3DButton and
///   textColor3DButton (the script's colour answer, as the 2D ones), the reset buttons
///   reset3DBgButton and reset3DTextButton, the level of detail renderQualityCombo (its item of the
///   RenderQuality name), and the check boxes of kGuiDisplay3DCheckBoxes clicked into the edit's
///   state;
/// - open: File > Open of a New design's window of the scenario's windows (see above); the steps of
///   versions 1 to 4 (Save as and its steps) as DesignTabScenario does them.
/// A step the GUI does not allow ends the run with a failure that names the step.
///
/// After every step the observer gets what the GUI shows then, in the form of OpenRocket's record
/// of version 5 (GuiStepRecord): DesignTabScenario's members (a step of the design view records its
/// own questions: the Graphics page's), the display settings' 3D controls in View settings'
/// question (displaySettingsState()), and the design view (designViewState()).
///
/// The application is DesignTabScenario's.
class DesignView3DScenario final : public DesignTabScenario
{
public:
    /// The application (see the class comment), started, with its preferences and the saves in
    /// @p directory, which must exist and outlive the object; the figure holder of the scenario's
    /// design view is sized to @p canvas once the design is open (nothing for an invalid size).
    DesignView3DScenario(const std::filesystem::path& directory, QSize canvas);
    ~DesignView3DScenario() override;
    DesignView3DScenario(const DesignView3DScenario&)            = delete;
    DesignView3DScenario& operator=(const DesignView3DScenario&) = delete;
    DesignView3DScenario(DesignView3DScenario&&)                 = delete;
    DesignView3DScenario& operator=(DesignView3DScenario&&)      = delete;

    /// DesignTabScenario's record of @p step with the members of version 5 (see the class
    /// comment).
    [[nodiscard]] QtRocket::Test::GuiStepRecord record(
        const QtRocket::Test::GuiScenarioStep& step) const override;

    /// What the design view of @p window shows after @p step, as the records of version 5 hold it
    /// (GuiDesignViewState): the view combo box's item and items (viewItems()), the ribbon (the pan
    /// toggle's enabled and checked states, the rotation control's enabled state, the calipers'
    /// toggle shown, enabled and checked, the zoom selector's text), the 3D view's size (its
    /// surface's while a live 3D view shows, else the figure holder's contents), the camera after a
    /// step that moves it by a discrete action (a 3D view chosen, a zoom level, Zoom to fit, F:
    /// designViewCamera()), the design's 3D document preferences
    /// (guiDesignViewDocumentPreferences()) and the application's 3D preferences of
    /// @p preferences (applicationPreferences()). The double click's dialog and the new window's
    /// view combo box are the scenario's to add.
    [[nodiscard]] static QtRocket::Test::GuiDesignViewState designViewState(
        const MainWindow& window, const QtRocket::Test::GuiScenarioStep& step,
        const Preferences& preferences);

    /// The items of the view combo box @p combo by their texts, in its order, Qt's separator item
    /// (QComboBox::insertSeparator(): its accessible description "separator") as OpenRocket's
    /// separator entry (kGuiViewSeparator): the records' "views" and "newWindow" views.
    [[nodiscard]] static std::vector<std::string> viewItems(const QComboBox& combo);

    /// The camera of @p panel's 3D view as the records of version 5 hold it (sceneCameraValuesOf()
    /// of its scene: the viewport, the angles, the distance, the field of view, the effective
    /// look-at, the zoom scale and whether it fits the rocket); nullopt when the panel has no 3D
    /// view with a scene.
    [[nodiscard]] static std::optional<QtRocket::Test::GuiDesignViewCamera> designViewCamera(
        const RocketPanel& panel);

    /// The application's 3D preferences of @p preferences as the records of version 5 hold them
    /// (kGuiDesignView3DApplicationKeys), each as its getter reads it (View3DPreferences', and
    /// View3DBackend::enabledInPreferences() for "Enable 3D Graphics"): a flag "true" or "false",
    /// the default level of detail its RenderQuality name, the drag sensitivity in guiFloatText();
    /// the default 3D colours as stored ("R,G,B"), absent while not stored.
    [[nodiscard]] static std::map<std::string, std::string, std::less<>> applicationPreferences(
        const Preferences& preferences);

    /// What the Graphics page @p page shows of its 3D group, as the records of version 5 hold it
    /// (GuiGraphicsPageState): each check box of kGuiGraphicsBoxes by its object name, ticked and
    /// enabled; the level of detail's RenderQuality name and the drag sensitivity's value in Java's
    /// Double.toString, each with its enabled state.
    [[nodiscard]] static QtRocket::Test::GuiGraphicsPageState graphicsPageState(
        const GraphicsPreferencesPanel& page);

    /// The tests' 3D backend of the scenario's windows.
    [[nodiscard]] HeadlessView3DBackend& backend() noexcept { return m_backend; }
    /// The windows of the scenario's design (with the tests' 3D backend).
    [[nodiscard]] OpenDesignWindows& designWindows() const noexcept { return *m_windows; }
    /// The size the figure holder of the scenario's design view is given.
    [[nodiscard]] QSize canvas() const noexcept { return m_canvas; }

protected:
    /// The open step and the steps of the design view (see the class comment), after
    /// SimulationsScenario::beginStep(); the others DesignTabScenario's.
    [[nodiscard]] std::string perform(const QtRocket::Test::GuiScenarioStep& step) override;

    /// DesignTabScenario's edits and those of the 3D controls (see the class comment).
    [[nodiscard]] std::string displayEdit(DisplaySettingsDialog&                dialog,
                                          const QtRocket::Test::GuiDisplayEdit& edit) override;
    /// DesignTabScenario's state with the 3D controls: the 3D rows' colours and reset buttons, the
    /// "3D Rendering" box (whether its controls are enabled, the level of detail's RenderQuality
    /// name, its three check boxes) and the Advanced tab (whether its check boxes are enabled, and
    /// each one's state). A group's enabled state is its first control's (the level of detail's
    /// combo box, the origin axes' check box), as the tool records it: a control of the group with
    /// another state fails the test (ADD_FAILURE()), as OpenRocket enables each group together.
    [[nodiscard]] QtRocket::Test::GuiDisplaySettingsState displaySettingsState(
        const DisplaySettingsDialog& dialog) const override;

private:
    [[nodiscard]] std::string open(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string selectView(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string click3D(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string zoomLevel(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string zoomToFit();
    [[nodiscard]] std::string panView(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string key(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string graphics(const QtRocket::Test::GuiScenarioStep& step);
    [[nodiscard]] std::string newWindow();

    /// The design view of the scenario's window.
    [[nodiscard]] RocketPanel& designView() const;
    /// The 3D view the design view shows, live; null with what went wrong in @p problem otherwise.
    [[nodiscard]] View3D* live3DView(std::string& problem) const;
    /// The configuration dialog a double click opened: its panel's class and component noted, then
    /// closed with @p button ("ok"); what went wrong, or "".
    [[nodiscard]] std::string closeDoubleClickDialog(const std::string& button);
    /// The Graphics page of the open Preferences dialog @p dialog answered with @p answer's edits
    /// (its tab clicked, the page's question recorded as it opened and as the edits left it),
    /// before the dialog's button; what went wrong, or "".
    [[nodiscard]] std::string graphicsPage(PreferencesDialog&                       dialog,
                                           const QtRocket::Test::GuiGraphicsAnswer& answer);
    /// One edit of the Graphics page @p page; what went wrong, or "".
    [[nodiscard]] static std::string graphicsEdit(GraphicsPreferencesPanel&              page,
                                                  const QtRocket::Test::GuiGraphicsEdit& edit);

    /// The tests' 3D backend over the application's preferences, the application's services with
    /// it, and the windows over them (declared in this order: the windows go first).
    HeadlessView3DBackend              m_backend;
    GuiServices                        m_services;
    std::unique_ptr<OpenDesignWindows> m_windows;
    QSize                              m_canvas;

    // What the step being done left for its record.
    /// The configuration dialog a double click opened: its panel's class and component.
    std::optional<std::string>                      m_doubleClickWindow;
    std::optional<QtRocket::Test::GuiComponentPath> m_doubleClickComponent;
    /// The view combo box's items of the window File > New made.
    std::optional<std::vector<std::string>> m_newWindowViews;
};

}  // namespace QtRocket::Gui::Test
