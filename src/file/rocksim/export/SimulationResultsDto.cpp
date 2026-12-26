#include "QtRocket/file/rocksim/export/SimulationResultsDto.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/EngineSetDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/SimulationEventDto.h"
#include "QtRocket/models/MultiLevelPinkNoiseWindModel.h"
#include "QtRocket/models/PinkNoiseWindModel.h"
#include "QtRocket/models/WindModel.h"
#include "QtRocket/models/WindModelType.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

using SeparationEvent = StageSeparationConfiguration::SeparationEvent;

// The fixed values of a record that RockSim has not simulated.
constexpr int    kRockSimCustomPreset       = 99;
constexpr int    kRockSimNotSimulated       = 5;
constexpr int    kRockSimRungeKutta         = 1;
constexpr int    kLaunchGuideType           = 0;
constexpr int    kLaunchWindDirection       = 0;
constexpr double kLaunchWindSpeed           = 0.0;
constexpr int    kLaunchDirection           = 0;
constexpr int    kLaunchUseRandomConditions = 0;
constexpr double kCnaMultiplier             = 1.0;
constexpr double kCdMultiplier              = 1.0;
constexpr double kCpOffset                  = 0.0;
constexpr int    kCalculateResolution       = 1;
constexpr int    kCalculationFlags          = 1;

constexpr double kStandardTemperatureOffset = 273.15;
constexpr double kPascalsPerMmHg            = 101325.0 / 760.0;
constexpr double kPercent                   = 100.0;

/// The values of one of RockSim's wind tables, zeros after the levels.
using WindTable = std::array<double, SimulationResultsDto::kMaxWindLevels>;

/// Java: formatWindTable(), the values as Double.toString() writes them, joined by commas.
[[nodiscard]] std::string formatWindTable(const WindTable& values)
{
    std::string result;
    for (const double value : values)
    {
        if (!result.empty())
        {
            result += ',';
        }
        result += Strings::javaDoubleToString(value);
    }
    return result;
}

/// Java: zeroWindTable().
[[nodiscard]] std::string zeroWindTable()
{
    return formatWindTable(WindTable{});
}

/// Java: getLowerActiveStage(), the active stage of @p configuration with the lowest stage
/// number above that of @p stage, or null.
[[nodiscard]] const AxialStage* getLowerActiveStage(const AxialStage&          stage,
                                                    const FlightConfiguration& configuration)
{
    const AxialStage* lowerStage = nullptr;
    for (const AxialStage* const candidate : configuration.getActiveStages())
    {
        if (candidate->getStageNumber() > stage.getStageNumber() &&
            (lowerStage == nullptr || candidate->getStageNumber() < lowerStage->getStageNumber()))
        {
            lowerStage = candidate;
        }
    }
    return lowerStage;
}

/// Java: getRockSimEjectionDelay() (SimulationResultsDTO.java:247-280).
[[nodiscard]] double getRockSimEjectionDelay(const MotorConfiguration& motorConfiguration,
                                             const Simulation&         simulation)
{
    const RocketComponent& mount = asComponent(motorConfiguration.getMount());
    const AxialStage&      stage = mount.getStage();
    if (stage.getUpperStage() == nullptr)
    {
        return motorConfiguration.getEjectionDelay();
    }

    const StageSeparationConfiguration& separation =
        stage.getSeparationConfigurations().get(simulation.getFlightConfigurationId());
    const SeparationEvent event = separation.getSeparationEvent();
    if (event == SeparationEvent::NEVER)
    {
        return Motor::kPluggedDelay;
    }
    if (event == SeparationEvent::EJECTION)
    {
        if (motorConfiguration.getEjectionDelay() == Motor::kPluggedDelay)
        {
            return Motor::kPluggedDelay;
        }
        return motorConfiguration.getEjectionDelay() + separation.getSeparationDelay();
    }
    if (event == SeparationEvent::BURNOUT)
    {
        // RockSim stages a booster when its ejection delay expires. A zero ejection delay
        // therefore reproduces burnout staging.
        return separation.getSeparationDelay();
    }
    if (event == SeparationEvent::UPPER_IGNITION)
    {
        // RockSim couples upper-stage ignition and separation. The exported upper-stage ignition
        // delay therefore also supplies the separation time.
        return separation.getSeparationDelay();
    }

    // RockSim Standard cannot stage on altitude, apogee, launch, or ignition. Keep those stages
    // attached instead of inventing a potentially unsafe time.
    return Motor::kPluggedDelay;
}

