#pragma once

#include <QObject>
#include <QPoint>
#include <Qt>

class QEvent;
class QKeyEvent;
class QMouseEvent;
class QTimer;
class QWheelEvent;

namespace QtRocket
{
class Scene3DOrchestrator;
}  // namespace QtRocket

namespace QtRocket::Gui
{

struct View3DClick;

/// The user's mouse, wheel and keys on a window's 3D view (OpenRocket's
/// figure3d/ui/GLScenePanel: its CanvasMouseHandler, its key listener with
/// figure3d/input/KeyboardHandler's single-press F, and its wheel interaction end timer; Milestone
/// 6 run 3, part H3), handed to the core's SceneInput (the scene's orchestrator's getInput(): its
/// class comment holds the rules of what each input does) and, for a click, to the orchestrator's
/// pick(). The window's 3D view (View3D) owns one and gives it the events of its surface's widget
/// (View3D::eventFilter(), handleEvent()); the interaction asks the view (Host) for the scene, the
/// pan mode, and tells it what changed.
///
/// The events (GLScenePanel.java:559-711), the points in the surface's window (logical) pixels as
/// integers (QMouseEvent::position().toPoint(), rounded: Java's e.getX(), e.getY()):
/// - A press of the left, middle or right button (Java's tracked buttons; Qt's
///   MouseButtonDblClick, the second press of a double click, is a press too) starts a gesture at
///   its point, whatever gesture was under way (Java's pressPoint, lastPoint, activeDragButton),
///   and the drag interaction (the interaction mode below).
/// - A move while a gesture is under way: once the squared distance from the press is above
///   kClickDragThresholdSquared (5 pixels: GLScenePanel's CLICK_DRAG_THRESHOLD_SQ, 25) the gesture
///   is a drag; the moves before drop their movement (the last point follows them). Each move of a
///   drag is SceneInput::drag() by the difference of its integer point from the last one (dx right,
///   dy down), in the mode SceneInput::dragModeOf() gives for the gesture's button with the move's
///   modifiers and the view's pan mode (updateDragMode(), at every move: a modifier pressed during
///   a drag changes its mode): the right button or Alt turns the main light; the middle button,
///   Control or the pan mode pans; else the left button turns the rocket, or orbits the camera with
///   "Rotate rocket when dragging" off. The first move past the threshold is the drag's newDrag
///   (Java's dragJustStarted: the rocket's pivot taken from the camera).
/// - A release of a tracked button ends the gesture and the drag interaction; one of the left or
///   the right button that ended no drag is a click (View3DClick) at the press's point: the
///   orchestrator's pick() there, then Host::interactionClicked() with the release's button,
///   modifiers and global position, and the click count (2 when the press was a double click's).
/// - The wheel: SceneInput::scroll() by angleDelta().y() / kAngleDeltaPerNotch notches (fractional,
///   U-M6-2; positive moves closer: Java's -getWheelRotation()) at the event's point, and the
///   wheel interaction, which ends kWheelInteractionIdleMilliseconds after the last wheel event
///   (createWheelInteractionEndTimer(), WHEEL_INTERACTION_IDLE_MS: a single-shot QTimer, restarted
///   at each event, whose context is the interaction). With Alt held and no vertical delta, the
///   notches are angleDelta().x()'s: Qt's xcb and Windows platforms turn a vertical wheel turned
///   with Alt into a horizontal one, where Java's getWheelRotation() is the wheel's whatever the
///   modifiers. A wheel event of no notch then (a sideways scroll without Alt) is taken and does
///   nothing (no scroll, no interaction).
/// - The F key: SceneInput::focusOnRocket() (the camera fitted again, the angles and the rocket's
///   rotation kept), once per press: a press Qt reports as auto-repeat (QKeyEvent::isAutoRepeat(),
///   also the press and release pairs of X11's auto-repeat) does nothing (KeyboardHandler's
///   single-press action, which only a release re-arms). The other keys go on.
/// - The context menu event (the platform's right click) is taken: the popup comes from the click
///   rules (as the 2D figure's, RocketPanel).
/// Each input that moved the camera, the rocket or the light tells the host
/// (Host::interactionMoved(): the zoom state again, a frame).
///
/// The interaction mode (isInteracting(): GLScenePanel's cameraIsMoving, the renderer's
/// setInteractionMode()): from the press of a tracked button to its release (dragInteractionActive)
/// or while the wheel's end timer runs (wheelInteractionActive); the view's frames carry it
/// (FramePlan::Frame::interactionMode: "Disable shadows and post-processing during 3D interaction"
/// drops them while it is on), and each change asks the host for a frame
/// (Host::interactionModeChanged(): Java's frame after the release or the timer runs at the
/// user's full settings).
///
/// Deviations from Java:
/// - Each event acts at once, on the GUI thread (no InputState hand-over to a render thread, whose
///   frame adds up the deltas of several events and takes the mode of the last one; SceneInput's
///   class comment); so the click picks at once (Java's render thread picks at its next frame) and
///   F acts at its press (Java acts at the next frame while the key is still down).
/// - The pan's Control is Qt::ControlModifier on every platform: on macOS the Command key (Qt's
///   Control there), as QtRocket's 2D click rules take it; Java's CTRL_DOWN_MASK is the physical
///   Control key, which Qt on macOS turns, with the left button, into the right button (it then
///   turns the light, as a right drag does).
/// - The click changes no selection (Java's Scene.updateSelection() does, and its listeners then
///   hand RocketPanel the scene's whole selection as "clicked": OpenRocket bugs 119 and 120,
///   fixed by the design view's click rules, RocketPanel::sceneClicked()); every click is handed
///   on, also one that picked nothing with Shift, of which Java's selection listeners hear nothing
///   (Scene.updateSelection() notifies no change for a multi-select click on nothing): the design
///   view's rules decide (a left click on nothing with Shift or Ctrl changes nothing there).
/// - cancel() (the view's return to 2D, a surface's failure) ends a gesture and the interaction
///   mode at once; Java's canvas keeps its drag flag until its next press or release.
/// - Not ported: the E and Shift+E keys (U-M6-2: a debug export of the next frame into the
///   process's current directory), KeyboardHandler's press-and-hold actions (none is registered)
///   and its clearAllKeyStates() (never called), the double-click point (processDoubleClickInput()
///   only logs), the HUD's updates (the design view's overlay, figure/View3DOverlay, is a widget
///   that the design view repaints).
///
/// A QObject only as the context of its timer (no signals); not copyable or movable. The host must
/// outlive it; it belongs to the GUI thread.
class SceneInteraction final : public QObject
{
public:
    /// What the interaction needs of the 3D view that owns it (View3D, privately). A plain
    /// interface.
    class Host
    {
    public:
        Host(const Host&)            = delete;
        Host& operator=(const Host&) = delete;
        Host(Host&&)                 = delete;
        Host& operator=(Host&&)      = delete;

