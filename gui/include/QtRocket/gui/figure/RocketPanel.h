#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <QImage>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
// RocketComponent is complete here, not declared: moc's metatype of a signal's
// RocketComponent* checks for completeness, and GCC's -Wsfinae-incomplete rejects a class that
// another moc file of the same compilation sees complete later.
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"

class QCheckBox;
class QComboBox;
class QEvent;
class QGridLayout;
class QLabel;
class QMouseEvent;
class QPushButton;
class QShortcut;
class QStackedWidget;
class QToolButton;

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class BackgroundSimulation;
class CaliperManager;
class CaliperRibbonPanel;
class ConfigurationComboBox;
class DesignPhysics;
class DesignViewZoomModel;
class RocketFigure;
class RulerUnitSelector;
class ScaleScrollArea;
class ScaleSelector;
class SimulationExecutor;
class SingleRowScrollArea;
class StageSelector;
class ThemedToggleButton;
class View3D;
class View3DOverlay;
class ViewRotationControl;
struct View3DClick;

/// The design view of a document, below the design window's tabs (OpenRocket's RocketPanel): the
/// rocket's figure with its controls, the CG, the CP and the information overlay, and in a window
/// that offers them the 3D views (Milestone 6).
///
/// Layout (createPanel(), MigLayout "[shrink][grow]", "[shrink 0][grow][shrink 0]", preferred
/// size 800 x 300):
/// - the ribbon across the top, in a SingleRowScrollArea: "View Type:" over the view combo box
///   (Top view, Side view, Back view; in a window that offers the 3D views a separator, then "3D
///   Figure", "3D Unfinished" and "3D Finished"; Side view at first); the zoom out button, "Zoom:"
///   over the zoom combo box, the zoom in and zoom to fit buttons (ScaleSelector, with the zoom
///   relative to the fit, 100 % fitting the rocket into the view) and the pan mode's toggle
///   (panViewButton(), enabled in 3D only); "Show CG/CP" (checked at first) over
///   "Calipers" (showCalipersButton(): a ThemedToggleButton with the ruler, off at first), the
///   calipers' controls (caliperRibbonPanel(), CaliperRibbonPanel: shown while the calipers are
///   on; hidden, neither it nor its gaps take room, MigLayout's hidemode 2); a vertical
///   separator; "Stages:" over the stage buttons (StageSelector); "Flight configuration:" over
///   the configuration combo box (ConfigurationComboBox, at least 100 pixels wide);
/// - on the left the rotation control (ViewRotationControl);
/// - the figure holder (figureHolder(), Java's figureHolder with its CardLayout, at least 300 x
///   100 pixels): in 2D the figure (RocketFigure) in a ScaleScrollArea with rulers, fitted at
///   first, at least 300 x 100 pixels, the unit selector of the rulers in their corner
///   (RulerUnitSelector); in 3D the window's 3D view (view3D());
/// - the footer below the figure, 25 pixels in, in a SingleRowScrollArea: the hint (the
///   calipers' CaliperManager::infoMessage(), RocketPanel.lbl.infoMessage while they are off), 3
///   points smaller, "View settings" (configureDisplayButton(): displaySettingsRequested()) and
///   "Capture" (screenshotButton(): captureRequested()), and "Show warnings" (the document's
///   preference RocketPanel.showWarnings, true when unset, written back when it is toggled).
/// The numbers, the carets and the overlay are a DesignPhysics of the figure, computed whenever
/// the figure caught up with the rocket's change events; the scroll area fits the figure again
/// then (Java's componentResized() in the rocket's listener). The overlay's flight block, at the
/// bottom left of the figure, is the panel's BackgroundSimulation (backgroundSimulation(): the
/// flight part of Java's updateExtras() and its background worker), which estimates again
/// whenever the numbers are computed and follows the document's simulations; it runs nothing
/// until the panel has an executor (setSimulationExecutor(): the design window gives it the
/// application's).
///
/// The calipers (calipers(): a CaliperManager of the figure and the numbers, made after them) are
/// turned on and off by "Calipers" (CaliperManager::setEnabled()); the manager draws their lines
/// and highlights as the figure's top extras, painted last whatever "Show CG/CP" says (OpenRocket
/// bug 89, RocketFigure), and swaps the information overlay (its snap mode's instruction, nothing
/// while a line is dragged). In snap mode Escape anywhere in the panel's window leaves it (a
/// QShortcut of the window, snapModeEscape(), enabled in snap mode and in pan mode only: Java's
/// WHEN_IN_FOCUSED_WINDOW binding of the root pane), and the scroll area takes the focus.
///
/// The colours (updateBackgroundColors(), updateTextColors()): the figure's background and the
/// overlay's text are DesignViewColors' (the document's 2D colours, else the application's
/// defaults, else the theme's), and the 3D view's background and text (its overlay's) its
/// BACKGROUND_3D and TEXT_3D (the document's 3D colours, else the application's defaults, else
/// none: the theme's, which the 3D view follows itself, OpenRocket bug 121), set at construction
/// (the 3D view's when it is made), at every change of the document's preferences, at a change of
/// the palette, at go3D (the text) and at go2D.
///
/// The images of the design view (capturePreviewImage(), createPreviewPng(),
/// attachPreviewToDocument(), createFilePreviewPng(): the preview of a .ork save;
/// captureViewImage(): "Capture", which the design window answers with DesignViewCapture) are, of
/// a 2D view, DesignViewImage's: a hidden figure of their own, fitted, at rotation 0, with their
/// own carets (OpenRocket bug 90) and the panel's overlay; of a 3D view (Milestone 6 run 4, part
/// V3, O-M6-10), only while the panel shows that 3D view, its 3D view's frame of the moment (the
/// camera, the rotation, the outline and the carets as they show) with the 3D view's overlay
/// composited (View3DImage), at the size of the 3D view's frame, the figure holder's (times the
/// screen's device pixel ratio), before scaleForPreview(); none when another view shows or the 3D
/// view cannot capture (unavailable, failed: "Capture" then says "Failed to capture design view
/// image.", and a save holds no preview).
///
/// The mouse over the figure (the scroll pane's mouse listeners of RocketPanel), in the figure's
/// pixels; the figure tracks the mouse, so that the calipers see the moves without a button:
/// - In snap mode a press does nothing (no selection, no pan, no rotation), nor does a drag; the
///   release of a press that did not move (a click, any button) is the snap mode's
///   (CaliperManager::handleSnapModeMouseClicked()), and no component is clicked.
/// - A press of the left button on a caliper's line or handle starts its drag
///   (CaliperManager::handleMousePressed()): neither a pan nor a rotation; the drag moves the
///   line (handleMouseDragged(), Shift as held). A press of the left button on an out-of-view
///   indicator is no pan (isPressingIndicator(); a drag from it still rotates, as in Java).
/// - A move without a button sets the calipers' hover (handleSnapModeMouseMoved() in snap mode,
///   handleMouseMoved() otherwise), the cursor the hand while a line, a handle or an indicator is
///   hovered (isAnyLineHovered()); the mouse leaving the figure clears the hover and the cursor.
/// - Every release ends a caliper's drag (handleMouseReleased()) first.
/// - A left drag rotates the figure about the rocket's axis by the vertical distance from the
///   press: dragRotation() (dy / the scroll area's height * pi, modulo 2 pi, snapped with Shift),
///   unless the rotation lock is on: then it pans, as a middle or right drag always does (the
///   scroll area's pan buttons).
/// - A click (a press and its release with no drag in between) on an out-of-view indicator of the
///   calipers brings its line back into view (handleIndicatorClick()), whatever the button, and
///   no component is clicked. A click on no component clears the selection, whatever the button.
///   Otherwise, with the components there in the figure's order (RocketFigure::componentsAt(), the
///   topmost first; a click on a caliper's handle that did not move clicks them too, as in
///   Java):
///   - left: selects the first one, unless it is selected already; with Shift or Ctrl (Cmd on
///     macOS) adds the first one that is not selected, or removes the first one when all are;
///   - left, the second click of a double-click: asks for the configuration dialog
///     (editRequested()) of the first one, selected alone, when it was selected (else it is only
///     selected); with Shift or Ctrl and a selection, adds the first clicked one that is not
///     selected and asks for the dialog of it (or of the last selected one, when all are) with
///     the rest of the selection as the others of a multi-edit;
///   - right: selects the topmost one when none of them is selected (the user's decision U4:
///     OpenRocket ends on the last, the lowest), then asks for the component popup menu at the
///     mouse (componentPopupRequested());
///   - middle: nothing.
/// - The wheel scrolls (the scroll area's); the figure takes no keys.
/// The selection is the window's (setSelectionModel(): the tree's DocumentSelectionModel); what
/// the figure draws as selected is setHighlightedComponents()'s, which the window keeps up to
/// date with its design panel (DesignPanel::highlightedComponents(), which adds the components
/// below a selected assembly, as OpenRocket's DesignPanel does to its figure).
///
/// The 3D view (Milestone 6): the window's 3D host (view3D(): the GUI area figure3d's View3D,
/// OpenRocket's RocketPanel.getFigure3d(), which RocketPanel makes in its constructor when 3D is
/// enabled; its canvas comes at the first switch to 3D) exists in a panel that offers the 3D
/// views (views3DOffered(): the window's services, handed over once when the window is made,
/// setView3DServices(), whose 3D backend said View3DBackend::viewsOfferedBy() then: OpenRocket's
/// RocketFigure3d.is3dEnabled(), read once per window, O-M6-22; a panel without services offers
/// none), from makeView3D() on (a hidden child of the panel, given the 3D background colour and
/// followed by the zoom model), which the first switch to 3D calls. Only such a panel lists the 3D
/// views in its combo box. Choosing a view (applyViewTypeSelection(), RocketPanel.java:753-784;
/// designViewType(), setDesignViewType()):
/// - a 2D view: the figure's view, the numbers again, then go2D, then the rulers' unit;
/// - a 3D view: the 3D view's display mode (View3D::setRenderMode(): "3D Figure" XRAY, "3D
///   Unfinished" UNFINISHED, "3D Finished" FINISHED), then go3D, then the rulers' unit. A switch
///   between the 3D views changes only the mode: the camera, the rocket's rotation and the 3D
///   selection stay, also across visits to 2D.
/// go3D (RocketPanel.java:688-717): the calipers turned off (CaliperManager::onSwitchTo3D(): their
/// toggle disabled and unchecked, their controls hidden, updateCaliperUiState()), the pan mode's
/// toggle enabled, the figure holder showing the 3D view (the 2D figure, its rulers and their unit
/// selector hidden with it), View3D::startRendering() (inside Guard: a scene that cannot be made
/// shows the 3D view's failure panel for the window and is reported), the rotation control
/// disabled, the zoom controls on the 3D view's zoom (zoomModel(): DesignViewZoomModel; the zoom
/// is the 3D view's own, kept across visits to 2D), the focus to the 3D view's surface (its keys:
/// F). go2D (RocketPanel.java:719-751): the pan mode off and its toggle disabled, the figure holder
/// showing the 2D figure, View3D::stopRendering() (a gesture under way ends), the calipers back as
/// they were (onSwitchTo2D()), the rotation control enabled, the zoom controls on the 2D figure's
/// zoom, the colours again. When the 3D view cannot show (its backend unavailable, its surface
/// failed), its failure panel shows in the holder and the combo box stays on the 3D view.
///
/// What the 3D view shows of the design view (Milestone 6 run 4, part V2), given when makeView3D()
/// makes it and kept up to date from then on, in 2D too:
/// - the overlay (view3DOverlay(): View3DOverlay, the 3D view's HUD, a child of the 3D view above
///   its surface): the numbers' RocketInfo (DesignPhysics::info(), the 2D figure's) in the 3D text
///   colour, and the pan mode's hint while the pan mode is on (View3DOverlay::setPanModeEnabled());
///   repainted whenever the numbers are computed (DesignPhysics::updated()), the flight block
///   changes (BackgroundSimulation::overlayChanged()), "Show warnings" is toggled (the overlay's
///   RocketInfo is the one "Show warnings" sets: HUDPanel.setShowWarnings()), the text colours
///   change (updateTextColors()) and the figures are brought up to date in 3D (updateFigures());
/// - the highlight (setHighlightedComponents(): the window's tree selection with the components
///   below a selected assembly, valueChanged() and DesignPanel.highlightAssemblyChildren()'s
///   figure3d.setSelection()), by id (View3D::setHighlightedComponents()): the 3D view outlines
///   them; given again once the 3D view made its scene again after a change of the tree (queued
///   after its rebuild, and at go3D after the changes made in 2D), as the view keeps only the
///   selection of the components it drew;
/// - the carets (RocketPanel.java:930, 1535-1540): the numbers' CG, CP and length at every
///   computation (View3D::setCaretPositions(); the renderer's carets show none for a design
///   without length, Java's invalidPosition: CaretsPassState::setPositionsOfDesign()), and "Show
///   CG/CP" (View3D::setDrawCarets()), which hides the carets, never the overlay's texts;
/// - the 3D text colour (updateTextColors(): View3D::setCustomTextColor() and the overlay's
///   RocketInfo::setCustomTextColors() of DesignViewColors' TEXT_2D and TEXT_3D, set3DView() as
///   the design view shows 3D) besides the 3D background (updateBackgroundColors()).
///
/// A click on the 3D view (View3D::sceneClicked(), O-M6-20) goes through the 2D figure's click
/// rules (handleComponentMouseClick(), RocketPanel.java:580-587, 1292-1440) with the one component
/// it picked (View3DClick::componentId, found by id: a motor picks its mount): left a single click
/// or, as the second click of a double click, the configuration dialog's request; right the popup;
/// Shift or Ctrl (Cmd on macOS) for several, as the 2D figure takes them. A component that is
/// gone since (the scene is made again at the next turn of the event loop after a change of the
/// tree) makes the click do nothing. A click that picked no component: a left click with Shift or
/// Ctrl (Cmd) on nothing changes nothing (Java's Scene.updateSelection() reports no change of a
/// multi-select click on nothing, so RocketPanel hears nothing; its 3D view takes Shift and Meta
/// for one, not Ctrl: a deviation, below); any other click on nothing clears the selection
/// (handlePrimaryComponentClick() and handleComponentPopupTrigger() with nothing clicked).
/// Every click on an object of no component (a light visualizer's sun) takes
/// the 2D figure's rule for a click on nothing, whatever the modifiers: the rules get no component
/// and clear the selection (a deviation, below). After every click the 3D view's outline is the
/// highlight again (View3D::setHighlightedComponents()), also when the rules changed nothing
/// (OpenRocket bug 120).
///
/// The pan mode (RocketPanel.java:498-527, 575-665, 902-913): the toggle panViewButton() (the move
/// icon in ThemeColors' PURPLE, always shown, enabled in 3D only) turns it on and off; on, a left
/// drag on the 3D view pans (View3D::setPanModeEnabled(): its move cursor), the hint is the pan
/// mode's (RocketPanel.lbl.infoMessage.panMode) and the 3D view takes the focus; the toggle's
/// tooltip says which (RocketPanel.btn.panView.ttip, .active.ttip, in 2D .disabled2D.ttip). Escape
/// anywhere in the panel's window turns it off (snapModeEscape(), enabled in pan mode too), and so
/// does go2D.
///
/// The document and the preferences must outlive the panel; the selection model may go first.
///
/// Deviations from OpenRocket:
/// - The CP conditions of the component analysis are set on physics() by the component analysis
///   dialog (dialogs/componentanalysis/ComponentAnalysisGeneralPanel: every change of its
///   parameters, DesignPhysics::setCPTheta() and the others); Java's RocketPanel is the listener
///   of the analysis' CAParameters (onThetaChanged(), RocketPanel.java:2400-2417, and the
///   setCP*() of :1113-1166). The conditions stay after the dialog closes, as in Java. "View
///   settings" and "Capture" are asked for by signals (displaySettingsRequested(),
///   captureRequested(): figure/ cannot reach the dialogs), which the design window answers.
/// - The view combo box's separator is Qt's separator item (Java's SEPARATOR entry with its
///   SeparatorComboBoxRenderer); it cannot be chosen.
/// - The pan mode's toggle is a checkable QToolButton like the zoom buttons beside it, its move
///   icon in colour in both states as in Java; FlatLaf's purple outline of its selected state (the
///   style class panMode) is the platform style's look of a checked tool button here.
/// - The 2D figure follows the rocket also while a 3D view shows (updateFigures() brings it up to
///   date too); Java updates only the figure shown.
/// - OpenRocket bug 89: the calipers and their highlights are painted while "Show CG/CP" is off
///   too (Java hid them, still draggable).
/// - OpenRocket bug 90: a preview's and a capture's carets are placed for the image's own view at
///   rotation 0 (Java draws the live view's, placed for its view and rotation: DesignViewImage).
/// - The figure holder's height counts for a preview while the holder is visible; a panel that
///   was never shown counts as one never laid out (700 pixels), where Java reads the holder's
///   height, 0 until it is laid out (an unshown Qt widget has its minimum size).
/// - The colours follow every change of the document's preferences and of the palette. Java
///   re-reads them when the panel is made, at every colour change of its display settings dialog,
///   at its Cancel and when it closes (DisplaySettingsDialog.java:153-218, 886-901;
///   RocketPanel.java:2017-2018), and at a switch from 3D to 2D; a theme switch changes only the
///   theme's fallback colours (AbstractScaleFigure, RocketInfo), which a colour of the design's or
///   a saved default hides. So a default saved in another design's display settings reaches a view
///   without a colour of its own here at its design's next change of preferences or of the
///   palette, where Java's view keeps its colours until its own dialog closes or it comes back
///   from 3D.
/// - Escape is a shortcut of the window only in snap mode and in pan mode, so that it takes Escape
///   from no other widget of the window otherwise (Java's binding is always there and does nothing
///   outside these modes).
/// - The estimate's own deviations are BackgroundSimulation's (OpenRocket bugs 54 and 55, the
///   pause while a simulation dialog is open, the adoption of a duplicate's run).
/// - A double-click is Qt's: the platform's interval and distance, and the button's own clicks
///   only, where Java counts the clicks of every button in the 600 ms after the first
///   (CustomClickCountListener); a third quick click is a click of its own here (Java: a
///   double-click again).
/// - A click is a press and a release of the same button less than the platform's drag distance
///   apart (Java: AWT's mouseClicked, a press and a release at the same point on most platforms);
///   a caliper's drag that moved its line is no click, however short.
/// - The component popup and the configuration dialog are asked for by signals (decision O12):
///   the design window connects them to its RocketActions' popup and to
///   MainWindow::requestConfigDialog() (Java calls BasicFrame.doComponentTreePopup() and
///   ComponentConfigDialog.showDialog() with config listeners).
/// - The view combo box and the zoom combo box ignore the mouse wheel, which scrolls the ribbon
///   (a Swing JComboBox has no wheel listener).
/// - OpenRocket bug 118: the 3D view's overlay is the design view's own RocketInfo (View3DOverlay);
///   Java's 3D view paints a RocketInfo of its own, whose flight block shows "Calculating..." for
///   good.
/// - OpenRocket bug 119: a click on the 3D view hands the click rules the one component it picked;
///   Java hands them the scene's selection after Scene.updateSelection() changed it, so that a
///   Shift+click on a selected component of a multi-selection took another one out of the tree.
/// - OpenRocket bug 120: the 3D view's outline follows the tree after every click; Java's
///   Scene.updateSelection() reduced it to the component clicked inside a multi-selection that the
///   tree kept whole.
/// - The 3D view's outline is the highlight again once the view made its scene again after a
///   change of the tree, so a component that joined the tree and the highlight at once (added,
///   pasted) is outlined; Java's figure3d.setSelection() selects in the scene before its rebuild,
///   which keeps that selection, and leaves such a component unoutlined until the selection
///   changes again.
/// - A click on an object of no component (a light visualizer's sun) clears the selection,
///   whatever the modifiers, as the 2D figure's click on nothing does: the click rules get no
///   component (bug 119's fix applied to the sun), and the sun is never outlined (the outline is
///   the highlight's components). Java's Scene.updateSelection() selects the sun in the scene,
///   beside the components still selected for a multi-select left click (Shift or Meta), and the
///   selection bridge (RocketFigure3d.java:302-315) hands RocketPanel every component still
///   selected. With Shift, or the menu shortcut key (Cmd on macOS), handleSingleComponentClick()
///   finds them all selected and takes the first, clicked[0], out of the tree
///   (RocketPanel.java:1413-1420): with two or more selected one is removed, with one the
///   selection ends empty; with the Meta key on Linux and Windows, which is not the menu shortcut
///   key there, it finds clicked[0] selected and changes nothing. Its other clicks on a sun hand
///   the rules no component, which clear the tree. Where the tree's selection stays as it was
///   (nothing was selected, or that Meta click), DefaultTreeSelectionModel fires no event, so
///   valueChanged() never clears the scene's selection: the sun stays outlined (OutlinePass),
///   beside the components kept, until the selection next changes.
/// - A 3D click's multi-select modifiers on nothing are the 2D rules' Shift and Ctrl (Cmd on
///   macOS); Java's 3D view takes Shift and Meta there, which is Cmd on macOS but the Meta key on
///   Linux and Windows (there a Ctrl+click on nothing clears the selection in Java and keeps it
///   here, a Meta+click the other way round). Java's multi-select click on nothing also stays
///   pending (GLScenePanel.pendingSelectionClickEvent, which only the selection bridge takes): the
///   scene's next selection notification (Scene.setSelection() of a selection made in the tree,
///   RocketPanel.valueChanged()) hands it to the click rules with the components then selected,
///   so that a Shift (Cmd) click takes clicked[0] out of the tree again at once and a Meta click
///   on Linux and Windows changes nothing; here a click on nothing is done with when it is made.
///   Its double click is Qt's (the 2D figure's deviation above; Java counts its 3D view's
///   selection notifications within 600 ms).
class RocketPanel final : public QWidget
{
    Q_OBJECT

public:
    /// setPreferredSize(new Dimension(800, 300)).
    static constexpr QSize kPreferredSize{800, 300};
    /// The figure's least size ("wmin 300lp, hmin 100lp").
    static constexpr QSize kFigureMinimumSize{300, 100};
    /// The footer's indent ("gapleft 25").
    static constexpr int kFooterIndent = 25;
    /// The configuration combo box's least width ("wmin 100").
    static constexpr int kConfigurationMinimumWidth = 100;
    /// The separator's height relative to the ribbon's (0.7 * ribbon.getPreferredSize().height).
    static constexpr double kSeparatorHeight = 0.7;
    /// The 2D views of the view combo box, its first entries in its order
    /// (VIEW_TYPE.getAvailableViewTypes(false)): what iterates the 2D views takes them (O-M6-22).
    static constexpr std::array kViewTypes{FigureView::TOP, FigureView::SIDE, FigureView::BACK};
    /// The 3D views of the view combo box, after its separator, in its order, in a panel that
    /// offers them (VIEW_TYPE.getAvailableViewTypes(true)'s Figure3D, Unfinished and Finished).
    static constexpr std::array kViewTypes3D{DesignViewType::FIGURE_3D, DesignViewType::UNFINISHED,
                                             DesignViewType::FINISHED};

