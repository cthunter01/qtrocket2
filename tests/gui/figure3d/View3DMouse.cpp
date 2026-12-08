#include "View3DMouse.h"

#include <span>

#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QPoint>
#include <QPointF>
#include <QString>
#include <QWheelEvent>
#include <QWidget>
#include <Qt>

#include "QtRocket/util/BugError.h"
#include "figure/FigureMouse.h"

namespace QtRocket::Gui::Test
{

void dragAlong(QWidget& surface, std::span<const QPoint> points, Qt::MouseButton button,
               Qt::KeyboardModifiers modifiers)
{
    QTROCKET_ASSERT(!points.empty());
    sendMouse(surface, QEvent::MouseButtonPress, points.front(), button, button, modifiers);
    for (const QPoint& point : points.subspan(1))
    {
        sendMouse(surface, QEvent::MouseMove, point, Qt::NoButton, button, modifiers);
    }
    sendMouse(surface, QEvent::MouseButtonRelease, points.back(), button, Qt::NoButton, modifiers);
}

bool sendWheel(QWidget& surface, QPoint position, int angleDeltaY, Qt::KeyboardModifiers modifiers)
{
    return sendWheelAngle(surface, position, QPoint(0, angleDeltaY), modifiers);
}

bool sendWheelAngle(QWidget& surface, QPoint position, QPoint angleDelta,
                    Qt::KeyboardModifiers modifiers)
{
    const QPointF local(position);
    QWheelEvent   event(local, surface.mapToGlobal(local), QPoint(), angleDelta, Qt::NoButton,
                        modifiers, Qt::NoScrollPhase, false);
    QApplication::sendEvent(&surface, &event);
    return event.isAccepted();
}

bool sendKey(QWidget& widget, QEvent::Type type, Qt::Key key, bool autoRepeat,
             Qt::KeyboardModifiers modifiers)
{
    QKeyEvent event(type, key, modifiers, QString(), autoRepeat);
    QApplication::sendEvent(&widget, &event);
    return event.isAccepted();
}

}  // namespace QtRocket::Gui::Test
