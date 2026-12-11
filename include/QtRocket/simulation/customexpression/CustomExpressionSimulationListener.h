#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/listeners/CloneableSimulationListener.h"

namespace QtRocket
{

class CustomExpression;
class FlightDataType;
class SimulationStatus;

/// The simulation listener that stores the values of a document's custom expressions during a
/// flight (OpenRocket's simulation/customexpression/CustomExpressionSimulationListener): after
/// every step (postStep(), CustomExpressionSimulationListener.java:24-36) each expression, in
/// the order of the list, is evaluated (CompiledCustomExpression::evaluateDouble()) and its value
/// set as the last value of its type in the status's flight data branch. A system listener.
///
/// The step has stored its row before postStep(), so the expression's column there is NaN until
/// it is set: an expression that reads the symbol of a later one reads NaN, one that reads an
/// earlier one this step's value.
///
/// Threads (CLAUDE.md, plan 14.2): the constructor runs on the thread that owns the document. It
/// takes value copies of the expressions, registers their types (CustomExpression::getType(),
/// which may replace a type of the process-wide registry of FlightDataType) and compiles them
/// there, looking every type up then. A simulation's thread then only evaluates: the compiled
/// expressions are shared by the listener's clones through a std::shared_ptr to const, and
/// nothing on that thread touches the registry, the document or the expressions. Give each job
/// a listener of its own (a clone: SimulationRunner refuses a listener of a live job).
///
/// OpenRocket bug 145, fixed here for expressions from a file: an expression whose type equals a
/// built-in one (FlightDataType::equals(): the names, ignoring case) is not written at all, where
/// Java's DataBranch.setValue() writes its values into the built-in column (an expression named
/// "Altitude" with h*2 doubles the reported apogee). CustomExpression::checkName() refuses such a
/// name in the dialog.
///
/// Deviations: Java's constructor copies the list but shares the expressions with the document
/// (List.copyOf()), so that a change made in the expression builder during a run reaches the
/// run, racing with it; here the listener keeps what it was given (see
/// CompiledCustomExpression's class comment). A failure of an expression gives NaN (OpenRocket
/// bug 152), where Java's postStep() throws and ends the simulation with an internal error.
class CustomExpressionSimulationListener final
  : public CloneableSimulationListener<CustomExpressionSimulationListener>
{
public:
    /// A listener of copies of @p expressions (Java: List.copyOf()), compiled against
    /// @p documentTypes, the flight data types of their document
    /// (OpenRocketDocument::getFlightDataTypes()). Call it on the thread that owns the document
    /// (see the class comment).
    CustomExpressionSimulationListener(std::span<const CustomExpression>      expressions,
                                       std::span<const FlightDataType* const> documentTypes);

    /// Evaluates every expression and stores its value (see the class comment).
    /// @throws BugError when @p status has no flight data branch (Java: NullPointerException)
    void postStep(SimulationStatus& status) override;

    /// Always true.
    [[nodiscard]] bool isSystemListener() const override;

    /// The number of expressions.
    [[nodiscard]] std::size_t size() const noexcept { return m_expressions->size(); }

    /// The compiled expression @p index.
    /// @throws BugError when @p index is not below size()
    [[nodiscard]] const CompiledCustomExpression& expression(std::size_t index) const;

    /// The type the values of the expression @p index are stored as, or null where they are not
    /// stored (its type equals a built-in one: OpenRocket bug 145).
    /// @throws BugError when @p index is not below size()
    [[nodiscard]] const FlightDataType* storedType(std::size_t index) const;

private:
    /// A compiled expression and the type its values are stored as (null: not stored).
    struct Entry
    {
        CompiledCustomExpression expression;
        const FlightDataType*    storedType{nullptr};
    };

    std::shared_ptr<const std::vector<Entry>> m_expressions;
};

}  // namespace QtRocket
