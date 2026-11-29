#include "QtRocket/gui/binding/AppearanceEditing.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/gui/binding/ColorBinding.h"
#include "QtRocket/gui/binding/ComponentSelection.h"
#include "QtRocket/gui/binding/PropertySource.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/DefaultAppearance.h"
#include "QtRocket/rocket/InsideColorComponent.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

using Side = AppearanceEditing::Side;

/// @p selection, which must be a valid selection.
[[nodiscard]] const ComponentSelection& validSelection(
    const std::shared_ptr<ComponentSelection>& selection)
{
    if (selection == nullptr || !selection->isValid())
    {
        bug("The appearance editing needs a valid component selection");
    }
    return *selection;
}

[[nodiscard]] bool isInsideColor(const RocketComponent& component)
{
    return dynamic_cast<const InsideColorComponent*>(&component) != nullptr;
}

/// The inside-appearance handler of @p component.
/// @throws BugError when it is no InsideColorComponent
[[nodiscard]] InsideColorComponentHandler& handlerOf(RocketComponent& component)
{
    auto* inside = dynamic_cast<InsideColorComponent*>(&component);
    if (inside == nullptr)
    {
        bug("An inside appearance of a component that has none");
    }
    return inside->getInsideColorComponentHandler();
}

/// The appearance of @p side of @p component (nullopt: the default).
[[nodiscard]] const std::optional<Appearance>& appearanceOf(const RocketComponent& component,
                                                            Side                   side)
{
    if (side == Side::OUTSIDE)
    {
        return component.getAppearance();
    }
    const auto* inside = dynamic_cast<const InsideColorComponent*>(&component);
    if (inside == nullptr)
    {
        bug("An inside appearance of a component that has none");
    }
    return inside->getInsideColorComponentHandler().getInsideAppearance();
}

/// Sets the appearance of @p side of @p component (Java: setAppearance(), or the handler's
/// setInsideAppearance()), which fires NONFUNCTIONAL_CHANGE.
void writeAppearance(RocketComponent& component, Side side, std::optional<Appearance> appearance)
{
    if (side == Side::OUTSIDE)
    {
        component.setAppearance(std::move(appearance));
    }
    else
    {
        handlerOf(component).setInsideAppearance(std::move(appearance));
    }
}

/// AppearanceBuilder's defaults as an Appearance (Java: new AppearanceBuilder().getAppearance(),
/// the panel's "previous user selected appearance" of a component without one).
[[nodiscard]] Appearance builderDefaults()
{
    const AppearanceBuilder defaults;
    return defaults.getAppearance();
}

}  // namespace

AppearanceEditing::AppearanceEditing(const std::shared_ptr<ComponentSelection>& selection)
  : m_rocket(&validSelection(selection).getRocket())
{
    const RocketComponent&                  selected = selection->getMain();
    const std::span<RocketComponent* const> others   = selection->getOthers();
    // Java: allInsideColor, the main component and every config listener (AppearancePanel.java:
    // 256-265).
    m_hasInside = isInsideColor(selected) &&
                  std::ranges::all_of(
                      others, [](const RocketComponent* other) { return isInsideColor(*other); });
    m_entries.reserve(others.size() + 1);
    for (const RocketComponent* other : others)
    {
        Entry& entry = m_entries.emplace_back();
        entry.id     = other->getId();
        seed(entry, *other, false);
    }
    Entry& mainEntry = m_entries.emplace_back();
    mainEntry.id     = selected.getId();
    seed(mainEntry, selected, true);
    m_rocketConnection = m_rocket->addComponentChangeListener(
        [this](const ComponentChangeEvent& event) { componentChanged(event); });
}

AppearanceEditing::~AppearanceEditing() = default;

bool AppearanceEditing::isValid() const noexcept
{
    return !m_ended && m_rocketConnection.connected();
}

void AppearanceEditing::checkValid() const
{
    if (!isValid())
    {
        bug("The appearance editing is used after it ended");
    }
}

void AppearanceEditing::checkSide(Side side) const
{
    if (side == Side::INSIDE && !m_hasInside)
    {
        bug("The selection has no inside appearance: not every component is an "
            "InsideColorComponent");
    }
}

