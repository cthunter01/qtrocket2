#include "QtRocket/simulation/extension/example/PrintSimulationProvider.h"

#include <memory>
#include <string>
#include <utility>

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/PrintSimulation.h"

namespace QtRocket
{

PrintSimulationProvider::PrintSimulationProvider(SimulationExtensionOutput output)
  : AbstractSimulationExtensionProvider(
        std::string(PrintSimulation::kId),
        [output = std::move(output)] { return std::make_unique<PrintSimulation>(output); },
        {"Reports", "Print Simulation"})
{
}

}  // namespace QtRocket
