#include "QtRocket/file/rocksim/export/NoseConeDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/NoseCone.h"

namespace QtRocket
{

NoseConeDto::NoseConeDto(RockSimExportContext& context) : AbstractTransitionDto(context) { }

NoseConeDto::NoseConeDto(NoseCone& nc, RockSimExportContext& context)
  : AbstractTransitionDto(nc, context),
    m_baseDia(nc.getAftRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_shoulderLen(nc.getAftShoulderLength() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_shoulderOD(nc.getAftShoulderRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius)
{
}

std::string_view NoseConeDto::elementName() const noexcept
{
    return RockSimCommonConstants::kNoseCone;
}

void NoseConeDto::writeFields(RockSimXmlWriter& writer) const
{
    AbstractTransitionDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kBaseDia, m_baseDia);
    writer.element(RockSimCommonConstants::kShoulderLen, m_shoulderLen);
    writer.element(RockSimCommonConstants::kShoulderOd, m_shoulderOD);
}

}  // namespace QtRocket
