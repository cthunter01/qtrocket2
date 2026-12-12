#pragma once

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"

namespace QtRocket
{

/// The provider of the CSVSave extension (OpenRocket's
/// simulation/extension/example/CSVSaveProvider): its id is CSVSave::kId, and its menu name
/// {"Reports", "CSV Save"}. Every extension it makes creates its files in the CSV directory of
/// the output the provider was made with (see SimulationExtensionOutput; Java's extension
/// creates them in the current directory of the process).
class CSVSaveProvider final : public AbstractSimulationExtensionProvider
{
public:
    explicit CSVSaveProvider(SimulationExtensionOutput output);
};

}  // namespace QtRocket
