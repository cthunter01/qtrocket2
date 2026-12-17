#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"

namespace QtRocket
{

/// The inputs and the terminal outputs of one trajectory of a landing-dispersion (Monte Carlo)
/// analysis (OpenRocket's simulation/montecarlo/MonteCarloRunResult, a record): the sample it
/// was flown with, the landing points of its landing bodies, the simulation aborts of its bodies,
/// the results of every flight data branch, the flight's maximum altitude and flight time
/// (FlightData::getMaxAltitude() and getFlightTime(), NaN without flight data), and the
/// trajectory's failure: nullopt when its simulation succeeded (an aborted flight included: its
/// aborts are body failures), else the description of the simulation error (Java: the
/// SimulationException's message), which applies to every body of the trajectory.
/// MonteCarloTrajectory::extractRunResult() makes one from a finished trajectory; the flight
/// data itself is not kept.
///
/// An immutable value of the trajectory's own: the lookups by a body or branch id give pointers
/// into it (null for Java's null), valid while it lives.
///
/// Deviations from OpenRocket: no record equality (nothing compares run results; Java's would
/// compare the samples by identity); the lookups take a std::string_view.
class MonteCarloRunResult
{
public:
    /// The result of the trajectory flown with @p sample (see the class comment for the rest).
    MonteCarloRunResult(MonteCarloSample sample, std::vector<LandingPoint> landingPoints,
                        std::vector<LandingBodyFailure>     bodyFailures,
                        std::vector<MonteCarloBranchResult> branchResults, double maximumAltitude,
                        double flightTime, std::optional<std::string> failureMessage);

    /// The same without branch results (Java's second constructor).
    MonteCarloRunResult(MonteCarloSample sample, std::vector<LandingPoint> landingPoints,
                        std::vector<LandingBodyFailure> bodyFailures, double maximumAltitude,
                        double flightTime, std::optional<std::string> failureMessage);

    /// The same without body failures and branch results (Java's third constructor).
    MonteCarloRunResult(MonteCarloSample sample, std::vector<LandingPoint> landingPoints,
                        double maximumAltitude, double flightTime,
                        std::optional<std::string> failureMessage);

    /// The sample the trajectory was flown with (run 0 for the nominal trajectory).
    [[nodiscard]] const MonteCarloSample& sample() const noexcept { return m_sample; }

    /// The landing points of the bodies that landed, in the order of their branches.
    [[nodiscard]] const std::vector<LandingPoint>& landingPoints() const noexcept
    {
        return m_landingPoints;
    }

    /// The simulation aborts of the bodies, in the order of their branches.
    [[nodiscard]] const std::vector<LandingBodyFailure>& bodyFailures() const noexcept
    {
        return m_bodyFailures;
    }

    /// The results of every flight data branch, in their order.
    [[nodiscard]] const std::vector<MonteCarloBranchResult>& branchResults() const noexcept
    {
        return m_branchResults;
    }

    /// The flight's maximum altitude, m; NaN without flight data.
    [[nodiscard]] double maximumAltitude() const noexcept { return m_maximumAltitude; }

    /// The flight's flight time, s; NaN without flight data.
    [[nodiscard]] double flightTime() const noexcept { return m_flightTime; }

    /// The trajectory's failure (see the class comment); nullopt when it succeeded.
    [[nodiscard]] const std::optional<std::string>& failureMessage() const noexcept
    {
        return m_failureMessage;
    }

    /// The result of the branch @p branchId; null when the trajectory has none.
    [[nodiscard]] const MonteCarloBranchResult* getBranchResult(std::string_view branchId) const;

    /// The landing point of the body @p bodyId; null when it has none in this trajectory.
    [[nodiscard]] const LandingPoint* getLandingPoint(std::string_view bodyId) const;

    /// The landing point of the branch @p branchIndex of this trajectory's flight data; null when
    /// it has none. Prefer getLandingPoint(bodyId) when correlating separate runs (the branch
    /// indices of a body can differ between trajectories).
    [[nodiscard]] const LandingPoint* getLandingPoint(int branchIndex) const;

    /// Whether the branch @p branchIndex has a landing point (getLandingPoint(int)).
    [[nodiscard]] bool hasLandingPoint(int branchIndex) const;

    /// Whether the body @p bodyId has a landing point (getLandingPoint(bodyId)).
    [[nodiscard]] bool hasLandingPoint(std::string_view bodyId) const;

    /// The simulation abort of the body @p bodyId; null when it had none.
    [[nodiscard]] const LandingBodyFailure* getBodyFailure(std::string_view bodyId) const;

    /// The failure that applies to the body @p bodyId: the trajectory's failure, else the body's
    /// abort (getBodyFailure()); nullopt when neither is there.
    [[nodiscard]] std::optional<std::string> getFailureMessage(std::string_view bodyId) const;

    /// The branch index of the body @p bodyId in this trajectory: its landing point's, else its
    /// abort's; -1 when it has neither.
    [[nodiscard]] int getBranchIndex(std::string_view bodyId) const;

private:
    MonteCarloSample                    m_sample;
    std::vector<LandingPoint>           m_landingPoints;
    std::vector<LandingBodyFailure>     m_bodyFailures;
    std::vector<MonteCarloBranchResult> m_branchResults;
    double                              m_maximumAltitude;
    double                              m_flightTime;
    std::optional<std::string>          m_failureMessage;
};

}  // namespace QtRocket
