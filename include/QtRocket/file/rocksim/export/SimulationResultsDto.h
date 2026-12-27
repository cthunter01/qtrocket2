#pragma once

#include <array>
#include <string>
#include <vector>

#include "QtRocket/file/rocksim/export/EngineSetDto.h"
#include "QtRocket/file/rocksim/export/SimulationEventDto.h"

namespace QtRocket
{

class MotorConfiguration;
class MultiLevelPinkNoiseWindModel;
class PinkNoiseWindModel;
class RockSimExportContext;
class RockSimXmlWriter;
class Simulation;
class SimulationOptions;

// The defects of OpenRocket's RockSim export of a simulation's engines for which the export gives
// a save warning, by their markers until they have numbers (each marker stays on one line):
// clang-format off
// OpenRocket bug (to be numbered): A simulation's engines are filed by a stage number that counts parallel stages
// OpenRocket bug (to be numbered): The export leaves motors out without telling (a fourth stage, a motor that never ignites)
// clang-format on

/// RockSim's combined simulation-input and simulation-results record, <SimulationResults>
/// (OpenRocket's file/rocksim/export/SimulationResultsDTO). OpenRocket exports the inputs that
/// RockSim can recalculate: motor selections, launch conditions, and basic simulation controls.
/// Result fields are left at their unevaluated values because results produced by a different
/// simulator should not be presented as RockSim results.
///
/// The simulation is read as the document holds it, its rocket the document's own; the design's
/// parts were made from a copy of that rocket, and only the export's context joins the two: by
/// the id of a motor mount or a recovery device it gives the serial numbers of the parts made for
/// it (one for each tube of a cluster and for each instance of a pod set or a parallel stage).
///
/// The elements, in JAXB's order (SimulationResultsDTO.java:51-129), with what the constructor
/// takes from the simulation (:143-149):
/// - FinalState 5 (not simulated), LaunchGuideType 0, LaunchWindDirection 0, LaunchWindSpeed 0.0,
///   LaunchDirection 0, LaunchWindPreset and LaunchWindTurbulencePreset 99 (custom),
///   LaunchUseRandomConditions 0, CNaMultiplier and CdMultiplier 1.0, CPOffset 0.0,
///   CalcResolution 1, SimulationType 1 (Runge-Kutta) and CalculationFlags 1: fixed.
/// - The launch conditions (copyLaunchConditions(), :151-170): LaunchGuideLen the rod length, in
///   mm; LaunchAngle the rod angle as it is, in radians; LaunchGuideAzimuth the rod direction as
///   a compass azimuth in degrees (Java's Math.toDegrees(); a launch into the wind takes the
///   wind's direction, SimulationOptions::getLaunchRodDirection()); LaunchBarometer the launch
///   pressure in mm of mercury, the pressure over 101325.0 / 760.0; LaunchLatitude and
///   LaunchLongitude in degrees; LaunchHumidity the relative humidity in percent;
///   LaunchTemperature in degrees Celsius; LaunchAltitude and LaunchLandingAltitude the launch
///   altitude, in m; MaxSimTim the maximum simulation time, in s.
/// - The wind. An average wind (:172-177): LaunchWindLowSpeed and LaunchWindHighSpeed its
///   average (RockSim's fixed custom-wind range preserves the OpenRocket mean; the two
///   applications do not expose equivalent pink-noise turbulence parameters), LaunchWindTableSize
///   0 and three tables of 25 zeros. A multi-level wind (:179-209): LaunchWindTableSize the
///   number of levels, at most 25; LaunchWindLowSpeed and LaunchWindHighSpeed the first level's
///   speed (0.0 without a level); and for each level its altitude above sea level
///   (LaunchWindAltTable: the launch altitude is added to the altitude of a level above the
///   ground), its speed (LaunchWindSpeedTable) and its direction in compass degrees
///   (LaunchWindDirectionTable), each table 25 numbers as Double.toString() writes them, joined
///   by commas, zeros after the levels. The levels beyond the 25th are left out. A number that is
///   NaN or an infinity (the wind editor's CSV import takes "Infinity" for an altitude) stays
///   Java's text and gives the export's warning (RockSimXmlWriter::noteNumbers(),
///   RockSimExportContext::kNonFiniteNumbers).
/// - SimulationName: the motor summary (formatMotorSummary(), :337-355): the display names of the
///   engines of Stage1Engines, then of Stage2Engines, then of Stage3Engines, each group as
///   "[a, b] " (with its final blank), an empty group as nothing. Comments: the simulation's name.
/// - SimulationEvents: one SimulationEventDto for each part made for each recovery device that
///   is active in the simulation's flight configuration, the devices in the rocket's tree order,
///   each with its deployment of that configuration (copyRecoveryEvents(), :320-335).
/// - Stage1Engines, Stage2Engines and Stage3Engines: the engines (copyMotors(), :211-245), see
///   below. An empty list is an empty element.
///
/// The engines. The active motors of the simulation's flight configuration are taken in their
/// order; one that never ignites is skipped (RockSim has no never-ignite flag, and omitting the
/// motor is safer than turning a deliberately disabled motor into an automatically staged one).
/// Each of the others gives one EngineSetDto for each serial number of its mount, filed by the
/// stage number of the mount's stage: 0 under Stage3Engines, 1 under Stage2Engines, 2 under
/// Stage1Engines, and any other number nowhere (RockSim supports at most three stages). Each list
/// is then sorted by mount serial number (a stable sort).
///
/// The two delays are RockSim's, which stages a booster when its ejection delay expires and
/// couples an upper stage's ignition to the separation below it:
/// - The ejection delay (getRockSimEjectionDelay(), :247-280): the motor's own for a motor of a
///   stage without a stage above it. Else by the separation of the motor's stage in the
///   simulation's flight configuration: NEVER plugged; EJECTION the motor's ejection delay plus
///   the separation delay (plugged for a plugged motor); BURNOUT and UPPER_IGNITION the
///   separation delay; any other event plugged (RockSim Standard cannot stage on altitude,
///   apogee, launch, or ignition: such a stage stays attached rather than get an invented,
///   potentially unsafe time).
/// - The ignition delay (getRockSimIgnitionDelay(), :282-307): the motor's own when no active
///   stage has a higher stage number than the motor's stage. Else by the separation of the
///   active stage with the lowest such number: UPPER_IGNITION the motor's ignition delay; for a
///   motor that ignites at BURNOUT below a separation at BURNOUT, or at the ejection charge or
///   automatically below a separation at EJECTION, the ignition delay less the separation delay,
///   at least 0.0; else 0.0 (RockSim cannot ignite an upper-stage motor before the stage
///   separates).
///
/// The first defect named above this comment (kept as Java has it, with a warning): a parallel
/// stage has a stage number of its own, so the stage numbers count the boosters while the
/// file's stages, Stage3Parts, Stage2Parts and Stage1Parts, are the rocket's direct stages alone.
/// A motor whose mount is in the n-th numbered stage is filed under the engines of the file's
/// n-th stage, which holds that mount only when no parallel stage comes before it: the engines
/// of a booster on the sustainer go under Stage2Engines, with those of the second stage or
/// without a stage at all. The user decided to keep Java's filing and Java's delays (decision
/// O4); the export gives one warning for each motor filed under a stage that does not hold its
/// mount, RockSimExportContext::motorMisfiled().
///
/// The second (fixed by a warning): Java leaves a motor out without a word when it never
/// ignites, when its mount has no part in the file (a mount in a stage beyond the third, or in
/// a part the export leaves out) and when its stage number is above 2. The export gives one
/// warning for each such motor, RockSimExportContext::motorLeftOut(), with the first of these
/// reasons that holds, in this order.
///
/// A WarningSet keeps one of equal texts: the two engines of a cluster or of a booster of two
/// instances give one warning.
///
/// Differences from Java:
/// - LaunchGuideAzimuth of a simulation that launches into a multi-level wind is not always
///   OpenRocket's number: it is what SimulationOptions::getLaunchRodDirection() answers in each
///   program. With levels above the ground QtRocket takes the wind at the launch site, the
///   ground, where Java takes the one at the launch altitude above it (OpenRocket bug 39, fixed
///   there); and with levels that have a standard deviation the wind at time 0 holds a draw of
///   QtRocket's own random numbers (decision D12), so its direction differs from Java's in the
///   first decimals. An average wind, and one of levels above sea level without a deviation, give
///   Java's number.
/// - write() writes the record's elements alone: the element around them is its owner's
///   (SimulationResultsListDto).
/// - An active motor configuration without a motor, which Java's FlightConfiguration never
///   holds, is skipped (Java: a NullPointerException).
/// - The fixed values have no fields.
class SimulationResultsDto final
{
public:
    /// How many wind levels RockSim's tables hold.
    static constexpr int kMaxWindLevels = 25;

