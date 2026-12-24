#include "QtRocket/file/rocksim/RingHandler.h"

#include <concepts>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/RingComponent.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

RingHandler::RingHandler(const DocumentLoadingContext& context, RocketComponent& theParent,
                         WarningSet& /*warnings*/, int                           depth)
  : PositionDependentHandler(context, depth),
    m_ring(&keep(newComponent<CenteringRing>())),
    m_parent(&theParent)
{
}

Result<ElementHandler*> RingHandler::openElement(std::string_view /*element*/,
                                                 const Attributes& /*attributes*/,
                                                 WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> RingHandler::closeElement(std::string_view element, const Attributes& attributes,
                                       std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeRingElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool RingHandler::closeRingElement(std::string_view element, std::string_view content)
{
    using Constants     = RockSimCommonConstants;
    CenteringRing& ring = *m_ring;
    if (element == Constants::kOd)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketRadius,
                          [&ring](double radius) { ring.setOuterRadius(radius); });
    }
    if (element == Constants::kId)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketRadius,
                          [&ring](double radius) { ring.setInnerRadius(radius); });
    }
    if (element == Constants::kLen)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [&ring](double length) { ring.setLength(length); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    if (element == Constants::kUsageCode)
    {
        return readInt(content, [this](int usageCode) { m_usageCode = usageCode; });
    }
    return true;
}

CenteringRing& RingHandler::getComponent()
{
    return *m_ring;
}

void RingHandler::asCenteringRing(WarningSet& warnings)
{
    std::unique_ptr<RocketComponent> ring = releaseKept(*m_ring);
    // Not OpenRocket's: a ring already in the tree is not added again (see the class comment).
    if (ring != nullptr)
    {
        attachOrKeep(*m_parent, std::move(ring), warnings);
    }
}

template <std::derived_from<RingComponent> C>
void RingHandler::attachAs(WarningSet& warnings)
{
    std::unique_ptr<C> result = newComponent<C>();
    copyValues(*result);
    // A result the parent refuses goes with this function, as Java's goes to the garbage
    // collector.
    static_cast<void>(attach(*m_parent, result, warnings));
}

void RingHandler::asBulkhead(WarningSet& warnings)
{
    attachAs<Bulkhead>(warnings);
}

void RingHandler::asTubeCoupler(WarningSet& warnings)
{
    attachAs<TubeCoupler>(warnings);
}

void RingHandler::asEngineBlock(WarningSet& warnings)
{
    attachAs<EngineBlock>(warnings);
}

void RingHandler::copyValues(RingComponent& result)
{
    const CenteringRing& ring = *m_ring;
    result.setOuterRadius(ring.getOuterRadius());
    result.setInnerRadius(ring.getInnerRadius());
    result.setLength(ring.getLength());
    result.setName(ring.getName());
    // Java's arguments, evaluated in Java's order (getOverrideMass() and getOverrideCGX() store
    // the component's own mass and CG while they are not overridden).
    const bool   override = ring.isOverrideSubcomponentsEnabled();
    const double mass     = ring.getOverrideMass();
    const double cg       = ring.getOverrideCGX();
    setOverride(result, override, mass, cg);
    result.setAxialMethod(ring.getAxialMethod());
    result.setAxialOffset(ring.getAxialOffset());
    result.setMaterial(ring.getMaterial());
    result.setThickness(result.getThickness());
}

Result<void> RingHandler::endHandler(std::string_view element, const Attributes& attributes,
                                     std::string_view content, WarningSet& warnings)
{
    if (Result<void> ended =
            PositionDependentHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }

    // The <Ring> XML element in Rocksim design file is used for many types of components,
    // unfortunately. Additional sub-elements are used to indicate the type of the rocket
    // component. When parsing using SAX this poses a problem because we can't "look ahead" to see
    // what type is being represented at the start of parsing - something that would be nice to do
    // so that we can instantiate the correct OR component at the start, then just call setters
    // for the appropriate data.

    // To overcome that, a CenteringRing is instantiated at the start of parsing, it's mutators are
    // called, and then at the end (this method) converts the CenteringRing to a more appropriate
    // type. CenteringRing is generic enough to support the representation of all similar types
    // without loss of data.

    // UsageCode
    // 0 == Centering Ring
    // 1 == Bulkhead
    // 2 == Engine Block
    // 3 == Sleeve
    // 4 == Tube Coupler

    if (m_usageCode == 1)
    {
        // Bulkhead
        asBulkhead(warnings);
    }
    else if (m_usageCode == 2)
    {
        asEngineBlock(warnings);
    }
    else if (m_usageCode == 4)
    {
        // TubeCoupler
        asTubeCoupler(warnings);
    }
    else
    {
        // Default
        asCenteringRing(warnings);
    }
    return {};
}

Material::Type RingHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket
