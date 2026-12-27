#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"

#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/BulkheadDto.h"
#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/file/rocksim/export/CustomFinSetDto.h"
#include "QtRocket/file/rocksim/export/EngineBlockDto.h"
#include "QtRocket/file/rocksim/export/FinSetDto.h"
#include "QtRocket/file/rocksim/export/InnerBodyTubeDto.h"
#include "QtRocket/file/rocksim/export/MassObjectDto.h"
#include "QtRocket/file/rocksim/export/ParachuteDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/StreamerDto.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
#include "QtRocket/file/rocksim/export/TubeCouplerDto.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TubeCoupler.h"

namespace QtRocket
{

AbstractTransitionDto::AbstractTransitionDto(RockSimExportContext& context) : BasePartDto(context)
{
}

AbstractTransitionDto::AbstractTransitionDto(Transition& nc, RockSimExportContext& context)
  : BasePartDto(nc, context),
    m_shapeCode(rockSimNoseConeCodeToCode(nc.getShapeType())),
    m_constructionType(nc.isFilled() ? 0 : 1),
    m_wallThickness(nc.getThickness() * RockSimCommonConstants::kRockSimToOpenRocketLength)
{
    if (nc.getShapeType() == TransitionShape::POWER ||
        nc.getShapeType() == TransitionShape::HAACK ||
        nc.getShapeType() == TransitionShape::PARABOLIC)
    {
        m_shapeParameter = nc.getShapeParameter();
    }

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = nc.getChildren();
    for (RocketComponent* const rocketComponents : children)
    {
        addChild(*rocketComponents, context);
    }
}

void AbstractTransitionDto::addChild(RocketComponent& child, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(child);
    // Java's instanceof tests, in their order (AbstractTransitionDTO.java:93-121).
    if (auto* const innerTube = dynamic_cast<InnerTube*>(&child))
    {
        InnerBodyTubeDto::attachTo(*innerTube, *this, context);
    }
    else if (auto* const bodyTube = dynamic_cast<BodyTube*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(std::make_unique<BodyTubeDto>(*bodyTube, context));
    }
    else if (auto* const transition = dynamic_cast<Transition*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(
            std::make_unique<TransitionDto>(*transition, context));
    }
    else if (const auto* const engineBlock = dynamic_cast<const EngineBlock*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(
            std::make_unique<EngineBlockDto>(*engineBlock, context));
    }
    else if (auto* const tubeCoupler = dynamic_cast<TubeCoupler*>(&child))
    {
        TubeCouplerDto::attachTo(*tubeCoupler, *this, context);
    }
    else if (const auto* const centeringRing = dynamic_cast<const CenteringRing*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(
            std::make_unique<CenteringRingDto>(*centeringRing, context));
    }
    else if (const auto* const bulkhead = dynamic_cast<const Bulkhead*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(std::make_unique<BulkheadDto>(*bulkhead, context));
    }
    else if (const auto* const parachute = dynamic_cast<const Parachute*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(std::make_unique<ParachuteDto>(*parachute, context));
    }
    else if (const auto* const streamer = dynamic_cast<const Streamer*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(std::make_unique<StreamerDto>(*streamer, context));
    }
    else if (const auto* const massObject = dynamic_cast<const MassObject*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(
            std::make_unique<MassObjectDto>(*massObject, context));
    }
    else if (const auto* const freeform = dynamic_cast<const FreeformFinSet*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(
            std::make_unique<CustomFinSetDto>(*freeform, context));
    }
    else if (const auto* const finSet = dynamic_cast<const FinSet*>(&child))
    {
        AbstractTransitionDto::addAttachedPart(std::make_unique<FinSetDto>(*finSet, context));
    }
    else
    {
        // clang-format off
        // OpenRocket bug (to be numbered): Rail buttons are left out of the RockSim export without a word
        // clang-format on
        // Fixed: Java's chain ends without an else. A transition admits no child of another
        // kind, so this is a safety net.
        context.warnings().add(RockSimExportContext::componentLeftOut(child.getName()));
    }
}

void AbstractTransitionDto::addAttachedPart(std::unique_ptr<BasePartDto> part)
{
    m_attachedParts.push_back(std::move(part));
}

void AbstractTransitionDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kShapeCode, m_shapeCode);
    writer.element(RockSimCommonConstants::kConstructionType, m_constructionType);
    writer.element(RockSimCommonConstants::kWallThickness, m_wallThickness);
    writer.element(RockSimCommonConstants::kShapeParameter, m_shapeParameter);
    writer.startElement(RockSimCommonConstants::kAttachedParts);
    for (const std::unique_ptr<BasePartDto>& part : m_attachedParts)
    {
        part->write(writer);
    }
    writer.endElement();
}

}  // namespace QtRocket
