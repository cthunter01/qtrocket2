#include "QtRocket/optimization/StabilityDomain.h"

#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "StabilitySupport.h"

namespace QtRocket
{

StabilityDomain::StabilityDomain(double minimum, bool minAbsolute, double maximum, bool maxAbsolute,
                                 double mach)
  : m_minimum(minimum),
    m_minAbsolute(minAbsolute),
    m_maximum(maximum),
    m_maxAbsolute(maxAbsolute),
    m_mach(mach)
{
}

SimulationDomain::Distance StabilityDomain::getDistanceToDomain(const Simulation& simulation) const
{
    const FlightConfiguration& configuration = simulation.getActiveConfiguration();

    // Calculate the reference (absolute or relative)
    const double absolute = StabilitySupport::absoluteStability(configuration, m_mach);
    const double diameter = StabilitySupport::maximumDiameter(configuration.getActiveComponents());
    const double relative = absolute / diameter;

    const Value desc = m_minAbsolute && m_maxAbsolute
                           ? Value(absolute, unitGroup(UnitGroupId::LENGTH))
                           : Value(relative, unitGroup(UnitGroupId::STABILITY_CALIBERS));

    double ref = m_minAbsolute ? m_minimum - absolute : m_minimum - relative;
    if (ref > 0)
    {
        return Distance{.distance = ref, .reference = desc};
    }

    ref = m_maxAbsolute ? absolute - m_maximum : relative - m_maximum;
    if (ref > 0)
    {
        return Distance{.distance = ref, .reference = desc};
    }

    return Distance{.distance = 0.0, .reference = desc};
}

}  // namespace QtRocket
