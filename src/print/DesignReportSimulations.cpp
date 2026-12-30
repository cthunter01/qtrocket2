#include "QtRocket/print/DesignReportSimulations.h"

#include <memory>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"

namespace QtRocket
{

DesignReportSimulations::UpdateAction DesignReportSimulations::updateActionOf(
    Simulation::Status status) noexcept
{
    switch (status)
    {
        case Simulation::Status::CANT_RUN:
            // "Simulation ... has no motors, skipping"
            return UpdateAction::SKIP;
        case Simulation::Status::LOADED:
        case Simulation::Status::UPTODATE:
        case Simulation::Status::EXTERNAL:
            return UpdateAction::USE;
        case Simulation::Status::NOT_SIMULATED:
        case Simulation::Status::OUTDATED:
            return UpdateAction::RUN;
        case Simulation::Status::ABORTED:
            break;
    }
    // Java's default branch, the aborted run's: run it again, and always as a copy.
    return UpdateAction::RUN_COPY;
}

DesignReportSimulations::UpdateAction DesignReportSimulations::updateActionOf(
    const Simulation& simulation) noexcept
{
    return updateActionOf(simulation.getStoredStatus());
}

std::shared_ptr<const FlightData> DesignReportSimulations::flightDataOf(
    const OpenRocketDocument& document, const FlightConfigurationId& fcid, bool simulationsUpdated)
{
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        const Simulation& candidate = *simulation;
        if (simulationsUpdated && updateActionOf(candidate) == UpdateAction::SKIP)
        {
            // "Continue so we don't simulate": it is in neither of Java's lists.
            continue;
        }
        if (candidate.getId() == fcid && candidate.getSimulatedData() != nullptr)
        {
            return candidate.getSimulatedData();
        }
    }
    return nullptr;
}

}  // namespace QtRocket
