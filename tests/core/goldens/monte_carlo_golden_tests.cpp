// Monte Carlo golden tests: QtRocket's landing-dispersion (Monte Carlo) analysis
// (simulation/montecarlo/: MonteCarloAnalysis, MonteCarloVariationListener, MonteCarloTrajectory,
// the result types, DispersionStatistics and MetricStatistics; file/LandingDispersionCsvExport)
// against OpenRocket's MonteCarloSimulationRunner on example designs, in
// tests/data/goldens/analysis/monte-carlo/ (tools/openrocket-analysis, family monte-carlo; the
// format is in that tool's README.md and GoldenMonteCarlo.h).
//
// MonteCarloGolden REPLAYS every case: QtRocket's analysis made with OpenRocket's recorded samples
// (MonteCarloAnalysis::create() with given samples: each run's variations and simulation seed;
// QtRocket draws other samples from a seed, decision U-M7-2, whose draws MonteCarloSamplerTests
// pins by their digest), on the example as loaded and settled with the stable options of
// tools/openrocket-goldens (0.01 s, no turbulence), run on a SimulationRunner of four threads
// (MonteCarloAnalysis::runOn()). Every trajectory is compared with OpenRocket's (O-M7-10): its
// sample, failure, landing points' bodies, failed bodies and branches exactly, its numbers within
// the stable-step tolerances (a time within 1e-4 s, another number within a relative 1e-6 of its
// scale; goldenMonteCarloRunDifferences()), and the result's landing bodies, flight branches and
// counts exactly. MonteCarloGoldenTables compares what needs no flight: the statistics of
// OpenRocket's own landing points and metric values (exactly for + - * / and sqrt, else within a
// relative 1e-12) and the CSV export of OpenRocket's own result. MonteCarloGoldenMutation shows
// that the comparisons report what differs, and nothing within their tolerances.
//
// The cases (each compared run by run, PER_RUN):
// - 'A simple model rocket' #1, the 13 parameters at the dialog's default spreads, all normal, 20
//   runs of the seed 13579 (the M7 scouting's seed; its case had the mixed distributions that
//   follow), and once more with uniform and log-normal distributions where OpenRocket allows them
//   (the M7 scouting's distributions, whose 21 trajectories of the seed 13579 QtRocket reproduced
//   to 2.25e-12 m; that seed meets rule E, below), 20 runs of the seed 22222;
// - the designs O-M7-16 names: 'Two stage high power rocket' #1 (two landing bodies, the
//   separated booster and the sustainer), 10 runs of the seed 13579, and 'Dual parachute
//   deployment' #1 (a drogue at the apogee, the main parachute at 152.4 m), 10 runs of the seed
//   24680.
// Why per run, also for the multi-stage designs (O-M7-16): the M7 run 3 M5 probe flew every
// trajectory of the four cases with OpenRocket's samples on QtRocket's engine, then again with a
// last-bit perturbation of the velocity and the rotation after every step and with eight random
// one-ulp perturbations (GoldenSimulations.h's LastBitListener and GoldenStableSimulations.h's
// KickListener at 2.2e-16; and at 1e-10, a million times that), and classified their branches by
// the last-bit decisions of the stable-step set (simulation_stable_golden_tests.cpp's rules H, N,
// E and T). The largest fraction of a tolerance that a difference used, of OpenRocket against
// QtRocket / of the last-bit perturbations: 6.9e-8 / 4.5e-6 (the default spreads), 2.3e-8 /
// 1.2e-7 (the mixed distributions), 2.5e-4 / 3.8e-4 (the two-stage rocket), 6.1e-8 / 3.2e-7 (the
// dual parachutes); the 1e-10 kicks 2.4e-3 at most; no perturbation changed a structure.
// - H (hunting): in every run of the two-stage rocket's sustainer (141 to 1008 rows of its
//   ascent) and in calm runs (run 1 of the default spreads and of the two-stage rocket, whose
//   varied wind is 0: 255 and 1008 rows); it moves the numbers by the amounts above. One design
//   was not robust: 'Dual parachute deployment' with the seed 13579, whose calm run 1 hunts 922
//   rows on its way to 591 m and lands where the hunting leaves it, 0.32 m from the pad, which a
//   one-ulp perturbation moved by 1.0e-4 m, 17 % of its tolerance; its case has the seed 24680,
//   without a calm run (at most 44 hunting rows).
// - N (out-of-plane noise): a landing coordinate across the wind (0.0216 m, the two-stage
//   rocket's nominal north) is compared against the trajectory's scale (its maximum altitude),
//   not its own: it uses 2.3e-5 of the tolerance.
// - E (the Euler step to an apogee passed under a parachute) and T (a stage that tumbles before its
//   apogee) split a run when they fall the other way (an apogee 1 ms later, a descent on another
//   time grid). The generator refuses a case in which a branch deploys a recovery device or
//   tumbles before its APOGEE event or within 1e-4 s after it (the mixed distributions with the
//   seed 13579 had one, run 5: a deployment 3.6 ms before the apogee; in the probe its step to
//   the apogee left a vertical velocity of exactly 0 in all nine flights), and no case has one:
//   both branches of the two-stage rocket's run 5 tumble a second after their apogees.
// OpenRocket bug 158 (QtRocket shifts a launch-triggered delayed ignition too): no case meets it
// (the generator refuses one), so the goldens record no tool fix.
//
// MonteCarloGolden runs as ONE ctest test, in one process (O-M7-19, tests/core/CMakeLists.txt):
// it flies 67 trajectories (64 replayed, 3 of the changed variations), those of the two-stage
// rocket about 0.8 s each in a debug build.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LandingDispersionCsvExport.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenMonteCarlo.h"
#include "goldens/GoldenStableSimulations.h"
#include "simulation/montecarlo/MonteCarloTestSupport.h"

