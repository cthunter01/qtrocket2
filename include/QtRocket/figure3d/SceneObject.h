#pragma once

#include <memory>
#include <optional>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Motor;
class RocketComponent;

/// One drawable instance of the 3D view (OpenRocket's figure3d/scene/graph/SceneObject, the data it
/// holds without its GL): a mesh, where it is (the model matrix), how it looks (a Material3D with
/// the MaterialSubject the mode rules read), whether a click can pick it and whether it is drawn on
/// top, and what it belongs to (getKind()): a component's material role, a motor grouped with its
/// mount, an origin axis or a light's visualizer.
///
/// Captured values only, never a RocketComponent pointer (O-M6-7; the M6 critic's G2 and G4).
/// Java's scene objects hold their components, which the garbage collector keeps alive; in C++ a
/// TREE event (a component removed) or an UNDO event (Rocket::loadFrom() replaces every component)
/// destroys components before the coalesced rebuild of the scene runs, and a paint or a click in
/// between would read freed memory. So an object holds its component's Uuid (getComponentId()), the
/// class and colour the mode rules need (getMaterialSubject()), its own copies of the matrix and
/// the material, a shared mesh and, for a motor, the motor itself (a std::shared_ptr<const Motor>:
/// motors are immutable and shared, so it outlives its mount). An object stays valid and readable
/// after any change of the rocket; only its component id may then name nothing.
///
/// A pick resolves through the id: the scene's picker (Milestone 6 run 2, ScenePicker) finds the
/// nearest hit object among the selectable ones (isSelectable(): its mesh through its model matrix,
/// on the CPU), SceneSelection::clickedComponentId() gives its component id (a motor gives its
/// mount, whose id it holds), and the GUI finds the component with findComponentIn(rocket) (that
/// is, RocketComponent::findComponent()): nullptr when the component is gone (a TREE or UNDO event
/// came before the rebuild: the click finds nothing), the current component after an undo or redo
/// that brought it back (Rocket::loadFrom() keeps the ids). That one component goes to
/// RocketPanel's click rules and the view's selection follows the tree (SceneSelection's class
/// comment: OpenRocket bugs 119 and 120).
///
/// Who makes and changes them:
/// - Milestone 6 run 2: the scene snapshot (G4, RocketMeshBuilder.buildSnapshot(): per component
///   instance and material role its mesh and model matrix, per motor instance the motor, its mesh
///   and model matrix) and the object list made from it (G4, RocketMeshBuilder.prepareSnapshot(),
///   RocketMeshBuilder.java:141-176): componentPart() with the material
///   Material3DFactory::createFrom(snapshot.forRole(role)) made once per component and role and
///   copied into each of its instances (Java shares that one Appearance3D among them),
///   motorInstance() with Material3DFactory::createFrom(*motor) made for each instance (as Java),
///   all on the GUI thread. The rocket's drag rotation (S2, Scene.java:174-183, 404-421)
///   premultiplies the model matrix of every object that isRocketObject(), in place.
/// - Milestone 6 run 3: the synchronizer (H2, RocketSceneSynchronizer) rebuilds the list after a
///   structural change and applies an appearance-only change of a component through
///   SceneAppearanceUpdate (captured when the component reports it, applied to the scene's list):
///   the material of the component's objects of each role, and the subject of every object of the
///   component, its motors included (a mount's figure colour, which Java reads live, colours its
///   motors in "3D Figure"). The renderer reads the objects (FramePlan: TransparencyPolicy over the
///   subject and the material, isRenderOnTop(), isOriginAxis(); MaterialBinding::compute() with
///   its UnfinishedMaterialCache; its GPU buffers keyed by getMeshKey()).
/// - Milestone 6 run 4: the origin axes (originAxis()) and the light visualizers
///   (lightVisualizer(), from LightModel), whose positions setPosition() and getModelMatrix() move.
///   A light's visualizer objects are made once, when it gains a visualizer, and kept with their
///   ids (the selection names a selected sun by getId()); LightModel::visualizerMoved() only moves
///   them (LightModel's class comment).
///
/// The model matrix: Java's constructor translates a new (identity) matrix by a position, so an
/// object made at a position holds JOML's translation properties, not the identity's; an object of
/// the snapshot then copies the snapshot's matrix, properties included (Matrix4f::set(const
/// Matrix4f&), never through data(), which would lose them).
///
/// Not ported: the GPU mesh (Renderable, the renderer's), the selection flag (SceneSelection holds
/// the selection by ids), the animation hooks (the animation package has no caller and is not
/// ported) and cleanup() (nothing to release: a value).
class SceneObject
{
public:
    /// One material role of one instance of a component (RocketMeshBuilder.java:143-159:
    /// SceneObject.withRenderable(component, mesh, renderable, (0, 0, 0), appearance, role), then
    /// getModelMatrix().set(modelMatrix)): its component's id @p componentId, the role @p role, the
    /// mesh of that component and role @p mesh (shared by its instances), @p modelMatrix, the
    /// material @p material of the role's appearance and the component's @p subject
    /// (MaterialSubject::ofComponent()). Selectable, not on top.
    /// @throws BugError when @p mesh is null.
    [[nodiscard]] static SceneObject componentPart(const Uuid&                 componentId,
                                                   ComponentAppearanceRole     role,
                                                   std::shared_ptr<const Mesh> mesh,
                                                   const Matrix4f& modelMatrix, Material3D material,
                                                   const MaterialSubject& subject);

