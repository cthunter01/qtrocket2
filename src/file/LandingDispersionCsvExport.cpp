#include "QtRocket/file/LandingDispersionCsvExport.h"

#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <optional>
#include <ostream>
#include <source_location>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloFlightBranch.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// The fields of one line, before they are quoted.
using Fields = std::vector<std::string>;

/// How many fields a line has: thirteen, one per metric and one per parameter.
constexpr std::size_t kFieldCount = 13 + kMonteCarloMetricCount + kMonteCarloParameterCount;

/// Java's parameterUnit(): what a variation of @p parameter is measured in.
[[nodiscard]] std::string_view parameterUnit(MonteCarloParameter parameter)
{
    if (isRelative(parameter))
    {
        return "relative";
    }
    switch (parameter)
    {
        case MonteCarloParameter::WIND_SPEED:
            return "m_per_s";
        case MonteCarloParameter::WIND_DIRECTION:
        case MonteCarloParameter::LAUNCH_GUIDE_ANGLE:
        case MonteCarloParameter::LAUNCH_GUIDE_DIRECTION:
            return "rad";
        case MonteCarloParameter::CG_AXIAL:
            return "m";
        case MonteCarloParameter::IGNITION_DELAY:
        case MonteCarloParameter::DEPLOYMENT_DELAY:
            return "s";
        case MonteCarloParameter::AIR_DENSITY:
        case MonteCarloParameter::TOTAL_MASS:
        case MonteCarloParameter::AXIAL_DRAG:
        case MonteCarloParameter::NORMAL_FORCE:
        case MonteCarloParameter::THRUST:
        case MonteCarloParameter::RECOVERY_DRAG:
            break;
    }
    // Java's IllegalStateException (the relative parameters returned above).
    bug(std::format("Missing CSV unit for parameter {}", monteCarloParameterName(parameter)));
}

/// Java's metricUnit(): what the values of @p metric are measured in.
[[nodiscard]] std::string_view metricUnit(MonteCarloMetric metric)
{
    switch (metric)
    {
        case MonteCarloMetric::APOGEE_ALTITUDE:
            return "m";
        case MonteCarloMetric::MAXIMUM_VELOCITY:
        case MonteCarloMetric::LANDING_VELOCITY:
            return "m_per_s";
        case MonteCarloMetric::MAXIMUM_MACH:
            return "coefficient";
        case MonteCarloMetric::MAXIMUM_ACCELERATION:
            return "m_per_s2";
        case MonteCarloMetric::TIME_TO_APOGEE:
        case MonteCarloMetric::FLIGHT_TIME:
            return "s";
    }
    QTROCKET_UNREACHABLE();
}

/// Java's writeHeader()'s fields.
[[nodiscard]] Fields headerFields()
{
    Fields fields{"analysis_seed",
                  "configured_run_count",
                  "uncertainty_settings_si",
                  "run",
                  "simulation_seed",
                  "status",
                  "failure_message",
                  "branch_id",
                  "branch_index",
                  "branch_name",
                  "east_m",
                  "north_m",
                  "range_from_pad_m"};
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        fields.push_back(std::format("{}_{}", Strings::toLower(monteCarloMetricName(metric)),
                                     metricUnit(metric)));
    }
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        fields.push_back(std::format("{}_delta_{}",
                                     Strings::toLower(monteCarloParameterName(parameter)),
                                     parameterUnit(parameter)));
    }
    return fields;
}

/// Java's encodeSettings(): the uncertainties of @p settings as
/// "<PARAMETER>:<DISTRIBUTION>:<spread>", joined by ';', in the parameters' order.
[[nodiscard]] std::string encodeSettings(const MonteCarloSettings& settings)
{
    std::string encoded;
    for (const auto& [parameter, uncertainty] : settings.getUncertainties())
    {
        if (!encoded.empty())
        {
            encoded += ';';
        }
        encoded += std::format("{}:{}:{}", monteCarloParameterName(parameter),
                               monteCarloDistributionName(uncertainty.distribution()),
                               Strings::javaDoubleToString(uncertainty.spread()));
    }
    return encoded;
}

/// Java's status(): the status of a row of @p run whose branch result is @p branch (null: none)
/// and whose failure is @p failure.
[[nodiscard]] std::string_view status(const MonteCarloRunResult&        run,
                                      const MonteCarloBranchResult*     branch,
                                      const std::optional<std::string>& failure)
{
    if (failure.has_value())
    {
        return "failed";
    }
    if (branch == nullptr)
    {
        return "missing_branch";
    }
    return run.sample().getRunNumber() == 0 ? "nominal" : "success";
}

/// Java's finiteOrEmpty(): @p value as Double.toString() writes it, or empty when it is not
/// finite.
[[nodiscard]] std::string finiteOrEmpty(double value)
{
    return std::isfinite(value) ? Strings::javaDoubleToString(value) : std::string();
}

/// The fields every row starts with (Java: what writeRow() takes from the result's settings).
struct RowContext
{
    std::string_view seed;
    std::string_view runCount;
    std::string_view settings;
};

