#include "QtRocket/file/rocksim/BodyTubeHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

BodyTubeHandler::BodyTubeHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                 WarningSet& warnings, int depth)
  : BaseHandler(context, depth)
{
    std::unique_ptr<BodyTube> bodyTube = newComponent<BodyTube>();
    m_bodyTube                         = bodyTube.get();
    attachOrKeep(c, std::move(bodyTube), warnings);
}

Result<ElementHandler*> BodyTubeHandler::openElement(std::string_view element,
                                                     const Attributes& /*attributes*/,
                                                     WarningSet& /*warnings*/)
{
    if (element == RockSimCommonConstants::kAttachedParts)
    {
        return attachedPartsHandler(*m_bodyTube);
    }
    return &PlainTextHandler::instance();
}

Result<void> BodyTubeHandler::closeElement(std::string_view element, const Attributes& attributes,
                                           std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed = BaseHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeBodyTubeElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool BodyTubeHandler::closeBodyTubeElement(std::string_view element, std::string_view content)
{
    using Constants    = RockSimCommonConstants;
    BodyTube& bodyTube = *m_bodyTube;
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
    if (element == Constants::kFinishCode)
    {
        return readInt(content, [&bodyTube](int code) {
            bodyTube.setFinish(asOpenRocket(rockSimFinishCodeFromCode(code)));
        });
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
    if (element == Constants::kIsInsideTube)
    {
        return readInt(content, [this](int isInsideTube) { m_isInsideTube = isInsideTube; });
    }
    return true;
}

BodyTube& BodyTubeHandler::getComponent()
{
    return *m_bodyTube;
}

Material::Type BodyTubeHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket
