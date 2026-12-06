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
/// gives.
///
/// A click (Milestone 6 runs 2 and 4; O-M6-20, with OpenRocket bugs 119 and 120 fixed): the
/// picker's nearest selectable hit resolves to one component, clickedComponentId() (a motor gives
/// its mount), and that component alone, with the mouse event, goes to RocketPanel's 2D click
/// rules, which change the tree's selection; the view's selection then follows the tree through
/// setComponents(objects, the tree's selection), also when the rules changed nothing. Never hand
/// getComponentIds() to the click rules as the clicked components: Java's selection bridge does
/// (RocketFigure3d.java:302-315), after applyPick() changed the scene's selection, and that is
/// both bugs. Bug 119: a Shift+click on a selected component of a multi-selection leaves the others
/// in the scene's selection, they arrive as "clicked", and RocketPanel.java:1413-1420 removes
/// clicked[0], another component, from the tree (the one clicked stays). Bug 120: a plain click on
/// one component of a multi-selection reduces the scene's selection to it, RocketPanel.java:
/// 1432-1437 leaves the tree's selection as it is, and the outline stays on the one component
/// while the tree keeps them all. applyPick() is Java's Scene.updateSelection(), kept as the
/// reference of Java's behaviour (the tests pin it); the click path uses it at most for an object
/// of no component (a light visualizer's sun, which no tree holds).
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

    /// The component a click on the object @p hitIndex of @p objects (the picker's nearest
    /// selectable hit, or nullopt when it hit nothing) clicked: the object's getComponentId() (a
    /// motor's: its mount's), or nullopt for no hit or an object of no component. This, not the
    /// selection applyPick() leaves, is what RocketPanel's click rules take (the class comment:
    /// OpenRocket bugs 119 and 120).
    /// @throws BugError when @p hitIndex is no index of @p objects.
    [[nodiscard]] static std::optional<Uuid> clickedComponentId(
        std::span<const SceneObject> objects, std::optional<std::size_t> hitIndex);

    /// updateSelection(raycaster, isMultiSelect) (Scene.java:277-359) for the object @p hitIndex of
    /// @p objects that a click hit (the picker's nearest hit), or nullopt when it hit nothing; true
    /// when the selection changed (Java then notifies its listeners). Java's behaviour, not the
    /// click path of the view (the class comment: OpenRocket bugs 119 and 120).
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
