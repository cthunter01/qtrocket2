#include "QtRocket/simulation/extension/example/PrintSimulation.h"

#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// Java's "%.3f" (Locale.ENGLISH, as System.out.printf() writes in OpenRocket's locale).
[[nodiscard]] std::string fixed3(double value)
{
    return Strings::formatFixed(value, 3);
}

/// The last value of the built-in type @p id in @p branch, NaN without one (Java: getLast()).
[[nodiscard]] double lastValue(const FlightDataBranch& branch, FlightDataTypeId id)
{
    return branch.getLast(FlightDataType::builtin(id));
}

/// Java's PrintSimulation.PrintSimulationListener.
class PrintSimulationListener final : public CloneableSimulationListener<PrintSimulationListener>
{
public:
    explicit PrintSimulationListener(SimulationExtensionOutput output) : m_output(std::move(output))
    {
    }

    [[nodiscard]] bool handleFlightEvent(SimulationStatus&  status,
                                         const FlightEvent& event) override
    {
        m_output.printLine(std::format("*** handleEvent *** {} position={} velocity={}",
                                       event.toString(), status.getRocketPosition().toString(),
                                       status.getRocketVelocity().toString()));
        return true;
    }

    void postStep(SimulationStatus& status) override
    {
        const std::shared_ptr<FlightDataBranch>& dataBranch = status.getFlightDataBranch();
        if (dataBranch == nullptr)
        {
            bug("The simulation status has no flight data branch");
        }
        m_output.printLine(std::format(
            "*** stepTaken *** time={} position={} velocity={}={}",
            fixed3(status.getSimulationTime()), status.getRocketPosition().toString(),
            status.getRocketVelocity().toString(), fixed3(status.getRocketVelocity().length())));
        m_output.printLine(
            std::format("                  thrust={}N drag=={}N mass={}kg accZ={}m/s2 acc={}m/s2",
                        fixed3(lastValue(*dataBranch, FlightDataTypeId::TYPE_THRUST_FORCE)),
                        fixed3(lastValue(*dataBranch, FlightDataTypeId::TYPE_DRAG_FORCE)),
                        fixed3(lastValue(*dataBranch, FlightDataTypeId::TYPE_MASS)),
                        fixed3(lastValue(*dataBranch, FlightDataTypeId::TYPE_ACCELERATION_Z)),
                        fixed3(lastValue(*dataBranch, FlightDataTypeId::TYPE_ACCELERATION_TOTAL))));
    }

private:
    SimulationExtensionOutput m_output;
};

}  // namespace

PrintSimulation::PrintSimulation(SimulationExtensionOutput output)
  : AbstractSimulationExtension(std::string(kId)), m_output(std::move(output))
{
}

void PrintSimulation::initialize(SimulationConditions& conditions)
{
    conditions.getSimulationListenerList().push_back(
        std::make_shared<PrintSimulationListener>(m_output));
}

std::string PrintSimulation::getName() const
{
    return "Print Simulation Values";
}

std::optional<std::string> PrintSimulation::getDescription() const
{
    return "Print summary of simulation progress to standard output after every step";
}

std::unique_ptr<SimulationExtension> PrintSimulation::clone() const
{
    return std::make_unique<PrintSimulation>(*this);
}

}  // namespace QtRocket
