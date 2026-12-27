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
/// getInstanceOffsets(), in their order, one tube is made as a component of its own
/// (InnerTube::makeIndividualClusterComponent(), named "<name> #<n>", n from 1), said to stand
/// for the cluster (RockSimExportContext::registerSplitComponentTree(): its serial number, and
/// those of the recovery devices inside it, are filed under the cluster's components), and its
/// part is attached to the parts of the cluster's parent. Each of these tubes is a copy with the
/// cluster's children, so the children are exported once per tube. The copy is in no tree: its Xb
/// is BasePartDto's for a part without a parent, and it lives no longer than the making of its
/// part, which holds no component.
///
/// Two defects of OpenRocket's in the places of a cluster, fixed:
/// - OpenRocket bug 258: A cluster in a pod or a booster is exported with the pod's distance from
///   the axis counted twice. The import reads RadialLoc and RadialAngle from the axis of the part
///   that holds the tube, in that part's own frame, as a single inner tube's are written, and
///   makeIndividualClusterComponent() makes them of the place it is given. That is one of
///   getInstanceOffsets(), which are from that axis; Java (InnerBodyTubeDTO.java:130) gives it one
///   of getComponentLocations(), the places in the rocket's frame. Of two tubes 6 mm to either side
///   of the axis of a booster at 60 mm Java writes 54 and 66 mm, QtRocket 6 mm each. The same goes
///   for a cluster in an inner tube off its body tube's axis, and in a tube of another cluster. On
///   the rocket's axis the two are the same places. (RockSim's own files have a RadialLoc from the
///   axis of the pod too; none at hand shows its RadialAngle of an inner tube in a turned pod.)
/// - OpenRocket bug 259: The parts in a tube coupler of a clustered tube are exported at a wrong
///   place along the rocket. TubeCouplerDto places them absolutely (TubeCouplerDTO.java:68), which
///   in a copy that is in no tree is from the copy's front. So the children of every tube coupler
///   below the cluster are placed absolutely before the copies are made, while the cluster is in
///   the rocket: the copies keep those places, and TubeCouplerDto changes nothing in them.
///
/// Whoever converts the children of a component attaches an inner tube with attachTo(), which
/// makes the part and attaches it only when the tube is no cluster (Java: "Only add the inner
/// tube if it is NOT a cluster", getInstanceCount() == 1, in each of the four chains).
///
/// Differences from Java:
/// - Java's constructor of a cluster ends with parent.removeAttachedPart(this), which removes
///   nothing, as no caller has attached the cluster's part yet; here the part of a cluster is
///   never handed over, and AttachableParts has no removeAttachedPart().
/// - The components are changed (what a tube coupler in the tube holds is placed absolutely, in a
///   cluster before it is split): the constructor takes the tube without const, as the export
///   works on its own copy of the rocket (RockSimSaver).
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
