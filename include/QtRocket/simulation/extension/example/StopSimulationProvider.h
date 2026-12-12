#pragma once

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

namespace QtRocket
{

/// The provider of the StopSimulation extension (OpenRocket's
/// simulation/extension/example/StopSimulationProvider): its id is StopSimulation::kId, and its
/// menu name {"Simulation Conditions", "Stop Simulation"}. Every extension it makes prints to the
/// output the provider was made with (see SimulationExtensionOutput; Java's injector makes an
/// extension that prints to the standard output).
class StopSimulationProvider final : public AbstractSimulationExtensionProvider
{
public:
    explicit StopSimulationProvider(SimulationExtensionOutput output);
};

}  // namespace QtRocket
