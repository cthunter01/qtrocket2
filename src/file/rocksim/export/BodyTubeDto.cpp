#include "QtRocket/file/rocksim/export/BodyTubeDto.h"

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BulkheadDto.h"
#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/file/rocksim/export/CustomFinSetDto.h"
#include "QtRocket/file/rocksim/export/EngineBlockDto.h"
#include "QtRocket/file/rocksim/export/FinSetDto.h"
#include "QtRocket/file/rocksim/export/InnerBodyTubeDto.h"
#include "QtRocket/file/rocksim/export/LaunchLugDto.h"
#include "QtRocket/file/rocksim/export/MassObjectDto.h"
#include "QtRocket/file/rocksim/export/ParachuteDto.h"
#include "QtRocket/file/rocksim/export/ParallelStageDto.h"
#include "QtRocket/file/rocksim/export/PodSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/StreamerDto.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
#include "QtRocket/file/rocksim/export/TubeCouplerDto.h"
#include "QtRocket/file/rocksim/export/TubeFinSetDto.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"

namespace QtRocket
{

BodyTubeDto::BodyTubeDto(const InnerTube& theORInnerTube, RockSimExportContext& context)
  : BasePartDto(theORInnerTube, context)
{
}

BodyTubeDto::BodyTubeDto(BodyTube& theORBodyTube, RockSimExportContext& context)
  : BasePartDto(theORBodyTube, context),
    m_od(theORBodyTube.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_id(theORBodyTube.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_isMotorMount(theORBodyTube.isMotorMount() ? 1 : 0),
    m_motorDia((theORBodyTube.getMotorMountDiameter() / 2) *
               RockSimCommonConstants::kRockSimToOpenRocketRadius),
    m_engineOverhang(theORBodyTube.getMotorOverhang() *
                     RockSimCommonConstants::kRockSimToOpenRocketLength)
{
    if (theORBodyTube.isMotorMount())
    {
        context.registerMotorMount(theORBodyTube.getId(), getSerialNumber());
    }

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = theORBodyTube.getChildren();
    for (RocketComponent* const rocketComponent : children)
    {
        addChild(*rocketComponent, context);
    }
}

void BodyTubeDto::addChild(RocketComponent& child, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(child);
    // Java's instanceof tests, in their order (BodyTubeDTO.java:121-163).
    if (auto* const innerTube = dynamic_cast<InnerTube*>(&child))
    {
        InnerBodyTubeDto::attachTo(*innerTube, *this, context);
    }
    else if (auto* const bodyTube = dynamic_cast<BodyTube*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<BodyTubeDto>(*bodyTube, context));
    }
    else if (auto* const transition = dynamic_cast<Transition*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<TransitionDto>(*transition, context));
    }
    else if (const auto* const engineBlock = dynamic_cast<const EngineBlock*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<EngineBlockDto>(*engineBlock, context));
    }
    else if (auto* const tubeCoupler = dynamic_cast<TubeCoupler*>(&child))
    {
        TubeCouplerDto::attachTo(*tubeCoupler, *this, context);
    }
    else if (const auto* const centeringRing = dynamic_cast<const CenteringRing*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<CenteringRingDto>(*centeringRing, context));
    }
    else if (const auto* const bulkhead = dynamic_cast<const Bulkhead*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<BulkheadDto>(*bulkhead, context));
    }
    else if (const auto* const launchLug = dynamic_cast<const LaunchLug*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<LaunchLugDto>(*launchLug, context));
    }
    else if (const auto* const streamer = dynamic_cast<const Streamer*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<StreamerDto>(*streamer, context));
    }
    else if (const auto* const parachute = dynamic_cast<const Parachute*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<ParachuteDto>(*parachute, context));
    }
    else if (const auto* const massObject = dynamic_cast<const MassObject*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<MassObjectDto>(*massObject, context));
    }
    else if (const auto* const freeform = dynamic_cast<const FreeformFinSet*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<CustomFinSetDto>(*freeform, context));
    }
    else if (const auto* const finSet = dynamic_cast<const FinSet*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<FinSetDto>(*finSet, context));
    }
    else if (const auto* const tubeFinSet = dynamic_cast<const TubeFinSet*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<TubeFinSetDto>(*tubeFinSet, context));
    }
    else if (auto* const podSet = dynamic_cast<PodSet*>(&child))
    {
        for (std::unique_ptr<PodSetDto>& podSetDto :
             PodSetDto::generatePodSetDtos(*podSet, context))
        {
            BodyTubeDto::addAttachedPart(std::move(podSetDto));
        }
    }
    else if (auto* const parallelStage = dynamic_cast<ParallelStage*>(&child))
    {
        for (std::unique_ptr<ParallelStageDto>& parallelStageDto :
             ParallelStageDto::generateParallelStageDtos(*parallelStage, context))
        {
            BodyTubeDto::addAttachedPart(std::move(parallelStageDto));
        }
    }
    else
    {
        // clang-format off
        // OpenRocket bug (to be numbered): Rail buttons are left out of the RockSim export without a word
        // clang-format on
        // Fixed: Java's chain ends without an else, and a child of a kind it does not test for,
        // which in a design is a rail button, is left out without a word.
        context.warnings().add(RockSimExportContext::componentLeftOut(child.getName()));
    }
}

void BodyTubeDto::addAttachedPart(std::unique_ptr<BasePartDto> part)
{
    m_attachedParts.push_back(std::move(part));
}

std::string_view BodyTubeDto::elementName() const noexcept
{
    return RockSimCommonConstants::kBodyTube;
}

void BodyTubeDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kOd, m_od);
    writer.element(RockSimCommonConstants::kId, m_id);
    writer.element(RockSimCommonConstants::kIsMotorMount, m_isMotorMount);
    writer.element(RockSimCommonConstants::kMotorDia, m_motorDia);
    writer.element(RockSimCommonConstants::kEngineOverhang, m_engineOverhang);
    writer.element(RockSimCommonConstants::kIsInsideTube, m_isInsideTube);
    writer.startElement(RockSimCommonConstants::kAttachedParts);
    for (const std::unique_ptr<BasePartDto>& part : m_attachedParts)
    {
        part->write(writer);
    }
    writer.endElement();
}

}  // namespace QtRocket