void AppearanceEditing::seed(Entry& entry, const RocketComponent& component, bool isMain) const
{
    // The shine Java's panel shows while a section uses the default (AppearancePanel.java:761-763,
    // in either section): that of the outside appearance the panel remembers.
    const std::optional<Appearance>& outside = component.getAppearance();
    const double                     previousShine =
        outside.has_value() ? outside->getShine() : builderDefaults().getShine();
    for (const Side side : kAllSides)
    {
        if (side == Side::INSIDE && !m_hasInside)
        {
            continue;
        }
        const std::size_t index = indexOf(side);
        if (entry.builders.at(index) == nullptr)
        {
            entry.builders.at(index) = std::make_unique<AppearanceBuilder>();
        }
        AppearanceBuilder&               builder    = *entry.builders.at(index);
        const std::optional<Appearance>& appearance = appearanceOf(component, side);
        if (appearance.has_value())
        {
            builder.setAppearance(appearance);
            entry.remembered.at(index) = *appearance;
        }
        else if (isMain)
        {
            // C19: the main component's builder starts from its default (Java: from the default
            // with its texture, AppearancePanel.java:244-246 and 270-272).
            builder.setAppearance(DefaultAppearance::of(component).withoutTexture());
            builder.setShine(previousShine);
            entry.remembered.at(index) = builderDefaults();
        }
        else
        {
            // Java: new AppearanceBuilder(null) for a config listener
            // (AppearancePanel.java:250-253).
            builder.setAppearance(std::nullopt);
            entry.remembered.at(index) = builderDefaults();
        }
    }
}

std::vector<Uuid> AppearanceEditing::componentIds() const
{
    std::vector<Uuid> ids;
    ids.reserve(m_entries.size());
    for (const Entry& entry : m_entries)
    {
        ids.push_back(entry.id);
    }
    return ids;
}

const AppearanceEditing::Entry& AppearanceEditing::entryOf(const Uuid& id) const
{
    for (const Entry& entry : m_entries)
    {
        if (entry.id == id)
        {
            return entry;
        }
    }
    bug("The component is not one the appearance editing edits");
}

const AppearanceBuilder& AppearanceEditing::builder(Side side) const
{
    return builderOf(mainId(), side);
}

const AppearanceBuilder& AppearanceEditing::builderOf(const Uuid& id, Side side) const
{
    checkSide(side);
    return *entryOf(id).builders.at(indexOf(side));
}

const Appearance& AppearanceEditing::rememberedOf(const Uuid& id, Side side) const
{
    checkSide(side);
    const std::optional<Appearance>& remembered = entryOf(id).remembered.at(indexOf(side));
    QTROCKET_ASSERT(remembered.has_value());
    return *remembered;
}

RocketComponent& AppearanceEditing::mainComponent() const
{
    checkValid();
    RocketComponent* component = m_rocket->findComponent(mainId());
    if (component == nullptr)
    {
        bug("The main component of the appearance editing has gone");
    }
    return *component;
}

std::vector<AppearanceEditing::Target> AppearanceEditing::targets()
{
    checkValid();
    std::vector<Target> found;
    found.reserve(m_entries.size());
    for (Entry& entry : m_entries)
    {
        // A component that has gone without a TREE change reaching the model yet (the rocket's
        // events disabled) is left out; the main one may not go.
        if (RocketComponent* component = m_rocket->findComponent(entry.id))
        {
            found.push_back({.component = component, .entry = &entry});
        }
    }
    if (found.empty() || found.back().entry != &m_entries.back())
    {
        bug("The main component of the appearance editing has gone");
    }
    return found;
}

void AppearanceEditing::applyToEach(const std::function<void(std::span<const Target>)>& f)
{
    const std::vector<Target> found  = targets();
    Rocket&                   rocket = *m_rocket;
    // One merged event, as ComponentSelection::applyToEach(); a second freeze is a BugError.
    const bool          freeze = !rocket.isFrozen();
    const std::uint64_t events = m_eventCount;
    // A listener of the thaw's event may destroy the model (a dialog that closes on it).
    const std::weak_ptr<const bool> alive = m_lifetime;
    if (freeze)
    {
        rocket.freeze();
    }
    try
    {
        f(found);
    }
    catch (...)
    {
        if (freeze)
        {
            rocket.thaw();
        }
        throw;
    }
    // The thaw's event may end the model, or refresh it (a slot's TREE change): found is not
    // used after it.
    if (freeze)
    {
        rocket.thaw();
    }
    if (alive.expired())
    {
        return;
    }
    if (m_eventCount == events && isValid())
    {
        m_changed.emit();
    }
}

