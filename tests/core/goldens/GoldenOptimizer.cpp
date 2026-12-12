#include "goldens/GoldenOptimizer.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/optimization/DefaultSimulationModifierService.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"
#include "QtRocket/optimization/IdentitySimulationDomain.h"
#include "QtRocket/optimization/MaximizationGoal.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MinimizationGoal.h"
#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/optimization/RocketOptimizationFunction.h"
#include "QtRocket/optimization/RocketOptimizationListener.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityDomain.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/optimization/StepSizeLimitController.h"
#include "QtRocket/optimization/SynchronousOptimizationDriver.h"
#include "QtRocket/optimization/ValueSeekGoal.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenStableSimulations.h"
#include "optimization/OptimizerPins.h"

namespace QtRocket::Test
{

namespace
{

using Json = nlohmann::json;

// ============================================================================== reading

/// A member of a table that is missing or of the wrong type: thrown by the readers below and
/// turned into the Error of the parse, so that the readers read straight on.
class OptimizerGoldenFormatError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] const Json& member(const Json& object, std::string_view key)
{
    if (!object.is_object() || !object.contains(key))
    {
        throw OptimizerGoldenFormatError(std::format(R"(missing "{}")", key));
    }
    return object.at(key);
}

[[nodiscard]] double numberOf(const Json& value, std::string_view what)
{
    const std::optional<double> number = goldenNumber(value);
    if (!number.has_value())
    {
        throw OptimizerGoldenFormatError(std::format("{} is not a number", what));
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
        throw OptimizerGoldenFormatError(std::format("{} is not a string", what));
    }
    return value.get<std::string>();
}

[[nodiscard]] std::string string(const Json& object, std::string_view key)
{
    return stringOf(member(object, key), key);
}

[[nodiscard]] long long integerOf(const Json& value, std::string_view what)
{
    if (!value.is_number_integer())
    {
        throw OptimizerGoldenFormatError(std::format("{} is not an integer", what));
    }
    return value.get<long long>();
}

[[nodiscard]] int integer(const Json& object, std::string_view key)
{
    return static_cast<int>(integerOf(member(object, key), key));
}

[[nodiscard]] bool boolean(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    if (!value.is_boolean())
    {
        throw OptimizerGoldenFormatError(std::format("{} is not a boolean", key));
    }
    return value.get<bool>();
}

/// Refuses @p value unless it is an array.
void requireArray(const Json& value, std::string_view what)
{
    if (!value.is_array())
    {
        throw OptimizerGoldenFormatError(std::format("{} is not an array", what));
    }
}

[[nodiscard]] const Json& array(const Json& object, std::string_view key)
{
    const Json& value = member(object, key);
    requireArray(value, key);
    return value;
}

[[nodiscard]] std::vector<double> numbersOf(const Json& value, std::string_view what)
{
    requireArray(value, what);
    std::vector<double> numbers;
    numbers.reserve(value.size());
    for (const Json& element : value)
    {
        numbers.push_back(numberOf(element, what));
    }
    return numbers;
}

/// Refuses @p value unless it is an array of @p size elements (a step's or an evaluation's row).
void requireRow(const Json& value, std::size_t size, std::string_view what)
{
    if (!value.is_array() || value.size() != size)
    {
        throw OptimizerGoldenFormatError(std::format("{} is not an array of {}", what, size));
    }
}

/// A Value as [its SI value, its unit], or null.
[[nodiscard]] std::optional<GoldenOptimizerValue> valueOf(const Json& value, std::string_view what)
{
    if (value.is_null())
    {
        return std::nullopt;
    }
    requireRow(value, 2, what);
    return GoldenOptimizerValue{.value = numberOf(value.at(0), what),
                                .unit  = stringOf(value.at(1), what)};
}

[[nodiscard]] GoldenOptimizerManifest manifestOf(const Json& document)
{
    GoldenOptimizerManifest manifest;
    manifest.schemaVersion     = integer(document, "schemaVersion");
    const Json& openrocket     = member(document, "openrocket");
    manifest.openrocketCommit  = string(openrocket, "commit");
    manifest.openrocketVersion = string(openrocket, "version");
    manifest.dirty             = boolean(openrocket, "dirty");
    manifest.mach              = number(document, "mach");
    manifest.stepSizeLimit     = number(document, "stepSizeLimit");
    const Json& margins        = member(document, "margins");
    manifest.stabilityMargin   = number(margins, "stability");
    manifest.flightMargin      = number(margins, "flight");
    for (const Json& fix : array(document, "toolFixes"))
    {
        manifest.toolFixes.push_back(static_cast<int>(integerOf(fix, "toolFixes")));
    }
    for (const Json& entry : array(document, "cases"))
    {
        manifest.cases.push_back(
            GoldenOptimizerCaseEntry{.name = string(entry, "name"), .file = string(entry, "file")});
    }
    return manifest;
}

[[nodiscard]] GoldenOptimizerParameter parameterOf(std::string_view id)
{
    if (id == "stability-relative")
    {
        return GoldenOptimizerParameter::STABILITY_RELATIVE;
    }
    if (id == "stability-absolute")
    {
        return GoldenOptimizerParameter::STABILITY_ABSOLUTE;
    }
    if (id == "apogee-altitude")
    {
        return GoldenOptimizerParameter::APOGEE_ALTITUDE;
    }
    throw OptimizerGoldenFormatError(std::format("an unknown parameter {}", id));
}

void readGoal(const Json& goal, GoldenOptimizerCase& golden)
{
    const std::string kind = string(goal, "kind");
    if (kind == "maximize")
    {
        golden.goal = GoldenOptimizerGoal::MAXIMIZE;
    }
    else if (kind == "minimize")
    {
        golden.goal = GoldenOptimizerGoal::MINIMIZE;
    }
    else if (kind == "seek")
    {
        golden.goal      = GoldenOptimizerGoal::SEEK;
        golden.seekValue = number(goal, "value");
    }
    else
    {
        throw OptimizerGoldenFormatError(std::format("an unknown goal {}", kind));
    }
}

[[nodiscard]] GoldenOptimizerDomain domainOf(const Json& domain)
{
    const std::string kind = string(domain, "kind");
    if (kind == "identity")
    {
        return {};
    }
    if (kind != "stability")
    {
        throw OptimizerGoldenFormatError(std::format("an unknown domain {}", kind));
    }
    return GoldenOptimizerDomain{.stability   = true,
                                 .minimum     = number(domain, "minimum"),
                                 .minAbsolute = boolean(domain, "minAbsolute"),
                                 .maximum     = number(domain, "maximum"),
                                 .maxAbsolute = boolean(domain, "maxAbsolute")};
}

[[nodiscard]] std::optional<GoldenOptimizerFlightOptions> flightOptionsOf(const Json& options)
{
    if (options.is_null())
    {
        return std::nullopt;
    }
    if (string(options, "windModel") != "AVERAGE")
    {
        throw OptimizerGoldenFormatError("the flight options' wind model is not AVERAGE");
    }
    return GoldenOptimizerFlightOptions{
        .timeStep              = number(options, "timeStep"),
        .windAverage           = number(options, "windAverage"),
        .windStandardDeviation = number(options, "windStandardDeviation"),
        .randomSeed            = integer(options, "randomSeed"),
        .randomSeedFixed       = boolean(options, "randomSeedFixed")};
}

[[nodiscard]] GoldenOptimizerModifier modifierOf(const Json& modifier)
{
    return GoldenOptimizerModifier{.path           = string(modifier, "path"),
                                   .component      = string(modifier, "component"),
                                   .componentClass = string(modifier, "componentClass"),
                                   .name           = string(modifier, "name"),
                                   .unitGroup      = string(modifier, "unitGroup"),
                                   .min            = number(modifier, "min"),
                                   .max            = number(modifier, "max"),
                                   .current        = number(modifier, "current"),
                                   .scaled         = number(modifier, "scaled")};
}

/// A step: [old point, old value, new point, new value, step size].
[[nodiscard]] OptimizationStepData stepOf(const Json& row)
{
    requireRow(row, 5, "a step");
    return OptimizationStepData{.oldPoint = OptimizationPoint(numbersOf(row.at(0), "a step")),
                                .oldValue = numberOf(row.at(1), "a step"),
                                .newPoint = OptimizationPoint(numbersOf(row.at(2), "a step")),
                                .newValue = numberOf(row.at(3), "a step"),
                                .stepSize = numberOf(row.at(4), "a step")};
}

/// An evaluation: [point, value, state, domain reference, parameter value].
[[nodiscard]] GoldenOptimizerEvaluation evaluationOf(const Json& row)
{
    requireRow(row, 5, "an evaluation");
    return GoldenOptimizerEvaluation{.point           = numbersOf(row.at(0), "an evaluation"),
                                     .value           = numberOf(row.at(1), "an evaluation"),
                                     .state           = numbersOf(row.at(2), "an evaluation"),
                                     .domainReference = valueOf(row.at(3), "an evaluation"),
                                     .parameterValue  = valueOf(row.at(4), "an evaluation")};
}

void readModifiersAndPath(const Json& document, GoldenOptimizerCase& golden)
{
    for (const Json& modifier : array(document, "modifiers"))
    {
        golden.modifiers.push_back(modifierOf(modifier));
    }
    golden.initial = numbersOf(member(document, "initial"), "initial");
    for (const Json& step : array(document, "steps"))
    {
        golden.steps.push_back(stepOf(step));
    }
    for (const Json& evaluation : array(document, "evaluations"))
    {
        golden.evaluations.push_back(evaluationOf(evaluation));
    }
    const Json& result  = member(document, "result");
    golden.optimum      = numbersOf(member(result, "optimum"), "optimum");
    golden.optimumValue = number(result, "value");
    if (static_cast<std::size_t>(integer(result, "steps")) != golden.steps.size() ||
        static_cast<std::size_t>(integer(result, "evaluations")) != golden.evaluations.size())
    {
        throw OptimizerGoldenFormatError("the result's counts are not the lists'");
    }
    const Json& margin    = member(document, "margin");
    golden.smallestMargin = number(margin, "smallest");
    golden.marginStep     = integer(margin, "step");
    golden.marginLimit    = number(margin, "limit");
}

[[nodiscard]] GoldenOptimizerCase caseOf(const Json& document)
{
    GoldenOptimizerCase golden;
    golden.schemaVersion      = integer(document, "schemaVersion");
    golden.name               = string(document, "case");
    golden.description        = string(document, "description");
    golden.input              = string(document, "input");
    golden.example            = string(document, "example");
    const Json& simulation    = member(document, "simulation");
    golden.simulationIndex    = static_cast<std::size_t>(integer(simulation, "index"));
    golden.simulationName     = string(simulation, "name");
    golden.flightOptions      = flightOptionsOf(member(document, "flightOptions"));
    const Json& parameter     = member(document, "parameter");
    golden.parameter          = parameterOf(string(parameter, "id"));
    golden.parameterName      = string(parameter, "name");
    golden.parameterUnitGroup = string(parameter, "unitGroup");
    readGoal(member(document, "goal"), golden);
    golden.domain               = domainOf(member(document, "domain"));
    const std::string optimizer = string(document, "optimizer");
    if (optimizer != "golden-section" && optimizer != "multidirectional")
    {
        throw OptimizerGoldenFormatError(std::format("an unknown optimizer {}", optimizer));
    }
    golden.goldenSection = optimizer == "golden-section";
    if (const Json& maxSteps = member(document, "maxSteps"); !maxSteps.is_null())
    {
        golden.maxSteps = static_cast<int>(integerOf(maxSteps, "maxSteps"));
    }
    readModifiersAndPath(document, golden);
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
    catch (const OptimizerGoldenFormatError& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
    catch (const Json::exception& error)
    {
        return fail(ErrorCode::PARSE, error.what());
    }
}

[[nodiscard]] Result<GoldenOptimizerManifest> loadManifest()
{
    const Result<Json> document = loadGoldenJson(optimizerGoldensDir() / "manifest.json");
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenOptimizerManifest(*document);
}

// ============================================================================== setting up

/// The case's modifier @p wanted among @p all, on the components of @p rocket: the only one of
/// its component (by golden path) and name.
[[nodiscard]] Result<std::shared_ptr<SimulationModifier>> findModifier(
    const std::vector<std::shared_ptr<SimulationModifier>>& all, const Rocket& rocket,
    const GoldenOptimizerModifier& wanted)
{
    std::shared_ptr<SimulationModifier> found;
    for (const std::shared_ptr<SimulationModifier>& modifier : all)
    {
        const RocketComponent* const component =
            rocket.findComponent(modifier->getRelatedComponent().id);
        if (component == nullptr || modifier->getName() != wanted.name ||
            goldenPathOf(*component) != wanted.path)
        {
            continue;
        }
        if (found != nullptr)
        {
            return fail(ErrorCode::INVALID_ARGUMENT,
                        std::format("two modifiers {} of {}", wanted.name, wanted.path));
        }
        found = modifier;
    }
    if (found == nullptr)
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("no modifier {} of {}", wanted.name, wanted.path));
    }
    return found;
}

