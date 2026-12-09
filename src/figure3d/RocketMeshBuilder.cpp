#include "QtRocket/figure3d/RocketMeshBuilder.h"

#include <array>
#include <cstddef>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/AxesGenerator.h"
#include "QtRocket/figure3d/CoaxialGenerator.h"
#include "QtRocket/figure3d/ComponentAppearancesSnapshot.h"
#include "QtRocket/figure3d/FinSetGenerator.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/MassObjectGenerator.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshPartition.h"
#include "QtRocket/figure3d/MotorGenerator.h"
#include "QtRocket/figure3d/RailButtonGenerator.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/TransitionGenerator.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InstanceContext.h"
#include "QtRocket/rocket/InstanceMap.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
namespace
{

using ComponentInstances = std::vector<RocketSceneSnapshot::ComponentInstance>;
using MotorInstances     = std::vector<RocketSceneSnapshot::MotorInstance>;

/// Matrix4f().rotateX(-(float) x).rotateY(-(float) y).rotateZ(-(float) z) of @p angle (the
/// instance's angles about OpenRocket's axes; mesh space negates z), as both model matrices make
/// it.
[[nodiscard]] Matrix4f rotationMatrixOf(const Coordinate& angle) noexcept
{
    Matrix4f rotation;
    rotation.rotateX(-static_cast<float>(angle.x))
        .rotateY(-static_cast<float>(angle.y))
        .rotateZ(-static_cast<float>(angle.z));
    return rotation;
}

/// Matrix4f().translate(@p position).mul(@p rotation).scale(@p worldScale).
[[nodiscard]] Matrix4f placedMatrix(const Vector3f& position, const Matrix4f& rotation,
                                    float worldScale) noexcept
{
    Matrix4f model;
    model.translate(position).mul(rotation).scale(worldScale);
    return model;
}

/// new Vector3f((float) x, (float) y, (float) z * -1.0f).mul(worldScale): a point of
/// OpenRocket's frame in mesh space (z flipped, from OpenRocket's left-handed frame to the
/// engine's right-handed one), in world units.
[[nodiscard]] Vector3f worldPositionOf(double x, double y, double z, float worldScale) noexcept
{
    Vector3f position{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z) * -1.0F};
    position.mul(worldScale);
    return position;
}

/// computeComponentModelMatrix(loc, ang, component, worldScale) (RocketMeshBuilder.java:446-466)
/// with QtRocket's fixes of OpenRocket's bugs 104 and 108 (RocketMeshBuilder's class comment;
/// figure3d-meshes' fixes.py, their rules exactly).
[[nodiscard]] Matrix4f computeComponentModelMatrix(const Coordinate&      location,
                                                   const Coordinate&      angle,
                                                   const RocketComponent& component,
                                                   float                  worldScale)
{
    const bool   centred = dynamic_cast<const Coaxial*>(&component) != nullptr ||
                           dynamic_cast<const Transition*>(&component) != nullptr ||
                           dynamic_cast<const MassObject*>(&component) != nullptr;
    const double offsetX = centred ? component.getLength() / 2.0 : 0;

    Matrix4f modelMatrix =
        placedMatrix(worldPositionOf(location.x + offsetX, location.y, location.z, worldScale),
                     rotationMatrixOf(angle), worldScale);
    if (const auto* const tubeFins = dynamic_cast<const TubeFinSet*>(&component))
    {
        // QtRocket's fix of OpenRocket bug 104: the tube touches the body, as in the 2D figure
        // (TubeFinSetShapes.java:40 puts its axis at the body's radius plus the tube's outer
        // radius; TubeFinSet.getInstanceOffsets() at the body's radius).
        modelMatrix.translate(0.0F, static_cast<float>(tubeFins->getOuterRadius()), 0.0F);
    }
    if (const auto* const fins = dynamic_cast<const FinSet*>(&component))
    {
        // QtRocket's fix of OpenRocket bug 108: the fin turned by its cant about its mid-chord, as
        // in the 2D figure (FinSetShapes.java:38-40 composes getCantRotation()); a rotation about
        // OpenRocket's y is one about mesh y by minus the angle, mesh space negating z.
        modelMatrix.rotateY(-static_cast<float>(fins->getCantAngle()));
    }
    return modelMatrix;
}

