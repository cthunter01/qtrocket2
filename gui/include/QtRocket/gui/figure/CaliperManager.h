#pragma once

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QTransform>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapSearch.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/CaliperLine.h"
#include "QtRocket/gui/figure/HorizontalCaliperLine.h"
#include "QtRocket/gui/figure/SnapModeInfo.h"
#include "QtRocket/gui/figure/SnapTargetHighlight.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Gui
{

class DesignPhysics;
class DoubleBinding;
class RocketFigure;

/// The design view's calipers (OpenRocket's CaliperManager, swing gui/scalefigure/caliper/): two
/// lines over the rocket figure that measure the distance between them, their state, their hit
/// tests and drags, and the snap mode, which puts a caliper on a feature of the rocket's geometry
/// (CaliperSnapRegistry's targets). One manager belongs to a RocketFigure and its DesignPhysics
/// (a RocketPanel's: part F3 makes it, routes the figure's mouse events to it and shows its
/// ribbon and footer hints).
///
/// State (Java's fields): disabled at first, VERTICAL, Snap on (setSnapEnabled()). VERTICAL
/// calipers are the vertical lines caliperLine(1) and caliperLine(2) at positions in metres along
/// the figure's x (the rocket's x in the side and top views, z in the back view); HORIZONTAL ones
/// the horizontal lines horizontalCaliperLine(1) and (2) at the figure's y. Each mode has its own
/// distance, |position 2 - position 1|, in a DoubleBinding of its own value in the LENGTH unit
/// group (distanceBinding(); its own current unit, which the ribbon's unit selector shows and
/// sets: setUnitSelector() makes the selector follow the mode, as Java's setMode() does). The
/// side and top views share one set of the four positions, the back view has its own: the
/// manager follows the figure's view (ScaleFigure::changed()), keeps the positions of the view
/// they belong to and loads those of the new one (Java's saveCurrentCaliperState() and
/// loadCaliperStateForView(), which RocketPanel calls around a view switch). A set that holds NaN
/// (none yet) is initialised from the rocket's selected configuration's bounding box at that
/// moment (initializeCaliperPositions()): in the side and top views the vertical lines at 15 %
/// and 85 % of its length from its front, the horizontal ones at +-span.y / 2 (line 1 above);
/// without components (a span of no length, or the empty box from 0 to 1 m) 0 and 0.2 m and
/// +-0.05 m; in the back view the vertical lines at +-span.y / 2 and the horizontal ones at
/// +-span.z / 2 (Java swaps the axes so, kept), +-0.1 m without components. The constructor loads
/// the figure's view, so that the side positions come from the rocket as it is when the design
/// view opens (Java's RocketPanel.addExtras()).
///
/// The figure (Java's RocketPanel.updateCaliperElements(), done here): while enabled, the mode's
/// two lines are relative top extras of the figure (line 1, then 2; the active snap caliper drawn
/// translucent), then, in snap mode, the highlight of the target under the mouse
/// (hoveredSnapTarget()), then the highlight of the target a drag snapped to
/// (shiftDragSnappedTarget()). The information overlay (the DesignPhysics' RocketInfo, an absolute
/// extra) gives way to snapModeInfo() in snap mode and to nothing while a line is dragged
/// (overlay()). Every change repaints the figure and emits changed().
///
/// The mouse, in the figure's pixels (RocketPanel's scroll pane listener calls these; see each):
/// a press of the left button on a line or its handle (caliper 1 tested first) starts a drag
/// (handleMousePressed()); a drag moves the line to the mouse's x (y for a horizontal line)
/// with no grab offset, snapped, with Snap on or Shift held, to the nearest target by the
/// distance in the moved direction alone, strictly within kShiftDragSnapPixelTolerance pixels
/// (not scaled by the resolution), the first of equally near ones in tree order
/// (handleMouseDragged()); a release ends it. A move without a button sets the hover flags of the
/// lines and their out-of-view indicators (handleMouseMoved(); isAnyLineHovered(): the hand
/// cursor), the mouse leaving the figure clears them. A click on an out-of-view indicator brings
/// its line back into view (handleIndicatorClick()). In snap mode (enterSnapMode(), for one
/// caliper) presses and drags do nothing, a move highlights the target nearest to the mouse in
/// the view plane strictly within kSnapPixelTolerance pixels and a click puts the caliper there,
/// or on empty space only leaves snap mode (handleSnapModeMouseMoved(),
/// handleSnapModeMouseClicked()). Snap mode also ends with exitSnapMode() (Escape), a mode switch,
/// turning the calipers off and any change of the rocket; a change of the figure (rotation, zoom,
/// view) and a new computation of the CG and CP compute its targets again.
///
/// The snap targets are CaliperSnapRegistry::figureSnapTargets() of the figure's rocket's selected
/// configuration in the figure's view and rotation for the current mode, with the CG and the CP
/// where the DesignPhysics' carets stand (DesignPhysics::caretPositions(): none in the back view
/// or without length). They are values that hold their component's id: a target kept during a
/// drag or a hover stays valid whatever happens to the rocket.
///
/// The footer's hint (Java's info message keys, set as Java sets them: infoMessage(),
/// infoMessageText()): DEFAULT while the calipers are off, CALIPER_SNAP (Snap on) or
/// CALIPER_DRAGGING (Snap off) while they are on, CALIPER_DRAGGING_SNAP or CALIPER_DRAGGING while a
/// line is dragged, SNAP_MODE in snap mode.
///
/// The figure and the physics must belong together (physics.figure() is the figure); the
/// manager must not be a child of its figure (BugError, as DesignPhysics), and it does nothing
/// with a figure that is gone. The rocket must outlive the manager's use of it (a document's
/// rocket outlives its design view).
///
/// Deviations from OpenRocket:
/// - OpenRocket bug 88: turning the calipers off (setEnabled(false)) leaves snap mode; Java's
///   kept it, so that the overlay showed the snap instruction instead of the information, the
///   figure ignored presses and the next click was taken by snap mode.
/// - Ties between targets equally near go to the first in tree order (CaliperSnapRegistry); Java's
///   to the order of a HashMap.
/// - Turning the calipers off also ends a drag that is under way (Java's drag went on with the
///   calipers off, unseen; a drag holds the mouse, so only the keyboard could reach the toggle).
/// - The manager follows the figure's view itself, where Java's RocketPanel saves the positions
///   before a view switch and loads them after (the same positions: Java saves them at every
///   change too).
/// - The drag label is in the current distance binding's unit (the unit selector's, when one is
///   set: they are the same unit, as in Java).
/// - The debug switch alwaysShowSnapTargets (Java's setAlwaysShowSnapTargets()) is not ported.
///
/// The 3D views (Milestone 6): the design view turns the calipers off while it shows a 3D view and
/// back on when it returns to 2D if they were on (onSwitchTo3D(), onSwitchTo2D()); the positions
/// stay those of the 2D figure's view, which the 3D view does not change.
class CaliperManager final : public QObject
{
    Q_OBJECT

public:
    /// The footer's hints (Java's info message keys RocketPanel.lbl.infoMessage...).
    enum class InfoMessage
    {
        DEFAULT,                ///< RocketPanel.lbl.infoMessage
        CALIPER_DRAGGING,       ///< RocketPanel.lbl.infoMessage.caliperDragging
        CALIPER_SNAP,           ///< RocketPanel.lbl.infoMessage.caliperSnap
        CALIPER_DRAGGING_SNAP,  ///< RocketPanel.lbl.infoMessage.caliperDraggingSnap
        SNAP_MODE,              ///< RocketPanel.lbl.infoMessage.snapMode
    };

    /// What the figure's absolute extras show in place of the information overlay.
    enum class Overlay
    {
        ROCKET_INFO,     ///< The DesignPhysics' RocketInfo (as DesignPhysics added it).
        SNAP_MODE_INFO,  ///< snapModeInfo(), in snap mode.
        NONE,            ///< Nothing, while a line is dragged.
    };

    /// The tolerances of the searches, in pixels (SNAP_PIXEL_TOLERANCE,
    /// SHIFT_DRAG_SNAP_PIXEL_TOLERANCE): CaliperSnapSearch's.
    static constexpr double kSnapPixelTolerance = CaliperSnapSearch::kSnapPixelTolerance;
    static constexpr double kShiftDragSnapPixelTolerance =
        CaliperSnapSearch::kShiftDragSnapPixelTolerance;
    /// The share of the visible extent a line brought back into view keeps from the edge
    /// (moveCaliperLineIntoView()).
    static constexpr double kIntoViewMargin = 0.05;

    /// The calipers of @p figure, whose CG and CP @p physics computes (both must outlive the
    /// manager's use of them; the figure may go first), disabled, their positions loaded for the
    /// figure's view.
    /// @throws BugError when @p physics is not @p figure's or @p parent is @p figure or one of
    ///         its descendants
    CaliperManager(RocketFigure& figure, DesignPhysics& physics, QObject* parent = nullptr);
    /// Takes the lines and highlights back from the figure and gives it its overlay back, if the
    /// figure still exists.
    ~CaliperManager() override;

    CaliperManager(const CaliperManager&)            = delete;
    CaliperManager& operator=(const CaliperManager&) = delete;
    CaliperManager(CaliperManager&&)                 = delete;
    CaliperManager& operator=(CaliperManager&&)      = delete;

    // ------------------------------------------------------------------------------ the tool

    /// Whether the calipers are shown (isEnabled(); false at first).
    [[nodiscard]] bool isEnabled() const noexcept { return m_enabled; }
    /// Shows or hides the calipers (setEnabled()): positions still NaN in the current mode are
    /// initialised first; turning them off leaves snap mode (OpenRocket bug 88) and ends a drag.
    /// The hint follows (DEFAULT, CALIPER_SNAP or CALIPER_DRAGGING).
    void setEnabled(bool enabled);

    /// VERTICAL or HORIZONTAL (getMode(); VERTICAL at first).
    [[nodiscard]] CaliperMode mode() const noexcept { return m_mode; }
    /// Switches to @p mode (setMode()): nothing when it is the mode already or BOTH (Java ignores
    /// it); leaves snap mode, gives the unit selector the mode's distance binding.
    void setMode(CaliperMode mode);

    /// Whether a drag snaps without Shift held (isSnapEnabled(); true at first).
    [[nodiscard]] bool isSnapEnabled() const noexcept { return m_snapEnabled; }
    /// Turns drag snapping on or off (setSnapEnabled()); the hint follows.
    void setSnapEnabled(bool snapEnabled);

    /// The design view switches to a 3D view (onSwitchTo3D(), CaliperManager.java:892-899): the
    /// positions saved for the 2D figure's view, whether the calipers are on remembered, and they
    /// are turned off (setEnabled(false): snap mode and a drag end too).
    void onSwitchTo3D();
    /// The design view switches back to a 2D view (onSwitchTo2D(), CaliperManager.java:901-908):
    /// the calipers turned on again (setEnabled(true)) when they were on before onSwitchTo3D(), and
    /// that forgotten.
    void onSwitchTo2D();
    /// Whether the calipers were on when the design view last switched to 3D and have not been
    /// turned on again by onSwitchTo2D() (Java's wasEnabledBefore3d; false at first).
    [[nodiscard]] bool wasEnabledBefore3D() const noexcept { return m_wasEnabledBefore3D; }

    // ------------------------------------------------------------------------ the distances

    /// The distance of the calipers of @p mode (VERTICAL: the vertical lines; any other mode the
    /// horizontal ones): a binding of its own value, 0 until the positions are set, in the LENGTH
    /// units (Java's distanceModel and horizontalDistanceModel).
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& distanceBinding(CaliperMode mode) const
    {
        return mode == CaliperMode::VERTICAL ? m_verticalDistance : m_horizontalDistance;
    }
    /// distanceBinding(mode()) (getCurrentDistanceModel()).
    [[nodiscard]] const std::shared_ptr<DoubleBinding>& currentDistanceBinding() const
    {
        return distanceBinding(m_mode);
    }

    /// The ribbon's unit selector (an observer; null for none): it is given
    /// currentDistanceBinding() now and the other binding at every mode switch (Java's
    /// getUnitSelector(), whose model setMode() switches).
    void                        setUnitSelector(UnitSelector* selector);
    [[nodiscard]] UnitSelector* unitSelector() const noexcept { return m_unitSelector.data(); }

    // ------------------------------------------------------------------------ the positions

    /// The position of caliper @p caliperNumber (1 or 2) of the current mode in metres
    /// (getCaliperPosition()).
    /// @throws BugError for another number
    [[nodiscard]] double caliperPosition(int caliperNumber) const;
    /// Moves caliper @p caliperNumber (1 or 2) of the current mode to @p value metres
    /// (setCaliperPosition(): the position popup); nothing for NaN. The distance follows.
    /// @throws BugError for another number
    void setCaliperPosition(int caliperNumber, double value);

    /// The lines (getCaliper1Line() ...), @p caliperNumber 1 or 2.
    /// @throws BugError for another number
    [[nodiscard]] const CaliperLine&           caliperLine(int caliperNumber) const;
    [[nodiscard]] const HorizontalCaliperLine& horizontalCaliperLine(int caliperNumber) const;

    /// The figure's metres to its pixels now (getModelToScreenTransform(): translate(origin) *
    /// scale(s, -s) of the figure's origin and absolute scale); the identity without a figure.
    [[nodiscard]] QTransform modelToScreenTransform() const;
    /// The model point under the figure's pixel @p pixel (RocketFigure.screenToModel(), Java's
    /// inverse of that transform, to the last bit: ((x - origin x) / s, (y - origin y) / -s));
    /// NaN without a figure.
    [[nodiscard]] Point2D screenToModel(QPointF pixel) const;

    // ------------------------------------------------------------------------------ the mouse

    /// A press of the left button at @p pixel (handleMousePressed()): when the calipers are on and
    /// the pixel hits a line of the mode or its handle (CaliperLine::isHandleOrLineHit(), caliper
    /// 1 first), that line's drag starts (hint CALIPER_DRAGGING_SNAP or CALIPER_DRAGGING) and the
    /// result is true: the press is the calipers' (no pan, no rotation).
    bool handleMousePressed(QPointF pixel);
    /// A move with the button held to @p pixel, Shift held when @p shiftDown
    /// (handleMouseDragged()): moves the dragged line (see the class comment) and shows its
    /// position in the current distance binding's unit under its handle ("10 cm"); the target it
    /// snapped to is shiftDragSnappedTarget(). False, with nothing done, while no line is dragged
    /// or the calipers are off.
    bool handleMouseDragged(QPointF pixel, bool shiftDown);
    /// The release (handleMouseReleased()): ends a drag, clears the drag labels and the snapped
    /// target, and the hint follows.
    void handleMouseReleased();
    /// Whether a line is being dragged (isDragging()).
    [[nodiscard]] bool isDragging() const noexcept { return m_dragging.has_value(); }
    /// A move without a button to @p pixel outside snap mode (handleMouseMoved()): the hover
    /// flags of the mode's lines and of their out-of-view indicators; repaints when one changed.
    /// Nothing while the calipers are off.
    void handleMouseMoved(QPointF pixel);
    /// The mouse left the figure (handleMouseExited()): clears the mode's hover flags.
    void handleMouseExited();
    /// Whether @p pixel hits an out-of-view indicator of the mode (isPressingIndicator()): a
    /// press there is no pan; its click is handleIndicatorClick()'s. False while off.
    [[nodiscard]] bool isPressingIndicator(QPointF pixel) const;
    /// Whether a line, a handle or an indicator of the mode is hovered (isAnyLineHovered()): the
    /// figure's cursor is the hand then.
    [[nodiscard]] bool isAnyLineHovered() const noexcept;
    /// The caliper (1 or 2) whose handle is at @p pixel, 0 for none or while off
    /// (getHandleClickedAt()).
    [[nodiscard]] int handleClickedAt(QPointF pixel) const;
    /// A click at @p pixel outside snap mode (the calipers' part of RocketPanel.handleMouseClick(),
    /// before its component click): when the calipers are on and the pixel hits the out-of-view
    /// indicator of a line of the mode (caliper 1 first), the line comes back into view
    /// (moveCaliperLineIntoView()) and the result is true: the click is the calipers'.
    bool handleIndicatorClick(QPointF pixel);
    /// Brings caliper @p caliperNumber (1 or 2) of the mode back into the figure's visible
    /// rectangle (moveCaliperLineIntoView()): kIntoViewMargin of the visible extent from the edge
    /// nearer to its position, or, when its sibling is in view less than that margin from that
    /// spot, one margin from the sibling on its inner side. Nothing while off.
    /// @throws BugError for another number
    void moveCaliperLineIntoView(int caliperNumber);

    // ------------------------------------------------------------------------------ snap mode

    /// Enters snap mode for caliper @p caliperNumber (enterSnapMode(), the position popup's
    /// toggle): the targets are computed, the hint is SNAP_MODE, the overlay snapModeInfo();
    /// snapModeChanged(true) asks the view for the focus and its Escape.
    /// @throws BugError for a number other than 1 or 2 (Java: IllegalArgumentException)
    void enterSnapMode(int caliperNumber);
    /// Leaves snap mode (exitSnapMode()): the targets and the highlight go, the hint follows;
    /// snapModeChanged(false) when it was on.
    void exitSnapMode();
    /// Whether snap mode is on (isSnapModeActive()).
    [[nodiscard]] bool isSnapModeActive() const noexcept { return m_snapModeActive; }
    /// The caliper snap mode is for (getActiveSnapCaliper()); nullopt outside it.
    [[nodiscard]] std::optional<int> activeSnapCaliper() const noexcept
    {
        return m_activeSnapCaliper;
    }
    /// The target under the mouse in snap mode (getHoveredSnapTarget()); nullopt for none.
    [[nodiscard]] const std::optional<CaliperSnapTarget>& hoveredSnapTarget() const noexcept
    {
        return m_hoveredSnapTarget;
    }
    /// The target the dragged line snapped to (getShiftDragSnappedTarget()); nullopt for none.
    [[nodiscard]] const std::optional<CaliperSnapTarget>& shiftDragSnappedTarget() const noexcept
    {
        return m_shiftDragSnappedTarget;
    }
    /// The targets of snap mode (getCurrentSnapTargets()); empty outside it (a drag computes its
    /// own at each move).
    [[nodiscard]] const std::vector<CaliperSnapTarget>& currentSnapTargets() const noexcept
    {
        return m_currentSnapTargets;
    }
    /// Computes the targets for the figure as it is now (updateSnapTargets(); see the class
    /// comment); none while the calipers are off.
    void updateSnapTargets();
    /// A move to @p pixel in snap mode (handleSnapModeMouseMoved()): the nearest target within
    /// kSnapPixelTolerance becomes hoveredSnapTarget(); repaints when it changed.
    void handleSnapModeMouseMoved(QPointF pixel);
    /// A click at @p pixel in snap mode, of any button (handleSnapModeMouseClicked()): the active
    /// caliper takes the snap value of the nearest target within kSnapPixelTolerance and snap mode
    /// ends (true); without one snap mode only ends (false). False outside snap mode.
    bool handleSnapModeMouseClicked(QPointF pixel);

    // ----------------------------------------------------------------- the hint and the overlay

    /// The footer's hint as last set (Java's infoMessageKey; DEFAULT at first).
    [[nodiscard]] InfoMessage infoMessage() const noexcept { return m_infoMessage; }
    /// The text of @p message (messages.properties' RocketPanel.lbl.infoMessage...).
    [[nodiscard]] static QString infoMessageText(InfoMessage message);

    /// What the figure's absolute extras show (see Overlay).
    [[nodiscard]] Overlay overlay() const noexcept { return m_overlay; }
    /// The snap mode's instruction (SnapModeInfo of the active caliper), shown in snap mode.
    [[nodiscard]] const SnapModeInfo& snapModeInfo() const noexcept { return m_snapModeInfo; }

Q_SIGNALS:
    /// Something the calipers show changed (Java's figureUpdateCallback): the figure is repainted
    /// already; the ribbon follows the state.
    void changed();
    /// infoMessage() changed.
    void infoMessageChanged();
    /// Snap mode began (true: the view takes the focus and enables its Escape) or ended.
    void snapModeChanged(bool active);

private:
    /// The four positions of a view (Java's CaliperState): NaN until initialised.
    struct CaliperState
    {
        double caliper1X{std::numeric_limits<double>::quiet_NaN()};
        double caliper2X{std::numeric_limits<double>::quiet_NaN()};
        double caliper1Y{std::numeric_limits<double>::quiet_NaN()};
        double caliper2Y{std::numeric_limits<double>::quiet_NaN()};
    };

    /// The line being dragged: its mode and its caliper number.
    struct Drag
    {
        CaliperMode mode{CaliperMode::VERTICAL};
        int         caliperNumber{1};
    };

    /// The state of @p view's positions: the side and top views share one.
    [[nodiscard]] CaliperState& stateForView(FigureView view) noexcept;
    /// saveCurrentCaliperState(): the positions into the state of the view they belong to.
    void saveCurrentCaliperState() noexcept;
    /// loadCaliperStateForView(): the positions of @p view, initialised when one is NaN.
    void loadCaliperStateForView(FigureView view);
    /// initializeCaliperPositions() for the view the positions belong to.
    void initializeCaliperPositions();
    /// The lines at the positions, and the distances.
    void placeLines();
    void updateCaliperDistance();
    void updateCaliperHorizontalDistance();
    /// setCaliperLinePosition() and setHorizontalCaliperLinePosition().
    void setCaliperLinePosition(bool caliper1, double position);
    void setHorizontalCaliperLinePosition(bool caliper1, double position);

    /// The figure's change: a new view loads its positions; in snap mode the targets again.
    void figureChanged();
    /// The rocket's change: snap mode ends.
    void rocketChanged();
    /// The physics' new CG and CP: in snap mode the targets again.
    void physicsUpdated();

    /// Sets the hint (Java's infoMessageUpdater).
    void setInfoMessage(InfoMessage message);
    /// refreshInfoMessage(): the hint of the state outside a drag and snap mode.
    void refreshInfoMessage();
    /// getDraggingInfoMessageKey().
    [[nodiscard]] InfoMessage draggingInfoMessage() const noexcept;

    /// Java's figureUpdateCallback: the figure's elements, a repaint and changed().
    void figureUpdate();
    /// RocketPanel.updateCaliperElements(): the top extras and the overlay.
    void updateFigureElements();
    /// Removes the lines and the highlights from @p figure's top extras.
    void removeTopExtras(RocketFigure& figure) const;
    /// Shows @p overlay in @p figure's absolute extras.
    void showOverlay(RocketFigure& figure, Overlay overlay);

    /// The index in m_currentSnapTargets of the target nearest to @p pixel
    /// (findNearestSnapTarget(): the snap mode's search); nullopt for none or while off.
    [[nodiscard]] std::optional<std::size_t> findNearestSnapTarget(QPointF pixel) const;

    QPointer<RocketFigure>  m_figure;
    QPointer<DesignPhysics> m_physics;
    QPointer<UnitSelector>  m_unitSelector;

    bool        m_enabled{false};
    bool        m_wasEnabledBefore3D{false};
    CaliperMode m_mode{CaliperMode::VERTICAL};
    bool        m_snapEnabled{true};

    std::array<CaliperLine, 2>           m_lines;
    std::array<HorizontalCaliperLine, 2> m_horizontalLines;

    /// The positions now, of the view m_positionsView.
    CaliperState m_positions;
    FigureView   m_positionsView{kDefaultFigureView};
    /// The side and top views' state, and the back view's.
    CaliperState m_sideViewState;
    CaliperState m_backViewState;

    std::optional<Drag> m_dragging;

    std::shared_ptr<DoubleBinding> m_verticalDistance;
    std::shared_ptr<DoubleBinding> m_horizontalDistance;

    bool                             m_snapModeActive{false};
    std::optional<int>               m_activeSnapCaliper;
    std::optional<CaliperSnapTarget> m_hoveredSnapTarget;
    std::optional<CaliperSnapTarget> m_shiftDragSnappedTarget;
    std::vector<CaliperSnapTarget>   m_currentSnapTargets;

    InfoMessage m_infoMessage{InfoMessage::DEFAULT};
    Overlay     m_overlay{Overlay::ROCKET_INFO};

    SnapModeInfo                       m_snapModeInfo{1};
    std::optional<SnapTargetHighlight> m_hoverHighlight;
    std::optional<SnapTargetHighlight> m_dragHighlight;

    ComponentChangeSignal::ScopedConnection m_rocketConnection;
};

}  // namespace QtRocket::Gui