namespace
{

using QtRocket::LandingBodyFailure;
using QtRocket::LandingPoint;
using QtRocket::MonteCarloBranchResult;
using QtRocket::MonteCarloMetric;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloResult;
using QtRocket::MonteCarloRunResult;
using QtRocket::MonteCarloSample;
using QtRocket::Test::GoldenMonteCarloCase;
using QtRocket::Test::GoldenMonteCarloComparison;
using QtRocket::Test::GoldenMonteCarloManifest;

/// The cases of the goldens, in the manifest's order; each has its test below.
constexpr std::array<std::string_view, 4> kCases{
    "simple-default-spreads",
    "simple-mixed-distributions",
    "two-stage-high-power",
    "dual-parachute-deployment",
};

/// The threads of the SimulationRunner a replay runs on (the results do not depend on them).
constexpr std::size_t kReplayThreads = 4;

/// At most this many lines of differences are reported.
constexpr std::size_t kMaxReportedLines = 40;

/// The manifest, or an empty one after a failure.
[[nodiscard]] const GoldenMonteCarloManifest& manifestOrFail()
{
    static const GoldenMonteCarloManifest             kEmpty;
    const QtRocket::Result<GoldenMonteCarloManifest>& manifest =
        QtRocket::Test::goldenMonteCarloManifest();
    if (!manifest)
    {
        ADD_FAILURE() << "the Monte Carlo goldens' manifest: " << manifest.error().message;
        return kEmpty;
    }
    return *manifest;
}

/// The case @p name, loaded; nullopt after a failure of the test.
[[nodiscard]] std::optional<GoldenMonteCarloCase> caseOrFail(std::string_view name)
{
    QtRocket::Result<GoldenMonteCarloCase> golden = QtRocket::Test::loadGoldenMonteCarloCase(name);
    if (!golden)
    {
        ADD_FAILURE() << "the Monte Carlo golden " << name << ": " << golden.error().message;
        return std::nullopt;
    }
    return std::move(*golden);
}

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

// ============================================================================== the tables

/// QtRocket's names of @p all (by @p nameOf), in order.
template <typename Enum, std::size_t N, typename NameOf>
[[nodiscard]] std::vector<std::string> namesOf(const std::array<Enum, N>& all, NameOf nameOf)
{
    std::vector<std::string> names;
    names.reserve(N);
    for (const Enum e : all)
    {
        names.emplace_back(nameOf(e));
    }
    return names;
}

TEST(MonteCarloGoldenTables, TheManifestIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenMonteCarloManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.schemaVersion, QtRocket::Test::kGoldenMonteCarloSchemaVersion);
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    EXPECT_EQ(manifest.openrocketCommit, goldens->openrocketCommit);
    EXPECT_FALSE(manifest.dirty);
    EXPECT_EQ(manifest.timeStep, QtRocket::Test::kStableTimeStep);
    EXPECT_EQ(manifest.parameters,
              namesOf(QtRocket::kAllMonteCarloParameters, QtRocket::monteCarloParameterName));
    EXPECT_EQ(manifest.metrics,
              namesOf(QtRocket::kAllMonteCarloMetrics, QtRocket::monteCarloMetricName));
    EXPECT_TRUE(manifest.toolFixes.empty());
}

TEST(MonteCarloGoldenTables, EveryCaseHasItsTest)
{
    std::vector<std::string> names;
    for (const QtRocket::Test::GoldenMonteCarloCaseEntry& entry : manifestOrFail().cases)
    {
        names.push_back(entry.name);
    }
    EXPECT_EQ(names, std::vector<std::string>(kCases.begin(), kCases.end()));
}

