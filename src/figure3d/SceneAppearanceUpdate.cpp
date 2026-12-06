#include "QtRocket/figure3d/SceneAppearanceUpdate.h"

#include <array>
#include <optional>
#include <span>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Uuid.h"

// Port of OpenRocket's swing/src/main/java/info/openrocket/swing/gui/figure3d/scene/orchestration/
// RocketSceneSynchronizer.java's appearance-only update (commit 5f164fd0e: PendingAppearanceUpdate,
// queueAppearanceUpdate(), updateComponentAppearanceWithCache(), updateComponentAppearanceRole()),
// with the subjects captured again (SceneAppearanceUpdate.h).

namespace QtRocket
{
namespace
{

/// ComponentAppearanceRole.values().
constexpr std::array kRoles{ComponentAppearanceRole::PRIMARY, ComponentAppearanceRole::SECONDARY};

/// Whether @p object draws the role @p role of the component @p componentId
/// (obj.getAppearanceSourceComponent() == component && getAppearanceRole(obj) == role).
[[nodiscard]] bool drawsRole(const SceneObject& object, const Uuid& componentId,
                             ComponentAppearanceRole role)
{
    return object.getAppearanceSourceId() == componentId &&
           object.getEffectiveAppearanceRole() == role;
}

/// updateComponentAppearanceRole(): the role's material of the first object drawing it, updated
/// from @p appearances, given to every object drawing it; nothing when no object draws it.
void updateRole(std::span<SceneObject> objects, const Uuid& componentId,
                const ComponentAppearancesSnapshot& appearances, ComponentAppearanceRole role,
                const Material3DFactory::TextureLoadCheck& loads)
{
    // A component's instances share one appearance per material role in Java: update it once.
    std::optional<Material3D> updated;
    for (const SceneObject& object : objects)
    {
        if (drawsRole(object, componentId, role))
        {
            updated.emplace(object.getMaterial());
            break;
        }
    }
    if (!updated.has_value())
    {
        return;
    }
    Material3DFactory::updateFrom(*updated, appearances.forRole(role), loads);

    for (SceneObject& object : objects)
    {
        if (drawsRole(object, componentId, role))
        {
            object.setMaterial(*updated);
        }
    }
}

}  // namespace

SceneAppearanceUpdate SceneAppearanceUpdate::capture(const RocketComponent& component)
{
    return {.componentId      = component.getId(),
            .appearances      = Material3DFactory::captureComponentAppearances(component),
            .componentSubject = MaterialSubject::ofComponent(component),
            .motorSubject     = MaterialSubject::ofMotor(component)};
}

void SceneAppearanceUpdate::applyTo(std::span<SceneObject>                     objects,
                                    const Material3DFactory::TextureLoadCheck& loads) const
{
    for (const ComponentAppearanceRole role : kRoles)
    {
        updateRole(objects, componentId, appearances, role, loads);
    }

    // The figure colour Java reads live, a motor's through its mount.
    for (SceneObject& object : objects)
    {
        if (object.getComponentId() == componentId)
        {
            object.setMaterialSubject(object.isMotor() ? motorSubject : componentSubject);
        }
    }
}

}  // namespace QtRocket
