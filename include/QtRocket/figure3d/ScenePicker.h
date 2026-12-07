#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/Raycaster.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

class Camera;
class SceneObject;
class ViewportDimensions;

/// What a click on the 3D view picks (OpenRocket's DefaultSceneInputProcessor.processClickInput()
/// and the hit of Scene.updateSelection(), without the selection): the window point taken to the
/// framebuffer, the camera's ray through it (Raycaster) and the nearest selectable scene object it
/// meets, with the component that object selects.
///
/// - rayAt(): processClickInput()'s ray. The window point (logical pixels, as a QMouseEvent gives
///   it) goes to the framebuffer through ViewportDimensions::windowToFramebufferX() and Y() (Java's
///   Math.round of the point times the display scale: 12.5 gives 13), and the ray is the
///   raycaster's of that framebuffer pixel in a framebuffer of the viewport's size (the camera's
///   last update()). The picker alone sees the framebuffer: the wheel and the pan take window
///   coordinates (SceneInput).
/// - pick(): the nearest hit among the selectable objects (Raycaster::intersect(): Moller-Trumbore
///   on both faces of every triangle under the object's model matrix, the first object in the list
///   wins a tie), as a Pick: the object's index in the list, the distance of the hit along the ray
///   and the component it selects, SceneSelection::clickedComponentId() (a component's part
///   selects its component, a motor its mount; an object of no component, a light visualizer's
///   sun, none). An inner component is never picked through the body tube around it, in "3D
///   Figure" either: the nearest hit wins. Never a component pointer: the GUI finds the component
///   by its id (SceneObject::findComponentIn()), which a TREE or UNDO event may have removed.
/// - The prefilter (ScenePinsProbe.candidates() of the gui-pins family figure3d-scene, README.md
///   "The picks"): the picker computes each selectable object's world bounds once (the minimum and
///   maximum of its mesh's vertices through its model matrix, Matrix4f::transformPosition() as the
///   raycaster transforms them, in float, widened on each side by 1e-3 (1 + the largest absolute
///   coordinate)) and a pick tries only the objects whose widened bounds the ray meets (a slab
///   test in double; a direction component below 1e-12 in magnitude is parallel to its slab), in
///   the list's order. An object whose bounds the ray misses has no triangle the ray meets (its
///   hits lie inside its bounds, and the widening covers the rounding), and the order decides the
///   ties as before, so the pick is the one over every object: candidates() changes how fast a pick
///   is, never what it picks (the probe's transcript is the same either way, and ScenePickerTests
///   compares the two). That holds for every mesh because the bounds leave out a vertex whose world
///   position is not finite (a NaN would make them NaN, met by no ray), whose triangles the
///   raycaster never hits (Moller-Trumbore's distance becomes NaN or 0 there); the probe keeps such
///   a vertex, which no pinned design has (the one deviation from its worldBoxes()).
///
/// The window points are integer logical pixels, as Java's AWT events give them (e.getX(),
/// e.getY()): the GUI passes QMouseEvent::position().toPoint() (a fractional display scale gives
/// fractional positions, which Qt's toPoint() rounds to the nearest integer), never a truncation.
///
/// A picker looks at the objects it was made with as they were: it keeps the list (a span of the
/// host's objects, which must outlive it) and their bounds. A rebuild of the list, a rocket drag
/// (which turns the rocket objects' model matrices) or a light's move makes a new picker: make one
/// for a click, or for a grid of picks on an unchanged scene (the pins' 800 cells of a step). It
/// belongs to the GUI thread, as the objects do.
///
/// Deviations from Java: Java's processClickInput() hands the hit to Scene.updateSelection(),
/// whose rules QtRocket keeps in SceneSelection::applyPick() and does not use on a click (the
/// click goes to RocketPanel's 2D rules: SceneSelection's class comment, OpenRocket bugs 119 and
/// 120); the prefilter is the pins' probe's, not OpenRocket's (OpenRocket tries every object; the
/// result is the same).
class ScenePicker
{
public:
    /// The object a pick hit.
    struct Pick
    {
        /// The object's index in the picker's list.
        std::size_t objectIndex{};
        /// The hit's distance along the ray (world units).
        float distance{};
        /// The component the object selects (SceneSelection::clickedComponentId(): its own, a
        /// motor's mount), or nullopt for an object of no component.
        std::optional<Uuid> componentId;

        [[nodiscard]] friend bool operator==(const Pick& a, const Pick& b) noexcept = default;
    };

    /// The widened world bounds of an object: min x, y, z, max x, y, z (world units).
    using Bounds = std::array<float, 6>;

    /// The picker of @p objects as they are now (the host's list, which must outlive it): the
    /// widened world bounds of each selectable object.
    explicit ScenePicker(std::span<const SceneObject> objects);

    /// The objects the picker was made with.
    [[nodiscard]] std::span<const SceneObject> getObjects() const noexcept { return m_objects; }

    /// processClickInput()'s ray of @p camera through the window point (@p windowX, @p windowY) of
    /// @p viewport (above).
    [[nodiscard]] static Raycaster rayAt(int windowX, int windowY,
                                         const ViewportDimensions& viewport,
                                         const Camera&             camera) noexcept;

    /// The indices of the selectable objects whose widened world bounds @p raycaster's ray meets
    /// (at a distance of 0 or more), in the list's order.
    [[nodiscard]] std::vector<std::size_t> candidates(const Raycaster& raycaster) const;

    /// The nearest selectable object @p raycaster's ray hits (Raycaster::intersect() over
    /// candidates(), which is its result over every object), or nullopt.
    /// @throws BugError when an object's mesh has an index out of range or an incomplete triangle.
    [[nodiscard]] std::optional<Pick> pick(const Raycaster& raycaster) const;

    /// pick() of rayAt(@p windowX, @p windowY, @p viewport, @p camera): what a click at that
    /// window point picks.
    /// @throws BugError as pick().
    [[nodiscard]] std::optional<Pick> pickAt(int windowX, int windowY,
                                             const ViewportDimensions& viewport,
                                             const Camera&             camera) const;

    /// The widened world bounds of the object @p objectIndex (above), or nullopt for an object
    /// that is not selectable.
    /// @throws BugError when @p objectIndex is no index of the objects.
    [[nodiscard]] std::optional<Bounds> worldBounds(std::size_t objectIndex) const;

    /// The widened world bounds of @p object as it is now (ScenePinsProbe.worldBoxes()).
    [[nodiscard]] static Bounds worldBoundsOf(const SceneObject& object);

    /// Whether the ray from @p origin along @p direction meets @p bounds at a distance of 0 or
    /// more (ScenePinsProbe.candidates()' slab test, in double).
    [[nodiscard]] static bool rayMeets(const Bounds& bounds, const Vector3f& origin,
                                       const Vector3f& direction) noexcept;

private:
    /// A selectable object and its widened world bounds.
    struct Candidate
    {
        std::size_t objectIndex{};
        Bounds      bounds{};
    };

    std::span<const SceneObject> m_objects;
    std::vector<Candidate>       m_candidates;
};

}  // namespace QtRocket
