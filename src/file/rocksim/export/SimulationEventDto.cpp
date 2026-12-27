#include "QtRocket/file/rocksim/export/SimulationEventDto.h"

#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/RecoveryDevice.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

namespace
{

using DeployEvent = DeploymentConfiguration::DeployEvent;

// RockSim's event types.
constexpr int kNoEvent             = 0;
constexpr int kAtMaxEjection       = 1;
constexpr int kAtTimeAfterIgnition = 2;
constexpr int kAtTimeAfterApogee   = 3;
constexpr int kAtApogee            = 4;
constexpr int kAtAltitude          = 5;

// RockSim's device ids.
constexpr int kParachuteDevice = 128;
constexpr int kStreamerDevice  = 256;

// The fixed values of an event that was never simulated.
constexpr int              kHasDeployed = 0;
constexpr double           kDeployedAt  = 0.0;
constexpr std::string_view kUnusedTestValues{"0,0,0"};
constexpr std::string_view kStandardTestTypes{"28,28,28"};

/// Java: toRockSimType().
[[nodiscard]] int toRockSimType(DeployEvent event, double delay)
{
    switch (event)
    {
        case DeployEvent::NEVER:
            return kNoEvent;
        case DeployEvent::EJECTION:
            return kAtMaxEjection;
        case DeployEvent::LAUNCH:
            return kAtTimeAfterIgnition;
        case DeployEvent::APOGEE:
            return delay > 0.0 ? kAtTimeAfterApogee : kAtApogee;
        case DeployEvent::ALTITUDE:
            return kAtAltitude;
        case DeployEvent::LOWER_STAGE_SEPARATION:
            // RockSim Standard cannot trigger a sustainer device from lower-stage separation.
            // "Time after ignition" is measured from launch for that device, so using it here
            // could deploy recovery while still ascending.
            return kNoEvent;
    }
    QTROCKET_UNREACHABLE();
}

}  // namespace

SimulationEventDto::SimulationEventDto(const RecoveryDevice&          device,
                                       const DeploymentConfiguration& configuration,
                                       int                            serialNumber)
  : m_partSerialNumber(serialNumber),
    m_type(toRockSimType(configuration.getDeployEvent(), configuration.getDeployDelay())),
    m_deployAltitude(configuration.getDeployAltitude()),
    m_deployTime(configuration.getDeployDelay()),
    m_deviceId(dynamic_cast<const Streamer*>(&device) != nullptr ? kStreamerDevice
                                                                 : kParachuteDevice)
{
    if (configuration.getDeployEvent() == DeployEvent::EJECTION)
    {
        // RockSim's max-ejection mode has no separate post-ejection delay. Preserve the trigger;
        // a nonzero OpenRocket delay cannot be represented exactly.
        m_deployTime = 0.0;
    }
    if (configuration.getDeployEvent() != DeployEvent::ALTITUDE)
    {
        m_deployAltitude = 0.0;
    }
}

void SimulationEventDto::write(RockSimXmlWriter& writer) const
{
    writer.element(RockSimCommonConstants::kPartSerialNumber, m_partSerialNumber);
    writer.element(RockSimCommonConstants::kEventType, m_type);
    writer.element(RockSimCommonConstants::kDeployAltitude, m_deployAltitude);
    writer.element(RockSimCommonConstants::kDeplyTime, m_deployTime);
    writer.element(RockSimCommonConstants::kHasDeployed, kHasDeployed);
    writer.element(RockSimCommonConstants::kDeployedAtAltitude, kDeployedAt);
    writer.element(RockSimCommonConstants::kDeployedAtVelocity, kDeployedAt);
    writer.element(RockSimCommonConstants::kDeployedAtRange, kDeployedAt);
    writer.element(RockSimCommonConstants::kDeployedAtTime, kDeployedAt);
    writer.element(RockSimCommonConstants::kDeviceId, m_deviceId);
    writer.element(RockSimCommonConstants::kTestType, kStandardTestTypes);
    writer.element(RockSimCommonConstants::kTestCondition, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValueAltitude, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValueDegrees, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValuePressure, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValueMach, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValueTime, kUnusedTestValues);
    writer.element(RockSimCommonConstants::kTestValueQ, kUnusedTestValues);
}

}  // namespace QtRocket
