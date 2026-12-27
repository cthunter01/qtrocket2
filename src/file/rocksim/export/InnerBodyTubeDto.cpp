#include "QtRocket/file/rocksim/export/InnerBodyTubeDto.h"

#include <cstddef>
#include <format>
#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/BulkheadDto.h"
#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/file/rocksim/export/EngineBlockDto.h"
#include "QtRocket/file/rocksim/export/MassObjectDto.h"
#include "QtRocket/file/rocksim/export/ParachuteDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/StreamerDto.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
#include "QtRocket/file/rocksim/export/TubeCouplerDto.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{

namespace
{

/// Places what the tube couplers at and below @p component hold absolutely, as
/// TubeCouplerDto::attachTo() does when it moves it out of them: from the tip of the nose, while
/// @p component is still in the rocket (OpenRocket bug 259, handleCluster()).
void placeCouplerChildrenAbsolutely(RocketComponent& component)
{
    const bool isCoupler = dynamic_cast<const TubeCoupler*>(&component) != nullptr;
    // Placing a component leaves the list of the children as it is.
    for (std::size_t i = 0; i < component.getChildCount(); ++i)
    {
        RocketComponent& child = component.getChild(i);
        if (isCoupler)
        {
            child.setAxialMethod(AxialMethod::ABSOLUTE);
        }
        placeCouplerChildrenAbsolutely(child);
    }
}

/// Handle the inner tube as a cluster (Java: handleCluster()). This amounts to splitting it up so
/// that each motor mount in the cluster is created individually to support RockSim's view of
/// clusters: for each tube of the cluster @p it a tube of its own, whose part is attached to
/// @p p, the collection (the parent's attached parts really) to which all cluster tubes are
/// added.
void handleCluster(InnerTube& it, AttachableParts& p, RockSimExportContext& context)
{
    // OpenRocket bug 258: A cluster in a pod or a booster is exported with the pod's distance from
    // the axis counted twice. Fixed: the places of the tubes from the axis of the part that holds
    // the cluster, which the copies' radial position and direction are. Java takes
    // getComponentLocations(), the places in the rocket's frame.
    const std::vector<Coordinate> coords = it.getInstanceOffsets();

    // OpenRocket bug 259: The parts in a tube coupler of a clustered tube are exported at a wrong
    // place along the rocket. Fixed: they get their absolute places here, while the cluster is in
    // the rocket. In the copies below, which are in no tree, TubeCouplerDto finds them placed so
    // and changes nothing; Java computes the places there, from the front of the copy.
    placeCouplerChildrenAbsolutely(it);

    for (std::size_t x = 0; x < coords.size(); ++x)
    {
        // The tube is in no tree, and no part keeps it: it lives until its part is made.
        const std::unique_ptr<InnerTube> partialClone = InnerTube::makeIndividualClusterComponent(
            coords[x], std::format("{} #{}", it.getName(), x + 1), it);
        context.registerSplitComponentTree(it, *partialClone);
        p.addAttachedPart(std::make_unique<InnerBodyTubeDto>(*partialClone, p, context));
    }
}

}  // namespace

InnerBodyTubeDto::InnerBodyTubeDto(InnerTube& bt, AttachableParts& parent,
                                   RockSimExportContext& context)
  : BodyTubeDto(bt, context)
{
    setEngineOverhang(bt.getMotorOverhang() * RockSimCommonConstants::kRockSimToOpenRocketLength);
    setID(bt.getInnerRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius);
    setOD(bt.getOuterRadius() * RockSimCommonConstants::kRockSimToOpenRocketRadius);
    setMotorDia((bt.getMotorMountDiameter() / 2) *
                RockSimCommonConstants::kRockSimToOpenRocketRadius);
    setMotorMount(bt.isMotorMount());
    setInsideTube(true);
    setRadialAngle(bt.getRadialDirection());
    setRadialLoc(bt.getRadialPosition() * RockSimCommonConstants::kRockSimToOpenRocketLength);

    // RockSim represents each cluster member as a separate tube. Expand the cluster before
    // converting children so no references are recorded for the temporary aggregate DTO that is
    // discarded.
    if (bt.getClusterConfiguration().getClusterCount() > 1)
    {
        handleCluster(bt, parent, context);
        // Java: parent.removeAttachedPart(this), of a part that no caller has attached.
        return;
    }

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = bt.getChildren();
    for (RocketComponent* const rocketComponents : children)
    {
        addChild(*rocketComponents, context);
    }
    if (bt.isMotorMount())
    {
        context.registerMotorMount(bt.getId(), getSerialNumber());
    }
}

void InnerBodyTubeDto::attachTo(InnerTube& innerTube, AttachableParts& parent,
                                RockSimExportContext& context)
{
    std::unique_ptr<InnerBodyTubeDto> innerBodyTubeDto =
        std::make_unique<InnerBodyTubeDto>(innerTube, parent, context);
    // Only add the inner tube if it is NOT a cluster: cluster members add themselves to the
    // container while being split.
    if (innerTube.getInstanceCount() == 1)
    {
        parent.addAttachedPart(std::move(innerBodyTubeDto));
    }
}

void InnerBodyTubeDto::addChild(RocketComponent& child, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(child);
    // Java's instanceof tests, in their order (InnerBodyTubeDTO.java:82-107).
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
    else
    {
        // OpenRocket bug 210: Rail buttons are left out of the RockSim export without a word.
        // Fixed: Java's chain ends without an else. An inner tube admits no child of another kind,
        // so this is a safety net.
        context.warnings().add(RockSimExportContext::componentLeftOut(child.getName()));
    }
}

}  // namespace QtRocket
