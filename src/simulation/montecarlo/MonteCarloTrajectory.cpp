#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/logging/SimulationAbort.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/LandingBody.h"
#include "QtRocket/simulation/montecarlo/LandingBodyFailure.h"
#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/simulation/montecarlo/MonteCarloBranchResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloMetric.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

using Type = FlightEvent::Type;

/// Java's String.isBlank() for the white space of ASCII (Character.isWhitespace(): tab, line
/// feed, vertical tab, form feed, carriage return, the four separators 0x1C-0x1F and space).
/// Deviation: a name of other Unicode white space only (U+2000 and the like) is not blank here.
[[nodiscard]] bool isBlank(std::string_view text) noexcept
{
    return std::ranges::all_of(text, [](char c) {
        const auto code = static_cast<unsigned char>(c);
        return (code >= 0x09 && code <= 0x0D) || (code >= 0x1C && code <= 0x20);
    });
}

/// The built-in flight data type @p id.
[[nodiscard]] const FlightDataType& type(FlightDataTypeId id)
{
    return FlightDataType::builtin(id);
}

/// The text of the SIM_ABORT event @p abort: its abort's text (Java: getData().toString()), or
/// "Simulation aborted" without one (Java: null data).
[[nodiscard]] std::string abortMessageOf(const FlightEvent& abort)
{
    const SimulationAbort* const data = abort.getAbort();
    return data == nullptr ? std::string("Simulation aborted") : data->toString();
}

/// The failure of @p branch: the text of its first SIM_ABORT event; nullopt without one.
[[nodiscard]] std::optional<std::string> branchFailureOf(const FlightDataBranch& branch)
{
    const FlightEvent* const abort = branch.getFirstEvent(Type::SIM_ABORT);
    return abort == nullptr ? std::nullopt : std::optional<std::string>(abortMessageOf(*abort));
}

/// Java's putFinite(): sets @p metric of @p metrics to @p value when it is finite.
void putFinite(MonteCarloBranchResult::Metrics& metrics, MonteCarloMetric metric, double value)
{
    if (std::isfinite(value))
    {
        metrics.at(ordinal(metric)) = value;
    }
}

/// The metrics of @p branch (see extractBranchResults()).
[[nodiscard]] MonteCarloBranchResult::Metrics metricsOf(const FlightDataBranch& branch)
{
    MonteCarloBranchResult::Metrics metrics{};
    putFinite(metrics, MonteCarloMetric::APOGEE_ALTITUDE,
              branch.getMaximum(type(FlightDataTypeId::TYPE_ALTITUDE)));
    putFinite(metrics, MonteCarloMetric::MAXIMUM_VELOCITY,
              branch.getMaximum(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL)));
    putFinite(metrics, MonteCarloMetric::MAXIMUM_MACH,
              branch.getMaximum(type(FlightDataTypeId::TYPE_MACH_NUMBER)));
    putFinite(metrics, MonteCarloMetric::MAXIMUM_ACCELERATION,
              branch.getMaximum(type(FlightDataTypeId::TYPE_ACCELERATION_TOTAL)));

    if (const FlightEvent* const apogee = branch.getFirstEvent(Type::APOGEE); apogee != nullptr)
    {
        putFinite(metrics, MonteCarloMetric::TIME_TO_APOGEE, apogee->getTime());
    }
    putFinite(metrics, MonteCarloMetric::FLIGHT_TIME,
              branch.getLast(type(FlightDataTypeId::TYPE_TIME)));
    if (branch.getFirstEvent(Type::GROUND_HIT) != nullptr)
    {
        putFinite(metrics, MonteCarloMetric::LANDING_VELOCITY,
                  branch.getLast(type(FlightDataTypeId::TYPE_VELOCITY_TOTAL)));
    }
    return metrics;
}

/// The index @p index of a branch as Java's int.
[[nodiscard]] int branchIndexOf(std::size_t index) noexcept
{
    return static_cast<int>(index);
}

}  // namespace

