#include "QtRocket/simulation/customexpression/IndexExpression.h"

#include <expected>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "CustomExpressionSupport.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/simulation/customexpression/FlightColumnInterpolator.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"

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

/// The program of @p indexText: Java's IndexExpression constructor calls setExpression(indexText)
/// while its symbol is still "", so every symbol of the document is a variable, with the custom
/// functions (CustomExpression.java:100-108). The text holds no ']', so no sub-expression of its
/// own.
[[nodiscard]] Result<Exp4jCalculable> indexProgram(
    const std::string& indexText, std::span<const FlightDataType* const> documentTypes,
    const Exp4jExpressionBuilder::Options& options)
{
    Exp4jExpressionBuilder builder(indexText);
    for (std::string& symbol : Detail::documentSymbolsExcept(documentTypes, ""))
    {
        builder.withVariable(Exp4jVariable{std::move(symbol)});
    }
    builder.withCustomFunctions(CustomExpressionFunctions::functions());
    builder.withOptions(options);
    return builder.build();
}

}  // namespace

IndexExpression::IndexExpression(std::string name, std::string symbol, std::string indexText,
                                 std::span<const FlightDataType* const> documentTypes,
                                 const Exp4jExpressionBuilder::Options& options)
  : m_name(std::move(name)),
    m_symbol(std::move(symbol)),
    m_indexText(std::move(indexText)),
    m_program(indexProgram(m_indexText, documentTypes, options)),
    // Java: FlightDataType.getType(null, getSymbol(), null) at every evaluation.
    m_type(FlightDataType::findBySymbol(m_symbol)),
    m_time(&FlightDataType::builtin(FlightDataTypeId::TYPE_TIME))
{
}

Result<Exp4jVariable> IndexExpression::evaluate(const CustomExpressionFlight& flight) const
{
    if (!m_program)
    {
        if (Detail::isCaughtBuildFailure(m_program.error()))
        {
            return unknownValue();
        }
        return std::unexpected(m_program.error());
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
    if (data == nullptr || time == nullptr)
    {
        // Java's new LinearInterpolator(time, null) throws a NullPointerException, which fails
        // the simulation (OpenRocket bug 152; CompiledCustomExpression gives NaN).
        return Detail::evaluationFailure("NullPointerException",
                                         "the flight has no column of " + m_symbol);
    }
    const FlightColumnInterpolator interpolator(*time, *data);

    // Evaluate this expression to get the t value
    const Result<Exp4jVariable> index = m_program->calculate(flight.lastValues());
    if (!index)
    {
        if (Detail::isCaughtCalculationFailure(index.error()))
        {
            return unknownValue();
        }
        return std::unexpected(index.error());
    }
    const std::optional<double> value = interpolator.valueAt(index->doubleValue());
    if (!value)
    {
        return time->empty()
                   ? Detail::evaluationFailure("IllegalStateException",
                                               "No points added yet to the interpolator.")
                   : Detail::evaluationFailure("IllegalArgumentException", "fromKey > toKey");
    }
    return Exp4jVariable{m_name, *value};
}

}  // namespace QtRocket
