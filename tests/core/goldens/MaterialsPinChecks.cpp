#include "goldens/MaterialsPinChecks.h"

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ExternalComponent.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/StructuralComponent.h"
#include "QtRocket/util/BugError.h"
#include "goldens/MaterialsPins.h"

namespace QtRocket::Test
{

std::string materialStateLine(const Material& material, bool withDocument)
{
    std::string line =
        material.toStorableString() + (material.isUserDefined() ? " user-defined" : " built-in");
    if (withDocument)
    {
        line += material.isDocumentMaterial() ? " document" : " application";
    }
    return line;
}

std::string materialPinLine(const MaterialPin& pin)
{
    Material material = pin.material();
    material.setDocumentMaterial(pin.documentMaterial.value_or(false));
    return materialStateLine(material, pin.documentMaterial.has_value());
}

std::vector<std::string> materialPinLines(const std::vector<MaterialPin>& pins)
{
    std::vector<std::string> lines;
    lines.reserve(pins.size());
    for (const MaterialPin& pin : pins)
    {
        lines.push_back(materialPinLine(pin));
    }
    return lines;
}

MaterialGroup materialGroupNamed(std::string_view name)
{
    for (const MaterialGroup group : kAllMaterialGroups)
    {
        if (displayName(group) == name)
        {
            return group;
        }
    }
    ADD_FAILURE() << "no material group " << name;
    return MaterialGroup::CUSTOM;
}

Material slotMaterial(const RocketComponent& component, std::string_view slot)
{
    if (slot == "LineMaterial")
    {
        if (const auto* const parachute = dynamic_cast<const Parachute*>(&component))
        {
            return parachute->getLineMaterial();
        }
    }
    else if (slot == "FilletMaterial")
    {
        if (const auto* const fins = dynamic_cast<const FinSet*>(&component))
        {
            return fins->getFilletMaterial();
        }
    }
    else if (slot == "Material")
    {
        if (const auto* const external = dynamic_cast<const ExternalComponent*>(&component))
        {
            return external->getMaterial();
        }
        if (const auto* const structural = dynamic_cast<const StructuralComponent*>(&component))
        {
            return structural->getMaterial();
        }
        if (const auto* const device = dynamic_cast<const RecoveryDevice*>(&component))
        {
            return device->getMaterial();
        }
        if (const auto* const cord = dynamic_cast<const ShockCord*>(&component))
        {
            return cord->getMaterial();
        }
    }
    bug("The component has no material slot " + std::string(slot));
}

std::vector<std::string> applicationMaterialLines(const MaterialStorage& application)
{
    std::vector<std::string> lines;
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        for (const Material& material : application.database(type))
        {
            if (material.isUserDefined() || material.isDocumentMaterial())
            {
                lines.push_back(materialStateLine(material, true));
            }
        }
    }
    return lines;
}

std::vector<std::string> documentMaterialLines(const OpenRocketDocument& document)
{
    std::vector<std::string> lines;
    for (const Material& material : document.getDocumentMaterials().allMaterials())
    {
        lines.push_back(materialStateLine(material, true));
    }
    return lines;
}

std::vector<std::string> componentMaterialLines(std::span<const RocketComponent* const>  components,
                                                const std::vector<MaterialComponentPin>& pins)
{
    std::vector<std::string> lines;
    for (std::size_t index = 0; index < components.size() && index < pins.size(); ++index)
    {
        const RocketComponent& component = *components[index];
        for (const auto& [slot, material] : pins.at(index).materials)
        {
            lines.push_back(component.getName() + " " + slot + ": " +
                            materialStateLine(slotMaterial(component, slot),
                                              material.documentMaterial.has_value()));
        }
    }
    return lines;
}

std::vector<std::string> pinnedComponentMaterialLines(const std::vector<MaterialComponentPin>& pins)
{
    std::vector<std::string> lines;
    for (const MaterialComponentPin& pin : pins)
    {
        for (const auto& [slot, material] : pin.materials)
        {
            lines.push_back(pin.name + " " + slot + ": " + materialPinLine(material));
        }
    }
    return lines;
}

MaterialsScenarioDesign::MaterialsScenarioDesign(bool withParachute)
  : document(OpenRocketDocumentFactory::createNewRocket())
{
    RocketComponent& stage = document->getRocket().getChild(0);
    nose                   = &stage.addChild(std::make_unique<NoseCone>());
    nose->setName("Nose");
    tube = &stage.addChild(std::make_unique<BodyTube>());
    tube->setName("Tube");
    if (withParachute)
    {
        chute = &tube->addChild(std::make_unique<Parachute>());
    }
    document->setSaved(true);
}

std::vector<const RocketComponent*> MaterialsScenarioDesign::components() const
{
    std::vector<const RocketComponent*> components{nose, tube};
    if (chute != nullptr)
    {
        components.push_back(chute);
    }
    return components;
}

}  // namespace QtRocket::Test
