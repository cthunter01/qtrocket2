#include "QtRocket/file/rocksim/export/AbstractTransitionDto.h"

#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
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

namespace
{

/// Whether @p component is a T (Java: instanceof).
template <class T>
[[nodiscard]] bool isInstanceOf(const RocketComponent& component)
{
    return dynamic_cast<const T*>(&component) != nullptr;
}

}  // namespace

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
    // Java's instanceof tests, in their order (AbstractTransitionDTO.java:93-121). The kinds
    // that are not ported yet report their Java class.
    if (isInstanceOf<InnerTube>(child))
    {
        context.reportUnported("InnerTube");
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
    else if (isInstanceOf<EngineBlock>(child))
    {
        context.reportUnported("EngineBlock");
    }
    else if (isInstanceOf<TubeCoupler>(child))
    {
        context.reportUnported("TubeCoupler");
    }
    else if (isInstanceOf<CenteringRing>(child))
    {
        context.reportUnported("CenteringRing");
    }
    else if (isInstanceOf<Bulkhead>(child))
    {
        context.reportUnported("Bulkhead");
    }
    else if (isInstanceOf<Parachute>(child))
    {
        context.reportUnported("Parachute");
    }
    else if (isInstanceOf<Streamer>(child))
    {
        context.reportUnported("Streamer");
    }
    else if (isInstanceOf<MassObject>(child))
    {
        context.reportUnported("MassObject");
    }
    else if (isInstanceOf<FreeformFinSet>(child))
    {
        context.reportUnported("FreeformFinSet");
    }
    else if (isInstanceOf<FinSet>(child))
    {
        context.reportUnported("FinSet");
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
