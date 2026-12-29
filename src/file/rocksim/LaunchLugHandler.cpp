#include "QtRocket/file/rocksim/LaunchLugHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/rocksim/RockSimLaunchLugAngle.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

LaunchLugHandler::LaunchLugHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                   WarningSet& warnings, int depth)
  : PositionDependentHandler(context, depth)
{
    std::unique_ptr<LaunchLug> lug = newComponent<LaunchLug>();
    m_lug                          = lug.get();
    attachOrKeep(c, std::move(lug), warnings);
}

Result<ElementHandler*> LaunchLugHandler::openElement(std::string_view /*element*/,
                                                      const Attributes& /*attributes*/,
                                                      WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> LaunchLugHandler::closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeLaunchLugElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool LaunchLugHandler::closeLaunchLugElement(std::string_view element, std::string_view content)
{
    using Constants = RockSimCommonConstants;
    LaunchLug& lug  = *m_lug;
    if (element == Constants::kOd)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) {
                                   m_outerRadius = radius;
                                   setRadii();
                               });
    }
    if (element == Constants::kId)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) {
                                   m_innerRadius = radius;
                                   setRadii();
                               });
    }
    if (element == Constants::kLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&lug](double length) { lug.setLength(length); });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    if (element == Constants::kRadialAngle)
    {
        // The same place within half a turn (OpenRocket bug 264; Java: the lug clamps the angle).
        return readDouble(
            content, [&lug](double angle) { lug.setAngleOffset(rockSimLaunchLugAngle(angle)); });
    }
    if (element == Constants::kFinishCode)
    {
        return readInt(content, [&lug](int code) {
            lug.setFinish(asOpenRocket(rockSimFinishCodeFromCode(code)));
        });
    }
    return true;
}

void LaunchLugHandler::setRadii()
{
    LaunchLug& lug = *m_lug;
    if (!m_outerRadius)
    {
        if (m_innerRadius)
        {
            // As Java: the wall is kept, and the outside moves with the inside.
            lug.setInnerRadius(*m_innerRadius);
        }
        return;
    }
    lug.setOuterRadius(*m_outerRadius);
    if (m_innerRadius)
    {
        // Not OpenRocket's: the wall is what the two diameters leave (OpenRocket bug 221). The lug
        // keeps it within 0 and its outer radius.
        lug.setThickness(*m_outerRadius - *m_innerRadius);
    }
}

LaunchLug& LaunchLugHandler::getComponent()
{
    return *m_lug;
}

Material::Type LaunchLugHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket
