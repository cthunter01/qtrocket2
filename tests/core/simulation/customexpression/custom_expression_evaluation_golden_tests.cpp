// QtRocket's custom expressions against OpenRocket's (the tables of
// tools/openrocket-expression-parser's part "custom"): the parity cases (CompiledCustomExpression
// on the synthetic flight), the check cases (CustomExpression's checks), the listener cases
// (one postStep() of CustomExpressionSimulationListener) and the replays of the stored flights of
// four examples, row by row. Where a fix of QtRocket changes the answer (OpenRocket bugs 142-147,
// 152 and 156), the case names the fix and an equivalent input whose OpenRocket answer QtRocket's
// must be; the 'hash' cases are where two of OpenRocket's hash() names of sub-expressions are
// equal and QtRocket's $0, $1, ... are not.
//
// Tolerances (plan decision O-M7-10): exact for + - * / % and sqrt (EXACT: bit for bit, NaN as
// any NaN), relative 1e-12 where ^ or a transcendental function is involved (TOLERANCE), the
// check alone for random() (RANDOM). Stored flight data is read exactly, so the replays are no
// fresh flights (the chaotic-flight rule allows comparing them value for value).

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationStatus.h"
#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionSimulationListener.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenExamples.h"
#include "plot/SimulationPlotGoldens.h"
#include "rocket/JavaValueDifferences.h"
#include "simulation/SimulationStatusSupport.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"
#include "simulation/customexpression/CustomExpressionReplayGoldens.h"
#include "simulation/customexpression/CustomExpressionTestSupport.h"

namespace QtRocket::Test
{
namespace
{

/// The relative tolerance of a TOLERANCE comparison (plan decision O-M7-10).
constexpr double kRelativeTolerance = 1e-12;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// Whether the space-separated @p words hold @p word.
[[nodiscard]] bool hasWord(std::string_view words, std::string_view word)
{
    return !words.empty() &&
           std::ranges::any_of(Strings::split(words, ' '),
                               [word](const std::string& w) { return w == word; });
}

/// Whether @p actual is @p expected as @p comparison compares them.
[[nodiscard]] bool matchesJava(CustomExpressionComparison comparison, double expected,
                               double actual)
{
    switch (comparison)
    {
        case CustomExpressionComparison::EXACT:
            return sameDoubleBits(expected, actual);
        case CustomExpressionComparison::TOLERANCE:
            return matchesPinnedValue(expected, actual, kRelativeTolerance);
        case CustomExpressionComparison::RANDOM:
            return true;
    }
    return false;
}

// ---------------------------------------------------------------------------- the parity cases

/// What is wrong with QtRocket's answer to @p c, or "".
[[nodiscard]] std::string parityProblem(const CustomExpressionParityCase&      c,
                                        const FlightDataBranch&                branch,
                                        std::span<const FlightDataType* const> types)
{
    const CustomExpression expression(
        std::string(kCustomExpressionProbeName), std::string(kCustomExpressionProbeSymbol),
        std::string(kCustomExpressionProbeUnit), std::string(c.expression));
    std::string problems;
    if (expression.checkExpression(types) != c.check)
    {
        problems += std::format(" check {} (Java {})", !c.check, c.check);
    }
    const CompiledCustomExpression compiled = CompiledCustomExpression::compile(expression, types);
    // The names differ where the text holds a '$' of its own (QtRocket's get more of them) and
    // where two of OpenRocket's hash() names are equal.
    if (!c.expression.contains('$') && !hasWord(c.differences, "hash") &&
        compiled.substitutedExpression() != c.substituted)
    {
        problems += std::format(" substituted [{}] (Java [{}])", compiled.substitutedExpression(),
                                c.substituted);
    }
    const CustomExpressionFlight flight(branch, kCustomExpressionSyntheticTimeStep);
    const Result<double>         value  = compiled.evaluateValue(flight);
    const double                 actual = compiled.evaluateDouble(flight);
    if (!c.failure.empty())
    {
        // OpenRocket bug 152: Java throws, QtRocket tells that failure apart and gives NaN.
        if (value || !value.error().message.starts_with(std::string(c.failure) + ":"))
        {
            problems += std::format(" not the failure {}: {}", c.failure,
                                    value ? std::format("{}", *value) : value.error().message);
        }
        if (!std::isnan(actual))
        {
            problems += std::format(" {} instead of NaN", actual);
        }
        return problems;
    }
    if (!value)
    {
        problems += " failed: " + value.error().message;
    }
    const bool          fixed    = !c.differences.empty();
    const std::uint64_t expected = fixed ? c.equivalentBits : c.bits;
    if (!matchesJava(c.comparison, std::bit_cast<double>(expected), actual))
    {
        problems += std::format(" {} (Java {}{})", actual, std::bit_cast<double>(expected),
                                fixed ? std::format(" of [{}]", c.equivalent) : "");
    }
    return problems;
}

[[nodiscard]] ::testing::AssertionResult everyParityCaseIsJavas()
{
    const std::shared_ptr<FlightDataBranch>  branch = syntheticFlightBranch();
    const std::vector<const FlightDataType*> types  = newDocumentFlightDataTypes();
    std::string                              failures;
    for (const CustomExpressionParityCase& c : kCustomExpressionParityCases)
    {
        const std::string problem = parityProblem(c, *branch, types);
        if (!problem.empty())
        {
            failures += std::format("[{}]{}\n", c.escaped, problem);
        }
    }
    if (failures.empty())
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << failures;
}

TEST(CompiledCustomExpressionGolden, EveryParityCaseIsJavasOrItsFixedEquivalents)
{
    EXPECT_TRUE(everyParityCaseIsJavas());
}

// A difference is a fix: its input gives another answer in QtRocket than in OpenRocket, or the
// case would not need its equivalent.
TEST(CompiledCustomExpressionGolden, EveryFixedCaseDiffersFromOpenRocketsOwnAnswer)
{
    std::size_t differing = 0;
    std::size_t fixed     = 0;
    for (const CustomExpressionParityCase& c : kCustomExpressionParityCases)
    {
        if (c.differences.empty() || hasWord(c.differences, "hash"))
        {
            continue;
        }
        ++fixed;
        differing += c.bits != c.equivalentBits ? 1 : 0;
    }
    EXPECT_GE(fixed, 30U);
    // A few fixed cases happen to give OpenRocket's value ("mean(h[0:1])+1" adds 1 to the mean
    // either way); most do not.
    EXPECT_GE(differing, fixed / 2);
}

// ------------------------------------------------------------------------------- the check cases

/// What is wrong with QtRocket's checks of @p c in the check cases' document, or "".
[[nodiscard]] std::string checkProblem(const CustomExpressionCheckCase&       c,
                                       std::span<const FlightDataType* const> types)
{
    const CustomExpression expression(std::string(c.name), std::string(c.symbol),
                                      std::string(c.unit), std::string(c.expression));
    const bool             nameFixed = hasWord(c.fixes, "145");
    const bool             symbolFixed =
        hasWord(c.fixes, "144") || hasWord(c.fixes, "146") || hasWord(c.fixes, "147");
    const bool name   = c.checkName && !nameFixed;
    const bool symbol = c.checkSymbol && !symbolFixed;
    // The variables of QtRocket's checkExpression() are the document's symbols but the
    // expression's own (a deviation: Java's adds them all), so an expression that reads a
    // symbol in use that is its own (which 144 refuses) does not check: "h" with the symbol "h".
    const bool  readsItsOwnSymbol = hasWord(c.fixes, "144") && c.expression == c.symbol;
    const bool  expressionChecks  = c.checkExpression && !readsItsOwnSymbol;
    const bool  all               = name && symbol && c.checkUnit && expressionChecks;
    std::string problems;
    const auto  expect = [&problems](std::string_view check, bool expected, bool actual) {
        if (expected != actual)
        {
            problems += std::format(" {} {}", check, actual);
        }
    };
    expect("checkName", name, expression.checkName(types));
    expect("checkSymbol", symbol, expression.checkSymbol(types));
    expect("checkUnit", c.checkUnit, expression.checkUnit());
    expect("checkExpression", expressionChecks, expression.checkExpression(types));
    expect("checkAll", all, expression.checkAll(types));
    return problems;
}

[[nodiscard]] ::testing::AssertionResult everyCheckCaseIsJavas()
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    document->addCustomExpression(
        CustomExpression(std::string(kCustomExpressionCheckDocumentExpression[0]),
                         std::string(kCustomExpressionCheckDocumentExpression[1]),
                         std::string(kCustomExpressionCheckDocumentExpression[2]),
                         std::string(kCustomExpressionCheckDocumentExpression[3])));
    const std::vector<const FlightDataType*> types = document->getFlightDataTypes();
    std::string                              failures;
    for (const CustomExpressionCheckCase& c : kCustomExpressionCheckCases)
    {
        const std::string problem = checkProblem(c, types);
        if (!problem.empty())
        {
            failures += std::format("[{}] [{}] [{}] [{}]:{}\n", c.name, c.symbol, c.unit,
                                    c.expression, problem);
        }
    }
    if (failures.empty())
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << failures;
}

TEST(CustomExpressionChecksGolden, EveryCheckCaseIsJavasOrRefusedByAFix)
{
    EXPECT_TRUE(everyCheckCaseIsJavas());
}

// ---------------------------------------------------------------------------- the listener cases

/// What is wrong with what QtRocket's listener leaves in the synthetic flight for @p c, or "".
[[nodiscard]] std::string listenerProblem(const CustomExpressionListenerCase& c)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    document->addCustomExpression(CustomExpression(std::string(c.name), std::string(c.symbol),
                                                   std::string(c.unit), std::string(c.expression)));
    CustomExpressionSimulationListener      listener(document->getCustomExpressions(),
                                                     document->getFlightDataTypes());
    CustomExpressionTestStatus              status(kCustomExpressionSyntheticTimeStep);
    const std::shared_ptr<FlightDataBranch> branch = syntheticFlightBranch();
    status.status().setFlightDataBranch(branch);
    listener.postStep(status.status());

