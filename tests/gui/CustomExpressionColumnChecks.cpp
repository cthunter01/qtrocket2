#include "CustomExpressionColumnChecks.h"

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// altitudeExpressionProblem() of the branch @p index of a flight, @p branch.
[[nodiscard]] std::string branchProblem(const FlightDataBranch& branch, std::size_t index,
                                        const FlightDataType& type)
{
    const std::string                where = "branch " + std::to_string(index);
    const std::vector<double>* const altitude =
        branch.getView(FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE));
    const std::vector<double>* const values = branch.getView(type);
    if (altitude == nullptr || values == nullptr)
    {
        return where + ": no column";
    }
    if (values->size() != altitude->size())
    {
        return where + ": " + std::to_string(values->size()) + " values in " +
               std::to_string(altitude->size()) + " rows";
    }
    std::size_t set = 0;
    for (std::size_t row = 0; row < altitude->size(); ++row)
    {
        if (std::isnan((*values)[row]))
        {
            continue;
        }
        ++set;
        if ((*values)[row] != (*altitude)[row])
        {
            return where + ", row " + std::to_string(row) + ": " + std::to_string((*values)[row]) +
                   " where the altitude is " + std::to_string((*altitude)[row]);
        }
    }
    if (set <= altitude->size() / 2)
    {
        return where + ": " + std::to_string(set) + " of " + std::to_string(altitude->size()) +
               " rows set";
    }
    return {};
}

}  // namespace

CustomExpression altitudeExpression(const std::string& name, const std::string& symbol)
{
    return {name, symbol, "m", "h"};
}

std::string altitudeExpressionProblem(const FlightData& data, const FlightDataType& type)
{
    if (data.getBranchCount() == 0)
    {
        return "no branch";
    }
    for (std::size_t index = 0; index < data.getBranchCount(); ++index)
    {
        if (std::string problem = branchProblem(data.getBranch(index), index, type);
            !problem.empty())
        {
            return problem;
        }
    }
    return {};
}

}  // namespace QtRocket::Gui::Test