std::vector<std::string> MonteCarloTrajectory::unsafeExtensionNames(const Simulation& simulation)
{
    std::vector<std::string> names;
    for (const std::shared_ptr<SimulationExtension>& extension :
         simulation.getSimulationExtensions())
    {
        if (!extension->isMonteCarloSafe())
        {
            const std::string name = extension->getName();
            names.push_back(isBlank(name) ? extension->getId() : name);
        }
    }
    return names;
}

std::string MonteCarloTrajectory::unsafeExtensionMessage(std::span<const std::string> names)
{
    std::string message =
        "Landing-dispersion analysis cannot run extensions with possible external side effects: ";
    bool first = true;
    for (const std::string& name : names)
    {
        if (!first)
        {
            message += ", ";
        }
        message += name;
        first = false;
    }
    message += ". Disable them before starting the analysis.";
    return message;
}

Result<void> MonteCarloTrajectory::validateExtensions(const Simulation& simulation)
{
    const std::vector<std::string> names = unsafeExtensionNames(simulation);
    if (!names.empty())
    {
        return fail(ErrorCode::INVALID_ARGUMENT, unsafeExtensionMessage(names));
    }
    return {};
}

void MonteCarloTrajectory::applySampledOptions(SimulationOptions&      options,
                                               const MonteCarloSample& sample)
{
    options.setRandomSeedFixed(true);
    options.setRandomSeed(sample.getSimulationSeed());
    options.setLaunchRodAngle(options.getLaunchRodAngle() +
                              sample.getVariation(MonteCarloParameter::LAUNCH_GUIDE_ANGLE));

    applyWindVariation(options, sample);

    // Resolve "launch into wind" against the varied wind, then add the physical launcher
    // alignment error around that intended direction.
    const double intendedDirection = options.getLaunchRodDirection();
    options.setLaunchIntoWind(false);
    options.setLaunchRodDirection(intendedDirection +
                                  sample.getVariation(MonteCarloParameter::LAUNCH_GUIDE_DIRECTION));
}

void MonteCarloTrajectory::applyWindVariation(SimulationOptions&      options,
                                              const MonteCarloSample& sample)
{
    const double speedVariation     = sample.getVariation(MonteCarloParameter::WIND_SPEED);
    const double directionVariation = sample.getVariation(MonteCarloParameter::WIND_DIRECTION);

    if (options.getWindModelType() == WindModelType::AVERAGE)
    {
        PinkNoiseWindModel& model = options.getAverageWindModel();
        model.setAveragePreservingStandardDeviation(
            MathUtil::javaMax(0.0, model.getAverage() + speedVariation));
        model.setDirection(model.getDirection() + directionVariation);
        return;
    }

    for (MultiLevelPinkNoiseWindModel::LevelWindModel* level :
         options.getMultiLevelWindModel().getLevels())
    {
        level->setSpeedPreservingStandardDeviation(
            MathUtil::javaMax(0.0, level->getSpeed() + speedVariation));
        level->setDirection(level->getDirection() + directionVariation);
    }
}

std::vector<LandingPoint> MonteCarloTrajectory::extractLandingPoints(const FlightData* data)
{
    std::vector<LandingPoint> points;
    if (data == nullptr)
    {
        return points;
    }

    for (std::size_t branchIndex = 0; branchIndex < data->getBranchCount(); ++branchIndex)
    {
        const FlightDataBranch& branch = data->getBranch(branchIndex);
        if (branch.getFirstEvent(Type::GROUND_HIT) == nullptr)
        {
            continue;
        }
        // A separated stage is an independent landing body even if it tumbles instead of
        // deploying recovery. Keep the recovery requirement for the primary branch.
        if (!descendsUnderRecoveryDevice(branch) && !isSeparatedBody(branch))
        {
            continue;
        }

        const double east  = branch.getLast(type(FlightDataTypeId::TYPE_POSITION_X));
        const double north = branch.getLast(type(FlightDataTypeId::TYPE_POSITION_Y));
        if (std::isfinite(east) && std::isfinite(north))
        {
            const int index = branchIndexOf(branchIndex);
            points.emplace_back(bodyId(branch, index), index, branch.getName(), east, north);
        }
    }
    return points;
}

