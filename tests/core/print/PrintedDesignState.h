#pragma once

// What printing must leave of a design as it was (the reports read the design and change nothing;
// OpenRocket's design report leaves every simulation out of date and the active stages reset):
// shared by the tests of the design report, the parts detail and the plan.

#include <algorithm>
#include <cstddef>
#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket::Test
{

/// Counts the change events of a design: its rocket's and its document's.
class DesignChangeCounter
{
public:
    explicit DesignChangeCounter(OpenRocketDocument& document)
      : m_rocket(document.getRocket().addComponentChangeListener(
            [this](const ComponentChangeEvent&) { ++m_count; })),
        m_document(
            document.documentChanged().connect([this](const DocumentChangeEvent&) { ++m_count; }))
    {
    }

    DesignChangeCounter(const DesignChangeCounter&)            = delete;
    DesignChangeCounter& operator=(const DesignChangeCounter&) = delete;
    DesignChangeCounter(DesignChangeCounter&&)                 = delete;
    DesignChangeCounter& operator=(DesignChangeCounter&&)      = delete;
    ~DesignChangeCounter()                                     = default;

    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    /// Declared before the connections, which are so disconnected before it goes.
    int                                                  m_count{0};
    ComponentChangeSignal::ScopedConnection              m_rocket;
    Signal<const DocumentChangeEvent&>::ScopedConnection m_document;
};

/// The statuses of the simulations of @p document as they are stored
/// (Simulation::getStoredStatus()), which changes nothing.
[[nodiscard]] inline std::vector<Simulation::Status> storedStatusesOf(
    const OpenRocketDocument& document)
{
    std::vector<Simulation::Status> statuses;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        statuses.push_back(simulation->getStoredStatus());
    }
    return statuses;
}

/// The stages of @p configuration that are active.
[[nodiscard]] inline std::vector<bool> activeStagesOf(const FlightConfiguration& configuration)
{
    std::vector<bool> active;
    active.reserve(static_cast<std::size_t>(configuration.getStageCount()));
    for (int stage = 0; stage < configuration.getStageCount(); ++stage)
    {
        active.push_back(configuration.isStageActive(stage));
    }
    return active;
}

/// What a print must leave as it is: the statuses the simulations have stored, the active stages
/// of the selected configuration and of every other, the rocket's modification ids and whether
/// the document is saved. Making it changes nothing of the design.
struct PrintedDesignState
{
    std::vector<Simulation::Status> storedStatuses;
    std::vector<std::vector<bool>>  activeStages;
    ModId                           modId;
    ModId                           functionalModId;
    bool                            saved{false};

    [[nodiscard]] bool operator==(const PrintedDesignState&) const = default;
};

[[nodiscard]] inline PrintedDesignState printedDesignStateOf(const OpenRocketDocument& document)
{
    const Rocket&      rocket = document.getRocket();
    PrintedDesignState state{.storedStatuses  = storedStatusesOf(document),
                             .activeStages    = {activeStagesOf(rocket.getSelectedConfiguration())},
                             .modId           = rocket.getModId(),
                             .functionalModId = rocket.getFunctionalModId(),
                             .saved           = document.isSaved()};
    for (const auto& fcid : rocket.getIds())
    {
        state.activeStages.push_back(activeStagesOf(rocket.getFlightConfiguration(fcid)));
    }
    return state;
}

/// Success when @p print, which prints @p document and gives a Result, fires no change event of
/// the rocket or of the document and leaves the design's PrintedDesignState as it was.
template <typename Print>
[[nodiscard]] ::testing::AssertionResult leavesTheDesignAsItWas(OpenRocketDocument& document,
                                                                const Print&        print)
{
    const PrintedDesignState  before = printedDesignStateOf(document);
    const DesignChangeCounter changes(document);
    const auto                printed = print();
    if (!printed.has_value())
    {
        return ::testing::AssertionFailure() << printed.error().toString();
    }
    if (changes.count() != 0)
    {
        return ::testing::AssertionFailure() << changes.count() << " change events";
    }
    const PrintedDesignState after = printedDesignStateOf(document);
    if (after.storedStatuses != before.storedStatuses)
    {
        return ::testing::AssertionFailure() << "the simulations' stored statuses changed";
    }
    if (after != before)
    {
        return ::testing::AssertionFailure()
               << "the active stages, the modification ids or the saved state changed";
    }
    return ::testing::AssertionSuccess();
}

/// Overrides the mass of the first part of @p document's first stage, so that a simulation whose
/// data was up to date is out of date once its status is worked out, and not before.
inline void editAPart(OpenRocketDocument& document)
{
    RocketComponent& part = document.getRocket().getChild(0).getChild(0);
    part.setMassOverridden(true);
}

/// True when at least one of the simulations of @p document has stored that its data is up to
/// date (LOADED, UPTODATE or EXTERNAL) and is found OUTDATED once its status is worked out: a
/// design in which a call of Simulation::getStatus() leaves a trace. Works the statuses out: a
/// test asks last.
[[nodiscard]] inline bool storesAnOldStatus(const OpenRocketDocument& document)
{
    return std::ranges::any_of(
        document.getSimulations(), [](const std::shared_ptr<Simulation>& simulation) {
            const Simulation::Status stored = simulation->getStoredStatus();
            const Simulation::Status found  = simulation->getStatus();
            return stored != Simulation::Status::OUTDATED && found == Simulation::Status::OUTDATED;
        });
}

}  // namespace QtRocket::Test
