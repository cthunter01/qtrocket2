#pragma once

#include <span>
#include <string>
#include <vector>

#include "QtRocket/simulation/customexpression/IndexExpression.h"
#include "QtRocket/simulation/customexpression/RangeExpression.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"

namespace QtRocket
{

class CustomExpression;
class CustomExpressionFlight;
class FlightDataType;
class SimulationStatus;

/// A custom expression made ready to evaluate (what OpenRocket's CustomExpression.setExpression()
/// prepares and evaluate() and evaluateDouble() compute, CustomExpression.java:90-171 and
/// :380-450), compiled once from a value copy of the expression and of the document's flight
/// data types, and evaluated as often as a simulation needs it: a value that several threads may
/// evaluate at once (each with a flight of its own), as the clones of a
/// CustomExpressionSimulationListener do on their simulations' threads.
///
/// Compiling (compile()), on the thread that owns the document (the index and range expressions
/// look their types up in the process-wide registry of FlightDataType):
/// - The symbols: those of the document's flight data types but the expression's own
///   (getAllSymbols(), in the types' order).
/// - The index expressions, "h[0.5]" (subTimeIndexes()), then the range expressions, "h[0:t]"
///   (subTimeRanges()), are found and replaced by names of their own. A sub-expression is a
///   symbol followed directly by '[' (no space between: "h [0.5]" is none; no word boundary
///   before it: in "Vt[1]" the symbol "t" also stands before "[1]"), at the first position of
///   the text from which one completes, the symbols tried in their order, the next search
///   starting after it, as Java's Matcher.find() of its pattern does. An index is the symbol,
///   '[', text without ':' and ']' ("\[[^:]*?\]"); a range is the symbol, '[', text with a ':'
///   and the first ']', no line terminator (\n, \r, U+0085, U+2028, U+2029) between that text's
///   last ':' and the ']' ("\[[^\]]*:.*?\]"), split at its FIRST ':' into a start and an end.
///   Each match then replaces every occurrence of its text in the expression as it stands
///   (String.replace(): "t[1]+Vt[1]" becomes "$0+V$0", which does not parse, as in OpenRocket);
///   the ranges are found in the text the indexes were replaced in.
/// - The program of what is left is built with the symbols and the sub-expressions' names as
///   variables, the custom functions (CustomExpressionFunctions) and their options.
///
/// Evaluating (evaluateDouble(), Java's evaluateDouble() of evaluate()): the sub-expressions in
/// that order (IndexExpression::evaluate(), RangeExpression::evaluate()), then the program with
/// their values and the last value of every type of the flight by its symbol; the value is the
/// result's double (an array's first sample, a placeholder's NaN), NaN for an infinity. Java's
/// "Unknown" sub-expression leaves its name the placeholder it was built with (NaN).
///
/// OpenRocket bug 152, fixed: every failure gives NaN. Java's evaluate() catches some failures
/// (a text that does not parse, an EmptyStackException of the calculation: NaN) and lets the
/// others through to the simulation, which ends with an internal error ("An exception occurred
/// during the simulation"; the design view's estimate shows N/A): an EmptyStackException of the
/// build ("h)", "1,2"), a ClassCastException ("(h"), a NumberFormatException ("1.5.2"), the
/// NullPointerException of an index of a column the flight lacks ("Cd[0.5]") and an
/// IllegalArgumentException (a symbol named like a function). evaluateValue() tells them apart:
/// a value (NaN where Java catches the failure) or the failure Java throws.
///
/// OpenRocket bug 147, fixed: the symbols are matched literally. Java joins them into a regular
/// expression unquoted, so that a symbol such as "?" or "a+" stops every later expression of the
/// document from being made (PatternSyntaxException) or matches what it does not say.
///
/// OpenRocket bug 150, its core part, fixed by this design: an expression (CustomExpression) and
/// its compiled program are values. Java's clone() of an expression is shallow
/// (CustomExpression.java:525-535): the copy shares the list of sub-expressions, which
/// setExpression() of the original clears (:96), so that an expression the expression builder
/// dialog restores on Cancel evaluates NaN while it holds an index or a range. Here a copy holds
/// sub-expressions of its own, and a compiled program never changes.
///
/// A race of OpenRocket's, fixed by this design (found by reading its code; it has no number):
/// Java's listener shares the document's expression objects with the simulation threads, and
/// rebuilds each from its mutable builder at every step while the expression builder dialog may
/// replace that builder and clear the sub-expressions; here the threads evaluate a compiled copy
/// that nothing changes.
///
/// Deviations:
/// - The sub-expressions are named "$0", "$1", ... in the order they are found (the indexes
///   first), one name for each distinct text, where Java names them hash(), a text of their
///   expression and symbol's hash codes. Where two of Java's names are equal ("h[0:11]" and
///   "h[01:1]"), Java gives both the value of the last; here each has its own. The names get
///   more '$' in front where the expression or a symbol of the document already holds "$" and a
///   digit ("h[0.5]+$0" names h[0.5] "$$0", so that the "$0" of the text is no variable, as in
///   Java), and two digits or more where the expression could have ten sub-expressions or more
///   (so that "$1" followed by a digit of the text is never another name).
/// - The variables: the document's symbols but the expression's own, for the check
///   (CustomExpression::checkExpression()) and for the run alike. Java's checkExpression() adds
///   every symbol of the document, the expression's own too when it is in the document, and the
///   variables of a Java expression are those of its first build (an expression loaded from a
///   file knows only the symbols of the expressions before it).
/// - The sub-expressions are compiled once (Java rebuilds them, and the expression, at every
///   evaluation, from builders that its first build fixed).
/// - The fixes of OpenRocket bugs 142, 143 and 156 (CustomExpressionFunctions::engineOptions()).
/// - A sub-expression whose symbol holds '[' or ':' (only possible from a file) is the symbol
///   itself followed by '['; Java splits the match at its first '[' and ':'.
class CompiledCustomExpression
{
public:
    /// @p expression compiled against @p documentTypes, the flight data types of its document
    /// (OpenRocketDocument::getFlightDataTypes()), on the thread that owns them (see the class
    /// comment). Never fails: an expression that does not build evaluates to NaN.
    [[nodiscard]] static CompiledCustomExpression compile(
        const CustomExpression& expression, std::span<const FlightDataType* const> documentTypes);