/// Java's writeRow()'s fields: the row of @p run and @p branch (null: the result has no flight
/// branch), whose landing point is @p point (null: none).
[[nodiscard]] Fields rowFields(const RowContext& context, const MonteCarloRunResult& run,
                               const MonteCarloFlightBranch* branch, const LandingPoint* point)
{
    Fields fields;
    fields.reserve(kFieldCount);
    fields.emplace_back(context.seed);
    fields.emplace_back(context.runCount);
    fields.emplace_back(context.settings);
    fields.push_back(std::to_string(run.sample().getRunNumber()));
    fields.push_back(std::to_string(run.sample().getSimulationSeed()));
    const MonteCarloBranchResult* branchResult =
        branch == nullptr ? nullptr : run.getBranchResult(branch->branchId());
    std::optional<std::string> failure = run.failureMessage();
    if (!failure.has_value() && branchResult != nullptr)
    {
        failure = branchResult->failureMessage();
    }
    fields.emplace_back(status(run, branchResult, failure));
    fields.push_back(Strings::toValidUtf8(failure.value_or(std::string())));
    fields.push_back(branch == nullptr ? std::string() : Strings::toValidUtf8(branch->branchId()));
    const int branchIndex = branchResult == nullptr ? -1 : branchResult->branchIndex();
    fields.push_back(branchIndex < 0 ? std::string() : std::to_string(branchIndex));
    fields.push_back(branch == nullptr ? std::string()
                                       : Strings::toValidUtf8(branch->branchName()));
    fields.push_back(point == nullptr ? std::string() : Strings::javaDoubleToString(point->east()));
    fields.push_back(point == nullptr ? std::string()
                                      : Strings::javaDoubleToString(point->north()));
    fields.push_back(point == nullptr ? std::string()
                                      : Strings::javaDoubleToString(point->rangeFromPad()));
    for (const MonteCarloMetric metric : kAllMonteCarloMetrics)
    {
        fields.push_back(branchResult == nullptr ? std::string()
                                                 : finiteOrEmpty(branchResult->getMetric(metric)));
    }
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        fields.push_back(Strings::javaDoubleToString(run.sample().getVariation(parameter)));
    }
    return fields;
}

/// Java's writeFields(): @p fields quoted, each quote doubled, separated by commas, and the line
/// end ('\n'; Java: System.lineSeparator()), written to @p stream; false when the stream fails.
[[nodiscard]] bool writeFields(std::ostream& stream, const Fields& fields)
{
    std::string line;
    for (const std::string& field : fields)
    {
        if (!line.empty())
        {
            line += ',';
        }
        line += '"';
        for (const char c : field)
        {
            if (c == '"')
            {
                line += '"';
            }
            line += c;
        }
        line += '"';
    }
    line += '\n';
    stream.write(line.data(), static_cast<std::streamsize>(line.size()));
    return !stream.fail();
}

/// Writes every row of @p result (Java: write() after the header); false when the stream fails.
[[nodiscard]] bool writeRows(std::ostream& stream, const MonteCarloResult& result)
{
    const MonteCarloSettings& settings = result.getSettings();
    const std::string         seed     = std::to_string(settings.getSeed());
    const std::string         runCount = std::to_string(settings.getRunCount());
    const std::string         encoded  = encodeSettings(settings);
    const RowContext          context{.seed = seed, .runCount = runCount, .settings = encoded};
    const std::vector<MonteCarloFlightBranch> branches = result.getFlightBranches();

    std::vector<const MonteCarloRunResult*> runs;
    runs.reserve(result.getRunResults().size() + 1);
    runs.push_back(&result.getNominalResult());
    for (const MonteCarloRunResult& run : result.getRunResults())
    {
        runs.push_back(&run);
    }

    for (const MonteCarloRunResult* run : runs)
    {
        if (branches.empty())
        {
            if (!writeFields(stream, rowFields(context, *run, nullptr, nullptr)))
            {
                return false;
            }
            continue;
        }
        for (const MonteCarloFlightBranch& branch : branches)
        {
            if (!writeFields(stream, rowFields(context, *run, &branch,
                                               run->getLandingPoint(branch.branchId()))))
            {
                return false;
            }
        }
    }
    return true;
}

/// The failure of a stream that could not be written.
[[nodiscard]] std::unexpected<Error> streamFailure(
    std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::IO, "error while writing the CSV data", where);
}

}  // namespace

Result<void> LandingDispersionCsvExport::write(std::ostream& stream, const MonteCarloResult& result)
{
    try
    {
        if (!writeFields(stream, headerFields()) || !writeRows(stream, result))
        {
            return streamFailure();
        }
        if (stream.flush().fail())
        {
            return streamFailure();
        }
    }
    catch (const std::ios_base::failure&)
    {
        // A stream whose caller asked for exceptions (std::ios::exceptions()).
        return streamFailure();
    }
    return {};
}

Result<void> LandingDispersionCsvExport::write(const std::filesystem::path& path,
                                               const MonteCarloResult&      result)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        return fail(ErrorCode::IO, std::format("cannot open '{}' for writing", pathToUtf8(path)));
    }
    if (!write(file, result))
    {
        return fail(ErrorCode::IO, std::format("error while writing '{}'", pathToUtf8(path)));
    }
    file.close();
    if (file.fail())
    {
        return fail(ErrorCode::IO, std::format("error while writing '{}'", pathToUtf8(path)));
    }
    return {};
}

}  // namespace QtRocket
