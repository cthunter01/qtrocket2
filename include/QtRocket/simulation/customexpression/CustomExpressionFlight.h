#pragma once

#include <optional>
#include <span>
#include <vector>

#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket
{

class FlightDataBranch;
class SimulationStatus;

/// What a custom expression reads of a flight while it is evaluated, as OpenRocket's
/// CustomExpression, IndexExpression and RangeExpression read it from the simulation status:
/// - the flight data branch (status.getFlightDataBranch()), whose columns the index and range
///   expressions interpolate;
/// - the last value of every type of the branch, named by the type's symbol, in the order of
///   the branch's getTypes() (Java's loop of calc.setVariable(new Variable(type.getSymbol(),
///   dataBranch.getLast(type))) over them: of two types of one symbol the later one's value
///   counts, as setVariable() replaces);
/// - the time step option of the simulation of the status's conditions
///   (status.getSimulationConditions().getSimulation().getOptions().getTimeStep(),
///   RangeExpression.java:115), at which a range samples: the option, not the step the
///   simulation takes. Without a simulation there is none, and a range expression fails (Java:
///   a NullPointerException).
///
/// An addition: the values are taken once for an evaluation of an expression (Java takes them
/// again for each of its parts, which read the same branch). The branch must outlive this
/// object and must not change while it is used.
class CustomExpressionFlight
{
public:
    /// The flight of @p status (see the class comment).
    /// @throws BugError when @p status has no flight data branch (Java: a NullPointerException)
    explicit CustomExpressionFlight(const SimulationStatus& status);

    /// The flight of @p branch, whose ranges sample at @p timeStep (none: they fail).
    CustomExpressionFlight(const FlightDataBranch& branch, std::optional<double> timeStep);

    [[nodiscard]] const FlightDataBranch& branch() const noexcept { return *m_branch; }

    /// The last value of every type of the branch, named by its symbol (see the class comment);
    /// none for a branch without rows.
    [[nodiscard]] std::span<const Exp4jVariable> lastValues() const noexcept
    {
        return m_lastValues;
    }

    /// The time step option at which a range samples, if the status's conditions have a
    /// simulation.
    [[nodiscard]] std::optional<double> timeStep() const noexcept { return m_timeStep; }

    /// The time step option of the simulation of @p status's conditions, if they have one.
    [[nodiscard]] static std::optional<double> timeStepOf(const SimulationStatus& status);

private:
    const FlightDataBranch*    m_branch;
    std::vector<Exp4jVariable> m_lastValues;
    std::optional<double>      m_timeStep;
};

}  // namespace QtRocket
