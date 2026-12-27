#include "QtRocket/file/rocksim/export/EngineSetDto.h"

// A motor in one physical RockSim motor mount, rule by rule (OpenRocket's
// EngineSetDTO.java:72-147): the ten elements of an <EngineSet> and the name RockSim shows for
// it. OpenRocket's JUnit tests pin this through RockSimSimulationExportTest
// (rocksim_simulation_export_tests.cpp); the other expectations are the Java source's.

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "file/rocksim/export/RockSimSimulationTestSupport.h"

namespace
{

using QtRocket::EngineSetDto;
using QtRocket::FlightConfigurationId;
using QtRocket::InnerTube;
using QtRocket::Motor;
using QtRocket::MotorConfiguration;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktMakeMotor;

/// The text of the element <EngineSet> of @p engine.
[[nodiscard]] std::string engineTextOf(const EngineSetDto& engine)
{
    QtRocket::RockSimXmlWriter writer;
    writer.startElement("EngineSet");
    engine.write(writer);
    writer.endElement();
    return writer.text();
}

/// A motor that is no ThrustCurveMotor, with the code "P1" and the designation "Plain-1".
class PlainMotor final : public Motor
{
public:
    [[nodiscard]] Type               getMotorType() const override { return Type::UNKNOWN; }
    [[nodiscard]] const std::string& getCode() const override { return m_code; }
    [[nodiscard]] const std::string& getCommonName() const override { return m_code; }
    [[nodiscard]] std::string getCommonName(double /*delay*/) const override { return m_code; }
    [[nodiscard]] const std::string& getDesignation() const override { return m_designation; }
    [[nodiscard]] std::string        getDesignation(double /*delay*/) const override
    {
        return m_designation;
    }
    [[nodiscard]] const std::string& getDescription() const override { return m_empty; }
    [[nodiscard]] double             getDiameter() const override { return 0.029; }
    [[nodiscard]] double             getLength() const override { return 0.1; }
    [[nodiscard]] const std::string& getDigest() const override { return m_empty; }
    [[nodiscard]] double             getLaunchCGx() const override { return 0; }
    [[nodiscard]] double             getBurnoutCGx() const override { return 0; }
    [[nodiscard]] double             getLaunchMass() const override { return 0; }
    [[nodiscard]] double             getBurnoutMass() const override { return 0; }
    [[nodiscard]] double             getBurnTimeEstimate() const override { return 0; }
    [[nodiscard]] double             getAverageThrustEstimate() const override { return 0; }
    [[nodiscard]] double             getMaxThrustEstimate() const override { return 0; }
    [[nodiscard]] double             getTotalImpulseEstimate() const override { return 0; }
    [[nodiscard]] double             getBurnTime() const override { return 0; }
    [[nodiscard]] double             getThrust(double /*motorTime*/) const override { return 0; }
    [[nodiscard]] double             getTotalMass(double /*motorTime*/) const override { return 0; }
    [[nodiscard]] double getPropellantMass(double /*motorTime*/) const override { return 0; }
    [[nodiscard]] double getCMx(double /*motorTime*/) const override { return 0; }
    [[nodiscard]] double getUnitIxx() const override { return 0; }
    [[nodiscard]] double getUnitIyy() const override { return 0; }
    [[nodiscard]] double getUnitIzz() const override { return 0; }

private:
    std::string m_code{"P1"};
    std::string m_designation{"Plain-1"};
    std::string m_empty;
};

/// A reloadable motor as RockSimSimulationExportTest.makeMotor() makes them, of the
/// manufacturer "AeroTech", with the designation "H148R" and the code @p code.
[[nodiscard]] std::shared_ptr<const Motor> motorWithCode(std::string code)
{
    QtRocket::Result<QtRocket::ThrustCurveMotor> motor =
        QtRocket::ThrustCurveMotor::Builder()
            .setManufacturer(QtRocket::Manufacturer::getManufacturer("AeroTech"))
            .setDesignation("H148R")
            .setCode(std::move(code))
            .setMotorType(Motor::Type::RELOAD)
            .setDiameter(0.029)
            .setLength(0.12)
            .setTimePoints({0.0, 1.0})
            .setThrustPoints({100.0, 0.0})
            .setCGPoints({QtRocket::Coordinate(0.06, 0.0, 0.0, 0.1),
                          QtRocket::Coordinate(0.06, 0.0, 0.0, 0.06)})
            .build();
    if (!motor)
    {
        ADD_FAILURE() << motor.error().toString();
        return nullptr;
    }
    return std::make_shared<const QtRocket::ThrustCurveMotor>(std::move(*motor));
}

/// A motor mount with an overhang of 12 mm and one motor configuration: the motor @p motor with
/// an ejection delay of 7 s, ignited 0.3 s after the burnout below.
struct MountWithAMotor
{
    InnerTube             mount;
    FlightConfigurationId configurationId;
    MotorConfiguration    configuration{mount, configurationId};