/// Whether @p variation can be a draw of @p spec: 0 exactly without a spread, within the spread of
/// a UNIFORM distribution, above -1 for a LOG_NORMAL one (expm1), finite for a NORMAL one.
[[nodiscard]] bool variationFits(const QtRocket::UncertaintySpec& spec, double variation)
{
    if (spec.spread() == 0.0)
    {
        return variation == 0.0;
    }
    switch (spec.distribution())
    {
        case QtRocket::MonteCarloDistribution::UNIFORM:
            return std::abs(variation) <= spec.spread();
        case QtRocket::MonteCarloDistribution::LOG_NORMAL:
            return variation > -1.0;
        case QtRocket::MonteCarloDistribution::NORMAL:
            return std::isfinite(variation);
    }
    return false;
}

/// What is wrong with the samples of @p golden: the nominal one is MonteCarloSample::nominal() of
/// the seed; a run's variation is 0 exactly for a parameter without uncertainty, and within the
/// range of its distribution for one with (UNIFORM: within the spread; LOG_NORMAL: above -1).
[[nodiscard]] testing::AssertionResult samplesAreWellFormed(const GoldenMonteCarloCase& golden)
{
    const QtRocket::MonteCarloSettings& settings = golden.monteCarloSettings();
    const MonteCarloSample&             nominal  = golden.nominal().sample();
    if (nominal.getSimulationSeed() != settings.getSeed() ||
        nominal.getVariations() != MonteCarloSample::nominal(settings.getSeed()).getVariations())
    {
        return testing::AssertionFailure() << golden.name << ": the nominal sample";
    }
    for (const MonteCarloRunResult& run : golden.runs())
    {
        for (const MonteCarloParameter parameter : QtRocket::kAllMonteCarloParameters)
        {
            const QtRocket::UncertaintySpec spec      = settings.getUncertainty(parameter);
            const double                    variation = run.sample().getVariation(parameter);
            if (!variationFits(spec, variation))
            {
                return testing::AssertionFailure()
                       << std::format("{}: run {}'s variation of {} is {}", golden.name,
                                      run.sample().getRunNumber(),
                                      QtRocket::monteCarloParameterName(parameter), variation);
            }
        }
    }
    return testing::AssertionSuccess();
}

/// What is wrong with the case @p name as the generator made it: the stable options, the settings
/// OpenRocket ran with one thread, the trajectories in order and their samples.
[[nodiscard]] testing::AssertionResult isWellFormed(std::string_view name)
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail(name);
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    if (golden->schemaVersion != QtRocket::Test::kGoldenMonteCarloSchemaVersion ||
        golden->name != name || QtRocket::Test::findGoldenExample(golden->example) == nullptr)
    {
        return testing::AssertionFailure() << name << ": its name, schema or example";
    }
    if (golden->timeStep != QtRocket::Test::kStableTimeStep ||
        golden->windStandardDeviation != 0.0 || golden->threadCount != 1)
    {
        return testing::AssertionFailure() << name << ": not the stable options of one thread";
    }
    if (golden->trajectories.size() !=
        static_cast<std::size_t>(golden->monteCarloSettings().getRunCount()) + 1)
    {
        return testing::AssertionFailure()
               << name << ": " << golden->trajectories.size() << " trajectories";
    }
    return samplesAreWellFormed(*golden);
}

TEST(MonteCarloGoldenTables, EveryCaseIsWellFormed)
{
    EXPECT_TRUE(isWellFormed("simple-default-spreads"));
    EXPECT_TRUE(isWellFormed("simple-mixed-distributions"));
    EXPECT_TRUE(isWellFormed("two-stage-high-power"));
    EXPECT_TRUE(isWellFormed("dual-parachute-deployment"));
}

/// The distributions the cases use, and the most landing bodies of a case.
struct Coverage
{
    std::set<QtRocket::MonteCarloDistribution> distributions;
    std::size_t                                mostBodies{0};
    std::size_t fewestVaryingParameters{std::numeric_limits<std::size_t>::max()};
};

[[nodiscard]] Coverage coverageOfTheCases()
{
    Coverage coverage;
    for (const std::string_view name : kCases)
    {
        const std::optional<GoldenMonteCarloCase> golden = caseOrFail(name);
        if (!golden.has_value())
        {
            continue;
        }
        const auto& uncertainties = golden->monteCarloSettings().getUncertainties();
        for (const auto& [parameter, spec] : uncertainties)
        {
            coverage.distributions.insert(spec.distribution());
        }
        coverage.fewestVaryingParameters =
            std::min(coverage.fewestVaryingParameters, uncertainties.size());
        coverage.mostBodies = std::max(coverage.mostBodies, golden->landingBodies.size());
    }
    return coverage;
}