void applyFlightOptions(const GoldenOptimizerFlightOptions& flight, SimulationOptions& options)
{
    options.setTimeStep(flight.timeStep);
    options.setWindModelType(WindModelType::AVERAGE);
    options.getAverageWindModel().setAverage(flight.windAverage);
    options.getAverageWindModel().setStandardDeviation(flight.windStandardDeviation);
    options.setRandomSeed(flight.randomSeed);
    options.setRandomSeedFixed(flight.randomSeedFixed);
}

[[nodiscard]] std::shared_ptr<const OptimizableParameter> parameterFor(
    GoldenOptimizerParameter parameter, double mach)
{
    switch (parameter)
    {
        case GoldenOptimizerParameter::STABILITY_RELATIVE:
            return std::make_shared<StabilityParameter>(false, mach);
        case GoldenOptimizerParameter::STABILITY_ABSOLUTE:
            return std::make_shared<StabilityParameter>(true, mach);
        case GoldenOptimizerParameter::APOGEE_ALTITUDE:
            return std::make_shared<MaximumAltitudeParameter>();
    }
    return nullptr;
}

[[nodiscard]] std::shared_ptr<const OptimizationGoal> goalFor(const GoldenOptimizerCase& golden)
{
    switch (golden.goal)
    {
        case GoldenOptimizerGoal::MAXIMIZE:
            return std::make_shared<MaximizationGoal>();
        case GoldenOptimizerGoal::MINIMIZE:
            return std::make_shared<MinimizationGoal>();
        case GoldenOptimizerGoal::SEEK:
            return std::make_shared<ValueSeekGoal>(golden.seekValue);
    }
    return nullptr;
}

