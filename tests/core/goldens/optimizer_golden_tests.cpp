// Optimizer golden tests: QtRocket's rocket optimizer (optimization/: the two optimizers as state
// machines, RocketOptimizationFunction, the modifiers of DefaultSimulationModifierService, the
// stability parameter and domain, a flight's apogee) against OpenRocket's optimizer run as its
// optimization dialog runs it, in tests/data/goldens/analysis/optimizer/
// (tools/openrocket-analysis, family optimizer; the format is in that tool's README.md and
// GoldenOptimizer.h).
//
// Every case as a user sets it up in the dialog, on an example loaded and settled
// (loadSettledGoldenExample(), the examples' environment): the design's copy, one of its
// simulations, the modifiers chosen in the tree (DefaultSimulationModifierService's, each
// initialize()d), the parameter, the goal and the required stability; then run as
// OptimizationWorker runs it, the golden section search for one modifier and the multidirectional
// search for more, from the modifiers' current scaled values, until the step size is below 0.005
// (the flight goal: after 10 steps), every evaluation on the test thread
// (SynchronousOptimizationDriver; a flight is a SimulationRun on this thread, never a
// SimulationRunner). The function evaluates copies of a frozen base: the fix of OpenRocket bug 163,
// which the generator's run without the dialog shares.
//
// Compared (goldenOptimizerDifferences(), tolerances O-M7-10): the set-up (the modifiers' ranges,
// current and scaled values, the initial point) exactly; the path (every step's points and step
// size, the lazy evaluation list's points, the states the listener heard, the counts) exactly; the
// values within a relative 1e-9, the flight goal's within the stable-step tolerance of a summary
// value (a relative 1e-6). OpenRocket's own evaluation count depends on timing; the goldens hold
// the points the optimizer waited for, which QtRocket's lazy optimizers evaluate. The generator
// refuses a case in which a decision compares two values within 1e-7 (a flight: 1e-4) of each
// other, which a last-bit difference could turn the other way.
//
// Each case runs in a process of its own (ctest): the stability cases take 14 to 48 evaluations
// of a few milliseconds each, the flight goal 20 evaluations of which 19 fly 'A simple model
// rocket' at 0.01 s without wind.

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/StepSizeLimitController.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenOptimizer.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::Test::GoldenOptimizerCase;
using QtRocket::Test::GoldenOptimizerGoal;
using QtRocket::Test::GoldenOptimizerManifest;
using QtRocket::Test::GoldenOptimizerParameter;
using QtRocket::Test::GoldenOptimizerRun;

/// The cases of the goldens, in the manifest's order; each has its test below.
constexpr std::array<std::string_view, 8> kCases{
    "seek-2-cal-fin-height",     "seek-2-cal-fin-height-nose-length",
    "maximize-cal-fins-tube-3d", "minimize-cm-two-stage",
    "maximize-cal-pods",         "seek-15-cm-boosters",
    "minimize-cal-clustered",    "maximize-apogee-nose-tube",
};

/// The dialog's Mach number: the default of a real installation (getDefaultMach()).
constexpr double kDialogMach = 0.3;

/// The manifest, or an empty one after a failure.
[[nodiscard]] const GoldenOptimizerManifest& manifestOrFail()
{
    static const GoldenOptimizerManifest             kEmpty;
    const QtRocket::Result<GoldenOptimizerManifest>& manifest =
        QtRocket::Test::goldenOptimizerManifest();
    if (!manifest)
    {
        ADD_FAILURE() << "the optimizer goldens' manifest: " << manifest.error().message;
        return kEmpty;
    }
    return *manifest;
}

/// At most this many lines of differences are reported.
constexpr std::size_t kMaxReportedLines = 40;

[[nodiscard]] testing::AssertionResult noDifferences(std::string_view                what,
                                                     const std::vector<std::string>& differences)
{
    if (differences.empty())
    {
        return testing::AssertionSuccess();
    }
    testing::AssertionResult failure = testing::AssertionFailure();
    failure << what << " differs from OpenRocket's in " << differences.size() << " ways:";
    for (std::size_t i = 0; i < differences.size() && i < kMaxReportedLines; i++)
    {
        failure << "\n  " << differences[i];
    }
    return failure;
}

/// The case @p name, loaded; a default case after a failure of the test.
[[nodiscard]] GoldenOptimizerCase caseOrFail(std::string_view name)
{
    QtRocket::Result<GoldenOptimizerCase> golden = QtRocket::Test::loadGoldenOptimizerCase(name);
    if (!golden)
    {
        ADD_FAILURE() << "the optimizer golden " << name << ": " << golden.error().message;
        return {};
    }
    return std::move(*golden);
}

/// What QtRocket's optimizer gives for @p golden, set up on its example; the reason why there is
/// nothing after a failure of the test.
struct CaseRun
{
    std::vector<std::string> setupDifferences;
    GoldenOptimizerRun       run;
    bool                     ran{false};
};

