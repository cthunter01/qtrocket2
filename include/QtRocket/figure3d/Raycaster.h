#pragma once

#include <cstddef>
#include <optional>
#include <span>

#include "QtRocket/figure3d/Vector3f.h"

namespace QtRocket
{

class Camera;
class Matrix4f;
class Mesh;
class SceneObject;

/// The pick ray of the 3D view (OpenRocket's figure3d/math/DefaultRaycaster with its interface
/// Raycaster): the ray from the camera's eye through a framebuffer pixel, and the nearest scene
/// object it meets, on the CPU.
///
/// - update(): the ray through the framebuffer point (@p mouseX, @p mouseY) of a framebuffer of
///   @p viewportWidth x @p viewportHeight pixels (the window point taken to the framebuffer by
///   ViewportDimensions::windowToFramebufferX() and Y(), Java's Math.round: the caller's), in
///   Java's float arithmetic: the normalized device coordinates (2 x / w - 1, 1 - 2 y / h) on the
///   near plane (z -1, w 1) through the inverse of the camera's projection, the eye direction
///   (z -1, w 0) through the inverse of its view matrix, normalized (JOML's invert() by the
///   matrices' properties, Matrix4f::transform() of a Vector4f, Vector3f::normalize()); the
///   origin is the camera's eye (Camera::getPosition()). The camera's matrices and eye are those
///   of its last update().
/// - intersects(): Moller-Trumbore on both faces of every triangle of a mesh, each corner through
///   the model matrix (Matrix4f::transformPosition()), with Java's epsilon 1e-7 for a ray parallel
///   to the triangle and for the distance; the distance of the nearest hit along the ray (world
///   units: the direction is a unit vector), or -1.
/// - intersect() and getIntersectedObject(): the nearest object among the selectable ones
///   (SceneObject::isSelectable(); an origin axis never is), strictly nearer to replace an
///   earlier one (the first object in the list wins a tie), as the index of the object in the
///   list (Java returns the object).
///
/// The ray is kept until the next update(); a raycaster is a plain value of the GUI thread (no
/// pointer to the camera or the objects is kept).
///
/// Deviations from Java: the interface Raycaster (this one implementation) is not ported; a hit is
/// an index into the list, not the object (scene objects are values here, and the GUI resolves
/// a hit to its component through the id: SceneSelection::clickedComponentId()); intersect()
/// also gives the hit's distance and intersect(objects, candidates) looks at some of the objects
/// only, for the picker's prefilter (ScenePicker); intersects(), private in Java, is public, so
/// that a test and the pins' samples can read the distance of one object's hit.
class Raycaster
{
public:
    /// The nearest hit: the object's index in the list given and the distance along the ray.
    struct Hit
    {
        std::size_t objectIndex{};
        float       distance{};

        [[nodiscard]] friend bool operator==(const Hit& a, const Hit& b) noexcept = default;
    };

    /// No ray yet: the origin and the direction are (0, 0, 0).
    Raycaster() noexcept = default;

    /// update(mouseX, mouseY, viewportWidth, viewportHeight, camera): the ray of @p camera
    /// through the framebuffer point (@p mouseX, @p mouseY) of a framebuffer of @p viewportWidth x
    /// @p viewportHeight pixels (above).
    void update(float mouseX, float mouseY, int viewportWidth, int viewportHeight,
                const Camera& camera) noexcept;

    /// getIntersectedObject(objects): the index of the nearest selectable object of @p objects the
    /// ray meets, or nullopt.
    /// @throws BugError when an object's mesh has an index out of range or an incomplete triangle
    ///         (Java: IndexOutOfBoundsException).
    [[nodiscard]] std::optional<std::size_t> getIntersectedObject(
        std::span<const SceneObject> objects) const;

    /// getIntersectedObject() with the distance of its hit.
    /// @throws BugError as getIntersectedObject().
    [[nodiscard]] std::optional<Hit> intersect(std::span<const SceneObject> objects) const;

    /// intersect() over the objects of @p objects at the indices @p candidates alone, in their
    /// order (an increasing list gives what intersect() over all of them gives, when the others
    /// have no triangle the ray meets: ScenePicker's prefilter).
    /// @throws BugError for an index out of range, and as getIntersectedObject().
    [[nodiscard]] std::optional<Hit> intersect(std::span<const SceneObject> objects,
                                               std::span<const std::size_t> candidates) const;

    /// intersects(mesh, modelMatrix): the distance along the ray of the nearest hit on @p mesh
    /// placed by @p modelMatrix, or -1 when the ray meets none of its triangles (above).
    /// @throws BugError as getIntersectedObject().
    [[nodiscard]] float intersects(const Mesh& mesh, const Matrix4f& modelMatrix) const;

    /// getRayOrigin(): the camera's eye (world units).
    [[nodiscard]] const Vector3f& getRayOrigin() const noexcept { return m_rayOrigin; }

    /// getRayDirection(): the ray's unit direction.
    [[nodiscard]] const Vector3f& getRayDirection() const noexcept { return m_rayDirection; }

private:
    /// Java's loop body: the object @p index of @p objects tried against the nearest hit so far.
    void tryObject(std::span<const SceneObject> objects, std::size_t index,
                   std::optional<Hit>& nearest) const;

    Vector3f m_rayOrigin;
    Vector3f m_rayDirection;
};

}  // namespace QtRocket