void AppearanceEditing::edit(Side side, const std::function<void(AppearanceBuilder&)>& change)
{
    checkSide(side);
    const std::size_t index = indexOf(side);
    applyToEach([side, index, &change](std::span<const Target> found) {
        // Every builder first, then every component (Java: the builder forwards the setter to
        // its listeners' builders, then its change listener writes the components).
        for (const Target& target : found)
        {
            change(*target.entry->builders.at(index));
        }
        for (const Target& target : found)
        {
            writeAppearance(*target.component, side,
                            target.entry->builders.at(index)->getAppearance());
        }
    });
}

bool AppearanceEditing::usesDefault(Side side) const
{
    checkSide(side);
    return !appearanceOf(mainComponent(), side).has_value();
}

void AppearanceEditing::setUseDefault(Side side, bool useDefault)
{
    checkSide(side);
    const std::size_t index = indexOf(side);
    applyToEach([side, index, useDefault](std::span<const Target> found) {
        for (const Target& target : found)
        {
            Entry&             entry   = *target.entry;
            AppearanceBuilder& builder = *entry.builders.at(index);
            const bool         own     = appearanceOf(*target.component, side).has_value();
            if (useDefault && own)
            {
                // Java: previousUserSelectedAppearance = builder.getAppearance() (the main
                // component's only), and the builders the default (the MAIN component's: bug 59).
                entry.remembered.at(index) = builder.getAppearance();
                builder.setAppearance(DefaultAppearance::of(*target.component).withoutTexture());
            }
            else if (!useDefault && !own)
            {
                // Java gives every builder the MAIN component's previous appearance.
                builder.setAppearance(entry.remembered.at(index));
            }
        }
        for (const Target& target : found)
        {
            // OpenRocket bug 59, fixed: nullopt for every selected component (Java gives the
            // others the main component's default as an explicit appearance). OpenRocket bug
            // 60, fixed: the inside section's box writes the inside appearance (Java's writes
            // the OUTSIDE one of every component, AppearancePanel.java:616 and 621).
            writeAppearance(*target.component, side,
                            useDefault ? std::nullopt
                                       : std::optional<Appearance>(
                                             target.entry->builders.at(index)->getAppearance()));
        }
    });
}

void AppearanceEditing::setPaint(Side side, const Color& paint)
{
    edit(side, [&paint](AppearanceBuilder& builder) { builder.setPaint(paint); });
}

void AppearanceEditing::setShine(Side side, double shine)
{
    edit(side, [shine](AppearanceBuilder& builder) { builder.setShine(shine); });
}

void AppearanceEditing::setOpacity(Side side, double opacity)
{
    // Each builder's own paint takes the alpha (Java then forwards the main component's paint).
    edit(side, [opacity](AppearanceBuilder& builder) { builder.setOpacity(opacity); });
}

void AppearanceEditing::setOpacityAffectsTexture(Side side, bool opacityAffectsTexture)
{
    edit(side, [opacityAffectsTexture](AppearanceBuilder& builder) {
        builder.setOpacityAffectsTexture(opacityAffectsTexture);
    });
}

void AppearanceEditing::setScaleX(Side side, double scaleX)
{
    edit(side, [scaleX](AppearanceBuilder& builder) { builder.setScaleX(scaleX); });
}

void AppearanceEditing::setScaleY(Side side, double scaleY)
{
    edit(side, [scaleY](AppearanceBuilder& builder) { builder.setScaleY(scaleY); });
}

void AppearanceEditing::setOffsetU(Side side, double offsetU)
{
    edit(side, [offsetU](AppearanceBuilder& builder) { builder.setOffsetU(offsetU); });
}

void AppearanceEditing::setOffsetV(Side side, double offsetV)
{
    edit(side, [offsetV](AppearanceBuilder& builder) { builder.setOffsetV(offsetV); });
}

void AppearanceEditing::setCenterU(Side side, double centerU)
{
    edit(side, [centerU](AppearanceBuilder& builder) { builder.setCenterU(centerU); });
}

