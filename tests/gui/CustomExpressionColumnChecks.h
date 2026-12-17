#pragma once

// What the GUI's tests of runs with custom expressions share (util/SimulationBatch, the run
// dialog's runs; figure/BackgroundSimulation, the design view's estimate): an expression of the
// altitude, and the check of its column in a fresh flight against the flight's own altitude, row
// by row (a fresh flight at 0.05 s is chaotic: no value of it is pinned).

#include <string>

#include "QtRocket/simulation/customexpression/CustomExpression.h"

namespace QtRocket
{
class FlightData;
class FlightDataType;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A custom expression of the altitude: named @p name, of the symbol @p symbol, in "m", "h". Give
/// each test a name and a symbol of its own: the expression's type is registered in the
/// process-wide registry of FlightDataType (CustomExpression::getType(), which a run's listener
/// calls).
[[nodiscard]] CustomExpression altitudeExpression(const std::string& name,
                                                  const std::string& symbol);

/// What is wrong with the column of @p type in @p data, the values a run's listener of an
/// altitudeExpression() of type @p type set: "" when every branch of @p data has the column,
/// every value set in it (the listener sets each step's row; the rows of the events stay NaN) is
/// the altitude of its row, to the last bit, and more than half of each branch's rows are set;
/// else what is wrong, with the branch and the row.
[[nodiscard]] std::string altitudeExpressionProblem(const FlightData&     data,
                                                    const FlightDataType& type);

}  // namespace QtRocket::Gui::Test
