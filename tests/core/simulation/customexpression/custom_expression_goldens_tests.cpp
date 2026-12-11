// The custom-expression goldens of tools/openrocket-expression-parser (its part "custom"): the
// parity table of CustomExpressionParityCases.h and the replays of stored flights that
// CustomExpressionReplayGoldens.h reads, checked for what the tests that compare QtRocket's custom
// expressions with them rely on: every case and example is there, the tables are consistent in
// themselves, the synthetic flight is the one their comment describes, and each replay holds the
// rows of the stored flight QtRocket loads from its example, time for time. The comparisons of
// QtRocket's evaluation with these tables are the tests of simulation/customexpression.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenExamples.h"
#include "simulation/customexpression/CustomExpressionParityCases.h"
#include "simulation/customexpression/CustomExpressionReplayGoldens.h"

namespace QtRocket::Test
{
namespace
{

// The sizes of the tables: a table that lost or gained cases is regenerated with its inputs.
constexpr std::size_t kParityCaseCount   = 319;
constexpr std::size_t kCheckCaseCount    = 82;
constexpr std::size_t kListenerCaseCount = 10;
constexpr std::size_t kReplayExpressions = 12;

/// The exceptions OpenRocket's evaluation throws (OpenRocket bug 152: QtRocket gives NaN).
constexpr std::array<std::string_view, 5> kJavaFailures{
    "EmptyStackException", "ClassCastException", "NumberFormatException", "NullPointerException",
    "IllegalArgumentException"};

/// The words of @p text separated by single spaces ("" has none).
[[nodiscard]] std::vector<std::string> wordsOf(std::string_view text)
{
    if (text.empty())
    {
        return {};
    }
    return Strings::split(text, ' ');
}

/// Whether every word of @p text is one of @p allowed.
[[nodiscard]] bool wordsAreAmong(std::string_view                        text,
                                 std::initializer_list<std::string_view> allowed)
{
    for (const std::string& word : wordsOf(text))
    {
        bool found = false;
        for (const std::string_view a : allowed)
        {
            found = found || word == a;
        }
        if (!found)
        {
            return false;
        }
    }
    return true;
}

/// The UTF-16 code units of an input as custom-expression-inputs.txt escapes it (\t, \n, \r, a
/// doubled backslash and \uXXXX), or nullopt for a malformed escape.
[[nodiscard]] std::optional<std::u16string> unescapedInput(std::string_view escaped)
{
    std::u16string out;
    for (std::size_t i = 0; i < escaped.size(); ++i)
    {
        if (escaped[i] != '\\')
        {
            out += static_cast<char16_t>(static_cast<unsigned char>(escaped[i]));
            continue;
        }
        if (i + 1 >= escaped.size())
        {
            return std::nullopt;
        }
        const char e = escaped[++i];
        switch (e)
        {
            case 't':
                out += u'\t';
                break;
            case 'n':
                out += u'\n';
                break;
            case 'r':
                out += u'\r';
                break;
            case '\\':
                out += u'\\';
                break;
            case 'u':
            {
                if (i + 4 >= escaped.size())
                {
                    return std::nullopt;
                }
                const std::string hex{escaped.substr(i + 1, 4)};
                out += static_cast<char16_t>(std::strtoul(hex.c_str(), nullptr, 16));
                i += 4;
                break;
            }
            default:
                return std::nullopt;
        }
    }
    return out;
}

/// The bits of the last row of the synthetic flight.
[[nodiscard]] const std::array<std::uint64_t, 5>& syntheticLastRow()
{
    return kCustomExpressionSyntheticFlight.back();
}

[[nodiscard]] ::testing::AssertionResult syntheticFlightIsTheFormula()
{
    for (std::size_t row = 0; row < kCustomExpressionSyntheticFlight.size(); ++row)
    {
        // In Java's arithmetic: i is an int.
        const int                   i = static_cast<int>(row);
        const std::array<double, 5> values{i * 0.05, (3 * i) + (0.25 * i * i), 0.1 - (0.001 * i),
                                           static_cast<double>(i - 5),
                                           static_cast<double>(std::abs(i - 5) + 1)};
        for (std::size_t column = 0; column < values.size(); ++column)
        {
            if (std::bit_cast<std::uint64_t>(values.at(column)) !=
                kCustomExpressionSyntheticFlight.at(row).at(column))
            {
                return ::testing::AssertionFailure()
                       << "row " << row << " column "
                       << kCustomExpressionSyntheticSymbols.at(column);
            }
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult parityCasesAreDistinctAndEscapedFaithfully()
{
    std::set<std::string_view> seen;
    for (const auto& c : kCustomExpressionParityCases)
    {
        if (!seen.insert(c.expression).second)
        {
            return ::testing::AssertionFailure() << "twice: [" << c.escaped << "]";
        }
        if (unescapedInput(c.escaped) != Strings::toUtf16(c.expression))
        {
            return ::testing::AssertionFailure() << "escaped otherwise: [" << c.escaped << "]";
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult parityFailuresAreJavasExceptions()
{
    for (const auto& c : kCustomExpressionParityCases)
    {
        bool known = c.failure.empty();
        for (const std::string_view failure : kJavaFailures)
        {
            known = known || c.failure == failure;
        }
        const bool noValue =
            !c.failure.empty() || c.comparison == CustomExpressionComparison::RANDOM;
        if (!known || (noValue && c.bits != 0))
        {
            return ::testing::AssertionFailure() << "[" << c.escaped << "] failure " << c.failure;
        }
        if ((c.comparison == CustomExpressionComparison::RANDOM) !=
            (c.expression.contains("random") && c.expression != "random(0)"))
        {
            return ::testing::AssertionFailure() << "[" << c.escaped << "] RANDOM is for random()";
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult parityDifferencesHaveAnEquivalent()
{
    for (const auto& c : kCustomExpressionParityCases)
    {
        if (!wordsAreAmong(c.differences, {"142", "143", "156", "hash"}) ||
            c.differences.empty() != c.equivalent.empty() ||
            (!c.equivalent.empty() && c.equivalent == c.expression) ||
            (c.equivalent.empty() && c.equivalentBits != 0))
        {
            return ::testing::AssertionFailure()
                   << "[" << c.escaped << "] differences [" << c.differences << "] equivalent ["
                   << c.equivalent << "]";
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult checkCasesAreConsistent()
{
    for (const auto& c : kCustomExpressionCheckCases)
    {
        const bool all     = c.checkName && c.checkSymbol && c.checkUnit && c.checkExpression;
        bool       fixable = wordsAreAmong(c.fixes, {"144", "145", "146", "147"});
        for (const std::string& fix : wordsOf(c.fixes))
        {
            // A fix refuses only what OpenRocket accepts: the name for 145, else the symbol.
            fixable = fixable && (fix == "145" ? c.checkName : c.checkSymbol);
        }
        if (c.checkAll != all || !fixable)
        {
            return ::testing::AssertionFailure()
                   << "[" << c.name << "] [" << c.symbol << "] [" << c.expression << "]";
        }
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult listenerCasesAreConsistent()
{
    for (const auto& c : kCustomExpressionListenerCases)
    {
        const bool differs = !c.differences.empty();
        // Without a difference the listener leaves the built-in columns as they are; with 145
        // OpenRocket writes into one, and the equivalent leaves them.
        const bool consistent =
            wordsAreAmong(c.differences, {"145"}) && differs != c.equivalentName.empty() &&
            (differs ? c.last != syntheticLastRow() && c.equivalentLast == syntheticLastRow()
                     : c.last == syntheticLastRow());
        if (!consistent)
        {
            return ::testing::AssertionFailure() << "[" << c.name << "] [" << c.expression << "]";
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(CustomExpressionParityGolden, TheTablesHaveEveryCase)
{
    EXPECT_EQ(kCustomExpressionParityCases.size(), kParityCaseCount);
    EXPECT_EQ(kCustomExpressionCheckCases.size(), kCheckCaseCount);
    EXPECT_EQ(kCustomExpressionListenerCases.size(), kListenerCaseCount);
    EXPECT_EQ(kCustomExpressionSyntheticSymbols,
              (std::array<std::string_view, 5>{"t", "h", "m", "Vz", "Vt"}));
    EXPECT_EQ(kCustomExpressionSyntheticTimeStep, 0.05);
}

TEST(CustomExpressionParityGolden, TheSyntheticFlightIsTheOneDescribed)
{
    EXPECT_TRUE(syntheticFlightIsTheFormula());
}

TEST(CustomExpressionParityGolden, EveryParityCaseIsDistinctAndEscapedFaithfully)
{
    EXPECT_TRUE(parityCasesAreDistinctAndEscapedFaithfully());
}

TEST(CustomExpressionParityGolden, AFailureIsOneOfJavasExceptionsAndHasNoValue)
{
    EXPECT_TRUE(parityFailuresAreJavasExceptions());
}

TEST(CustomExpressionParityGolden, ADifferenceNamesAFixAndAnEquivalent)
{
    EXPECT_TRUE(parityDifferencesHaveAnEquivalent());
}

TEST(CustomExpressionParityGolden, CheckCasesAreConsistent)
{
    EXPECT_TRUE(checkCasesAreConsistent());
}

TEST(CustomExpressionParityGolden, ListenerCasesAreConsistent)
{
    EXPECT_TRUE(listenerCasesAreConsistent());
}

// ------------------------------------------------------------------------------------ the replays

/// The replay of @p example, or an empty one after a test failure.
[[nodiscard]] CustomExpressionReplay replayOrFail(std::string_view example)
{
    auto replay = loadCustomExpressionReplay(example);
    if (!replay)
    {
        ADD_FAILURE() << replay.error().toString();
        return {};
    }
    return std::move(*replay);
}

[[nodiscard]] ::testing::AssertionResult replayFilesAreTheExamples()
{
    std::set<std::string> expected;
    for (const std::string_view example : kCustomExpressionReplayExamples)
    {
        expected.insert(customExpressionReplayFileName(example));
    }
    std::set<std::string> found;
    for (const auto& entry : std::filesystem::directory_iterator(customExpressionReplayDirectory()))
    {
        found.insert(entry.path().filename().string());
    }
    if (found != expected)
    {
        return ::testing::AssertionFailure()
               << found.size() << " files, " << expected.size() << " examples";
    }
    return ::testing::AssertionSuccess();
}

[[nodiscard]] ::testing::AssertionResult replaysHaveTheSameExpressions()
{
    std::vector<CustomExpressionReplayExpression> first;
    for (const std::string_view example : kCustomExpressionReplayExamples)
    {
        const CustomExpressionReplay replay = replayOrFail(example);
        if (replay.example != example || replay.simulation != 0 || replay.branches.empty() ||
            replay.expressions.size() != kReplayExpressions)
        {
            return ::testing::AssertionFailure() << example << ": not its replay";
        }
        for (std::size_t i = 0; i < replay.expressions.size() && !first.empty(); ++i)
        {
            const auto& a = replay.expressions[i];
            const auto& b = first[i];
            if (a.name != b.name || a.symbol != b.symbol || a.unit != b.unit ||
                a.expression != b.expression || a.comparison != b.comparison)
            {
                return ::testing::AssertionFailure() << example << ": expression " << i;
            }
        }
        if (first.empty())
        {
            first = replay.expressions;
        }
    }
    return ::testing::AssertionSuccess();
}

TEST(CustomExpressionReplayGolden, EveryExampleHasItsReplay)
{
    EXPECT_TRUE(replayFilesAreTheExamples());
}

TEST(CustomExpressionReplayGolden, EveryReplayHasTheSameExpressions)
{
    EXPECT_TRUE(replaysHaveTheSameExpressions());
}

/// Whether @p branch, as QtRocket loaded it, has the replayed branch's name, types and rows, the
/// time of each row bit for bit.
[[nodiscard]] ::testing::AssertionResult isTheReplayedBranch(
    const FlightDataBranch& branch, const CustomExpressionReplayBranch& replayed)
{
    std::vector<std::string> types;
    for (const FlightDataType* type : branch.getTypes())
    {
        types.push_back(type->getName());
    }
    if (branch.getName() != replayed.name || types != replayed.types ||
        branch.getLength() != replayed.rows.size())
    {
        return ::testing::AssertionFailure()
               << "branch " << branch.getName() << ": " << branch.getLength() << " rows, "
               << types.size() << " types";
    }
    const std::vector<double>* time =
        branch.getView(FlightDataType::builtin(FlightDataTypeId::TYPE_TIME));
    if (time == nullptr)
    {
        return ::testing::AssertionFailure() << "branch " << branch.getName() << " has no time";
    }
    for (std::size_t row = 0; row < time->size(); ++row)
    {
        if (std::bit_cast<std::uint64_t>((*time)[row]) !=
            std::bit_cast<std::uint64_t>(replayed.rows[row].front()))
        {
            return ::testing::AssertionFailure() << "branch " << branch.getName() << " row " << row;
        }
    }
    return ::testing::AssertionSuccess();
}

/// Whether QtRocket loads from @p example the stored flight its replay replayed.
[[nodiscard]] ::testing::AssertionResult replayIsTheStoredFlight(std::string_view example)
{
    const CustomExpressionReplay replay = replayOrFail(example);
    const GoldenExample*         golden = findGoldenExample(example);
    if (golden == nullptr)
    {
        return ::testing::AssertionFailure() << example << ": no example";
    }
    const Result<LoadedDocument> loaded = loadGoldenExample(*golden);
    if (!loaded)
    {
        return ::testing::AssertionFailure() << example << ": " << loaded.error().toString();
    }
    const std::shared_ptr<Simulation> simulation =
        loaded->document->getSimulation(replay.simulation);
    if (simulation == nullptr || simulation->getName() != replay.simulationName ||
        simulation->getOptions().getTimeStep() != replay.timeStep ||
        simulation->getSimulatedData() == nullptr ||
        simulation->getSimulatedData()->getBranchCount() != replay.branches.size())
    {
        return ::testing::AssertionFailure() << example << ": not the replayed simulation";
    }
    const FlightData& data = *simulation->getSimulatedData();
    for (std::size_t i = 0; i < replay.branches.size(); ++i)
    {
        auto same = isTheReplayedBranch(data.getBranch(i), replay.branches[i]);
        if (!same)
        {
            return same << " of " << example;
        }
    }
    return ::testing::AssertionSuccess();
}

// One test for the four examples: the motor database is read once per process.
TEST(CustomExpressionReplayGolden, EveryReplayIsTheStoredFlightQtRocketLoads)
{
    for (const std::string_view example : kCustomExpressionReplayExamples)
    {
        EXPECT_TRUE(replayIsTheStoredFlight(example));
    }
}

}  // namespace
}  // namespace QtRocket::Test