    std::string                                problems;
    const bool                                 fixed = hasWord(c.differences, "145");
    const std::array<const FlightDataType*, 5> types = syntheticFlightTypes();
    for (std::size_t i = 0; i < types.size(); ++i)
    {
        // OpenRocket bug 145: QtRocket leaves the built-in columns as the equivalent name does.
        const std::uint64_t expected = fixed ? c.equivalentLast.at(i) : c.last.at(i);
        if (!sameDoubleBits(std::bit_cast<double>(expected), branch->getLast(*types.at(i))))
        {
            problems += std::format(" {} is {}", kCustomExpressionSyntheticSymbols.at(i),
                                    branch->getLast(*types.at(i)));
        }
    }
    // OpenRocket bug 152: where Java's postStep() throws before it sets the value, QtRocket sets
    // NaN, a column more; with 145 it sets nothing, as many columns as Java's.
    const std::size_t typeCount = c.failure.empty() ? c.typeCount : c.typeCount + 1;
    if (branch->getTypes().size() != typeCount)
    {
        problems += std::format(" {} types", branch->getTypes().size());
    }
    if (fixed)
    {
        if (listener.storedType(0) != nullptr)
        {
            problems += " stored";
        }
        return problems;
    }
    const double expected            = c.failure.empty() ? std::bit_cast<double>(c.value) : kNaN;
    const FlightDataType* const type = listener.storedType(0);
    if (type == nullptr || !sameDoubleBits(expected, branch->getLast(*type)))
    {
        problems += std::format(" value {}", type == nullptr ? kNaN : branch->getLast(*type));
    }
    return problems;
}

TEST(CustomExpressionSimulationListenerGolden, EveryListenerCaseIsJavasOrItsFixedEquivalents)
{
    for (const CustomExpressionListenerCase& c : kCustomExpressionListenerCases)
    {
        EXPECT_EQ(listenerProblem(c), "") << c.name << " [" << c.expression << "]";
    }
}

// --------------------------------------------------------------------------------- the replays

/// The replay of @p example, or an empty one after a test failure.
[[nodiscard]] CustomExpressionReplay replayOf(std::string_view example)
{
    Result<CustomExpressionReplay> replay = loadCustomExpressionReplay(example);
    if (!replay)
    {
        ADD_FAILURE() << replay.error().toString();
        return {};
    }
    return std::move(*replay);
}

