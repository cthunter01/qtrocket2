#include "QtRocket/gui/widgets/IntSlider.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>

#include <QPointer>
#include <QScopedValueRollback>
#include <QSlider>
#include <QWidget>

#include "QtRocket/gui/binding/IntBinding.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/widgets/BasicSlider.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Gui
{

namespace
{

/// @p binding, which must not be null.
[[nodiscard]] std::shared_ptr<IntBinding> checkedBinding(std::shared_ptr<IntBinding> binding)
{
    if (binding == nullptr)
    {
        bug("An integer slider needs a binding");
    }
    return binding;
}

/// Java's block increment of a slider from @p minimum to @p maximum: a tenth of the range, at
/// least 1 (Swing's BasicSliderUI.scrollByBlock()), computed without overflow.
[[nodiscard]] int blockIncrement(int minimum, int maximum)
{
    const std::int64_t range = static_cast<std::int64_t>(maximum) - minimum;
    const std::int64_t tenth = std::max<std::int64_t>(range / 10, 1);
    return static_cast<int>(std::min<std::int64_t>(tenth, std::numeric_limits<int>::max()));
}

}  // namespace

IntSlider::IntSlider(std::shared_ptr<IntBinding> binding, QWidget* parent)
  : BasicSlider(parent), m_binding(checkedBinding(std::move(binding)))
{
    // Java's slider model: DefaultBoundedRangeModel(value, 0, minValue, maxValue).
    setRange(m_binding->minimum(), m_binding->maximum());
    setSingleStep(1);
    setPageStep(blockIncrement(m_binding->minimum(), m_binding->maximum()));
    connect(this, &QSlider::valueChanged, this, [this](int position) {
        Guard::run([this, position] { moved(position); }, objectName());
    });
    m_connection =
        m_binding->addChangeListener([this] { Guard::run([this] { refresh(); }, objectName()); });
    refresh();
}

IntSlider::~IntSlider() = default;

void IntSlider::setFieldEnabled(bool enabled)
{
    m_fieldEnabled = enabled;
    setEnabled(m_fieldEnabled && m_binding->isEnabled());
}

void IntSlider::refresh()
{
    const QScopedValueRollback<bool> refreshing(m_refreshing, true);
    setValue(m_binding->value());  // QSlider clamps a value beyond the bounds to the bound
    setEnabled(m_fieldEnabled && m_binding->isEnabled());
}

void IntSlider::moved(int position)
{
    if (m_refreshing)
    {
        return;
    }
    // Java's ValueSliderModel.setValue(): IntegerModel.setValue(newValue). The binding's
    // listeners may drop it, or delete a dialog with deleteLater().
    const std::shared_ptr<IntBinding> binding = m_binding;
    const QPointer<IntSlider>         self(this);
    static_cast<void>(binding->setSpinnerValue(position));
    if (!self.isNull())
    {
        refresh();  // where the value ended up: a write that sets nothing fires nothing
    }
}

}  // namespace QtRocket::Gui
