#include "QtRocket/optimization/SimulationBasedParameter.h"

#include <exception>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <stop_token>
#include <vector>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

Result<double> SimulationBasedParameter::computeValue(const Simulation&      simulation,
                                                      const std::stop_token& stopToken) const
{
    SimulationRun run(simulation);
    run.run(stopToken, simulationListeners());
    return resultOf(run);
}

std::vector<std::shared_ptr<SimulationListener>> SimulationBasedParameter::simulationListeners()
    const
{
    return {};
}

Result<double> SimulationBasedParameter::resultOf(const SimulationRun& run) const
{
    switch (run.getOutcome())
    {
        case SimulationRun::Outcome::NOT_RUN:
            bug("The flight of the optimization parameter has not run");
        case SimulationRun::Outcome::SUCCEEDED:
        {
            const std::shared_ptr<FlightData>& data = run.getDuplicate().getSimulatedData();
            if (data == nullptr)
            {
                bug("The flight of the optimization parameter has no flight data");
            }
            return getResultValue(*data);
        }
        case SimulationRun::Outcome::CANCELLED:
            // Java: "Simulation cancellation stops the optimization" (an InterruptedException).
            QTROCKET_ASSERT(run.getError().has_value());
            return std::unexpected(*run.getError());
        case SimulationRun::Outcome::FAILED:
            if (run.getCalculationBranchName().has_value())
            {
                // Java: "Calculation errors result in illegal value".
                return std::numeric_limits<double>::quiet_NaN();
            }
            // Java: "Other exceptions fail" (an OptimizationException).
            QTROCKET_ASSERT(run.getError().has_value());
            return std::unexpected(*run.getError());
        case SimulationRun::Outcome::EXCEPTION:
            std::rethrow_exception(run.getException());
    }
    QTROCKET_UNREACHABLE();
}

}  // namespace QtRocket