[[nodiscard]] std::shared_ptr<const SimulationDomain> domainFor(const GoldenOptimizerDomain& domain,
                                                                double                       mach)
{
    if (!domain.stability)
    {
        return std::make_shared<IdentitySimulationDomain>();
    }
    return std::make_shared<StabilityDomain>(domain.minimum, domain.minAbsolute, domain.maximum,
                                             domain.maxAbsolute, mach);
}

// ============================================================================== running

/// The dialog's controller (OptimizationWorker.stepTaken(): it ends once the step size is below
/// the limit) that also ends after the case's number of steps, recording every step.
class GoldenOptimizerController final : public OptimizationController
{
public:
    GoldenOptimizerController(double limit, std::optional<int> maxSteps)
      : m_limit(limit), m_maxSteps(maxSteps)
    {
    }

    [[nodiscard]] bool stepTaken(const OptimizationStepData& step) override
    {
        m_steps.push_back(step);
        return StepSizeLimitController::continuesAfter(step.stepSize, m_limit) &&
               (!m_maxSteps.has_value() || m_steps.size() < static_cast<std::size_t>(*m_maxSteps));
    }

    [[nodiscard]] std::vector<OptimizationStepData> takeSteps() { return std::move(m_steps); }

private:
    double                            m_limit;
    std::optional<int>                m_maxSteps;
    std::vector<OptimizationStepData> m_steps;
};