        /// The view's scene (View3D::orchestrator()), or null while there is none: no event is
        /// taken then (Java's handlers give up when the orchestrator has gone).
        [[nodiscard]] virtual Scene3DOrchestrator* interactionScene() noexcept = 0;

        /// Whether the view's pan mode is on (View3D::isPanModeEnabled(): a left drag pans).
        [[nodiscard]] virtual bool interactionPanMode() const noexcept = 0;

        /// The input moved the camera, the rocket or the light: the view updates its zoom state
        /// (View3D::zoomChanged()) and asks for a frame.
        virtual void interactionMoved() = 0;

        /// The interaction mode changed (isInteracting()): the view asks for a frame.
        virtual void interactionModeChanged() = 0;

        /// A click (View3D::sceneClicked()).
        virtual void interactionClicked(const View3DClick& click) = 0;

    protected:
        Host()  = default;
        ~Host() = default;
    };

    /// The squared distance in window pixels from the press beyond which a gesture is a drag
    /// (GLScenePanel's CLICK_DRAG_THRESHOLD_SQ, 5 * 5).
    static constexpr int kClickDragThresholdSquared = 25;
    /// How long the wheel interaction lasts after the last wheel event (WHEEL_INTERACTION_IDLE_MS).
    static constexpr int kWheelInteractionIdleMilliseconds = 150;
    /// Qt's angle delta of one notch of a wheel (QWheelEvent::angleDelta(): eighths of a degree,
    /// 15 degrees a notch).
    static constexpr float kAngleDeltaPerNotch = 120.0F;

