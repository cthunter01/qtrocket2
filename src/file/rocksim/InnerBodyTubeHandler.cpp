#include "QtRocket/file/rocksim/InnerBodyTubeHandler.h"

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
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

InnerBodyTubeHandler::InnerBodyTubeHandler(const DocumentLoadingContext& context,
                                           RocketComponent& c, WarningSet& warnings, int depth)
  : PositionDependentHandler(context, depth)
{
    std::unique_ptr<InnerTube> bodyTube = newComponent<InnerTube>();
    m_bodyTube                          = bodyTube.get();
    attachOrKeep(c, std::move(bodyTube), warnings);
}

Result<ElementHandler*> InnerBodyTubeHandler::openElement(std::string_view element,
                                                          const Attributes& /*attributes*/,
                                                          WarningSet& /*warnings*/)
{
    if (element == RockSimCommonConstants::kAttachedParts)
    {
        return attachedPartsHandler(*m_bodyTube);
    }
    return &PlainTextHandler::instance();
}

Result<void> InnerBodyTubeHandler::closeElement(std::string_view  element,
                                                const Attributes& attributes,
                                                std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeInnerTubeElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool InnerBodyTubeHandler::closeInnerTubeElement(std::string_view element, std::string_view content)
{
    using Constants     = RockSimCommonConstants;
    InnerTube& bodyTube = *m_bodyTube;
    if (element == Constants::kOd)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketRadius,
                          [&bodyTube](double radius) { bodyTube.setOuterRadius(radius); });
    }
    if (element == Constants::kId)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketRadius,
                          [&bodyTube](double radius) { bodyTube.setInnerRadius(radius); });
    }
    if (element == Constants::kLen)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [&bodyTube](double length) { bodyTube.setLength(length); });
    }
    if (element == Constants::kIsMotorMount)
    {
        bodyTube.setMotorMount(content == "1");
    }
    if (element == Constants::kEngineOverhang)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [&bodyTube](double overhang) { bodyTube.setMotorOverhang(overhang); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    if (element == Constants::kRadialAngle)
    {
        return readDouble(
            content, [&bodyTube](double direction) { bodyTube.setRadialDirection(direction); });
    }
    if (element == Constants::kRadialLoc)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [&bodyTube](double position) { bodyTube.setRadialPosition(position); });
    }
    return true;
}

InnerTube& InnerBodyTubeHandler::getComponent()
{
    return *m_bodyTube;
}

Material::Type InnerBodyTubeHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket
