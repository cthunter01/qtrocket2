#pragma once

namespace QtRocket
{

class DeploymentConfiguration;
class RecoveryDevice;
class RockSimXmlWriter;

/// A RockSim recovery-device deployment event, <SimulationEvent> (OpenRocket's
/// file/rocksim/export/SimulationEventDTO): when one exported parachute or streamer deploys in
/// one simulation. RockSim misspells DeplyTime in its file format; that spelling must be
/// retained for compatibility.
///
/// What the event takes from the device's deployment configuration (SimulationEventDTO.java:
/// 81-110):
/// - PartSerialNo: the serial number of the device's exported part.
/// - Type, by the deploy event: NEVER 0 (no event), EJECTION 1 (at the maximum ejection), LAUNCH 2
///   (at a time after ignition), APOGEE 3 (at a time after apogee) with a delay above 0 and else
///   4 (at apogee), ALTITUDE 5, and LOWER_STAGE_SEPARATION 0: RockSim Standard cannot trigger a
///   sustainer device from lower-stage separation, and "time after ignition" is measured from
///   launch for that device, so using it here could deploy recovery while still ascending.
/// - DeployAltitude: the deploy altitude of an ALTITUDE event, in m; 0.0 for every other event.
/// - DeplyTime: the deploy delay, in s; 0.0 for EJECTION, as RockSim's max-ejection mode has no
///   separate post-ejection delay (the trigger is preserved; a nonzero OpenRocket delay cannot
///   be represented exactly).
/// - DeviceID: 256 for a streamer, else 128 (a parachute).
/// The other elements are fixed: HasDeployed 0, the four DeployedAt_ values 0.0, TestType
/// "28,28,28" and the seven test values "0,0,0".
///
/// write() writes the event's elements alone: the element around them is its owner's
/// (SimulationResultsDto).
class SimulationEventDto final
{
public:
    /// An event of no part: the fields' defaults (Java: the constructor required by JAXB).
    SimulationEventDto() = default;

    /// Converts the deployment @p configuration of the recovery device @p device, whose
    /// exported part has the serial number @p serialNumber.
    SimulationEventDto(const RecoveryDevice& device, const DeploymentConfiguration& configuration,
                       int serialNumber);

    [[nodiscard]] int    getPartSerialNumber() const noexcept { return m_partSerialNumber; }
    [[nodiscard]] int    getType() const noexcept { return m_type; }
    [[nodiscard]] double getDeployAltitude() const noexcept { return m_deployAltitude; }
    [[nodiscard]] double getDeployTime() const noexcept { return m_deployTime; }
    /// DeviceID (Java has no getter: for the tests).
    [[nodiscard]] int getDeviceId() const noexcept { return m_deviceId; }

    /// Writes the event's elements, in JAXB's order, into the element that is open.
    void write(RockSimXmlWriter& writer) const;

private:
    int    m_partSerialNumber{0};
    int    m_type{0};
    double m_deployAltitude{0.0};
    double m_deployTime{0.0};
    int    m_deviceId{0};
};

}  // namespace QtRocket