[[nodiscard]] CaseRun runCase(const GoldenOptimizerCase& golden)
{
    CaseRun                                    result;
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(golden.example);
    if (example == nullptr)
    {
        ADD_FAILURE() << "no example " << golden.example;
        return result;
    }
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded)
    {
        ADD_FAILURE() << golden.example << " did not load: " << loaded.error().message;
        return result;
    }
    const QtRocket::Result<QtRocket::Test::GoldenOptimizerSetup> setup =
        QtRocket::Test::setUpGoldenOptimizerCase(golden, *loaded->document, manifestOrFail().mach);
    if (!setup)
    {
        ADD_FAILURE() << golden.name << " could not be set up: " << setup.error().message;
        return result;
    }
    result.setupDifferences = QtRocket::Test::goldenOptimizerSetupDifferences(golden, *setup);
    if (result.setupDifferences.empty())
    {
        result.run =
            QtRocket::Test::runGoldenOptimizerCase(golden, *setup, manifestOrFail().stepSizeLimit);
        result.ran = true;
    }
    return result;
}

/// Whether QtRocket's optimizer takes OpenRocket's path in the case @p name.
[[nodiscard]] testing::AssertionResult isOpenRocketsPath(std::string_view name)
{
    const GoldenOptimizerCase golden = caseOrFail(name);
    if (golden.name != name)
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    const CaseRun result = runCase(golden);
    if (!result.setupDifferences.empty())
    {
        return noDifferences(std::format("{}'s set-up", name), result.setupDifferences);
    }
    if (!result.ran)
    {
        return testing::AssertionFailure() << name << " did not run";
    }
    return noDifferences(std::format("{}'s path", name),
                         QtRocket::Test::goldenOptimizerDifferences(golden, result.run));
}

// ============================================================================== the tables

TEST(OptimizerGoldenTables, TheManifestIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenOptimizerManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.schemaVersion, QtRocket::Test::kGoldenOptimizerSchemaVersion);
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    EXPECT_EQ(manifest.openrocketCommit, goldens->openrocketCommit);
    EXPECT_FALSE(manifest.dirty);
    EXPECT_EQ(manifest.mach, kDialogMach);
    EXPECT_EQ(manifest.stepSizeLimit, QtRocket::StepSizeLimitController::kDefaultLimit);
    EXPECT_EQ(manifest.stabilityMargin, 1e-7);
    EXPECT_EQ(manifest.flightMargin, 1e-4);
    EXPECT_TRUE(manifest.toolFixes.empty());
}

TEST(OptimizerGoldenTables, EveryCaseHasItsTest)
{
    std::vector<std::string> names;
    for (const QtRocket::Test::GoldenOptimizerCaseEntry& entry : manifestOrFail().cases)
    {
        names.push_back(entry.name);
    }
    EXPECT_EQ(names, std::vector<std::string>(kCases.begin(), kCases.end()));
}

/// Whether @p golden has the optimizer, the initial point and the flight's settings its modifiers
/// and parameter call for.
[[nodiscard]] testing::AssertionResult hasItsOptimizerAndSettings(const GoldenOptimizerCase& golden)
{
    if (golden.schemaVersion != QtRocket::Test::kGoldenOptimizerSchemaVersion)
    {
        return testing::AssertionFailure() << "the schema version " << golden.schemaVersion;
    }
    if (golden.goldenSection != (golden.modifiers.size() == 1) ||
        golden.initial.size() != golden.modifiers.size())
    {
        return testing::AssertionFailure() << "another optimizer or initial point";
    }
    if (golden.flightOptions.has_value() != golden.flies() ||
        golden.maxSteps.has_value() != golden.flies())
    {
        return testing::AssertionFailure() << "flight options or a step limit without a flight";
    }
    return testing::AssertionSuccess();
}

/// Whether @p golden's run ended as the controller decides: below the step size limit, or after
/// its maxSteps.
[[nodiscard]] testing::AssertionResult endsAsTheControllerDecides(
    const GoldenOptimizerCase& golden, const GoldenOptimizerManifest& manifest)
{
    if (golden.steps.empty() || golden.evaluations.empty())
    {
        return testing::AssertionFailure() << "no step or no evaluation";
    }
    const bool belowLimit = golden.steps.back().stepSize < manifest.stepSizeLimit;
    const bool atMaxSteps = golden.maxSteps.has_value() &&
                            golden.steps.size() == static_cast<std::size_t>(*golden.maxSteps);
    if (!belowLimit && !atMaxSteps)
    {
        return testing::AssertionFailure() << "it ends above the step size limit";
    }
    return testing::AssertionSuccess();
}

