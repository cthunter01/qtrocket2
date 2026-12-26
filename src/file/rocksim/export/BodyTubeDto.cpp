#include "QtRocket/file/rocksim/export/BodyTubeDto.h"

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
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

namespace
{

/// Whether @p component is a T (Java: instanceof).
template <class T>
[[nodiscard]] bool isInstanceOf(const RocketComponent& component)
{
    return dynamic_cast<const T*>(&component) != nullptr;
}

}  // namespace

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
    // Java's instanceof tests, in their order (BodyTubeDTO.java:121-163). The kinds that are not
    // ported yet report their Java class.
    if (isInstanceOf<InnerTube>(child))
    {
        context.reportUnported("InnerTube");
    }
    else if (auto* const bodyTube = dynamic_cast<BodyTube*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<BodyTubeDto>(*bodyTube, context));
    }
    else if (auto* const transition = dynamic_cast<Transition*>(&child))
    {
        BodyTubeDto::addAttachedPart(std::make_unique<TransitionDto>(*transition, context));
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
    else if (isInstanceOf<LaunchLug>(child))
    {
        context.reportUnported("LaunchLug");
    }
    else if (isInstanceOf<Streamer>(child))
    {
        context.reportUnported("Streamer");
    }
    else if (isInstanceOf<Parachute>(child))
    {
        context.reportUnported("Parachute");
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
    else if (isInstanceOf<TubeFinSet>(child))
    {
        context.reportUnported("TubeFinSet");
    }
    else if (isInstanceOf<PodSet>(child))
    {
        context.reportUnported("PodSet");
    }
    else if (isInstanceOf<ParallelStage>(child))
    {
        context.reportUnported("ParallelStage");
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
