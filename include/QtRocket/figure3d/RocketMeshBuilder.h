#pragma once

#include <optional>
#include <vector>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RocketSceneSnapshot.h"
#include "QtRocket/figure3d/SceneObject.h"

namespace QtRocket
{

class RenderingConfiguration;
class Rocket;
class RocketComponent;
class Scene3DOrchestrator;

/// The 3D view's scene from a rocket (OpenRocket's figure3d/geometry/RocketMeshBuilder without its
/// GL and particles): buildSnapshot() captures every mesh and model matrix the view draws into a
/// RocketSceneSnapshot of Uuids and captured values, and prepareSnapshotObjects() makes the scene's
/// objects (SceneObject) from it. Pure CPU work on the calling thread (the GUI thread, which owns
/// the rocket: no thread is started); the GL upload of the meshes is the renderer's (Milestone 6
/// run 3).
///
/// buildSnapshot() (RocketMeshBuilder.java:112-124, 248-369, 446-485), for the rocket's selected
/// flight configuration:
/// - each component of its active instances, then of its extra render instances
///   (FlightConfiguration::getExtraRenderInstances(): booster sets without children, assemblies
///   that draw nothing), in their order; a hidden component (isVisible() false) is skipped with its
///   motor, and so is a component without instances;
/// - its mesh (createComponentMesh(), once per component, shared by its instances), partitioned
///   into its PRIMARY and SECONDARY parts by its captured appearances
///   (Material3DFactory::captureComponentAppearances(), MeshPartition); a component without a mesh
///   (an assembly) draws nothing but may still hold a motor (a mount always has a mesh);
/// - its motor, for a MotorMount that acts as one (OpenRocket bug 107, below) and holds a motor in
///   the configuration (getMotorConfig(id).getMotor()): MotorGenerator's mesh, once per mount;
/// - per instance (InstanceContext order), the instance's location and angles (the
///   transformation's x, y and z rotations, a rail button's angle offset added to the x one), the
///   model matrix of each part and of the motor, then one ComponentInstance per part and one
///   MotorInstance.
///
/// The model matrix of a component instance (computeComponentModelMatrix(), :446-466), mesh space
/// (OpenRocket's frame with z negated: x along the rocket, y up, z towards the viewer) to world
/// space (RenderingConstants::kWorldScale, 20 world units per metre), each value as Java computes
/// it: the position Vector3f((float) (x + offset), (float) y, (float) z * -1.0f) times the scale,
/// the offset half the component's length for a Coaxial, a Transition (a nose cone too) or a
/// MassObject (their meshes are centred on their middle), 0 otherwise; then JOML's
/// Matrix4f().translate(position).mul(Matrix4f().rotateX(-(float) ax).rotateY(-(float)
/// ay).rotateZ(-(float) az)).scale(scale); then QtRocket's fixes:
/// - OpenRocket bug 104: a TubeFinSet's instances post-multiplied by translate(0, (float)
///   getOuterRadius(), 0), so that the tube touches the body as in the 2D figure (Java draws its
///   axis at the body's radius, half inside the body);
/// - OpenRocket bug 108: a FinSet's instances post-multiplied by rotateY(-(float) getCantAngle()),
///   the fin turned by its cant about its mid-chord as in the 2D figure (Java draws canted fins
///   uncanted).
/// A motor instance's matrix (collectMotor(), :329-369): the same rotation and scale about the
/// motor's centre, the mount instance's location plus mount length + motor overhang - motor
/// length + motor length / 2 along x (in double), z negated, times the scale.
///
/// OpenRocket bug 107: Java draws the motor of every MotorMount that has one in the configuration,
/// also when its "This component is a motor mount" box is unticked (setMotorMount(false) keeps the
/// configurations); QtRocket makes the motor mesh, and with it the mount's motor instances, only
/// when isMotorMount(), as the 2D figure draws FlightConfiguration::getActiveMotors().
///
/// Deviations from the Java: buildSnapshot() takes the quality (Java's RenderingConfiguration, of
/// which it reads the quality alone; an overload takes the configuration); the snapshot holds ids
/// and captured values (RocketSceneSnapshot); the components come in tree order (QtRocket's
/// InstanceMap; Java's ConcurrentHashMap gives hash order, which only the order of the scene's
/// objects shows); a generator's failure is a BugError as it is (Java wraps a RuntimeException in a
/// BugException "Failed to build 3D mesh for component ..."; QtRocket's generators fail only on a
/// programming error); the motors' particle emitter plans and particles (the user's decision
/// U-M6-1) and prepareSnapshot()'s GL resources (SharedRenderable, O-M6-18: the renderer's, keyed
/// by SceneObject::getMeshKey()) are not ported.
///
/// The origin axes (createOriginAxes(), Milestone 6 run 4, O2): three arrows at the world's origin
/// (OpenRocket's coordinate system: red along the rocket, green up, blue into the screen:
/// OpenRocket's z, the engine's -z, away from the viewer in the side view,
/// RocketMeshBuilder.java:543), one shared AxesGenerator arrow mesh scaled by 2, unlit, not
/// selectable, drawn on top in a depth buffer of their own (FramePlan's ORIGIN_AXES), while "Show
/// origin axes" is on (View settings' Advanced tab, VisualEffectsSettings::isOriginAxesVisible());
/// prepareSnapshot() appends them after the rocket's objects, so that a rebuild makes them again
/// with the rocket's, and rebuildOriginAxes() replaces them alone when the setting changes (Java's
/// DisplaySettingsDialog.applyVisualEffectsChange()). In "3D Figure" they are yellow, as every
/// object of no component (MaterialBinding.h): OpenRocket's behaviour, kept.
class RocketMeshBuilder
{
public:
    /// createOriginAxes()'s arrow: shaftLength, shaftRadius, headLength and headRadius (world
    /// units), and the scale of each axis' model matrix ("Make the visualizer larger").
    static constexpr float kOriginAxisShaftLength = 0.8F;
    static constexpr float kOriginAxisShaftRadius = 0.01F;
    static constexpr float kOriginAxisHeadLength  = 0.2F;
    static constexpr float kOriginAxisHeadRadius  = 0.04F;
    static constexpr float kOriginAxisScale       = 2.0F;

