#include "QtRocket/simulation/extension/example/StopSimulation.h"

#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "QtRocket/simulation/EventQueue.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtensionOutput.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// Java's System.nanoTime(): a wall clock in nanoseconds from some fixed point.
[[nodiscard]] std::int64_t nanoTime()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

/// Java's StopSimulation.StopSimulationListener, with the settings of the extension as they
/// were when it was made (see the class comment of StopSimulation). The state is Java's:
/// primitive fields, which every clone gets a copy of.
class StopSimulationListener final : public CloneableSimulationListener<StopSimulationListener>
{
public:
    explicit StopSimulationListener(const StopSimulation& extension)
      : m_output(extension.getOutput()),
        m_reportRate(extension.getReportRate()),
        m_stopStep(extension.getStopStep()),
        m_stopTime(extension.getStopTime())
    {
    }

    [[nodiscard]] bool handleFlightEvent(SimulationStatus& /*status*/,
                                         const FlightEvent& event) override
    {
        if (event.getType() == FlightEvent::Type::LAUNCH)
        {
            m_output.printLine("Simulation starting.");
            m_time      = nanoTime();
            m_startTime = nanoTime();
        }

        return true;
    }

    void postStep(SimulationStatus& status) override
    {
        m_step++;
        // OpenRocket bug 138: Java computes step % reportRate, which a report rate of 0 ends the
        // run with (an ArithmeticException; undefined in C++), and reports every |rate| steps
        // with negative timings for a negative one. A report rate of 0 or below never reports.
        if (m_reportRate > 0 && (m_step % m_reportRate) == 0)
        {
            const std::int64_t t = nanoTime();

            m_output.printLine(
                std::format("Step {:4}, time={}, took {} us/step (avg. {} us/step)", m_step,
                            Strings::formatFixed(status.getSimulationTime(), 3),
                            (t - m_time) / 1000 / m_reportRate, (t - m_startTime) / 1000 / m_step));
            m_time = t;
        }
        if (status.getSimulationTime() >= static_cast<double>(m_stopTime) || m_step >= m_stopStep)
        {
            m_output.printLine(std::format("Stopping simulation, step={} time={}", m_step,
                                           Strings::formatFixed(status.getSimulationTime(), 3)));
            status.getEventQueue().add(
                FlightEvent(FlightEvent::Type::SIMULATION_END, status.getSimulationTime()));
        }
    }

private:
    SimulationExtensionOutput m_output;
    int                       m_reportRate;
    int                       m_stopStep;
    int                       m_stopTime;

    int m_step{0};

    std::int64_t m_startTime{-1};
    std::int64_t m_time{-1};
};

}  // namespace

StopSimulation::StopSimulation(SimulationExtensionOutput output)
  : AbstractSimulationExtension(std::string(kId)), m_output(std::move(output))
{
}

void StopSimulation::initialize(SimulationConditions& conditions)
{
    conditions.getSimulationListenerList().push_back(
        std::make_shared<StopSimulationListener>(*this));
}

std::string StopSimulation::getName() const
{
    return "Stop Simulation";
}

std::optional<std::string> StopSimulation::getDescription() const
{
    return "Stop simulafter at a configurable simulation time or step count";
}

std::unique_ptr<SimulationExtension> StopSimulation::clone() const
{
    return std::make_unique<StopSimulation>(*this);
}

int StopSimulation::getReportRate() const
{
    return m_config.getInt("reportRate", 500);
}

void StopSimulation::setReportRate(int reportRate)
{
    m_config.put("reportRate", reportRate);
    fireChangeEvent();
}

int StopSimulation::getStopStep() const
{
    return m_config.getInt("stopStep", 5000);
}

void StopSimulation::setStopStep(int stopStep)
{
    m_config.put("stopStep", stopStep);
    fireChangeEvent();
}

int StopSimulation::getStopTime() const
{
    return m_config.getInt("stopTime", 10);
}

void StopSimulation::setStopTime(int stopTime)
{
    m_config.put("stopTime", stopTime);
    fireChangeEvent();
}

}  // namespace QtRocket
