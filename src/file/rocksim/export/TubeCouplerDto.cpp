#include "QtRocket/file/rocksim/export/TubeCouplerDto.h"

#include <memory>
#include <vector>

#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BulkheadDto.h"
#include "QtRocket/file/rocksim/export/CenteringRingDto.h"
#include "QtRocket/file/rocksim/export/EngineBlockDto.h"
#include "QtRocket/file/rocksim/export/InnerBodyTubeDto.h"
#include "QtRocket/file/rocksim/export/MassObjectDto.h"
#include "QtRocket/file/rocksim/export/ParachuteDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/StreamerDto.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/position/AxialMethod.h"

namespace QtRocket
{

namespace
{

/// Attaches the part of @p component, a child of a tube coupler, to @p parent, the parts of the
/// coupler's parent: by Java's instanceof tests, in their order (TubeCouplerDTO.java:69-89).
void attachCouplerChild(RocketComponent& component, AttachableParts& parent,
                        RockSimExportContext& context)
{
    if (auto* const innerTube = dynamic_cast<InnerTube*>(&component))
    {
        InnerBodyTubeDto::attachTo(*innerTube, parent, context);
    }
    else if (const auto* const engineBlock = dynamic_cast<const EngineBlock*>(&component))
    {
        parent.addAttachedPart(std::make_unique<EngineBlockDto>(*engineBlock, context));
    }
    else if (auto* const tubeCoupler = dynamic_cast<TubeCoupler*>(&component))
    {
        TubeCouplerDto::attachTo(*tubeCoupler, parent, context);
    }
    else if (const auto* const centeringRing = dynamic_cast<const CenteringRing*>(&component))
    {
        parent.addAttachedPart(std::make_unique<CenteringRingDto>(*centeringRing, context));
    }
    else if (const auto* const bulkhead = dynamic_cast<const Bulkhead*>(&component))
    {
        parent.addAttachedPart(std::make_unique<BulkheadDto>(*bulkhead, context));
    }
    else if (const auto* const parachute = dynamic_cast<const Parachute*>(&component))
    {
        parent.addAttachedPart(std::make_unique<ParachuteDto>(*parachute, context));
    }
    else if (const auto* const streamer = dynamic_cast<const Streamer*>(&component))
    {
        parent.addAttachedPart(std::make_unique<StreamerDto>(*streamer, context));
    }
    else if (const auto* const massObject = dynamic_cast<const MassObject*>(&component))
    {
        parent.addAttachedPart(std::make_unique<MassObjectDto>(*massObject, context));
    }
    else
    {
        // clang-format off
        // OpenRocket bug (to be numbered): Rail buttons are left out of the RockSim export without a word
        // clang-format on
        // Fixed: Java's chain ends without an else. A tube coupler admits no child of another
        // kind, so this is a safety net.
        context.warnings().add(RockSimExportContext::componentLeftOut(component.getName()));
    }
}

}  // namespace

TubeCouplerDto::TubeCouplerDto(const TubeCoupler& tc, RockSimExportContext& context)
  : CenteringRingDto(tc, context)
{
    setUsageCode(UsageCode::TUBE_COUPLER);
}

void TubeCouplerDto::attachTo(TubeCoupler& tc, AttachableParts& parent,
                              RockSimExportContext& context)
{
    // Add this component first, then the children.
    parent.addAttachedPart(std::make_unique<TubeCouplerDto>(tc, context));

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = tc.getChildren();
    for (RocketComponent* const component : children)
    {
        context.warnOfSubcomponentOverride(*component);
        // Kept as OpenRocket has it: in a coupler of a clustered inner tube, whose tubes are
        // copies in no tree, this place is measured from the front of the tube, not from the tip
        // of the nose (see the class comment).
        component->setAxialMethod(AxialMethod::ABSOLUTE);
        attachCouplerChild(*component, parent, context);
    }
}

}  // namespace QtRocket