/// collectMotor(fcid, mount, mountLocation, mountAngle, worldScale, motorMesh, ...)
/// (RocketMeshBuilder.java:329-369) without the particle emitter plan: the motor instance of the
/// mount instance at @p mountLocation, or nullopt when the configuration @p fcid has no motor
/// there or no motor mesh was made (@p motorMesh null: OpenRocket bug 107's unticked mount).
[[nodiscard]] std::optional<RocketSceneSnapshot::MotorInstance> collectMotor(
    const FlightConfigurationId& fcid, const RocketComponent& component, const MotorMount& mount,
    const Coordinate& mountLocation, const Coordinate& mountAngle, float worldScale,
    const std::shared_ptr<const Mesh>& motorMesh)
{
    const std::shared_ptr<const Motor>& motor = mount.getMotorConfig(fcid).getMotor();
    if (motor == nullptr || motorMesh == nullptr)
    {
        return std::nullopt;
    }

    // The motor's position is relative to the mount's front end.
    const double motorFrontRelToMountFront =
        mount.getLength() + mount.getMotorOverhang() - motor->getLength();
    // The motor mesh is centred, so its centre's position.
    const double motorCenterRelToMountFront =
        motorFrontRelToMountFront + (motor->getLength() / 2.0);
    // The mount location is this instance's front position in the rocket's coordinates.
    const Coordinate motorCenterAbsolute = mountLocation.add(motorCenterRelToMountFront, 0, 0);

    const Vector3f positionInEngineCS = worldPositionOf(
        motorCenterAbsolute.x, motorCenterAbsolute.y, motorCenterAbsolute.z, worldScale);
    return RocketSceneSnapshot::MotorInstance{
        .mountId     = component.getId(),
        .motorMesh   = motorMesh,
        .motor       = motor,
        .modelMatrix = placedMatrix(positionInEngineCS, rotationMatrixOf(mountAngle), worldScale),
        .subject     = MaterialSubject::ofMotor(component)};
}

/// The motor mesh of @p mount in the configuration @p fcid at @p quality, or null when it has no
/// motor there or does not act as a mount (collectComponent(), RocketMeshBuilder.java:284-290).
[[nodiscard]] std::shared_ptr<const Mesh> motorMeshOf(const MotorMount&            mount,
                                                      const FlightConfigurationId& fcid,
                                                      RenderQuality                quality)
{
    // QtRocket's fix of OpenRocket bug 107: no motor in a mount that is not a motor mount (its
    // "This component is a motor mount" box unticked), as the 2D figure draws getActiveMotors().
    if (!mount.isMotorMount())
    {
        return nullptr;
    }
    const std::shared_ptr<const Motor>& motor = mount.getMotorConfig(fcid).getMotor();
    if (motor == nullptr)
    {
        return nullptr;
    }
    return std::make_shared<const Mesh>(MotorGenerator::create(*motor, quality));
}

/// What collectComponent() captures once of a component that has a mesh: its appearances, the
/// parts of its mesh (Java's meshParts, never empty) and its MaterialSubject.
struct ComponentParts
{
    ComponentAppearancesSnapshot     appearances;
    std::vector<MeshPartition::Part> parts;
    MaterialSubject                  subject;
};

