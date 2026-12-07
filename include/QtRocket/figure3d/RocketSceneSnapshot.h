#pragma once

#include <memory>
#include <span>
#include <vector>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Motor;

/// Everything the 3D view draws of a rocket, captured at once (OpenRocket's
/// figure3d/geometry/RocketSceneSnapshot, made by RocketMeshBuilder::buildSnapshot()): per
/// material part of each instance of each drawn component its mesh, model matrix and captured
/// appearance (ComponentInstance), per instance of each drawn motor its mesh, motor and model
/// matrix (MotorInstance), and the flight configuration they were taken from.
///
/// Captured values only, never a RocketComponent pointer (O-M6-7; the M6 critic's G2 and G4): a
/// component is named by its Uuid, its look by the appearance snapshot of its role and the
/// MaterialSubject the mode rules read, a motor by the std::shared_ptr<const Motor> of its mount's
/// configuration (motors are immutable and shared), a matrix and a mesh by value. A snapshot stays
/// valid and readable after any change of the rocket (a TREE or UNDO event that destroys the
/// components it was made from): only its ids may then name nothing (RocketComponent::
/// findComponent() gives nullptr). Java's records hold the components themselves, which the
/// garbage collector keeps alive.
///
/// Invariants (buildSnapshot()):
/// - The component instances come component by component in the order of the configuration's
///   active instances (FlightConfiguration::getActiveInstances(): tree order, the rocket's
///   pre-order iteration, in QtRocket; Java's ConcurrentHashMap gives its components' hash order),
///   then those of its extra render instances; a component's entries are contiguous: for each of
///   its instances in InstanceContext order, each of its parts (PRIMARY, then SECONDARY when its
///   inside is separate: MeshPartition), with that instance's model matrix (the parts of one
///   instance share it; Java's entries share one Matrix4f object).
/// - The instances of one component and role share one mesh (the same std::shared_ptr: Java's
///   identity sharing, by which the renderer uploads each mesh once; SceneObject::getMeshKey()).
/// - The motor instances come mount by mount in the same order, one per instance of the mount
///   (a cluster's motors are the instances of its inner tube), all of one mount sharing one motor
///   mesh and one motor.
/// - A hidden component (RocketComponent::isVisible() false), with its motor, and every component
///   of an inactive stage, is absent; so is an assembly (a stage, a booster or pod set: no mesh).
///
/// Not ported: the particle emitter plan of a motor instance (OpenRocket's exhaust particles,
/// flames and smoke are not ported, the user's decision U-M6-1). Immutable once made; built on the
/// GUI thread.
class RocketSceneSnapshot
{
public:
    /// One material part of one instance of a component
    /// (RocketSceneSnapshot.ComponentInstance).
    struct ComponentInstance
    {
        /// The component's id (Java: component()).
        Uuid componentId;
        /// The appearance of the part's role (Java: appearance(): the component's
        /// ComponentAppearancesSnapshot::forRole(appearanceRole)), from which the scene object's
        /// material is made (Material3DFactory::createFrom()).
        ComponentAppearanceSnapshot appearance;
        /// The part's material role.
        ComponentAppearanceRole appearanceRole{ComponentAppearanceRole::PRIMARY};
        /// The part's mesh, never null, shared by the component's instances of this role.
        std::shared_ptr<const Mesh> mesh;
        /// The instance's model matrix (RocketMeshBuilder's computeComponentModelMatrix()).
        Matrix4f modelMatrix;
        /// What the mode rules know of the component (MaterialSubject::ofComponent()), captured
        /// with the snapshot: Java's scene object reads its component's class and figure colour
        /// live.
        MaterialSubject subject;
    };

    /// One instance of a mount's motor (RocketSceneSnapshot.MotorInstance).
    struct MotorInstance
    {
        /// The mount's id (Java: mountForSelectionGrouping(): a motor selects its mount and turns
        /// with the rocket).
        Uuid mountId;
        /// The motor's mesh, never null, shared by the mount's instances.
        std::shared_ptr<const Mesh> motorMesh;
        /// The motor of the mount's configuration, never null.
        std::shared_ptr<const Motor> motor;
        /// The instance's model matrix (the motor's centre in the mount instance).
        Matrix4f modelMatrix;
        /// The mount's motor subject (MaterialSubject::ofMotor()), captured with the snapshot.
        MaterialSubject subject;
    };

    /// A snapshot of @p componentInstances and @p motorInstances, taken from the flight
    /// configuration @p flightConfigurationId (Java copies the lists: List.copyOf()).
    /// @throws BugError when a component instance has no mesh, or a motor instance no mesh or no
    /// motor.
    RocketSceneSnapshot(std::vector<ComponentInstance> componentInstances,
                        std::vector<MotorInstance>     motorInstances,
                        const FlightConfigurationId&   flightConfigurationId);

    /// getComponentInstances(), in the order of the class comment.
    [[nodiscard]] std::span<const ComponentInstance> getComponentInstances() const noexcept
    {
        return m_componentInstances;
    }

    /// getMotorInstances(), in the order of the class comment.
    [[nodiscard]] std::span<const MotorInstance> getMotorInstances() const noexcept
    {
        return m_motorInstances;
    }

    /// getFlightConfigurationId(): the configuration the snapshot was taken from (the rocket's
    /// selected one; the synchronizer rebuilds when the selection changes).
    [[nodiscard]] const FlightConfigurationId& getFlightConfigurationId() const noexcept
    {
        return m_flightConfigurationId;
    }

private:
    std::vector<ComponentInstance> m_componentInstances;
    std::vector<MotorInstance>     m_motorInstances;
    FlightConfigurationId          m_flightConfigurationId;
};

}  // namespace QtRocket
