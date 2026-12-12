#pragma once

// What StabilityParameter and StabilityDomain share: the absolute stability margin of a flight
// configuration and the largest diameter of a set of components, as both compute them
// (StabilityParameter.java:349-391, StabilityDomain.java:74-118). Private to src/optimization.

#include <limits>
#include <vector>

#include "QtRocket/aero/BarrowmanCalculator.h"
#include "QtRocket/aero/FlightConditions.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::StabilitySupport
{

/// The weight above which a CP or a CG counts (Java: 0.000001).
inline constexpr double kMinimumWeight = 0.000001;

/// The absolute stability margin of @p configuration: the x of the worst CP (a new
/// BarrowmanCalculator's getWorstCP() at @p mach, no angle of attack and no roll rate) less the x
/// of the launch CG (MassCalculator::calculateLaunch()), each NaN when its weight is not above
/// kMinimumWeight.
[[nodiscard]] inline double absoluteStability(const FlightConfiguration& configuration, double mach)
{
    // A new calculator for every computation, as in Java: the rocket changes all the time, so a
    // cache would not help.
    BarrowmanCalculator aerodynamicCalculator;
    FlightConditions    conditions(configuration);
    conditions.setMach(mach);
    conditions.setAOA(0);
    conditions.setRollRate(0);

    const Coordinate cp = aerodynamicCalculator.getWorstCP(configuration, conditions, nullptr);
    // the launch CM is the worst case CM
    const Coordinate cg = MassCalculator::calculateLaunch(configuration).getCM();

    const double cpx = cp.weight > kMinimumWeight ? cp.x : std::numeric_limits<double>::quiet_NaN();
    const double cgx = cg.weight > kMinimumWeight ? cg.x : std::numeric_limits<double>::quiet_NaN();
    return cpx - cgx;
}

/// The largest diameter (twice the fore or aft radius) of the symmetric components among
/// @p components, 0 when there is none (Java: diameter = MathUtil.max(diameter, d1, d2) from 0).
[[nodiscard]] inline double maximumDiameter(const std::vector<RocketComponent*>& components)
{
    double diameter = 0;
    for (const RocketComponent* const component : components)
    {
        if (const auto* const symmetric = dynamic_cast<const SymmetricComponent*>(component))
        {
            const double d1 = symmetric->getForeRadius() * 2;
            const double d2 = symmetric->getAftRadius() * 2;
            diameter        = MathUtil::max(diameter, d1, d2);
        }
    }
    return diameter;
}

}  // namespace QtRocket::StabilitySupport
