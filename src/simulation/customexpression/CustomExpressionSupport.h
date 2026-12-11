#pragma once

// What the parts of a custom expression share (internal to simulation/customexpression): which
// of the engine's failures OpenRocket's custom expressions catch, the symbols they build with,
// and the failures of their own.

#include <expected>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Detail
{

/// Whether OpenRocket's buildExpression() catches the build failure @p error (and gives null,
/// an expression without a value): UnknownFunctionException and UnparsableExpressionException
/// (CustomExpression.java:399-413). Every other failure (IllegalArgumentException,
/// EmptyStackException, NumberFormatException, StringIndexOutOfBoundsException, and QtRocket's
/// own BracketDepthLimit) passes it, which OpenRocket bug 152 turns into NaN.
[[nodiscard]] inline bool isCaughtBuildFailure(const Error& error) noexcept
{
    return error.message.starts_with("UnparsableExpressionException") ||
           error.message.starts_with("UnknownFunctionException");
}

/// Whether OpenRocket's evaluate() catches the calculation failure @p error: the
/// EmptyStackException of an operator or a function without enough values
/// (CustomExpression.java:442-447, IndexExpression.java:61, RangeExpression.java:104).
[[nodiscard]] inline bool isCaughtCalculationFailure(const Error& error) noexcept
{
    return error.message.starts_with("EmptyStackException");
}

/// CustomExpression.getAllSymbols() of an expression whose symbol is @p excluded in a document
/// whose flight data types are @p documentTypes: the symbol of every type, in their order, but
/// those equal to @p excluded.
[[nodiscard]] inline std::vector<std::string> documentSymbolsExcept(
    std::span<const FlightDataType* const> documentTypes, std::string_view excluded)
{
    std::vector<std::string> symbols;
    symbols.reserve(documentTypes.size());
    for (const FlightDataType* const type : documentTypes)
    {
        if (type->getSymbol() != excluded)
        {
            symbols.push_back(type->getSymbol());
        }
    }
    return symbols;
}

/// A failure of an evaluation where OpenRocket throws an exception of its own (not the engine's):
/// "<the exception's simple name>: <cause>".
[[nodiscard]] inline std::unexpected<Error> evaluationFailure(
    std::string_view exception, std::string_view cause,
    std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::INVALID_ARGUMENT, std::string(exception) + ": " + std::string(cause),
                where);
}

}  // namespace QtRocket::Detail
