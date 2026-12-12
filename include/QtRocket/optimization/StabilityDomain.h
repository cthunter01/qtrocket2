#pragma once

#include "QtRocket/optimization/SimulationDomain.h"

namespace QtRocket
{

class Simulation;

/// The simulation domain of the simulations whose stability lies within limits (OpenRocket's
/// optimization/rocketoptimization/domains/StabilityDomain): the optimization dialog's "Required
/// stability" (a minimum and a maximum, each absolute in metres or relative in calibers, NaN for
/// no limit).
///
/// getDistanceToDomain(), in Java's order:
/// - the absolute stability margin of the simulation's flight configuration: the x of the worst CP
///   (a new BarrowmanCalculator's getWorstCP() at the Mach number given to the constructor, no
///   angle of attack and no roll rate) less the x of the launch CG (MassCalculator::
///   calculateLaunch()), each NaN when its weight is not above 1e-6;
/// - the relative one: that divided by the largest diameter (twice the fore or aft radius) of the
///   symmetric components among FlightConfiguration::getActiveComponents() (StabilityParameter
///   takes the active instances instead, as in Java);
/// - the reference: the absolute margin in UnitGroupId::LENGTH when both limits are absolute, else
///   the relative one in UnitGroupId::STABILITY_CALIBERS (a Value in the group's default unit);
/// - the minimum less the margin (absolute or relative as the minimum is) when that is positive,
///   else the margin less the maximum when that is positive, else 0; each with the reference. A
///   NaN limit gives a NaN difference, which is not positive: no limit.
///
/// Deviation from OpenRocket: Java reads the Mach number from the application's preferences at
/// every computation; here the constructor takes it (Preferences::getDefaultMach(), read by the
/// caller), as the core's other analyses do.
class StabilityDomain final : public SimulationDomain
{
public:
    /// The domain from @p minimum (NaN: none; in metres when @p minAbsolute, else in calibers) to
    /// @p maximum (likewise with @p maxAbsolute), at the Mach number @p mach.
    StabilityDomain(double minimum, bool minAbsolute, double maximum, bool maxAbsolute,
                    double mach);

    [[nodiscard]] double getMinimum() const noexcept { return m_minimum; }
    [[nodiscard]] bool   isMinAbsolute() const noexcept { return m_minAbsolute; }
    [[nodiscard]] double getMaximum() const noexcept { return m_maximum; }
    [[nodiscard]] bool   isMaxAbsolute() const noexcept { return m_maxAbsolute; }
    [[nodiscard]] double getMach() const noexcept { return m_mach; }

    /// See the class comment.
    [[nodiscard]] Distance getDistanceToDomain(const Simulation& simulation) const override;

private:
    double m_minimum;
    bool   m_minAbsolute;
    double m_maximum;
    bool   m_maxAbsolute;
    double m_mach;
};

}  // namespace QtRocket
