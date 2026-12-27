#include "QtRocket/file/rocksim/export/TubeFinSetDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/TubeFinSet.h"

namespace QtRocket
{

TubeFinSetDto::TubeFinSetDto(const TubeFinSet& theORTubeFinSet, RockSimExportContext& context)
  : BasePartDto(theORTubeFinSet, context),
    m_od(theORTubeFinSet.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_id(theORTubeFinSet.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    // Java: setTubeCount(), which sets the count and the largest count allowed.
    m_tubeCount(theORTubeFinSet.getFinCount()),
    m_maxTubeCount(theORTubeFinSet.getFinCount())
{
    setRadialAngle(theORTubeFinSet.getBaseRotation());
}

std::string_view TubeFinSetDto::elementName() const noexcept
{
    return RockSimCommonConstants::kTubeFinSet;
}

void TubeFinSetDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kOd, m_od);
    writer.element(RockSimCommonConstants::kId, m_id);
    writer.element(RockSimCommonConstants::kTubeCount, m_tubeCount);
    writer.element(RockSimCommonConstants::kMaxTubesAllowed, m_maxTubeCount);
}

}  // namespace QtRocket
