#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "QtRocket/file/rocksim/export/AttachableParts.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"

namespace QtRocket
{

class ComponentAssembly;
class PodSet;
class RockSimExportContext;
class RockSimXmlWriter;
class RocketComponent;

/// Models the XML element for a RockSim pod, <ExternalPod> (OpenRocket's
/// file/rocksim/export/PodSetDTO): after the base part's fields AutoCalcRadialDistance and
/// AutoCalcRadialAngle (both 0: OpenRocket always overrides the radial angle and distance),
/// Detachable (0: whether the pod can be ejected during simulations), Removed (0: whether the pod
/// is marked as ejected) and the element AttachedParts with the parts made for the pod's
/// children.
///
/// RockSim only allows single-instance pods, so a pod set of several instances is written as one
/// pod for each (generatePodSetDtos(); PodSetDTO.java:68-79): the set is split into its instances
/// (RocketComponent::splitInstances(), which replaces the set in the exported rocket by one copy
/// for each instance: named "<name> #<n>", n from 1, when there are several, its angle offset
/// advanced by 2 pi (n - 1) / count and its override mass the set's divided by the count; a set
/// of one instance is left as it is, with its name), each instance is said to stand for the set
/// (RockSimExportContext::registerSplitComponentTree(): the serial numbers of the motor mounts
/// and recovery devices inside it are filed under the set's components, and for a set inside an
/// instance of another set under the components of the design), and its part is made.
///
/// What a pod takes from its instance (PodSetDTO.java:96-108), besides the base part's values:
/// RadialAngle getAngleOffset(), in radians; RadialLoc the distance of the pod's axis from its
/// parent's, getRadius() of its radius method for its radius offset, in mm; and Xb
/// getAxialOffset(AxialMethod::TOP), in mm, whatever the pod's axial method is (the base part's
/// LocationMode of a pod is 0, from the top of its parent).
///
/// Children of a pod in RockSim do not use angles relative to their pod, but absolute angles.
/// Therefore, before the children's parts are made, the pod's angle offset is added to the angle
/// offset of every AnglePositionable below the pod (addAngleOffsetToChildren(), :129-141), but
/// not below a component assembly among them: when that assembly is converted to a pod of its
/// own, its angle offset, which by then includes this pod's, is applied to its children.
///
/// OpenRocket bug 260 (fixed): A launch lug whose angle and its pod's exceed half a turn is
/// exported at half a turn. A launch lug clamps its angle to [-pi, pi] (LaunchLug.java:113), where
/// a fin set reduces it to that range and a pod keeps the sum, the same place both ways: Java
/// (PodSetDTO.java:132) writes a sum beyond half a turn, as of the default lug, at pi, on every pod
/// with an angle above 0, as pi or -pi. The sum given to a launch lug is reduced here
/// (rockSimLaunchLugAngle()), but for one that is half a turn within rounding, which the lug's
/// clamp makes exactly pi or -pi, of the sum's sign. The import (PodHandler) subtracts the pod's
/// angle again and reduces the difference by the same rule (OpenRocket bug 261, fixed there), so
/// that a lug comes back at its own angle, one at half a turn at pi or -pi. OpenRocket's import
/// clamps the difference: a lug whose sum was reduced here comes back there at half a turn.
///
/// The children are taken in their order, each by the first of Java's instanceof tests it meets
/// (:114-126): BodyTube, NoseCone (a flipped one as a TransitionDto), Transition. A pod set
/// admits no other child (PodSet::isCompatible()), and a child of another kind would be left out
/// with the warning RockSimExportContext::componentLeftOut(), where Java leaves it out without a
/// word. Before a child's part is made the context is asked for the warning of an override that
/// covers the child's subcomponents (RockSimExportContext::warnOfSubcomponentOverride()); for
/// the set itself the chain that holds it has asked, before the split, so a set of several
/// instances gives one warning, by the set's name.
///
/// Differences from Java:
/// - The parts are handed out as std::unique_ptrs (Java: an array), and the constructor is
///   reached only through generatePodSetDtos(), as Java's protected one ("This constructor should
///   not be called directly"): the Key keeps it to this class.
/// - The context is never null: Java's overloads without one are not ported.
/// - Making the parts changes the components (the split, the children's angles), which is why
///   the set is taken without const: RockSimSaver exports a copy of the design's rocket.
/// - Java's removeAttachedPart() and the contains() guard of addAttachedPart() are not ported
///   (AttachableParts).
class PodSetDto : public BasePartDto, public AttachableParts
{
    /// The key to the constructor that generatePodSetDtos() calls through std::make_unique,
    /// which cannot reach the protected one; only PodSetDto can make one.
    struct Key
    {
        explicit Key() = default;
    };

public:
    /// Generates the pods of the pod set @p theORPodSet, one for each of its instances, in their
    /// order: physical RockSim pods that retain links to their source components for the
    /// motor-mount and recovery-device references. The set must be in a rocket; a set of several
    /// instances is taken out of it and replaced by its instances.
    [[nodiscard]] static std::vector<std::unique_ptr<PodSetDto>> generatePodSetDtos(
        PodSet& theORPodSet, RockSimExportContext& context);

    /// The pod of the single-instance pod set @p theORPodSet, for generatePodSetDtos().
    PodSetDto(Key /*key*/, ComponentAssembly& theORPodSet, RockSimExportContext& context)
      : PodSetDto(theORPodSet, context)
    {
    }

    /// Adds @p part to the end of the attached parts.
    void addAttachedPart(std::unique_ptr<BasePartDto> part) final;

    /// The attached parts, in their order.
    [[nodiscard]] const std::vector<std::unique_ptr<BasePartDto>>& getAttachedParts()
        const noexcept final
    {
        return m_attachedParts;
    }

protected:
    /// Copy constructor: fully populates this instance with values taken from the
    /// single-instance pod set or parallel stage @p theORPodSet, and with the parts of its
    /// children, which get the serial numbers after its own.
    PodSetDto(ComponentAssembly& theORPodSet, RockSimExportContext& context);

    /// Sets Detachable: 1 for a pod that can be ejected during simulations, a parallel stage.
    void setDetachable(int detachable) noexcept { m_detachable = detachable; }

    /// Sets Removed: 1 for a pod that is marked as ejected.
    void setEjected(int ejected) noexcept { m_ejected = ejected; }

    /// "ExternalPod".
    [[nodiscard]] std::string_view elementName() const noexcept override;

    /// The base part's fields, then AutoCalcRadialDistance, AutoCalcRadialAngle, Detachable,
    /// Removed and AttachedParts.
    void writeFields(RockSimXmlWriter& writer) const override;

private:
    /// Attaches the part of the child @p child, by Java's order of the kinds.
    void addChild(RocketComponent& child, RockSimExportContext& context);

    int                                       m_autoCalcRadialDistance{0};
    int                                       m_autoCalcRadialAngle{0};
    int                                       m_detachable{0};
    int                                       m_ejected{0};
    std::vector<std::unique_ptr<BasePartDto>> m_attachedParts;
};

}  // namespace QtRocket
