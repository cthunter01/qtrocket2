#include "QtRocket/file/rocksim/export/PodSetDto.h"

#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/BasePartDto.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/NoseConeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/TransitionDto.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/position/AnglePositionable.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/rocket/position/RadiusMethod.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// Adds @p angleOffset to the angle offset of every AnglePositionable below @p component (Java:
/// addAngleOffsetToChildren(), PodSetDTO.java:129-141).
void addAngleOffsetToChildren(RocketComponent& component, double angleOffset)
{
    // Setting an angle leaves the list of the children as it is.
    for (std::size_t i = 0; i < component.getChildCount(); ++i)
    {
        RocketComponent& child = component.getChild(i);
        if (auto* const anglePositionable = dynamic_cast<AnglePositionable*>(&child))
        {
            double angle = anglePositionable->getAngleOffset() + angleOffset;
            if (dynamic_cast<const LaunchLug*>(&child) != nullptr &&
                !MathUtil::equals(std::abs(angle), std::numbers::pi))
            {
                // OpenRocket bug 260: A launch lug whose angle and its pod's exceed half a turn is
                // exported at half a turn. Fixed: the same angle within half a turn, as a fin set
                // reduces the sum itself; Java gives the lug the sum, which it clamps to [-pi, pi].
                // A sum that is half a turn but for rounding is left to that clamp: it keeps its
                // sign, so that an import that subtracts the pod's angle and clamps the difference
                // (OpenRocket's, bug 261) gives the lug's own angle back too.
                angle = MathUtil::reducePi(angle);
            }
            anglePositionable->setAngleOffset(angle);
        }
        // No need to add an offset to the children of a component assembly. When the component
        // assembly is converted to a PodSetDto, its angle offset will be applied to the children
        // (and that angle offset already includes the angle offset of the parent).
        if (dynamic_cast<const ComponentAssembly*>(&child) == nullptr)
        {
            addAngleOffsetToChildren(child, angleOffset);
        }
    }
}

}  // namespace

std::vector<std::unique_ptr<PodSetDto>> PodSetDto::generatePodSetDtos(PodSet& theORPodSet,
                                                                      RockSimExportContext& context)
{
    std::vector<std::unique_ptr<PodSetDto>> set;
    // The split owns the set once it has taken it out of the rocket: it lives until the parts of
    // its instances are made, which hold no component.
    const RocketComponent::SplitResult split = theORPodSet.splitInstances();
    set.reserve(split.components.size());
    for (RocketComponent* const podInstance : split.components)
    {
        context.registerSplitComponentTree(theORPodSet, *podInstance);
        // Java: (PodSet) podInstance, a copy of the set or the set itself.
        set.push_back(
            std::make_unique<PodSetDto>(Key{}, dynamic_cast<PodSet&>(*podInstance), context));
    }
    return set;
}

PodSetDto::PodSetDto(ComponentAssembly& theORPodSet, RockSimExportContext& context)
  : BasePartDto(theORPodSet, context)
{
    // OR should always override the radial angle and distance: AutoCalcRadialDistance,
    // AutoCalcRadialAngle, Detachable and Removed keep their 0.
    const double angleOffset = theORPodSet.getAngleOffset();
    setRadialAngle(angleOffset);
    setRadialLoc(getRadius(theORPodSet.getRadiusMethod(), theORPodSet.getParent(), &theORPodSet,
                           theORPodSet.getRadiusOffset()) *
                 RockSimCommonConstants::kRockSimToOpenRocketLength);
    setXb(theORPodSet.getAxialOffset(AxialMethod::TOP) *
          RockSimCommonConstants::kRockSimToOpenRocketLength);

    // Children of a PodSet in RockSim do not use angles relative to their PodSet parent, but
    // instead use absolute angle. Therefore, we must apply those angles to the children of the
    // PodSet.
    addAngleOffsetToChildren(theORPodSet, angleOffset);

    // getChildren() is a copy of the list (as Java's), which the conversion of a child may change.
    const std::vector<RocketComponent*> children = theORPodSet.getChildren();
    for (RocketComponent* const child : children)
    {
        addChild(*child, context);
    }
}

void PodSetDto::addChild(RocketComponent& child, RockSimExportContext& context)
{
    context.warnOfSubcomponentOverride(child);
    // Java's instanceof tests, in their order (PodSetDTO.java:115-125).
    if (auto* const bodyTube = dynamic_cast<BodyTube*>(&child))
    {
        PodSetDto::addAttachedPart(std::make_unique<BodyTubeDto>(*bodyTube, context));
    }
    else if (auto* const noseCone = dynamic_cast<NoseCone*>(&child))
    {
        if (noseCone->isFlipped())
        {
            PodSetDto::addAttachedPart(std::make_unique<TransitionDto>(*noseCone, context));
        }
        else
        {
            PodSetDto::addAttachedPart(std::make_unique<NoseConeDto>(*noseCone, context));
        }
    }
    else if (auto* const transition = dynamic_cast<Transition*>(&child))
    {
        PodSetDto::addAttachedPart(std::make_unique<TransitionDto>(*transition, context));
    }
    else
    {
        // OpenRocket bug 210: Rail buttons are left out of the RockSim export without a word.
        // Fixed: Java's chain ends without an else. A pod set admits no child of another kind, so
        // this is a safety net.
        context.warnings().add(RockSimExportContext::componentLeftOut(child.getName()));
    }
}

void PodSetDto::addAttachedPart(std::unique_ptr<BasePartDto> part)
{
    m_attachedParts.push_back(std::move(part));
}

std::string_view PodSetDto::elementName() const noexcept
{
    return RockSimCommonConstants::kExternalPod;
}

void PodSetDto::writeFields(RockSimXmlWriter& writer) const
{
    BasePartDto::writeFields(writer);
    writer.element(RockSimCommonConstants::kAutoCalcRadialDistance, m_autoCalcRadialDistance);
    writer.element(RockSimCommonConstants::kAutoCalcRadialAngle, m_autoCalcRadialAngle);
    writer.element(RockSimCommonConstants::kDetachable, m_detachable);
    writer.element(RockSimCommonConstants::kRemoved, m_ejected);
    writer.startElement(RockSimCommonConstants::kAttachedParts);
    for (const std::unique_ptr<BasePartDto>& part : m_attachedParts)
    {
        part->write(writer);
    }
    writer.endElement();
}

}  // namespace QtRocket