/// Java: getRockSimIgnitionDelay() (SimulationResultsDTO.java:282-307).
[[nodiscard]] double getRockSimIgnitionDelay(const MotorConfiguration& motorConfiguration,
                                             const Simulation&         simulation)
{
    const RocketComponent&  mount = asComponent(motorConfiguration.getMount());
    const AxialStage&       stage = mount.getStage();
    const AxialStage* const lowerStage =
        getLowerActiveStage(stage, simulation.getActiveConfiguration());
    if (lowerStage == nullptr)
    {
        return motorConfiguration.getIgnitionDelay();
    }

    const StageSeparationConfiguration& separation =
        lowerStage->getSeparationConfigurations().get(simulation.getFlightConfigurationId());
    const double        separationDelay = separation.getSeparationDelay();
    const IgnitionEvent ignitionEvent   = motorConfiguration.getIgnitionEvent();
    if (separation.getSeparationEvent() == SeparationEvent::UPPER_IGNITION)
    {
        return motorConfiguration.getIgnitionDelay();
    }
    if (ignitionEvent == IgnitionEvent::BURNOUT &&
        separation.getSeparationEvent() == SeparationEvent::BURNOUT)
    {
        return MathUtil::javaMax(0.0, motorConfiguration.getIgnitionDelay() - separationDelay);
    }
    if ((ignitionEvent == IgnitionEvent::EJECTION_CHARGE ||
         ignitionEvent == IgnitionEvent::AUTOMATIC) &&
        separation.getSeparationEvent() == SeparationEvent::EJECTION)
    {
        return MathUtil::javaMax(0.0, motorConfiguration.getIgnitionDelay() - separationDelay);
    }

    // RockSim cannot ignite an upper-stage motor before the stage separates.
    return 0.0;
}

/// The index, among the direct stages of @p rocket, of the one that holds @p component (the
/// rocket's direct stages are the file's: the first is Stage3Parts, the second Stage2Parts, the
/// third Stage1Parts); nullopt for a component that is in none of them.
[[nodiscard]] std::optional<int> directStageIndexOf(const Rocket&          rocket,
                                                    const RocketComponent& component)
{
    // The child of the rocket that holds the component, or is it.
    const RocketComponent* top = &component;
    while (top->getParent() != nullptr && top->getParent() != &rocket)
    {
        top = top->getParent();
    }
    int index = 0;
    for (const RocketComponent* const child : rocket.getChildren())
    {
        if (dynamic_cast<const AxialStage*>(child) == nullptr)
        {
            continue;
        }
        if (child == top)
        {
            return index;
        }
        ++index;
    }
    return std::nullopt;
}

/// The name of the element under which Java files the engines of a mount whose stage has the
/// number @p stageNumber, or nullopt for a number without one (RockSim supports at most three
/// stages).
[[nodiscard]] std::optional<std::string_view> engineElementOf(int stageNumber)
{
    switch (stageNumber)
    {
        case 0:
            return RockSimCommonConstants::kStage3Engines;
        case 1:
            return RockSimCommonConstants::kStage2Engines;
        case 2:
            return RockSimCommonConstants::kStage1Engines;
        default:
            return std::nullopt;
    }
}

/// Gives the warning of the motor of @p motorConfiguration when Java leaves it out without a
/// word or files it under a stage that does not hold its mount: the two defects
/// SimulationResultsDto.h names. @p serialNumbers are those of the parts made for its mount and
/// @p stageNumber is the number of its mount's stage.
void warnOfTheFiling(const MotorConfiguration& motorConfiguration, const Simulation& simulation,
                     const std::vector<int>& serialNumbers, int stageNumber,
                     RockSimExportContext& context)
{
    const RocketComponent& mount = asComponent(motorConfiguration.getMount());
    const std::string      code  = EngineSetDto::engineCodeOf(*motorConfiguration.getMotor());
    const std::optional<std::string_view> element = engineElementOf(stageNumber);
    // clang-format off
    // OpenRocket bug (to be numbered): The export leaves motors out without telling (a fourth stage, a motor that never ignites)
    // clang-format on
    // Fixed by the warning: the file is Java's, and the export says which motor it lacks.
    if (motorConfiguration.getIgnitionEvent() == IgnitionEvent::NEVER)
    {
        context.warnings().add(RockSimExportContext::motorLeftOut(
            code, mount.getName(), simulation.getName(), RockSimExportContext::kMotorNeverIgnites));
    }
    else if (serialNumbers.empty())
    {
        context.warnings().add(
            RockSimExportContext::motorLeftOut(code, mount.getName(), simulation.getName(),
                                               RockSimExportContext::kMotorMountNotInFile));
    }
    else if (!element.has_value())
    {
        context.warnings().add(
            RockSimExportContext::motorLeftOut(code, mount.getName(), simulation.getName(),
                                               RockSimExportContext::kMotorStageBeyondThird));
    }
    // clang-format off
    // OpenRocket bug (to be numbered): A simulation's engines are filed by a stage number that counts parallel stages
    // clang-format on
    // Kept as Java files them (decision O4), with a warning: the stage numbers count the parallel
    // stages, the file's stages are the rocket's direct ones.
    else if (directStageIndexOf(simulation.getRocket(), mount) != stageNumber)
    {
        context.warnings().add(RockSimExportContext::motorMisfiled(code, mount.getName(),
                                                                   simulation.getName(), *element));
    }
}

