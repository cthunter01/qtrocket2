#include "QtRocket/file/rocksim/RecoveryDeviceHandler.h"

#include <cmath>
#include <string_view>

#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/PositionDependentHandler.h"
#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/RockSimDensityType.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

RecoveryDeviceHandler::RecoveryDeviceHandler(const DocumentLoadingContext& context, int depth)
  : PositionDependentHandler(context, depth)
{
}

Result<void> RecoveryDeviceHandler::closeElement(std::string_view  element,
                                                 const Attributes& attributes,
                                                 std::string_view content, WarningSet& warnings)
{
    if (Result<void> closed =
            PositionDependentHandler::closeElement(element, attributes, content, warnings);
        !closed)
    {
        return closed;
    }
    if (!closeRecoveryDeviceElement(element, content))
    {
        // Java: the NumberFormatException.
        warnings.add(couldNotConvert(element, content));
    }
    return {};
}

bool RecoveryDeviceHandler::closeRecoveryDeviceElement(std::string_view element,
                                                       std::string_view content)
{
    using Constants = RockSimCommonConstants;
    if (element == Constants::kThickness)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketLength,
                          [this](double thickness) { m_thickness = thickness; });
    }
    if (element == Constants::kCalcMass)
    {
        return readDouble(content, Constants::kRockSimToOpenRocketMass,
                          [this](double mass) { m_calcMass = MathUtil::javaMax(0.0, mass); });
    }
    return true;
}

Result<void> RecoveryDeviceHandler::endHandler(std::string_view  element,
                                               const Attributes& attributes,
                                               std::string_view content, WarningSet& warnings)
{
    m_densityNotComputable = false;
    if (Result<void> ended =
            PositionDependentHandler::endHandler(element, attributes, content, warnings);
        !ended)
    {
        return ended;
    }
    if (m_densityNotComputable)
    {
        // OpenRocket bug 179 (see computeDensity()).
        warnings.add(LoaderWarnings::rockSimDensityNotComputable(getComponent().getName()));
    }
    return {};
}

double RecoveryDeviceHandler::computeDensity(RockSimDensityType type, double rawDensity)
{
    double result = 0.0;

    if (rawDensity > 0.0)
    {
        // ROCKSIM_SURFACE is a square area density; compute normally
        // ROCKSIM_LINE is a single length dimension (kg/m) but Rocksim ignores thickness for this
        // type and treats it like a SURFACE.
        if (type == RockSimDensityType::ROCKSIM_SURFACE || type == RockSimDensityType::ROCKSIM_LINE)
        {
            result = rawDensity / asOpenRocket(RockSimDensityType::ROCKSIM_SURFACE);
        }
        // ROCKSIM_BULK is a cubic area density; multiple by thickness to make per square area; the
        // result, when multiplied by the area will then equal Rocksim's computed mass.
        else
        {
            result = (rawDensity / asOpenRocket(type)) * m_thickness;
        }
    }
    else
    {
        result = m_calcMass / getComponent().getArea();
        // A Rocksim bug on streamers/parachutes results in a 0 density at times. When that is
        // detected, try to compute an approximate density from Rocksim's computed mass.
        if (type == RockSimDensityType::ROCKSIM_BULK)
        {
            // ROCKSIM_BULK is a cubic area density; multiple by thickness to make per square area
            result *= m_thickness;
        }
    }
    // OpenRocket bug 179: a device of no area gives 0 / 0 above, a NaN, which OpenRocket takes as
    // the density, so that the device and the rocket have a NaN mass. A density that is not a
    // finite number is 0 here, with a warning (endHandler()).
    if (!std::isfinite(result))
    {
        m_densityNotComputable = true;
        return 0.0;
    }
    return result;
}

Material::Type RecoveryDeviceHandler::getMaterialType() const
{
    return Material::Type::SURFACE;
}

}  // namespace QtRocket
