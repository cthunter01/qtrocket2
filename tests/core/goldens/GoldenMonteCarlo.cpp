#include "goldens/GoldenMonteCarlo.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRunner.h"
#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MetricStatistics.h"
#include "QtRocket/simulation/montecarlo/MonteCarloAnalysis.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenStableSimulations.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

// ============================================================================== reading

/// A member of a table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class MonteCarloGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw MonteCarloGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw MonteCarloGoldenFormatError(std::format("{} is not a number", what));
    }
    return *number;
}

[[nodiscard]] double number(const Json& object, std::string_view key)
{
    return numberOf(member(object, key), key);
}

[[nodiscard]] std::string stringOf(const Json& value, std::string_view what)
{
    if (!value.is_string())
    {
        throw MonteCarloGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    return stringOf(member(object, key), key);
}

/// A string or null (Java's null).
[[nodiscard]] std::optional<std::string> optionalStringOf(const Json& value, std::string_view what)
{
    if (value.is_null())
    {
        return std::nullopt;
    }
    return stringOf(value, what);
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw MonteCarloGoldenFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

[[nodiscard]] int intOf(const Json& value, std::string_view what)
{
    return static_cast<int>(integerOf(value, what));
}

[[nodiscard]] int integer(const Json& object, std::string_view key)
{
    return intOf(member(object, key), key);
}

[[nodiscard]] bool boolean(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_boolean())
    {
        throw MonteCarloGoldenFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

/// Refuses @p value unless it is an array (of @p size elements, when given).
void requireArray(const Json& value, std::string_view what, std::optional<std::size_t> size = {})
{
    if (!value.is_array() || (size.has_value() && value.size() != *size))
    {
        throw MonteCarloGoldenFormatError(size.has_value()
                                              ? std::format("{} is not an array of {}", what, *size)
                                              : std::format("{} is not an array", what));
    }
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

[[nodiscard]] std::vector<std::string> stringsOf(const Json& value, std::string_view what)
{
    requireArray(value, what);
    std::vector<std::string> strings;
    strings.reserve(value.size());
    for (const Json& element : value)
    {
        strings.push_back(stringOf(element, what));
    }
    return strings;
}

/// The enumerator of @p all whose name (@p nameOf) is @p name.
template <typename Enum, std::size_t N, typename NameOf>
[[nodiscard]] Enum enumNamed(const std::array<Enum, N>& all, NameOf nameOf, std::string_view name,
                             std::string_view what)
{
    const auto found = std::ranges::find_if(all, [&](Enum e) { return nameOf(e) == name; });
    if (found == all.end())
    {
        throw MonteCarloGoldenFormatError(std::format("an unknown {} {}", what, name));
    }
    return *found;
}

[[nodiscard]] MonteCarloParameter parameterNamed(std::string_view name)
{
    return enumNamed(kAllMonteCarloParameters, monteCarloParameterName, name, "parameter");
}

[[nodiscard]] MonteCarloDistribution distributionNamed(std::string_view name)
{
    return enumNamed(kAllMonteCarloDistributions, monteCarloDistributionName, name, "distribution");
}

[[nodiscard]] MonteCarloMetric metricNamed(std::string_view name)
{
    return enumNamed(kAllMonteCarloMetrics, monteCarloMetricName, name, "metric");
}

/// (probability or sigma, value) pairs of the rows [p, v].
[[nodiscard]] std::vector<std::pair<double, double>> pairsOf(const Json&      value,
                                                             std::string_view what)
{
    requireArray(value, what);
    std::vector<std::pair<double, double>> pairs;
    for (const Json& row : value)
    {
        requireArray(row, what, 2);
        pairs.emplace_back(numberOf(row.at(0), what), numberOf(row.at(1), what));
    }
    return pairs;
}

[[nodiscard]] GoldenMonteCarloManifest manifestOf(const Json& document)
{
    GoldenMonteCarloManifest manifest;
    if (string(document, "schema") != "monte-carlo-manifest")
    {
        throw MonteCarloGoldenFormatError("not the manifest of the Monte Carlo goldens");
    }
    manifest.schemaVersion     = integer(document, "schemaVersion");
    const Json& openrocket     = member(document, "openrocket");
    manifest.openrocketCommit  = string(openrocket, "commit");
    manifest.openrocketVersion = string(openrocket, "version");
    manifest.dirty             = boolean(openrocket, "dirty");
    manifest.javaVersion       = string(openrocket, "javaVersion");
    manifest.timeStep          = number(document, "timeStep");
    manifest.parameters        = stringsOf(member(document, "parameters"), "parameters");
    manifest.metrics           = stringsOf(member(document, "metrics"), "metrics");
    for (const Json& fix : array(document, "toolFixes"))
    {
        manifest.toolFixes.push_back(intOf(fix, "toolFixes"));
    }
    for (const Json& entry : array(document, "cases"))
    {
        manifest.cases.push_back({.name = string(entry, "name"), .file = string(entry, "file")});
    }
    return manifest;
}

/// The settings of a case, made by the Builder as the generator made them.
[[nodiscard]] MonteCarloSettings settingsOf(const Json& settings, int& threadCount)
{
    threadCount = integer(settings, "threadCount");
    MonteCarloSettings::Builder builder(integer(settings, "seed"));
    builder.runCount(integer(settings, "runCount"));
    for (const Json& row : array(settings, "uncertainties"))
    {
        requireArray(row, "an uncertainty", 3);
        const MonteCarloParameter    parameter = parameterNamed(stringOf(row.at(0), "parameter"));
        const MonteCarloDistribution distribution =
            distributionNamed(stringOf(row.at(1), "distribution"));
        const double spread = numberOf(row.at(2), "spread");
        if (!isDistributionAvailable(distribution, parameter) ||
            !UncertaintySpec::isValidSpread(spread))
        {
            throw MonteCarloGoldenFormatError(
                std::format("an invalid uncertainty of {}", monteCarloParameterName(parameter)));
        }
        builder.uncertainty(parameter, distribution, spread);
    }
    Result<MonteCarloSettings> built = builder.build();
    if (!built.has_value())
    {
        throw MonteCarloGoldenFormatError(built.error().message);
    }
    return std::move(*built);
}

/// The sample of a trajectory: its run number, simulation seed and the 13 variations.
[[nodiscard]] MonteCarloSample sampleOf(const Json& run)
{
    const int          runNumber      = integer(run, "run");
    const std::int32_t simulationSeed = integer(run, "simulationSeed");
    const Json&        variations     = member(run, "variations");
    requireArray(variations, "variations", kMonteCarloParameterCount);
    MonteCarloSample::Variations values{};
    for (std::size_t i = 0; i < kMonteCarloParameterCount; i++)
    {
        values.at(i) = numberOf(variations.at(i), "a variation");
    }
    return MonteCarloSample::ofVariations(runNumber, simulationSeed, values);
}

[[nodiscard]] MonteCarloBranchResult branchOf(const Json& row)
{
    requireArray(row, "a branch", 5);
    const Json& values = row.at(3);
    requireArray(values, "a branch's metrics", kMonteCarloMetricCount);
    MonteCarloBranchResult::Metrics metrics{};
    for (std::size_t i = 0; i < kMonteCarloMetricCount; i++)
    {
        if (!values.at(i).is_null())
        {
            metrics.at(i) = numberOf(values.at(i), "a metric");
        }
    }
    return {stringOf(row.at(0), "a branch id"), intOf(row.at(1), "a branch index"),
            stringOf(row.at(2), "a branch name"), metrics,
            optionalStringOf(row.at(4), "a branch failure")};
}

/// A trajectory's result as OpenRocket's analysis extracted it.
[[nodiscard]] MonteCarloRunResult runOf(const Json& run)
{
    std::vector<LandingPoint> points;
    for (const Json& row : array(run, "landingPoints"))
    {
        requireArray(row, "a landing point", 5);
        points.emplace_back(stringOf(row.at(0), "a body id"), intOf(row.at(1), "a branch index"),
                            stringOf(row.at(2), "a branch name"), numberOf(row.at(3), "east"),
                            numberOf(row.at(4), "north"));
    }
    std::vector<LandingBodyFailure> failures;
    for (const Json& row : array(run, "bodyFailures"))
    {
        requireArray(row, "a body failure", 4);
        failures.emplace_back(stringOf(row.at(0), "a body id"), intOf(row.at(1), "a branch index"),
                              stringOf(row.at(2), "a branch name"),
                              stringOf(row.at(3), "a failure message"));
    }
    std::vector<MonteCarloBranchResult> branches;
    for (const Json& row : array(run, "branches"))
    {
        branches.push_back(branchOf(row));
    }
    return {sampleOf(run),
            std::move(points),
            std::move(failures),
            std::move(branches),
            number(run, "maximumAltitude"),
            number(run, "flightTime"),
            optionalStringOf(member(run, "failure"), "failure")};
}

[[nodiscard]] GoldenMonteCarloDispersion dispersionOf(const Json& object)
{
    GoldenMonteCarloDispersion dispersion;
    dispersion.bodyId               = string(object, "bodyId");
    dispersion.sampleCount          = integer(object, "sampleCount");
    dispersion.meanEast             = number(object, "meanEast");
    dispersion.meanNorth            = number(object, "meanNorth");
    dispersion.covarianceEastEast   = number(object, "covarianceEastEast");
    dispersion.covarianceNorthNorth = number(object, "covarianceNorthNorth");
    dispersion.covarianceEastNorth  = number(object, "covarianceEastNorth");
    dispersion.meanRangeFromPad     = number(object, "meanRangeFromPad");
    dispersion.meanBearing          = number(object, "meanBearing");
    dispersion.majorAxisBearing     = number(object, "majorAxisBearing");
    dispersion.containmentRadii =
        pairsOf(member(object, "containmentRadii"), "a containment radius");
    for (const Json& row : array(object, "ellipses"))
    {
        requireArray(row, "an ellipse", 6);
        dispersion.ellipses.push_back(
            {.sigma   = numberOf(row.at(0), "sigma"),
             .ellipse = {.centerEast  = numberOf(row.at(1), "centerEast"),
                         .centerNorth = numberOf(row.at(2), "centerNorth"),
                         .semiMajor   = numberOf(row.at(3), "semiMajor"),
                         .semiMinor   = numberOf(row.at(4), "semiMinor"),
                         .angle       = numberOf(row.at(5), "angle")}});
    }
    return dispersion;
}

[[nodiscard]] GoldenMonteCarloMetricStatistics metricStatisticsOf(const Json& row)
{
    requireArray(row, "a metric's statistics");
    if (row.size() != 4 && row.size() != 10)
    {
        throw MonteCarloGoldenFormatError("a metric's statistics is not an array of 4 or 10");
    }
    GoldenMonteCarloMetricStatistics statistics;
    statistics.branchId     = stringOf(row.at(0), "a branch id");
    statistics.metric       = metricNamed(stringOf(row.at(1), "a metric"));
    statistics.sampleCount  = intOf(row.at(2), "a sample count");
    statistics.missingCount = intOf(row.at(3), "a missing count");
    if ((row.size() == 10) != (statistics.sampleCount > 0))
    {
        throw MonteCarloGoldenFormatError("a metric's statistics does not match its count");
    }
    if (row.size() == 10)
    {
        statistics.minimum           = numberOf(row.at(4), "minimum");
        statistics.maximum           = numberOf(row.at(5), "maximum");
        statistics.mean              = numberOf(row.at(6), "mean");
        statistics.median            = numberOf(row.at(7), "median");
        statistics.standardDeviation = numberOf(row.at(8), "standardDeviation");
        statistics.quantiles         = pairsOf(row.at(9), "a quantile");
    }
    return statistics;
}

/// Reads the simulation and its options of a case.
void readSimulation(const Json& document, GoldenMonteCarloCase& golden)
{
    const Json& simulation       = member(document, "simulation");
    golden.simulationIndex       = static_cast<std::size_t>(integer(simulation, "index"));
    golden.simulationName        = string(simulation, "name");
    const Json& options          = member(document, "flightOptions");
    golden.timeStep              = number(options, "timeStep");
    golden.windModel             = string(options, "windModel");
    golden.windAverage           = number(options, "windAverage");
    golden.windDirection         = number(options, "windDirection");
    golden.windStandardDeviation = number(options, "windStandardDeviation");
    golden.windLevels            = integer(options, "windLevels");
}

/// Reads the result's lists and statistics of a case.
void readResult(const Json& document, GoldenMonteCarloCase& golden)
{
    for (const Json& row : array(document, "landingBodies"))
    {
        requireArray(row, "a landing body", 5);
        golden.landingBodies.push_back({.body   = LandingBody(stringOf(row.at(0), "a body id"),
                                                              intOf(row.at(1), "a branch index"),
                                                              stringOf(row.at(2), "a branch name")),
                                        .landed = intOf(row.at(3), "a landed count"),
                                        .failures = intOf(row.at(4), "a failure count")});
    }
    for (const Json& row : array(document, "flightBranches"))
    {
        requireArray(row, "a flight branch", 3);
        golden.flightBranches.emplace_back(stringOf(row.at(0), "a branch id"),
                                           intOf(row.at(1), "a branch index"),
                                           stringOf(row.at(2), "a branch name"));
    }
    for (const Json& object : array(document, "dispersion"))
    {
        golden.dispersion.push_back(dispersionOf(object));
    }
    for (const Json& row : array(document, "metrics"))
    {
        golden.metrics.push_back(metricStatisticsOf(row));
    }
}

[[nodiscard]] GoldenMonteCarloCase caseOf(const Json& document)
{
    GoldenMonteCarloCase golden;
    if (string(document, "schema") != "monte-carlo")
    {
        throw MonteCarloGoldenFormatError("not a case of the Monte Carlo goldens");
    }
    golden.schemaVersion = integer(document, "schemaVersion");
    golden.name          = string(document, "case");
    golden.description   = string(document, "description");
    golden.input         = string(document, "input");
    golden.example       = string(document, "example");
    readSimulation(document, golden);
    const int runCount =
        golden.settings.emplace(settingsOf(member(document, "settings"), golden.threadCount))
            .getRunCount();
    golden.trajectories.push_back(runOf(member(document, "nominal")));
    for (const Json& run : array(document, "runs"))
    {
        golden.trajectories.push_back(runOf(run));
    }
    if (golden.trajectories.size() != static_cast<std::size_t>(runCount) + 1)
    {
        throw MonteCarloGoldenFormatError(
            std::format("{} runs, not {}", golden.trajectories.size() - 1, runCount));
    }
    for (std::size_t i = 0; i < golden.trajectories.size(); i++)
    {
        if (golden.trajectories.at(i).sample().getRunNumber() != static_cast<int>(i))
        {
            throw MonteCarloGoldenFormatError(
                std::format("the trajectory {} is not the run {}", i,
                            golden.trajectories.at(i).sample().getRunNumber()));
        }
    }
    readResult(document, golden);
    golden.csv = string(document, "csv");
    return golden;
}

/// @p read of @p document, its format errors as ErrorCode::PARSE.
template <typename T, typename Reader>
[[nodiscard]] Result<T> parse(const Json& document, Reader read)
{
    try
    {
        return read(document);
    }
    catch (const MonteCarloGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

[[nodiscard]] Result<GoldenMonteCarloManifest> loadManifest()
{
    const Result<Json> document = loadGoldenJson(monteCarloGoldensDir() / "manifest.json");
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenMonteCarloManifest(*document);
}

// ============================================================================== comparing

/// Whether @p a and @p b are the same double (a NaN is a NaN; 0.0 is not -0.0).
[[nodiscard]] bool sameDouble(double a, double b)
{
    if (std::isnan(a) || std::isnan(b))
    {
        return std::isnan(a) && std::isnan(b);
    }
    return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// Whether @p actual is @p expected within @p tolerance (a NaN is a NaN, an infinity itself).
[[nodiscard]] bool within(double expected, double actual, double tolerance)
{
    if (!std::isfinite(expected) || !std::isfinite(actual))
    {
        return sameDouble(expected, actual);
    }
    return std::abs(actual - expected) <= tolerance;
}

/// The tolerance of a statistic that goes through hypot, atan2, cos or sin.
[[nodiscard]] double statisticTolerance(double expected)
{
    return std::max(kGoldenMonteCarloStatisticsRelative * std::abs(expected),
                    kGoldenMonteCarloStatisticsFloor);
}

/// Adds a line to @p lines when @p actual is not @p expected exactly.
void compareExactly(std::vector<std::string>& lines, std::string_view what, double expected,
                    double actual)
{
    if (!sameDouble(expected, actual))
    {
        lines.push_back(std::format("{}: {}, not {}", what, actual, expected));
    }
}

/// Adds a line to @p lines when @p actual is not @p expected within @p tolerance.
void compareWithin(std::vector<std::string>& lines, std::string_view what, double expected,
                   double actual, double tolerance)
{
    if (!within(expected, actual, tolerance))
    {
        lines.push_back(std::format("{}: {}, not {} (difference {:.3e}, tolerance {:.3e})", what,
                                    actual, expected, std::abs(actual - expected), tolerance));
    }
}

/// A text, or "null".
[[nodiscard]] std::string orNull(const std::optional<std::string>& text)
{
    return text.has_value() ? std::format(R"("{}")", *text) : std::string("null");
}

/// Whether a metric is a time (compared within kStableTimeAbsolute).
[[nodiscard]] bool isTimeMetric(MonteCarloMetric metric)
{
    return metric == MonteCarloMetric::TIME_TO_APOGEE || metric == MonteCarloMetric::FLIGHT_TIME;
}

/// The sample of a trajectory: exactly (it is Java's, replayed).
void compareSamples(std::vector<std::string>& lines, const std::string& prefix,
                    const MonteCarloSample& expected, const MonteCarloSample& actual)
{
    if (expected.getRunNumber() != actual.getRunNumber())
    {
        lines.push_back(std::format("{}the run number {}", prefix, actual.getRunNumber()));
    }
    if (expected.getSimulationSeed() != actual.getSimulationSeed())
    {
        lines.push_back(std::format("{}the simulation seed {}, not {}", prefix,
                                    actual.getSimulationSeed(), expected.getSimulationSeed()));
    }
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        compareExactly(
            lines, std::format("{}the variation of {}", prefix, monteCarloParameterName(parameter)),
            expected.getVariation(parameter), actual.getVariation(parameter));
    }
}

/// The landing points of a trajectory: their bodies exactly, their coordinates within the
/// landing tolerance (PER_RUN).
void compareLandingPoints(std::vector<std::string>& lines, const std::string& prefix,
                          const MonteCarloRunResult& expected, const MonteCarloRunResult& actual,
                          GoldenMonteCarloComparison comparison)
{
    const std::vector<LandingPoint>& e = expected.landingPoints();
    const std::vector<LandingPoint>& a = actual.landingPoints();
    if (e.size() != a.size())
    {
        lines.push_back(std::format("{}{} landing points, not {}", prefix, a.size(), e.size()));
        return;
    }
    for (std::size_t i = 0; i < e.size(); i++)
    {
        const LandingPoint& ep = e.at(i);
        const LandingPoint& ap = a.at(i);
        if (ep.bodyId() != ap.bodyId() || ep.branchIndex() != ap.branchIndex() ||
            ep.branchName() != ap.branchName())
        {
            lines.push_back(
                std::format(R"({}landing point {}: the body {} {} "{}", not {} {} "{}")", prefix, i,
                            ap.bodyId(), ap.branchIndex(), ap.branchName(), ep.bodyId(),
                            ep.branchIndex(), ep.branchName()));
            continue;
        }
        if (comparison == GoldenMonteCarloComparison::PER_RUN)
        {
            const double tolerance = goldenMonteCarloLandingTolerance(expected, ep);
            compareWithin(lines, std::format("{}{} lands east", prefix, ep.branchName()), ep.east(),
                          ap.east(), tolerance);
            compareWithin(lines, std::format("{}{} lands north", prefix, ep.branchName()),
                          ep.north(), ap.north(), tolerance);
        }
    }
}

/// The failed bodies of a trajectory: exactly.
void compareBodyFailures(std::vector<std::string>& lines, const std::string& prefix,
                         const MonteCarloRunResult& expected, const MonteCarloRunResult& actual)
{
    const std::vector<LandingBodyFailure>& e = expected.bodyFailures();
    const std::vector<LandingBodyFailure>& a = actual.bodyFailures();
    if (e.size() != a.size())
    {
        lines.push_back(std::format("{}{} failed bodies, not {}", prefix, a.size(), e.size()));
        return;
    }
    for (std::size_t i = 0; i < e.size(); i++)
    {
        if (!(e.at(i) == a.at(i)))
        {
            lines.push_back(std::format(
                R"({}failed body {}: {} {} "{}" "{}", not {} {} "{}" "{}")", prefix, i,
                a.at(i).bodyId(), a.at(i).branchIndex(), a.at(i).branchName(), a.at(i).message(),
                e.at(i).bodyId(), e.at(i).branchIndex(), e.at(i).branchName(), e.at(i).message()));
        }
    }
}

/// One branch's metrics: which there are exactly, their values within the stable-step
/// tolerances (PER_RUN).
void compareMetrics(std::vector<std::string>& lines, const std::string& prefix,
                    const MonteCarloBranchResult& expected, const MonteCarloBranchResult& actual,
                    GoldenMonteCarloComparison comparison)
{
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        const std::optional<double>& e = expected.metrics().at(ordinal(metric));
        const std::optional<double>& a = actual.metrics().at(ordinal(metric));
        const std::string            what =
            std::format("{}{} {}", prefix, expected.branchName(), monteCarloMetricName(metric));
        if (e.has_value() != a.has_value())
        {
            lines.push_back(std::format("{}: {}", what, e.has_value() ? "missing" : "there"));
            continue;
        }
        if (!e.has_value() || !a.has_value() || comparison == GoldenMonteCarloComparison::STRUCTURE)
        {
            continue;
        }
        const double tolerance =
            isTimeMetric(metric) ? kStableTimeAbsolute : kStableSummaryRelative * std::abs(*e);
        compareWithin(lines, what, *e, *a, tolerance);
    }
}

/// The branches of a trajectory: their identities and failures exactly, their metrics.
void compareBranches(std::vector<std::string>& lines, const std::string& prefix,
                     const MonteCarloRunResult& expected, const MonteCarloRunResult& actual,
                     GoldenMonteCarloComparison comparison)
{
    const std::vector<MonteCarloBranchResult>& e = expected.branchResults();
    const std::vector<MonteCarloBranchResult>& a = actual.branchResults();
    if (e.size() != a.size())
    {
        lines.push_back(std::format("{}{} branches, not {}", prefix, a.size(), e.size()));
        return;
    }
    for (std::size_t i = 0; i < e.size(); i++)
    {
        const MonteCarloBranchResult& eb = e.at(i);
        const MonteCarloBranchResult& ab = a.at(i);
        if (eb.branchId() != ab.branchId() || eb.branchIndex() != ab.branchIndex() ||
            eb.branchName() != ab.branchName())
        {
            lines.push_back(std::format(R"({}branch {}: {} {} "{}", not {} {} "{}")", prefix, i,
                                        ab.branchId(), ab.branchIndex(), ab.branchName(),
                                        eb.branchId(), eb.branchIndex(), eb.branchName()));
            continue;
        }
        if (eb.failureMessage() != ab.failureMessage())
        {
            lines.push_back(std::format("{}{} failed {}, not {}", prefix, eb.branchName(),
                                        orNull(ab.failureMessage()), orNull(eb.failureMessage())));
        }
        compareMetrics(lines, prefix, eb, ab, comparison);
    }
}

/// The result's landing bodies, flight branches and counts of the metric values: exactly.
void compareResultLists(std::vector<std::string>& lines, const GoldenMonteCarloCase& golden,
                        const MonteCarloResult& actual)
{
    const std::vector<LandingBody> bodies = actual.getLandingBodies();
    if (bodies.size() != golden.landingBodies.size())
    {
        lines.push_back(
            std::format("{} landing bodies, not {}", bodies.size(), golden.landingBodies.size()));
    }
    for (std::size_t i = 0; i < std::min(bodies.size(), golden.landingBodies.size()); i++)
    {
        const GoldenMonteCarloLandingBody& e = golden.landingBodies.at(i);
        const LandingBody&                 a = bodies.at(i);
        const int landed   = static_cast<int>(actual.getLandingPoints(a.bodyId()).size());
        const int failures = actual.getFailureCount(a.bodyId());
        if (!(e.body == a) || e.landed != landed || e.failures != failures)
        {
            lines.push_back(std::format(
                R"(landing body {}: {} {} "{}" landed {} failed {}, not {} {} "{}" landed {} )"
                "failed {}",
                i, a.bodyId(), a.branchIndex(), a.branchName(), landed, failures, e.body.bodyId(),
                e.body.branchIndex(), e.body.branchName(), e.landed, e.failures));
        }
    }
    if (actual.getFlightBranches() != golden.flightBranches)
    {
        lines.emplace_back("other flight branches");
    }
    for (const GoldenMonteCarloMetricStatistics& e : golden.metrics)
    {
        const int count   = static_cast<int>(actual.getMetricValues(e.branchId, e.metric).size());
        const int missing = actual.getMetricMissingCount(e.branchId, e.metric);
        if (count != e.sampleCount || missing != e.missingCount)
        {
            lines.push_back(std::format("{} {}: {} values and {} missing, not {} and {}",
                                        e.branchId, monteCarloMetricName(e.metric), count, missing,
                                        e.sampleCount, e.missingCount));
        }
    }
}

/// The statistics of one body's landing points.
void compareDispersion(std::vector<std::string>& lines, const GoldenMonteCarloDispersion& e,
                       const MonteCarloResult& result)
{
    const std::vector<LandingPoint> points = result.getLandingPoints(e.bodyId);
    if (std::cmp_not_equal(points.size(), e.sampleCount) || points.empty())
    {
        lines.push_back(
            std::format("{}: {} landing points, not {}", e.bodyId, points.size(), e.sampleCount));
        return;
    }
    const DispersionStatistics s  = DispersionStatistics::from(points);
    const std::string&         id = e.bodyId;
    const auto exactly            = [&](std::string_view what, double expected, double actual) {
        compareExactly(lines, std::format("{} {}", id, what), expected, actual);
    };
    const auto close = [&](std::string_view what, double expected, double actual) {
        compareWithin(lines, std::format("{} {}", id, what), expected, actual,
                      statisticTolerance(expected));
    };
    exactly("meanEast", e.meanEast, s.getMeanEast());
    exactly("meanNorth", e.meanNorth, s.getMeanNorth());
    exactly("covarianceEastEast", e.covarianceEastEast, s.getCovarianceEastEast());
    exactly("covarianceNorthNorth", e.covarianceNorthNorth, s.getCovarianceNorthNorth());
    exactly("covarianceEastNorth", e.covarianceEastNorth, s.getCovarianceEastNorth());
    close("meanRangeFromPad", e.meanRangeFromPad, s.getMeanRangeFromPad());
    close("meanBearing", e.meanBearing, s.getMeanBearing());
    close("majorAxisBearing", e.majorAxisBearing, s.getMajorAxisBearing());
    for (const auto& [probability, radius] : e.containmentRadii)
    {
        close(std::format("R({})", probability), radius, s.getContainmentRadius(probability));
    }
    for (const GoldenMonteCarloEllipse& ellipse : e.ellipses)
    {
        const DispersionStatistics::DispersionEllipse a = s.getEllipse(ellipse.sigma);
        const std::string sigma                         = std::format("ellipse({})", ellipse.sigma);
        exactly(sigma + " centerEast", ellipse.ellipse.centerEast, a.centerEast);
        exactly(sigma + " centerNorth", ellipse.ellipse.centerNorth, a.centerNorth);
        close(sigma + " semiMajor", ellipse.ellipse.semiMajor, a.semiMajor);
        close(sigma + " semiMinor", ellipse.ellipse.semiMinor, a.semiMinor);
        close(sigma + " angle", ellipse.ellipse.angle, a.angle);
    }
}

/// The statistics of one branch's values of one metric: exactly.
void compareMetricStatistics(std::vector<std::string>&               lines,
                             const GoldenMonteCarloMetricStatistics& e,
                             const MonteCarloResult&                 result)
{
    const std::vector<double> values = result.getMetricValues(e.branchId, e.metric);
    const std::string what = std::format("{} {}", e.branchId, monteCarloMetricName(e.metric));
    if (std::cmp_not_equal(values.size(), e.sampleCount))
    {
        lines.push_back(std::format("{}: {} values, not {}", what, values.size(), e.sampleCount));
        return;
    }
    if (values.empty())
    {
        return;
    }
    const MetricStatistics m = MetricStatistics::from(values);
    compareExactly(lines, what + " minimum", e.minimum, m.getMinimum());
    compareExactly(lines, what + " maximum", e.maximum, m.getMaximum());
    compareExactly(lines, what + " mean", e.mean, m.getMean());
    compareExactly(lines, what + " median", e.median, m.getMedian());
    compareExactly(lines, what + " standardDeviation", e.standardDeviation,
                   m.getStandardDeviation());
    for (const auto& [probability, quantile] : e.quantiles)
    {
        compareExactly(lines, std::format("{} P({})", what, probability), quantile,
                       m.getQuantile(probability));
    }
}

// ============================================================================== the CSV

/// The fields of one CSV line whose every field is quoted ("a","b ""c""").
[[nodiscard]] std::vector<std::string> csvFields(std::string_view line)
{
    std::vector<std::string> fields;
    std::string              field;
    bool                     quoted = false;
    for (std::size_t i = 0; i < line.size(); i++)
    {
        const char c = line[i];
        if (quoted)
        {
            if (c == '"' && i + 1 < line.size() && line[i + 1] == '"')
            {
                field += '"';
                i++;
            }
            else if (c == '"')
            {
                quoted = false;
            }
            else
            {
                field += c;
            }
        }
        else if (c == '"')
        {
            quoted = true;
        }
        else if (c == ',')
        {
            fields.push_back(std::move(field));
            field.clear();
        }
        else
        {
            field += c;
        }
    }
    fields.push_back(std::move(field));
    return fields;
}

/// The lines of @p text, each without its '\n' (none after the last).
[[nodiscard]] std::vector<std::string_view> csvLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty())
    {
        const std::size_t end = text.find('\n');
        lines.push_back(text.substr(0, end));
        if (end == std::string_view::npos)
        {
            break;
        }
        text.remove_prefix(end + 1);
    }
    return lines;
}

/// The columns of the export that are not Double.toString() values: the integers
/// (Integer.toString()) and the texts (LandingDispersionCsvExporter.java:82-104). Every other
/// column (the landing point's, the metrics' and the variations') holds doubles.
constexpr std::array<std::string_view, 10> kCsvExactColumns{"analysis_seed",
                                                            "configured_run_count",
                                                            "uncertainty_settings_si",
                                                            "run",
                                                            "simulation_seed",
                                                            "status",
                                                            "failure_message",
                                                            "branch_id",
                                                            "branch_index",
                                                            "branch_name"};

/// Removes the decimal digits at the front of @p rest; whether there was at least one.
[[nodiscard]] bool takeDigits(std::string_view& rest)
{
    const std::size_t end   = rest.find_first_not_of("0123456789");
    const std::size_t count = end == std::string_view::npos ? rest.size() : end;
    rest.remove_prefix(count);
    return count > 0;
}

/// Whether @p text has the form of Double.toString() of a finite double: an optional '-',
/// digits, '.', digits, and an optional exponent of 'E', an optional '-' and digits; so no white
/// space, no '+' and no suffix (which Double.parseDouble() would accept).
[[nodiscard]] bool hasDoubleToStringForm(std::string_view text)
{
    std::string_view rest = text;
    if (rest.starts_with('-'))
    {
        rest.remove_prefix(1);
    }
    if (!takeDigits(rest) || !rest.starts_with('.'))
    {
        return false;
    }
    rest.remove_prefix(1);
    if (!takeDigits(rest))
    {
        return false;
    }
    if (rest.starts_with('E'))
    {
        rest.remove_prefix(rest.starts_with("E-") ? 2 : 1);
        if (!takeDigits(rest))
        {
            return false;
        }
    }
    return rest.empty();
}

/// The difference of one field of a data line, or "": the same text; in a column of doubles
/// also two texts in Double.toString()'s form of the same double (JDK 17's longer digits of a few
/// doubles, see Strings::javaDoubleToString()), in the column range_from_pad_m within
/// kGoldenMonteCarloStatisticsRelative (it goes through hypot). An integer or a text compares
/// exactly.
[[nodiscard]] std::string csvFieldDifference(std::string_view column, const std::string& expected,
                                             const std::string& actual)
{
    if (expected == actual)
    {
        return {};
    }
    const bool doubles = std::ranges::find(kCsvExactColumns, column) == kCsvExactColumns.end() &&
                         hasDoubleToStringForm(expected) && hasDoubleToStringForm(actual);
    const std::optional<double> e =
        doubles ? Strings::javaParseDouble(expected) : std::optional<double>();
    const std::optional<double> a =
        doubles ? Strings::javaParseDouble(actual) : std::optional<double>();
    const bool same = e.has_value() && a.has_value() &&
                      (column == "range_from_pad_m" ? within(*e, *a, statisticTolerance(*e))
                                                    : sameDouble(*e, *a));
    return same ? std::string() : std::format(R"({} "{}", not "{}")", column, actual, expected);
}

}  // namespace

// ================================================================================ the case

const MonteCarloSettings& GoldenMonteCarloCase::monteCarloSettings() const
{
    if (!settings.has_value())
    {
        bug("a Monte Carlo golden without settings");
    }
    return settings.value();
}

const MonteCarloRunResult& GoldenMonteCarloCase::nominal() const
{
    if (trajectories.empty())
    {
        bug("a Monte Carlo golden without trajectories");
    }
    return trajectories.front();
}

std::span<const MonteCarloRunResult> GoldenMonteCarloCase::runs() const
{
    if (trajectories.empty())
    {
        bug("a Monte Carlo golden without trajectories");
    }
    return std::span<const MonteCarloRunResult>(trajectories).subspan(1);
}

std::vector<MonteCarloSample> GoldenMonteCarloCase::samples() const
{
    std::vector<MonteCarloSample> samples;
    for (const MonteCarloRunResult& run : runs())
    {
        samples.push_back(run.sample());
    }
    return samples;
}

MonteCarloResult GoldenMonteCarloCase::result() const
{
    return {monteCarloSettings(), nominal(),
            std::vector<MonteCarloRunResult>(runs().begin(), runs().end()), 0};
}

GoldenMonteCarloDesign::GoldenMonteCarloDesign()                                  = default;
GoldenMonteCarloDesign::GoldenMonteCarloDesign(GoldenMonteCarloDesign&&) noexcept = default;
GoldenMonteCarloDesign& GoldenMonteCarloDesign::operator=(GoldenMonteCarloDesign&&) noexcept =
    default;
GoldenMonteCarloDesign::~GoldenMonteCarloDesign() = default;

// ================================================================================ reading

std::filesystem::path monteCarloGoldensDir()
{
    return goldensDir() / "analysis" / "monte-carlo";
}

Result<GoldenMonteCarloManifest> parseGoldenMonteCarloManifest(const nlohmann::json& document)
{
    return parse<GoldenMonteCarloManifest>(document, manifestOf);
}

Result<GoldenMonteCarloCase> parseGoldenMonteCarloCase(const nlohmann::json& document)
{
    return parse<GoldenMonteCarloCase>(document, caseOf);
}

const Result<GoldenMonteCarloManifest>& goldenMonteCarloManifest()
{
    static const Result<GoldenMonteCarloManifest> kManifest = loadManifest();
    return kManifest;
}

Result<GoldenMonteCarloCase> loadGoldenMonteCarloCase(std::string_view name)
{
    const Result<GoldenMonteCarloManifest>& manifest = goldenMonteCarloManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const auto entry = std::ranges::find(manifest->cases, name, &GoldenMonteCarloCaseEntry::name);
    if (entry == manifest->cases.end())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("the Monte Carlo goldens have no case {}", name));
    }
    const Result<Json> document = loadGoldenJson(monteCarloGoldensDir() / entry->file);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenMonteCarloCase(*document);
}