/// The parts of @p component's mesh @p mesh (RocketMeshBuilder.java:293-296): its appearances
/// captured, the mesh partitioned by them, a fin set's right side mirrored.
[[nodiscard]] ComponentParts componentPartsOf(const RocketComponent& component, Mesh mesh)
{
    ComponentParts parts{.appearances = Material3DFactory::captureComponentAppearances(component),
                         .parts       = {},
                         .subject     = MaterialSubject::ofComponent(component)};
    parts.parts =
        MeshPartition::partition(std::make_shared<const Mesh>(std::move(mesh)), parts.appearances,
                                 dynamic_cast<const FinSet*>(&component) != nullptr);
    return parts;
}

/// One ComponentInstance per part of @p parts with the instance's @p modelMatrix
/// (RocketMeshBuilder.java:305-311).
void appendComponentInstances(ComponentInstances& componentInstances, const ComponentParts& parts,
                              const RocketComponent& component, const Matrix4f& modelMatrix)
{
    for (const MeshPartition::Part& part : parts.parts)
    {
        componentInstances.push_back(RocketSceneSnapshot::ComponentInstance{
            .componentId    = component.getId(),
            .appearance     = parts.appearances.forRole(part.role),
            .appearanceRole = part.role,
            .mesh           = part.mesh,
            .modelMatrix    = modelMatrix,
            .subject        = parts.subject});
    }
}

/// collectComponent(...) (RocketMeshBuilder.java:270-323): the component instances and motor
/// instances of @p component's instances @p contexts.
void collectComponent(ComponentInstances& componentInstances, MotorInstances& motorInstances,
                      const FlightConfigurationId& fcid, const RocketComponent& component,
                      std::span<const InstanceContext> contexts, RenderQuality quality,
                      float worldScale)
{
    if (contexts.empty())
    {
        return;
    }

    std::optional<Mesh> mesh  = RocketMeshBuilder::createComponentMesh(component, quality);
    const auto* const   mount = dynamic_cast<const MotorMount*>(&component);
    if (!mesh.has_value() && mount == nullptr)
    {
        return;
    }
    const std::shared_ptr<const Mesh> motorMesh =
        mount != nullptr ? motorMeshOf(*mount, fcid, quality) : nullptr;

    const double angleOffsetX =
        dynamic_cast<const RailButton*>(&component) != nullptr ? component.getAngleOffset() : 0.0;
    std::optional<ComponentParts> parts;
    if (mesh.has_value())
    {
        parts.emplace(componentPartsOf(component, std::move(*mesh)));
    }

    for (const InstanceContext& context : contexts)
    {
        const Coordinate instanceLocation = context.getLocation();
        const Coordinate instanceAngle{context.transform.xRotation() + angleOffsetX,
                                       context.transform.yRotation(),
                                       context.transform.zRotation()};

        if (parts.has_value())
        {
            appendComponentInstances(componentInstances, *parts, component,
                                     computeComponentModelMatrix(instanceLocation, instanceAngle,
                                                                 component, worldScale));
        }

        if (mount != nullptr)
        {
            std::optional<RocketSceneSnapshot::MotorInstance> motor = collectMotor(
                fcid, component, *mount, instanceLocation, instanceAngle, worldScale, motorMesh);
            if (motor.has_value())
            {
                motorInstances.push_back(std::move(*motor));
            }
        }
    }
}

/// collectInstances(...) (RocketMeshBuilder.java:248-268): every visible component of
/// @p instances.
void collectInstances(ComponentInstances& componentInstances, MotorInstances& motorInstances,
                      const FlightConfigurationId& fcid, const InstanceMap& instances,
                      RenderQuality quality, float worldScale)
{
    for (const auto& [component, contexts] : instances)
    {
        if (!component->isVisible())
        {
            continue;
        }
        // Java wraps a RuntimeException in a BugException "Failed to build 3D mesh for component
        // ..."; a failure here is a BugError already, which the core does not catch.
        collectComponent(componentInstances, motorInstances, fcid, *component, contexts, quality,
                         worldScale);
    }
}

}  // namespace

