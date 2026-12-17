#pragma once

// The Monte Carlo goldens: OpenRocket's landing-dispersion (Monte Carlo) analysis of example
// designs at the stable step without turbulence, which tools/openrocket-analysis (family
// monte-carlo) writes into tests/data/goldens/analysis/monte-carlo/ (its README.md says how they
// are made and what they hold). Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests
// of the Monte Carlo dialogs compare with the same results. monte_carlo_golden_tests.cpp replays
// every case on QtRocket's MonteCarloAnalysis and compares (MonteCarloGolden), and compares the
// statistics and the CSV export of OpenRocket's own results (MonteCarloGoldenTables).
//
// manifest.json (GoldenMonteCarloManifest): OpenRocket's commit, the stable time step, the names of
// the parameters and the metrics in their order, the tool fixes (none) and the cases.
//
// <case>.json (GoldenMonteCarloCase): the example and its simulation with the stable options it
// flew with, the analysis' settings, and per trajectory (the nominal one and every run) its sample
// (the simulation seed and every parameter's variation, exactly: QtRocket replays Java's samples,
// decision U-M7-2) and what the analysis extracted of its flight (the failure, the maximum altitude
// and the flight time, the landing points, the failed bodies, every branch's metrics); then the
// result's landing bodies and flight branches, the statistics of the landing points of every body
// and of the values of every branch's metrics (DispersionStatistics and MetricStatistics of these
// very values), and the CSV export of the result (LandingDispersionCsvExport).
//
// Numbers are OpenRocket's to the last bit (Double.toString(), which reads back as the same
// double); NaN is the string "NaN".
//
// The comparisons (tolerances O-M7-10):
// - A replayed trajectory (goldenMonteCarloRunDifferences()): its sample exactly (it is Java's),
//   its failure, landing points' bodies, failed bodies and branches exactly, and its numbers
//   within the stable-step tolerances of GoldenStableSimulations.h (the flights are fresh flights
//   at 0.01 s without turbulence): a time (the flight time, the time to apogee) within
//   kStableTimeAbsolute, another number within kStableSummaryRelative of its scale (itself; a
//   landing coordinate: the larger of the trajectory's maximum altitude and its distance from the
//   pad). GoldenMonteCarloComparison::STRUCTURE compares the structure alone (see
//   monte_carlo_golden_tests.cpp for which case is compared how, and why).
// - The statistics of OpenRocket's landing points and metric values
//   (goldenMonteCarloStatisticsDifferences()): exactly what only + - * / and sqrt compute (the
//   counts, the means, the covariances, the ellipses' centres, every MetricStatistics value),
//   within kGoldenMonteCarloStatisticsRelative what goes through hypot, atan2, cos or sin (the
//   ranges, the bearings, the containment radii, the ellipses' axes and angle).
// - The CSV export of OpenRocket's result (goldenMonteCarloCsvDifferences()): the same lines and
//   fields; an integer or a text exactly; a double (the landing point's, the metrics' and the
//   variations' columns) in Double.toString()'s form, the same double (Java 17 prints a few
//   doubles with more digits than QtRocket: Strings::javaDoubleToString()), the range from the
//   pad, a Math.hypot, within kGoldenMonteCarloStatisticsRelative.

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class OpenRocketDocument;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The schema version of the Monte Carlo goldens (MonteCarloGoldens.SCHEMA_VERSION).
inline constexpr int kGoldenMonteCarloSchemaVersion = 1;

/// The relative tolerance of a statistic that goes through hypot, atan2, cos or sin, and of the
/// CSV's range from the pad (O-M7-10).
inline constexpr double kGoldenMonteCarloStatisticsRelative = 1e-12;

/// The absolute floor of that tolerance, for a value that is zero but for rounding (a bearing,
/// an angle).
inline constexpr double kGoldenMonteCarloStatisticsFloor = 1e-14;

/// A landing body of OpenRocket's result (MonteCarloResult::getLandingBodies(), in its order),
/// with the number of its landing points (getLandingPoints()) and of the runs in which it did not
/// land (getFailureCount()).
struct GoldenMonteCarloLandingBody
{
    LandingBody body;
    int         landed{0};
    int         failures{0};
};

/// A covariance ellipse of the statistics: its sigma and the ellipse.
struct GoldenMonteCarloEllipse
{
    double                                  sigma{0.0};
    DispersionStatistics::DispersionEllipse ellipse;
};

/// DispersionStatistics of the landing points of one body (each body that has one).
struct GoldenMonteCarloDispersion
{
    std::string bodyId;
    int         sampleCount{0};
    double      meanEast{0.0};
    double      meanNorth{0.0};
    double      covarianceEastEast{0.0};
    double      covarianceNorthNorth{0.0};
    double      covarianceEastNorth{0.0};
    double      meanRangeFromPad{0.0};
    double      meanBearing{0.0};
    double      majorAxisBearing{0.0};
    /// (probability, radius) of getContainmentRadius(): 0.5, 0.9 and 0.95.
    std::vector<std::pair<double, double>> containmentRadii;
    /// getEllipse() at the sigmas 1, 2 and 3.
    std::vector<GoldenMonteCarloEllipse> ellipses;
};

