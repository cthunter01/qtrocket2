#include "QtRocket/figure3d/SceneObject.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/SurfaceId.h"
#include "QtRocket/figure3d/Vector2f.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

// SceneObject: one drawable instance of the 3D view, holding captured values and ids only (O-M6-7).

namespace QtRocket
{
namespace
{

/// A one-triangle mesh.
[[nodiscard]] std::shared_ptr<const Mesh> triangleMesh()
{
    const auto vertex = [](float x, float y) {
        return MeshVertex{.position  = Vector3f{x, y, 0.0F},
                          .normal    = Vector3f{0.0F, 0.0F, 1.0F},
                          .uv        = Vector2f{x, y},
                          .surfaceId = surfaceIdValue(SurfaceId::OUTSIDE)};
    };
    return std::make_shared<const Mesh>(
        std::vector<MeshVertex>{vertex(0.0F, 0.0F), vertex(1.0F, 0.0F), vertex(0.0F, 1.0F)},
        std::vector<std::uint32_t>{0, 1, 2});
}

/// A model matrix as the mesh builder makes one: translated, rotated, scaled by the world scale.
[[nodiscard]] Matrix4f builderMatrix()
{
    Matrix4f matrix;
    matrix.translate(Vector3f{4.0F, 0.0F, -0.5F}).rotateX(-0.25F).scale(20.0F);
    return matrix;
}

/// A copy of @p object (made by its copy constructor).
[[nodiscard]] SceneObject copyOf(const SceneObject& object)
{
    return object;
}

/// A rocket with a stage holding a body tube with an inner tube that has a motor.
class SceneObjectRocket
{
public:
    SceneObjectRocket()
      : m_stage{m_rocket.addChild(std::make_unique<AxialStage>())},
        m_tube{m_stage.addChild(std::make_unique<BodyTube>())},
        m_mount{m_tube.addChild(std::make_unique<InnerTube>())}
    {
        m_tube.setColor(Color{10, 20, 30});
        m_motor = Test::addMotor(m_mount, Test::testFcid(0), Test::motorA8()).getMotor();
    }

    [[nodiscard]] Rocket&     rocket() noexcept { return m_rocket; }
    [[nodiscard]] AxialStage& stage() noexcept { return m_stage; }
    [[nodiscard]] BodyTube&   tube() noexcept { return m_tube; }
    [[nodiscard]] InnerTube&  mount() noexcept { return m_mount; }
    /// The mount's motor, as its motor configuration holds it.
    [[nodiscard]] const std::shared_ptr<const Motor>& motor() const noexcept { return m_motor; }

private:
    Rocket                       m_rocket;
    AxialStage&                  m_stage;
    BodyTube&                    m_tube;
    InnerTube&                   m_mount;
    std::shared_ptr<const Motor> m_motor;
};

// A component's material role: its id, role, subject, the shared mesh and the snapshot's matrix
// (values and properties); selectable, not on top.
TEST(SceneObject, ComponentPartCapturesItsComponent)
{
    SceneObjectRocket                 rocket;
    const std::shared_ptr<const Mesh> mesh   = triangleMesh();
    const Matrix4f                    matrix = builderMatrix();
    const SceneObject                 object = SceneObject::componentPart(
        rocket.tube(), ComponentAppearanceRole::SECONDARY, mesh, matrix, Material3D{});

    EXPECT_EQ(SceneObjectKind::COMPONENT, object.getKind());
    EXPECT_EQ(rocket.tube().getId(), object.getComponentId());
    EXPECT_EQ(rocket.tube().getId(), object.getAppearanceSourceId());
    EXPECT_EQ(ComponentAppearanceRole::SECONDARY, object.getAppearanceRole());
    EXPECT_EQ(ComponentAppearanceRole::SECONDARY, object.getEffectiveAppearanceRole());
    EXPECT_EQ(MaterialSubject::ofComponent(rocket.tube()), object.getMaterialSubject());
    EXPECT_EQ(mesh, object.getMesh());
    EXPECT_EQ(mesh.get(), object.getMeshKey());
    EXPECT_EQ(matrix, object.getModelMatrix());
    EXPECT_EQ(matrix.properties(), object.getModelMatrix().properties());
    EXPECT_EQ(nullptr, object.getMotor());
    EXPECT_TRUE(object.isRocketObject());
    EXPECT_FALSE(object.isMotor());
    EXPECT_FALSE(object.isOriginAxis());
    EXPECT_TRUE(object.isSelectable());
    EXPECT_FALSE(object.isRenderOnTop());
}

// A motor instance: grouped with its mount (its id), the mount's motor subject, the motor itself;
// no appearance source and no role (PRIMARY as the synchronizer reads it).
TEST(SceneObject, MotorInstanceBelongsToItsMount)
{
    SceneObjectRocket                  rocket;
    const std::shared_ptr<const Motor> motor = rocket.motor();
    const SceneObject object = SceneObject::motorInstance(rocket.mount(), motor, triangleMesh(),
                                                          builderMatrix(), Material3D{});

    EXPECT_EQ(SceneObjectKind::MOTOR, object.getKind());
    EXPECT_EQ(rocket.mount().getId(), object.getComponentId());
    EXPECT_EQ(std::nullopt, object.getAppearanceSourceId());
    EXPECT_EQ(std::nullopt, object.getAppearanceRole());
    EXPECT_EQ(ComponentAppearanceRole::PRIMARY, object.getEffectiveAppearanceRole());
    EXPECT_EQ(MaterialSubject::ofMotor(rocket.mount()), object.getMaterialSubject());
    EXPECT_TRUE(object.getMaterialSubject().motor);
    EXPECT_EQ(motor, object.getMotor());
    EXPECT_TRUE(object.isRocketObject());
    EXPECT_TRUE(object.isMotor());
    EXPECT_TRUE(object.isSelectable());
}

// An origin axis: no component, not selectable, on top as asked, at the origin with JOML's
// translation properties (Java translates a new matrix by (0, 0, 0)).
TEST(SceneObject, OriginAxis)
{
    const SceneObject object = SceneObject::originAxis(triangleMesh(), Material3D{}, true);
    EXPECT_EQ(SceneObjectKind::ORIGIN_AXIS, object.getKind());
    EXPECT_EQ(std::nullopt, object.getComponentId());
    EXPECT_EQ(MaterialSubject{}, object.getMaterialSubject());
    EXPECT_EQ(ComponentAppearanceRole::PRIMARY, object.getAppearanceRole());
    EXPECT_EQ(std::nullopt, object.getAppearanceSourceId());
    EXPECT_FALSE(object.isRocketObject());
    EXPECT_TRUE(object.isOriginAxis());
    EXPECT_FALSE(object.isSelectable());
    EXPECT_TRUE(object.isRenderOnTop());
    Matrix4f atOrigin;
    atOrigin.translation(0.0F, 0.0F, 0.0F);
    EXPECT_EQ(atOrigin, object.getModelMatrix());
    EXPECT_EQ(
        Matrix4f::kPropertyAffine | Matrix4f::kPropertyTranslation | Matrix4f::kPropertyOrthonormal,
        object.getModelMatrix().properties());
    EXPECT_FALSE(SceneObject::originAxis(triangleMesh(), Material3D{}, false).isRenderOnTop());
}

// A light visualizer's part: no component, at its position, always on top, selectable as asked;
// setPosition() moves it.
TEST(SceneObject, LightVisualizer)
{
    SceneObject object = SceneObject::lightVisualizer(triangleMesh(), Vector3f{1.0F, 2.0F, 3.0F},
                                                      Material3D{}, true);
    EXPECT_EQ(SceneObjectKind::LIGHT_VISUALIZER, object.getKind());
    EXPECT_EQ(std::nullopt, object.getComponentId());
    EXPECT_EQ(ComponentAppearanceRole::PRIMARY, object.getAppearanceRole());
    EXPECT_FALSE(object.isRocketObject());
    EXPECT_FALSE(object.isOriginAxis());
    EXPECT_TRUE(object.isSelectable());
    EXPECT_TRUE(object.isRenderOnTop());
    Matrix4f expected;
    expected.translation(1.0F, 2.0F, 3.0F);
    EXPECT_EQ(expected, object.getModelMatrix());
    object.setPosition(Vector3f{-4.0F, 5.0F, 6.0F});
    expected.setTranslation(-4.0F, 5.0F, 6.0F);
    EXPECT_EQ(expected, object.getModelMatrix());
    EXPECT_FALSE(SceneObject::lightVisualizer(triangleMesh(), Vector3f{}, Material3D{}, false)
                     .isSelectable());
}

// A mesh is required, and a motor for a motor instance: programming errors otherwise.
TEST(SceneObject, MissingMeshOrMotorIsABug)
{
    const Uuid id = Uuid::random();
    EXPECT_THROW(
        static_cast<void>(SceneObject::componentPart(id, ComponentAppearanceRole::PRIMARY, nullptr,
                                                     Matrix4f{}, Material3D{}, MaterialSubject{})),
        BugError);
    EXPECT_THROW(static_cast<void>(SceneObject::motorInstance(
                     id, nullptr, triangleMesh(), Matrix4f{}, Material3D{}, MaterialSubject{})),
                 BugError);
    EXPECT_THROW(static_cast<void>(SceneObject::originAxis(nullptr, Material3D{}, true)), BugError);
}

// Each object has its own random id (Java's UUID.randomUUID()); a copy keeps it and equals its
// original; objects made apart never do.
TEST(SceneObject, IdsAndCopies)
{
    const std::shared_ptr<const Mesh> mesh = triangleMesh();
    const Uuid                        id   = Uuid::random();
    const SceneObject a = SceneObject::componentPart(id, ComponentAppearanceRole::PRIMARY, mesh,
                                                     Matrix4f{}, Material3D{}, MaterialSubject{});
    const SceneObject b = SceneObject::componentPart(id, ComponentAppearanceRole::PRIMARY, mesh,
                                                     Matrix4f{}, Material3D{}, MaterialSubject{});
    EXPECT_NE(a.getId(), b.getId());
    EXPECT_NE(a, b);
    const SceneObject copy = copyOf(a);
    EXPECT_EQ(a.getId(), copy.getId());
    EXPECT_EQ(a, copy);
    // The copy shares the mesh, the renderer's key.
    EXPECT_EQ(a.getMeshKey(), copy.getMeshKey());
}

// The appearance-only update: the material and the subject change in place, the rest stays.
TEST(SceneObject, MaterialAndSubjectUpdateInPlace)
{
    SceneObjectRocket rocket;
    SceneObject object = SceneObject::componentPart(rocket.tube(), ComponentAppearanceRole::PRIMARY,
                                                    triangleMesh(), builderMatrix(), Material3D{});
    const Material3D red{Vector3f{1.0F, 0.0F, 0.0F}};
    object.setMaterial(red);
    EXPECT_EQ(red, object.getMaterial());
    object.getMaterial().setShine(0.25F);
    EXPECT_EQ(0.25F, object.getMaterial().getShine());
    rocket.tube().setColor(Color{1, 2, 3});
    object.setMaterialSubject(MaterialSubject::ofComponent(rocket.tube()));
    EXPECT_EQ((Color{1, 2, 3}), object.getMaterialSubject().figureColor);
    object.setSelectable(false);
    object.setRenderOnTop(true);
    EXPECT_FALSE(object.isSelectable());
    EXPECT_TRUE(object.isRenderOnTop());
}

// The rocket's rotation changes the model matrix in place.
TEST(SceneObject, ModelMatrixChangesInPlace)
{
    SceneObject object =
        SceneObject::componentPart(Uuid::random(), ComponentAppearanceRole::PRIMARY, triangleMesh(),
                                   builderMatrix(), Material3D{}, MaterialSubject{});
    Matrix4f rotation;
    rotation.rotateY(0.5F);
    Matrix4f expected;
    rotation.mul(builderMatrix(), expected);
    Matrix4f turned;
    rotation.mul(object.getModelMatrix(), turned);
    object.getModelMatrix().set(turned);
    EXPECT_EQ(expected, object.getModelMatrix());
}

/// What OutlivesItsComponent's object captured of its body tube's identity, read after the tube is
/// gone.
void expectCapturedTubeSubject(const SceneObject& survivor, const Uuid& tubeId,
                               const MaterialSubject& subject)
{
    EXPECT_EQ(tubeId, survivor.getComponentId());
    EXPECT_EQ(subject, survivor.getMaterialSubject());
    EXPECT_EQ(ComponentKind::BODY_TUBE, survivor.getMaterialSubject().componentKind);
    EXPECT_EQ((Color{10, 20, 30}), survivor.getMaterialSubject().figureColor);
}

/// What OutlivesItsComponent's object holds of its own, read after the tube is gone.
void expectCapturedTubeDrawing(const SceneObject& survivor, const Matrix4f& matrix,
                               const Rocket& rocket)
{
    EXPECT_EQ(matrix, survivor.getModelMatrix());
    EXPECT_EQ((Material3D{Vector3f{0.2F, 0.4F, 0.6F}}), survivor.getMaterial());
    EXPECT_EQ(3U, survivor.getMesh()->vertices().size());
    EXPECT_EQ(nullptr, survivor.findComponentIn(rocket));
}

// G4: an object holds no pointer to its component. After the component is removed (a TREE event)
// and destroyed, the object and its copies still read everything they captured; the component id
// then finds nothing in the rocket.
TEST(SceneObject, OutlivesItsComponent)
{
    SceneObjectRocket     rocket;
    const Uuid            tubeId  = rocket.tube().getId();
    const MaterialSubject subject = MaterialSubject::ofComponent(rocket.tube());
    const Matrix4f        matrix  = builderMatrix();
    const SceneObject     object =
        SceneObject::componentPart(rocket.tube(), ComponentAppearanceRole::PRIMARY, triangleMesh(),
                                   matrix, Material3D{Vector3f{0.2F, 0.4F, 0.6F}});
    EXPECT_EQ(&rocket.tube(), object.findComponentIn(rocket.rocket()));

    const SceneObject copy = copyOf(object);
    {
        // Removing the body tube destroys it (and the inner tube in it).
        const std::unique_ptr<RocketComponent> removed =
            rocket.stage().removeChild(static_cast<const RocketComponent*>(&rocket.tube()));
        ASSERT_NE(nullptr, removed);
    }

    expectCapturedTubeSubject(object, tubeId, subject);
    expectCapturedTubeDrawing(object, matrix, rocket.rocket());
    expectCapturedTubeSubject(copy, tubeId, subject);
    expectCapturedTubeDrawing(copy, matrix, rocket.rocket());
}

// A motor object keeps its motor after its mount and the mount's motor configuration are gone (the
// motor is shared and immutable).
TEST(SceneObject, MotorOutlivesItsMount)
{
    SceneObjectRocket rocket;
    const Uuid        mountId = rocket.mount().getId();
    const SceneObject object  = SceneObject::motorInstance(
        rocket.mount(), rocket.motor(), triangleMesh(), builderMatrix(), Material3D{});
    const double length = object.getMotor()->getLength();
    static_cast<void>(
        rocket.tube().removeChild(static_cast<const RocketComponent*>(&rocket.mount())));

    EXPECT_EQ(mountId, object.getComponentId());
    ASSERT_NE(nullptr, object.getMotor());
    EXPECT_EQ(length, object.getMotor()->getLength());
    EXPECT_EQ(ComponentKind::INNER_TUBE, object.getMaterialSubject().componentKind);
    EXPECT_EQ(nullptr, object.findComponentIn(rocket.rocket()));
}

// An UNDO event replaces every component (Rocket::loadFrom()) but keeps the ids: the object then
// finds the component that replaced its own.
TEST(SceneObject, FindsTheComponentAfterAnUndo)
{
    SceneObjectRocket rocket;
    Rocket            saved;
    saved.loadFrom(rocket.rocket());
    const SceneObject object =
        SceneObject::componentPart(rocket.tube(), ComponentAppearanceRole::PRIMARY, triangleMesh(),
                                   builderMatrix(), Material3D{});
    const RocketComponent* before = object.findComponentIn(rocket.rocket());
    ASSERT_NE(nullptr, before);

    rocket.rocket().loadFrom(saved);
    const RocketComponent* after = object.findComponentIn(rocket.rocket());
    ASSERT_NE(nullptr, after);
    EXPECT_EQ(object.getComponentId(), after->getId());
    EXPECT_EQ(ComponentKind::BODY_TUBE, after->kind());
}

// An object of no component finds none.
TEST(SceneObject, NoComponentFindsNothing)
{
    SceneObjectRocket rocket;
    const SceneObject axis = SceneObject::originAxis(triangleMesh(), Material3D{}, true);
    EXPECT_EQ(nullptr, axis.findComponentIn(rocket.rocket()));
    const RocketComponent& constRocket = rocket.rocket();
    EXPECT_EQ(nullptr, axis.findComponentIn(constRocket));
}

}  // namespace
}  // namespace QtRocket