    /// The design view of @p document, its figure at the dots per inch of @p preferences and the
    /// rotation lock read from them.
    RocketPanel(OpenRocketDocument& document, Preferences& preferences, QWidget* parent);
    ~RocketPanel() override;
    RocketPanel(const RocketPanel&)            = delete;
    RocketPanel& operator=(const RocketPanel&) = delete;
    RocketPanel(RocketPanel&&)                 = delete;
    RocketPanel& operator=(RocketPanel&&)      = delete;

    /// The rotation a left drag gives (handleMouseDragged()): @p originalRotation, the figure's at
    /// the press, less the vertical distance @p dy from the press over the scroll area's
    /// @p height times pi, plus 2 pi, modulo 2 pi (Java's %, so a drag of more than twice the
    /// height downwards gives a negative angle); snapped (ViewRotationControl::snapRotation())
    /// when @p snap (Shift held).
    [[nodiscard]] static double dragRotation(double originalRotation, int dy, int height,
                                             bool snap) noexcept;

    /// The name of @p view in the view combo box (VIEW_TYPE.toString(): "Top view", "Side view",
    /// "Back view").
    [[nodiscard]] static QString viewTypeText(FigureView view);
    /// The name of @p type in the view combo box (VIEW_TYPE.toString(): the 2D views' as above,
    /// "3D Figure", "3D Unfinished", "3D Finished").
    [[nodiscard]] static QString viewTypeText(DesignViewType type);

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return *m_document; }
    /// The preferences the panel was made with.
    [[nodiscard]] const Preferences& preferences() const noexcept { return *m_preferences; }
    [[nodiscard]] RocketFigure&      figure() const noexcept { return *m_figure; }
    [[nodiscard]] ScaleScrollArea&   scrollArea() const noexcept { return *m_scrollArea; }
    /// The numbers, the carets and the overlay (extraCG, extraCP, extraText).
    [[nodiscard]] DesignPhysics& physics() const noexcept { return *m_physics; }
    /// The estimate of the flight shown in the overlay (the background simulation): its pause,
    /// its Simulations tab flag, cancelFor() for the run dialog's batch.
    [[nodiscard]] BackgroundSimulation& backgroundSimulation() const noexcept
    {
        return *m_background;
    }
    /// The executor of the estimate's runs, whose jobs belong to the panel's window (window():
    /// the design window abandons them as it closes); null (the default) for none: no estimate
    /// (BackgroundSimulation::setExecutor()). The design window gives it the application's
    /// (GuiServices::simulationExecutor()).
    void                               setSimulationExecutor(SimulationExecutor* executor);
    [[nodiscard]] ViewRotationControl& rotationControl() const noexcept { return *m_rotation; }

    /// The window's services for its 3D view (the class comment), handed over once, when the window
    /// is made (WindowManager): the panel asks their 3D backend whether it offers the 3D views
    /// (View3DBackend::viewsOfferedBy()) now, and never again.
    /// @throws BugError when the services were handed over already.
    void setView3DServices(const GuiServices& services);
    /// Whether the panel offers the 3D views: the answer of setView3DServices()' backend (false
    /// without services). The view combo box lists the 3D views (a separator, then kViewTypes3D)
    /// from setView3DServices() on when it does.
    [[nodiscard]] bool views3DOffered() const noexcept { return m_views3DOffered; }
    /// The window's 3D view once makeView3D() made it, else null.
    [[nodiscard]] View3D* view3D() const noexcept { return m_view3D; }
    /// The 3D view's overlay ("hudPanel": View3DOverlay, the design view's numbers in the 3D text
    /// colour and the pan mode's hint; the class comment), made with the 3D view by makeView3D(),
    /// else null.
    [[nodiscard]] View3DOverlay* view3DOverlay() const noexcept { return m_overlay; }
    /// The window's 3D view ("figure3d"), made at the first call: a hidden child of the panel over
    /// its document and the services of setView3DServices(), in no layout until the first switch
    /// to 3D takes it into the figure holder; its background the design's 3D background
    /// (updateBackgroundColors()), its text colour the design's 3D text colour
    /// (updateTextColors()), its zoom the zoom model's in 3D (DesignViewZoomModel::setView3D()),
    /// with its overlay (view3DOverlay()), the highlight, the carets and "Show CG/CP", its clicks
    /// taken through the click rules (the class comment).
    /// @throws BugError when the panel offers no 3D view (views3DOffered() false).
    View3D& makeView3D();
    /// The figure holder ("figureHolder", Java's figureHolder with its CardLayout): the 2D figure's
    /// scroll area, and the 3D view from the first switch to 3D; it shows the one of the view
    /// shown.
    [[nodiscard]] QStackedWidget& figureHolder() const noexcept { return *m_figureHolder; }
    /// The pan mode's toggle ("panViewButton", Java's panViewButton): see the class comment.
    [[nodiscard]] QToolButton& panViewButton() const noexcept { return *m_panView; }
    /// Whether the pan mode is on (isPanViewModeActive(): the toggle is down).
    [[nodiscard]] bool isPanViewModeActive() const noexcept;
    /// The zoom the ribbon's zoom controls drive: the 2D figure's in 2D, the 3D view's in 3D.
    [[nodiscard]] DesignViewZoomModel& zoomModel() const noexcept { return *m_zoomModel; }
    /// The view combo box ("viewSelector").
    [[nodiscard]] QComboBox&     viewSelector() const noexcept { return *m_viewSelector; }
    [[nodiscard]] ScaleSelector& scaleSelector() const noexcept { return *m_scaleSelector; }
    /// "Show CG/CP" ("showCGCP").
    [[nodiscard]] QCheckBox&             showCgCpCheckBox() const noexcept { return *m_showCgCp; }
    [[nodiscard]] StageSelector&         stageSelector() const noexcept { return *m_stages; }
    [[nodiscard]] ConfigurationComboBox& configurationSelector() const noexcept
    {
        return *m_configurations;
    }
    /// The hint in the footer ("infoMessage").
    [[nodiscard]] QLabel& infoMessage() const noexcept { return *m_infoMessage; }
    /// "View settings" ("configureDisplayButton").
    [[nodiscard]] QPushButton& configureDisplayButton() const noexcept
    {
        return *m_configureDisplay;
    }
    /// "Capture" ("screenshotButton").
    [[nodiscard]] QPushButton& screenshotButton() const noexcept { return *m_screenshot; }
    /// The calipers of the figure.
    [[nodiscard]] CaliperManager& calipers() const noexcept { return *m_calipers; }
    /// "Calipers" ("showCalipersButton").
    [[nodiscard]] ThemedToggleButton& showCalipersButton() const noexcept
    {
        return *m_showCalipers;
    }
    /// The calipers' controls ("caliperRibbonPanel"), shown while the calipers are on.
    [[nodiscard]] CaliperRibbonPanel& caliperRibbonPanel() const noexcept
    {
        return *m_caliperRibbon;
    }
    /// Escape, which leaves snap mode and pan mode ("exitTransientRocketPanelMode"; enabled in snap
    /// mode and in pan mode only).
    [[nodiscard]] QShortcut& snapModeEscape() const noexcept { return *m_snapEscape; }
    /// "Show warnings" ("showWarnings").
    [[nodiscard]] QCheckBox& showWarningsCheckBox() const noexcept { return *m_showWarnings; }
    [[nodiscard]] SingleRowScrollArea& ribbonScrollArea() const noexcept { return *m_ribbonScroll; }
    [[nodiscard]] SingleRowScrollArea& footerScrollArea() const noexcept { return *m_footerScroll; }
    [[nodiscard]] RulerUnitSelector&   rulerUnitSelector() const noexcept { return *m_rulerUnit; }

    /// The 2D figure's view: the view shown in 2D, the last 2D view shown while a 3D view shows
    /// (designViewType() is the view shown).
    [[nodiscard]] FigureView viewType() const noexcept;
    /// Shows @p view (setViewType()): through the view combo box, as the user's choice is made.
    void setViewType(FigureView view);
    /// The view shown (getCurrentViewType()).
    [[nodiscard]] DesignViewType designViewType() const noexcept { return m_currentViewType; }
    /// Shows @p type (setViewType(VIEW_TYPE)): through the view combo box, as the user's choice is
    /// made; a 3D view in a panel that does not offer them shows the side view (Java's
    /// getDefaultViewType()).
    void setDesignViewType(DesignViewType type);
    /// Whether a 3D view shows (Java's is3d).
    [[nodiscard]] bool is3D() const noexcept { return m_is3D; }

    /// The window's component selection, which the clicks change (setSelectionModel()); null
    /// (the default) for none: a click then changes nothing.
    void                                  setSelectionModel(DocumentSelectionModel* selection);
    [[nodiscard]] DocumentSelectionModel* selectionModel() const noexcept
    {
        return m_selection.data();
    }
    /// The components the figure draws as selected (RocketFigure::setSelection(); only their ids
    /// are kept), and the 3D view outlines (View3D::setHighlightedComponents(), given to a 3D view
    /// made later too): valueChanged()'s figure.setSelection() and figure3d.setSelection().
    void setHighlightedComponents(std::span<RocketComponent* const> components);

    /// Computes the numbers again and repaints (updateExtras()): after a change that fires no
    /// event of the rocket, such as the preferences' default Mach number.
    void updateExtras();
    /// Brings the figure up to date (updateFigures()): the 2D figure, and the 3D view while it
    /// shows (View3D::updateFigure(), and its overlay repainted).
    void updateFigures();
    /// The rulers' unit to the default length unit (updateRulers(): after the preferences).
    void updateRulers();
    /// The figure's background to DesignViewColors' BACKGROUND_2D (updateBackgroundColors(): the
    /// document's, else the application's default, else the theme's) and repaints, and the 3D
    /// view's, once made, to its BACKGROUND_3D (View3D::setCustomBackgroundColor(): the document's,
    /// else the application's default, else none, the theme's). The design window calls it after
    /// the display settings dialog, whose "Save as Default" changes an application default (which
    /// tells of no change); a change of the document's preferences calls it itself.
    void updateBackgroundColors();
    /// The overlay's texts to DesignViewColors' TEXT_2D and TEXT_3D (updateTextColors():
    /// RocketInfo::setCustomTextColors(), and View3D::setCustomTextColor() of the 3D one once the
    /// 3D view is made; an invalid colour for the theme's), the overlay painted as over the view
    /// shown (RocketInfo::set3DView() of is3D()), and repaints the 2D figure and the 3D view's
    /// overlay.
    void updateTextColors();

    /// The image of the design in @p view for a preview (capturePreviewImage(), its 2D part): the
    /// DesignViewImage of @p view fitted to @p targetWidth by DesignViewImage::renderHeight() of
    /// the figure holder's height (figureHolder(), while it is visible, also while it shows the
    /// 3D view; else none: a panel that was never shown counts as 700 pixels high), @p minHeight
    /// and @p maxHeight, then DesignViewImage::scaleForPreview(). In 2D it is targetWidth wide
    /// and renderHeight() high unless the design's content needs more room. A null image only
    /// when Qt cannot make an image that large.
    [[nodiscard]] QImage capturePreviewImage(FigureView view, int targetWidth, int minHeight,
                                             int maxHeight);
    /// The image of the design in @p type for a preview (capturePreviewImage()): of a 2D view,
    /// capturePreviewImage() of its FigureView above; of a 3D view (create3DPreviewFigure()), only
    /// while the panel shows that view (designViewType() is @p type, in a panel that offers the 3D
    /// views), the 3D view's frame with its overlay (View3DImage::capture(): at the frame's size),
    /// then DesignViewImage::scaleForPreview(); a null image when another view shows and when the
    /// 3D view cannot capture (not live: unavailable, failed; its surface's capture failed).
    [[nodiscard]] QImage capturePreviewImage(DesignViewType type, int targetWidth, int minHeight,
                                             int maxHeight);
    /// capturePreviewImage() as a PNG file's bytes (createPreviewPng(),
    /// DesignViewImage::pngBytes()); nullopt when the image is null or Qt cannot encode it (Java
    /// throws an UncheckedIOException for a failed encoding).
    [[nodiscard]] std::optional<std::vector<std::byte>> createPreviewPng(FigureView view,
                                                                         int        targetWidth,
                                                                         int        minHeight,
                                                                         int        maxHeight);
    /// createPreviewPng() of the view @p type (capturePreviewImage(DesignViewType, ...)); nullopt
    /// for a null image (a 3D view that does not show or cannot capture).
    [[nodiscard]] std::optional<std::vector<std::byte>> createPreviewPng(DesignViewType type,
                                                                         int            targetWidth,
                                                                         int            minHeight,
                                                                         int            maxHeight);
    /// Sets createPreviewPng() as the preview image of @p document's default storage options and
    /// returns true (attachPreviewToDocument()); clears it and returns false when there is no PNG
    /// or it is empty.
    bool attachPreviewToDocument(OpenRocketDocument& document, FigureView view, int targetWidth,
                                 int minHeight, int maxHeight);
    /// attachPreviewToDocument() of the view @p type (createPreviewPng(DesignViewType, ...)).
    bool attachPreviewToDocument(OpenRocketDocument& document, DesignViewType type, int targetWidth,
                                 int minHeight, int maxHeight);
    /// The preview a .ork save holds (BasicFrame.generatePreviewImage() for this panel, the
    /// window's): createPreviewPng() of the view the preference FilePreviewViewType names
    /// (DesignViewImage::filePreviewViewType(): the side view when unset or unknown), at
    /// DesignViewImage::kPreviewWidth by kPreviewMinHeight to kPreviewMaxHeight; nullopt when
    /// createPreviewPng() gives none: for a 3D view's name unless the panel shows that 3D view and
    /// it can capture.
    [[nodiscard]] std::optional<std::vector<std::byte>> createFilePreviewPng();
    /// The capture of the design view (captureViewScreenshot()): capturePreviewImage() of the view
    /// shown (designViewType()), as wide as the figure holder (the scroll area with its rulers, or
    /// the 3D view) and exactly as high (its height as the minimum and the maximum). Of a 2D view:
    /// fitted, at rotation 0, with the carets whatever "Show CG/CP" says and without the calipers
    /// (a re-render, as in Java); of a 3D view: its frame as it shows, with its overlay. A null
    /// image when the 3D view cannot capture.
    [[nodiscard]] QImage captureViewImage();

    [[nodiscard]] QSize sizeHint() const override;
    /// The layout's least size without the height the ribbon's and the footer's scroll bars take
    /// while they show (SingleRowScrollArea::horizontalScrollBarSpace()): so the window's least
    /// size does not change when a row starts or stops scrolling. A row's scroll bar is decided
    /// when the panel is first laid out, as its window shows (the footer scrolls in a window too
    /// narrow for it); a least size that changes then reaches the platform window, which the
    /// offscreen platform cannot take ("This plugin does not support propagateSizeHints()").
    /// At the window's least height a scrolling row takes its room from the figure.
    [[nodiscard]] QSize minimumSizeHint() const override;

    /// The mouse over the figure, the wheel over the combo boxes of the ribbon.
    bool eventFilter(QObject* watched, QEvent* event) override;