/// Records what the function's listener hears.
class HeardEvaluations final : public RocketOptimizationListener
{
public:
    void evaluated(const FunctionEvaluationData& data) override { m_heard.push_back(data); }

    [[nodiscard]] std::vector<FunctionEvaluationData> take() { return std::move(m_heard); }

private:
    std::vector<FunctionEvaluationData> m_heard;
};

// ============================================================================== comparing

/// Whether @p a and @p b are the same double: the same bits, or both NaN.
[[nodiscard]] bool sameDouble(double a, double b) noexcept
{
    return (std::isnan(a) && std::isnan(b)) ||
           std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b);
}

/// Whether @p actual has exactly @p expected's coordinates.
[[nodiscard]] bool samePoint(const std::vector<double>& expected, const std::vector<double>& actual)
{
    return std::ranges::equal(expected, actual, sameDouble);
}

[[nodiscard]] std::string pointText(const std::vector<double>& point)
{
    std::string text = "(";
    for (std::size_t i = 0; i < point.size(); i++)
    {
        text += std::format("{}{}", i == 0 ? "" : ", ", point[i]);
    }
    return text + ")";
}

/// Compares the values of one case: within its tolerance of their magnitude plus its scale (the
/// sought value of a seek goal), exactly when that is 0; two NaNs are the same.
class ValueComparison
{
public:
    explicit ValueComparison(const GoldenOptimizerCase& golden)
      : m_relative(goldenOptimizerTolerance(golden)),
        m_scale(golden.goal == GoldenOptimizerGoal::SEEK ? std::abs(golden.seekValue) : 0.0)
    {
    }

