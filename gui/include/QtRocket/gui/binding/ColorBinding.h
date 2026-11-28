#pragma once

#include <memory>
#include <optional>

#include "QtRocket/gui/binding/Binding.h"
#include "QtRocket/gui/binding/BindingContext.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/util/Color.h"

namespace QtRocket::Gui
{

/// The source of a colour that may be unset (the core's null colour, std::nullopt: "use the
/// default", whatever the default is where the colour is shown).
using ColorSource = PropertySource<std::optional<Color>>;

/// The model of a colour field (widgets/ColorChooserButton with its hex text field): the
/// configuration dialog's 2D figure colour of a component (Milestone 5's Appearance tab, "Component
/// color"). OpenRocket has no model for it: AppearancePanel's ColorActionListener and
/// HexColorListener (swing gui/configdialog/AppearancePanel.java:156-227) call the component's
/// setColor() themselves, and its change listener shows the colour again.
///
/// value() is the source's colour of the main component; nullopt (isDefault()) means the default
/// colour, which the widget resolves (for a component's figure colour: the class's default colour
/// of the preferences, Java's SwingPreferences.getDefaultColor()). setColor() is the field's write:
/// it sets the colour on every selected component (ComponentSelection::apply(); Java's setColor()
/// forwards it to the config listeners, so a multi-edit colours every selected component), unless
/// it is value() already (the red, green, blue and alpha values; nullopt equals nullopt), so that
/// in a multi-edit choosing the main component's colour leaves the others alone. The binding caches
/// the colour and the enabled state, re-reads them once per event of the rocket and tells its
/// listeners when they changed.
///
/// Over an ObjectSelection (a source of PropertySource::ofObject()), the main component and the
/// selected components are its one object (a colour of the preferences or of a document's
/// preferences).
///
/// Deviations from OpenRocket: setColor() is a widget write, dropped while the binding notifies
/// and once the selection is invalid (Java's listeners have no such guard: its colour button
/// writes back the colour its own refresh shows, OpenRocket bug 56, and its hex field writes the
/// main component's colour again to every selected component on each Enter or focus loss); a
/// write of the main component's own colour is skipped where Java's setColor() still forwards it
/// to the config listeners. A source without a setter is a BugError, as is a source whose
/// getChecked gives an Error (only a DoubleBinding shows one).
class ColorBinding final : public Binding
{
public:
    /// A binding of @p source over @p context, the components of a ComponentSelection or the object
    /// of an ObjectSelection.
    /// @throws BugError when @p context is null, the source has no setter, or the source cannot
    ///         read the context's main component or object
    ColorBinding(std::shared_ptr<BindingContext> context, ColorSource source);

    ~ColorBinding() override;
    ColorBinding(const ColorBinding&)            = delete;
    ColorBinding& operator=(const ColorBinding&) = delete;
    ColorBinding(ColorBinding&&)                 = delete;
    ColorBinding& operator=(ColorBinding&&)      = delete;

    /// The cached colour of the main component, nullopt for the default; once the selection is
    /// invalid, the last colour read.
    [[nodiscard]] const std::optional<Color>& value() const noexcept { return m_value; }

    /// Whether value() is the default (no colour of its own: Java's null).
    [[nodiscard]] bool isDefault() const noexcept { return !m_value.has_value(); }

    /// Whether the field can be edited: the source's isEnabled of the main component (true
    /// without one); false once the selection is invalid.
    [[nodiscard]] bool isEnabled() const noexcept { return isValid() && m_enabled; }

    /// The field's write (see the class comment): sets @p color (nullopt: the default) on every
    /// selected component unless it is value(); false, with nothing set, then, while firing and
    /// once the selection is invalid.
    bool setColor(const std::optional<Color>& color);

protected:
    bool readState() override;

private:
    ColorSource          m_source;
    std::optional<Color> m_value;
    bool                 m_enabled{true};
};

/// The source of a component's 2D figure colour (RocketComponent::getColor() and setColor(), Java's
/// "Color" of AppearancePanel's ColorActionListener; nullopt: the class's default colour).
[[nodiscard]] ColorSource componentColorSource();

}  // namespace QtRocket::Gui
