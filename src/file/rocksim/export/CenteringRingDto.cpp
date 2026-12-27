#include "QtRocket/file/rocksim/export/CenteringRingDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/RadiusRingComponent.h"
#include "QtRocket/rocket/ThicknessRingComponent.h"

namespace QtRocket
{

CenteringRingDto::CenteringRingDto(const RadiusRingComponent& theORRadiusRing,
                                   RockSimExportContext&      context)
  : BasePartDto(theORRadiusRing, context),
    m_od(theORRadiusRing.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_id(theORRadiusRing.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius)
{
}

CenteringRingDto::CenteringRingDto(const ThicknessRingComponent& theORThicknessRing,
                                   RockSimExportContext&         context)
  : BasePartDto(theORThicknessRing, context),
    m_od(theORThicknessRing.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_id(theORThicknessRing.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius)
{
}

void CenteringRingDto::setUsageCode(UsageCode theUsageCode) noexcept
{
    m_usageCode = static_cast<int>(theUsageCode);
}

std::string_view CenteringRingDto::elementName() const noexcept
{
    return RockSimCommonConstants::kRing;
}

void CenteringRingDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kOd, m_od);
    writer.element(RockSimCommonConstants::kId, m_id);
    writer.element(RockSimCommonConstants::kUsageCode, m_usageCode);
    writer.element(RockSimCommonConstants::kAutoSize, m_autoSize);
}

}  // namespace QtRocket
