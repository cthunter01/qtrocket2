#include "QtRocket/gui/util/DesignScaling.h"

#include <span>
#include <vector>

#include <QString>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/ComponentScaler.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

using ScaleScope = UserPrompts::ScaleScope;

/// The components @p ids name in @p rocket, in their order; an id not in the rocket is left out.
template <class Tree>
[[nodiscard]] auto componentsOf(Tree& rocket, std::span<const Uuid> ids)
{
    std::vector<decltype(rocket.findComponent(ids.front()))> components;
    components.reserve(ids.size());
    for (const Uuid& id : ids)
    {
        if (auto* const component = rocket.findComponent(id); component != nullptr)
        {
            components.push_back(component);
        }
    }
    return components;
}

/// A symmetric component's diameter as init() reads it: the larger of twice its fore and twice
/// its aft radius (MathUtil.max).
[[nodiscard]] double diameterOf(const SymmetricComponent& component)
{
    return MathUtil::max(component.getForeRadius() * 2, component.getAftRadius() * 2);
}

/// The size init() reads of the one selected component @p component.
[[nodiscard]] double sizeOf(const RocketComponent& component)
{
    if (const auto* const symmetric = dynamic_cast<const SymmetricComponent*>(&component))
    {
        return diameterOf(*symmetric);
    }
    if (dynamic_cast<const ParallelStage*>(&component) != nullptr ||
        dynamic_cast<const PodSet*>(&component) != nullptr)
    {
        return component.getRadiusOffset();
    }
    return component.getLength();
}

/// Whether @p component makes init() choose "Entire rocket": the rocket, or an axial stage that
/// is no parallel stage (a booster set).
[[nodiscard]] bool asksForTheEntireRocket(const RocketComponent& component)
{
    return dynamic_cast<const Rocket*>(&component) != nullptr ||
           (dynamic_cast<const AxialStage*>(&component) != nullptr &&
            dynamic_cast<const ParallelStage*>(&component) == nullptr);
}

/// Java's range check at the start of doScale(), !(SCALE_MIN <= mul && mul <= SCALE_MAX), which a
/// NaN fails too.
void requireMultiplierInRange(double multiplier)
{
    const bool inRange = UserPrompts::ScaleChoice::kMinimumMultiplier <= multiplier &&
                         multiplier <= UserPrompts::ScaleChoice::kMaximumMultiplier;
    if (!inRange)
    {
        bug("The scale's multiplier is outside the scale dialog's range, 1 % to 10000 %");
    }
}

/// Steps 1 to 3 of apply() (see the class comment) over @p selection.
void scaleInOneUndoStep(OpenRocketDocument& document, std::span<RocketComponent* const> selection,
                        const UserPrompts::ScaleChoice& choice)
{
    Rocket& rocket = document.getRocket();
    // OpenRocket bug 68: the undo item starts while the rocket's events are on and ends after
    // both events, so that the document hears of the scale inside it and the step is the
    // scale's. (Java's doScale() starts and stops it while the events are off: its stopUndo()
    // finds the document clean, and the events that follow label the step with the description
    // that was in force before.)
    document.startUndo(QtStrings::toUtf8(DesignScaling::undoDescription(choice.scope)));
    try
    {
        rocket.enableEvents(false);
        try
        {
            ComponentScaler::scaleDesign(rocket, DesignScaling::scalerScope(choice.scope),
                                         selection, choice.multiplier, choice.scaleMass,
                                         choice.scaleOffsets);
        }
        catch (...)
        {
            rocket.enableEvents(true);
            throw;
        }
        // rocket.enableEvents(true) fires AEROMASS_CHANGE, then the dialog's own.
        rocket.enableEvents(true);
        rocket.fireComponentChangeEvent(ComponentChangeEvent::kAeromassChange);
    }
    catch (...)
    {
        document.stopUndo();
        throw;
    }
    document.stopUndo();
}

}  // namespace

UserPrompts::ScaleRequest DesignScaling::request(const Rocket&         rocket,
                                                 std::span<const Uuid> selection,
                                                 bool                  onlySelection)
{
    const std::vector<const RocketComponent*> selected = componentsOf(rocket, selection);
    UserPrompts::ScaleRequest                 request;
    request.scopes           = scopes(selected, onlySelection);
    request.initialScope     = initialScope(request.scopes, selected);
    request.initialSize      = initialSize(rocket, selected);
    request.scaleMassEnabled = isMassScalable(rocket);
    return request;
}

UserPrompts::ScaleRequest DesignScaling::scaleFinRequest(const Rocket& rocket, const Uuid& finSet)
{
    // new ScaleDialog(document, List.of(finset), window, true).
    return request(rocket, std::span<const Uuid>(&finSet, 1), true);
}

