#include "QtRocket/simulation/customexpression/CustomExpressionSimulationListener.h"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

/// The type the values of an expression of type @p type are stored as: @p type, or null when it
/// equals a built-in type, whose column the branch would give it (DataBranch keys its columns by
/// FlightDataType::equals()).
[[nodiscard]] const FlightDataType* storedTypeFor(const FlightDataType& type)
{
    for (const FlightDataType* const builtin : FlightDataType::builtinTypes())
    {
        if (builtin->equals(type))
        {
            // OpenRocket bug 145: Java writes the expression's values into the built-in column.
            return nullptr;
        }
    }
    return &type;
}

}  // namespace

CustomExpressionSimulationListener::CustomExpressionSimulationListener(
    std::span<const CustomExpression>      expressions,
    std::span<const FlightDataType* const> documentTypes)
{
    // Java's postStep() asks every expression for getType() after evaluating it, which registers
    // its type; here they are registered before any expression is compiled, so that an index or a
    // range of another expression's symbol finds its type (the document's getFlightDataTypes(),
    // which made documentTypes, registered them already).
    std::vector<const FlightDataType*> types;
    types.reserve(expressions.size());
    for (const CustomExpression& expression : expressions)
    {
        const FlightDataType& type = expression.getType();
        types.push_back(&type);
    }
    auto entries = std::make_shared<std::vector<Entry>>();
    entries->reserve(expressions.size());
    for (std::size_t i = 0; i < expressions.size(); ++i)
    {
        entries->push_back(
            Entry{.expression = CompiledCustomExpression::compile(expressions[i], documentTypes),
                  .storedType = storedTypeFor(*types[i])});
    }
    m_expressions = std::move(entries);
}

void CustomExpressionSimulationListener::postStep(SimulationStatus& status)
{
    if (m_expressions->empty())
    {
        return;
    }
    const std::shared_ptr<FlightDataBranch>& branch = status.getFlightDataBranch();
    if (branch == nullptr)
    {
        bug("The custom expressions are evaluated on a status without a flight data branch");
    }
    // Calculate values for custom expressions
    const std::optional<double> timeStep = CustomExpressionFlight::timeStepOf(status);
    for (const Entry& entry : *m_expressions)
    {
        if (entry.storedType == nullptr)
        {
            continue;
        }
        const double value =
            entry.expression.evaluateDouble(CustomExpressionFlight(*branch, timeStep));
        branch->setValue(*entry.storedType, value);
    }
}

bool CustomExpressionSimulationListener::isSystemListener() const
{
    return true;
}

const CompiledCustomExpression& CustomExpressionSimulationListener::expression(
    std::size_t index) const
{
    QTROCKET_ASSERT(index < m_expressions->size());
    return (*m_expressions)[index].expression;
}

const FlightDataType* CustomExpressionSimulationListener::storedType(std::size_t index) const
{
    QTROCKET_ASSERT(index < m_expressions->size());
    return (*m_expressions)[index].storedType;
}

}  // namespace QtRocket