    /// Whether @p actual is @p expected within the tolerance.
    [[nodiscard]] bool same(double expected, double actual) const noexcept
    {
        return sameDouble(expected, actual) ||
               std::abs(actual - expected) <= m_relative * (std::abs(expected) + m_scale);
    }

    /// Whether @p actual is @p expected within the tolerance of their own magnitude (a value that
    /// is not the goal's: a reference, a parameter).
    [[nodiscard]] bool sameOwn(double expected, double actual) const noexcept
    {
        return sameDouble(expected, actual) ||
               std::abs(actual - expected) <= m_relative * std::abs(expected);
    }

private:
    double m_relative;
    double m_scale;
};

/// Appends to @p out what differs between the golden Value @p expected and @p actual.
void compareValue(std::vector<std::string>& out, std::string_view what,
                  const ValueComparison&                     values,
                  const std::optional<GoldenOptimizerValue>& expected,
                  const std::optional<Value>&                actual)
{
    if (expected.has_value() != actual.has_value())
    {
        out.push_back(std::format("{}: {}", what, expected.has_value() ? "none" : "one, not none"));
        return;
    }
    if (!expected.has_value() || !actual.has_value())
    {
        return;
    }
    if (!values.sameOwn(expected->value, actual->getValue()))
    {
        out.push_back(std::format("{}: {}, not {}", what, actual->getValue(), expected->value));
    }
    if (actual->getUnit().getUnit() != expected->unit)
    {
        out.push_back(
            std::format("{}: in {}, not {}", what, actual->getUnit().getUnit(), expected->unit));
    }
}

void compareSteps(std::vector<std::string>& out, const GoldenOptimizerCase& golden,
                  const GoldenOptimizerRun& run, const ValueComparison& values)
{
    if (golden.steps.size() != run.steps.size())
    {
        out.push_back(std::format("{} steps, not {}", run.steps.size(), golden.steps.size()));
    }
    const std::size_t count = std::min(golden.steps.size(), run.steps.size());
    for (std::size_t i = 0; i < count; i++)
    {
        const OptimizationStepData& e = golden.steps[i];
        const OptimizationStepData& a = run.steps[i];
        if (!samePoint(e.oldPoint.coordinates(), a.oldPoint.coordinates()) ||
            !samePoint(e.newPoint.coordinates(), a.newPoint.coordinates()))
        {
            out.push_back(std::format(
                "step {}: {} -> {}, not {} -> {}", i + 1, pointText(a.oldPoint.coordinates()),
                pointText(a.newPoint.coordinates()), pointText(e.oldPoint.coordinates()),
                pointText(e.newPoint.coordinates())));
        }
        if (!sameDouble(e.stepSize, a.stepSize))
        {
            out.push_back(
                std::format("step {}: the step size {}, not {}", i + 1, a.stepSize, e.stepSize));
        }
        if (!values.same(e.oldValue, a.oldValue) || !values.same(e.newValue, a.newValue))
        {
            out.push_back(std::format("step {}: the values {} -> {}, not {} -> {}", i + 1,
                                      a.oldValue, a.newValue, e.oldValue, e.newValue));
        }
    }
}

