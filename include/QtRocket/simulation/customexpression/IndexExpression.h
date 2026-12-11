#pragma once

#include <span>
#include <string>

#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"

namespace QtRocket
{

class CustomExpressionFlight;
class FlightDataType;

/// A value of a flight data type at a time a formula gives, "h[t-0.5]" in a custom expression
/// (OpenRocket's simulation/customexpression/IndexExpression): compiled as a part of a
/// CompiledCustomExpression, which names it ($0, $1, ...) in its own program.
///
/// The index text ("t-0.5") is built with every symbol of the document's flight data types as a
/// variable (Java builds it while its own symbol is still "", so none is left out) and the
/// custom functions (CustomExpressionFunctions). At an evaluation (IndexExpression.evaluate(),
/// IndexExpression.java:31-67) it is calculated with the last values of the flight's types; the
/// value is the column of the type whose symbol the expression names, interpolated over the
/// flight's time at that index (FlightColumnInterpolator: held at the first and the last value
/// outside the flight, the last value for NaN).
///
/// What evaluate() gives, as Java's evaluate() does: the value as a double named name(); the
/// placeholder "Unknown" (CustomExpressionFunctions::kUnknownName) when the index text does not
/// parse (Java: buildExpression() catches UnparsableExpressionException and
/// UnknownFunctionException) or its calculation runs out of values (EmptyStackException); and a
/// failure (Error) wherever Java throws past evaluate(): another failure of the build or of the
/// calculation, no type of the symbol (FlightDataType.getType(null, symbol, null): an
/// IllegalArgumentException), no column of it or of the time in the branch (the
/// NullPointerException of OpenRocket bug 152), an interpolation that throws. A failure makes the
/// whole expression NaN (CompiledCustomExpression).
///
/// Deviations: the type, and the time's, are looked up when the expression is compiled (on the
/// thread that compiles it), Java's at every evaluation, so that nothing reads the process-wide
/// registry of FlightDataType on a simulation's thread; and the expression has no hash(), its
/// name is given.
class IndexExpression
{
public:
    /// The sub-expression @p symbol[@p indexText] of a custom expression of a document whose
    /// flight data types are @p documentTypes, named @p name in the expression's program, built
    /// with @p options. Looks up the type registered for @p symbol
    /// (FlightDataType::findBySymbol()): call it on the thread that owns the document.
    IndexExpression(std::string name, std::string symbol, std::string indexText,
                    std::span<const FlightDataType* const> documentTypes,
                    const Exp4jExpressionBuilder::Options& options =
                        CustomExpressionFunctions::engineOptions());

    /// The name of the expression's value in the program it is a part of.
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }

    /// The symbol of the flight data type it reads.
    [[nodiscard]] const std::string& symbol() const noexcept { return m_symbol; }

    /// The text of the index, as written between the brackets.
    [[nodiscard]] const std::string& indexText() const noexcept { return m_indexText; }

    /// The program of the index, or why it does not build.
    [[nodiscard]] const Result<Exp4jCalculable>& program() const noexcept { return m_program; }

    /// The type registered for the symbol when the expression was compiled, or null.
    [[nodiscard]] const FlightDataType* type() const noexcept { return m_type; }

    /// evaluate(status) (see the class comment). Thread-safe: several threads may evaluate one
    /// expression at once, each with a flight of its own.
    [[nodiscard]] Result<Exp4jVariable> evaluate(const CustomExpressionFlight& flight) const;

private:
    std::string             m_name;
    std::string             m_symbol;
    std::string             m_indexText;
    Result<Exp4jCalculable> m_program;
    const FlightDataType*   m_type{nullptr};
    /// The built-in time type, looked up with m_type, so that evaluate() reads no registry.
    const FlightDataType* m_time{nullptr};
};

}  // namespace QtRocket