    RocketMeshBuilder() = delete;

    /// buildSnapshot(rocket, config): the snapshot of @p rocket's selected flight configuration at
    /// @p quality (the class comment).
    /// @throws BugError when a component has no generator (Java: IllegalArgumentException
    /// "Unsupported RocketComponent type"), a fin set's parent is no SymmetricComponent, or a
    /// generator or the partition meets a programming error.
    [[nodiscard]] static RocketSceneSnapshot buildSnapshot(const Rocket& rocket,
                                                           RenderQuality quality);

    /// buildSnapshot() at @p config's quality (Java's signature).
    /// @throws BugError as buildSnapshot().
    [[nodiscard]] static RocketSceneSnapshot buildSnapshot(const Rocket&                 rocket,
                                                           const RenderingConfiguration& config);

    /// prepareSnapshotObjects() (RocketMeshBuilder.java:141-175, without the GL renderables and
    /// the particles): the scene's objects of @p snapshot, in Java's order: every component
    /// instance's object (SceneObject::componentPart(), with the instance's role, mesh, model
    /// matrix and captured subject), then every motor instance's (SceneObject::motorInstance(),
    /// the mount's id, the motor, its mesh, model matrix and subject). A component role's
    /// material is made once, Material3DFactory::createFrom(its appearance, @p loads), when its
    /// first instance is met, and each of its objects gets a copy (Java shares that one
    /// Appearance3D among them: an appearance update reaches every object of the component and
    /// role, SceneAppearanceUpdate); a motor's material is made for each of its instances,
    /// Material3DFactory::createFrom(motor, @p loads) ("motor appearances are not shared across
    /// instances", as Java). @p loads is asked once per texture of each material made (the GUI's
    /// texture cache's memoized lookup, Milestone 6 run 3; a test's check that refuses a decal
    /// image the document cannot read); empty, every texture loads.
    ///
    /// The result is what the scene's consumers take: the orchestrator's rocket objects
    /// (Scene3DOrchestrator::replaceRocketObjects(), which turns them with the rocket), the
    /// picker, the frame plan and the renderer. Invariants: one object per entry of the snapshot,
    /// the component parts first (in the snapshot's order), then the motors; the objects of one
    /// component and role share its mesh and have equal materials; every object is selectable and
    /// not on top, of a fresh id (SceneObject::getId()). prepareSnapshot() then appends the origin
    /// axes (createOriginAxes(), when "Show origin axes" is on).
    [[nodiscard]] static std::vector<SceneObject> prepareSnapshotObjects(
        const RocketSceneSnapshot& snapshot, const Material3DFactory::TextureLoadCheck& loads);