    /// The interaction of the view @p host.
    explicit SceneInteraction(Host& host);
    ~SceneInteraction() override;
    SceneInteraction(const SceneInteraction&)            = delete;
    SceneInteraction& operator=(const SceneInteraction&) = delete;
    SceneInteraction(SceneInteraction&&)                 = delete;
    SceneInteraction& operator=(SceneInteraction&&)      = delete;

    /// The surface widget's @p event (the class comment): true when the interaction took it (it
    /// goes no further: the view's event filter returns true), false for an event it does not
    /// handle or while the host has no scene.
    /// @throws BugError when a pick meets a malformed mesh (ScenePicker::pick()); the gesture has
    ///         ended by then.
    bool handleEvent(QEvent& event);

    /// Whether the user interacts (the interaction mode: the class comment).
    [[nodiscard]] bool isInteracting() const noexcept
    {
        return m_dragInteraction || m_wheelInteraction;
    }
    /// Whether a tracked button is down (GLScenePanel's dragInteractionActive).
    [[nodiscard]] bool isDragInteractionActive() const noexcept { return m_dragInteraction; }
    /// Whether the wheel interaction lasts (wheelInteractionActive).
    [[nodiscard]] bool isWheelInteractionActive() const noexcept { return m_wheelInteraction; }
    /// Whether the gesture under way is a drag (past the threshold: Java's isDragging).
    [[nodiscard]] bool isDragging() const noexcept { return m_dragging; }

    /// The wheel's end timer (single-shot, kWheelInteractionIdleMilliseconds, active while the
    /// wheel interaction lasts), for the tests.
    [[nodiscard]] const QTimer& wheelInteractionEndTimer() const noexcept { return *m_wheelTimer; }
    /// What the wheel's end timer does when it expires (its action: the wheel interaction ends,
    /// then Host::interactionModeChanged() for the frame at the full settings); public, so that a
    /// test makes the timer expire without waiting. Nothing while the wheel interaction does not
    /// last.
    void endWheelInteraction();

    /// Ends the gesture under way and the interaction mode (the timer stopped), without telling
    /// the host (View3D: the return to 2D, a surface given up; the class comment).
    void cancel() noexcept;

private:
    bool mousePressed(const QMouseEvent& event);
    bool mouseMoved(const QMouseEvent& event, Scene3DOrchestrator& scene);
    bool mouseReleased(const QMouseEvent& event, Scene3DOrchestrator& scene);
    bool wheelMoved(QWheelEvent& event, Scene3DOrchestrator& scene);
    bool keyPressed(const QKeyEvent& event, Scene3DOrchestrator& scene);
    /// setDragInteractionActive(active), the host told of a change of the mode.
    void setDragInteractionActive(bool active);

    Host*   m_host;
    QTimer* m_wheelTimer;
    /// The gesture (CanvasMouseHandler's pressPoint, lastPoint, isDragging, activeDragButton):
    /// m_pressed while one is under way.
    bool            m_pressed{false};
    QPoint          m_pressPoint;
    QPoint          m_lastPoint;
    bool            m_dragging{false};
    Qt::MouseButton m_button{Qt::NoButton};
    /// Whether the gesture's press was Qt's double click.
    bool m_doubleClick{false};
    bool m_dragInteraction{false};
    bool m_wheelInteraction{false};
};

}  // namespace QtRocket::Gui