/// Appends what differs between the golden evaluation @p e and what the listener heard of it,
/// @p heard, whose goal value must be the evaluation's own @p value.
void compareHeard(std::vector<std::string>& out, std::size_t i, const GoldenOptimizerEvaluation& e,
                  const FunctionEvaluationData& heard, double value, const ValueComparison& values)
{
    const std::string what = std::format("evaluation {}", i + 1);
    if (!samePoint(e.point, heard.point.coordinates()))
    {
        out.push_back(std::format("{}: the listener heard of {}", what,
                                  pointText(heard.point.coordinates())));
    }
    std::vector<double> state;
    state.reserve(heard.state.size());
    for (const Value& entry : heard.state)
    {
        state.push_back(entry.getValue());
    }
    if (!samePoint(e.state, state))
    {
        out.push_back(
            std::format("{}: the state {}, not {}", what, pointText(state), pointText(e.state)));
    }
    compareValue(out, what + ": the domain's reference", values, e.domainReference,
                 heard.domainReference);
    compareValue(out, what + ": the parameter", values, e.parameterValue, heard.parameterValue);
    if (!sameDouble(value, heard.goalValue))
    {
        out.push_back(std::format("{}: the listener heard the value {}, not the evaluation's {}",
                                  what, heard.goalValue, value));
    }
}

void compareEvaluations(std::vector<std::string>& out, const GoldenOptimizerCase& golden,
                        const GoldenOptimizerRun& run, const ValueComparison& values)
{
    if (golden.evaluations.size() != run.evaluations.size())
    {
        out.push_back(std::format("{} evaluations, not {}", run.evaluations.size(),
                                  golden.evaluations.size()));
    }
    if (run.heard.size() != run.evaluations.size())
    {
        out.push_back(std::format("the listener heard of {} evaluations, not {}", run.heard.size(),
                                  run.evaluations.size()));
    }
    const std::size_t count = std::min(golden.evaluations.size(), run.evaluations.size());
    for (std::size_t i = 0; i < count; i++)
    {
        const GoldenOptimizerEvaluation& e = golden.evaluations[i];
        const OptimizationEvaluation&    a = run.evaluations[i];
        if (!samePoint(e.point, a.point.coordinates()))
        {
            out.push_back(std::format("evaluation {}: {}, not {}", i + 1,
                                      pointText(a.point.coordinates()), pointText(e.point)));
        }
        if (!values.same(e.value, a.value))
        {
            out.push_back(std::format("evaluation {} at {}: the value {}, not {}", i + 1,
                                      pointText(e.point), a.value, e.value));
        }
        if (i < run.heard.size())
        {
            compareHeard(out, i, e, run.heard[i], a.value, values);
        }
    }
}

void compareEnd(std::vector<std::string>& out, const GoldenOptimizerCase& golden,
                const GoldenOptimizerRun& run, const ValueComparison& values)
{
    if (run.status != FunctionOptimizer::Status::FINISHED || run.error.has_value())
    {
        out.push_back(std::format("the optimization did not finish{}",
                                  run.error.has_value() ? ": " + run.error->message : ""));
    }
    if (!run.optimum.has_value() || !samePoint(golden.optimum, run.optimum->coordinates()))
    {
        out.push_back(
            std::format("the optimum {}, not {}",
                        run.optimum.has_value() ? pointText(run.optimum->coordinates()) : "none",
                        pointText(golden.optimum)));
    }
    if (!run.optimumValue.has_value() || !values.same(golden.optimumValue, *run.optimumValue))
    {
        out.push_back(std::format("the optimum value {}, not {}",
                                  run.optimumValue.has_value()
                                      ? std::format("{}", *run.optimumValue)
                                      : std::string("none"),
                                  golden.optimumValue));
    }
}