/// Java: appendMotorGroup(), the display names of @p engines as "[a, b] ", nothing for none.
void appendMotorGroup(std::string& result, const std::vector<EngineSetDto>& engines)
{
    if (engines.empty())
    {
        return;
    }

    // Java: a StringJoiner(", ", "[", "] ").
    result += '[';
    for (std::size_t i = 0; i < engines.size(); ++i)
    {
        if (i > 0)
        {
            result += ", ";
        }
        result += engines[i].getDisplayName();
    }
    result += "] ";
}

/// Writes @p engines as the elements <EngineSet> of the element @p name.
void writeEngines(RockSimXmlWriter& writer, std::string_view name,
                  const std::vector<EngineSetDto>& engines)
{
    writer.startElement(name);
    for (const EngineSetDto& engine : engines)
    {
        writer.startElement(RockSimCommonConstants::kEngineSet);
        engine.write(writer);
        writer.endElement();
    }
    writer.endElement();
}

}  // namespace

SimulationResultsDto::SimulationResultsDto()
  : m_launchWindAltitudeTable(zeroWindTable()),
    m_launchWindSpeedTable(zeroWindTable()),
    m_launchWindDirectionTable(zeroWindTable())
{
}

SimulationResultsDto::SimulationResultsDto(const Simulation&     simulation,
                                           RockSimExportContext& context)
  : SimulationResultsDto()
{
    m_comments = simulation.getName();
    copyLaunchConditions(simulation.getOptions());
    copyMotors(simulation, context);
    copyRecoveryEvents(simulation, context);
    m_simulationName = formatMotorSummary();
}

void SimulationResultsDto::copyLaunchConditions(const SimulationOptions& options)
{
    m_launchGuideLength =
        options.getLaunchRodLength() * RockSimCommonConstants::kRockSimToOpenRocketLength;
    m_launchAngle = options.getLaunchRodAngle();
    // RockSim-written RKT files store compass azimuths in degrees.
    m_launchGuideAzimuth    = MathUtil::javaToDegrees(options.getLaunchRodDirection());
    m_launchBarometer       = options.getLaunchPressure() / kPascalsPerMmHg;
    m_launchLatitude        = options.getLaunchLatitude();
    m_launchLongitude       = options.getLaunchLongitude();
    m_launchHumidity        = options.getLaunchRelativeHumidity() * kPercent;
    m_launchTemperature     = options.getLaunchTemperature() - kStandardTemperatureOffset;
    m_launchAltitude        = options.getLaunchAltitude();
    m_launchLandingAltitude = options.getLaunchAltitude();
    m_maxSimulationTime     = options.getMaxSimulationTime();

    if (options.getWindModelType() == WindModelType::MULTI_LEVEL)
    {
        copyMultiLevelWind(options);
    }
    else
    {
        copyAverageWind(options.getAverageWindModel());
    }
}

void SimulationResultsDto::copyAverageWind(const PinkNoiseWindModel& windModel)
{
    // RockSim's fixed custom-wind range preserves the OpenRocket mean. The two applications do
    // not expose equivalent pink-noise turbulence parameters.
    m_launchWindLowSpeed  = windModel.getAverage();
    m_launchWindHighSpeed = windModel.getAverage();
}

