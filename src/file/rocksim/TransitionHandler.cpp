#include "QtRocket/file/rocksim/TransitionHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimFinishCode.h"
#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

TransitionHandler::TransitionHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                     WarningSet& warnings, int depth)
  : BaseHandler(context, depth)
{
    std::unique_ptr<Transition> transition = newComponent<Transition>();
    m_transition                           = transition.get();
    attachOrKeep(c, std::move(transition), warnings);
}

Result<ElementHandler*> TransitionHandler::openElement(std::string_view element,
                                                       const Attributes& /*attributes*/,
                                                       WarningSet& /*warnings*/)
{
    if (element == RockSimCommonConstants::kAttachedParts)
    {
        return attachedPartsHandler(*m_transition);
    }
    return &PlainTextHandler::instance();
}

Result<void> TransitionHandler::closeElement(std::string_view element, const Attributes& attributes,
                                             std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed = BaseHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeTransitionElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool TransitionHandler::closeTransitionElement(std::string_view element, std::string_view content)
{
    using Constants        = RockSimCommonConstants;
    Transition& transition = *m_transition;
    if (element == Constants::kShapeCode)
    {
        return readInt(content, [&transition](int code) {
            transition.setShapeType(asOpenRocket(rockSimNoseConeCodeFromCode(code)));
        });
    }
    if (element == Constants::kLen)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [&transition](double length) { transition.setLength(length); });
    }
    if (element == Constants::kFrontDia)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) { setForeRadius(radius); });
    }
    if (element == Constants::kRearDia)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) { setAftRadius(radius); });
    }
    if (element == Constants::kWallThickness)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketLength,
                               [this](double thickness) { m_thickness = thickness; });
    }
    if (element == Constants::kFrontShoulderDia)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) {
                                   m_foreShoulderRadius = radius;
                                   m_transition->setForeShoulderRadius(radius);
                               });
    }
    if (element == Constants::kRearShoulderDia)
    {
        return readNonNegative(content, Constants::kRockSimToOpenRocketRadius,
                               [this](double radius) {
                                   m_aftShoulderRadius = radius;
                                   m_transition->setAftShoulderRadius(radius);
                               });
    }
    if (element == Constants::kFrontShoulderLen)
    {
        return readNonNegative(
            content, Constants::kRockSimToOpenRocketLength,
            [&transition](double length) { transition.setForeShoulderLength(length); });
    }
    if (element == Constants::kRearShoulderLen)
    {
        return readNonNegative(
            content, Constants::kRockSimToOpenRocketLength,
            [&transition](double length) { transition.setAftShoulderLength(length); });
    }
    if (element == Constants::kShapeParameter)
    {
        if (takesShapeParameter(transition.getShapeType()))
        {
            return readDouble(content, [&transition](double parameter) {
                transition.setShapeParameter(parameter);
            });
        }
        return true;
    }
    if (element == Constants::kConstructionType)
    {
        return readInt(content,
                       [&transition](int typeCode) { setConstructionType(transition, typeCode); });
    }
    if (element == Constants::kFinishCode)
    {
        return readInt(content, [&transition](int code) {
            transition.setFinish(asOpenRocket(rockSimFinishCodeFromCode(code)));
        });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    return true;
}

void TransitionHandler::setForeRadius(double radius)
{
    m_transition->setForeRadius(radius);
    // Not OpenRocket's: a shoulder read before its end was clamped to the end's radius of that
    // moment (OpenRocket bug 262). One of 0 was not, unless that radius was the automatic -1, and
    // may have a radius from its length by now.
    if (m_foreShoulderRadius && (!MathUtil::equals(*m_foreShoulderRadius, 0.0) ||
                                 m_transition->getForeShoulderRadius() < 0.0))
    {
        m_transition->setForeShoulderRadius(*m_foreShoulderRadius);
    }
}

void TransitionHandler::setAftRadius(double radius)
{
    m_transition->setAftRadius(radius);
    if (m_aftShoulderRadius && (!MathUtil::equals(*m_aftShoulderRadius, 0.0) ||
                                m_transition->getAftShoulderRadius() < 0.0))
    {
        m_transition->setAftShoulderRadius(*m_aftShoulderRadius);
    }
}

Result<void> TransitionHandler::endHandler(std::string_view element, const Attributes& attributes,
                                           std::string_view content, WarningSet& warnings)
{
    if (Result<void> ended = BaseHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    if (m_transition->isFilled())
    {
        m_transition->setAftShoulderThickness(m_transition->getAftShoulderRadius());
        m_transition->setForeShoulderThickness(m_transition->getForeShoulderRadius());
    }
    else
    {
        m_transition->setThickness(m_thickness);
        m_transition->setAftShoulderThickness(m_thickness);
        m_transition->setForeShoulderThickness(m_thickness);
    }
    return {};
}

Transition& TransitionHandler::getComponent()
{
    return *m_transition;
}

Material::Type TransitionHandler::getMaterialType() const
{
    return Material::Type::BULK;
}

bool TransitionHandler::takesShapeParameter(TransitionShape shape) noexcept
{
    return shape == TransitionShape::POWER || shape == TransitionShape::HAACK ||
           shape == TransitionShape::PARABOLIC;
}

void TransitionHandler::setConstructionType(Transition& transition, int typeCode)
{
    if (typeCode == 0)
    {
        // SOLID
        transition.setFilled(true);
    }
    else if (typeCode == 1)
    {
        // HOLLOW
        transition.setFilled(false);
    }
}

}  // namespace QtRocket