// ================================================================================ flying

Result<GoldenMonteCarloDesign> setUpGoldenMonteCarloCase(const GoldenMonteCarloCase& golden)
{
    const GoldenExample* example = findGoldenExample(golden.example);
    if (example == nullptr)
    {
        return fail(ErrorCode::NOT_FOUND, std::format("no example {}", golden.example));
    }
    Result<LoadedDocument> loaded = loadSettledGoldenExample(*example);
    if (!loaded)
    {
        return std::unexpected(loaded.error());
    }
    GoldenMonteCarloDesign design;
    design.document = std::move(loaded->document);
    if (golden.simulationIndex >= design.document->getSimulationCount())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("{} has no simulation {}", golden.example, golden.simulationIndex));
    }
    design.simulation = design.document->getSimulation(golden.simulationIndex);
    if (design.simulation->getName() != golden.simulationName)
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format(R"(the simulation {} is "{}", not "{}")", golden.simulationIndex,
                                design.simulation->getName(), golden.simulationName));
    }
    // tools/openrocket-goldens' SimulationDumper: the stable step, no turbulence.
    SimulationOptions& options = design.simulation->getOptions();
    options.setTimeStep(golden.timeStep);
    options.getAverageWindModel().setStandardDeviation(0);
    for (MultiLevelPinkNoiseWindModel::LevelWindModel* level :
         options.getMultiLevelWindModel().getLevels())
    {
        level->setStandardDeviation(0);
    }
    const PinkNoiseWindModel& average = options.getAverageWindModel();
    if (windModelTypeName(options.getWindModelType()) != golden.windModel ||
        !sameDouble(average.getAverage(), golden.windAverage) ||
        !sameDouble(average.getDirection(), golden.windDirection) ||
        !sameDouble(average.getStandardDeviation(), golden.windStandardDeviation) ||
        options.getMultiLevelWindModel().getLevels().size() !=
            static_cast<std::size_t>(golden.windLevels))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("the wind of {} is not the golden's", golden.example));
    }
    return design;
}