void SimulationResultsDto::copyMultiLevelWind(const SimulationOptions& options)
{
    const MultiLevelPinkNoiseWindModel& windModel = options.getMultiLevelWindModel();
    const std::vector<const MultiLevelPinkNoiseWindModel::LevelWindModel*> levels =
        windModel.getLevels();
    const std::size_t tableSize = std::min(levels.size(), static_cast<std::size_t>(kMaxWindLevels));
    m_launchWindTableSize       = static_cast<int>(tableSize);

    if (!levels.empty())
    {
        m_launchWindLowSpeed  = levels.front()->getSpeed();
        m_launchWindHighSpeed = levels.front()->getSpeed();
    }

    WindTable altitudes{};
    WindTable speeds{};
    WindTable directions{};
    for (std::size_t i = 0; i < tableSize; ++i)
    {
        const MultiLevelPinkNoiseWindModel::LevelWindModel& level    = *levels[i];
        double                                              altitude = level.getAltitude();
        if (windModel.getAltitudeReference() == WindModel::AltitudeReference::AGL)
        {
            // RockSim wind-table altitudes are above sea level (ASL).
            altitude += options.getLaunchAltitude();
        }
        altitudes.at(i) = altitude;
        speeds.at(i)    = level.getSpeed();
        // RockSim-written wind tables use compass degrees, despite older format documentation
        // describing this value as radians.
        directions.at(i) = MathUtil::javaToDegrees(level.getDirection());
    }

    m_launchWindAltitudeTable  = formatWindTable(altitudes);
    m_launchWindSpeedTable     = formatWindTable(speeds);
    m_launchWindDirectionTable = formatWindTable(directions);
}

void SimulationResultsDto::copyMotors(const Simulation& simulation, RockSimExportContext& context)
{
    const FlightConfiguration& flightConfiguration = simulation.getActiveConfiguration();
    for (const MotorConfiguration& motorConfiguration : flightConfiguration.getActiveMotors())
    {
        if (motorConfiguration.isEmpty())
        {
            // Not Java's: its flight configuration holds no motor configuration without a motor
            // (FlightConfiguration.java:710-731), and neither does QtRocket's after an update.
            continue;
        }
        const RocketComponent& mount         = asComponent(motorConfiguration.getMount());
        const std::vector<int> serialNumbers = context.getMotorMountSerialNumbers(mount.getId());
        const int              stageNumber   = mount.getStage().getStageNumber();
        warnOfTheFiling(motorConfiguration, simulation, serialNumbers, stageNumber, context);
        if (motorConfiguration.getIgnitionEvent() == IgnitionEvent::NEVER)
        {
            // RockSim has no never-ignite flag. Omitting the motor is safer than turning a
            // deliberately disabled motor into an automatically staged one.
            continue;
        }
        const double ignitionDelay = getRockSimIgnitionDelay(motorConfiguration, simulation);
        const double ejectionDelay = getRockSimEjectionDelay(motorConfiguration, simulation);
        fileEngines(motorConfiguration, serialNumbers, stageNumber, ignitionDelay, ejectionDelay);
    }

    // Java: List.sort() by Comparator.comparingInt(EngineSetDTO::getMountSerialNumber), a stable
    // sort.
    for (std::vector<EngineSetDto>* const engines :
         {&m_stage1Engines, &m_stage2Engines, &m_stage3Engines})
    {
        std::ranges::stable_sort(*engines, {}, &EngineSetDto::getMountSerialNumber);
    }
}

void SimulationResultsDto::fileEngines(const MotorConfiguration& motorConfiguration,
                                       const std::vector<int>& serialNumbers, int stageNumber,
                                       double ignitionDelay, double ejectionDelay)
{
    for (const int serialNumber : serialNumbers)
    {
        EngineSetDto engine(motorConfiguration, serialNumber, ignitionDelay, ejectionDelay);
        switch (stageNumber)
        {
            case 0:
                m_stage3Engines.push_back(std::move(engine));
                break;
            case 1:
                m_stage2Engines.push_back(std::move(engine));
                break;
            case 2:
                m_stage1Engines.push_back(std::move(engine));
                break;
            default:
                // RockSim supports at most three axial stages.
                break;
        }
    }
}

void SimulationResultsDto::copyRecoveryEvents(const Simulation&           simulation,
                                              const RockSimExportContext& context)
{
    const FlightConfigurationId& configurationId = simulation.getFlightConfigurationId();
    const FlightConfiguration&   active          = simulation.getActiveConfiguration();
    for (const RocketComponent& component : simulation.getRocket().subtree(true))
    {
        const auto* const device = dynamic_cast<const RecoveryDevice*>(&component);
        if (device == nullptr)
        {
            continue;
        }
        if (!active.isComponentActive(component))
        {
            continue;
        }
        const DeploymentConfiguration& configuration =
            device->getDeploymentConfigurations().get(configurationId);
        for (const int serialNumber : context.getRecoveryDeviceSerialNumbers(component.getId()))
        {
            m_simulationEvents.emplace_back(*device, configuration, serialNumber);
        }
    }
}

