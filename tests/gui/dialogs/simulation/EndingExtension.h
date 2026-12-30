#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <utility>

#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/exception/SimulationCancelledException.h"
#include "QtRocket/simulation/exception/SimulationException.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui::Test
{

/// How an EndingExtension ends a trajectory.
enum class Ending
{
    FAILURE,  ///< a SimulationException: the trajectory's failure
    CANCEL,   ///< a SimulationCancelledException of its own
    BUG,      ///< a BugError: a defect of the extension
};

/// An extension of the tests, safe for an analysis, that ends the trajectory of its initialization
/// number @p failingCall (counted over its clones: 1 is the first trajectory run) as @p ending
/// says, with @p message. The tests' executor runs the trajectories in their order (the nominal
/// one first), so 2 is run 1.
class EndingExtension final : public AbstractSimulationExtension
{
public:
    EndingExtension(int failingCall, Ending ending, std::string message)
      : AbstractSimulationExtension("test.EndingExtension", "Ending extension"),
        m_failingCall(failingCall),
        m_ending(ending),
        m_message(std::move(message))
    {
    }

    [[nodiscard]] bool isMonteCarloSafe() const override { return true; }

    void initialize(SimulationConditions& /*conditions*/) override
    {
        if (m_calls->fetch_add(1) + 1 != m_failingCall)
        {
            return;
        }
        switch (m_ending)
        {
            case Ending::FAILURE:
                throw SimulationException(m_message);
            case Ending::CANCEL:
                throw SimulationCancelledException(m_message);
            case Ending::BUG:
                bug(m_message);
        }
    }

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override
    {
        return std::make_unique<EndingExtension>(*this);
    }

private:
    std::shared_ptr<std::atomic<int>> m_calls = std::make_shared<std::atomic<int>>(0);
    int                               m_failingCall;
    Ending                            m_ending;
    std::string                       m_message;
};

}  // namespace QtRocket::Gui::Test