Result<MonteCarloResult> runGoldenMonteCarloCase(const GoldenMonteCarloCase& golden,
                                                 const Simulation& simulation, std::size_t threads)
{
    Result<MonteCarloAnalysis> analysis =
        MonteCarloAnalysis::create(simulation, golden.monteCarloSettings(), golden.samples());
    if (!analysis)
    {
        return std::unexpected(analysis.error());
    }
    SimulationRunner runner(threads);
    return analysis->runOn(runner);
}

// ================================================================================ comparing

double goldenMonteCarloLandingTolerance(const MonteCarloRunResult& expected,
                                        const LandingPoint&        point)
{
    const double altitude =
        std::isfinite(expected.maximumAltitude()) ? std::abs(expected.maximumAltitude()) : 0.0;
    return kStableSummaryRelative * std::max(altitude, std::hypot(point.east(), point.north()));
}

std::vector<std::string> goldenMonteCarloRunDifferences(const MonteCarloRunResult& expected,
                                                        const MonteCarloRunResult& actual,
                                                        GoldenMonteCarloComparison comparison)
{
    std::vector<std::string> lines;
    const std::string        prefix = std::format("run {}: ", expected.sample().getRunNumber());
    compareSamples(lines, prefix, expected.sample(), actual.sample());
    if (expected.failureMessage() != actual.failureMessage())
    {
        lines.push_back(std::format("{}failed {}, not {}", prefix, orNull(actual.failureMessage()),
                                    orNull(expected.failureMessage())));
    }
    if (comparison == GoldenMonteCarloComparison::PER_RUN)
    {
        compareWithin(lines, prefix + "maximumAltitude", expected.maximumAltitude(),
                      actual.maximumAltitude(),
                      kStableSummaryRelative * std::abs(expected.maximumAltitude()));
        compareWithin(lines, prefix + "flightTime", expected.flightTime(), actual.flightTime(),
                      kStableTimeAbsolute);
    }
    compareLandingPoints(lines, prefix, expected, actual, comparison);
    compareBodyFailures(lines, prefix, expected, actual);
    compareBranches(lines, prefix, expected, actual, comparison);
    return lines;
}