    /// prepareSnapshot(snapshot, config) (RocketMeshBuilder.java:127-139, without the GL
    /// resources, PreparedSnapshot's commit and cleanup, and the particles): the objects the
    /// scene's rocket is replaced by (Scene3DOrchestrator::replaceRocketObjects(), the
    /// synchronizer's commit), prepareSnapshotObjects() of @p snapshot with @p loads, then the
    /// origin axes when @p config's "Show origin axes" is on (createOriginAxes(config, true,
    /// true): OpenRocket's coordinate system, on top), after the rocket's objects. The hook
    /// through which the scene's owner (the synchronizer) gets its objects.
    [[nodiscard]] static std::vector<SceneObject> prepareSnapshot(
        const RocketSceneSnapshot& snapshot, const RenderingConfiguration& config,
        const Material3DFactory::TextureLoadCheck& loads);

    /// createOriginAxes(objectConsumer, config, useORCoordinateSystem, onTop)
    /// (RocketMeshBuilder.java:504-558): nothing while @p config's "Show origin axes" is off; else
    /// the three origin axes, in Java's order (SceneObject::originAxis(), on top as @p onTop, all
    /// three drawing one arrow mesh, AxesGenerator::createArrowMesh() of the kOriginAxis*
    /// constants, each unlit in its sRGB colour):
    /// - OpenRocket's x (along the rocket), the engine's +x: (1, 0.3, 0.3), the model matrix
    ///   scale(2);
    /// - OpenRocket's y (radially up), the engine's +y: (0.3, 1, 0.3), rotate((float)
    ///   toRadians(90), 0, 0, 1).scale(2);
    /// - OpenRocket's z, the engine's -z: (0.3, 0.3, 1), rotate((float) toRadians(90), 0, 1,
    ///   0).scale(2) with @p useORCoordinateSystem, else rotate((float) toRadians(-90), 1, 0,
    ///   0).scale(2);
    /// each model matrix chained on the translated identity of SceneObject::originAxis() (JOML's
    /// properties as Java's). Java hands each axis to a consumer; here they are returned.
    [[nodiscard]] static std::vector<SceneObject> createOriginAxes(
        const RenderingConfiguration& config, bool useORCoordinateSystem, bool onTop);

    /// rebuildOriginAxes(scene, config, useORCoordinateSystem, onTop)
    /// (RocketMeshBuilder.java:578-587): every origin axis of @p scene removed
    /// (Scene3DOrchestrator::removeObject(); the others, the rocket's objects and the light
    /// visualizers, stay as they are, with their ids), then createOriginAxes() of @p config added
    /// (Scene3DOrchestrator::addObject(), at the end of the list). Java's cleanup() of a removed
    /// axis (its GPU mesh) is the renderer's: its mesh cache releases a mesh no object draws any
    /// more (GlMeshCache::reclaimUnusedMeshes()). View settings' "Show origin axes" reaches the
    /// view through this (SceneSynchronizer::rebuildOriginAxes()).
    static void rebuildOriginAxes(Scene3DOrchestrator& scene, const RenderingConfiguration& config,
                                  bool useORCoordinateSystem, bool onTop);

    /// createComponentMesh(component, config) (RocketMeshBuilder.java:468-485): the whole mesh of
    /// @p component at @p quality, before the partition, by its class: nullopt for a
    /// ComponentAssembly (a stage, a booster or pod set: containers, not drawn); a Transition (a
    /// nose cone too), TransitionGenerator; another Coaxial (a body tube, inner tube, coupler,
    /// ring, bulkhead, engine block, launch lug, tube fin set), CoaxialGenerator; a FinSet,
    /// FinSetGenerator on its parent; a RailButton, RailButtonGenerator; a MassObject (a mass
    /// component, parachute, streamer or shock cord), MassObjectGenerator.
    /// @throws BugError for any other class (Java: IllegalArgumentException "Unsupported
    /// RocketComponent type: ..."), or as the generator.
    [[nodiscard]] static std::optional<Mesh> createComponentMesh(const RocketComponent& component,
                                                                 RenderQuality          quality);
};

}  // namespace QtRocket
