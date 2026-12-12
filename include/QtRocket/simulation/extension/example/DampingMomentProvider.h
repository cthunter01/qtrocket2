#pragma once

#include "QtRocket/simulation/extension/AbstractSimulationExtensionProvider.h"

namespace QtRocket
{

/// Deprecated provider kept for backwards compatibility with saved simulation extension ids
/// (OpenRocket's simulation/extension/example/DampingMomentProvider, @Deprecated): its id is
/// DampingMoment::kId, and its menu name {"Deprecated", "Damping moment coefficient (Cdm)
/// (built-in)"}.
class DampingMomentProvider final : public AbstractSimulationExtensionProvider
{
public:
    DampingMomentProvider();
};

}  // namespace QtRocket
