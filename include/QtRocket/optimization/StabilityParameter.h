#pragma once

#include <stop_token>
#include <string>
#include <string_view>

#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class Simulation;

/// An optimizable parameter that needs no flight: the stability margin of the simulation's flight
/// configuration, absolute or relative (OpenRocket's
/// optimization/rocketoptimization/parameters/StabilityParameter).
///
/// computeValue(): the x of the worst CP (a new BarrowmanCalculator's getWorstCP() at the Mach
/// number given to the constructor, no angle of attack and no roll rate) less the x of the launch
/// CG (MassCalculator::calculateLaunch(), "the worst case CM"), each NaN when its weight is not
/// above 1e-6; absolute, that in metres; relative, that divided by the largest diameter (twice the
/// fore or aft radius) of the symmetric components among the configuration's active instances
/// (FlightConfiguration::getActiveInstances(): StabilityDomain takes getActiveComponents()
/// instead, as in Java). It never fails and ignores the stop token.
///
/// getName(): "Stability" followed by " (" and the default unit of getUnitGroup() at the time of
/// the call and ")": "Stability (cal)" relative, "Stability (cm)" absolute with the default length
/// unit cm (getNameSuffix() is " (cm)").
///
/// Deviation from OpenRocket: Java reads the Mach number from the application's preferences at
/// every computation; here the constructor takes it (Preferences::getDefaultMach(), read by the
/// caller), as the core's other analyses do.
class StabilityParameter final : public OptimizableParameter
{
public:
    /// The absolute stability (UnitGroupId::LENGTH) when @p absolute, else the relative one
    /// (UnitGroupId::STABILITY_CALIBERS), at the Mach number @p mach.
    StabilityParameter(bool absolute, double mach);

    /// Whether the stability is absolute (in metres) rather than in calibers.
    [[nodiscard]] bool isAbsolute() const noexcept { return m_absolute; }

    /// The Mach number of the CP.
    [[nodiscard]] double getMach() const noexcept { return m_mach; }

    /// See the class comment.
    [[nodiscard]] std::string getName() const override;

    /// "StabilityParameter.name".
    [[nodiscard]] std::string_view getNameKey() const override;

    /// " (" and the default unit of getUnitGroup() and ")".
    [[nodiscard]] std::string getNameSuffix() const override;

    /// See the class comment.
    [[nodiscard]] Result<double> computeValue(const Simulation&      simulation,
                                              const std::stop_token& stopToken) const override;

    /// UnitGroupId::LENGTH when absolute, else UnitGroupId::STABILITY_CALIBERS.
    [[nodiscard]] UnitGroupId getUnitGroup() const override;

private:
    bool   m_absolute;
    double m_mach;
};

}  // namespace QtRocket