// Every case varies all 13 parameters; together they use the three distributions and a case
// with two landing bodies.
TEST(MonteCarloGoldenTables, TheCasesCoverTheAnalysis)
{
    const Coverage coverage = coverageOfTheCases();
    EXPECT_EQ(coverage.distributions.size(), QtRocket::kAllMonteCarloDistributions.size());
    EXPECT_EQ(coverage.fewestVaryingParameters, QtRocket::kMonteCarloParameterCount);
    EXPECT_EQ(coverage.mostBodies, 2U);
}

/// Whether QtRocket's MonteCarloResult of OpenRocket's trajectories of the case @p name gives
/// OpenRocket's landing bodies, flight branches and counts (MonteCarloResult's lookups on the
/// same runs), and its statistics of the same values OpenRocket's.
[[nodiscard]] testing::AssertionResult resultAndStatisticsAreOpenRockets(std::string_view name)
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail(name);
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    const MonteCarloResult result = golden->result();
    if (const testing::AssertionResult same =
            noDifferences(std::format("{}'s result", name),
                          QtRocket::Test::goldenMonteCarloDifferences(
                              *golden, result, GoldenMonteCarloComparison::PER_RUN));
        !same)
    {
        return same;
    }
    return noDifferences(std::format("{}'s statistics", name),
                         QtRocket::Test::goldenMonteCarloStatisticsDifferences(*golden, result));
}

// The statistics of OpenRocket's own landing points and metric values (DispersionStatistics and
// MetricStatistics of the same values): exactly what only + - * / and sqrt compute, within a
// relative 1e-12 what goes through hypot, atan2, cos or sin.
TEST(MonteCarloGoldenTables, TheStatisticsOfOpenRocketsValuesAreOpenRockets)
{
    EXPECT_TRUE(resultAndStatisticsAreOpenRockets("simple-default-spreads"));
    EXPECT_TRUE(resultAndStatisticsAreOpenRockets("simple-mixed-distributions"));
    EXPECT_TRUE(resultAndStatisticsAreOpenRockets("two-stage-high-power"));
    EXPECT_TRUE(resultAndStatisticsAreOpenRockets("dual-parachute-deployment"));
}

/// Whether LandingDispersionCsvExport writes OpenRocket's CSV of OpenRocket's result of the case
/// @p name.
[[nodiscard]] testing::AssertionResult csvIsOpenRockets(std::string_view name)
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail(name);
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    std::ostringstream           csv;
    const QtRocket::Result<void> written =
        QtRocket::LandingDispersionCsvExport::write(csv, golden->result());
    if (!written.has_value())
    {
        return testing::AssertionFailure() << name << ": " << written.error().message;
    }
    return noDifferences(std::format("{}'s CSV export", name),
                         QtRocket::Test::goldenMonteCarloCsvDifferences(*golden, csv.str()));
}

// The results dialog's "Export all runs as CSV..." of OpenRocket's results: the same lines and
// fields, each number the same double (the range from the pad, a hypot, within 1e-12).
TEST(MonteCarloGoldenTables, TheCsvExportOfOpenRocketsResultIsOpenRockets)
{
    EXPECT_TRUE(csvIsOpenRockets("simple-default-spreads"));
    EXPECT_TRUE(csvIsOpenRockets("simple-mixed-distributions"));
    EXPECT_TRUE(csvIsOpenRockets("two-stage-high-power"));
    EXPECT_TRUE(csvIsOpenRockets("dual-parachute-deployment"));
}

// ============================================================================== the replays

/// Whether QtRocket's analysis replays OpenRocket's in the case @p name (see the top of this file).
[[nodiscard]] testing::AssertionResult replaysOpenRockets(std::string_view name)
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail(name);
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case " << name;
    }
    const QtRocket::Result<QtRocket::Test::GoldenMonteCarloDesign> design =
        QtRocket::Test::setUpGoldenMonteCarloCase(*golden);
    if (!design)
    {
        return testing::AssertionFailure() << name << ": " << design.error().message;
    }
    const QtRocket::Result<MonteCarloResult> result =
        QtRocket::Test::runGoldenMonteCarloCase(*golden, *design->simulation, kReplayThreads);
    if (!result)
    {
        return testing::AssertionFailure() << name << " did not run: " << result.error().message;
    }
    return noDifferences(std::format("{}'s replay", name),
                         QtRocket::Test::goldenMonteCarloDifferences(
                             *golden, *result, GoldenMonteCarloComparison::PER_RUN));
}