/// What is wrong with the row @p row of a replayed branch, or "".
[[nodiscard]] std::string replayRowProblem(const CustomExpressionReplay&             replay,
                                           const std::vector<double>&                expected,
                                           const FlightDataBranch&                   branch,
                                           const CustomExpressionSimulationListener& listener)
{
    std::string problems;
    if (!sameDoubleBits(expected.front(),
                        branch.getLast(FlightDataType::builtin(FlightDataTypeId::TYPE_TIME))))
    {
        problems += " time";
    }
    for (std::size_t i = 0; i < replay.expressions.size(); ++i)
    {
        const FlightDataType* const type   = listener.storedType(i);
        const double                actual = type == nullptr ? kNaN : branch.getLast(*type);
        if (!matchesJava(replay.expressions[i].comparison, expected.at(i + 1), actual))
        {
            problems += std::format(" {} {} (Java {})", replay.expressions[i].symbol, actual,
                                    expected.at(i + 1));
        }
    }
    return problems;
}

/// What is wrong with QtRocket's replay of the stored branch @p index of @p simulation, or "".
[[nodiscard]] std::string replayBranchProblems(const CustomExpressionReplay& replay,
                                               std::size_t index, OpenRocketDocument& document,
                                               Simulation&                               simulation,
                                               const CustomExpressionSimulationListener& listener)
{
    const FlightDataBranch&             stored   = simulation.getSimulatedData()->getBranch(index);
    const CustomExpressionReplayBranch& expected = replay.branches.at(index);
    const std::vector<const FlightDataType*> types = stored.getTypes();
    if (stored.getLength() != expected.rows.size())
    {
        return std::format("branch {}: {} rows\n", index, stored.getLength());
    }
    const auto conditions = std::make_shared<SimulationConditions>();
    conditions->setSimulation(&simulation);
    SimulationStatus status(
        statusConfiguration(document.getRocket(), simulation.getFlightConfigurationId()),
        conditions);
    const std::shared_ptr<FlightDataBranch> branch = newBranch("replay");
    status.setFlightDataBranch(branch);
    // A listener of the job's own, as a simulation clones its listeners.
    const std::shared_ptr<SimulationListener> clone = listener.clone();
    std::string                               problems;
    for (std::size_t row = 0; row < stored.getLength(); ++row)
    {
        branch->addPoint();
        for (const FlightDataType* const type : types)
        {
            branch->setValue(*type, stored.getByIndex(*type, row).value_or(kNaN));
        }
        clone->postStep(status);
        const std::string problem = replayRowProblem(replay, expected.rows[row], *branch, listener);
        if (!problem.empty())
        {
            problems += std::format("branch {} row {}:{}\n", expected.name, row, problem);
        }
    }
    return problems;
}

/// What is wrong with QtRocket's replay of @p example, or "".
[[nodiscard]] std::string replayProblems(std::string_view example)
{
    const CustomExpressionReplay replay = replayOf(example);
    const GoldenExample*         golden = findGoldenExample(example);
    if (golden == nullptr || replay.branches.empty())
    {
        return std::format("{}: no example or no replay\n", example);
    }
    Result<LoadedDocument> loaded = loadGoldenExample(*golden);
    if (!loaded)
    {
        return std::format("{}: {}\n", example, loaded.error().toString());
    }
    OpenRocketDocument& document = *loaded->document;
    // The replay's expressions added in their order; each knows the symbols of all the others.
    for (const CustomExpressionReplayExpression& e : replay.expressions)
    {
        document.addCustomExpression(CustomExpression(e.name, e.symbol, e.unit, e.expression));
    }
    const CustomExpressionSimulationListener listener(document.getCustomExpressions(),
                                                      document.getFlightDataTypes());
    const std::shared_ptr<Simulation>        simulation = document.getSimulation(replay.simulation);
    if (simulation == nullptr || simulation->getSimulatedData() == nullptr ||
        simulation->getSimulatedData()->getBranchCount() != replay.branches.size())
    {
        return std::format("{}: not the replayed simulation\n", example);
    }
    std::string problems;
    for (std::size_t i = 0; i < replay.branches.size(); ++i)
    {
        problems += replayBranchProblems(replay, i, document, *simulation, listener);
    }
    return problems.empty() ? "" : std::format("{}:\n{}", example, problems);
}

// One test for the four examples: the motor database is read once per process.
TEST(CustomExpressionSimulationListenerGolden, EveryReplayIsJavasRowByRow)
{
    for (const std::string_view example : kCustomExpressionReplayExamples)
    {
        EXPECT_EQ(replayProblems(example), "");
    }
}

}  // namespace
}  // namespace QtRocket::Test