void AppearanceEditing::setCenterV(Side side, double centerV)
{
    edit(side, [centerV](AppearanceBuilder& builder) { builder.setCenterV(centerV); });
}

void AppearanceEditing::setRotation(Side side, double rotation)
{
    edit(side, [rotation](AppearanceBuilder& builder) { builder.setRotation(rotation); });
}

void AppearanceEditing::setEdgeMode(Side side, Decal::EdgeMode edgeMode)
{
    edit(side, [edgeMode](AppearanceBuilder& builder) { builder.setEdgeMode(edgeMode); });
}

void AppearanceEditing::setImage(Side side, std::optional<std::string> image)
{
    edit(side, [&image](AppearanceBuilder& builder) { builder.setImage(image); });
}

void AppearanceEditing::resetTextureTransforms(Side side)
{
    // Java: scale x 1, scale y 1, offset u 0, offset v 0, rotation 0, through the fields' models.
    edit(side, [](AppearanceBuilder& builder) {
        builder.batch([&builder] {
            builder.setScaleX(1);
            builder.setScaleY(1);
            builder.setOffsetU(0);
            builder.setOffsetV(0);
            builder.setRotation(0);
        });
    });
}

bool AppearanceEditing::isSeparateInsideOutside() const
{
    checkSide(Side::INSIDE);
    return handlerOf(mainComponent()).isSeparateInsideOutside();
}

void AppearanceEditing::setSeparateInsideOutside(bool separate)
{
    checkSide(Side::INSIDE);
    applyToEach([separate](std::span<const Target> found) {
        for (const Target& target : found)
        {
            handlerOf(*target.component).setSeparateInsideOutside(separate);
        }
    });
}

bool AppearanceEditing::isEdgesSameAsInside() const
{
    checkSide(Side::INSIDE);
    return handlerOf(mainComponent()).isEdgesSameAsInside();
}

void AppearanceEditing::setEdgesSameAsInside(bool edgesSameAsInside)
{
    checkSide(Side::INSIDE);
    applyToEach([edgesSameAsInside](std::span<const Target> found) {
        for (const Target& target : found)
        {
            handlerOf(*target.component).setEdgesSameAsInside(edgesSameAsInside);
        }
    });
}

void AppearanceEditing::refresh()
{
    if (!isValid())
    {
        return;
    }
    if (m_rocket->findComponent(mainId()) == nullptr)
    {
        end();  // an undo of adding it, or a removal
        return;
    }
    // The others that have gone are left out (the main entry is the last one).
    const auto lastOther = std::prev(m_entries.end());
    const auto kept      = std::remove_if(m_entries.begin(), lastOther, [this](const Entry& entry) {
        return m_rocket->findComponent(entry.id) == nullptr;
    });
    m_entries.erase(kept, lastOther);
    for (std::size_t i = 0; i < m_entries.size(); ++i)
    {
        const bool             isMain    = i + 1 == m_entries.size();
        const RocketComponent* component = m_rocket->findComponent(m_entries[i].id);
        QTROCKET_ASSERT(component != nullptr);
        seed(m_entries[i], *component, isMain);
    }
    m_changed.emit();
}

void AppearanceEditing::componentChanged(const ComponentChangeEvent& event)
{
    ++m_eventCount;
    // Rocket::loadFrom() (undo, redo) replaced every component; a TREE change may have taken one
    // out: read them all again by id.
    if (event.isTreeChange() || event.isUndoChange())
    {
        refresh();
        return;
    }
    m_changed.emit();
}

void AppearanceEditing::end() noexcept
{
    m_ended = true;
    m_rocketConnection.disconnect();
    m_changed.disconnectAll();
}

void AppearanceEditing::release() noexcept
{
    if (!m_ended)
    {
        end();
    }
}

// ------------------------------------------------------------------------------ the sources

