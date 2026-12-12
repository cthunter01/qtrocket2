#pragma once

// The scenarios of the flights with OpenRocket's example extensions, built and run as the Java
// probe that pins them builds and runs them (tools/openrocket-probes/extension-flights:
// ExtensionFlightsProbe, the rebuilt probe of tier 9a, whose ExtPins2.java and ExtPins3.java were
// lost), and printed as the probe prints them, so that a run here and a run of OpenRocket can be
// compared line by line: the seventeen scenarios of tier 9a with RollControl and AirStart on the
// test rockets (ExtensionFlightPins.h, frozen) and those of Milestone 7 with StopSimulation and
// DampingMoment on the example "A simple model rocket" (SimpleRocketExtensionFlightPins.h).
// Test-only; used by extension_flight_tests.cpp.

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/listeners/SimulationListener.h"
#include "simulation/extension/CapturingExtensionOutput.h"

namespace QtRocket::Test
{

/// One scenario of the probe: a rocket with the flight configuration that is simulated, the
/// extensions of the simulation, and how it is run.
struct ExtensionFlightScenario
{
    std::string id;
    /// The test rocket of a scenario of tier 9a; null for one of the example (see document).
    std::unique_ptr<Rocket> rocket;
    FlightConfigurationId   fcid;
    double                  rodLength{1.0};
    /// The fin set whose cant the probe watches, in the caller's rocket and in the simulated
    /// one: the one a RollControl of the scenario turns.
    std::string                                       watchedFinSet;
    std::vector<std::shared_ptr<SimulationExtension>> extensions;
    /// Whether the run is the golden harness's (the engine on conditions with the jitter
    /// removal listeners around the extensions' listeners) and not Simulation::simulate().
    bool jitterRemoved{false};
    /// The start time of the scenario's RollControl.
    double startTime{0.5};
    /// The launch rod: its angle from the vertical and its direction, rad.
    double rodAngle{0.0};
    double rodDirection{0.0};
    /// Whether the flight is the probe's "windy" one: a steady wind of 3 m/s from the direction
    /// 0.7 rad (without turbulence, which is not OpenRocket's random sequence here), a launch
    /// site at 350 m, 28.61 degrees north and 80.6 degrees west with 293.15 K and 97000 Pa in
    /// place of the ISA atmosphere, the WGS84 geodetic computation and the RK6 stepper; else
    /// calm air, the ISA atmosphere at sea level, flat-earth coordinates and RK4.
    bool windy{false};
    /// For a scenario of Milestone 7 (an id "simple-..."): the example "A simple model rocket",
    /// whose first simulation flies with its own options but for those of the stable step (the
    /// random seed 0 fixed, the average wind's standard deviation 0 and the time step of the run,
    /// as StableExtensionFlight.h's flyStableSimpleRocket() sets them); the other fields but the
    /// id, the watched fin set and the extensions are not used then. Null for a scenario of
    /// tier 9a.
    std::unique_ptr<OpenRocketDocument> document;
    /// Where the scenario's extensions that report print (StopSimulation): the probe's "output"
    /// lines, what OpenRocket's printed to the standard output during the run.
    CapturingExtensionOutput output;
};

/// The ids of the probe's scenarios of tier 9a, in its order (those of ExtensionFlightPins.h).
[[nodiscard]] const std::vector<std::string>& extensionFlightScenarioIds();

/// The ids of the probe's scenarios of Milestone 7 on the example "A simple model rocket", in its
/// order (those of SimpleRocketExtensionFlightPins.h): "simple-stop-time" (a StopSimulation at
/// 3 s), "simple-stop-step" (one at the step 100, its stop time 1000 s) and "simple-damping" (a
/// DampingMoment).
[[nodiscard]] const std::vector<std::string>& exampleExtensionFlightScenarioIds();

/// The scenario @p id, newly built.
/// @throws BugError for an id the probe does not have
[[nodiscard]] ExtensionFlightScenario makeExtensionFlightScenario(std::string_view id);

/// Runs @p scenario with the time step @p timeStep and returns the probe's lines for it, the
/// "SCENARIO" line first, and after the "result" line an "output" line for every line the
/// scenario's extensions printed. @p lastListener, when not null, is one more listener of the run,
/// after the extensions' listeners and the probe's own: a perturbation, for the measurement of
/// how far a difference in the last bits of a flight carries.
[[nodiscard]] std::vector<std::string> runExtensionFlightScenario(
    ExtensionFlightScenario& scenario, double timeStep,
    const std::shared_ptr<SimulationListener>& lastListener = nullptr);

/// The tokens of a probe line: its parts between spaces.
[[nodiscard]] std::vector<std::string_view> probeTokens(std::string_view line);

/// What kind of line the tokens @p tokens are: "summary", "branch", "spy", "caller", "result",
/// "column finCant", "event APOGEE", ... (the first token, without what follows a '=' in it,
/// and for an event or a column the second token as well).
[[nodiscard]] std::string probeLineKind(const std::vector<std::string_view>& tokens);

}  // namespace QtRocket::Test