std::vector<std::string> goldenMonteCarloDifferences(const GoldenMonteCarloCase& golden,
                                                     const MonteCarloResult&     actual,
                                                     GoldenMonteCarloComparison  comparison)
{
    std::vector<std::string> lines;
    if (!(actual.getSettings() == golden.monteCarloSettings()))
    {
        lines.emplace_back("other settings");
    }
    if (actual.getRunResults().size() != golden.runs().size())
    {
        lines.push_back(
            std::format("{} runs, not {}", actual.getRunResults().size(), golden.runs().size()));
        return lines;
    }
    const auto add = [&lines](std::vector<std::string> more) {
        lines.insert(lines.end(), more.begin(), more.end());
    };
    add(goldenMonteCarloRunDifferences(golden.nominal(), actual.getNominalResult(), comparison));
    for (std::size_t i = 0; i < golden.runs().size(); i++)
    {
        add(goldenMonteCarloRunDifferences(golden.runs()[i], actual.getRunResults().at(i),
                                           comparison));
    }
    compareResultLists(lines, golden, actual);
    return lines;
}

std::vector<std::string> goldenMonteCarloStatisticsDifferences(const GoldenMonteCarloCase& golden,
                                                               const MonteCarloResult&     result)
{
    std::vector<std::string> lines;
    for (const GoldenMonteCarloDispersion& dispersion : golden.dispersion)
    {
        compareDispersion(lines, dispersion, result);
    }
    for (const GoldenMonteCarloMetricStatistics& metric : golden.metrics)
    {
        compareMetricStatistics(lines, metric, result);
    }
    return lines;
}