TEST(MonteCarloGolden, ReplaysTheDefaultSpreadsOfASimpleModelRocket)
{
    EXPECT_TRUE(replaysOpenRockets("simple-default-spreads"));
}

TEST(MonteCarloGolden, ReplaysTheMixedDistributionsOfASimpleModelRocket)
{
    EXPECT_TRUE(replaysOpenRockets("simple-mixed-distributions"));
}

TEST(MonteCarloGolden, ReplaysTheTwoLandingBodiesOfTheTwoStageHighPowerRocket)
{
    EXPECT_TRUE(replaysOpenRockets("two-stage-high-power"));
}

TEST(MonteCarloGolden, ReplaysTheDualParachuteDeployment)
{
    EXPECT_TRUE(replaysOpenRockets("dual-parachute-deployment"));
}

// ============================================================================== the comparison

/// @p run with the sample @p sample (the rest as it is).
[[nodiscard]] MonteCarloRunResult withSample(const MonteCarloRunResult& run,
                                             const MonteCarloSample&    sample)
{
    return {sample,
            run.landingPoints(),
            run.bodyFailures(),
            run.branchResults(),
            run.maximumAltitude(),
            run.flightTime(),
            run.failureMessage()};
}

/// @p sample with the variation of @p parameter moved by @p change.
[[nodiscard]] MonteCarloSample withVariation(const MonteCarloSample& sample,
                                             MonteCarloParameter parameter, double change)
{
    MonteCarloSample::Variations variations = sample.getVariations();
    variations.at(QtRocket::ordinal(parameter)) += change;
    return MonteCarloSample::ofVariations(sample.getRunNumber(), sample.getSimulationSeed(),
                                          variations);
}

/// How a flight with one variation of OpenRocket's run changed compares with OpenRocket's run:
/// the lines of goldenMonteCarloRunDifferences() for a sample that is the flight's (so that only
/// the flight can differ).
[[nodiscard]] std::vector<std::string> differencesOfAChangedFlight(
    const GoldenMonteCarloCase& golden, const QtRocket::Simulation& simulation, std::size_t run,
    MonteCarloParameter parameter, double change)
{
    const MonteCarloRunResult& expected = golden.runs()[run - 1];
    const MonteCarloSample     sample   = withVariation(expected.sample(), parameter, change);
    const MonteCarloRunResult  actual = QtRocket::Test::flyTrajectory(simulation, sample).result();
    return QtRocket::Test::goldenMonteCarloRunDifferences(withSample(expected, sample), actual,
                                                          GoldenMonteCarloComparison::PER_RUN);
}

// Not vacuous: a variation of a recorded run changed by little (the thrust by 1e-4 of itself, the
// wind's direction by 1e-5 rad) moves the trajectory beyond its tolerances, where the recorded
// variation flies OpenRocket's trajectory (one trajectory flown on the test's thread as the
// analysis flies it, MonteCarloTestSupport.h's flyTrajectory()).
/// Whether the run 3 of the default spreads flies OpenRocket's trajectory with its recorded
/// variations, and beyond its tolerances with a variation changed a little.
[[nodiscard]] testing::AssertionResult aChangedVariationIsReported()
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail("simple-default-spreads");
    if (!golden.has_value())
    {
        return testing::AssertionFailure() << "no case";
    }
    const QtRocket::Result<QtRocket::Test::GoldenMonteCarloDesign> design =
        QtRocket::Test::setUpGoldenMonteCarloCase(*golden);
    if (!design)
    {
        return testing::AssertionFailure() << design.error().message;
    }
    const QtRocket::Simulation& simulation = *design->simulation;
    if (const testing::AssertionResult same = noDifferences(
            "the recorded run 3",
            differencesOfAChangedFlight(*golden, simulation, 3, MonteCarloParameter::THRUST, 0.0));
        !same)
    {
        return same;
    }
    if (differencesOfAChangedFlight(*golden, simulation, 3, MonteCarloParameter::THRUST, 1e-4)
            .empty())
    {
        return testing::AssertionFailure() << "a thrust 1e-4 higher flies the same trajectory";
    }
    if (differencesOfAChangedFlight(*golden, simulation, 3, MonteCarloParameter::WIND_DIRECTION,
                                    1e-5)
            .empty())
    {
        return testing::AssertionFailure() << "a wind 1e-5 rad aside flies the same trajectory";
    }
    return testing::AssertionSuccess();
}

TEST(MonteCarloGolden, AChangedVariationMovesTheTrajectoryBeyondItsTolerances)
{
    EXPECT_TRUE(aChangedVariationIsReported());
}

