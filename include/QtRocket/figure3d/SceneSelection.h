#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

/// The selection of a 3D view's scene (OpenRocket's Scene: its selected objects, updateSelection(),
/// setSelection(), and RocketSceneSynchronizer's restoration after a rebuild), held by ids: the
/// components whose objects are selected, and the selected objects of no component (a light's
/// visualizer, the only such object a click can pick) by SceneObject::getId().
///
/// Java selects scene objects; a component's objects are always selected together (every object of
/// a component, its instances, material roles and, for a mount, its motors), so the component's id
/// stands for them all: isSelected() of an object is whether its component's id is here (an object
/// of no component: its own id). Ids survive what pointers do not: the selection outlives a TREE or
/// UNDO event and the rebuild after it (O-M6-7).
///
/// The scene's objects are passed to each operation that reads them, as a span (the scene's list,
/// Milestone 6 run 2's S4); the outline pass (Milestone 6 run 3) draws the objects isSelected()
/// gives; the GUI (Milestone 6 run 4) passes getComponentIds() to RocketPanel's click rules, as
/// Java's selection bridge passes the selected objects' components (RocketFigure3d.java:297-328).
///
/// Deviation: after an undo or redo, which replaces every component (Rocket::loadFrom()) and so
/// rebuilds the scene, the selection stays on the components with the same ids; Java's restoration
/// compares component objects, which an undo replaced, so it drops the selection there.
class SceneSelection
{
public:
    /// Nothing selected.
    SceneSelection() = default;

    /// The selected components' ids, in the order they were selected (after setComponents() or a
    /// rebuild, in the order of their first object in the scene).
    [[nodiscard]] const std::vector<Uuid>& getComponentIds() const noexcept
    {
        return m_componentIds;
    }

    /// The selected objects of no component, by SceneObject::getId(), in the order they were
    /// selected.
    [[nodiscard]] const std::vector<Uuid>& getObjectIds() const noexcept { return m_objectIds; }

    /// Whether nothing is selected (getSelectedObjects().isEmpty()).
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return m_componentIds.empty() && m_objectIds.empty();
    }

    /// Whether the component @p componentId is selected.
    [[nodiscard]] bool containsComponent(const Uuid& componentId) const noexcept;

    /// isSelected() of @p object: its component is selected, or, for an object of no component,
    /// the object itself.
    [[nodiscard]] bool isSelected(const SceneObject& object) const noexcept;

    /// updateSelection(raycaster, isMultiSelect) (Scene.java:277-359) for the object @p hitIndex of
    /// @p objects that a click hit (the picker's nearest hit), or nullopt when it hit nothing; true
    /// when the selection changed (Java then notifies its listeners).
    /// - A hit on a component's object: with @p multiSelect and the component selected, the
    ///   component is deselected; otherwise, without @p multiSelect, everything is deselected first
    ///   (a change even when it was the one selected), and the component is selected.
    /// - A hit on an object of no component: the same for the object alone.
    /// - No hit: without @p multiSelect everything is deselected (a change even when nothing was
    ///   selected); with it nothing happens.
    /// @throws BugError when @p hitIndex is no index of @p objects.
    bool applyPick(std::span<const SceneObject> objects, std::optional<std::size_t> hitIndex,
                   bool multiSelect);

    /// RocketFigure3d.setSelection(components) (RocketFigure3d.java:771-805, the tree's selection
    /// shown in the view) and Scene.setSelection(): selects exactly the components of
    /// @p componentIds that have an object in @p objects, in the order of their first object there;
    /// the objects of no component are deselected. Java notifies its listeners whatever changed.
    void setComponents(std::span<const SceneObject> objects, std::span<const Uuid> componentIds);

    /// The selection after a rebuild replaced the scene's rocket objects with @p objects
    /// (RocketSceneSynchronizer.java:378-474: capture, then restoreSelectionAfterRebuild()): the
    /// selected components that still have an object, in the order of their first object, and the
    /// selected objects of no component that are still in the scene (the visualizers survive a
    /// rebuild). True when Java notifies its listeners: something was selected before.
    bool restoreAfterRebuild(std::span<const SceneObject> objects);

    /// Deselects everything.
    void clear() noexcept;

    [[nodiscard]] friend bool operator==(const SceneSelection& a,
                                         const SceneSelection& b) = default;

private:
    std::vector<Uuid> m_componentIds;
    std::vector<Uuid> m_objectIds;
};

}  // namespace QtRocket
