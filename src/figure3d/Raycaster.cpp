#include "QtRocket/figure3d/Raycaster.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/Matrix4f.h"
#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// DefaultRaycaster.INTERSECTION_EPSILON: a determinant of a ray parallel to a triangle, and the
/// least distance of a hit.
constexpr float kIntersectionEpsilon = 0.0000001F;

/// The position of the vertex @p index of @p vertices (Java's vertices.get(indices.get(i))).
[[nodiscard]] const Vector3f& positionAt(const std::vector<MeshVertex>& vertices,
                                         std::uint32_t                  index)
{
    QTROCKET_ASSERT(index < vertices.size());
    return vertices[index].position;
}

}  // namespace

void Raycaster::update(float mouseX, float mouseY, int viewportWidth, int viewportHeight,
                       const Camera& camera) noexcept
{
    // 1. Normalized device coordinates, on the near plane.
    const float ndcX = ((2.0F * mouseX) / static_cast<float>(viewportWidth)) - 1.0F;
    const float ndcY = 1.0F - ((2.0F * mouseY) / static_cast<float>(viewportHeight));
    const float ndcZ = -1.0F;

    // 2. Homogeneous clip coordinates.
    const Vector4f clipCoords(ndcX, ndcY, ndcZ, 1.0F);

    // 3. Eye (camera) coordinates: a direction into the screen.
    Matrix4f invertedProjection;
    camera.getProjectionMatrix().invert(invertedProjection);
    Vector4f eyeCoords;
    eyeCoords.set(clipCoords);
    invertedProjection.transform(eyeCoords);
    eyeCoords.z = -1.0F;
    eyeCoords.w = 0.0F;

    // 4. World coordinates.
    Matrix4f invertedView;
    camera.getViewMatrix().invert(invertedView);
    Vector4f worldCoords;
    worldCoords.set(eyeCoords);
    invertedView.transform(worldCoords);

    m_rayDirection.set(worldCoords.x, worldCoords.y, worldCoords.z).normalize();
    m_rayOrigin = camera.getPosition();
}

std::optional<std::size_t> Raycaster::getIntersectedObject(
    std::span<const SceneObject> objects) const
{
    const std::optional<Hit> hit = intersect(objects);
    return hit.has_value() ? std::optional<std::size_t>(hit->objectIndex) : std::nullopt;
}

std::optional<Raycaster::Hit> Raycaster::intersect(std::span<const SceneObject> objects) const
{
    std::optional<Hit> nearest;
    for (std::size_t index = 0; index < objects.size(); ++index)
    {
        tryObject(objects, index, nearest);
    }
    return nearest;
}

std::optional<Raycaster::Hit> Raycaster::intersect(std::span<const SceneObject> objects,
                                                   std::span<const std::size_t> candidates) const
{
    std::optional<Hit> nearest;
    for (const std::size_t index : candidates)
    {
        QTROCKET_ASSERT(index < objects.size());
        tryObject(objects, index, nearest);
    }
    return nearest;
}

void Raycaster::tryObject(std::span<const SceneObject> objects, std::size_t index,
                          std::optional<Hit>& nearest) const
{
    const SceneObject& object = objects[index];
    if (!object.isSelectable())
    {
        return;
    }
    // Java's closestDistance starts at Float.MAX_VALUE: a hit at exactly that distance is none.
    const float closestDistance =
        nearest.has_value() ? nearest->distance : std::numeric_limits<float>::max();
    const float distance = intersects(*object.getMesh(), object.getModelMatrix());
    if (distance >= 0.0F && distance < closestDistance)
    {
        nearest = Hit{.objectIndex = index, .distance = distance};
    }
}

float Raycaster::intersects(const Mesh& mesh, const Matrix4f& modelMatrix) const
{
    float closestDistance = -1.0F;

    const std::vector<MeshVertex>&    vertices = mesh.vertices();
    const std::vector<std::uint32_t>& indices  = mesh.indices();
    // Java reads indices.get(i + 1) and (i + 2) of the last triangle and throws when it is short.
    QTROCKET_ASSERT(indices.size() % 3 == 0);

    Vector3f vertex0;
    Vector3f vertex1;
    Vector3f vertex2;
    Vector3f edge1;
    Vector3f edge2;
    Vector3f cross;
    Vector3f originOffset;
    Vector3f barycentricCross;
    for (std::size_t i = 0; i < indices.size(); i += 3)
    {
        vertex0.set(positionAt(vertices, indices[i]));
        vertex1.set(positionAt(vertices, indices[i + 1]));
        vertex2.set(positionAt(vertices, indices[i + 2]));

        modelMatrix.transformPosition(vertex0);
        modelMatrix.transformPosition(vertex1);
        modelMatrix.transformPosition(vertex2);

        edge1.set(vertex1).sub(vertex0);
        edge2.set(vertex2).sub(vertex0);
        cross.set(m_rayDirection).cross(edge2);
        const float a = edge1.dot(cross);

        if (a > -kIntersectionEpsilon && a < kIntersectionEpsilon)
        {
            continue;
        }

        const float f = 1.0F / a;
        originOffset.set(m_rayOrigin).sub(vertex0);
        const float u = f * originOffset.dot(cross);
        if (u < 0.0F || u > 1.0F)
        {
            continue;
        }

        barycentricCross.set(originOffset).cross(edge1);
        const float v = f * m_rayDirection.dot(barycentricCross);
        if (v < 0.0F || u + v > 1.0F)
        {
            continue;
        }

        const float t = f * edge2.dot(barycentricCross);
        if (t > kIntersectionEpsilon && (closestDistance < 0.0F || t < closestDistance))
        {
            closestDistance = t;
        }
    }
    return closestDistance;
}

}  // namespace QtRocket