/// The next double above @p value.
[[nodiscard]] double nextUp(double value)
{
    return std::nextafter(value, std::numeric_limits<double>::infinity());
}

/// @p run with its landing points @p points.
[[nodiscard]] MonteCarloRunResult withLandingPoints(const MonteCarloRunResult& run,
                                                    std::vector<LandingPoint>  points)
{
    return {run.sample(),          std::move(points), run.bodyFailures(),  run.branchResults(),
            run.maximumAltitude(), run.flightTime(),  run.failureMessage()};
}

/// @p run with its first landing point moved east by @p change.
[[nodiscard]] MonteCarloRunResult withEastMoved(const MonteCarloRunResult& run, double change)
{
    std::vector<LandingPoint> points = run.landingPoints();
    const LandingPoint&       first  = points.front();
    points.front() = LandingPoint(first.bodyId(), first.branchIndex(), first.branchName(),
                                  first.east() + change, first.north());
    return withLandingPoints(run, std::move(points));
}

/// @p run with its first landing point's body @p bodyId.
[[nodiscard]] MonteCarloRunResult withAnotherBody(const MonteCarloRunResult& run,
                                                  const std::string&         bodyId)
{
    std::vector<LandingPoint> points = run.landingPoints();
    const LandingPoint&       first  = points.front();
    points.front() =
        LandingPoint(bodyId, first.branchIndex(), first.branchName(), first.east(), first.north());
    return withLandingPoints(run, std::move(points));
}

/// @p run with its branches @p branches.
[[nodiscard]] MonteCarloRunResult withBranches(const MonteCarloRunResult&          run,
                                               std::vector<MonteCarloBranchResult> branches)
{
    return {run.sample(),          run.landingPoints(), run.bodyFailures(),  std::move(branches),
            run.maximumAltitude(), run.flightTime(),    run.failureMessage()};
}

/// @p run with the metric @p metric of its first branch @p value (nullopt: missing), and the
/// failure @p failure of that branch.
[[nodiscard]] MonteCarloRunResult withMetric(
    const MonteCarloRunResult& run, MonteCarloMetric metric, std::optional<double> value,
    const std::optional<std::string>& failure = std::nullopt)
{
    std::vector<MonteCarloBranchResult> branches = run.branchResults();
    const MonteCarloBranchResult&       first    = branches.front();
    MonteCarloBranchResult::Metrics     metrics  = first.metrics();
    metrics.at(QtRocket::ordinal(metric))        = value;
    branches.front() =
        MonteCarloBranchResult(first.branchId(), first.branchIndex(), first.branchName(), metrics,
                               failure.has_value() ? failure : first.failureMessage());
    return withBranches(run, std::move(branches));
}

/// @p run with a failed body more (a copy of the first landing point's body).
[[nodiscard]] MonteCarloRunResult withABodyFailure(const MonteCarloRunResult& run)
{
    std::vector<LandingBodyFailure> failures = run.bodyFailures();
    const LandingPoint&             first    = run.landingPoints().front();
    failures.emplace_back(first.bodyId(), first.branchIndex(), first.branchName(),
                          "Simulation aborted");
    return {run.sample(),          run.landingPoints(), std::move(failures), run.branchResults(),
            run.maximumAltitude(), run.flightTime(),    run.failureMessage()};
}

/// @p run with the maximum altitude scaled by 1 + @p relative, the flight time moved by
/// @p seconds and the failure @p failure.
[[nodiscard]] MonteCarloRunResult withSummary(const MonteCarloRunResult& run, double relative,
                                              double seconds, std::optional<std::string> failure)
{
    return {run.sample(),
            run.landingPoints(),
            run.bodyFailures(),
            run.branchResults(),
            run.maximumAltitude() * (1.0 + relative),
            run.flightTime() + seconds,
            std::move(failure)};
}

/// The number of lines in which the changed @p expected differs from the unchanged @p actual.
[[nodiscard]] std::size_t linesOf(
    const MonteCarloRunResult& expected, const MonteCarloRunResult& actual,
    GoldenMonteCarloComparison comparison = GoldenMonteCarloComparison::PER_RUN)
{
    return QtRocket::Test::goldenMonteCarloRunDifferences(expected, actual, comparison).size();
}

/// The run @p index of the two-stage rocket's case (two landing bodies); a trajectory without
/// anything after a failure of the test.
[[nodiscard]] MonteCarloRunResult twoStageRun(std::size_t index)
{
    const std::optional<GoldenMonteCarloCase> golden = caseOrFail("two-stage-high-power");
    if (!golden.has_value() || golden->runs().size() < index)
    {
        ADD_FAILURE() << "no run " << index << " of the two-stage rocket";
        return {MonteCarloSample::nominal(0),
                {},
                std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::quiet_NaN(),
                std::nullopt};
    }
    return golden->runs()[index - 1];
}