/// MetricStatistics of the values of one metric of one flight branch (every branch and metric),
/// with the counts of MonteCarloResult::getMetricValues() and getMetricMissingCount(). The
/// statistics are there only when there is a value (sampleCount > 0).
struct GoldenMonteCarloMetricStatistics
{
    std::string      branchId;
    MonteCarloMetric metric{MonteCarloMetric::APOGEE_ALTITUDE};
    int              sampleCount{0};
    int              missingCount{0};
    double           minimum{0.0};
    double           maximum{0.0};
    double           mean{0.0};
    double           median{0.0};
    double           standardDeviation{0.0};
    /// (probability, value) of getQuantile(): 0.05 and 0.95.
    std::vector<std::pair<double, double>> quantiles;
};

/// <case>.json.
struct GoldenMonteCarloCase
{
    int         schemaVersion{0};
    std::string name;         ///< "simple-default-spreads"
    std::string description;  ///< what the case does, in words
    std::string input;    ///< the goldens' input of the example: "example-a-simple-model-rocket"
    std::string example;  ///< its file in data/examples: "A simple model rocket.ork"
    std::size_t simulationIndex{0};
    std::string simulationName;
    /// The options the simulation flew with (the stable ones: tools/openrocket-goldens'
    /// SimulationDumper): the time step, the wind model ("AVERAGE" or "MULTI_LEVEL"), the average
    /// wind's speed, direction and standard deviation, the number of levels of the multi-level
    /// model (each with a standard deviation of 0).
    double      timeStep{0.0};
    std::string windModel;
    double      windAverage{0.0};
    double      windDirection{0.0};
    double      windStandardDeviation{0.0};
    int         windLevels{0};
    /// The analysis' settings (made by MonteCarloSettings' Builder from the case's numbers),
    /// and the thread count OpenRocket ran it with (1: QtRocket's settings have none).
    std::optional<MonteCarloSettings> settings;
    int                               threadCount{0};
    /// Every trajectory: the nominal one first (run 0), then the runs 1 to the run count in
    /// order (the trajectory's index in MonteCarloAnalysis).
    std::vector<MonteCarloRunResult>              trajectories;
    std::vector<GoldenMonteCarloLandingBody>      landingBodies;
    std::vector<MonteCarloFlightBranch>           flightBranches;
    std::vector<GoldenMonteCarloDispersion>       dispersion;
    std::vector<GoldenMonteCarloMetricStatistics> metrics;
    /// The CSV export of the result, as OpenRocket wrote it on Linux ('\n' line ends).
    std::string csv;

    /// The settings (BugError when there are none: a case that did not parse).
    [[nodiscard]] const MonteCarloSettings& monteCarloSettings() const;

    /// The nominal trajectory's result.
    [[nodiscard]] const MonteCarloRunResult& nominal() const;

    /// The runs' results, run n at index n - 1.
    [[nodiscard]] std::span<const MonteCarloRunResult> runs() const;

    /// The runs' samples, run n at index n - 1: what MonteCarloAnalysis::create() replays.
    [[nodiscard]] std::vector<MonteCarloSample> samples() const;

    /// OpenRocket's result as a MonteCarloResult (an elapsed time of 0).
    [[nodiscard]] MonteCarloResult result() const;
};

/// A case of the manifest and its file.
struct GoldenMonteCarloCaseEntry
{
    std::string name;
    std::string file;  ///< relative to monteCarloGoldensDir()
};

/// manifest.json.
struct GoldenMonteCarloManifest
{
    int         schemaVersion{0};
    std::string openrocketCommit;
    std::string openrocketVersion;
    bool        dirty{false};
    std::string javaVersion;
    /// The stable time step of every case.
    double timeStep{0.0};
    /// MonteCarloParameter.values() and MonteCarloMetric.values(), by name, in Java's order.
    std::vector<std::string> parameters;
    std::vector<std::string> metrics;
    /// The OpenRocket bugs whose fixes the tool applies (none).
    std::vector<int>                       toolFixes;
    std::vector<GoldenMonteCarloCaseEntry> cases;
};

/// tests/data/goldens/analysis/monte-carlo in the source tree.
[[nodiscard]] std::filesystem::path monteCarloGoldensDir();

/// Reads a parsed manifest.json (ErrorCode::PARSE when a member is missing or of the wrong type).
[[nodiscard]] Result<GoldenMonteCarloManifest> parseGoldenMonteCarloManifest(
    const nlohmann::json& document);