/// Whether @p golden's smallest decision margin is at least the generator's limit for it.
[[nodiscard]] testing::AssertionResult isWithoutANearTie(const GoldenOptimizerCase&     golden,
                                                         const GoldenOptimizerManifest& manifest)
{
    const double limit = golden.flies() ? manifest.flightMargin : manifest.stabilityMargin;
    if (golden.marginLimit != limit || !(golden.smallestMargin >= limit))
    {
        return testing::AssertionFailure()
               << "a margin of " << golden.smallestMargin << " for the limit " << limit;
    }
    return testing::AssertionSuccess();
}

/// Whether every evaluation of @p golden has a coordinate and a state per modifier.
[[nodiscard]] testing::AssertionResult evaluatesInItsDimension(const GoldenOptimizerCase& golden)
{
    for (const QtRocket::Test::GoldenOptimizerEvaluation& evaluation : golden.evaluations)
    {
        if (evaluation.point.size() != golden.modifiers.size() ||
            evaluation.state.size() != golden.modifiers.size())
        {
            return testing::AssertionFailure() << "an evaluation of another dimension";
        }
    }
    return testing::AssertionSuccess();
}

/// Checks the structure of @p golden: its optimizer, its counts, its end and its margin.
void expectWellFormedCase(const GoldenOptimizerCase&     golden,
                          const GoldenOptimizerManifest& manifest)
{
    SCOPED_TRACE(golden.name);
    EXPECT_TRUE(hasItsOptimizerAndSettings(golden));
    EXPECT_TRUE(endsAsTheControllerDecides(golden, manifest));
    EXPECT_TRUE(isWithoutANearTie(golden, manifest));
    EXPECT_TRUE(evaluatesInItsDimension(golden));
}

TEST(OptimizerGoldenTables, EveryCaseIsWellFormedAndWithoutANearTie)
{
    const GoldenOptimizerManifest& manifest = manifestOrFail();
    for (const std::string_view name : kCases)
    {
        expectWellFormedCase(caseOrFail(name), manifest);
    }
}

/// What the cases cover of the dialog's choices.
struct Coverage
{
    std::set<std::size_t>              dimensions;
    std::set<GoldenOptimizerGoal>      goals;
    std::set<GoldenOptimizerParameter> parameters;
    std::set<std::string>              domains;

    void add(const GoldenOptimizerCase& golden)
    {
        dimensions.insert(golden.modifiers.size());
        goals.insert(golden.goal);
        parameters.insert(golden.parameter);
        if (!golden.domain.stability)
        {
            domains.insert("identity");
            return;
        }
        const bool hasMinimum = !std::isnan(golden.domain.minimum);
        const bool hasMaximum = !std::isnan(golden.domain.maximum);
        const bool relative   = (hasMinimum && !golden.domain.minAbsolute) ||
                                (hasMaximum && !golden.domain.maxAbsolute);
        const bool absolute =
            (hasMinimum && golden.domain.minAbsolute) || (hasMaximum && golden.domain.maxAbsolute);
        if (relative && absolute)
        {
            domains.insert("mixed");
        }
        else
        {
            domains.insert(relative ? "relative" : "absolute");
        }
    }
};

TEST(OptimizerGoldenTables, TheCasesCoverTheDialogsChoices)
{
    Coverage coverage;
    for (const std::string_view name : kCases)
    {
        coverage.add(caseOrFail(name));
    }
    EXPECT_EQ(coverage.dimensions, (std::set<std::size_t>{1, 2, 3}));
    EXPECT_EQ(coverage.goals, (std::set<GoldenOptimizerGoal>{GoldenOptimizerGoal::MAXIMIZE,
                                                             GoldenOptimizerGoal::MINIMIZE,
                                                             GoldenOptimizerGoal::SEEK}));
    EXPECT_EQ(coverage.parameters,
              (std::set<GoldenOptimizerParameter>{GoldenOptimizerParameter::STABILITY_RELATIVE,
                                                  GoldenOptimizerParameter::STABILITY_ABSOLUTE,
                                                  GoldenOptimizerParameter::APOGEE_ALTITUDE}));
    EXPECT_EQ(coverage.domains,
              (std::set<std::string>{"identity", "relative", "absolute", "mixed"}));
}

// ============================================================================== the cases

// A simple model rocket: the fin height for a stability of 2 cal, at least 1 cal (the golden
// section search; the scout's stability-1D case).
TEST(OptimizerGolden, SeeksTwoCalibersWithTheFinHeight)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("seek-2-cal-fin-height"));
}

// The same with the nose cone's length: the multidirectional search in two dimensions.
TEST(OptimizerGolden, SeeksTwoCalibersWithTheFinHeightAndTheNoseLength)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("seek-2-cal-fin-height-nose-length"));
}

// Three modifiers up to a maximum stability of 4 cal: the points beyond it are outside the
// domain.
TEST(OptimizerGolden, MaximizesTheCalibersUpToFourWithThreeModifiers)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("maximize-cal-fins-tube-3d"));
}