// The comparison of a trajectory reports each change on a line of its own, and nothing within the
// tolerances; STRUCTURE leaves the numbers out.
TEST(MonteCarloGoldenMutation, EveryChangeOfATrajectoryIsReportedAndNothingWithinTheTolerance)
{
    const MonteCarloRunResult r = twoStageRun(3);
    ASSERT_EQ(r.landingPoints().size(), 2U);
    ASSERT_EQ(linesOf(r, r), 0U);
    const double east =
        QtRocket::Test::goldenMonteCarloLandingTolerance(r, r.landingPoints().front());
    EXPECT_EQ(linesOf(withEastMoved(r, 2 * east), r), 1U);
    EXPECT_EQ(linesOf(withEastMoved(r, 0.5 * east), r), 0U);
    EXPECT_EQ(linesOf(withEastMoved(r, 2 * east), r, GoldenMonteCarloComparison::STRUCTURE), 0U);
    EXPECT_EQ(linesOf(withAnotherBody(r, "another-body"), r), 1U);
    EXPECT_EQ(linesOf(withLandingPoints(r, {}), r), 1U);
    EXPECT_EQ(linesOf(withABodyFailure(r), r), 1U);
    const double cg = r.sample().getVariation(MonteCarloParameter::CG_AXIAL);
    EXPECT_EQ(linesOf(withSample(r, withVariation(r.sample(), MonteCarloParameter::CG_AXIAL,
                                                  nextUp(cg) - cg)),
                      r),
              1U);
    EXPECT_EQ(linesOf(withSummary(r, 2e-6, 0.0, std::nullopt), r), 1U);
    EXPECT_EQ(linesOf(withSummary(r, 5e-7, 5e-5, std::nullopt), r), 0U);
    EXPECT_EQ(linesOf(withSummary(r, 0.0, 2e-4, std::nullopt), r), 1U);
    EXPECT_EQ(linesOf(withSummary(r, 0.0, 0.0, "Simulation failed"), r), 1U);
}

// The metrics of a branch: a value beyond its tolerance (a relative 1e-6, a time 1e-4 s), a
// missing one and a branch's failure are reported, on a line each.
TEST(MonteCarloGoldenMutation, EveryChangeOfABranchIsReported)
{
    const MonteCarloRunResult r = twoStageRun(3);
    ASSERT_EQ(r.branchResults().size(), 2U);
    const double apogee = r.branchResults().front().getMetric(MonteCarloMetric::APOGEE_ALTITUDE);
    const double apogeeTime = r.branchResults().front().getMetric(MonteCarloMetric::TIME_TO_APOGEE);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::APOGEE_ALTITUDE, apogee * (1 + 2e-6)), r),
              1U);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::APOGEE_ALTITUDE, apogee * (1 + 5e-7)), r),
              0U);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::TIME_TO_APOGEE, apogeeTime + 2e-4), r), 1U);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::TIME_TO_APOGEE, apogeeTime + 5e-5), r), 0U);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::TIME_TO_APOGEE, std::nullopt), r), 1U);
    EXPECT_EQ(linesOf(withMetric(r, MonteCarloMetric::TIME_TO_APOGEE, apogeeTime, "Aborted"), r),
              1U);
    EXPECT_EQ(linesOf(withBranches(r, {}), r), 1U);
}

/// The two-stage case with its statistics changed by @p change.
template <typename Change>
[[nodiscard]] std::size_t statisticsLinesAfter(Change change)
{
    std::optional<GoldenMonteCarloCase> golden = caseOrFail("two-stage-high-power");
    if (!golden.has_value())
    {
        return 0;
    }
    const MonteCarloResult result = golden->result();
    change(*golden);
    return QtRocket::Test::goldenMonteCarloStatisticsDifferences(*golden, result).size();
}

void shiftAMean(GoldenMonteCarloCase& golden)
{
    golden.dispersion.at(1).meanEast = nextUp(golden.dispersion.at(1).meanEast);
}

/// The golden with the R50 of the first body scaled by 1 + @p relative.
struct ScaleARadius
{
    double relative;

    void operator()(GoldenMonteCarloCase& golden) const
    {
        golden.dispersion.at(0).containmentRadii.at(0).second *= 1.0 + relative;
    }
};

void shiftAMedian(GoldenMonteCarloCase& golden)
{
    golden.metrics.at(3).median = nextUp(golden.metrics.at(3).median);
}

