#pragma once

#include <filesystem>
#include <iosfwd>

#include "QtRocket/util/Error.h"

namespace QtRocket
{

class MonteCarloResult;

/// Writes every trajectory of a landing-dispersion (Monte Carlo) analysis as comma-separated
/// values (OpenRocket's Swing gui/simulation/LandingDispersionCsvExporter, the results dialog's
/// "Export all runs as CSV..."): a reproducible, machine-readable file in which each row is one
/// pair of a trajectory and a flight data branch, with both the sampled input deviations and the
/// analysis' configuration needed to interpret them. The output is what OpenRocket writes, byte
/// for byte, for the same result (tools/openrocket-probes/monte-carlo-statistics), but for the
/// line ends:
/// - every field is quoted ("..."), a quote inside it doubled (""), and the fields are separated
///   by commas;
/// - the header: analysis_seed, configured_run_count, uncertainty_settings_si, run,
///   simulation_seed, status, failure_message, branch_id, branch_index, branch_name, east_m,
///   north_m, range_from_pad_m, then for each MonteCarloMetric in order its name in lower case,
///   "_" and its unit (m, m_per_s, coefficient, m_per_s2 or s: "apogee_altitude_m",
///   "maximum_mach_coefficient", ...), then for each MonteCarloParameter in order its name in
///   lower case, "_delta_" and its unit ("relative" for a relative parameter, else m_per_s, rad,
///   m or s: "wind_speed_delta_m_per_s", "air_density_delta_relative", ...);
/// - a row for each flight branch of the result (MonteCarloResult::getFlightBranches(), in its
///   order) of each trajectory, the nominal one first and then the runs in order; a result
///   without any flight branch has one row per trajectory with empty branch fields;
/// - a row's fields: the analysis' seed and run count, its uncertainties as
///   "<PARAMETER>:<DISTRIBUTION>:<spread>" joined by ";" in the parameters' order (the spreads
///   in SI units, "WIND_SPEED:NORMAL:1.0;THRUST:LOG_NORMAL:0.05"; empty without uncertainties),
///   the trajectory's run number (0 for the nominal one) and simulation seed, its status, its
///   failure, the branch's id, the index of the branch in this trajectory (empty when the
///   trajectory has no result of the branch), the branch's name, the landing point of the body
///   whose id is the branch's (MonteCarloRunResult::getLandingPoint(), with its range from the
///   pad; empty when it has none), the branch's metrics (empty without a result of the branch,
///   and for a metric that is missing or not finite) and the sample's variation of each
///   parameter;
/// - the status: "failed" when the trajectory failed or its branch aborted (the failure is the
///   trajectory's message, else the branch's), else "missing_branch" when the trajectory has no
///   result of the branch, else "nominal" for the nominal trajectory and "success" for a run;
/// - the numbers: an int as Java's Integer.toString() writes it, a double as its
///   Double.toString() (Strings::javaDoubleToString(), which for a few doubles prints the
///   shorter digits of current Java where JDK 17 prints more; its comment lists them).
///
/// Deviations from OpenRocket:
/// - Every line ends with '\n' on every platform (Java's System.lineSeparator(), "\r\n" on
///   Windows), as CsvExport's, so that a file is the same everywhere. Write to a binary stream; the
///   overload that takes a path opens its file in binary mode.
/// - A stream that fails is ErrorCode::IO, and the export stops at the first line it could not
///   write (Java's Writer throws an IOException, which the dialog shows).
/// - The caller's stream is flushed and left open (Java: the caller closes its writer).
/// - Every text (the branch ids and names and the failures) is written as valid UTF-8: a
///   malformed sequence becomes U+FFFD (Strings::toValidUtf8()), as in CsvExport.
/// - Java's IllegalStateException for a parameter without a CSV unit cannot happen (every
///   parameter has one) and is unreachable code here.
class LandingDispersionCsvExport
{
public:
    /// Writes @p result to @p stream as the class comment says (Java: write()). Fails with
    /// ErrorCode::IO when the stream fails (it is in a failed state then, and holds what was
    /// written before), also when the stream throws on failure (std::ios::exceptions()): the
    /// exception does not leave the call.
    [[nodiscard]] static Result<void> write(std::ostream& stream, const MonteCarloResult& result);

    /// The same into the file @p path, opened in binary mode and replaced (what the results
    /// dialog writes after it asked for the file). Fails with ErrorCode::IO when the file cannot
    /// be opened or written; a file that could be opened then holds what was written before the
    /// failure.
    [[nodiscard]] static Result<void> write(const std::filesystem::path& path,
                                            const MonteCarloResult&      result);
};

}  // namespace QtRocket