    /// componentPart() of @p component, whose id and subject (MaterialSubject::ofComponent()) it
    /// captures.
    /// @throws BugError when @p mesh is null.
    [[nodiscard]] static SceneObject componentPart(const RocketComponent&      component,
                                                   ComponentAppearanceRole     role,
                                                   std::shared_ptr<const Mesh> mesh,
                                                   const Matrix4f&             modelMatrix,
                                                   Material3D                  material);

    /// One instance of the motor of a mount (RocketMeshBuilder.java:161-168:
    /// SceneObject.withIndependentAppearance(mount, mesh, renderable, (0, 0, 0), appearance), then
    /// getModelMatrix().set(modelMatrix)): the mount's id @p mountId (a motor selects its mount and
    /// turns with the rocket), the motor @p motor, its mesh @p mesh (shared by the mount's
    /// instances), @p modelMatrix, the motor's material @p material (Material3DFactory::createFrom(
    /// const Motor&): its own for each instance, as Java) and the mount's motor @p subject
    /// (MaterialSubject::ofMotor()). No appearance source and no role (the mount's appearance edits
    /// leave it alone). Selectable, not on top.
    /// @throws BugError when @p motor or @p mesh is null.
    [[nodiscard]] static SceneObject motorInstance(const Uuid&                  mountId,
                                                   std::shared_ptr<const Motor> motor,
                                                   std::shared_ptr<const Mesh>  mesh,
                                                   const Matrix4f& modelMatrix, Material3D material,
                                                   const MaterialSubject& subject);

    /// motorInstance() of @p mount, whose id and motor subject (MaterialSubject::ofMotor()) it
    /// captures.
    /// @throws BugError when @p motor or @p mesh is null.
    [[nodiscard]] static SceneObject motorInstance(const RocketComponent&       mount,
                                                   std::shared_ptr<const Motor> motor,
                                                   std::shared_ptr<const Mesh>  mesh,
                                                   const Matrix4f&              modelMatrix,
                                                   Material3D                   material);

    /// One arrow of the origin axes (RocketMeshBuilder.createOriginAxes(),
    /// RocketMeshBuilder.java:504-558: SceneObject.withRenderable(null, mesh, renderable, (0, 0,
    /// 0), appearance), not selectable, on top as @p renderOnTop, the origin-axis flag): no
    /// component, the role PRIMARY, at the origin (its caller then rotates and scales
    /// getModelMatrix() as Java does), the subject of no component.
    /// @throws BugError when @p mesh is null.
    [[nodiscard]] static SceneObject originAxis(std::shared_ptr<const Mesh> mesh,
                                                Material3D material, bool renderOnTop);

