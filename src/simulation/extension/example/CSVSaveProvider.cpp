#include "QtRocket/simulation/extension/example/CSVSaveProvider.h"

#include <memory>
#include <string>
#include <utility>

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/extension/example/CSVSave.h"

namespace QtRocket
{

CSVSaveProvider::CSVSaveProvider(SimulationExtensionOutput output)
  : AbstractSimulationExtensionProvider(
        std::string(CSVSave::kId),
        [output = std::move(output)] { return std::make_unique<CSVSave>(output); },
        {"Reports", "CSV Save"})
{
}

}  // namespace QtRocket
