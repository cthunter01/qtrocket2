#pragma once

#include <span>

#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class RocketComponent;

/// An appearance-only change of one component, captured when the component reports it, and its
/// application to the 3D scene's objects in place (OpenRocket's RocketSceneSynchronizer: its
/// PendingAppearanceUpdate, queueAppearanceUpdate() and updateComponentAppearanceRole(),
/// RocketSceneSynchronizer.java:58-61, 168-176 and 292-330), without a rebuild: a colour, shine,
/// decal or finish edit, or a slider's tick.
///
/// Milestone 6 run 3's synchronizer (H2) decides as Java does which change is appearance-only (a
/// NONFUNCTIONAL change other than a pure GRAPHIC change, or an external component's finish:
/// RocketSceneSynchronizer.java:117-127), captures one update for the event's component and one
/// for each of its configuration listeners (a multi-component edit reports only the primary
/// component, :153-166), and applies them, in order, to the scene's objects on the GUI thread
/// (dropping them when a rebuild is pending, as Java's flush does). An update holds values and the
/// component's id only, so it may outlive the component.
///
/// applyTo():
/// - For each material role, PRIMARY then SECONDARY, of the component's objects
///   (SceneObject::getAppearanceSourceId() and getEffectiveAppearanceRole()): the material of the
///   first such object, updated from the role's appearance (Material3DFactory::updateFrom()), is
///   given to every object of the role, as Java updates the one Appearance3D they share and sets
///   it on each. The texture check is asked once per role, not once per object.
/// - The subject of every object of the component (SceneObject::getComponentId()), captured again:
///   componentSubject for its own objects, motorSubject for the motors grouped with it (a MOTOR
///   object's material is its motor's and stays). Java reads the component's figure colour live
///   when it binds, a motor's through its mount (DefaultMaterialBinder.java:55-56, 132-141), so a
///   mount's new colour shows on its motors in "3D Figure" at once; QtRocket's captured subject
///   needs this (MaterialSubject.h).
struct SceneAppearanceUpdate
{
    /// The component's id.
    Uuid componentId;
    /// AppearanceFactory.captureComponentAppearances(component): both roles' appearances.
    ComponentAppearancesSnapshot appearances;
    /// MaterialSubject::ofComponent(component): the subject of its own objects.
    MaterialSubject componentSubject;
    /// MaterialSubject::ofMotor(component): the subject of the motors grouped with it (a mount's).
    MaterialSubject motorSubject;

    /// The update of @p component's appearance as it is now (Java captures it with the event).
    [[nodiscard]] static SceneAppearanceUpdate capture(const RocketComponent& component);

    /// Applies the update to @p objects, the scene's list (the struct comment); the objects of
    /// other components, and those of no component, stay as they are. @p loads is the texture
    /// check (Material3DFactory::TextureLoadCheck: the GUI's texture cache lookup; empty: every
    /// texture loads).
    void applyTo(std::span<SceneObject>                     objects,
                 const Material3DFactory::TextureLoadCheck& loads = {}) const;
};

}  // namespace QtRocket
