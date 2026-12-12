#include "QtRocket/simulation/extension/example/DampingMomentProvider.h"

#include <memory>
#include <string>

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"
#include "QtRocket/simulation/extension/example/DampingMoment.h"

namespace QtRocket
{

DampingMomentProvider::DampingMomentProvider()
  : AbstractSimulationExtensionProvider(
        std::string(DampingMoment::kId), [] { return std::make_unique<DampingMoment>(); },
        {"Deprecated", "Damping moment coefficient (Cdm) (built-in)"})
{
}

}  // namespace QtRocket
