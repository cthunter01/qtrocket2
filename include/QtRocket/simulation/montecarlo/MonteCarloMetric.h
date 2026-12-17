#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "QtRocket/unit/UnitGroup.h"

namespace QtRocket
{

/// The scalar flight outputs a landing-dispersion (Monte Carlo) analysis keeps for every flight
/// data branch of every trajectory (OpenRocket's simulation/montecarlo/MonteCarloMetric), in
/// OpenRocket's internal SI units (MonteCarloTrajectory::extractBranchResults() says where each
/// comes from).
///
/// Java's enum has one field, its unit group; here it is the free function
/// monteCarloMetricUnitGroup(), as for the other ported enums (MonteCarloParameter's
/// isRelative()). The declaration order is Java's (values() and ordinal()): the order of the
/// metrics in the metrics panel's table and the CSV export's columns.
enum class MonteCarloMetric
{
    APOGEE_ALTITUDE,       ///< the largest altitude of the branch, m
    MAXIMUM_VELOCITY,      ///< the largest total velocity, m/s
    MAXIMUM_MACH,          ///< the largest Mach number
    MAXIMUM_ACCELERATION,  ///< the largest total acceleration, m/s^2
    TIME_TO_APOGEE,        ///< the time of the branch's first APOGEE event, s
    FLIGHT_TIME,           ///< the last time of the branch, s
    LANDING_VELOCITY,      ///< the last total velocity of a branch that hit the ground, m/s
};

/// How many metrics there are (MonteCarloMetric.values().length).
inline constexpr std::size_t kMonteCarloMetricCount = 7;

/// Every metric, in declaration order (MonteCarloMetric.values()).
inline constexpr std::array<MonteCarloMetric, kMonteCarloMetricCount> kAllMonteCarloMetrics{
    MonteCarloMetric::APOGEE_ALTITUDE, MonteCarloMetric::MAXIMUM_VELOCITY,
    MonteCarloMetric::MAXIMUM_MACH,    MonteCarloMetric::MAXIMUM_ACCELERATION,
    MonteCarloMetric::TIME_TO_APOGEE,  MonteCarloMetric::FLIGHT_TIME,
    MonteCarloMetric::LANDING_VELOCITY};

/// The position of @p metric in the declaration (Java: ordinal()), APOGEE_ALTITUDE being 0.
[[nodiscard]] constexpr std::size_t ordinal(MonteCarloMetric metric) noexcept
{
    return static_cast<std::size_t>(metric);
}

/// Java's getUnitGroup(): the unit group the values of @p metric are shown in: DISTANCE for the
/// apogee altitude, VELOCITY for the maximum and landing velocities, COEFFICIENT for the Mach
/// number, ACCELERATION for the acceleration and LONG_TIME for the two times.
[[nodiscard]] UnitGroupId monteCarloMetricUnitGroup(MonteCarloMetric metric) noexcept;

/// Java's Enum.name(): "APOGEE_ALTITUDE", "MAXIMUM_VELOCITY", ... (the CSV export's column names
/// are made of it).
[[nodiscard]] std::string_view monteCarloMetricName(MonteCarloMetric metric) noexcept;

}  // namespace QtRocket