    /// A record of no simulation: the fields' defaults, no engine and no event (Java: the
    /// constructor required by JAXB).
    SimulationResultsDto() = default;

    /// Converts the OpenRocket simulation @p simulation into inputs RockSim can recalculate;
    /// @p context is the component-to-serial mapping of this export, which the design has
    /// filled, and takes the warnings.
    SimulationResultsDto(const Simulation& simulation, RockSimExportContext& context);

    [[nodiscard]] const std::string& getSimulationName() const noexcept { return m_simulationName; }
    [[nodiscard]] const std::string& getComments() const noexcept { return m_comments; }
    [[nodiscard]] const std::vector<SimulationEventDto>& getSimulationEvents() const noexcept
    {
        return m_simulationEvents;
    }
    [[nodiscard]] double getLaunchGuideLength() const noexcept { return m_launchGuideLength; }
    [[nodiscard]] double getLaunchAngle() const noexcept { return m_launchAngle; }
    [[nodiscard]] double getLaunchGuideAzimuth() const noexcept { return m_launchGuideAzimuth; }
    [[nodiscard]] double getLaunchBarometer() const noexcept { return m_launchBarometer; }
    [[nodiscard]] double getLaunchLatitude() const noexcept { return m_launchLatitude; }
    [[nodiscard]] double getLaunchLongitude() const noexcept { return m_launchLongitude; }
    [[nodiscard]] double getLaunchHumidity() const noexcept { return m_launchHumidity; }
    [[nodiscard]] double getLaunchTemperature() const noexcept { return m_launchTemperature; }
    [[nodiscard]] double getLaunchAltitude() const noexcept { return m_launchAltitude; }
    /// LaunchLandingAltitude and MaxSimTim (Java has no getters: for the tests).
    [[nodiscard]] double getLaunchLandingAltitude() const noexcept
    {
        return m_launchLandingAltitude;
    }
    [[nodiscard]] double getMaxSimulationTime() const noexcept { return m_maxSimulationTime; }
    [[nodiscard]] double getLaunchWindLowSpeed() const noexcept { return m_launchWindLowSpeed; }
    [[nodiscard]] double getLaunchWindHighSpeed() const noexcept { return m_launchWindHighSpeed; }
    [[nodiscard]] int    getLaunchWindTableSize() const noexcept { return m_launchWindTableSize; }
    /// The wind tables as the file holds them: 25 numbers joined by commas (made at each call).
    [[nodiscard]] std::string                      getLaunchWindAltitudeTable() const;
    [[nodiscard]] std::string                      getLaunchWindSpeedTable() const;
    [[nodiscard]] std::string                      getLaunchWindDirectionTable() const;
    [[nodiscard]] const std::vector<EngineSetDto>& getStage1Engines() const noexcept
    {
        return m_stage1Engines;
    }
    [[nodiscard]] const std::vector<EngineSetDto>& getStage2Engines() const noexcept
    {
        return m_stage2Engines;
    }
    [[nodiscard]] const std::vector<EngineSetDto>& getStage3Engines() const noexcept
    {
        return m_stage3Engines;
    }

