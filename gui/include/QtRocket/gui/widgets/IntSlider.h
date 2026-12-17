#pragma once

#include <memory>

#include <QObject>

#include "QtRocket/gui/widgets/BasicSlider.h"
#include "QtRocket/util/Signal.h"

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
/// The manners of ValueSlider, Java's BasicSlider (see BasicSlider): no focus, no ticks or labels,
/// no wheel (a turn of the wheel over it goes to the widgets around it, so that a scroll area
/// scrolls), and a press beside the thumb puts the thumb there and drags it, as FlatLaf's slider
/// does. Its page step is Java's block increment, a tenth of the range, at least one
/// (BasicSliderUI.scrollByBlock(): (maximum - minimum) / 10, computed without Java's int
/// overflow), which no gesture reaches. Enabled: the binding's isEnabled() and setFieldEnabled()
/// together, as IntSpinBox.
///
/// Deviation from OpenRocket (OpenRocket bug 170): a value beyond the bounds (a file's count, which
/// the extension does not clamp) puts the slider at the bound it passed, and a move brings it in;
/// Java's DefaultBoundedRangeModel refuses such a value when the configurator is made (an
/// IllegalArgumentException, "invalid range properties"), so that OpenRocket's Stop Simulation
/// configurator cannot be opened (StopSimulationConfigurator).
class IntSlider : public BasicSlider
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