    /// The expression with its index and range expressions replaced by their names, the text
    /// the program is built from: "mean($0)+$1" for "mean(h[0:t])+h[0.5]".
    [[nodiscard]] const std::string& substitutedExpression() const noexcept
    {
        return m_substituted;
    }

    /// The index expressions, in the order they were found.
    [[nodiscard]] const std::vector<IndexExpression>& indexExpressions() const noexcept
    {
        return m_indexes;
    }

    /// The range expressions, in the order they were found.
    [[nodiscard]] const std::vector<RangeExpression>& rangeExpressions() const noexcept
    {
        return m_ranges;
    }

    /// The program of substitutedExpression(), or why it does not build: what
    /// CustomExpression::checkExpression() asks after its checks of the text.
    [[nodiscard]] const Result<Exp4jCalculable>& program() const noexcept { return m_program; }

    /// Java's evaluate(status).getDoubleValue() over @p flight: the value (NaN where Java gives
    /// "Unknown" or catches a failure, an infinity as it is), or the failure Java throws (see the
    /// class comment). Thread-safe.
    [[nodiscard]] Result<double> evaluateValue(const CustomExpressionFlight& flight) const;

    /// evaluateDouble() over @p flight: evaluateValue(), NaN for a failure (OpenRocket bug 152)
    /// and for an infinity. Thread-safe.
    [[nodiscard]] double evaluateDouble(const CustomExpressionFlight& flight) const;

    /// evaluateDouble(status): over the flight of @p status (CustomExpressionFlight).
    /// @throws BugError when @p status has no flight data branch
    [[nodiscard]] double evaluateDouble(const SimulationStatus& status) const;

private:
    CompiledCustomExpression(std::string substituted, std::vector<IndexExpression> indexes,
                             std::vector<RangeExpression> ranges, Result<Exp4jCalculable> program);

    std::string                  m_substituted;
    std::vector<IndexExpression> m_indexes;
    std::vector<RangeExpression> m_ranges;
    Result<Exp4jCalculable>      m_program;
};

}  // namespace QtRocket