    /// One part of a light's visualizer (LightVisualizer.java: new SceneObject(mesh, position,
    /// appearance) and configureVisualizerObject(object, selectable)): no component, the role
    /// PRIMARY, at @p position, @p selectable, always on top, the subject of no component. Made
    /// once per part when the light gains its visualizer and kept (with its id) until it loses it:
    /// a move places it again (setPosition(), getModelMatrix()), as Java's updateVisualsForLight()
    /// moves the existing objects.
    /// @throws BugError when @p mesh is null.
    [[nodiscard]] static SceneObject lightVisualizer(std::shared_ptr<const Mesh> mesh,
                                                     const Vector3f& position, Material3D material,
                                                     bool selectable);

    /// getId(): this object's own random id (java.util.UUID.randomUUID() in Java's constructor);
    /// a copy keeps it. The selection names an object of no component by it; the shadow pass's
    /// signature reads it.
    [[nodiscard]] const Uuid& getId() const noexcept { return m_id; }

    /// What the object draws.
    [[nodiscard]] SceneObjectKind getKind() const noexcept { return m_kind; }

    /// getRocketComponent()'s id: the component the object belongs to for selection and the
    /// rocket's rotation (a motor's mount), or nullopt for an origin axis or a light visualizer.
    [[nodiscard]] const std::optional<Uuid>& getComponentId() const noexcept
    {
        return m_componentId;
    }

    /// getAppearanceSourceComponent()'s id: the component whose appearance the object follows (a
    /// COMPONENT object's own), or nullopt for every other kind (a motor keeps its own look).
    [[nodiscard]] std::optional<Uuid> getAppearanceSourceId() const;

    /// getAppearanceRole(): the material role of a COMPONENT object; PRIMARY for an origin axis or
    /// a light visualizer (Java's constructors give them PRIMARY); nullopt for a motor (Java's
    /// withIndependentAppearance() gives none). The geometry pass forces inner surfaces hidden on a
    /// transparent body shell for any role but SECONDARY (GeometryPass.java:223).
    [[nodiscard]] const std::optional<ComponentAppearanceRole>& getAppearanceRole() const noexcept
    {
        return m_appearanceRole;
    }

    /// The role as the synchronizer and the geometry pass read it
    /// (RocketSceneSynchronizer.getAppearanceRole()): getAppearanceRole(), PRIMARY when there is
    /// none.
    [[nodiscard]] ComponentAppearanceRole getEffectiveAppearanceRole() const noexcept
    {
        return m_appearanceRole.value_or(ComponentAppearanceRole::PRIMARY);
    }

    /// Whether the object belongs to the rocket (Java: getRocketComponent() != null): a COMPONENT
    /// or a MOTOR object, which the rocket's drag rotation turns and a rebuild replaces.
    [[nodiscard]] bool isRocketObject() const noexcept { return m_componentId.has_value(); }

    /// Whether this is a MOTOR object.
    [[nodiscard]] bool isMotor() const noexcept { return m_kind == SceneObjectKind::MOTOR; }

    /// isOriginAxis(): whether this is an ORIGIN_AXIS object (which a rebuild replaces too, and the
    /// renderer draws in its own depth buffer).
    [[nodiscard]] bool isOriginAxis() const noexcept
    {
        return m_kind == SceneObjectKind::ORIGIN_AXIS;
    }

    /// The motor of a MOTOR object (RocketSceneSnapshot.MotorInstance.motor()), null for every
    /// other kind.
    [[nodiscard]] const std::shared_ptr<const Motor>& getMotor() const noexcept { return m_motor; }

    /// getMesh(): the geometry, on the CPU (picking reads it; the renderer uploads it). Never null.
    [[nodiscard]] const std::shared_ptr<const Mesh>& getMesh() const noexcept { return m_mesh; }

