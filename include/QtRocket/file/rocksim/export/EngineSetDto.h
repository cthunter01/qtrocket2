#pragma once

#include <string>

namespace QtRocket
{

class Motor;
class MotorConfiguration;
class RockSimXmlWriter;

/// A motor installed in one physical RockSim motor mount, <EngineSet> (OpenRocket's
/// file/rocksim/export/EngineSetDTO). RockSim requires clustered motors to be represented by
/// repeated EngineSet entries, each with EngineCount equal to one and its own mount serial
/// number.
///
/// What the engine takes from the motor configuration (EngineSetDTO.java:72-94), in the order of
/// its elements:
/// - EngineCount: 1.
/// - EngineCode: the motor's code, or its designation when the code is blank (engineCodeOf()).
/// - IgnitionDelay: the delay after RockSim's stage separation that the caller gives, in s.
/// - EngineMfg: the display name of a ThrustCurveMotor's manufacturer, generally the canonical
///   vendor name expected by RockSim's engine database (for example, "Cesaroni Technology
///   Inc."); the empty text for a motor of another kind.
/// - EngineOverhang: the mount's motor overhang, in mm.
/// - CasingCG: 0.0.
/// - MountSerialNo: the serial number of the exported mount.
/// - EjectionDelay: the delay RockSim uses for ejection and staging that the caller gives, in s;
///   -2.0, RockSim's "no ejection charge", for Motor::kPluggedDelay.
/// - RotateXaboutY and RotateEngineAxisAboutX: 0.0.
///
/// write() writes the engine's elements alone: the element around them is its owner's
/// (SimulationResultsDto).
class EngineSetDto final
{
public:
    /// EngineCount, of every engine (Java: the final field engineCount and its getter).
    static constexpr int kEngineCount = 1;

    /// RockSim's ejection delay of a motor without an ejection charge.
    static constexpr double kRockSimNoEjectionCharge = -2.0;

    /// An engine of no motor: the fields' defaults (Java: the constructor required by JAXB).
    EngineSetDto() = default;

    /// Converts one OpenRocket motor configuration for one exported physical mount, with its own
    /// ignition and ejection delays.
    /// @throws BugError when @p motorConfiguration has no motor
    EngineSetDto(const MotorConfiguration& motorConfiguration, int serialNumber);

    /// Converts one motor while applying RockSim-compatible staging timings:
    /// @p exportedIgnitionDelay, the delay after RockSim's stage separation, and
    /// @p exportedEjectionDelay, the delay RockSim uses for ejection and staging.
    /// @throws BugError when @p motorConfiguration has no motor
    EngineSetDto(const MotorConfiguration& motorConfiguration, int serialNumber,
                 double exportedIgnitionDelay, double exportedEjectionDelay);

    /// The EngineCode of @p motor: its code, or its designation when the code is blank (Java:
    /// "code == null || code.isBlank() ? motor.getDesignation() : code"; a motor's code is never
    /// null here).
    [[nodiscard]] static std::string engineCodeOf(const Motor& motor);

    [[nodiscard]] const std::string& getEngineCode() const noexcept { return m_engineCode; }
    [[nodiscard]] double             getIgnitionDelay() const noexcept { return m_ignitionDelay; }
    [[nodiscard]] const std::string& getEngineManufacturer() const noexcept
    {
        return m_engineManufacturer;
    }
    [[nodiscard]] double getEngineOverhang() const noexcept { return m_engineOverhang; }
    [[nodiscard]] int    getMountSerialNumber() const noexcept { return m_mountSerialNumber; }
    [[nodiscard]] double getEjectionDelay() const noexcept { return m_ejectionDelay; }

    /// Formats this motor as RockSim displays it in the simulation list: the motor code; then
    /// "-Plugged" for a motor without an ejection charge, else "-" and the ejection delay (as a
    /// whole number when it is one, Java's (long) cast, else as Double.toString() writes it);
    /// then, for an ignition delay above 0, "-" and that delay with two decimals (Java:
    /// String.format(Locale.ROOT, "%.2f")).
    [[nodiscard]] std::string getDisplayName() const;

    /// Writes the engine's elements, in JAXB's order, into the element that is open.
    void write(RockSimXmlWriter& writer) const;

private:
    std::string m_engineCode;
    double      m_ignitionDelay{0.0};
    std::string m_engineManufacturer;
    double      m_engineOverhang{0.0};
    int         m_mountSerialNumber{0};
    double      m_ejectionDelay{0.0};
};

}  // namespace QtRocket
