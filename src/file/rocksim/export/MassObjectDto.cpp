#include "QtRocket/file/rocksim/export/MassObjectDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/rocksim/RockSimLocationMode.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"

namespace QtRocket
{

namespace
{

/// TypeCode of RockSim's shock cord (the import: MassObjectHandler.java:137).
constexpr int kShockCordTypeCode = 1;

}  // namespace

MassObjectDto::MassObjectDto(const MassObject& mo, RockSimExportContext& context)
  : BasePartDto(mo, context)
{
    setRadialAngle(mo.getRadialDirection());
    setRadialLoc(mo.getRadialPosition() * RockSimCommonConstants::kRockSimToOpenRocketLength);
    setCalcMass(0.0);
    setCalcCG(0.0);
    setKnownCG(getXb());
    setUseKnownCG(1);

    // clang-format off
    // OpenRocket bug (to be numbered): A mass object is exported without its LocationMode
    // clang-format on
    // Fixed: the mode Xb was computed for (Java leaves 0).
    setLocationMode(rockSimLocationModeToCode(mo.getAxialMethod()));

    // clang-format off
    // OpenRocket bug (to be numbered): A shock cord is exported as a plain mass object
    // clang-format on
    // Fixed: RockSim's shock cord, with the cord's length and line material (Java writes a
    // general mass object of the packed length, without a material).
    if (const auto* const cord = dynamic_cast<const ShockCord*>(&mo))
    {
        m_typeCode = kShockCordTypeCode;
        setLen(cord->getCordLength() * RockSimCommonConstants::kRockSimToOpenRocketLength);
        std::string_view cordMaterial = cord->getMaterial().getName();
        if (cordMaterial.starts_with(RockSimCommonConstants::kMaterialPrefix))
        {
            cordMaterial.remove_prefix(RockSimCommonConstants::kMaterialPrefix.size());
        }
        setMaterial(cordMaterial);
        setDensity(cord->getMaterial().getDensity() *
                   RockSimCommonConstants::kRockSimToOpenRocketLineDensity);
        setDensityType(rockSimDensityTypeToCode(Material::Type::LINE));
    }

    // clang-format off
    // OpenRocket bug (to be numbered): The components inside a mass component are left out of the RockSim export without a word
    // clang-format on
    // Fixed by the warnings: the file holds the mass component alone, as Java writes it.
    for (const RocketComponent* const inside : mo.getAllChildren())
    {
        context.warnings().add(RockSimExportContext::componentLeftOut(inside->getName()));
    }
}

std::string_view MassObjectDto::elementName() const noexcept
{
    return RockSimCommonConstants::kMassObject;
}

void MassObjectDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kTypeCode, m_typeCode);
}

}  // namespace QtRocket
