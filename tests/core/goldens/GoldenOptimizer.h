#pragma once

// The optimizer goldens: OpenRocket's rocket optimizer run as its optimization dialog runs it, on
// example designs, which tools/openrocket-analysis (family optimizer) writes into
// tests/data/goldens/analysis/optimizer/ (its README.md says how they are made and what they
// hold). Test-only, Qt-free: QtRocket_test_support, so that the GUI's tests of the optimization
// dialog compare with the same paths. optimizer_golden_tests.cpp (OptimizerGolden) runs every
// case on QtRocket's optimizer and compares.
//
// manifest.json (GoldenOptimizerManifest): OpenRocket's commit, the dialog's Mach number and step
// size limit, the smallest decision margins the generator accepts and the cases.
//
// <case>.json (GoldenOptimizerCase): what a user sets up in the dialog (the example and its
// simulation, the stable flight's options of a flight goal, the parameter, the goal, the required
// stability, the modifiers chosen in the tree with their ranges and current values) and what
// OpenRocket's optimizer did: every step the dialog's controller heard, the lazy evaluation list
// (the points the optimizer waited for, in order, each with its value and what the function's
// listener heard of it), the optimum and the counts.
//
// Numbers are OpenRocket's to the last bit (Double.toString(), which reads back as the same
// double); NaN is the string "NaN".
//
// The comparison (goldenOptimizerDifferences(), tolerances O-M7-10): the points of the steps and
// of the evaluations, the step sizes, the counts and the modifiers' states exactly (the points are
// comparisons and + - * / of ranges and halvings, which no last bit changes once no decision is
// a near tie, and the generator refuses a case with one); every value within a relative 1e-9
// (kGoldenOptimizerRelative), or for a case with flights within the stable-step tolerance of a
// summary value (kStableSummaryRelative: the flights are fresh flights at 0.01 s without wind);
// a seek goal's value |v - g| relative to |v - g| + |g|, as it keeps the error of v.

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class OpenRocketDocument;
class OptimizableParameter;
class OptimizationGoal;
class Simulation;
class SimulationDomain;
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Test
{

/// The schema version of the optimizer goldens (OptimizerGoldens.SCHEMA_VERSION).
inline constexpr int kGoldenOptimizerSchemaVersion = 1;

/// The relative tolerance of a value of a case without flights (O-M7-10).
inline constexpr double kGoldenOptimizerRelative = 1e-9;

/// The parameter a case optimizes.
enum class GoldenOptimizerParameter
{
    STABILITY_RELATIVE,  ///< "stability-relative": StabilityParameter(false), "Stability (cal)"
    STABILITY_ABSOLUTE,  ///< "stability-absolute": StabilityParameter(true), "Stability (cm)"
    APOGEE_ALTITUDE,     ///< "apogee-altitude": MaximumAltitudeParameter, a flight
};

/// The goal of a case.
enum class GoldenOptimizerGoal
{
    MAXIMIZE,
    MINIMIZE,
    SEEK,
};

/// The required stability of a case (the dialog's "Required stability"), or none (the identity
/// domain). A limit not ticked is NaN.
struct GoldenOptimizerDomain
{
    bool   stability{false};  ///< a StabilityDomain; false: the IdentitySimulationDomain
    double minimum{0.0};
    bool   minAbsolute{false};
    double maximum{0.0};
    bool   maxAbsolute{false};
};

/// The options a flight goal's simulation flies with: the stable step without wind and a fixed
/// seed (tools/openrocket-goldens' SimulationDumper).
struct GoldenOptimizerFlightOptions
{
    double timeStep{0.0};
    double windAverage{0.0};
    double windStandardDeviation{0.0};
    int    randomSeed{0};
    bool   randomSeedFixed{false};
};

/// A modifier chosen in the tree: its component (golden path, name and Java class), its name,
/// unit group (Java's UnitGroup field without "UNITS_") and range, and its current value (SI) and
/// scaled value in the dialog's simulation.
struct GoldenOptimizerModifier
{
    std::string path;
    std::string component;
    std::string componentClass;
    std::string name;
    std::string unitGroup;
    double      min{0.0};
    double      max{0.0};
    double      current{0.0};
    double      scaled{0.0};
};

/// A Value the function's listener heard: its SI value and the text of its unit.
struct GoldenOptimizerValue
{
    double      value{0.0};
    std::string unit;
};

/// An evaluation of the lazy list: the point, its value (the function's: the goal's value to
/// minimize), and what the listener heard: the modifiers' SI values read back from the copy, the
/// domain's reference and the parameter's value (none outside the domain).
struct GoldenOptimizerEvaluation
{
    std::vector<double>                 point;
    double                              value{0.0};
    std::vector<double>                 state;
    std::optional<GoldenOptimizerValue> domainReference;
    std::optional<GoldenOptimizerValue> parameterValue;
};

/// <case>.json.
struct GoldenOptimizerCase
{
    int         schemaVersion{0};
    std::string name;         ///< "seek-2-cal-fin-height"
    std::string description;  ///< what the case does, in words
    std::string input;    ///< the goldens' input of the example: "example-a-simple-model-rocket"
    std::string example;  ///< its file in data/examples: "A simple model rocket.ork"
    std::size_t simulationIndex{0};
    std::string simulationName;
    /// The stable flight of a flight goal; none for a stability goal (the simulation as loaded).
    std::optional<GoldenOptimizerFlightOptions> flightOptions;
    GoldenOptimizerParameter parameter{GoldenOptimizerParameter::STABILITY_RELATIVE};
    std::string              parameterName;       ///< "Stability (cal)"
    std::string              parameterUnitGroup;  ///< "STABILITY_CALIBERS"
    GoldenOptimizerGoal      goal{GoldenOptimizerGoal::MAXIMIZE};
    double                   seekValue{0.0};  ///< the sought value (SI), of SEEK
    GoldenOptimizerDomain    domain;
    /// The golden section search (one modifier), else the multidirectional search.
    bool goldenSection{false};
    /// The number of steps after which the controller stops besides the step size limit; none.
    std::optional<int>                   maxSteps;
    std::vector<GoldenOptimizerModifier> modifiers;
    std::vector<double>                  initial;
    /// Every step the controller heard, in order.
    std::vector<OptimizationStepData> steps;
    /// The lazy evaluation list.
    std::vector<GoldenOptimizerEvaluation> evaluations;
    std::vector<double>                    optimum;
    double                                 optimumValue{0.0};
    /// The smallest relative difference of two values one of the optimizer's decisions compared,
    /// at which step (from 1), and the least the generator accepts.
    double smallestMargin{0.0};
    int    marginStep{0};
    double marginLimit{0.0};

    /// Whether the case flies (a flight goal).
    [[nodiscard]] bool flies() const noexcept
    {
        return parameter == GoldenOptimizerParameter::APOGEE_ALTITUDE;
    }
};

/// A case of the manifest and its file.
struct GoldenOptimizerCaseEntry
{
    std::string name;
    std::string file;  ///< relative to optimizerGoldensDir()
};

/// manifest.json.
struct GoldenOptimizerManifest
{
    int         schemaVersion{0};
    std::string openrocketCommit;
    std::string openrocketVersion;
    bool        dirty{false};
    /// The default Mach number of the stability (ApplicationPreferences.getDefaultMach()).
    double mach{0.0};
    /// OptimizationWorker.STEP_SIZE_LIMIT.
    double stepSizeLimit{0.0};
    /// The smallest decision margins the generator accepts, without and with flights.
    double stabilityMargin{0.0};
    double flightMargin{0.0};
    /// The OpenRocket bugs whose fixes the tool applies (none).
    std::vector<int>                      toolFixes;
    std::vector<GoldenOptimizerCaseEntry> cases;
};

/// tests/data/goldens/analysis/optimizer in the source tree.
[[nodiscard]] std::filesystem::path optimizerGoldensDir();

/// Reads a parsed manifest.json (ErrorCode::PARSE when a member is missing or of the wrong type).
[[nodiscard]] Result<GoldenOptimizerManifest> parseGoldenOptimizerManifest(
    const nlohmann::json& document);

/// Reads a parsed <case>.json (ErrorCode::PARSE as parseGoldenOptimizerManifest(), also for an
/// unknown parameter, goal, domain or optimizer).
[[nodiscard]] Result<GoldenOptimizerCase> parseGoldenOptimizerCase(const nlohmann::json& document);

/// manifest.json, read once per process.
[[nodiscard]] const Result<GoldenOptimizerManifest>& goldenOptimizerManifest();

/// The file of the case @p name of the manifest, read and parsed (ErrorCode::NOT_FOUND when the
/// manifest has no such case).
[[nodiscard]] Result<GoldenOptimizerCase> loadGoldenOptimizerCase(std::string_view name);

/// A case set up on QtRocket's classes as OpenRocket's dialog sets it up (startOptimization()),
/// with the fix of OpenRocket bug 163: the working copy of the design (OpenRocketDocument::copy()),
/// its simulation (with the case's flight options), the case's modifiers of
/// DefaultSimulationModifierService (each initialize()d on that simulation), the parameter, goal
/// and domain, the frozen base the function evaluates copies of
/// (Simulation::duplicateForIndependentSimulation() of that simulation) and the initial point
/// (each modifier's current scaled value).
struct GoldenOptimizerSetup
{
    std::unique_ptr<OpenRocketDocument>              copy;
    std::shared_ptr<Simulation>                      simulation;
    std::vector<std::shared_ptr<SimulationModifier>> modifiers;
    std::shared_ptr<const OptimizableParameter>      parameter;
    std::shared_ptr<const OptimizationGoal>          goal;
    std::shared_ptr<const SimulationDomain>          domain;
    std::unique_ptr<Simulation>                      base;
    std::vector<double>                              initial;

    GoldenOptimizerSetup();
    GoldenOptimizerSetup(GoldenOptimizerSetup&&) noexcept;
    GoldenOptimizerSetup& operator=(GoldenOptimizerSetup&&) noexcept;
    GoldenOptimizerSetup(const GoldenOptimizerSetup&)            = delete;
    GoldenOptimizerSetup& operator=(const GoldenOptimizerSetup&) = delete;
    ~GoldenOptimizerSetup();
};

/// Sets @p golden up on @p design, the example as loadSettledGoldenExample() loads it (not
/// changed: the case works on its copy), with the stability at the Mach number @p mach (the
/// manifest's). An Error when the simulation, a modifier or its component is missing, a modifier
/// is not the only one of its component and name, or an initialize() or a current value fails.
[[nodiscard]] Result<GoldenOptimizerSetup> setUpGoldenOptimizerCase(
    const GoldenOptimizerCase& golden, const OpenRocketDocument& design, double mach);

/// What the differences of @p setup from @p golden's set-up are, one line each: the simulation's
/// name, each modifier's component (path, name, class), name, unit group, range, current value
/// and scaled value (all exactly), and the initial point (exactly).
[[nodiscard]] std::vector<std::string> goldenOptimizerSetupDifferences(
    const GoldenOptimizerCase& golden, const GoldenOptimizerSetup& setup);

/// A run of a case on QtRocket's optimizer.
struct GoldenOptimizerRun
{
    FunctionOptimizer::Status status{FunctionOptimizer::Status::NOT_STARTED};
    std::optional<Error>      error;
    /// Every step the controller heard.
    std::vector<OptimizationStepData> steps;
    /// The optimizer's evaluations (FunctionOptimizer::cache().evaluations()).
    std::vector<OptimizationEvaluation> evaluations;
    /// What the function's listener heard, in order.
    std::vector<FunctionEvaluationData> heard;
    std::optional<OptimizationPoint>    optimum;
    std::optional<double>               optimumValue;
};

/// Runs @p setup as OpenRocket's OptimizationWorker runs it: a RocketOptimizationFunction over
/// the frozen base with a listener, the GoldenSectionSearchOptimizer for one modifier and the
/// MultidirectionalSearchOptimizer for more, from the initial point, through
/// SynchronousOptimizationDriver (every evaluation and flight on the calling thread), with a
/// controller that stops once the step size is below @p stepSizeLimit (the dialog's rule) or after
/// @p golden's maxSteps.
[[nodiscard]] GoldenOptimizerRun runGoldenOptimizerCase(const GoldenOptimizerCase&  golden,
                                                        const GoldenOptimizerSetup& setup,
                                                        double                      stepSizeLimit);

/// The tolerance of a value of @p golden: kGoldenOptimizerRelative, or for a case with flights
/// kStableSummaryRelative.
[[nodiscard]] double goldenOptimizerTolerance(const GoldenOptimizerCase& golden);

/// What differs between @p golden's path and @p run, one line each (none: the same path): the
/// end (FINISHED, no error), the steps (each step's points and step size exactly, its values
/// within the tolerance), the evaluations (each point exactly, its value within the tolerance),
/// what the listener heard of each (its point and the state exactly, the domain's reference and
/// the parameter's value within the tolerance with the same units, the goal's value as the
/// evaluation's), and the optimum (the point exactly, the value within the tolerance). The values
/// are within the tolerance of their own magnitude and, for a seek goal, of the sought value.
[[nodiscard]] std::vector<std::string> goldenOptimizerDifferences(const GoldenOptimizerCase& golden,
                                                                  const GoldenOptimizerRun&  run);

}  // namespace QtRocket::Test