// The absolute stability of a two-stage design within 20 to 50 cm (an absolute domain).
TEST(OptimizerGolden, MinimizesTheCentimetresOfTheTwoStageRocket)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("minimize-cm-two-stage"));
}

// A design with pods, without a required stability (the identity domain).
TEST(OptimizerGolden, MaximizesTheCalibersOfThePodsWithoutADomain)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("maximize-cal-pods"));
}

// Boosters, three modifiers, an absolute goal within a mixed domain (a minimum in calibers, a
// maximum in centimetres).
TEST(OptimizerGolden, SeeksFifteenCentimetresWithTheBoosters)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("seek-15-cm-boosters"));
}

// A cluster, down to a minimum stability of 2 cal, where the domain ends the search.
TEST(OptimizerGolden, MinimizesTheCalibersOfTheClusterDownToTwo)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("minimize-cal-clustered"));
}

// The flight goal: the apogee of 'A simple model rocket' flown at 0.01 s without wind and with a
// fixed seed, the first 10 steps.
TEST(OptimizerGolden, MaximizesTheApogeeForTenSteps)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    EXPECT_TRUE(isOpenRocketsPath("maximize-apogee-nose-tube"));
}

// ============================================================================== the comparison

/// A copy of @p golden whose @p change made one difference.
template <typename Change>
[[nodiscard]] GoldenOptimizerCase changed(const GoldenOptimizerCase& golden, Change change)
{
    GoldenOptimizerCase copy = golden;
    change(copy);
    return copy;
}

/// The lines in which @p golden differs from @p run.
[[nodiscard]] std::vector<std::string> differencesOf(const GoldenOptimizerCase& golden,
                                                     const GoldenOptimizerRun&  run)
{
    return QtRocket::Test::goldenOptimizerDifferences(golden, run);
}

/// The next double above @p value.
[[nodiscard]] double nextUp(double value)
{
    return std::nextafter(value, std::numeric_limits<double>::infinity());
}

/// The golden with one step's new point one ulp off.
void shiftAStepsPoint(GoldenOptimizerCase& golden)
{
    std::vector<double> point   = golden.steps.at(3).newPoint.coordinates();
    point.at(0)                 = nextUp(point.at(0));
    golden.steps.at(3).newPoint = QtRocket::OptimizationPoint(point);
}

/// The golden with an evaluation's value off by @p relative of itself.
struct ScaleAValue
{
    double relative;

    void operator()(GoldenOptimizerCase& golden) const
    {
        golden.evaluations.at(5).value *= 1.0 + relative;
    }
};

void shiftAState(GoldenOptimizerCase& golden)
{
    golden.evaluations.at(2).state.at(0) = nextUp(golden.evaluations.at(2).state.at(0));
}

void renameAUnit(GoldenOptimizerCase& golden)
{
    std::optional<QtRocket::Test::GoldenOptimizerValue>& parameter =
        golden.evaluations.at(1).parameterValue;
    if (!parameter.has_value())
    {
        ADD_FAILURE() << "the second evaluation has no parameter value";
        return;
    }
    parameter->unit = "cm";
}

void dropAnEvaluation(GoldenOptimizerCase& golden)
{
    golden.evaluations.pop_back();
}

void shiftAStepSize(GoldenOptimizerCase& golden)
{
    golden.steps.at(7).stepSize = nextUp(golden.steps.at(7).stepSize);
}

// The comparison reports what differs and nothing within the tolerance: one run of the cheapest
// case, against the golden changed once at a time.
TEST(OptimizerGoldenMutation, EveryChangeIsReportedAndNothingWithinTheTolerance)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    const GoldenOptimizerCase               golden = caseOrFail("seek-2-cal-fin-height");
    const CaseRun                           result = runCase(golden);
    ASSERT_TRUE(result.ran);
    ASSERT_EQ(differencesOf(golden, result.run), std::vector<std::string>{});

    EXPECT_EQ(differencesOf(changed(golden, shiftAStepsPoint), result.run).size(), 1U);
    EXPECT_EQ(differencesOf(changed(golden, shiftAStepSize), result.run).size(), 1U);
    EXPECT_EQ(differencesOf(changed(golden, ScaleAValue{.relative = 1e-8}), result.run).size(), 1U);
    EXPECT_TRUE(differencesOf(changed(golden, ScaleAValue{.relative = 1e-9}), result.run).empty());
    EXPECT_EQ(differencesOf(changed(golden, shiftAState), result.run).size(), 1U);
    EXPECT_EQ(differencesOf(changed(golden, renameAUnit), result.run).size(), 1U);
    EXPECT_EQ(differencesOf(changed(golden, dropAnEvaluation), result.run).size(), 1U);
}

}  // namespace