namespace
{

/// Whether the fields of @p side are enabled (Java: mDefault.addEnableComponent(field, false)).
[[nodiscard]] std::function<bool(const AppearanceEditing&)> sectionEnabled(Side side)
{
    return [side](const AppearanceEditing& editing) { return !editing.usesDefault(side); };
}

/// A number of the section @p side: @p get of its builder, @p set of the model.
[[nodiscard]] DoubleSource numberSource(Side side,
                                        double (AppearanceBuilder::*get)() const noexcept,
                                        void (AppearanceEditing::*set)(Side, double))
{
    return DoubleSource::ofObject<AppearanceEditing>({
        .get = [side,
                get](const AppearanceEditing& editing) { return (editing.builder(side).*get)(); },
        .set = [side, set](AppearanceEditing& editing,
                           const double&      value) { (editing.*set)(side, value); },
        .isEnabled = sectionEnabled(side),
    });
}

}  // namespace

ColorSource AppearanceEditing::paintSource(Side side)
{
    return ColorSource::ofObject<AppearanceEditing>({
        .get =
            [side](const AppearanceEditing& editing) {
                return std::optional<Color>(editing.builder(side).getPaint());
            },
        .set =
            [side](AppearanceEditing& editing, const std::optional<Color>& paint) {
                if (!paint.has_value())
                {
                    bug("An appearance's paint has no default");
                }
                editing.setPaint(side, *paint);
            },
        .isEnabled = sectionEnabled(side),
    });
}

DoubleSource AppearanceEditing::shineSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getShine, &AppearanceEditing::setShine);
}

DoubleSource AppearanceEditing::opacitySource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getOpacity, &AppearanceEditing::setOpacity);
}

BoolSource AppearanceEditing::opacityAffectsTextureSource(Side side)
{
    return BoolSource::ofObject<AppearanceEditing>({
        .get =
            [side](const AppearanceEditing& editing) {
                return editing.builder(side).isOpacityAffectsTexture();
            },
        .set = [side](AppearanceEditing& editing,
                      const bool& affects) { editing.setOpacityAffectsTexture(side, affects); },
        .isEnabled = sectionEnabled(side),
    });
}

DoubleSource AppearanceEditing::scaleXSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getScaleX, &AppearanceEditing::setScaleX);
}

DoubleSource AppearanceEditing::scaleYSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getScaleY, &AppearanceEditing::setScaleY);
}

DoubleSource AppearanceEditing::offsetUSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getOffsetU, &AppearanceEditing::setOffsetU);
}

DoubleSource AppearanceEditing::offsetVSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getOffsetV, &AppearanceEditing::setOffsetV);
}

DoubleSource AppearanceEditing::rotationSource(Side side)
{
    return numberSource(side, &AppearanceBuilder::getRotation, &AppearanceEditing::setRotation);
}

EnumSource<Decal::EdgeMode> AppearanceEditing::edgeModeSource(Side side)
{
    return EnumSource<Decal::EdgeMode>::ofObject<AppearanceEditing>({
        .get =
            [side](const AppearanceEditing& editing) {
                return editing.builder(side).getEdgeMode();
            },
        .set       = [side](AppearanceEditing&     editing,
                            const Decal::EdgeMode& mode) { editing.setEdgeMode(side, mode); },
        .isEnabled = sectionEnabled(side),
    });
}

BoolSource AppearanceEditing::useDefaultSource(Side side)
{
    return BoolSource::ofObject<AppearanceEditing>({
        .get = [side](const AppearanceEditing& editing) { return editing.usesDefault(side); },
        .set = [side](AppearanceEditing& editing,
                      const bool&        useDefault) { editing.setUseDefault(side, useDefault); },
    });
}

BoolSource AppearanceEditing::separateInsideOutsideSource()
{
    return BoolSource::ofObject<AppearanceEditing>({
        .get = [](const AppearanceEditing& editing) { return editing.isSeparateInsideOutside(); },
        .set = [](AppearanceEditing& editing,
                  const bool&        separate) { editing.setSeparateInsideOutside(separate); },
    });
}

BoolSource AppearanceEditing::edgesSameAsInsideSource()
{
    return BoolSource::ofObject<AppearanceEditing>({
        .get = [](const AppearanceEditing& editing) { return editing.isEdgesSameAsInside(); },
        .set = [](AppearanceEditing& editing,
                  const bool&        inside) { editing.setEdgesSameAsInside(inside); },
        .isEnabled =
            [](const AppearanceEditing& editing) { return editing.isSeparateInsideOutside(); },
    });
}

}  // namespace QtRocket::Gui
