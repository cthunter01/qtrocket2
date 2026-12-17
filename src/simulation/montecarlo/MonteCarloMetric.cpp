#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"

#include <string_view>

#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

UnitGroupId monteCarloMetricUnitGroup(MonteCarloMetric metric) noexcept
{
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            return UnitGroupId::DISTANCE;
        case MonteCarloMetric::MAXIMUM_VELOCITY:
        case MonteCarloMetric::LANDING_VELOCITY:
            return UnitGroupId::VELOCITY;
        case MonteCarloMetric::MAXIMUM_MACH:
            return UnitGroupId::COEFFICIENT;
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            return UnitGroupId::ACCELERATION;
        case MonteCarloMetric::TIME_TO_APOGEE:
        case MonteCarloMetric::FLIGHT_TIME:
            return UnitGroupId::LONG_TIME;
    }
    return UnitGroupId::NONE;  // not reached: the switch covers every metric
}

std::string_view monteCarloMetricName(MonteCarloMetric metric) noexcept
{
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            return "APOGEE_ALTITUDE";
        case MonteCarloMetric::MAXIMUM_VELOCITY:
            return "MAXIMUM_VELOCITY";
        case MonteCarloMetric::MAXIMUM_MACH:
            return "MAXIMUM_MACH";
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            return "MAXIMUM_ACCELERATION";
        case MonteCarloMetric::TIME_TO_APOGEE:
            return "TIME_TO_APOGEE";
        case MonteCarloMetric::FLIGHT_TIME:
            return "FLIGHT_TIME";
        case MonteCarloMetric::LANDING_VELOCITY:
            return "LANDING_VELOCITY";
    }
    return "";  // not reached
}

}  // namespace QtRocket