std::vector<std::string> goldenMonteCarloCsvDifferences(const GoldenMonteCarloCase& golden,
                                                        std::string_view            csv)
{
    std::vector<std::string>            lines;
    const std::vector<std::string_view> expected = csvLines(golden.csv);
    const std::vector<std::string_view> actual   = csvLines(csv);
    if (golden.csv.ends_with('\n') != csv.ends_with('\n'))
    {
        lines.emplace_back("the last line's end");
    }
    if (expected.size() != actual.size())
    {
        lines.push_back(std::format("{} lines, not {}", actual.size(), expected.size()));
        return lines;
    }
    if (expected.empty())
    {
        return lines;
    }
    const std::vector<std::string> header = csvFields(expected.front());
    if (actual.front() != expected.front())
    {
        lines.push_back(std::format(R"(the header "{}")", actual.front()));
        return lines;
    }
    for (std::size_t row = 1; row < expected.size(); row++)
    {
        const std::vector<std::string> e = csvFields(expected.at(row));
        const std::vector<std::string> a = csvFields(actual.at(row));
        if (e.size() != header.size() || a.size() != header.size())
        {
            lines.push_back(std::format("line {}: {} fields, not {}", row + 1, a.size(), e.size()));
            continue;
        }
        for (std::size_t column = 0; column < header.size(); column++)
        {
            const std::string difference =
                csvFieldDifference(header.at(column), e.at(column), a.at(column));
            if (!difference.empty())
            {
                lines.push_back(std::format("line {}: {}", row + 1, difference));
            }
        }
    }
    return lines;
}

}  // namespace QtRocket::Test
