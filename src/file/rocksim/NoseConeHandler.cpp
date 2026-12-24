#include "QtRocket/file/rocksim/NoseConeHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"
#include "QtRocket/file/rocksim/TransitionHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

NoseConeHandler::NoseConeHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                 WarningSet& warnings, int depth)
  : BaseHandler(context, depth)
{
    std::unique_ptr<NoseCone> noseCone = newComponent<NoseCone>();
    m_noseCone                         = noseCone.get();
    if (attachOrKeep(c, std::move(noseCone), warnings))
    {
        m_noseCone->setAftRadiusAutomatic(false);
    }
}

Result<ElementHandler*> NoseConeHandler::openElement(std::string_view element,
                                                     const Attributes& /*attributes*/,
                                                     WarningSet& /*warnings*/)
{
    // Nose cones in Rocksim may have attached parts - namely Mass Objects - as children.
    if (element == RockSimCommonConstants::kAttachedParts)
    {
        return attachedPartsHandler(*m_noseCone);
    }
    return &PlainTextHandler::instance();
}

Result<void> NoseConeHandler::closeElement(std::string_view element, const Attributes& attributes,
                                           std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed = BaseHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeNoseConeElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool NoseConeHandler::closeNoseConeElement(std::string_view element, std::string_view content)
{
    using Constants    = RockSimCommonConstants;
    NoseCone& noseCone = *m_noseCone;
    if (element == Constants::kShapeCode)
    {
        return readInt(content, [&noseCone](int code) {
            noseCone.setShapeType(asOpenRocket(rockSimNoseConeCodeFromCode(code)));
        });
    }
    if (element == Constants::kLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&noseCone](double length) { noseCone.setLength(length); });
    }
    if (element == Constants::kBaseDia)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [&noseCone](double radius) { noseCone.setAftRadius(radius); });
    }
    if (element == Constants::kWallThickness)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [this](double thickness) { m_thickness = thickness; });
    }
    if (element == Constants::kShoulderOd)
    {
        return readNonNegative(
            content, Constants::kRockSimToOpenRocketRadius,
            [&noseCone](double radius) { noseCone.setAftShoulderRadius(radius); });
    }
    if (element == Constants::kShoulderLen)
    {
        return readNonNegative(
            content, Constants::kRockSimToOpenRocketLength,
            [&noseCone](double length) { noseCone.setAftShoulderLength(length); });
    }
    if (element == Constants::kShapeParameter)
    {
        // The Rocksim ShapeParameter only applies to certain shapes, although it is included in
        // the design file for all nose cones. Applying it when it should not be causes oddities
        // so a check is made for the allowable shapes.
        if (TransitionHandler::takesShapeParameter(noseCone.getShapeType()))
        {
            return readDouble(
                content, [&noseCone](double parameter) { noseCone.setShapeParameter(parameter); });
        }
        return true;
    }
    if (element == Constants::kConstructionType)
    {
        return readInt(content, [&noseCone](int typeCode) {
            TransitionHandler::setConstructionType(noseCone, typeCode);
        });
    }
    if (element == Constants::kFinishCode)
    {
        return readInt(content, [&noseCone](int code) {
            noseCone.setFinish(asOpenRocket(rockSimFinishCodeFromCode(code)));
        });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    return true;
}

Result<void> NoseConeHandler::endHandler(std::string_view element, const Attributes& attributes,
                                         std::string_view content, WarningSet& warnings)
{
    if (Result<void> ended = BaseHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    if (m_noseCone->isFilled())
    {
        m_noseCone->setAftShoulderThickness(m_noseCone->getAftShoulderRadius());
    }
    else
    {
        m_noseCone->setThickness(m_thickness);
        m_noseCone->setAftShoulderThickness(m_thickness);
    }
    return {};
}

NoseCone& NoseConeHandler::getComponent()
{
    return *m_noseCone;
}

Material::Type NoseConeHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

}  // namespace QtRocket
