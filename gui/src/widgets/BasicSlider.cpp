#include "QtRocket/gui/widgets/BasicSlider.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QWheelEvent>
#include <QWidget>
#include <Qt>

namespace QtRocket::Gui
{

BasicSlider::BasicSlider(QWidget* parent) : QSlider(Qt::Horizontal, parent)
{
    // Java's BasicSlider: not focusable, no labels.
    setFocusPolicy(Qt::NoFocus);
    setTickPosition(QSlider::NoTicks);
}

BasicSlider::~BasicSlider() = default;

void BasicSlider::mousePressEvent(QMouseEvent* event)
{
    QStyleOptionSlider option;
    initStyleOption(&option);
    const QRect thumb =
        style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
    // QSlider's own rules first: one button at a time, a range to move in.
    const bool beside = event->button() == Qt::LeftButton && event->buttons() == Qt::LeftButton &&
                        minimum() != maximum() && !thumb.contains(event->position().toPoint());
    if (!beside)
    {
        QSlider::mousePressEvent(event);
        return;
    }
    // FlatLaf's FlatTrackListener.mousePressed(): the press moved onto the thumb's middle, where
    // QSlider begins to drag it, then a drag to where the press was.
    const QPointF middle = QRectF(thumb).center();
    QMouseEvent   onThumb(QEvent::MouseButtonPress, middle, mapToGlobal(middle), event->button(),
                          event->buttons(), event->modifiers(), event->pointingDevice());
    QSlider::mousePressEvent(&onThumb);
    event->setAccepted(onThumb.isAccepted());
    if (!isSliderDown())
    {
        return;
    }
    QMouseEvent drag(QEvent::MouseMove, event->position(), event->globalPosition(), Qt::NoButton,
                     event->buttons(), event->modifiers(), event->pointingDevice());
    QSlider::mouseMoveEvent(&drag);
}

void BasicSlider::wheelEvent(QWheelEvent* event)
{
    event->ignore();  // on to the widgets around it: a scroll area scrolls
}

}  // namespace QtRocket::Gui