    /// Writes the record's elements, in JAXB's order, into the element that is open.
    void write(RockSimXmlWriter& writer) const;

private:
    /// The numbers of one of RockSim's wind tables, zeros after the levels.
    using WindTable = std::array<double, kMaxWindLevels>;

    void copyLaunchConditions(const SimulationOptions& options);
    void copyAverageWind(const PinkNoiseWindModel& windModel);
    void copyMultiLevelWind(const SimulationOptions& options);
    void copyMotors(const Simulation& simulation, RockSimExportContext& context);
    /// Files the engines of @p motorConfiguration, one for each of @p serialNumbers, under the
    /// stage number @p stageNumber of its mount's stage.
    void fileEngines(const MotorConfiguration& motorConfiguration,
                     const std::vector<int>& serialNumbers, int stageNumber, double ignitionDelay,
                     double ejectionDelay);
    void copyRecoveryEvents(const Simulation& simulation, const RockSimExportContext& context);
    [[nodiscard]] std::string formatMotorSummary() const;

    double                          m_launchGuideLength{0.0};
    double                          m_launchAngle{0.0};
    double                          m_launchGuideAzimuth{0.0};
    double                          m_launchBarometer{0.0};
    double                          m_launchLatitude{0.0};
    double                          m_launchLongitude{0.0};
    double                          m_launchHumidity{0.0};
    double                          m_launchTemperature{0.0};
    double                          m_launchAltitude{0.0};
    double                          m_launchLandingAltitude{0.0};
    double                          m_launchWindLowSpeed{0.0};
    double                          m_launchWindHighSpeed{0.0};
    int                             m_launchWindTableSize{0};
    WindTable                       m_launchWindAltitudes{};
    WindTable                       m_launchWindSpeeds{};
    WindTable                       m_launchWindDirections{};
    double                          m_maxSimulationTime{0.0};
    std::string                     m_simulationName;
    std::string                     m_comments;
    std::vector<SimulationEventDto> m_simulationEvents;
    std::vector<EngineSetDto>       m_stage1Engines;
    std::vector<EngineSetDto>       m_stage2Engines;
    std::vector<EngineSetDto>       m_stage3Engines;
};

}  // namespace QtRocket
