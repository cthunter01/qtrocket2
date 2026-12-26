#include "QtRocket/file/rocksim/export/EngineSetDto.h"

#include <cmath>
#include <memory>
#include <string>
#include <string_view>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

// The fixed values of an engine.
constexpr double kCasingCG               = 0.0;
constexpr double kRotateXAboutY          = 0.0;
constexpr double kRotateEngineAxisAboutX = 0.0;

/// The decimals of an ignition delay in the display name (Java: "%.2f").
constexpr int kIgnitionDelayDecimals = 2;

/// Java: formatNumber(). A whole number is written as Java's (long) cast of it gives it (so -0.0
/// is "0", and a value beyond the range of a long is the nearest long), any other value as
/// Double.toString() does. std::nearbyint() is Java's Math.rint().
[[nodiscard]] std::string formatNumber(double value)
{
    if (value == std::nearbyint(value))
    {
        return std::to_string(MathUtil::javaLongCast(value));
    }
    return Strings::javaDoubleToString(value);
}

}  // namespace

EngineSetDto::EngineSetDto(const MotorConfiguration& motorConfiguration, int serialNumber)
  : EngineSetDto(motorConfiguration, serialNumber, motorConfiguration.getIgnitionDelay(),
                 motorConfiguration.getEjectionDelay())
{
}

EngineSetDto::EngineSetDto(const MotorConfiguration& motorConfiguration, int serialNumber,
                           double exportedIgnitionDelay, double exportedEjectionDelay)
  : m_ignitionDelay(exportedIgnitionDelay),
    m_engineOverhang(motorConfiguration.getMount().getMotorOverhang() *
                     RockSimCommonConstants::kRockSimToOpenRocketLength),
    m_mountSerialNumber(serialNumber)
{
    // Java: a NullPointerException for a configuration without a motor. No caller gives one: a
    // flight configuration's motors are those of the mounts that have one.
    const std::shared_ptr<const Motor>& motor = motorConfiguration.getMotor();
    QTROCKET_ASSERT(motor != nullptr);
    m_engineCode = engineCodeOf(*motor);

    if (exportedEjectionDelay == Motor::kPluggedDelay)
    {
        m_ejectionDelay = kRockSimNoEjectionCharge;
    }
    else
    {
        m_ejectionDelay = exportedEjectionDelay;
    }

    if (const auto* const thrustCurveMotor = dynamic_cast<const ThrustCurveMotor*>(motor.get()))
    {
        // The display name is generally the canonical vendor name expected by RockSim's engine
        // database (for example, "Cesaroni Technology Inc.").
        m_engineManufacturer = thrustCurveMotor->getManufacturer().getDisplayName();
    }
}

std::string EngineSetDto::engineCodeOf(const Motor& motor)
{
    const std::string& code = motor.getCode();
    return Strings::javaIsBlank(code) ? motor.getDesignation() : code;
}

std::string EngineSetDto::getDisplayName() const
{
    std::string result = m_engineCode;
    if (m_ejectionDelay == kRockSimNoEjectionCharge)
    {
        result += "-Plugged";
    }
    else
    {
        result += '-';
        result += formatNumber(m_ejectionDelay);
    }
    if (m_ignitionDelay > 0.0)
    {
        result += '-';
        result += Strings::formatFixed(m_ignitionDelay, kIgnitionDelayDecimals);
    }
    return result;
}

void EngineSetDto::write(RockSimXmlWriter& writer) const
{
    writer.element(RockSimCommonConstants::kEngineCount, kEngineCount);
    writer.element(RockSimCommonConstants::kEngineCode, std::string_view{m_engineCode});
    writer.element(RockSimCommonConstants::kIgnitionDelay, m_ignitionDelay);
    writer.element(RockSimCommonConstants::kEngineMfg, std::string_view{m_engineManufacturer});
    writer.element(RockSimCommonConstants::kEngineOverhang, m_engineOverhang);
    writer.element(RockSimCommonConstants::kCasingCg, kCasingCG);
    writer.element(RockSimCommonConstants::kMountSerialNumber, m_mountSerialNumber);
    writer.element(RockSimCommonConstants::kEjectionDelay, m_ejectionDelay);
    writer.element(RockSimCommonConstants::kRotateXAboutY, kRotateXAboutY);
    writer.element(RockSimCommonConstants::kRotateEngineAxisAboutX, kRotateEngineAxisAboutX);
}

}  // namespace QtRocket
