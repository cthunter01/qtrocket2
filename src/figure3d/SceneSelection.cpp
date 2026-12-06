#include "QtRocket/figure3d/SceneSelection.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

[[nodiscard]] bool containsId(const std::vector<Uuid>& ids, const Uuid& id) noexcept
{
    return std::ranges::find(ids, id) != ids.end();
}

/// Removes @p id from @p ids; true when it was there.
bool eraseId(std::vector<Uuid>& ids, const Uuid& id)
{
    return std::erase(ids, id) > 0;
}

/// Whether some object of @p objects is the object of no component @p objectId.
[[nodiscard]] bool holdsObjectOfNoComponent(std::span<const SceneObject> objects,
                                            const Uuid&                  objectId) noexcept
{
    return std::ranges::any_of(objects, [&objectId](const SceneObject& object) {
        return !object.getComponentId().has_value() && object.getId() == objectId;
    });
}

/// The components of @p objects for which @p keep is true, each once, in the order of its first
/// object.
template <class Predicate>
[[nodiscard]] std::vector<Uuid> componentsInSceneOrder(std::span<const SceneObject> objects,
                                                       Predicate                    keep)
{
    std::vector<Uuid> ids;
    for (const SceneObject& object : objects)
    {
        const std::optional<Uuid>& componentId = object.getComponentId();
        if (componentId.has_value() && keep(*componentId) && !containsId(ids, *componentId))
        {
            ids.push_back(*componentId);
        }
    }
    return ids;
}

}  // namespace

bool SceneSelection::containsComponent(const Uuid& componentId) const noexcept
{
    return containsId(m_componentIds, componentId);
}

bool SceneSelection::isSelected(const SceneObject& object) const noexcept
{
    const std::optional<Uuid>& componentId = object.getComponentId();
    return componentId.has_value() ? containsId(m_componentIds, *componentId)
                                   : containsId(m_objectIds, object.getId());
}

std::optional<Uuid> SceneSelection::clickedComponentId(std::span<const SceneObject> objects,
                                                       std::optional<std::size_t>   hitIndex)
{
    if (!hitIndex.has_value())
    {
        return std::nullopt;
    }
    QTROCKET_ASSERT(*hitIndex < objects.size());
    return objects[*hitIndex].getComponentId();
}

bool SceneSelection::applyPick(std::span<const SceneObject> objects,
                               std::optional<std::size_t> hitIndex, bool multiSelect)
{
    if (!hitIndex.has_value())
    {
        // No object under the cursor: a plain click clears (and notifies), a multi-select click
        // does nothing.
        if (multiSelect)
        {
            return false;
        }
        clear();
        return true;
    }
    QTROCKET_ASSERT(*hitIndex < objects.size());
    const SceneObject&         hit         = objects[*hitIndex];
    const std::optional<Uuid>& componentId = hit.getComponentId();
    // A component's objects are selected and deselected together, an object of no component (a
    // light visualizer) alone.
    std::vector<Uuid>& ids = componentId.has_value() ? m_componentIds : m_objectIds;
    const Uuid&        id  = componentId.has_value() ? *componentId : hit.getId();

    if (multiSelect && containsId(ids, id))
    {
        return eraseId(ids, id);
    }
    bool changed = false;
    if (!multiSelect)
    {
        clear();
        changed = true;
    }
    if (!containsId(ids, id))
    {
        ids.push_back(id);
        changed = true;
    }
    return changed;
}

void SceneSelection::setComponents(std::span<const SceneObject> objects,
                                   std::span<const Uuid>        componentIds)
{
    m_objectIds.clear();
    m_componentIds = componentsInSceneOrder(objects, [componentIds](const Uuid& id) {
        return std::ranges::find(componentIds, id) != componentIds.end();
    });
}

bool SceneSelection::restoreAfterRebuild(std::span<const SceneObject> objects)
{
    const bool hadSelection = !isEmpty();
    if (!hadSelection)
    {
        return false;
    }
    std::vector<Uuid> objectIds;
    for (const Uuid& objectId : m_objectIds)
    {
        if (holdsObjectOfNoComponent(objects, objectId))
        {
            objectIds.push_back(objectId);
        }
    }
    const std::vector<Uuid> selectedComponents = m_componentIds;
    m_componentIds = componentsInSceneOrder(objects, [&selectedComponents](const Uuid& id) {
        return containsId(selectedComponents, id);
    });
    m_objectIds    = std::move(objectIds);
    return true;
}

void SceneSelection::clear() noexcept
{
    m_componentIds.clear();
    m_objectIds.clear();
}

}  // namespace QtRocket
