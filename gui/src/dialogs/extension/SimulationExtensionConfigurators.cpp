#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfigurators.h"

#include <memory>
#include <utility>
#include <vector>

#include "QtRocket/gui/dialogs/extension/AirStartConfigurator.h"
#include "QtRocket/gui/dialogs/extension/RollControlConfigurator.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfigurator.h"
#include "QtRocket/gui/dialogs/extension/StopSimulationConfigurator.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"

namespace QtRocket::Gui
{

std::vector<std::unique_ptr<SimulationExtensionConfigurator>>
SimulationExtensionConfigurators::all()
{
    std::vector<std::unique_ptr<SimulationExtensionConfigurator>> configurators;
    configurators.push_back(std::make_unique<AirStartConfigurator>());
    configurators.push_back(std::make_unique<RollControlConfigurator>());
    configurators.push_back(std::make_unique<StopSimulationConfigurator>());
    return configurators;
}

std::unique_ptr<SimulationExtensionConfigurator> SimulationExtensionConfigurators::find(
    const SimulationExtension& extension)
{
    std::vector<std::unique_ptr<SimulationExtensionConfigurator>> configurators = all();
    for (std::unique_ptr<SimulationExtensionConfigurator>& configurator : configurators)
    {
        if (configurator->supports(extension))
        {
            return std::move(configurator);
        }
    }
    return nullptr;
}

}  // namespace QtRocket::Gui
