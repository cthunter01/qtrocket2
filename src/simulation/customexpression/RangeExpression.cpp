#include "QtRocket/simulation/customexpression/RangeExpression.h"

#include <expected>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CustomExpressionSupport.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/simulation/customexpression/FlightColumnInterpolator.h"
#include "QtRocket/util/ArrayUtils.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{
namespace
{

/// The placeholder Java's evaluate() gives a sub-expression without a value:
/// new Variable("Unknown").
[[nodiscard]] Exp4jVariable unknownValue()
{
    return Exp4jVariable{std::string{CustomExpressionFunctions::kUnknownName}};
}

/// @p text, or @p empty for a blank text (StringUtils.isEmpty()).
[[nodiscard]] std::string orIfEmpty(std::string text, std::string_view empty)
{
    return Strings::isEmpty(text) ? std::string(empty) : std::move(text);
}

/// The program of the start or the end of a range of @p symbol (RangeExpression.setExpressions(),
/// RangeExpression.java:51-59): getAllSymbols() as variables, which leaves out the range's own
/// symbol, and no custom functions.
[[nodiscard]] Result<Exp4jCalculable> boundProgram(
    const std::string& text, std::string_view symbol,
    std::span<const FlightDataType* const> documentTypes,
    const Exp4jExpressionBuilder::Options& options)
{
    Exp4jExpressionBuilder builder(text);
    for (std::string& variable : Detail::documentSymbolsExcept(documentTypes, symbol))
    {
        builder.withVariable(Exp4jVariable{std::move(variable)});
    }
    builder.withOptions(options);
    return builder.build();
}

/// The bound a program calculates: its double, an Unknown (nullopt) where Java catches the
/// failure (EmptyStackException), or the failure.
[[nodiscard]] Result<std::optional<double>> boundOf(const Exp4jCalculable&        program,
                                                    const CustomExpressionFlight& flight)
{
    const Result<Exp4jVariable> bound = program.calculate(flight.lastValues());
    if (!bound)
    {
        if (Detail::isCaughtCalculationFailure(bound.error()))
        {
            return std::optional<double>{};
        }
        return std::unexpected(bound.error());
    }
    return std::optional<double>{bound->doubleValue()};
}

}  // namespace

RangeExpression::RangeExpression(std::string name, std::string symbol, std::string startText,
                                 std::string                            endText,
                                 std::span<const FlightDataType* const> documentTypes,
                                 const Exp4jExpressionBuilder::Options& options)
  : m_name(std::move(name)),
    m_symbol(std::move(symbol)),
    m_startText(orIfEmpty(std::move(startText), "0")),
    m_endText(orIfEmpty(std::move(endText), "t")),
    m_startProgram(boundProgram(m_startText, m_symbol, documentTypes, options)),
    m_endProgram(boundProgram(m_endText, m_symbol, documentTypes, options)),
    // Java: FlightDataType.getType(null, getSymbol(), null) at every evaluation.
    m_type(FlightDataType::findBySymbol(m_symbol)),
    m_time(&FlightDataType::builtin(FlightDataTypeId::TYPE_TIME))
{
}

Result<Exp4jVariable> RangeExpression::evaluate(const CustomExpressionFlight& flight) const
{
    // Both are built before either is looked at; a failure buildExpression() does not catch
    // leaves evaluate().
    for (const Result<Exp4jCalculable>* const program : {&m_startProgram, &m_endProgram})
    {
        if (!*program && !Detail::isCaughtBuildFailure(program->error()))
        {
            return std::unexpected(program->error());
        }
    }
    if (!m_startProgram || !m_endProgram)
    {
        return unknownValue();
    }
    if (m_type == nullptr)
    {
        return Detail::evaluationFailure("IllegalArgumentException",
                                         "no flight data type has the symbol " + m_symbol);
    }

    // From the given datatype, get the time and function values and make an interpolator
    const FlightDataBranch&    branch = flight.branch();
    const std::vector<double>* data   = branch.getView(*m_type);
    const std::vector<double>* time   = branch.getView(*m_time);
    if (data == nullptr || time == nullptr || time->empty())
    {
        return unknownValue();
    }
    const FlightColumnInterpolator interpolator(*time, *data);

    // Evaluate the expression to get the start and end of the range
    const Result<std::optional<double>> start = boundOf(*m_startProgram, flight);
    if (!start)
    {
        return std::unexpected(start.error());
    }
    if (!start->has_value())
    {
        return unknownValue();
    }
    const double startTime = MathUtil::clamp(**start, 0.0, std::numeric_limits<double>::max());
    const Result<std::optional<double>> end = boundOf(*m_endProgram, flight);
    if (!end)
    {
        return std::unexpected(end.error());
    }
    if (!end->has_value())
    {
        return unknownValue();
    }
    const double endTime = MathUtil::clamp(**end, 0.0, time->back());

    // A range that runs backwards selects no data at all.
    if (startTime > endTime)
    {
        return unknownValue();
    }

    // generate an array representing the range
    if (!flight.timeStep())
    {
        // Java: status.getSimulationConditions().getSimulation() is null.
        return Detail::evaluationFailure("NullPointerException",
                                         "the simulation status has no simulation");
    }
    const double              step = *flight.timeStep();
    const std::vector<double> t    = ArrayUtils::range(startTime, endTime, step);
    std::vector<double>       y;
    y.reserve(t.size());
    for (const double tval : t)
    {
        const std::optional<double> value = interpolator.valueAt(tval);
        if (!value)
        {
            return Detail::evaluationFailure("IllegalArgumentException", "fromKey > toKey");
        }
        y.push_back(*value);
    }
    if (y.empty())
    {
        return unknownValue();
    }
    return Exp4jVariable::array(m_name, std::move(y), startTime, step);
}

}  // namespace QtRocket
