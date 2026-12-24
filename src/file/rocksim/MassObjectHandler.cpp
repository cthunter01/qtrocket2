#include "QtRocket/file/rocksim/MassObjectHandler.h"

#include <memory>
#include <string_view>
#include <utility>

#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

MassObjectHandler::MassObjectHandler(const DocumentLoadingContext& context, RocketComponent& c,
                                     WarningSet& /*warnings*/, int                           depth)
  : PositionDependentHandler(context, depth),
    m_mass(&keep(newComponent<MassComponent>())),
    m_current(m_mass),
    m_parent(&c)
{
}

Result<ElementHandler*> MassObjectHandler::openElement(std::string_view /*element*/,
                                                       const Attributes& /*attributes*/,
                                                       WarningSet& /*warnings*/)
{
    return &PlainTextHandler::instance();
}

Result<void> MassObjectHandler::closeElement(std::string_view element, const Attributes& attributes,
                                             std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeMassObjectElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool MassObjectHandler::closeMassObjectElement(std::string_view element, std::string_view content)
{
    using Constants     = RockSimCommonConstants;
    MassComponent& mass = *m_mass;
    if (element == Constants::kLen)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [&mass](double length) { mass.setLength(length); });
    }
    if (element == Constants::kKnownMass)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketMass,
                          [&mass](double componentMass) { mass.setComponentMass(componentMass); });
    }
    if (element == Constants::kKnownCg)
    {
        // Setting the CG of the Mass Object to 0 is important because of the different ways that
        // Rocksim and OpenRocket treat mass objects. Rocksim treats them as points (even though
        // the data file contains a length) and because Rocksim sets the CG of the mass object to
        // really be relative to the front of the parent. But that value is already assumed in the
        // position and position value for the component. Thus it needs to be set to 0 to say that
        // the mass object's CG is at the point of the mass object.
        setCG(0);
    }
    if (element == Constants::kTypeCode)
    {
        return readInt(content, [this](int typeCode) { m_typeCode = typeCode; });
    }
    if (element == Constants::kMaterial)
    {
        setMaterialName(content);
    }
    return true;
}

Result<void> MassObjectHandler::endHandler(std::string_view element, const Attributes& attributes,
                                           std::string_view content, WarningSet& warnings)
{
    if (inferAsShockCord(m_typeCode, warnings))
    {
        // Shock Cord
        return mapMassObjectAsShockCord(element, attributes, content, warnings);
    }
    // typeCode == 0 General Mass Object. Not OpenRocket's: a mass component already in the tree
    // is not added again (see the class comment).
    if (std::unique_ptr<RocketComponent> mass = releaseKept(*m_mass); mass != nullptr)
    {
        attachOrKeep(*m_parent, std::move(mass), warnings);
    }
    return PositionDependentHandler::endHandler(element, attributes, content, warnings);
}

bool MassObjectHandler::inferAsShockCord(int theTypeCode, WarningSet& warnings) const
{
    // Rocksim does not have a separate entity for Shock Cords. It has to be inferred. Sometimes
    // the typeCode indicates it's a shock cord, but most times it does not. This is due to bugs in
    // the Rocksim Component and Material databases. Try to infer a shock cord based on it's length
    // and it's material type. It's somewhat arbitrary, but if the mass object's length is more
    // than twice the length of it's parent component and it's a LINE material, then assume a
    // shock cord.
    return (theTypeCode == 1 || (m_mass->getLength() >= 2 * m_parent->getLength() &&
                                 getDensityType() == RockSimDensityType::ROCKSIM_LINE)) &&
           isCompatible(*m_parent, ComponentKind::SHOCK_CORD, warnings, true);
}

Result<void> MassObjectHandler::mapMassObjectAsShockCord(std::string_view  element,
                                                         const Attributes& attributes,
                                                         std::string_view  content,
                                                         WarningSet&       warnings)
{
    std::unique_ptr<ShockCord> created = newComponent<ShockCord>();
    ShockCord&                 cord    = *created;
    m_current                          = &cord;
    attachOrKeep(*m_parent, std::move(created), warnings);
    if (Result<void> ended =
            PositionDependentHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    const MassComponent& massObject = *m_mass;
    cord.setName(massObject.getName());

    // Java's arguments, evaluated in Java's order (getOverrideMass() and getOverrideCGX() store
    // the component's own mass and CG while they are not overridden).
    const bool   override = massObject.isMassOverridden();
    const double mass     = massObject.getOverrideMass();
    const double cg       = massObject.getOverrideCGX();
    setOverride(cord, override, mass, cg);

    cord.setRadialDirection(massObject.getRadialDirection());
    cord.setRadialPosition(massObject.getRadialPosition());
    cord.setRadius(massObject.getRadius());

    // Rocksim does not distinguish between total length of the cord and the packed length. Fudge
    // the packed length and set the real length.
    cord.setCordLength(massObject.getLength());
    cord.setLength(cord.getCordLength() / static_cast<double>(kMassLenFudgeFactor));
    if (const auto* const parentCoaxial = dynamic_cast<const Coaxial*>(m_parent))
    {
        cord.setRadius(parentCoaxial->getInnerRadius());
    }
    return {};
}

MassObject& MassObjectHandler::getComponent()
{
    return *m_current;
}

Material::Type MassObjectHandler::getMaterialType() const
{
    return Material::Type::LINE;
}

}  // namespace QtRocket
