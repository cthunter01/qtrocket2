#include "QtRocket/rocket/MaterialUse.h"

#include <algorithm>
#include <vector>

#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"

namespace QtRocket
{

std::vector<Material> MaterialUse::materialsOf(const RocketComponent& component)
{
    std::vector<Material> materials = component.getAllMaterials();
    // OpenRocket bug 80: Java's in-use test misses the fillet material, which FinSet's
    // getAllMaterials() does not list (see the header).
    if (const auto* fins = dynamic_cast<const FinSet*>(&component))
    {
        materials.push_back(fins->getFilletMaterial());
    }
    return materials;
}

bool MaterialUse::usesMaterial(const RocketComponent& component, const Material& material)
{
    const std::vector<Material> materials = materialsOf(component);
    // Java: m.equals(componentMaterial) for each of them, the searched material first.
    return std::ranges::any_of(materials,
                               [&material](const Material& used) { return material == used; });
}

std::vector<const RocketComponent*> MaterialUse::componentsUsingMaterial(const Rocket&   rocket,
                                                                         const Material& material)
{
    std::vector<const RocketComponent*> components;
    for (const RocketComponent& component : rocket.subtree())
    {
        if (usesMaterial(component, material))
        {
            components.push_back(&component);
        }
    }
    return components;
}

}  // namespace QtRocket
