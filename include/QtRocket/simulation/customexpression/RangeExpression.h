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

/// The values of a flight data type over a span of time, "h[0:t]" in a custom expression
/// (OpenRocket's simulation/customexpression/RangeExpression): compiled as a part of a
/// CompiledCustomExpression, which names it ($0, $1, ...) in its own program and hands its
/// value, an array, to functions such as mean() and trapz().
///
/// An empty start (blank, as StringUtils.isEmpty() tests it) is "0", an empty end "t"
/// (RangeExpression.java:30-46). Each is built with the symbols of the document's flight data
/// types but the range's own symbol as variables (Java builds them once its symbol is set, and
/// getAllSymbols() leaves that out: in "h[0:h/10]" the end does not parse) and without the
/// custom functions.
///
/// An evaluation (RangeExpression.evaluate(), RangeExpression.java:62-132), with the last
/// values of the flight's types: the start, clamped to [0, Double.MAX_VALUE], and the end,
/// clamped to [0, the flight's last time]; the samples of ArrayUtils::range(start, end, the
/// time step option of the flight's simulation), each the column of the type whose symbol the
/// expression names interpolated over the flight's time (FlightColumnInterpolator); the value is
/// the array of those samples, with the start and the step.
///
/// What evaluate() gives, as Java's evaluate() does: that array, named name(); the placeholder
/// "Unknown" (CustomExpressionFunctions::kUnknownName) when the start or the end does not parse
/// (buildExpression() catches UnparsableExpressionException and UnknownFunctionException), the
/// branch has no column of the type or no time or no rows, a calculation runs out of values
/// (EmptyStackException), the start lies after the end, or there is no sample; and a failure
/// (Error) wherever Java throws past evaluate(): another failure of a build or a calculation, no
/// type of the symbol (an IllegalArgumentException), no simulation and so no time step (a
/// NullPointerException), an interpolation that throws. A failure makes the whole expression NaN
/// (OpenRocket bug 152, CompiledCustomExpression).
///
/// Deviations: the type, and the time's, are looked up when the expression is compiled (Java's
/// at every evaluation), so that nothing reads the process-wide registry of FlightDataType on a
/// simulation's thread; the expression has no hash(), its name is given; and a range of more
/// than ArrayUtils::kMaxRangeSize samples has none, and so is "Unknown" (Java runs out of
/// memory).
class RangeExpression
{
public:
    /// The sub-expression @p symbol[@p startText:@p endText] of a custom expression of a document
    /// whose flight data types are @p documentTypes, named @p name in the expression's program,
    /// built with @p options. Looks up the type registered for @p symbol
    /// (FlightDataType::findBySymbol()): call it on the thread that owns the document.
    RangeExpression(std::string name, std::string symbol, std::string startText,
                    std::string endText, std::span<const FlightDataType* const> documentTypes,
                    const Exp4jExpressionBuilder::Options& options =
                        CustomExpressionFunctions::engineOptions());

    /// The name of the expression's value in the program it is a part of.
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }

    /// The symbol of the flight data type it reads.
    [[nodiscard]] const std::string& symbol() const noexcept { return m_symbol; }

    /// The texts of the start and the end, "0" and "t" for empty ones.
    [[nodiscard]] const std::string& startText() const noexcept { return m_startText; }
    [[nodiscard]] const std::string& endText() const noexcept { return m_endText; }

    /// The programs of the start and the end, or why they do not build.
    [[nodiscard]] const Result<Exp4jCalculable>& startProgram() const noexcept
    {
        return m_startProgram;
    }
    [[nodiscard]] const Result<Exp4jCalculable>& endProgram() const noexcept
    {
        return m_endProgram;
    }

    /// The type registered for the symbol when the expression was compiled, or null.
    [[nodiscard]] const FlightDataType* type() const noexcept { return m_type; }

    /// evaluate(status) (see the class comment). Thread-safe: several threads may evaluate one
    /// expression at once, each with a flight of its own.
    [[nodiscard]] Result<Exp4jVariable> evaluate(const CustomExpressionFlight& flight) const;

private:
    std::string             m_name;
    std::string             m_symbol;
    std::string             m_startText;
    std::string             m_endText;
    Result<Exp4jCalculable> m_startProgram;
    Result<Exp4jCalculable> m_endProgram;
    const FlightDataType*   m_type{nullptr};
    /// The built-in time type, looked up with m_type, so that evaluate() reads no registry.
    const FlightDataType* m_time{nullptr};
};

}  // namespace QtRocket