std::vector<LandingBodyFailure> MonteCarloTrajectory::extractBodyFailures(const FlightData* data)
{
    std::vector<LandingBodyFailure> failures;
    if (data == nullptr)
    {
        return failures;
    }

    for (std::size_t branchIndex = 0; branchIndex < data->getBranchCount(); ++branchIndex)
    {
        const FlightDataBranch&          branch  = data->getBranch(branchIndex);
        const std::optional<std::string> failure = branchFailureOf(branch);
        if (!failure.has_value())
        {
            continue;
        }
        const int index = branchIndexOf(branchIndex);
        failures.emplace_back(bodyId(branch, index), index, branch.getName(), *failure);
    }
    return failures;
}

std::vector<MonteCarloBranchResult> MonteCarloTrajectory::extractBranchResults(
    const FlightData* data)
{
    std::vector<MonteCarloBranchResult> results;
    if (data == nullptr)
    {
        return results;
    }

    for (std::size_t branchIndex = 0; branchIndex < data->getBranchCount(); ++branchIndex)
    {
        const FlightDataBranch& branch = data->getBranch(branchIndex);
        const int               index  = branchIndexOf(branchIndex);
        results.emplace_back(bodyId(branch, index), index, branch.getName(), metricsOf(branch),
                             branchFailureOf(branch));
    }
    return results;
}

MonteCarloRunResult MonteCarloTrajectory::extractRunResult(
    const MonteCarloSample& sample, const FlightData* data,
    std::optional<std::string> failureMessage)
{
    constexpr double kNaN            = std::numeric_limits<double>::quiet_NaN();
    const double     maximumAltitude = data != nullptr ? data->getMaxAltitude() : kNaN;
    const double     flightTime      = data != nullptr ? data->getFlightTime() : kNaN;
    return {sample,
            extractLandingPoints(data),
            extractBodyFailures(data),
            extractBranchResults(data),
            maximumAltitude,
            flightTime,
            std::move(failureMessage)};
}

std::optional<std::string> MonteCarloTrajectory::failureMessageOf(const SimulationRun& run)
{
    if (run.getOutcome() != SimulationRun::Outcome::FAILED)
    {
        return std::nullopt;
    }
    // Java: exception.getLocalizedMessage(), or the exception's class's simple name when that is
    // null or blank.
    const std::optional<Error>& error   = run.getError();
    std::string                 message = error.has_value() ? error->message : std::string();
    if (isBlank(message))
    {
        message = run.getCalculationBranchName().has_value() ? "SimulationCalculationException"
                                                             : "SimulationException";
    }
    return message;
}

std::string MonteCarloTrajectory::bodyId(const FlightDataBranch& branch, int branchIndex)
{
    const std::optional<Uuid>& source = branch.getSourceComponentId();
    return source.has_value() ? source->toString() : LandingBody::legacyBodyId(branchIndex);
}

bool MonteCarloTrajectory::descendsUnderRecoveryDevice(const FlightDataBranch& branch)
{
    const FlightEvent* const deployment = branch.getFirstEvent(Type::RECOVERY_DEVICE_DEPLOYMENT);
    const FlightEvent* const groundHit  = branch.getFirstEvent(Type::GROUND_HIT);
    return deployment != nullptr && groundHit != nullptr &&
           deployment->getTime() < groundHit->getTime();
}

bool MonteCarloTrajectory::isSeparatedBody(const FlightDataBranch& branch)
{
    const std::optional<Uuid>& source = branch.getSourceComponentId();
    if (!source.has_value())
    {
        return false;
    }
    return std::ranges::any_of(branch.getEvents(), [&source](const FlightEvent& event) {
        return event.getType() == Type::STAGE_SEPARATION && event.getSourceId() == source;
    });
}

}  // namespace QtRocket