void compareModifier(std::vector<std::string>& out, std::size_t i, const GoldenOptimizerModifier& e,
                     const SimulationModifier& modifier, const OpenRocketDocument& copy,
                     const Simulation& base)
{
    const std::string what = std::format("modifier {} ({} of {})", i + 1, e.name, e.path);
    const RocketComponent* const component =
        copy.getRocket().findComponent(modifier.getRelatedComponent().id);
    if (component == nullptr || component->getName() != e.component ||
        className(component->kind()) != e.componentClass)
    {
        out.push_back(std::format("{}: another component", what));
    }
    const std::string_view unitGroup = e.unitGroup;
    if (unitGroupIdOfJavaName(unitGroup) != modifier.getUnitGroup())
    {
        out.push_back(std::format("{}: not of the unit group {}", what, e.unitGroup));
    }
    const Result<double> current = modifier.getCurrentSIValue(base);
    const Result<double> scaled  = modifier.getCurrentScaledValue(base);
    if (!sameDouble(e.min, modifier.getMinValue()) || !sameDouble(e.max, modifier.getMaxValue()))
    {
        out.push_back(std::format("{}: the range {} to {}, not {} to {}", what,
                                  modifier.getMinValue(), modifier.getMaxValue(), e.min, e.max));
    }
    if (!current.has_value() || !scaled.has_value() || !sameDouble(e.current, *current) ||
        !sameDouble(e.scaled, *scaled))
    {
        out.push_back(std::format("{}: another current or scaled value", what));
    }
}

}  // namespace

GoldenOptimizerSetup::GoldenOptimizerSetup()                                           = default;
GoldenOptimizerSetup::GoldenOptimizerSetup(GoldenOptimizerSetup&&) noexcept            = default;
GoldenOptimizerSetup& GoldenOptimizerSetup::operator=(GoldenOptimizerSetup&&) noexcept = default;
GoldenOptimizerSetup::~GoldenOptimizerSetup()                                          = default;

std::filesystem::path optimizerGoldensDir()
{
    return goldensDir() / "analysis" / "optimizer";
}

Result<GoldenOptimizerManifest> parseGoldenOptimizerManifest(const nlohmann::json& document)
{
    return parse<GoldenOptimizerManifest>(document, manifestOf);
}

Result<GoldenOptimizerCase> parseGoldenOptimizerCase(const nlohmann::json& document)
{
    return parse<GoldenOptimizerCase>(document, caseOf);
}

const Result<GoldenOptimizerManifest>& goldenOptimizerManifest()
{
    static const Result<GoldenOptimizerManifest> kManifest = loadManifest();
    return kManifest;
}

Result<GoldenOptimizerCase> loadGoldenOptimizerCase(std::string_view name)
{
    const Result<GoldenOptimizerManifest>& manifest = goldenOptimizerManifest();
    if (!manifest)
    {
        return std::unexpected(manifest.error());
    }
    const auto entry = std::ranges::find(manifest->cases, name, &GoldenOptimizerCaseEntry::name);
    if (entry == manifest->cases.end())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("the optimizer goldens have no case {}", name));
    }
    const Result<Json> document = loadGoldenJson(optimizerGoldensDir() / entry->file);
    if (!document)
    {
        return std::unexpected(document.error());
    }
    return parseGoldenOptimizerCase(*document);
}

Result<GoldenOptimizerSetup> setUpGoldenOptimizerCase(const GoldenOptimizerCase& golden,
                                                      const OpenRocketDocument& design, double mach)
{
    GoldenOptimizerSetup setup;
    setup.copy = design.copy();
    if (golden.simulationIndex >= setup.copy->getSimulationCount())
    {
        return fail(ErrorCode::NOT_FOUND,
                    std::format("{} has no simulation {}", golden.example, golden.simulationIndex));
    }
    setup.simulation = setup.copy->getSimulation(golden.simulationIndex);
    if (golden.flightOptions.has_value())
    {
        applyFlightOptions(*golden.flightOptions, setup.simulation->getOptions());
    }
    const std::vector<std::shared_ptr<SimulationModifier>> all =
        DefaultSimulationModifierService::getModifiers(*setup.copy);
    for (const GoldenOptimizerModifier& wanted : golden.modifiers)
    {
        Result<std::shared_ptr<SimulationModifier>> found =
            findModifier(all, setup.copy->getRocket(), wanted);
        if (!found)
        {
            return std::unexpected(found.error());
        }
        setup.modifiers.push_back(std::move(*found));
    }
    for (const std::shared_ptr<SimulationModifier>& modifier : setup.modifiers)
    {
        if (const Result<void> initialized = modifier->initialize(*setup.simulation); !initialized)
        {
            return std::unexpected(initialized.error());
        }
    }
    setup.parameter = parameterFor(golden.parameter, mach);
    setup.goal      = goalFor(golden);
    setup.domain    = domainFor(golden.domain, mach);
    setup.base      = setup.simulation->duplicateForIndependentSimulation();
    for (const std::shared_ptr<SimulationModifier>& modifier : setup.modifiers)
    {
        const Result<double> scaled = modifier->getCurrentScaledValue(*setup.base);
        if (!scaled)
        {
            return std::unexpected(scaled.error());
        }
        setup.initial.push_back(*scaled);
    }
    return setup;
}

