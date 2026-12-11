#pragma once

#include <memory>

#include <QObject>
#include <QSlider>

#include "QtRocket/util/Signal.h"

class QWheelEvent;
class QWidget;

namespace QtRocket::Gui
{

class IntBinding;

/// The slider of a count field (OpenRocket: a BasicSlider on IntegerModel.getSliderModel(), swing
/// gui/components/BasicSlider.java and gui/adaptors/IntegerModel.java; the Stop Simulation
/// extension's configurator): the integer counterpart of ValueSlider. A horizontal QSlider whose
/// range is its IntBinding's bounds, [minimum(), maximum()] (Java's slider model:
/// DefaultBoundedRangeModel(value, 0, minValue, maxValue)), and whose position is the binding's
/// value, one step per count, without a mapping. Moving it sets the count of the position
/// (IntBinding::setSpinnerValue(), a widget write); whenever the binding tells of a change the
/// slider takes the value's position, and after every move it shows where the value ended up.
/// QSlider tells of every value set, also the slider's own: a refresh is no move.
///
/// The manners of ValueSlider (Java's BasicSlider): no focus, no ticks or labels, no wheel (a turn
/// of the wheel over it goes to the widgets around it, so that a scroll area scrolls), and a click
/// on the groove moves it by a tenth of its range, at least one (Swing's
/// BasicSliderUI.scrollByBlock(): (maximum - minimum) / 10). Enabled: the binding's isEnabled() and
/// setFieldEnabled() together, as IntSpinBox.
///
/// Deviations from OpenRocket: a value beyond the bounds (a file's count, which the extension
/// does not clamp) puts the slider at the bound it passed, and a move brings it in; Java's
/// DefaultBoundedRangeModel refuses such a value when the configurator is made (an
/// IllegalArgumentException, "invalid range properties"). The tenth of the range is computed
/// without Java's int overflow (the default bounds Integer.MIN_VALUE to MAX_VALUE give Java a step
/// of 1).
class IntSlider : public QSlider
{
    Q_OBJECT

public:
    /// A slider of @p binding over its bounds.
    /// @throws BugError when @p binding is null
    IntSlider(std::shared_ptr<IntBinding> binding, QWidget* parent);
    ~IntSlider() override;
    IntSlider(const IntSlider&)            = delete;
    IntSlider& operator=(const IntSlider&) = delete;
    IntSlider(IntSlider&&)                 = delete;
    IntSlider& operator=(IntSlider&&)      = delete;

    [[nodiscard]] const std::shared_ptr<IntBinding>& binding() const noexcept { return m_binding; }

    /// Whether the field may be edited as far as the dialog is concerned (see UnitSpinBox).
    [[nodiscard]] bool isFieldEnabled() const noexcept { return m_fieldEnabled; }
    void               setFieldEnabled(bool enabled);

protected:
    void wheelEvent(QWheelEvent* event) override;

private:
    /// Shows the value's position and the enabled state.
    void refresh();
    /// The slider moved to @p position (QSlider::valueChanged): the count of that position.
    void moved(int position);

    std::shared_ptr<IntBinding> m_binding;
    Signal<>::ScopedConnection  m_connection;
    bool                        m_fieldEnabled{true};
    /// Set while refresh() puts the slider at the value's position: that is no move.
    bool m_refreshing{false};
};

}  // namespace QtRocket::Gui