std::string SimulationResultsDto::formatMotorSummary() const
{
    std::string result;
    appendMotorGroup(result, m_stage1Engines);
    appendMotorGroup(result, m_stage2Engines);
    appendMotorGroup(result, m_stage3Engines);
    return result;
}

void SimulationResultsDto::write(RockSimXmlWriter& writer) const
{
    writer.element(RockSimCommonConstants::kFinalState, kRockSimNotSimulated);
    writer.element(RockSimCommonConstants::kLaunchGuideType, kLaunchGuideType);
    writer.element(RockSimCommonConstants::kLaunchGuideLen, m_launchGuideLength);
    writer.element(RockSimCommonConstants::kLaunchWindDirection, kLaunchWindDirection);
    writer.element(RockSimCommonConstants::kLaunchWindSpeed, kLaunchWindSpeed);
    writer.element(RockSimCommonConstants::kLaunchDirection, kLaunchDirection);
    writer.element(RockSimCommonConstants::kLaunchAngle, m_launchAngle);
    writer.element(RockSimCommonConstants::kLaunchGuideAzimuth, m_launchGuideAzimuth);
    writer.element(RockSimCommonConstants::kLaunchBarometer, m_launchBarometer);
    writer.element(RockSimCommonConstants::kLaunchLatitude, m_launchLatitude);
    writer.element(RockSimCommonConstants::kLaunchLongitude, m_launchLongitude);
    writer.element(RockSimCommonConstants::kLaunchHumidity, m_launchHumidity);
    writer.element(RockSimCommonConstants::kLaunchTemperature, m_launchTemperature);
    writer.element(RockSimCommonConstants::kLaunchAltitude, m_launchAltitude);
    writer.element(RockSimCommonConstants::kLaunchLandingAltitude, m_launchLandingAltitude);
    writer.element(RockSimCommonConstants::kLaunchWindPreset, kRockSimCustomPreset);
    writer.element(RockSimCommonConstants::kLaunchWindLowSpeed, m_launchWindLowSpeed);
    writer.element(RockSimCommonConstants::kLaunchWindHighSpeed, m_launchWindHighSpeed);
    writer.element(RockSimCommonConstants::kLaunchWindTurbulencePreset, kRockSimCustomPreset);
    writer.element(RockSimCommonConstants::kLaunchUseRandomConditions, kLaunchUseRandomConditions);
    writer.element(RockSimCommonConstants::kLaunchWindTableSize, m_launchWindTableSize);
    writer.element(RockSimCommonConstants::kLaunchWindAltTable,
                   std::string_view{m_launchWindAltitudeTable});
    writer.element(RockSimCommonConstants::kLaunchWindSpeedTable,
                   std::string_view{m_launchWindSpeedTable});
    writer.element(RockSimCommonConstants::kLaunchWindDirectionTable,
                   std::string_view{m_launchWindDirectionTable});
    writer.element(RockSimCommonConstants::kCnaMultiplier, kCnaMultiplier);
    writer.element(RockSimCommonConstants::kCdMultiplier, kCdMultiplier);
    writer.element(RockSimCommonConstants::kCpOffset, kCpOffset);
    writer.element(RockSimCommonConstants::kMaxSimTime, m_maxSimulationTime);
    writer.element(RockSimCommonConstants::kSimulationName, std::string_view{m_simulationName});
    writer.element(RockSimCommonConstants::kComments, std::string_view{m_comments});
    writer.element(RockSimCommonConstants::kCalcResolution, kCalculateResolution);
    writer.element(RockSimCommonConstants::kSimulationType, kRockSimRungeKutta);
    writer.element(RockSimCommonConstants::kCalculationFlags, kCalculationFlags);

    writer.startElement(RockSimCommonConstants::kSimulationEvents);
    for (const SimulationEventDto& event : m_simulationEvents)
    {
        writer.startElement(RockSimCommonConstants::kSimulationEvent);
        event.write(writer);
        writer.endElement();
    }
    writer.endElement();

    writeEngines(writer, RockSimCommonConstants::kStage1Engines, m_stage1Engines);
    writeEngines(writer, RockSimCommonConstants::kStage2Engines, m_stage2Engines);
    writeEngines(writer, RockSimCommonConstants::kStage3Engines, m_stage3Engines);
}

}  // namespace QtRocket