void shiftAnEllipsesCentre(GoldenMonteCarloCase& golden)
{
    golden.dispersion.at(0).ellipses.at(2).ellipse.centerNorth =
        nextUp(golden.dispersion.at(0).ellipses.at(2).ellipse.centerNorth);
}

// The statistics: a value of + - * / and sqrt one ulp off is reported, one of hypot, atan2, cos or
// sin beyond a relative 1e-12, and nothing within it.
TEST(MonteCarloGoldenMutation, EveryChangeOfTheStatisticsIsReported)
{
    EXPECT_EQ(statisticsLinesAfter([](GoldenMonteCarloCase&) { }), 0U);
    EXPECT_EQ(statisticsLinesAfter(shiftAMean), 1U);
    EXPECT_EQ(statisticsLinesAfter(shiftAMedian), 1U);
    EXPECT_EQ(statisticsLinesAfter(shiftAnEllipsesCentre), 1U);
    EXPECT_EQ(statisticsLinesAfter(ScaleARadius{.relative = 1e-11}), 1U);
    EXPECT_EQ(statisticsLinesAfter(ScaleARadius{.relative = 1e-13}), 0U);
}

/// The lines in which the CSV @p actual differs from a golden whose CSV is @p expected.
[[nodiscard]] std::size_t csvLinesOf(std::string expected, std::string_view actual)
{
    GoldenMonteCarloCase golden;
    golden.csv = std::move(expected);
    return QtRocket::Test::goldenMonteCarloCsvDifferences(golden, actual).size();
}

// The CSV: a field of a column of doubles in Double.toString()'s form compares as its double
// (Java 17's longer digits of a few doubles are the same double), the range from the pad within a
// relative 1e-12; an integer and another text exactly; a line more or less, a field more and the
// last line's end are reported.
TEST(MonteCarloGoldenMutation, TheCsvComparisonReadsNumbersAsDoubles)
{
    const std::string expected =
        "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
        "\"0\",\"1.0\",\"2.0E-4\",\"nominal\"\n";
    EXPECT_EQ(csvLinesOf(expected, expected), 0U);
    EXPECT_EQ(csvLinesOf(expected,
                         "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                         "\"0\",\"1.0000000000000002\",\"0.00020\",\"nominal\"\n"),
              0U);
    EXPECT_EQ(csvLinesOf(expected,
                         "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                         "\"0\",\"1.00000000001\",\"2.0E-4\",\"nominal\"\n"),
              1U);
    EXPECT_EQ(
        csvLinesOf(expected,
                   "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                   "\"0\",\"1.0\",\"" +
                       QtRocket::Strings::javaDoubleToString(nextUp(2.0E-4)) + "\",\"nominal\"\n"),
        1U);
    EXPECT_EQ(csvLinesOf(expected,
                         "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                         "\"0\",\"1.0\",\"2.0E-4\",\"success\"\n"),
              1U);
    EXPECT_EQ(csvLinesOf(expected,
                         "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                         "\"0\",\"1.0\",\"2.0E-4\",\"nominal\",\"\"\n"),
              1U);
    EXPECT_EQ(csvLinesOf(expected, "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"), 1U);
    EXPECT_EQ(csvLinesOf(expected,
                         "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n"
                         "\"0\",\"1.0\",\"2.0E-4\",\"nominal\""),
              1U);
}

/// The lines in which a data line of the CSV with the columns run, range_from_pad_m, east_m and
/// status differs from "0", "1.0", "2.0E-4", "nominal" when it is @p line.
[[nodiscard]] std::size_t csvLinesOfTheLine(std::string_view line)
{
    const std::string header = "\"run\",\"range_from_pad_m\",\"east_m\",\"status\"\n";
    return csvLinesOf(header + "\"0\",\"1.0\",\"2.0E-4\",\"nominal\"\n",
                      header + std::string(line) + "\n");
}

// The CSV: only a double in Double.toString()'s form compares as its double. An integer column
// (Integer.toString()) compares exactly, so the run 0 written as a double is reported; so is a
// double that Double.parseDouble() reads but Double.toString() never writes (white space, a
// suffix, a sign '+'), in the range from the pad too.
TEST(MonteCarloGoldenMutation, TheCsvComparisonReadsOnlyDoublesAsDoubles)
{
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0","2.0E-4","nominal")"), 0U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0.0","1.0","2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"(" 0","1.0","2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0","2.0E-4d","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0"," 2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0","2.0E-4F","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","+1.0","2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0 ","2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.","2.0E-4","nominal")"), 1U);
    EXPECT_EQ(csvLinesOfTheLine(R"("0","1.0","2.0e-4","nominal")"), 1U);
}

}  // namespace