    explicit MountWithAMotor(std::shared_ptr<const Motor> motor)
    {
        mount.setMotorMount(true);
        mount.setMotorOverhang(0.012);
        configuration.setMotor(std::move(motor));
        configuration.setEjectionDelay(7.0);
        configuration.setIgnitionDelay(0.3);
        configuration.setIgnitionEvent(QtRocket::IgnitionEvent::BURNOUT);
    }

    /// The engine of the configuration with the ignition delay @p ignitionDelay and the ejection
    /// delay @p ejectionDelay, in the mount 4.
    [[nodiscard]] EngineSetDto engine(double ignitionDelay, double ejectionDelay) const
    {
        return {configuration, 4, ignitionDelay, ejectionDelay};
    }

    /// The display name of engine(@p ignitionDelay, @p ejectionDelay).
    [[nodiscard]] std::string displayName(double ignitionDelay, double ejectionDelay) const
    {
        return engine(ignitionDelay, ejectionDelay).getDisplayName();
    }
};

// ============================================================================== the elements

// An engine of no motor: JAXB's constructor leaves the fields at their defaults, and the count
// is 1 whatever the engine. The whole element, in JAXB's order.
TEST(EngineSetDto, AnEngineOfNoMotorHasTheDefaults)
{
    const EngineSetDto engine;
    EXPECT_EQ(EngineSetDto::kEngineCount, 1);
    EXPECT_EQ(engine.getEngineCode(), "");
    EXPECT_EQ(engine.getEngineManufacturer(), "");
    EXPECT_EQ(engine.getMountSerialNumber(), 0);
    EXPECT_EQ(engineTextOf(engine),
              "<EngineSet>\n"
              "    <EngineCount>1</EngineCount>\n"
              "    <EngineCode></EngineCode>\n"
              "    <IgnitionDelay>0.0</IgnitionDelay>\n"
              "    <EngineMfg></EngineMfg>\n"
              "    <EngineOverhang>0.0</EngineOverhang>\n"
              "    <CasingCG>0.0</CasingCG>\n"
              "    <MountSerialNo>0</MountSerialNo>\n"
              "    <EjectionDelay>0.0</EjectionDelay>\n"
              "    <RotateXaboutY>0.0</RotateXaboutY>\n"
              "    <RotateEngineAxisAboutX>0.0</RotateEngineAxisAboutX>\n"
              "</EngineSet>");
}

// What an engine takes from its motor configuration (EngineSetDTO.java:72-94): the motor's
// designation as its code (a motor made as the tests' have no code), the manufacturer's display
// name, the mount's overhang in mm, the serial number given, and the two delays given, which
// are not the configuration's own.
TEST(EngineSetDto, AnEngineTakesItsValuesFromTheMotorConfiguration)
{
    const MountWithAMotor design(rktMakeMotor("AeroTech", "H148R"));
    const EngineSetDto    engine = design.engine(0.75, 2.5);
    EXPECT_EQ(engine.getEngineCode(), "H148R");
    EXPECT_EQ(engine.getEngineManufacturer(), "AeroTech");
    EXPECT_EQ(engine.getIgnitionDelay(), 0.75);
    EXPECT_EQ(engine.getEjectionDelay(), 2.5);
    EXPECT_EQ(engine.getEngineOverhang(), 0.012 * 1000);
    EXPECT_EQ(engine.getMountSerialNumber(), 4);

    const std::string text = engineTextOf(engine);
    EXPECT_EQ(
        rktFieldNames(text),
        (std::vector<std::string>{"EngineCount", "EngineCode", "IgnitionDelay", "EngineMfg",
                                  "EngineOverhang", "CasingCG", "MountSerialNo", "EjectionDelay",
                                  "RotateXaboutY", "RotateEngineAxisAboutX"}));
    EXPECT_EQ(rktElementText(text, "EngineCount"), "1");
    EXPECT_EQ(rktElementText(text, "EngineCode"), "H148R");
    EXPECT_EQ(rktElementText(text, "IgnitionDelay"), "0.75");
    EXPECT_EQ(rktElementText(text, "EngineMfg"), "AeroTech");
    EXPECT_EQ(rktElementText(text, "EngineOverhang"), "12.0");
    EXPECT_EQ(rktElementText(text, "CasingCG"), "0.0");
    EXPECT_EQ(rktElementText(text, "MountSerialNo"), "4");
    EXPECT_EQ(rktElementText(text, "EjectionDelay"), "2.5");
    EXPECT_EQ(rktElementText(text, "RotateXaboutY"), "0.0");
    EXPECT_EQ(rktElementText(text, "RotateEngineAxisAboutX"), "0.0");
}

// The constructor without delays takes the configuration's own (EngineSetDTO.java:59-62).
TEST(EngineSetDto, TheConstructorWithoutDelaysTakesTheConfigurationsOwn)
{
    const MountWithAMotor design(rktMakeMotor("Estes", "D12"));
    const EngineSetDto    engine(design.configuration, 9);
    EXPECT_EQ(engine.getIgnitionDelay(), 0.3);
    EXPECT_EQ(engine.getEjectionDelay(), 7.0);
    EXPECT_EQ(engine.getMountSerialNumber(), 9);
    EXPECT_EQ(engine.getEngineManufacturer(), "Estes");
    EXPECT_EQ(engine.getDisplayName(), "D12-7-0.30");
}

// The code of an engine is the motor's code, and the motor's designation when the code is blank
// (EngineSetDTO.java:75-76: empty, or white space alone as String.isBlank() takes it).
TEST(EngineSetDto, TheCodeIsTheMotorsCodeOrItsDesignationWhenTheCodeIsBlank)
{
    const std::shared_ptr<const Motor> withCode = motorWithCode("H148");
    const std::shared_ptr<const Motor> without  = motorWithCode("");
    const std::shared_ptr<const Motor> blank    = motorWithCode(" \t ");
    ASSERT_NE(withCode, nullptr);
    ASSERT_NE(without, nullptr);
    ASSERT_NE(blank, nullptr);
    EXPECT_EQ(EngineSetDto::engineCodeOf(*withCode), "H148");
    EXPECT_EQ(EngineSetDto::engineCodeOf(*without), "H148R");
    EXPECT_EQ(EngineSetDto::engineCodeOf(*blank), "H148R");
    EXPECT_EQ(MountWithAMotor(withCode).engine(0.0, 0.0).getEngineCode(), "H148");
    EXPECT_EQ(MountWithAMotor(blank).engine(0.0, 0.0).getEngineCode(), "H148R");
}

// The manufacturer is the display name of a thrust curve motor's manufacturer, the vendor name
// RockSim's engine database expects, whatever abbreviation the motor was made with; a motor of
// another kind has none, which the file holds as an empty text (EngineSetDTO.java:88-93).
TEST(EngineSetDto, TheManufacturerIsAThrustCurveMotorsDisplayName)
{
    const MountWithAMotor cesaroni(rktMakeMotor("CTI", "I216"));
    EXPECT_EQ(cesaroni.engine(0.0, 0.0).getEngineManufacturer(), "Cesaroni Technology Inc.");

    const MountWithAMotor plain(std::make_shared<const PlainMotor>());
    const EngineSetDto    engine = plain.engine(0.0, 3.0);
    EXPECT_EQ(engine.getEngineManufacturer(), "");
    EXPECT_EQ(engine.getEngineCode(), "P1");
    EXPECT_EQ(engine.getDisplayName(), "P1-3");
    EXPECT_TRUE(engineTextOf(engine).contains("    <EngineMfg></EngineMfg>\n"));
}

// A motor without an ejection charge, Motor::kPluggedDelay, is RockSim's ejection delay -2.0;
// every other delay is written as it is (EngineSetDTO.java:82-86).
TEST(EngineSetDto, APluggedMotorHasRockSimsEjectionDelayOfNoCharge)
{
    const MountWithAMotor design(rktMakeMotor("AeroTech", "H148R"));
    EXPECT_EQ(EngineSetDto::kRockSimNoEjectionCharge, -2.0);
    EXPECT_EQ(design.engine(0.0, Motor::kPluggedDelay).getEjectionDelay(), -2.0);
    EXPECT_EQ(
        rktElementText(engineTextOf(design.engine(0.0, Motor::kPluggedDelay)), "EjectionDelay"),
        "-2.0");
    EXPECT_EQ(design.engine(0.0, 0.0).getEjectionDelay(), 0.0);
    EXPECT_EQ(design.engine(0.0, -1.0).getEjectionDelay(), -1.0);
    EXPECT_EQ(design.engine(0.0, 1e30).getEjectionDelay(), 1e30);
}

// A motor configuration without a motor has no engine: Java's NullPointerException is a broken
// invariant here.
TEST(EngineSetDto, AConfigurationWithoutAMotorIsABug)
{
    InnerTube                   mount;
    const FlightConfigurationId configurationId;
    const MotorConfiguration    empty(mount, configurationId);
    ASSERT_TRUE(empty.isEmpty());
    EXPECT_THROW(EngineSetDto(empty, 1), QtRocket::BugError);
    EXPECT_THROW(EngineSetDto(empty, 1, 0.0, 0.0), QtRocket::BugError);
}

// ============================================================================== the display name

// The name RockSim shows for an engine is its code, then the ejection delay: "Plugged" for a
// motor without a charge (EngineSetDTO.java:129-135).
TEST(EngineSetDto, TheDisplayNameOfAPluggedMotorSaysPlugged)
{
    const MountWithAMotor design(rktMakeMotor("AeroTech", "H148R"));
    EXPECT_EQ(design.displayName(0.0, Motor::kPluggedDelay), "H148R-Plugged");
    // An ejection delay of -2.0 itself is RockSim's "no charge" too.
    EXPECT_EQ(design.displayName(0.0, -2.0), "H148R-Plugged");
}

// An ejection delay that is a whole number is written without decimals, as Java's (long) cast
// of it gives it; any other as Double.toString() writes it (formatNumber(), :142-147).
TEST(EngineSetDto, TheDisplayNamesEjectionDelayIsAWholeNumberOrADouble)
{
    const MountWithAMotor design(rktMakeMotor("Estes", "C6"));
    EXPECT_EQ(design.displayName(0.0, 5.0), "C6-5");
    EXPECT_EQ(design.displayName(0.0, 0.0), "C6-0");
    EXPECT_EQ(design.displayName(0.0, 0.5), "C6-0.5");
    EXPECT_EQ(design.displayName(0.0, 12.25), "C6-12.25");
    EXPECT_EQ(design.displayName(0.0, -1.0), "C6--1");
    EXPECT_EQ(design.displayName(0.0, 1.0E-5), "C6-1.0E-5");
}

// The edges of formatNumber(): a negative zero is a whole number, 0; a whole number beyond the
// range of a long is the nearest long, as Java's cast saturates; NaN is no whole number.
TEST(EngineSetDto, TheDisplayNamesEjectionDelayAtTheEdges)
{
    const MountWithAMotor design(rktMakeMotor("Estes", "C6"));
    EXPECT_EQ(design.displayName(0.0, -0.0), "C6-0");
    EXPECT_TRUE(std::signbit(design.engine(0.0, -0.0).getEjectionDelay()));
    EXPECT_EQ(design.displayName(0.0, 1e30), "C6-9223372036854775807");
    EXPECT_EQ(design.displayName(0.0, -1e30), "C6--9223372036854775808");
    EXPECT_EQ(design.displayName(0.0, -std::numeric_limits<double>::infinity()),
              "C6--9223372036854775808");
    EXPECT_EQ(design.displayName(0.0, std::numeric_limits<double>::quiet_NaN()), "C6-NaN");
    // The largest double below 2^53 that is no whole number, and the whole number beside it.
    EXPECT_EQ(design.displayName(0.0, 4503599627370495.5), "C6-4.5035996273704955E15");
    EXPECT_EQ(design.displayName(0.0, 4503599627370496.0), "C6-4503599627370496");
}

// An ignition delay above 0 follows with two decimals, rounded half up as Java's "%.2f" rounds;
// one that is 0, negative or no number is left out (EngineSetDTO.java:136-138).
TEST(EngineSetDto, TheDisplayNameEndsWithAnIgnitionDelayAboveZero)
{
    const MountWithAMotor design(rktMakeMotor("Estes", "D12"));
    EXPECT_EQ(design.displayName(0.3, 0.5), "D12-0.5-0.30");
    EXPECT_EQ(design.displayName(1.25, Motor::kPluggedDelay), "D12-Plugged-1.25");
    EXPECT_EQ(design.displayName(2.0, 7.0), "D12-7-2.00");
    EXPECT_EQ(design.displayName(0.125, 7.0), "D12-7-0.13");
    EXPECT_EQ(design.displayName(0.004, 7.0), "D12-7-0.00");
    EXPECT_EQ(design.displayName(123.456, 7.0), "D12-7-123.46");
    EXPECT_EQ(design.displayName(0.0, 7.0), "D12-7");
    EXPECT_EQ(design.displayName(-0.0, 7.0), "D12-7");
    EXPECT_EQ(design.displayName(-1.5, 7.0), "D12-7");
    EXPECT_EQ(design.displayName(std::numeric_limits<double>::quiet_NaN(), 7.0), "D12-7");
}

}  // namespace