    /// The identity of the mesh, shared by every object drawing it (the instances of one component
    /// and role, of one mount's motor, the three axes): the key of the renderer's GPU buffers
    /// (Java: RocketMeshBuilder's IdentityHashMap<Mesh, SharedRenderable> uploads each mesh once).
    /// A cache keyed by it holds the mesh too (getMesh()), so that its address cannot be reused by
    /// another mesh while the key is in use.
    [[nodiscard]] const Mesh* getMeshKey() const noexcept { return m_mesh.get(); }

    /// getModelMatrix(): where the object is, in the world (the rocket's rotation and the
    /// visualizers change it in place).
    [[nodiscard]] Matrix4f&       getModelMatrix() noexcept { return m_modelMatrix; }
    [[nodiscard]] const Matrix4f& getModelMatrix() const noexcept { return m_modelMatrix; }

    /// setPosition(position): the model matrix's translation (Matrix4f::setTranslation()).
    void setPosition(const Vector3f& position) noexcept;

    /// getAppearance(): how the object looks (updated in place by an appearance-only change).
    [[nodiscard]] Material3D&       getMaterial() noexcept { return m_material; }
    [[nodiscard]] const Material3D& getMaterial() const noexcept { return m_material; }

    /// setAppearance(appearance).
    void setMaterial(const Material3D& material) { m_material = material; }

    /// What the mode rules know of the object's component (MaterialSubject), captured when the
    /// object was made: TransparencyPolicy and MaterialBinding take it with getMaterial().
    [[nodiscard]] const MaterialSubject& getMaterialSubject() const noexcept { return m_subject; }

    /// Captures the subject again (after a change of the component's figure colour, which Java
    /// reads live: SceneAppearanceUpdate does it for a component's objects and its motors).
    void setMaterialSubject(const MaterialSubject& subject) { m_subject = subject; }

    /// isSelectable(): whether a click can pick the object (true but for the origin axes and the
    /// visualizers' outlines, rays and spokes).
    [[nodiscard]] bool isSelectable() const noexcept { return m_selectable; }
    void               setSelectable(bool selectable) noexcept { m_selectable = selectable; }

    /// isRenderOnTop(): whether the object is drawn over the scene (the origin axes, the light
    /// visualizers).
    [[nodiscard]] bool isRenderOnTop() const noexcept { return m_renderOnTop; }
    void               setRenderOnTop(bool renderOnTop) noexcept { m_renderOnTop = renderOnTop; }

    /// The component the object belongs to in the tree of @p root (a rocket): root.findComponent(
    /// getComponentId()), or nullptr when the object belongs to no component or its component is no
    /// longer in that tree.
    [[nodiscard]] RocketComponent*       findComponentIn(RocketComponent& root) const noexcept;
    [[nodiscard]] const RocketComponent* findComponentIn(
        const RocketComponent& root) const noexcept;

    /// The same values: the id, kind, component id, role, motor and mesh (the same objects), the
    /// model matrix (values and properties), the material, the subject and the two flags. A copy
    /// equals its original; two objects made apart never do (their ids differ).
    [[nodiscard]] friend bool operator==(const SceneObject& a, const SceneObject& b) = default;

private:
    /// Java's constructor: a new random id, the model matrix translated by @p position.
    SceneObject(SceneObjectKind kind, const std::optional<Uuid>& componentId,
                const std::optional<ComponentAppearanceRole>& role,
                std::shared_ptr<const Motor> motor, std::shared_ptr<const Mesh> mesh,
                const Vector3f& position, Material3D material, const MaterialSubject& subject);

    Uuid                                   m_id;
    SceneObjectKind                        m_kind;
    std::optional<Uuid>                    m_componentId;
    std::optional<ComponentAppearanceRole> m_appearanceRole;
    std::shared_ptr<const Motor>           m_motor;
    std::shared_ptr<const Mesh>            m_mesh;
    Matrix4f                               m_modelMatrix;
    Material3D                             m_material;
    MaterialSubject                        m_subject;
    bool                                   m_selectable{true};
    bool                                   m_renderOnTop{false};
};

}  // namespace QtRocket
