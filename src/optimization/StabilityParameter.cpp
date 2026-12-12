#include "QtRocket/optimization/StabilityParameter.h"

#include <stop_token>
#include <string>
#include <string_view>

#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/InstanceMap.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "StabilitySupport.h"

namespace QtRocket
{

StabilityParameter::StabilityParameter(bool absolute, double mach)
  : m_absolute(absolute), m_mach(mach)
{
}

std::string StabilityParameter::getName() const
{
    return "Stability" + getNameSuffix();
}

std::string_view StabilityParameter::getNameKey() const
{
    return "StabilityParameter.name";
}

std::string StabilityParameter::getNameSuffix() const
{
    return " (" + unitGroup(getUnitGroup()).getDefaultUnit().getUnit() + ")";
}

Result<double> StabilityParameter::computeValue(const Simulation& simulation,
                                                const std::stop_token& /*stopToken*/) const
{
    const FlightConfiguration& configuration = simulation.getActiveConfiguration();
    const double stabilityAbsolute = StabilitySupport::absoluteStability(configuration, m_mach);
    if (m_absolute)
    {
        return stabilityAbsolute;
    }
    const double diameter =
        StabilitySupport::maximumDiameter(configuration.getActiveInstances().keys());
    return stabilityAbsolute / diameter;
}

UnitGroupId StabilityParameter::getUnitGroup() const
{
    return m_absolute ? UnitGroupId::LENGTH : UnitGroupId::STABILITY_CALIBERS;
}

}  // namespace QtRocket
