#pragma once

// The mouse, the wheel and the keys over a 3D view's surface (View3D's, whose interaction takes
// them through its event filter: SceneInteraction), as a platform delivers them to the surface's
// widget, in the style of figure/FigureMouse.h (whose sendMouse(), clickAt() and secondClickAt()
// serve a surface as they are): each event is sent to the widget and goes on to its parents while
// it is not accepted. The points are the surface's window (logical) pixels.

#include <span>

#include <QEvent>
#include <QPoint>
#include <Qt>

class QWidget;

namespace QtRocket::Gui::Test
{

/// A drag of @p button along @p points (at least one): the press at the first, a move to each of
/// the others (the button held), the release at the last, with @p modifiers held throughout.
void dragAlong(QWidget& surface, std::span<const QPoint> points,
               Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers modifiers = {});

/// A wheel event at @p position of @p surface whose angle delta is @p angleDeltaY (Qt's eighths of
/// a degree: 120 a notch away from the user, which moves the view closer), no button held, with
/// @p modifiers. Whether some widget accepted it.
bool sendWheel(QWidget& surface, QPoint position, int angleDeltaY,
               Qt::KeyboardModifiers modifiers = {});

/// A wheel event at @p position of @p surface whose angle delta is @p angleDelta (both axes: a
/// platform reports a sideways scroll in x, and Qt's xcb and Windows platforms a vertical wheel
/// turned with Alt held too), no button held, with @p modifiers. Whether some widget accepted it.
bool sendWheelAngle(QWidget& surface, QPoint position, QPoint angleDelta,
                    Qt::KeyboardModifiers modifiers = {});

/// A key event of @p type (QEvent::KeyPress or KeyRelease) for @p key, one Qt reports as an
/// auto-repeat when @p autoRepeat (a key held down: X11 repeats a press and a release, other
/// platforms the press), with @p modifiers. Whether some widget accepted it.
bool sendKey(QWidget& widget, QEvent::Type type, Qt::Key key, bool autoRepeat = false,
             Qt::KeyboardModifiers modifiers = {});

}  // namespace QtRocket::Gui::Test
