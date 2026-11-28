#include "QtRocket/gui/binding/ColorBinding.h"

#include <memory>
#include <optional>
#include <utility>

#include "QtRocket/gui/binding/Binding.h"
#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"

namespace QtRocket::Gui
{

ColorBinding::ColorBinding(std::shared_ptr<BindingContext> context, ColorSource source)
  : Binding(std::move(context)), m_source(std::move(source))
{
    if (getContext() == nullptr)
    {
        bug("A binding of a property needs a context: a component or object selection");
    }
    if (!m_source.isWritable())
    {
        bug("A colour field needs a setter");
    }
    readState();
}

ColorBinding::~ColorBinding() = default;

bool ColorBinding::readState()
{
    const BindingContext&      context = *getContext();
    const std::optional<Color> value   = m_source.getValue(context);
    const bool                 enabled = m_source.isEnabled(context);
    const bool                 changed = value != m_value || enabled != m_enabled;
    m_value                            = value;
    m_enabled                          = enabled;
    return changed;
}

bool ColorBinding::setColor(const std::optional<Color>& color)
{
    if (!isWidgetWriteAllowed() || color == m_value)
    {
        return false;
    }
    // The selection's event (or its own refresh) updates the cache and tells the listeners, one
    // of which may drop the last owner of this binding.
    const std::shared_ptr<Binding> keepAlive = weak_from_this().lock();
    m_source.set(*getContext(), color);
    return true;
}

ColorSource componentColorSource()
{
    return ColorSource::of<RocketComponent>({
        .get = [](const RocketComponent& component) { return component.getColor(); },
        .set = [](RocketComponent&            component,
                  const std::optional<Color>& color) { component.setColor(color); },
    });
}

}  // namespace QtRocket::Gui