std::vector<std::string> goldenOptimizerSetupDifferences(const GoldenOptimizerCase&  golden,
                                                         const GoldenOptimizerSetup& setup)
{
    std::vector<std::string> out;
    if (setup.simulation == nullptr || setup.base == nullptr || setup.copy == nullptr)
    {
        out.emplace_back("not set up");
        return out;
    }
    if (setup.simulation->getName() != golden.simulationName)
    {
        out.push_back(std::format("the simulation {}, not {}", setup.simulation->getName(),
                                  golden.simulationName));
    }
    if (setup.parameter->getName() != golden.parameterName ||
        unitGroupIdOfJavaName(golden.parameterUnitGroup) != setup.parameter->getUnitGroup())
    {
        out.push_back(std::format("the parameter {}, not {}", setup.parameter->getName(),
                                  golden.parameterName));
    }
    if (setup.modifiers.size() != golden.modifiers.size())
    {
        out.push_back(
            std::format("{} modifiers, not {}", setup.modifiers.size(), golden.modifiers.size()));
        return out;
    }
    for (std::size_t i = 0; i < golden.modifiers.size(); i++)
    {
        compareModifier(out, i, golden.modifiers[i], *setup.modifiers[i], *setup.copy, *setup.base);
    }
    if (!samePoint(golden.initial, setup.initial))
    {
        out.push_back(std::format("the initial point {}, not {}", pointText(setup.initial),
                                  pointText(golden.initial)));
    }
    return out;
}

GoldenOptimizerRun runGoldenOptimizerCase(const GoldenOptimizerCase&  golden,
                                          const GoldenOptimizerSetup& setup, double stepSizeLimit)
{
    const std::vector<std::shared_ptr<const SimulationModifier>> modifiers(setup.modifiers.begin(),
                                                                           setup.modifiers.end());
    HeardEvaluations                                             heard;
    RocketOptimizationFunction function(*setup.base, setup.parameter, setup.goal, setup.domain,
                                        modifiers);
    function.addRocketOptimizationListener(heard);
    std::unique_ptr<FunctionOptimizer> optimizer;
    if (modifiers.size() == 1)
    {
        optimizer = std::make_unique<GoldenSectionSearchOptimizer>();
    }
    else
    {
        optimizer = std::make_unique<MultidirectionalSearchOptimizer>();
    }
    GoldenOptimizerController controller(stepSizeLimit, golden.maxSteps);
    GoldenOptimizerRun        run;
    run.status = SynchronousOptimizationDriver::run(*optimizer, OptimizationPoint(setup.initial),
                                                    function, controller);
    function.removeRocketOptimizationListener(heard);
    run.error        = optimizer->error();
    run.steps        = controller.takeSteps();
    run.evaluations  = optimizer->cache().evaluations();
    run.heard        = heard.take();
    run.optimum      = optimizer->optimumPoint();
    run.optimumValue = optimizer->optimumValue();
    return run;
}

double goldenOptimizerTolerance(const GoldenOptimizerCase& golden)
{
    return golden.flies() ? kStableSummaryRelative : kGoldenOptimizerRelative;
}

std::vector<std::string> goldenOptimizerDifferences(const GoldenOptimizerCase& golden,
                                                    const GoldenOptimizerRun&  run)
{
    std::vector<std::string> out;
    const ValueComparison    values(golden);
    compareEnd(out, golden, run, values);
    compareSteps(out, golden, run, values);
    compareEvaluations(out, golden, run, values);
    return out;
}

}  // namespace QtRocket::Test
