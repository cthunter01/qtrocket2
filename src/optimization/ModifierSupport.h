#pragma once

// What ComponentModifier and FlightConfigurationModifier share: finding the modified component in
// the rocket of a simulation by its id. Private to src/optimization.

#include <expected>
#include <format>

#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::ModifierSupport
{

/// Java's OptimizationException "Could not find component of type <class> with correct ID"
/// (GenericComponentModifier.java:56-57, FlightConfigurationModifier.java:74-75), with the Java
/// class name of @p kind.
[[nodiscard]] inline std::unexpected<Error> componentNotFound(ComponentKind kind)
{
    return fail(
        ErrorCode::NOT_FOUND,
        std::format("Could not find component of type {} with correct ID", className(kind)));
}

/// @p component, which was found by the id of a modifier of a component of @p kind.
/// @throws BugError for a component of the id but not of @p kind (Java: the reflected method
///         refuses an object of another class)
inline void checkModifiedKind(const RocketComponent* component, ComponentKind kind)
{
    if (component != nullptr && component->kind() != kind)
    {
        bug(std::format("The component {} is a {}, not a {}", component->getName(),
                        className(component->kind()), className(kind)));
    }
}

/// The component with @p id in @p rocket, null when there is none (Rocket::findComponent()).
/// @throws BugError for a component of the id but not of @p kind
[[nodiscard]] inline const RocketComponent* findModifiedComponent(const Rocket& rocket,
                                                                  const Uuid&   id,
                                                                  ComponentKind kind)
{
    const RocketComponent* const component = rocket.findComponent(id);
    checkModifiedKind(component, kind);
    return component;
}

/// The component with @p id in @p rocket, null when there is none (Rocket::findComponent()).
/// @throws BugError for a component of the id but not of @p kind
[[nodiscard]] inline RocketComponent* findModifiedComponent(Rocket& rocket, const Uuid& id,
                                                            ComponentKind kind)
{
    RocketComponent* const component = rocket.findComponent(id);
    checkModifiedKind(component, kind);
    return component;
}

}  // namespace QtRocket::ModifierSupport
