#include "QtRocket/file/rocksim/ParachuteHandler.h"

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RecoveryDeviceHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

ParachuteHandler::ParachuteHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                   WarningSet& warnings, int depth)
  : RecoveryDeviceHandler(context, depth)
{
    std::unique_ptr<Parachute> chute = newComponent<Parachute>();
    m_chute                          = chute.get();
    attachOrKeep(c, std::move(chute), warnings);
}

Result<ElementHandler*> ParachuteHandler::openElement(std::string_view /*element*/,
                                                      const Attributes& /*attributes*/,
                                                      WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> ParachuteHandler::closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            RecoveryDeviceHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeParachuteElement(element, content, warnings))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool ParachuteHandler::closeParachuteElement(std::string_view element, std::string_view content,
                                             WarningSet& warnings)
{
    using Constants  = RockSimCommonConstants;
    Parachute& chute = *m_chute;
    if (element == Constants::kDiameter)
    {
        // Not OpenRocket's: no less than 0 (OpenRocket bug 207).
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [this](double diameter) { setDiameter(diameter); });
    }
    if (element == Constants::kShroudLineCount)
    {
        return readInt(content, [&chute, &warnings](int count) {
            const int lines = std::max(0, count);
            // Not OpenRocket's: the .ork loader's bound on a count.
            if (countWithinBound(lines, warnings))
            {
                chute.setLineCount(lines);
            }
        });
    }
    if (element == Constants::kShroudLineLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&chute](double length) { chute.setLineLength(length); });
    }
    if (element == Constants::kSpillHoleDia)
    {
        // Not supported in OpenRocket
        return readDouble(
            content, Constants::kRockSimToOpenRocketRadius, [&warnings](double spillHoleRadius) {
                if (spillHoleRadius > 0)
                {
                    warnings.add("Parachute spill holes are not supported. Ignoring.");
                }
            });
    }
    if (element == Constants::kShroudLineMassPerMm)
    {
        // Not OpenRocket's: no less than 0 (OpenRocket bug 207).
        return readNonNegative(content, Constants::kRockSimToOpenRocketLineDensity,
                               [this](double density) { m_shroudLineDensity = density; });
    }
    if (element == Constants::kShroudLineMaterial)
    {
        chute.setLineMaterial(
            createCustomMaterial(Material::Type::LINE, content, m_shroudLineDensity, getContext()));
    }
    if (element == Constants::kDragCoefficient)
    {
        return readDouble(content, [&chute](double cd) { chute.setCD(cd); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    return true;
}

void ParachuteHandler::setDiameter(double diameter)
{
    Parachute& chute = *m_chute;
    chute.setDiameter(diameter);
    // Rocksim doesn't have a packed parachute radius, so we approximate it.
    double                       packed = 0.0;
    const RocketComponent* const parent = chute.getParent();
    if (const auto* const tube = dynamic_cast<const BodyTube*>(parent))
    {
        packed = tube->getOuterRadius() * 0.9;
    }
    else if (const auto* const inner = dynamic_cast<const InnerTube*>(parent))
    {
        packed = inner->getInnerRadius() * 0.9;
    }
    else
    {
        packed = chute.getDiameter() * 0.025;
    }
    chute.setRadius(packed);
    chute.setLength(packed);
}

Parachute& ParachuteHandler::getComponent()
{
    return *m_chute;
}

}  // namespace QtRocket
