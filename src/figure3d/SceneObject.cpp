#include "QtRocket/figure3d/SceneObject.h"

#include <memory>
#include <optional>
#include <utility>

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/Material3D.h"
#include "QtRocket/figure3d/MaterialSubject.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/SceneObjectKind.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

SceneObject::SceneObject(SceneObjectKind kind, const std::optional<Uuid>& componentId,
                         const std::optional<ComponentAppearanceRole>& role,
                         std::shared_ptr<const Motor> motor, std::shared_ptr<const Mesh> mesh,
                         const Vector3f& position, Material3D material,
                         const MaterialSubject& subject)
  : m_id{Uuid::random()},
    m_kind{kind},
    m_componentId{componentId},
    m_appearanceRole{role},
    m_motor{std::move(motor)},
    m_mesh{std::move(mesh)},
    m_material{std::move(material)},
    m_subject{subject}
{
    QTROCKET_ASSERT(m_mesh != nullptr);
    QTROCKET_ASSERT((m_kind == SceneObjectKind::MOTOR) == (m_motor != nullptr));
    // Java: this.modelMatrix.translate(position) on a new matrix.
    m_modelMatrix.translate(position);
}

SceneObject SceneObject::componentPart(const Uuid& componentId, ComponentAppearanceRole role,
                                       std::shared_ptr<const Mesh> mesh,
                                       const Matrix4f& modelMatrix, Material3D material,
                                       const MaterialSubject& subject)
{
    SceneObject object{
        SceneObjectKind::COMPONENT, componentId,         role,   nullptr, std::move(mesh),
        Vector3f{0.0F, 0.0F, 0.0F}, std::move(material), subject};
    object.m_modelMatrix.set(modelMatrix);
    return object;
}

SceneObject SceneObject::componentPart(const RocketComponent&      component,
                                       ComponentAppearanceRole     role,
                                       std::shared_ptr<const Mesh> mesh,
                                       const Matrix4f& modelMatrix, Material3D material)
{
    return componentPart(component.getId(), role, std::move(mesh), modelMatrix, std::move(material),
                         MaterialSubject::ofComponent(component));
}

SceneObject SceneObject::motorInstance(const Uuid& mountId, std::shared_ptr<const Motor> motor,
                                       std::shared_ptr<const Mesh> mesh,
                                       const Matrix4f& modelMatrix, Material3D material,
                                       const MaterialSubject& subject)
{
    SceneObject object{SceneObjectKind::MOTOR, mountId,         std::nullopt,
                       std::move(motor),       std::move(mesh), Vector3f{0.0F, 0.0F, 0.0F},
                       std::move(material),    subject};
    object.m_modelMatrix.set(modelMatrix);
    return object;
}

SceneObject SceneObject::motorInstance(const RocketComponent&       mount,
                                       std::shared_ptr<const Motor> motor,
                                       std::shared_ptr<const Mesh>  mesh,
                                       const Matrix4f& modelMatrix, Material3D material)
{
    return motorInstance(mount.getId(), std::move(motor), std::move(mesh), modelMatrix,
                         std::move(material), MaterialSubject::ofMotor(mount));
}

SceneObject SceneObject::originAxis(std::shared_ptr<const Mesh> mesh, Material3D material,
                                    bool renderOnTop)
{
    SceneObject object{SceneObjectKind::ORIGIN_AXIS,
                       std::nullopt,
                       ComponentAppearanceRole::PRIMARY,
                       nullptr,
                       std::move(mesh),
                       Vector3f{0.0F, 0.0F, 0.0F},
                       std::move(material),
                       MaterialSubject{}};
    object.m_selectable  = false;
    object.m_renderOnTop = renderOnTop;
    return object;
}

SceneObject SceneObject::lightVisualizer(std::shared_ptr<const Mesh> mesh, const Vector3f& position,
                                         Material3D material, bool selectable)
{
    SceneObject object{SceneObjectKind::LIGHT_VISUALIZER,
                       std::nullopt,
                       ComponentAppearanceRole::PRIMARY,
                       nullptr,
                       std::move(mesh),
                       position,
                       std::move(material),
                       MaterialSubject{}};
    object.m_selectable  = selectable;
    object.m_renderOnTop = true;
    return object;
}

std::optional<Uuid> SceneObject::getAppearanceSourceId() const
{
    if (m_kind == SceneObjectKind::COMPONENT)
    {
        return m_componentId;
    }
    return std::nullopt;
}

void SceneObject::setPosition(const Vector3f& position) noexcept
{
    m_modelMatrix.setTranslation(position);
}

RocketComponent* SceneObject::findComponentIn(RocketComponent& root) const noexcept
{
    return m_componentId.has_value() ? root.findComponent(*m_componentId) : nullptr;
}

const RocketComponent* SceneObject::findComponentIn(const RocketComponent& root) const noexcept
{
    return m_componentId.has_value() ? root.findComponent(*m_componentId) : nullptr;
}

}  // namespace QtRocket
