#include "QtRocket/simulation/extension/example/DampingMoment.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"

namespace QtRocket
{

DampingMoment::DampingMoment() : AbstractSimulationExtension(std::string(kId)) { }

bool DampingMoment::isMonteCarloSafe() const
{
    return true;
}

std::vector<const FlightDataType*> DampingMoment::getFlightDataTypes() const
{
    // Report the type so older documents that enable this extension still "see" the same
    // output.
    return {&FlightDataType::builtin(FlightDataTypeId::TYPE_DAMPING_MOMENT_COEFF)};
}

void DampingMoment::initialize(SimulationConditions& /*conditions*/)
{
    // No-op: Cdm is now computed as a built-in flight data output.
}

std::string DampingMoment::getName() const
{
    return "Damping moment coefficient (Cdm) (built-in)";
}

std::optional<std::string> DampingMoment::getDescription() const
{
    return "Deprecated simulation extension: Cdm is now computed as a built-in flight data type.";
}

std::unique_ptr<SimulationExtension> DampingMoment::clone() const
{
    return std::make_unique<DampingMoment>(*this);
}

}  // namespace QtRocket
