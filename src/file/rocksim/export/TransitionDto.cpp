#include "QtRocket/file/rocksim/export/TransitionDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/Transition.h"

namespace QtRocket
{

TransitionDto::TransitionDto(Transition& theORTransition, RockSimExportContext& context)
  : AbstractTransitionDto(theORTransition, context),
    m_frontShoulderLen(theORTransition.getForeShoulderLength() *
                       RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_rearShoulderLen(theORTransition.getAftShoulderLength() *
                      RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_frontShoulderDia(theORTransition.getForeShoulderRadius() *
                       RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_rearShoulderDia(theORTransition.getAftShoulderRadius() *
                      RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_frontDia(theORTransition.getForeRadius() *
               RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_rearDia(theORTransition.getAftRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius)
{
}

std::string_view TransitionDto::elementName() const noexcept
{
    return RockSimCommonConstants::kTransition;
}

void TransitionDto::writeFields(RockSimXmlWriter& writer) const
{
    AbstractTransitionDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kFrontShoulderLen, m_frontShoulderLen);
    writer.element(RockSimCommonConstants::kRearShoulderLen, m_rearShoulderLen);
    writer.element(RockSimCommonConstants::kFrontShoulderDia, m_frontShoulderDia);
    writer.element(RockSimCommonConstants::kRearShoulderDia, m_rearShoulderDia);
    writer.element(RockSimCommonConstants::kFrontDia, m_frontDia);
    writer.element(RockSimCommonConstants::kRearDia, m_rearDia);
}

}  // namespace QtRocket