/// Reads a parsed <case>.json (ErrorCode::PARSE as parseGoldenMonteCarloManifest(), also for an
/// unknown parameter, distribution or metric, settings the Builder refuses, or a trajectory out
/// of its order).
[[nodiscard]] Result<GoldenMonteCarloCase> parseGoldenMonteCarloCase(
    const nlohmann::json& document);

/// manifest.json, read once per process.
[[nodiscard]] const Result<GoldenMonteCarloManifest>& goldenMonteCarloManifest();

/// The file of the case @p name of the manifest, read and parsed (ErrorCode::NOT_FOUND when the
/// manifest has no such case).
[[nodiscard]] Result<GoldenMonteCarloCase> loadGoldenMonteCarloCase(std::string_view name);

/// A case's design: the example, loaded and settled as loadSettledGoldenExample() loads it, and
/// its simulation with the case's stable options.
struct GoldenMonteCarloDesign
{
    std::unique_ptr<OpenRocketDocument> document;
    std::shared_ptr<Simulation>         simulation;

    GoldenMonteCarloDesign();
    GoldenMonteCarloDesign(GoldenMonteCarloDesign&&) noexcept;
    GoldenMonteCarloDesign& operator=(GoldenMonteCarloDesign&&) noexcept;
    GoldenMonteCarloDesign(const GoldenMonteCarloDesign&)            = delete;
    GoldenMonteCarloDesign& operator=(const GoldenMonteCarloDesign&) = delete;
    ~GoldenMonteCarloDesign();
};

/// Sets @p golden's design up as the generator does: the example loaded and settled, its
/// simulation (which must have the golden's name) with a time step of the golden's and the
/// standard deviation of every wind model 0. An Error when the example does not load, has no such
/// simulation, or its wind does not end up as the golden's (model, average speed, direction,
/// standard deviation, levels).
[[nodiscard]] Result<GoldenMonteCarloDesign> setUpGoldenMonteCarloCase(
    const GoldenMonteCarloCase& golden);

/// Replays @p golden on @p simulation: MonteCarloAnalysis::create() with the golden's settings
/// and samples (Java's), run on a SimulationRunner of @p threads threads (MonteCarloAnalysis::
/// runOn()). The analysis' failure (a refused extension, a cancellation) as its Error; an
/// exception of a trajectory passes on.
[[nodiscard]] Result<MonteCarloResult> runGoldenMonteCarloCase(const GoldenMonteCarloCase& golden,
                                                               const Simulation& simulation,
                                                               std::size_t       threads);

/// How a replayed trajectory is compared with OpenRocket's.
enum class GoldenMonteCarloComparison
{
    /// Everything: the structure exactly and the numbers within the stable-step tolerances.
    PER_RUN,
    /// The structure alone: the sample, the failure, the landing points' bodies, the failed
    /// bodies and the branches (ids, indices, names, failures, which metrics there are).
    STRUCTURE,
};

/// The tolerance of a landing coordinate of @p expected: kStableSummaryRelative of the larger of
/// the trajectory's maximum altitude and the coordinate's point's distance from the pad.
[[nodiscard]] double goldenMonteCarloLandingTolerance(const MonteCarloRunResult& expected,
                                                      const LandingPoint&        point);

/// What differs between OpenRocket's trajectory @p expected and the replayed @p actual, one line
/// each, prefixed with "run <n>: " (none: the same as far as @p comparison compares, see the top
/// of this file).
[[nodiscard]] std::vector<std::string> goldenMonteCarloRunDifferences(
    const MonteCarloRunResult& expected, const MonteCarloRunResult& actual,
    GoldenMonteCarloComparison comparison);

/// What differs between @p golden and the replayed @p actual, one line each: the settings
/// (exactly), the number of runs, every trajectory (goldenMonteCarloRunDifferences()), and the
/// result's landing bodies with their counts, its flight branches and the counts of every
/// branch's metric values (all exactly).
[[nodiscard]] std::vector<std::string> goldenMonteCarloDifferences(
    const GoldenMonteCarloCase& golden, const MonteCarloResult& actual,
    GoldenMonteCarloComparison comparison);

/// What differs between @p golden's statistics and those QtRocket computes of @p result's landing
/// points and metric values (DispersionStatistics, MetricStatistics), one line each, at the
/// tolerances of the top of this file. Meant for OpenRocket's own result
/// (GoldenMonteCarloCase::result()): the statistics of the same values.
[[nodiscard]] std::vector<std::string> goldenMonteCarloStatisticsDifferences(
    const GoldenMonteCarloCase& golden, const MonteCarloResult& result);

/// What differs between @p golden's CSV export and @p csv, one line each (see the top of this
/// file).
[[nodiscard]] std::vector<std::string> goldenMonteCarloCsvDifferences(
    const GoldenMonteCarloCase& golden, std::string_view csv);

}  // namespace QtRocket::Test