RocketSceneSnapshot RocketMeshBuilder::buildSnapshot(const Rocket& rocket, RenderQuality quality)
{
    const FlightConfiguration& flightConfig = rocket.getSelectedConfiguration();
    ComponentInstances         componentInstances;
    MotorInstances             motorInstances;
    collectInstances(componentInstances, motorInstances, flightConfig.getId(),
                     flightConfig.getActiveInstances(), quality, RenderingConstants::kWorldScale);
    collectInstances(componentInstances, motorInstances, flightConfig.getId(),
                     flightConfig.getExtraRenderInstances(), quality,
                     RenderingConstants::kWorldScale);
    return RocketSceneSnapshot{std::move(componentInstances), std::move(motorInstances),
                               flightConfig.getId()};
}

RocketSceneSnapshot RocketMeshBuilder::buildSnapshot(const Rocket&                 rocket,
                                                     const RenderingConfiguration& config)
{
    return buildSnapshot(rocket, config.getQuality().getQuality());
}

std::vector<SceneObject> RocketMeshBuilder::prepareSnapshotObjects(
    const RocketSceneSnapshot& snapshot, const Material3DFactory::TextureLoadCheck& loads)
{
    std::vector<SceneObject> objects;
    objects.reserve(snapshot.getComponentInstances().size() + snapshot.getMotorInstances().size());

    // Java: IdentityHashMap<RocketComponent, Appearance3D[]>, one material per component and role.
    std::map<Uuid, std::array<std::optional<Material3D>, 2>> componentMaterials;
    for (const RocketSceneSnapshot::ComponentInstance& instance : snapshot.getComponentInstances())
    {
        std::optional<Material3D>& material = componentMaterials[instance.componentId].at(
            static_cast<std::size_t>(instance.appearanceRole));
        if (!material.has_value())
        {
            material.emplace(Material3DFactory::createFrom(instance.appearance, loads));
        }
        objects.push_back(SceneObject::componentPart(instance.componentId, instance.appearanceRole,
                                                     instance.mesh, instance.modelMatrix, *material,
                                                     instance.subject));
    }

    for (const RocketSceneSnapshot::MotorInstance& instance : snapshot.getMotorInstances())
    {
        // As Java: motor appearances are not shared across instances.
        objects.push_back(SceneObject::motorInstance(
            instance.mountId, instance.motor, instance.motorMesh, instance.modelMatrix,
            Material3DFactory::createFrom(*instance.motor, loads), instance.subject));
    }
    return objects;
}

std::vector<SceneObject> RocketMeshBuilder::prepareSnapshot(
    const RocketSceneSnapshot& snapshot, const RenderingConfiguration& config,
    const Material3DFactory::TextureLoadCheck& loads)
{
    std::vector<SceneObject> objects = prepareSnapshotObjects(snapshot, loads);
    // createOriginAxes(objects::add, config, true, true).
    std::vector<SceneObject> axes = createOriginAxes(config, true, true);
    objects.insert(objects.end(), std::make_move_iterator(axes.begin()),
                   std::make_move_iterator(axes.end()));
    return objects;
}