Q_SIGNALS:
    /// The component popup menu is asked for at @p globalPosition (a right-click on a component,
    /// after the selection: BasicFrame.doComponentTreePopup()).
    void componentPopupRequested(const QPoint& globalPosition);
    /// The configuration dialog of @p component is asked for, with @p others, the other selected
    /// components of a multi-edit (none for the component alone). The pointers are valid during
    /// the emission only: connect directly.
    void editRequested(QtRocket::RocketComponent*                     component,
                       const std::vector<QtRocket::RocketComponent*>& others);
    /// "View settings" was clicked: the design view display settings are asked for
    /// (showDisplaySettingsDialog()).
    void displaySettingsRequested();
    /// "Capture" was clicked: the capture of the design view is asked for
    /// (showCaptureDesignViewDialog()).
    void captureRequested();

protected:
    /// A new palette: the colours again (the theme's may have changed).
    void changeEvent(QEvent* event) override;

private:
    /// A press of a mouse button on the figure, until its release.
    struct Press
    {
        Qt::MouseButton button = Qt::NoButton;
        /// Where it was pressed, in the viewport's coordinates (Java's mousePressedLoc).
        QPoint viewportPosition;
        /// Whether it is the second press of a double-click.
        bool doubleClick = false;
        /// Whether the mouse moved beyond the drag distance since, or a caliper's drag moved with
        /// it at all: then it is no click.
        bool moved = false;
        /// Whether the press rotates the figure (dragRotating), and the rotation it started at.
        bool   rotating         = false;
        double originalRotation = 0.0;
        /// Whether the calipers took the press (snap mode, a line's drag, an out-of-view
        /// indicator): the scroll area gets none of it.
        bool calipers = false;
    };

    /// Makes the ribbon's controls in @p layout.
    void makeRibbon(QWidget& ribbon, QGridLayout& layout);
    /// Makes the footer's controls in @p footer.
    void makeFooter(QWidget& footer);
    /// The view combo box's choice of the item at @p index (the model's setSelectedItem(): the
    /// separator is no choice, the others applyViewTypeSelection()).
    void viewTypeChosen(int index);
    /// The index of @p type in the view combo box (-1 when it does not list it).
    [[nodiscard]] int viewIndexOf(DesignViewType type) const;
    /// applyViewTypeSelection() (the class comment).
    void applyViewTypeSelection(DesignViewType type);
    /// go3D() and go2D() (the class comment).
    void go3D();
    void go2D();
    /// setPanViewModeActive(): the toggle down or up, then updatePanViewUiState().
    void setPanViewModeActive(bool active);
    /// updatePanViewUiState(): the toggle's tooltip, the 3D view's pan mode, the cursor, the hint,
    /// Escape, and the focus when it turned on.
    void updatePanViewUiState();
    /// updatePanViewButtonAvailability(): the toggle enabled in 3D only, its tooltip.
    void updatePanViewButtonAvailability();
    /// updatePanViewButtonTooltip(): the toggle's tooltip for the pan mode on (@p active) or off.
    void updatePanViewButtonTooltip(bool active);
    /// refreshInfoMessage(): the hint, the pan mode's or the calipers'.
    void refreshInfoMessage();
    /// Escape enabled in snap mode and in pan mode.
    void updateEscapeShortcut();
    /// The focus to the 3D view's surface (figure3d.requestFocusInWindow()), when it has one.
    void focus3DView();
    /// The rotation lock changed: a left drag pans or rotates.
    void updatePanButtons();
    /// "Calipers" and the calipers' controls to the manager's state (updateCaliperUiState()).
    void updateCaliperUiState();
    /// Snap mode began (@p active) or ended: Escape, and the focus for it.
    void snapModeChanged(bool active);
    /// The figure's cursor (getViewportCursor()): the move cursor in pan mode, the hand while a
    /// caliper is hovered in 2D.
    void updateCursor();

    /// The figure's mouse events; true when the event was taken.
    bool figureMouseEvent(QEvent& event);
    bool figurePressed(QMouseEvent& event);
    bool figureMoved(QMouseEvent& event);
    bool figureReleased(QMouseEvent& event);
    /// Where @p event happened in the viewport's coordinates.
    [[nodiscard]] QPoint viewportPosition(const QMouseEvent& event) const;

    /// A click of @p button at @p pixel of the figure (handleMouseClick()); @p clickCount 2 for
    /// the second click of a double-click.
    void click(Qt::MouseButton button, int clickCount, Qt::KeyboardModifiers modifiers,
               QPointF pixel, QPoint globalPosition);
    /// handleSingleComponentClick().
    void singleClick(const std::vector<RocketComponent*>& clicked, bool multiple);
    /// handleDoubleComponentClick().
    void doubleClick(const std::vector<RocketComponent*>& clicked, bool multiple);
    /// handleComponentPopupTrigger(), with the decision U4.
    void popupClick(const std::vector<RocketComponent*>& clicked, QPoint globalPosition);
    /// handleComponentMouseClick(): @p clicked (not empty, the topmost first) clicked with
    /// @p button, the second click of a double-click when @p clickCount is 2.
    void componentClicked(const std::vector<RocketComponent*>& clicked, Qt::MouseButton button,
                          int clickCount, Qt::KeyboardModifiers modifiers, QPoint globalPosition);
    /// A click on the 3D view (the class comment): the click rules with the component it picked,
    /// then the 3D view's outline the highlight again.
    void sceneClicked(const View3DClick& click);
    /// The numbers were computed: the 3D view's carets and its overlay follow.
    void physicsUpdated();
    /// The 3D view's carets at the numbers' CG, CP and length (updateExtras()'s
    /// figure3d.setCaretPositions()), once the 3D view is made.
    void updateCarets3D();
    /// The 3D view's overlay repainted, once it is made.
    void invalidateOverlay();
    /// The highlight to the 3D view again (after its scene was made again).
    void reapplyHighlight();

    OpenRocketDocument*              m_document;
    Preferences*                     m_preferences;
    RocketFigure*                    m_figure{nullptr};
    ScaleScrollArea*                 m_scrollArea{nullptr};
    RulerUnitSelector*               m_rulerUnit{nullptr};
    DesignPhysics*                   m_physics{nullptr};
    ViewRotationControl*             m_rotation{nullptr};
    BackgroundSimulation*            m_background{nullptr};
    CaliperManager*                  m_calipers{nullptr};
    QComboBox*                       m_viewSelector{nullptr};
    DesignViewZoomModel*             m_zoomModel{nullptr};
    ScaleSelector*                   m_scaleSelector{nullptr};
    QToolButton*                     m_panView{nullptr};
    QCheckBox*                       m_showCgCp{nullptr};
    ThemedToggleButton*              m_showCalipers{nullptr};
    CaliperRibbonPanel*              m_caliperRibbon{nullptr};
    StageSelector*                   m_stages{nullptr};
    ConfigurationComboBox*           m_configurations{nullptr};
    QLabel*                          m_infoMessage{nullptr};
    QPushButton*                     m_configureDisplay{nullptr};
    QPushButton*                     m_screenshot{nullptr};
    QCheckBox*                       m_showWarnings{nullptr};
    QShortcut*                       m_snapEscape{nullptr};
    SingleRowScrollArea*             m_ribbonScroll{nullptr};
    SingleRowScrollArea*             m_footerScroll{nullptr};
    QStackedWidget*                  m_figureHolder{nullptr};
    QPointer<DocumentSelectionModel> m_selection;
    Press                            m_press;
    /// The window's services for the 3D view (setView3DServices()), and what their backend said.
    std::optional<GuiServices> m_view3DServices;
    bool                       m_views3DOffered{false};
    View3D*                    m_view3D{nullptr};
    View3DOverlay*             m_overlay{nullptr};
    /// The highlight's components (setHighlightedComponents()), by id: the 3D view's outline.
    std::vector<Uuid> m_highlightedIds;
    /// Whether reapplyHighlight() is queued after the 3D view's rebuild.
    bool m_highlightQueued{false};
    /// The view shown (currentViewType) and whether it is a 3D one (is3d).
    DesignViewType m_currentViewType{kDefaultDesignViewType};
    bool           m_is3D{false};
    /// The document's preferences' changes: the colours.
    Signal<>::ScopedConnection m_documentPreferencesConnection;
};

}  // namespace QtRocket::Gui
