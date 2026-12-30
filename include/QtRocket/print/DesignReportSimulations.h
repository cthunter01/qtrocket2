#pragma once

#include <memory>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"

namespace QtRocket
{

/// Which flight data the design report prints for a flight configuration, and what is to be done
/// with a simulation before a report is made (OpenRocket's DesignReport.findSimulation() and
/// getSimulations(), DesignReport.java:602-683).
///
/// The report itself flies nothing and changes no simulation: it prints the data the document
/// holds (flightDataOf()). Whoever makes a report for the user decides first, simulation by
/// simulation, what OpenRocket's "run out-of-date simulations" does (updateActionOf()), runs
/// what is to be run and then makes the report, telling it that the simulations were updated
/// (ReportInputs::simulationsUpdated): the ones that are left out then print nothing.
class DesignReportSimulations
{
public:
    DesignReportSimulations() = delete;

    /// What DesignReport.getSimulations() does with a simulation of a status when the report is
    /// to run the simulations that are out of date.
    enum class UpdateAction
    {
        /// Its data is printed as it is (LOADED, UPTODATE, EXTERNAL).
        USE,
        /// It is run first (NOT_SIMULATED, OUTDATED): the simulation itself, or with OpenRocket's
        /// updateExistingSimulations off a copy of it, which the document never gets.
        RUN,
        /// A copy of it is run, whatever updateExistingSimulations says (ABORTED, the switch's
        /// default branch): the document keeps the aborted run.
        RUN_COPY,
        /// It is left out, and so is its data (CANT_RUN: no motors), by flightDataOf() when it is
        /// told that the simulations were updated.
        SKIP,
    };

    /// The action for a simulation whose status is @p status (the switch of getSimulations(),
    /// DesignReport.java:642-667).
    ///
    /// Java's result holds the simulations that are used first and the ones that were run after
    /// them (:669-680), each group in the document's order, and findSimulation() takes the first
    /// of a configuration in that list: a simulation that is used wins over one that was run,
    /// whichever comes first in the document.
    [[nodiscard]] static UpdateAction updateActionOf(Simulation::Status status) noexcept;

    /// updateActionOf() of the status @p simulation has stored (Simulation::getStoredStatus()):
    /// a const simulation's status cannot be worked out anew. A caller that holds the simulation
    /// itself asks with its getStatus().
    [[nodiscard]] static UpdateAction updateActionOf(const Simulation& simulation) noexcept;

    /// The flight data the report prints for the flight configuration @p fcid of @p document:
    /// the simulated data of the first simulation of that configuration (Simulation::getId()),
    /// in the document's order, that has data; null when there is none.
    ///
    /// With @p simulationsUpdated the caller has brought the simulations up to date for this
    /// report, OpenRocket's runOutOfDateSimulations: a simulation whose action is
    /// UpdateAction::SKIP is passed over, so that the data it had before its configuration lost its
    /// motors is not printed (DesignReport.java:640-643: such a simulation is in no list that
    /// findSimulation() looks through). Its stored status decides, as printing works none out: the
    /// caller has asked every simulation for its getStatus() before, which stores it. Without
    /// @p simulationsUpdated such data is printed, as OpenRocket prints it then.
    ///
    /// OpenRocket bug 237: The first simulation of a configuration is taken even when it has no
    /// data. OpenRocket's findSimulation() stops at the first simulation of the configuration and
    /// returns its data, none when that simulation has none, although a later one has.
    [[nodiscard]] static std::shared_ptr<const FlightData> flightDataOf(
        const OpenRocketDocument& document, const FlightConfigurationId& fcid,
        bool simulationsUpdated = false);
};

}  // namespace QtRocket
