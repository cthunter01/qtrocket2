#pragma once

#include <QObject>
#include <QSlider>

class QMouseEvent;
class QWheelEvent;
class QWidget;

namespace QtRocket::Gui
{

/// OpenRocket's BasicSlider (swing gui/components/BasicSlider.java) as FlatLaf 3.7.2, OpenRocket's
/// look and feel, moves it: the base of the sliders of the number fields (ValueSlider) and of the
/// count fields (IntSlider). A horizontal QSlider that takes no focus (Java: setFocusable(false)),
/// shows no ticks or labels (setPaintLabels(false)) and takes no wheel: a turn of the wheel over it
/// goes to the widgets around it, so that a scroll area scrolls (neither Swing's BasicSliderUI nor
/// FlatLaf's slider takes the wheel).
///
/// A press of the left button beside the thumb puts the thumb's middle where the press is and
/// drags the thumb from there, as FlatLaf's slider does (FlatSliderUI.FlatTrackListener
/// .mousePressed() without Slider.scrollOnTrackClick, which neither FlatLaf nor OpenRocket's themes
/// set: the press is moved onto the thumb's middle, where a drag begins, and the thumb is then
/// dragged to where the press was); a move with the button held drags it on, as a drag of the
/// thumb itself. A press on the thumb drags it as the platform's slider does. Swing's own
/// BasicSliderUI would move the slider by a block, a tenth of its range (scrollByBlock()), which
/// OpenRocket's sliders never do: the page step a subclass sets is Java's block increment, which no
/// gesture reaches (the slider takes no focus, so no key).
///
/// Deviation from OpenRocket: the middle and right buttons do what the platform's style does with
/// them (Fusion: the middle button jumps there too, the right one does nothing), where FlatLaf's
/// slider jumps and drags with any button.
class BasicSlider : public QSlider
{
    Q_OBJECT

public:
    /// A horizontal slider with the manners above.
    explicit BasicSlider(QWidget* parent);
    ~BasicSlider() override;
    BasicSlider(const BasicSlider&)            = delete;
    BasicSlider& operator=(const BasicSlider&) = delete;
    BasicSlider(BasicSlider&&)                 = delete;
    BasicSlider& operator=(BasicSlider&&)      = delete;

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
};

}  // namespace QtRocket::Gui
