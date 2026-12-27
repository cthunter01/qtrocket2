#pragma once

#include "QtRocket/file/rocksim/export/CenteringRingDto.h"

namespace QtRocket
{

class AttachableParts;
class RockSimExportContext;
class TubeCoupler;

/// Conversion DTO for a TubeCoupler (OpenRocket's file/rocksim/export/TubeCouplerDTO).
/// TubeCouplers are represented as Rings in RockSim: CenteringRingDto's element <Ring> with the
/// usage code of a tube coupler, 4.
///
/// A RockSim ring holds no parts, so the children of a tube coupler are moved out of it
/// (attachTo(); TubeCouplerDTO.java:60-91): the coupler's ring is attached to the coupler's
/// parent first, and then each child of the coupler is placed absolutely
/// (setAxialMethod(AxialMethod::ABSOLUTE): its position from the front of the tree it is in, the
/// tip of the nose, which does not depend on the parent it has in the file) and its part is
/// attached to the coupler's parent too, a coupler inside the coupler the same way. The children
/// are taken in their order, each by the first of Java's instanceof tests it meets
/// (TubeCouplerDTO.java:67-89): InnerTube, EngineBlock, TubeCoupler, CenteringRing, Bulkhead,
/// Parachute, Streamer, MassObject; these are all the kinds a tube coupler admits
/// (TubeCoupler::isCompatible()), and a child of another kind would be left out with the warning
/// RockSimExportContext::componentLeftOut().
///
/// Kept as OpenRocket has it: inside a clustered inner tube the place of a coupler's children is
/// wrong. Each tube of a cluster is exported from a copy that is in no tree (InnerBodyTubeDto), so
/// the absolute place of a coupler's child there is measured from the front of that copy of the
/// inner tube, and it is written all the same with the location mode of a place from the tip of
/// the nose: the child comes back too far forward by the tube's distance from the tip. No warning
/// is given: every number is one Java writes too, and no part is lost.
///
/// Differences from Java:
/// - attachTo() stands for Java's constructor TubeCouplerDTO(TubeCoupler, AttachableParts,
///   RockSimExportContext), which adds the object under construction to the parent, and for its
///   caller's addAttachedPart() of the same object, which the parent's contains() guard ignores:
///   a part is handed over once here (AttachableParts). The parent's list and the serial numbers
///   are Java's: the coupler, then its children's parts in their order.
/// - The components are changed: attachTo() takes the coupler without const, as the export works
///   on its own copy of the rocket (RockSimSaver).
class TubeCouplerDto final : public CenteringRingDto
{
public:
    /// Constructor: the ring of the tube coupler @p tc alone.
    TubeCouplerDto(const TubeCoupler& tc, RockSimExportContext& context);

    /// Attaches the ring of the tube coupler @p tc to @p parent, the parts of the coupler's
    /// parent, and after it the parts of the coupler's children, each placed absolutely first.
    static void attachTo(TubeCoupler& tc, AttachableParts& parent, RockSimExportContext& context);
};

}  // namespace QtRocket