std::vector<SceneObject> RocketMeshBuilder::createOriginAxes(const RenderingConfiguration& config,
                                                             bool useORCoordinateSystem, bool onTop)
{
    std::vector<SceneObject> axes;
    if (!config.getVisualEffects().isOriginAxesVisible())
    {
        return axes;
    }
    // A single arrow mesh, along the engine's +x, drawn three times (Java uploads it once).
    const auto arrowMesh = std::make_shared<const Mesh>(
        AxesGenerator::createArrowMesh(kOriginAxisShaftLength, kOriginAxisShaftRadius,
                                       kOriginAxisHeadLength, kOriginAxisHeadRadius));
    // (float) Math.toRadians(90) and (float) Math.toRadians(-90).
    const auto quarterTurn = static_cast<float>(MathUtil::javaToRadians(90.0));
    const auto backTurn    = static_cast<float>(MathUtil::javaToRadians(-90.0));

    // In "3D Figure" these objects of no component are drawn yellow, as Java's
    // DefaultMaterialBinder gives an object without a component (getFigureXrayBaseColor(null)):
    // kept, not a deviation (MaterialBinding.h). OR's x axis (longitudinal) -> the engine's +x
    // (right): no rotation.
    Material3D xAppearance(Vector3f(1.0F, 0.3F, 0.3F));
    xAppearance.setUnlit(true);
    axes.push_back(SceneObject::originAxis(arrowMesh, xAppearance, onTop));
    axes.back().getModelMatrix().scale(kOriginAxisScale);

    // OR's y axis (radial up) -> the engine's +y (up).
    Material3D yAppearance(Vector3f(0.3F, 1.0F, 0.3F));
    yAppearance.setUnlit(true);
    axes.push_back(SceneObject::originAxis(arrowMesh, yAppearance, onTop));
    axes.back().getModelMatrix().rotate(quarterTurn, 0.0F, 0.0F, 1.0F).scale(kOriginAxisScale);

    // OR's z axis (radial right) -> the engine's -z (into the screen).
    Material3D zAppearance(Vector3f(0.3F, 0.3F, 1.0F));
    zAppearance.setUnlit(true);
    axes.push_back(SceneObject::originAxis(arrowMesh, zAppearance, onTop));
    if (useORCoordinateSystem)
    {
        axes.back().getModelMatrix().rotate(quarterTurn, 0.0F, 1.0F, 0.0F).scale(kOriginAxisScale);
    }
    else
    {
        // In the engine's coordinate system the z axis is flipped.
        axes.back().getModelMatrix().rotate(backTurn, 1.0F, 0.0F, 0.0F).scale(kOriginAxisScale);
    }
    return axes;
}

void RocketMeshBuilder::rebuildOriginAxes(Scene3DOrchestrator&          scene,
                                          const RenderingConfiguration& config,
                                          bool useORCoordinateSystem, bool onTop)
{
    std::vector<Uuid> axes;
    for (const SceneObject& object : scene.getObjects())
    {
        if (object.isOriginAxis())
        {
            axes.push_back(object.getId());
        }
    }
    // Java's axis.cleanup() frees the axis' GPU mesh; here the renderer releases a mesh no object
    // draws any more at its next frame (GlMeshCache::reclaimUnusedMeshes()).
    for (const Uuid& axis : axes)
    {
        static_cast<void>(scene.removeObject(axis));
    }
    // createOriginAxes(scene, config, useORCoordinateSystem, onTop): the scene's addObject().
    for (SceneObject& axis : createOriginAxes(config, useORCoordinateSystem, onTop))
    {
        scene.addObject(std::move(axis));
    }
}

std::optional<Mesh> RocketMeshBuilder::createComponentMesh(const RocketComponent& component,
                                                           RenderQuality          quality)
{
    if (dynamic_cast<const ComponentAssembly*>(&component) != nullptr)
    {
        return std::nullopt;  // Assemblies are containers, not drawn.
    }
    if (const auto* const transition = dynamic_cast<const Transition*>(&component))
    {
        return TransitionGenerator::create(*transition, quality);
    }
    if (dynamic_cast<const Coaxial*>(&component) != nullptr)
    {
        return CoaxialGenerator::create(component, quality);
    }
    if (const auto* const finSet = dynamic_cast<const FinSet*>(&component))
    {
        return FinSetGenerator::create(*finSet, quality);
    }
    if (const auto* const railButton = dynamic_cast<const RailButton*>(&component))
    {
        return RailButtonGenerator::create(*railButton, quality);
    }
    if (const auto* const massObject = dynamic_cast<const MassObject*>(&component))
    {
        return MassObjectGenerator::create(*massObject, quality);
    }
    bug(std::format("Unsupported RocketComponent type: {}", className(component.kind())));
}

}  // namespace QtRocket
