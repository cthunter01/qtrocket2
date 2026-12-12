#pragma once

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

namespace QtRocket
{

/// The provider of the PrintSimulation extension (OpenRocket's
/// simulation/extension/example/PrintSimulationProvider): its id is PrintSimulation::kId, and
/// its menu name {"Reports", "Print Simulation"}. Every extension it makes prints to the output
/// the provider was made with (see SimulationExtensionOutput; Java's injector makes an extension
/// that prints to the standard output).
class PrintSimulationProvider final : public AbstractSimulationExtensionProvider
{
public:
    explicit PrintSimulationProvider(SimulationExtensionOutput output);
};

}  // namespace QtRocket
