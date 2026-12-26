#include "QtRocket/file/rocksim/export/ParachuteDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Parachute.h"

namespace QtRocket
{

ParachuteDto::ParachuteDto(const Parachute& theORParachute, RockSimExportContext& context)
  : BasePartDto(theORParachute, context),
    m_dia(theORParachute.getDiameter() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_shroudLineCount(theORParachute.getLineCount()),
    m_shroudLineLen(theORParachute.getLineLength() *
                    RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_shroudLineMassPerMM(theORParachute.getLineMaterial().getDensity() *
                          RockSimCommonConstants::kRockSimToOpenRocketLineDensity),
    m_dragCoefficient(theORParachute.getCD())
{
    context.registerRecoveryDevice(theORParachute.getId(), getSerialNumber());

    std::string_view material = theORParachute.getLineMaterial().getName();
    if (material.starts_with(RockSimCommonConstants::kMaterialPrefix))
    {
        material.remove_prefix(RockSimCommonConstants::kMaterialPrefix.size());
    }
    m_shroudLineMaterial = material;
}

std::string_view ParachuteDto::elementName() const noexcept
{
    return RockSimCommonConstants::kParachute;
}

void ParachuteDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kDiameter, m_dia);
    writer.element(RockSimCommonConstants::kShroudLineCount, m_shroudLineCount);
    writer.element(RockSimCommonConstants::kThickness, m_thickness);
    writer.element(RockSimCommonConstants::kShroudLineLen, m_shroudLineLen);
    writer.element(RockSimCommonConstants::kChuteCount, m_chuteCount);
    writer.element(RockSimCommonConstants::kShroudLineMassPerMm, m_shroudLineMassPerMM);
    writer.element(RockSimCommonConstants::kShroudLineMaterial,
                   std::string_view{m_shroudLineMaterial});
    writer.element(RockSimCommonConstants::kDragCoefficient, m_dragCoefficient);
}

}  // namespace QtRocket
