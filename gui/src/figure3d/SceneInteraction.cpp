#include "QtRocket/gui/figure3d/SceneInteraction.h"

#include <cstdint>
#include <optional>

#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPoint>
#include <QTimer>
#include <QWheelEvent>
#include <Qt>

#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneInput.h"
#include "QtRocket/figure3d/ScenePicker.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/util/MakeChild.h"

// Port of the GL-free input half of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/
// figure3d/ui/GLScenePanel.java (CanvasMouseHandler, the key listener and addViewKeyBindings(), the
// wheel interaction end timer) with figure3d/input/KeyboardHandler.java's single-press rule
// (commit 5f164fd0e), on the GUI thread (SceneInteraction.h).

namespace QtRocket::Gui
{

namespace
{

/// isTrackedDragButton(): the left, middle and right buttons.
[[nodiscard]] bool isTracked(Qt::MouseButton button) noexcept
{
    return button == Qt::LeftButton || button == Qt::MiddleButton || button == Qt::RightButton;
}

/// The core's button of a tracked @p button.
[[nodiscard]] SceneInput::Button inputButtonOf(Qt::MouseButton button) noexcept
{
    if (button == Qt::MiddleButton)
    {
        return SceneInput::Button::MIDDLE;
    }
    if (button == Qt::RightButton)
    {
        return SceneInput::Button::RIGHT;
    }
    return SceneInput::Button::LEFT;
}

/// Point.distanceSq(): the squared distance of two window points (in 64 bits: a point far outside
/// the widget, which keeps the mouse while a button is down, squares beyond an int).
[[nodiscard]] std::int64_t distanceSquared(QPoint a, QPoint b) noexcept
{
    const std::int64_t dx = std::int64_t{a.x()} - std::int64_t{b.x()};
    const std::int64_t dy = std::int64_t{a.y()} - std::int64_t{b.y()};
    return (dx * dx) + (dy * dy);
}

}  // namespace

SceneInteraction::SceneInteraction(Host& host)
  : m_host(&host), m_wheelTimer(makeChild<QTimer>(this))
{
    // createWheelInteractionEndTimer(): one shot, restarted at each wheel event.
    m_wheelTimer->setSingleShot(true);
    m_wheelTimer->setInterval(kWheelInteractionIdleMilliseconds);
    connect(m_wheelTimer, &QTimer::timeout, this, [this] { endWheelInteraction(); });
}

SceneInteraction::~SceneInteraction() = default;

bool SceneInteraction::handleEvent(QEvent& event)
{
    if (event.type() == QEvent::ContextMenu)
    {
        // The popup is the click rules' (a right click), as the 2D figure's.
        event.accept();
        return true;
    }
    // Every handler gives up while there is no scene (CanvasMouseHandler's orchestrator check).
    Scene3DOrchestrator* const scene = m_host->interactionScene();
    if (scene == nullptr)
    {
        return false;
    }
    if (const auto* const mouse = dynamic_cast<const QMouseEvent*>(&event))
    {
        switch (event.type())
        {
            case QEvent::MouseButtonPress:
            case QEvent::MouseButtonDblClick:
                return mousePressed(*mouse);
            case QEvent::MouseMove:
                return mouseMoved(*mouse, *scene);
            case QEvent::MouseButtonRelease:
                return mouseReleased(*mouse, *scene);
            default:
                return false;
        }
    }
    if (auto* const wheel = dynamic_cast<QWheelEvent*>(&event))
    {
        return wheelMoved(*wheel, *scene);
    }
    if (event.type() == QEvent::KeyPress)
    {
        if (const auto* const key = dynamic_cast<const QKeyEvent*>(&event))
        {
            return keyPressed(*key, *scene);
        }
    }
    return false;
}

void SceneInteraction::endWheelInteraction()
{
    m_wheelTimer->stop();
    if (!m_wheelInteraction)
    {
        return;
    }
    // The timer's action: the gesture is over; one frame at the user's full settings.
    m_wheelInteraction = false;
    m_host->interactionModeChanged();
}

void SceneInteraction::cancel() noexcept
{
    m_pressed          = false;
    m_dragging         = false;
    m_button           = Qt::NoButton;
    m_doubleClick      = false;
    m_dragInteraction  = false;
    m_wheelInteraction = false;
    m_wheelTimer->stop();
}

bool SceneInteraction::mousePressed(const QMouseEvent& event)
{
    if (!isTracked(event.button()))
    {
        return false;
    }
    // mousePressed(): a gesture from this point, whatever was under way.
    const QPoint point = event.position().toPoint();
    m_pressed          = true;
    m_pressPoint       = point;
    m_lastPoint        = point;
    m_dragging         = false;
    m_button           = event.button();
    m_doubleClick      = event.type() == QEvent::MouseButtonDblClick;
    setDragInteractionActive(true);
    return true;
}

bool SceneInteraction::mouseMoved(const QMouseEvent& event, Scene3DOrchestrator& scene)
{
    if (!m_pressed)
    {
        return false;
    }
    // mouseDragged(): the threshold, then the movement from the last point in the move's mode.
    const QPoint point   = event.position().toPoint();
    bool         newDrag = false;
    if (!m_dragging && distanceSquared(m_pressPoint, point) > kClickDragThresholdSquared)
    {
        m_dragging = true;
        newDrag    = true;
    }
    const QPoint last = m_lastPoint;
    m_lastPoint       = point;
    if (m_dragging)
    {
        // updateDragMode(): the gesture's button with this move's Alt and Control and the pan
        // mode.
        const Qt::KeyboardModifiers modifiers = event.modifiers();
        const SceneInput::DragMode  mode      = SceneInput::dragModeOf(
            inputButtonOf(m_button), modifiers.testFlag(Qt::AltModifier),
            modifiers.testFlag(Qt::ControlModifier), m_host->interactionPanMode());
        scene.getInput().drag(static_cast<float>(point.x() - last.x()),
                              static_cast<float>(point.y() - last.y()), mode, newDrag);
        m_host->interactionMoved();
    }
    return true;
}

bool SceneInteraction::mouseReleased(const QMouseEvent& event, Scene3DOrchestrator& scene)
{
    if (!isTracked(event.button()))
    {
        return false;
    }
    // mouseReleased(): a click when the gesture made no drag and the left or the right button
    // ended it; the gesture and the drag interaction end in any case.
    const Qt::MouseButton button = event.button();
    const bool            click =
        m_pressed && !m_dragging && (button == Qt::LeftButton || button == Qt::RightButton);
    const QPoint pressPoint  = m_pressPoint;
    const bool   doubleClick = m_doubleClick;
    m_pressed                = false;
    m_dragging               = false;
    m_button                 = Qt::NoButton;
    m_doubleClick            = false;
    setDragInteractionActive(false);
    if (!click)
    {
        return true;
    }
    // processClickInput(): the pick at the press's point, then the click rules (the host's).
    const std::optional<ScenePicker::Pick> pick = scene.pick(pressPoint.x(), pressPoint.y());
    View3DClick                            clicked{
        .button         = button,
        .clickCount     = doubleClick ? 2 : 1,
        .modifiers      = event.modifiers(),
        .windowPosition = pressPoint,
        .globalPosition = event.globalPosition().toPoint(),
        .componentId    = std::nullopt,
        .objectId       = std::nullopt,
    };
    if (pick.has_value())
    {
        clicked.componentId = pick->componentId;
        clicked.objectId    = scene.getObjects()[pick->objectIndex].getId();
    }
    m_host->interactionClicked(clicked);
    return true;
}

bool SceneInteraction::wheelMoved(QWheelEvent& event, Scene3DOrchestrator& scene)
{
    // mouseWheelMoved(): the notches at the event's point, then beginWheelInteraction(). Java's
    // getWheelRotation() is the wheel's whatever the modifiers, but Qt's xcb and Windows platforms
    // report a vertical wheel turned with Alt held as a horizontal one (angleDelta().x()).
    event.accept();
    int delta = event.angleDelta().y();
    if (delta == 0 && event.modifiers().testFlag(Qt::AltModifier))
    {
        delta = event.angleDelta().x();
    }
    if (delta == 0)
    {
        // No vertical notch (a sideways scroll): nothing moves, and no interaction starts.
        return true;
    }
    const QPoint point   = event.position().toPoint();
    const float  notches = static_cast<float>(delta) / kAngleDeltaPerNotch;
    const bool   before  = isInteracting();
    m_wheelInteraction   = true;
    m_wheelTimer->start();
    scene.getInput().scroll(notches, point.x(), point.y());
    m_host->interactionMoved();
    if (!before)
    {
        m_host->interactionModeChanged();
    }
    return true;
}

bool SceneInteraction::keyPressed(const QKeyEvent& event, Scene3DOrchestrator& scene)
{
    if (event.key() != Qt::Key_F)
    {
        return false;
    }
    // KeyboardHandler's single-press action: once per press, never on an auto-repeat.
    if (!event.isAutoRepeat())
    {
        scene.getInput().focusOnRocket();
        m_host->interactionMoved();
    }
    return true;
}

void SceneInteraction::setDragInteractionActive(bool active)
{
    const bool before = isInteracting();
    m_dragInteraction = active;
    if (before != isInteracting())
    {
        m_host->interactionModeChanged();
    }
}

}  // namespace QtRocket::Gui
