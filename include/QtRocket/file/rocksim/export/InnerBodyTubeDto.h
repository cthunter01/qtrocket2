#pragma once

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"

namespace QtRocket
{

class AttachableParts;
class InnerTube;
class RockSimExportContext;
class RocketComponent;

/// This class models the XML element for a RockSim inside tube (OpenRocket's
/// file/rocksim/export/InnerBodyTubeDTO): BodyTubeDto's element <BodyTube> with IsInsideTube 1,
/// the tube's diameters, motor mount flag, motor diameter and overhang as a body tube's, and its
/// radial place: RadialAngle getRadialDirection(), in radians, and RadialLoc
/// getRadialPosition(), in mm.
///
/// A single tube (InnerBodyTubeDTO.java:80-111) converts its children, in their order, each by
/// the first of Java's instanceof tests it meets: InnerTube, BodyTube, Transition, EngineBlock,
/// TubeCoupler, CenteringRing, Bulkhead, Streamer, Parachute, MassObject. An inner tube admits
/// internal components only (InnerTube::isCompatible()), so the branches of BodyTube and
/// Transition are Java's, kept, and a child of a kind without a branch would be left out with
/// the warning RockSimExportContext::componentLeftOut(). After its children the tube registers
/// itself as a motor mount, when it is one (RockSimExportContext::registerMotorMount()).
///
/// A cluster (a cluster configuration of more than one tube; :74-78 and handleCluster(),
/// :123-140): RockSim represents each cluster member as a separate tube. The part made for the
/// cluster itself takes its serial number and is dropped: it is not attached, not registered as a
/// motor mount, and its children are not converted. For each of the cluster's
/// getComponentLocations(), in their order, one tube is made as a component of its own
/// (InnerTube::makeIndividualClusterComponent(), named "<name> #<n>", n from 1), said to stand
/// for the cluster (RockSimExportContext::registerSplitComponentTree(): its serial number, and
/// those of the recovery devices inside it, are filed under the cluster's components), and its
/// part is attached to the parts of the cluster's parent. Each of these tubes is a copy with the
/// cluster's children, so the children are exported once per tube. The copy is in no tree: its Xb
/// is BasePartDto's for a part without a parent, and it lives no longer than the making of its
/// part, which holds no component.
///
/// Kept as OpenRocket has it, two places of a cluster that the file gets wrong (both without a
/// warning: every number is one Java writes too):
/// - A cluster off the rocket's axis, in a tube of a pod or a booster or in an inner tube off the
///   axis of its body tube. getComponentLocations() are places in the rocket's frame, and
///   makeIndividualClusterComponent() makes the copy's radial position and direction of them,
///   while RadialLoc and RadialAngle are read, by RockSim as by the import, from the axis of the
///   part that holds the tube. The distance of that part from the rocket's axis is counted twice:
///   two tubes 6 mm to either side of the axis of a booster at 60 mm are written at 54 and 66 mm
///   from the booster's axis. (On the rocket's axis the two frames are one. A getInstanceOffsets()
///   in the place of getComponentLocations() would give the places from the part's axis.)
/// - The parts inside a tube coupler of a cluster, which have an absolute place: TubeCouplerDto.
///
/// Whoever converts the children of a component attaches an inner tube with attachTo(), which
/// makes the part and attaches it only when the tube is no cluster (Java: "Only add the inner
/// tube if it is NOT a cluster", getInstanceCount() == 1, in each of the four chains).
///
/// Differences from Java:
/// - Java's constructor of a cluster ends with parent.removeAttachedPart(this), which removes
///   nothing, as no caller has attached the cluster's part yet; here the part of a cluster is
///   never handed over, and AttachableParts has no removeAttachedPart().
/// - The components are changed (a tube coupler in the tube places its children absolutely):
///   the constructor takes the tube without const, as the export works on its own copy of the
///   rocket (RockSimSaver).
class InnerBodyTubeDto final : public BodyTubeDto
{
public:
    /// Full copy constructor: the part of the inner tube @p bt, with its children's parts when it
    /// is a single tube. For a cluster the parts of its members are attached to @p parent, the
    /// attached parts (subcomponents in RockSim speak) of the tube's parent, and this part is to
    /// be dropped.
    InnerBodyTubeDto(InnerTube& bt, AttachableParts& parent, RockSimExportContext& context);

    /// Makes the part of the inner tube @p innerTube, a child of the component @p parent holds
    /// the parts of, and attaches it to @p parent unless the tube is a cluster, whose members'
    /// parts the constructor has attached.
    static void attachTo(InnerTube& innerTube, AttachableParts& parent,
                         RockSimExportContext& context);

private:
    /// Attaches the part of the child @p child to this tube, by Java's order of the kinds.
    void addChild(RocketComponent& child, RockSimExportContext& context);
};

}  // namespace QtRocket
