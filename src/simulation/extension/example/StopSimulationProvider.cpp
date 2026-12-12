#include "QtRocket/simulation/extension/example/StopSimulationProvider.h"

#include <memory>
#include <string>
#include <utility>

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/StopSimulation.h"

namespace QtRocket
{

StopSimulationProvider::StopSimulationProvider(SimulationExtensionOutput output)
  : AbstractSimulationExtensionProvider(
        std::string(StopSimulation::kId),
        [output = std::move(output)] { return std::make_unique<StopSimulation>(output); },
        {"Simulation Conditions", "Stop Simulation"})
{
}

}  // namespace QtRocket
