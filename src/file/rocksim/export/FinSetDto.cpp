#include "QtRocket/file/rocksim/export/FinSetDto.h"

#include <string_view>

#include "QtRocket/file/TipShapeCode.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"

namespace QtRocket
{

namespace
{

// RockSim's shape codes of a fin set (FinSetDTO.java:75, :82 and :86).
constexpr int kTrapezoidalShapeCode = 0;
constexpr int kEllipticalShapeCode  = 1;
constexpr int kFreeformShapeCode    = 2;

}  // namespace

FinSetDto::FinSetDto(const FinSet& theORFinSet, RockSimExportContext& context)
  : BasePartDto(theORFinSet, context),
    m_finCount(theORFinSet.getFinCount()),
    m_thickness(theORFinSet.getThickness() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_tipShapeCode(TipShapeCode::convertTipShapeCode(theORFinSet.getCrossSection())),
    m_tabLength(theORFinSet.getTabLength() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_tabDepth(theORFinSet.getTabHeight() * RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_tabOffset(theORFinSet.getTabOffset(AxialMethod::TOP) *
                RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_cantAngle(theORFinSet.getCantAngle())
{
    setRadialAngle(theORFinSet.getBaseRotation());
    if (const auto* const tfs = dynamic_cast<const TrapezoidFinSet*>(&theORFinSet))
    {
        m_shapeCode = kTrapezoidalShapeCode;
        m_rootChord = theORFinSet.getLength() * RockSimCommonConstants::kRockSimToOpenRocketLength;
        m_semiSpan  = tfs->getHeight() * RockSimCommonConstants::kRockSimToOpenRocketLength;
        m_tipChord  = tfs->getTipChord() * RockSimCommonConstants::kRockSimToOpenRocketLength;
        m_sweepDistance = tfs->getSweep() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    }
    else if (const auto* const efs = dynamic_cast<const EllipticalFinSet*>(&theORFinSet))
    {
        m_shapeCode = kEllipticalShapeCode;
        m_rootChord = theORFinSet.getLength() * RockSimCommonConstants::kRockSimToOpenRocketLength;
        m_semiSpan  = efs->getHeight() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    }
    else if (dynamic_cast<const FreeformFinSet*>(&theORFinSet) != nullptr)
    {
        m_shapeCode = kFreeformShapeCode;
    }
}

std::string_view FinSetDto::elementName() const noexcept
{
    return RockSimCommonConstants::kFinSet;
}

void FinSetDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kFinCount, m_finCount);
    writer.element(RockSimCommonConstants::kRootChord, m_rootChord);
    writer.element(RockSimCommonConstants::kTipChord, m_tipChord);
    writer.element(RockSimCommonConstants::kSemiSpan, m_semiSpan);
    writer.element(RockSimCommonConstants::kSweepDistance, m_sweepDistance);
    writer.element(RockSimCommonConstants::kThickness, m_thickness);
    writer.element(RockSimCommonConstants::kShapeCode, m_shapeCode);
    writer.element(RockSimCommonConstants::kTipShapeCode, m_tipShapeCode);
    writer.element(RockSimCommonConstants::kTabLength, m_tabLength);
    writer.element(RockSimCommonConstants::kTabDepth, m_tabDepth);
    writer.element(RockSimCommonConstants::kTabOffset, m_tabOffset);
    writer.element(RockSimCommonConstants::kSweepMode, m_sweepMode);
    writer.element(RockSimCommonConstants::kCantAngle, m_cantAngle);
}

}  // namespace QtRocket
