#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"

namespace QtRocket
{

class FlightDataType;
class SimulationConditions;

/// Deprecated simulation extension kept for backwards compatibility (OpenRocket's
/// simulation/extension/example/DampingMoment, @Deprecated). The damping moment coefficient
/// (Cdm) is now computed and stored by default by the core simulation
/// (FlightDataTypeId::TYPE_DAMPING_MOMENT_COEFF, AbstractSimulationStepper), so the extension does
/// nothing: initialize() adds no listener and changes no condition, and a flight with it is the
/// flight without it. It has no configuration of its own (a .ork file's entries are kept as they
/// are, see AbstractSimulationExtension).
///
/// It is safe in a Monte Carlo analysis (isMonteCarloSafe(), as in Java), and it reports the
/// built-in type, so that older documents that enable it still "see" the same output.
///
/// Deviation: the constructor is public (Java: the provider's injector makes the extension).
class DampingMoment final : public AbstractSimulationExtension
{
public:
    /// OpenRocket's class name: the id a .ork file names the extension by.
    static constexpr std::string_view kId =
        "info.openrocket.core.simulation.extension.example.DampingMoment";

    /// An extension with an empty configuration.
    DampingMoment();

    /// True: the extension does nothing.
    [[nodiscard]] bool isMonteCarloSafe() const override;

    /// The built-in damping moment coefficient (FlightDataTypeId::TYPE_DAMPING_MOMENT_COEFF),
    /// as Java's List.of(FlightDataType.TYPE_DAMPING_MOMENT_COEFF).
    [[nodiscard]] std::vector<const FlightDataType*> getFlightDataTypes() const override;

    /// Nothing: Cdm is now computed as a built-in flight data output.
    void initialize(SimulationConditions& conditions) override;

    /// "Damping moment coefficient (Cdm) (built-in)".
    [[nodiscard]] std::string getName() const override;

    /// "Deprecated simulation extension: Cdm is now computed as a built-in flight data type."
    [[nodiscard]] std::optional<std::string> getDescription() const override;

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override;
};

}  // namespace QtRocket
