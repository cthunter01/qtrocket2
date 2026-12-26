#pragma once

#include <string>

namespace QtRocket
{

/// The texts of the design report (DesignReport), each with OpenRocket's English text as its
/// default (DesignReport.java:139-162, and the "Total:" of addMotorData(), :500).
///
/// OpenRocket bug (to be numbered): The reports' labels are English constants without message keys
/// OpenRocket prints these labels in English whatever the language of its window: they are Java
/// constants, not messages. QtRocket's report takes them from its caller, so that the GUI gives
/// the tr() of each (the core is Qt-free and translates nothing). The labels of the eight data
/// lines end with the blank that separates them from their values, as OpenRocket's do.
struct DesignReportTexts
{
    /// The title (ROCKET_DESIGN).
    std::string rocketDesign{"Rocket Design"};

    /// The labels of the data lines below the figure (STAGES to CP); the first line, the design's
    /// name, has none.
    std::string stages{"Stages: "};
    /// The mass of a design with motors in more than one stage, in one stage, and without motors.
    std::string massWithMotors{"Mass (with motors): "};
    std::string massWithMotor{"Mass (with motor): "};
    std::string massEmpty{"Mass (Empty): "};
    std::string stability{"Stability: "};
    std::string cg{"CG: "};
    std::string cp{"CP: "};

    /// The motor table's eight column headings (MOTOR to SIZE), in the columns' order.
    std::string motor{"Motor"};
    std::string averageThrust{"Avg Thrust"};
    std::string burnTime{"Burn Time"};
    std::string maxThrust{"Max Thrust"};
    std::string totalImpulse{"Total Impulse"};
    std::string thrustToWeight{"Thrust to Wt"};
    std::string motorWeight{"Motor Wt"};
    std::string size{"Size"};

    /// The flight table's eight labels (ALTITUDE to LANDING_VELOCITY), in Java's order of the
    /// constants; the table's rows are Altitude, Flight Time, Time to Apogee, Optimum Delay,
    /// Velocity off Pad, Max Velocity, Velocity at Deployment and Landing Velocity.
    std::string altitude{"Altitude"};
    std::string flightTime{"Flight Time"};
    std::string optimumDelay{"Optimum Delay"};
    std::string timeToApogee{"Time to Apogee"};
    std::string velocityOffPad{"Velocity off Pad"};
    std::string maxVelocity{"Max Velocity"};
    std::string deploymentVelocity{"Velocity at Deployment"};
    std::string landingVelocity{"Landing Velocity"};

    /// The first cell of the motor table's last row, the sums of a configuration with more than
    /// one motor.
    std::string total{"Total:"};
};

}  // namespace QtRocket