std::vector<UserPrompts::ScaleScope> DesignScaling::scopes(
    std::span<const RocketComponent* const> selection, bool onlySelection)
{
    std::vector<ScaleScope> options;
    if (!onlySelection)
    {
        options.push_back(ScaleScope::ROCKET);
    }
    bool subPartsPresent = false;
    for (const RocketComponent* const component : selection)
    {
        if (component->getChildCount() > 0)
        {
            subPartsPresent = true;
            break;
        }
    }
    if (subPartsPresent)
    {
        options.push_back(ScaleScope::SUBSELECTION);
    }
    if (!selection.empty())
    {
        options.push_back(ScaleScope::SELECTION);
    }
    return options;
}

UserPrompts::ScaleScope DesignScaling::initialScope(
    std::span<const ScaleScope> scopes, std::span<const RocketComponent* const> selection)
{
    if (scopes.empty())
    {
        bug("The scale dialog offers at least one scope");
    }
    // "Select the 'scale component / scale selection and all subcomponents' if a component is
    // selected".
    if (scopes.size() > 1 && !selection.empty())
    {
        bool entireRocket = false;
        for (const RocketComponent* const component : selection)
        {
            if (asksForTheEntireRocket(*component))
            {
                entireRocket = true;
                break;
            }
        }
        if (!entireRocket)
        {
            return scopes[1];
        }
    }
    return scopes.front();
}

double DesignScaling::initialSize(const Rocket&                           rocket,
                                  std::span<const RocketComponent* const> selection)
{
    double size = 0;
    if (selection.size() == 1)
    {
        size = sizeOf(*selection.front());
    }
    else
    {
        // OpenRocket bug 71: the largest diameter, where Java keeps the last one it reads.
        for (const RocketComponent& component : rocket.subtree(true))
        {
            if (const auto* const symmetric = dynamic_cast<const SymmetricComponent*>(&component))
            {
                size = MathUtil::max(size, diameterOf(*symmetric));
            }
        }
    }
    if (size < kSmallestInitialSize)
    {
        const Unit& unit = unitGroup(UnitGroupId::LENGTH).getDefaultUnit();
        size             = unit.fromUnit(unit.round(unit.toUnit(kDefaultInitialSize)));
    }
    return size;
}

bool DesignScaling::isMassScalable(const Rocket& rocket)
{
    for (const RocketComponent& component : rocket.subtree(true))
    {
        if (dynamic_cast<const MassComponent*>(&component) != nullptr ||
            component.isMassOverridden())
        {
            return true;
        }
    }
    return false;
}

QString DesignScaling::undoDescription(UserPrompts::ScaleScope scope)
{
    switch (scope)
    {
        case ScaleScope::ROCKET:
            //: ScaleDialog.undo.scaleRocket
            return tr("Scale rocket");
        case ScaleScope::SUBSELECTION:
            //: ScaleDialog.undo.scaleComponents
            return tr("Scale components");
        case ScaleScope::SELECTION:
            //: ScaleDialog.undo.scaleComponent
            return tr("Scale component");
    }
    QTROCKET_UNREACHABLE();
}

ComponentScaler::Scope DesignScaling::scalerScope(UserPrompts::ScaleScope scope)
{
    switch (scope)
    {
        case ScaleScope::ROCKET:
            return ComponentScaler::Scope::ROCKET;
        case ScaleScope::SUBSELECTION:
            return ComponentScaler::Scope::SUBSELECTION;
        case ScaleScope::SELECTION:
            return ComponentScaler::Scope::SELECTION;
    }
    QTROCKET_UNREACHABLE();
}

bool DesignScaling::apply(OpenRocketDocument& document, std::span<const Uuid> selection,
                          const UserPrompts::ScaleChoice& choice)
{
    requireMultiplierInRange(choice.multiplier);
    // OpenRocket bug 69: a scale by 100 % does nothing at all (Java's doScale() returns before
    // its undo item, but the Scale button fires its two events all the same).
    if (ComponentScaler::isIdentity(choice.multiplier))
    {
        return false;
    }
    const std::vector<RocketComponent*> selected = componentsOf(document.getRocket(), selection);
    if (choice.scope != ScaleScope::ROCKET && selected.empty())
    {
        return false;  // the selection went while the dialog was open
    }
    scaleInOneUndoStep(document, selected, choice);
    return true;
}

bool DesignScaling::applyScaleFin(OpenRocketDocument& document, const Uuid& mainFinSet,
                                  std::span<const Uuid>           otherFinSets,
                                  const UserPrompts::ScaleChoice& choice)
{
    if (choice.scope != ScaleScope::SELECTION)
    {
        bug("Scale Fin scales the selected fin sets only");
    }
    std::vector<Uuid> finSets{mainFinSet};
    finSets.insert(finSets.end(), otherFinSets.begin(), otherFinSets.end());
    return apply(document, finSets, choice);
}

}  // namespace QtRocket::Gui
