#include "QtRocket/figure3d/ScenePicker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Camera.h"
#include "QtRocket/figure3d/MeshVertex.h"
#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

/// A direction component below this magnitude is parallel to its slab
/// (ScenePinsProbe.candidates()).
constexpr double kParallelDirection = 1e-12;

/// The widening of an object's world bounds, relative to 1 plus its largest absolute coordinate.
constexpr float kBoundsMargin = 1e-3F;

/// Java's Math.min(float, float): NaN when either is NaN, -0 below +0 (exact through double).
[[nodiscard]] float javaMinFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMin(static_cast<double>(a), static_cast<double>(b)));
}

/// Java's Math.max(float, float).
[[nodiscard]] float javaMaxFloat(float a, float b) noexcept
{
    return static_cast<float>(MathUtil::javaMax(static_cast<double>(a), static_cast<double>(b)));
}

}  // namespace

ScenePicker::ScenePicker(std::span<const SceneObject> objects) : m_objects{objects}
{
    for (std::size_t index = 0; index < m_objects.size(); ++index)
    {
        const SceneObject& object = m_objects[index];
        if (object.isSelectable())
        {
            m_candidates.push_back(
                Candidate{.objectIndex = index, .bounds = worldBoundsOf(object)});
        }
    }
}

Raycaster ScenePicker::rayAt(int windowX, int windowY, const ViewportDimensions& viewport,
                             const Camera& camera) noexcept
{
    // DefaultSceneInputProcessor.convertToFramebufferCoordinates(), then the raycaster in the
    // framebuffer's pixels.
    Raycaster raycaster;
    raycaster.update(static_cast<float>(viewport.windowToFramebufferX(windowX)),
                     static_cast<float>(viewport.windowToFramebufferY(windowY)),
                     viewport.getFramebufferWidth(), viewport.getFramebufferHeight(), camera);
    return raycaster;
}

std::vector<std::size_t> ScenePicker::candidates(const Raycaster& raycaster) const
{
    std::vector<std::size_t> indices;
    for (const Candidate& candidate : m_candidates)
    {
        if (rayMeets(candidate.bounds, raycaster.getRayOrigin(), raycaster.getRayDirection()))
        {
            indices.push_back(candidate.objectIndex);
        }
    }
    return indices;
}

std::optional<ScenePicker::Pick> ScenePicker::pick(const Raycaster& raycaster) const
{
    const std::vector<std::size_t>      indices = candidates(raycaster);
    const std::optional<Raycaster::Hit> hit     = raycaster.intersect(m_objects, indices);
    if (!hit.has_value())
    {
        return std::nullopt;
    }
    return Pick{
        .objectIndex = hit->objectIndex,
        .distance    = hit->distance,
        .componentId = SceneSelection::clickedComponentId(m_objects, hit->objectIndex),
    };
}

std::optional<ScenePicker::Pick> ScenePicker::pickAt(int windowX, int windowY,
                                                     const ViewportDimensions& viewport,
                                                     const Camera&             camera) const
{
    return pick(rayAt(windowX, windowY, viewport, camera));
}

std::optional<ScenePicker::Bounds> ScenePicker::worldBounds(std::size_t objectIndex) const
{
    QTROCKET_ASSERT(objectIndex < m_objects.size());
    const auto found =
        std::ranges::lower_bound(m_candidates, objectIndex, {}, &Candidate::objectIndex);
    if (found == m_candidates.end() || found->objectIndex != objectIndex)
    {
        return std::nullopt;
    }
    return found->bounds;
}

ScenePicker::Bounds ScenePicker::worldBoundsOf(const SceneObject& object)
{
    constexpr float kLargest = std::numeric_limits<float>::max();
    Bounds          bounds{kLargest, kLargest, kLargest, -kLargest, -kLargest, -kLargest};
    Vector3f        position;
    for (const MeshVertex& vertex : object.getMesh()->vertices())
    {
        object.getModelMatrix().transformPosition(position.set(vertex.position));
        // A world position that is not finite would make the bounds NaN (Math.min and max keep a
        // NaN), and no ray would meet them, though the object's finite triangles can be hit. A
        // triangle with such a corner is never hit (Moller-Trumbore's t becomes NaN or 0), so the
        // bounds of the finite positions hold every hit: the pick stays the one over every object.
        // (ScenePinsProbe.worldBoxes() keeps the NaN; no design's mesh has such a vertex.)
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
        {
            continue;
        }
        bounds[0] = javaMinFloat(bounds[0], position.x);
        bounds[1] = javaMinFloat(bounds[1], position.y);
        bounds[2] = javaMinFloat(bounds[2], position.z);
        bounds[3] = javaMaxFloat(bounds[3], position.x);
        bounds[4] = javaMaxFloat(bounds[4], position.y);
        bounds[5] = javaMaxFloat(bounds[5], position.z);
    }
    float largest = 0.0F;
    for (const float value : bounds)
    {
        largest = javaMaxFloat(largest, std::abs(value));
    }
    const float margin = kBoundsMargin * (1.0F + largest);
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        bounds.at(axis) -= margin;
        bounds.at(axis + 3) += margin;
    }
    return bounds;
}

bool ScenePicker::rayMeets(const Bounds& bounds, const Vector3f& origin,
                           const Vector3f& direction) noexcept
{
    const std::array<double, 3> start{static_cast<double>(origin.x), static_cast<double>(origin.y),
                                      static_cast<double>(origin.z)};
    const std::array<double, 3> along{static_cast<double>(direction.x),
                                      static_cast<double>(direction.y),
                                      static_cast<double>(direction.z)};
    double                      enterDistance = -std::numeric_limits<double>::infinity();
    double                      leaveDistance = std::numeric_limits<double>::infinity();
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        const auto low  = static_cast<double>(bounds.at(axis));
        const auto high = static_cast<double>(bounds.at(axis + 3));
        if (std::abs(along.at(axis)) < kParallelDirection)
        {
            // Java's meets = origin >= min && origin <= max (a NaN meets nothing).
            const bool meets = start.at(axis) >= low && start.at(axis) <= high;
            if (!meets)
            {
                return false;
            }
            continue;
        }
        const double t1 = (low - start.at(axis)) / along.at(axis);
        const double t2 = (high - start.at(axis)) / along.at(axis);
        enterDistance   = MathUtil::javaMax(enterDistance, MathUtil::javaMin(t1, t2));
        leaveDistance   = MathUtil::javaMin(leaveDistance, MathUtil::javaMax(t1, t2));
    }
    return leaveDistance >= MathUtil::javaMax(enterDistance, 0.0);
}

}  // namespace QtRocket
