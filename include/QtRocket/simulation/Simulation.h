#pragma once

#include <array>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/simulation/LandingDispersionSettings.h"
#include "QtRocket/simulation/PlotAppearance.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/SimulationExtensionSnapshot.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class FlightConfiguration;
class FlightData;
class FlightDataType;
class OpenRocketDocument;
class Preferences;
class Rocket;
class SimulationExtension;
class SimulationListener;
class WarningSet;

/// A simulation of a rocket: its flight configuration, its options, its extensions and the data
/// of its last run (OpenRocket's document/Simulation).
///
/// Placement: OpenRocket keeps Simulation (and PlotAppearance) in its document package. They
/// live in simulation/ here, because SimulationConditions and the simulation engine need the
/// Simulation, and document/ builds on simulation/, never the reverse (MotorClusterState, which
/// OpenRocket keeps in simulation and which lives in mass/ here, is the precedent). The
/// document is only declared here, and a Simulation never calls it.
///
/// The document and changed(): Java's Simulation adds its document as a change listener of
/// itself in its constructors (addChangeListener(document)) and never takes it away. Here it
/// is the document that listens: OpenRocketDocument connects itself to changed() when a
/// simulation enters its list of simulations, and disconnects when the simulation leaves the
/// list. What differs from Java through that:
/// - a simulation made with a document but not yet added to it does not tell the document of
///   its changes (in Java such a change already marks the document as not saved);
/// - a simulation made without a document and then added to one is heard by that document (in
///   Java it never is);
/// - a simulation that was removed from its document is no longer heard (in Java it still is).
///
/// The rocket: the caller owns it. A Simulation refers to its rocket without owning it, so the
/// rocket must outlive the simulation and every copy(), clone() and cloneForUndo() of it. The
/// one exception is duplicateForIndependentSimulation(), whose duplicate owns the private copy
/// of the rocket it was made with (and so do its own copies). setFlightConfigurationId()
/// creates the configuration in the rocket when the rocket lacks it, and
/// duplicateForIndependentSimulation() copies the rocket: both belong to the thread that owns
/// the rocket.
///
/// Preferences: OpenRocket reads the global application preferences and asks its injector for
/// the default simulation options and the RocketDescriptor. Here the preferences are passed in:
/// - a constructor without preferences takes the built-in default options, SimulationOptions(),
///   which are not what OpenRocket gives a new simulation: there the launch conditions of the
///   preferences are applied, and those of an empty preference store include a wind of 2 m/s
///   (see DefaultSimulationOptionFactory). SimulationOptions() is calm.
/// - a constructor with a Preferences& does what Java does with that store: the options are
///   SimulationOptions(preferences) with copyConditionsFrom(DefaultSimulationOptionFactory(
///   preferences).getDefault()).
/// The simulation keeps a pointer to the store (it must outlive the simulation and its copies):
/// it gives the name of the flight configuration that simulate() records (the default
/// configuration name and the motor naming), and the default options of duplicateSimulation().
/// Without a store both use the built-in defaults. Every copy and duplicate of a simulation,
/// duplicateForIndependentSimulation() included, refers to the same store, and so do their
/// options (which write the stepper method they are given to it), as every simulation of
/// OpenRocket reads and writes the one application preferences. The store is safe to use from
/// several threads (see Preferences, "Threads").
///
/// The status: getStatus() works the status out from what it finds (see there); it is not a
/// plain getter. The options may be changed freely (getOptions()): a change emits changed(),
/// and the next getStatus() of a simulation whose data was up to date finds it OUTDATED. So may
/// the extensions (getSimulationExtensions()), which the record of a run keeps a snapshot of
/// (OpenRocket bug 136): whoever changes the list or configures an extension calls
/// notifyExtensionsChanged(), which emits changed(), and the next getStatus() finds the data
/// OUTDATED.
///
/// Change events (Java: ChangeSource; addChangeListener()/removeChangeListener() are
/// changed().connect()/disconnect()): changed() is emitted by setFlightConfigurationId(),
/// setName() and setLandingDispersionSettings() when they change something, by syncModId(),
/// notifyExtensionsChanged(), setPlotAppearance(), setPlotAppearances(), simulate() and
/// adoptRun() always, and whenever the options emit theirs (Java: the ConditionListener), except
/// for the options of a copy() or a cloneForUndo(), which Java leaves without that listener.
///
/// Copies, with exactly what Java's Object.clone() shares: a copy(), a clone() and a
/// cloneForUndo() refer to the same rocket and document, share the plot appearances with the
/// original (one map: an appearance set through either shows in both; Java's shallow clone
/// copies the reference to the map) and have copies of the options and clones of the
/// extensions; none of them has the original's connections to changed(). See each for the
/// rest. duplicateSimulation() and duplicateForIndependentSimulation() make a new simulation
/// with a plot appearance map of its own.
///
/// Threads: a Simulation is not thread-safe (Java enforces single-threaded access with a
/// SafetyMutex, which is not ported). Simulations of one design that must run at the same time
/// each run on a duplicateForIndependentSimulation(). What such duplicates still share with
/// the simulation they were made from, and with each other, is the preference store, which is
/// thread-safe: the thread that owns the store may write to it while they run. A run made that
/// way comes back to the simulation through adoptRun(), on the thread that owns it
/// (SimulationRun does the three steps: duplicate, run, adopt).
///
/// Deviations from OpenRocket:
/// - simulate() returns a Result where Java throws: see there.
/// - simulate() refuses inputs that are not finite or that lie outside their ranges before
///   anything runs (validateInputs(), SimulationInputRanges), which OpenRocket does not: there
///   such a value ends in a BugException, or in a run that does not end.
/// - The simulated data is held by std::shared_ptr (Java: a reference), because
///   cloneForUndo() and loadFrom() share it; null while there is none. The simulated conditions
///   and the configuration description are null/nullopt while the simulation has not run.
/// - Java's fields simulationEngineClass, simulationStepperClass, aerodynamicCalculatorClass and
///   massCalculatorClass, which nothing ever changes, are not ported; equals() compared them.
/// - The landing dispersion settings are what a design file states for them, kept as text
///   (LandingDispersionSettings), where Java holds a MonteCarloSettings: they are compared,
///   copied and loaded wherever Java compares, copies and loads its settings, and nothing
///   reads them yet (HOOK(monte-carlo)).
/// - hasErrors(branch) throws BugError without simulated data (Java: NullPointerException).
/// - The plot appearances are kept in a std::map, so getPlotAppearances() is ordered by symbol
///   (Java: a HashMap).
/// - Not copyable and not movable: the simulation conditions of a run and the options' change
///   listener point at it. The copying methods return a std::unique_ptr.
/// - OpenRocket bug 136, fixed: the record of a run keeps a snapshot of the extensions it ran with
///   (getSimulatedExtensions()), and getStatus() finds the data OUTDATED when they differ; an
///   extension changed after the run is announced through notifyExtensionsChanged(). In
///   OpenRocket the status ignores the extensions, and nothing announces their changes: adding,
///   copying, configuring or deleting an extension leaves stale data "Up to date", OK runs
///   nothing, and the document is not modified (the probe of the M7 scouting: ADD, CONFIGURE and
///   DELETE with no event and the status unchanged; a run, then RECONFIGURE and CLEAR, still
///   "Up To Date").
/// - OpenRocket bug 137, fixed: loadFrom() takes clones of the extensions, where Java's takes
///   the very objects of the simulation it loads, an undo state of the document's history, so
///   that configuring an extension after an undo changed that state too (the scouting's
///   UndoProbe: configured to 777 m after an undo, a redo and an undo gave 777 m back instead of
///   the 100 m the state held).
class Simulation
{
    /// The key of the constructor the copying methods call through std::make_unique; only
    /// Simulation can make one.
    struct CloneKey
    {
        explicit CloneKey() = default;
    };

public:
    /// The status of a simulation (Java: Simulation.Status), in Java's order.
    enum class Status
    {
        UPTODATE,       ///< up to date
        LOADED,         ///< loaded from a file, status probably up to date
        OUTDATED,       ///< data outdated
        EXTERNAL,       ///< imported external data
        NOT_SIMULATED,  ///< not yet simulated
        CANT_RUN,       ///< cannot be simulated: no motors, or no valid configuration id
        ABORTED,        ///< aborted when last run
    };

    /// Status.values(), in declaration order.
    static constexpr std::array<Status, 7> kAllStatuses{
        Status::UPTODATE,      Status::LOADED,   Status::OUTDATED, Status::EXTERNAL,
        Status::NOT_SIMULATED, Status::CANT_RUN, Status::ABORTED};

    /// A new simulation of @p rocket with the built-in default options (see the class comment):
    /// not simulated, without a name, for the rocket's selected flight configuration.
    explicit Simulation(Rocket& rocket);

    /// A new simulation of @p rocket with the default options of @p preferences (see the class
    /// comment). @p preferences must outlive the simulation and its copies.
    Simulation(Rocket& rocket, Preferences& preferences);

    /// A new simulation of @p rocket that belongs to @p document (null: none). The document is
    /// only remembered (getDocument()): it starts to listen to changed() when the simulation is
    /// added to it (see the class comment; Java: addChangeListener(document) here).
    Simulation(OpenRocketDocument* document, Rocket& rocket);
    Simulation(OpenRocketDocument* document, Rocket& rocket, Preferences& preferences);

    /// A simulation as a file describes it (Java: the constructor OpenRocket's loader uses, as
    /// does the .ork reader here, SingleSimulationHandler):
    /// with @p status, @p name, @p options (moved in, with their connections; a copy of them
    /// becomes the simulated conditions), @p extensions (the same objects, in order; their
    /// snapshot becomes the simulated extensions), the simulated @p data (null: none) and, of
    /// @p plotAppearances, those that are not empty. The flight configuration is the rocket's
    /// selected one, whose modification id becomes the simulated one. @p preferences as in the
    /// class comment (null: the built-in defaults).
    Simulation(OpenRocketDocument* document, Rocket& rocket, Status status, std::string name,
               SimulationOptions                                 options,
               std::vector<std::shared_ptr<SimulationExtension>> extensions,
               std::shared_ptr<FlightData>                       data,
               const std::map<std::string, PlotAppearance>&      plotAppearances = {},
               Preferences*                                      preferences     = nullptr);

    /// The copy the copying methods start from (cloneForUndo()'s); only Simulation can call it.
    Simulation(CloneKey key, const Simulation& other);

    Simulation(const Simulation&)            = delete;
    Simulation& operator=(const Simulation&) = delete;
    Simulation(Simulation&&)                 = delete;
    Simulation& operator=(Simulation&&)      = delete;
    ~Simulation();

    // ------------------------------------------------------------------- configuration

    /// The flight configuration of this simulation's id in the rocket (the rocket's default
    /// configuration for an id the rocket does not have).
    [[nodiscard]] FlightConfiguration&       getActiveConfiguration();
    [[nodiscard]] const FlightConfiguration& getActiveConfiguration() const;

    /// The rocket of the simulation.
    [[nodiscard]] Rocket&       getRocket() noexcept { return *m_rocket; }
    [[nodiscard]] const Rocket& getRocket() const noexcept { return *m_rocket; }

    /// The document the simulation belongs to, or null.
    [[nodiscard]] OpenRocketDocument* getDocument() const noexcept { return m_document; }

    /// The preferences given to the constructor, or null.
    [[nodiscard]] Preferences* getPreferences() const noexcept { return m_preferences; }

    /// The id of the flight configuration that is simulated (the error id until one is set).
    [[nodiscard]] const FlightConfigurationId& getFlightConfigurationId() const noexcept
    {
        return m_configId;
    }
    /// getFlightConfigurationId().
    [[nodiscard]] const FlightConfigurationId& getId() const noexcept { return m_configId; }

    /// Sets the flight configuration id. A configuration that the rocket does not have yet is
    /// created in it first. Emits changed() when the id changes.
    /// @throws BugError for the error id (Java: IllegalArgumentException)
    void setFlightConfigurationId(const FlightConfigurationId& fcid);

    // ------------------------------------------------------------- options, extensions

    /// Applies the conditions of @p options to this simulation's options
    /// (SimulationOptions::copyConditionsFrom()).
    void copySimulationOptionsFrom(const SimulationOptions& options);

    /// The options of the simulation. They may be changed freely; the status follows (see the
    /// class comment).
    [[nodiscard]] SimulationOptions&       getOptions() noexcept { return m_options; }
    [[nodiscard]] const SimulationOptions& getOptions() const noexcept { return m_options; }

    /// The simulation extensions: the list itself, which the caller changes (Java hands out its
    /// list). simulate() initialises them in the order of the list. A caller that adds, removes
    /// or replaces an extension of the list, or configures one, then calls
    /// notifyExtensionsChanged() (OpenRocket bug 136: Java's callers tell nobody); getStatus()
    /// compares the list with the record of the last run whether or not it was told.
    [[nodiscard]] std::vector<std::shared_ptr<SimulationExtension>>&
    getSimulationExtensions() noexcept
    {
        return m_simulationExtensions;
    }
    [[nodiscard]] const std::vector<std::shared_ptr<SimulationExtension>>& getSimulationExtensions()
        const noexcept
    {
        return m_simulationExtensions;
    }

    /// Replaces the extensions by @p extensions: the same objects, in order (they are then
    /// shared with whoever holds them, as in Java). Given this simulation's own list, the list
    /// ends up empty, as in Java (it is cleared before it is read).
    void copyExtensionsFrom(const std::vector<std::shared_ptr<SimulationExtension>>& extensions);

    /// Tells the simulation's listeners that its extensions changed: an extension was added to
    /// getSimulationExtensions(), copied into it, removed from it or configured. Emits changed()
    /// (always). An addition, the fix of OpenRocket bug 136, where such a change is no change of
    /// the simulation: with the event the document is modified, its undo history takes the
    /// change, and the settings dialog counts it as an edit (its Cancel discards it through the
    /// undo). The status does not need it: getStatus() compares the extensions with the record
    /// of the last run (getSimulatedExtensions()) at every call.
    void notifyExtensionsChanged();

    // ----------------------------------------------------------------- landing dispersion

    /// The landing dispersion settings saved for this simulation, or nullopt when it has none
    /// (Java: getLandingDispersionSettings(), null for none). See LandingDispersionSettings
    /// for what they are until the Monte Carlo analysis exists.
    [[nodiscard]] const std::optional<LandingDispersionSettings>& getLandingDispersionSettings()
        const noexcept
    {
        return m_landingDispersionSettings;
    }

    /// Saves landing dispersion settings for this simulation; nullopt removes them. Emits
    /// changed() when the settings change (LandingDispersionSettings::operator==).
    void setLandingDispersionSettings(std::optional<LandingDispersionSettings> settings);

    // ----------------------------------------------------------------------------- name

    /// The user-defined name of the simulation.
    [[nodiscard]] const std::string& getName() const noexcept { return m_name; }
    /// Sets the name; emits changed() when it changes.
    void setName(std::string_view name);

    // --------------------------------------------------------------------------- status

    /// Works out the status and returns it. In this order:
    /// - a status whose data is up to date (isStatusUpToDate()) becomes OUTDATED when the
    ///   modification id of the simulated flight configuration (a clone of the rocket's
    ///   configuration of getId(), as in Java) is not the simulated one, or the options are
    ///   not equal to the simulated conditions (SimulationOptions::operator==; never equal
    ///   without simulated conditions), or the extensions do not match the simulated extensions
    ///   (SimulationExtensionSnapshot::matches(): the same ids and configurations in the same
    ///   order; never without simulated extensions; OpenRocket bug 136, where Java does not
    ///   compare them);
    /// - with the error id as the configuration id the status becomes CANT_RUN and is
    ///   returned;
    /// - a configuration without motors makes it CANT_RUN;
    /// - simulated data with a SIM_ABORT event (hasErrors()) makes it ABORTED.
    /// The status found is stored: it is the starting point of the next call.
    Status getStatus();

    /// The status as it is stored, without working it out anew (an addition: Java reads the
    /// field).
    [[nodiscard]] Status getStoredStatus() const noexcept { return m_status; }

    /// getDescription(getStatus(), *this): a longer, more user-friendly description of the
    /// status.
    [[nodiscard]] std::string getStatusDescription();

    /// Whether a branch of the simulated data has a SIM_ABORT event; false without data.
    [[nodiscard]] bool hasErrors() const;

    /// Whether branch @p branch of the simulated data has a SIM_ABORT event.
    /// @throws BugError without simulated data, or for a branch the data does not have
    [[nodiscard]] bool hasErrors(std::size_t branch) const;

    /// Whether @p status says that the data of a simulation is up to date: UPTODATE, LOADED or
    /// EXTERNAL.
    [[nodiscard]] static constexpr bool isStatusUpToDate(Status status) noexcept
    {
        return status == Status::UPTODATE || status == Status::LOADED || status == Status::EXTERNAL;
    }

    /// Takes the modification id of the flight configuration as the simulated one, and emits
    /// changed() (Java: syncModID()).
    void syncModId();

    /// Takes the extensions as they are now as the simulated ones (a new snapshot), when the
    /// simulation has a record of a run (simulated conditions); nothing otherwise. Emits nothing.
    /// An addition, with the fix of OpenRocket bug 136, for OpenRocketLoader: it calls it after
    /// every extension's documentLoaded(), which may configure the extension (the scripting
    /// extension disables an untrusted script there), so that a design opens with the statuses
    /// it was saved with, as in OpenRocket, whose status ignores the extensions.
    void syncSimulatedExtensions();

    // ------------------------------------------------------------------------- simulate

    /// Whether every number a run reads is finite and lies in its range. Fails with
    /// ErrorCode::INVALID_ARGUMENT for the first one that does not, with a text that names it:
    /// "Cannot simulate: the launch rod length is not finite (NaN)." for a NaN or an infinity,
    /// and "Cannot simulate: the time step is outside its range, from 0.0001 to 10 s
    /// (1.0E300)." for a number that is finite but outside the range the input has (the range
    /// in words, and the value as Java prints a double). simulate() calls this before anything
    /// runs; a caller may ask beforehand. The validation is QtRocket's own: OpenRocket has
    /// none (see simulate(), "Inputs that are not finite or out of range").
    ///
    /// The ranges are the table SimulationInputRanges::kTable, which says for each input why
    /// its range is what it is: generous physical ranges, about ten times beyond what a real
    /// launch has, or the range OpenRocket itself keeps a value in. A value at a bound is
    /// inside its range.
    ///
    /// Checked, in this order: every number SimulationOptions::toSimulationConditions() reads
    /// from the options (the steppers and the engine get nothing else of them but choices, such
    /// as the stepper method, and the random seed), then the delays of the flight configuration
    /// that is simulated and the altitudes the engine reads from it, and then the numbers the
    /// extensions read:
    /// - the launch rod length and the launch rod angle;
    /// - the launch latitude, longitude and altitude;
    /// - of the wind model in use (SimulationOptions::getWindModelType()): the speed, the
    ///   standard deviation and the direction of the average wind (its turbulence intensity is
    ///   the quotient of the first two), or the altitude, the speed, the direction and the
    ///   standard deviation of every level of the multi-level wind;
    /// - the launch rod direction as the run uses it (SimulationOptions::
    ///   getLaunchRodDirection(): the wind direction when launching into the wind);
    /// - without the ISA atmosphere: the launch temperature, pressure and relative humidity,
    ///   and then the three together with the launch altitude (see "The air at the launch
    ///   site" below);
    /// - with the constant gravity model: the constant gravity;
    /// - of the stability lookup table and of the drag lookup table, when the options have one:
    ///   every Mach number, angle of attack and value of the table, in the table's order
    ///   (SimulationInputRanges::findRefusedLookupNumber(); which rows a flight interpolates in
    ///   is not known beforehand, and a table read from CSV can hold "NaN" or "1e300");
    /// - the time step, the maximum simulation time and the maximum step angle;
    /// - the four recovery speed warning thresholds;
    /// - for every active component, in the order of FlightConfiguration::getActiveComponents()
    ///   (so a recovery device that comes before a motor mount there is named first): when it is
    ///   a motor mount with a motor in the configuration, the ignition delay of the motor and
    ///   its ejection delay, for which Motor::kPluggedDelay (+infinity: a plugged motor, without
    ///   an ejection charge) is a valid value as well; when it is a recovery device, its
    ///   deployment delay and, when it deploys at an altitude (DeployEvent::ALTITUDE), its
    ///   deployment altitude;
    /// - then, for every active stage but stage 0, which has nothing above it to separate from:
    ///   the separation delay and, when the stage separates at an altitude
    ///   (SeparationEvent::ALTITUDE_ASCENDING or ALTITUDE_DESCENDING), the separation altitude;
    /// - then, for every extension in the order of getSimulationExtensions(): the numbers it
    ///   says its part of the run reads, each held to the range the extension gives it, if any
    ///   (SimulationExtension::getInputNumbers(): the six of a RollControl, the two of an
    ///   AirStart; "Cannot simulate: the 'KP' of the simulation extension 'Roll Control' is not
    ///   finite (NaN).").
    /// A delay is checked whatever event it follows, also one that never comes (NEVER). An
    /// altitude is checked only for the events that read it: OpenRocket flies a design whose
    /// parachute opens at the ejection charge with whatever deployment altitude it holds.
    ///
    /// Not checked: what the run does not read (the wind model that is not in use, the launch
    /// temperature, pressure and humidity under the ISA atmosphere, the constant gravity under
    /// the WGS model, the stored rod direction of a launch into the wind, the deployment
    /// altitude of a device that does not deploy at an altitude and the separation altitude of
    /// a stage that does not separate at one, the components of stages that are not active, the
    /// motors and the settings of other flight configurations), the dimensions and masses of
    /// the design and the thrust curves of its motors, the settings of an extension that does
    /// not list them, and whether a value inside its range makes a flight that succeeds. Values
    /// inside their ranges that the atmospheric model refuses together (a launch site above the
    /// 11 km of the model without the ISA atmosphere, a very cold site high up) are
    /// toSimulationConditions()'s error.
    ///
    /// The air at the launch site: a temperature, a pressure and a humidity that each lie in
    /// their range can together be no air at all. OpenRocket's atmospheric conditions take the
    /// pressure of the water vapour from the pressure of the air (AtmosphericConditions::
    /// getGasConstant()), and when the saturation pressure at the temperature, times the
    /// humidity and 1 - AtmosphericConditions::kEpsilon (0.378), is more than the pressure there
    /// is, the density comes out negative (half saturated air of 288.15 K at 300 Pa; air of 400 K
    /// at sea level pressure above about 81 % humidity, where 50 % flies), and the flight ends in
    /// the error of a NaN (a BugError until decision D3, now the ordinary error of
    /// AbstractSimulationStepper::checkNaN()). So, after the three single ranges, the
    /// atmospheric model the run will read (SimulationOptions::getAtmosphericModel()) is asked
    /// for its conditions at the launch altitude, and a density there that is not finite or
    /// not above 0 fails with "Cannot simulate: the launch temperature (288.15 K), the launch
    /// pressure (300.0 Pa) and the launch relative humidity (0.5) give air of no positive
    /// density at the launch altitude (<the density> kg/m^3)." It is the model's own conditions
    /// that are asked, not the three numbers: at a site near the 11 km at which the model takes a
    /// site, the layers it fits can have a temperature of some thousand kelvin at the site
    /// itself, where a humidity of 0.01 is already too much. A model that refuses the launch
    /// conditions is not this check's business: that is toSimulationConditions()'s error, as
    /// before. Only the launch site is asked. Higher up the same model can have a negative
    /// density also over an ordinary humid site (half saturated air of 288.15 K at sea level
    /// has one from about 48.5 km to 55.5 km: the humidity is carried up unchanged, as in
    /// OpenRocket), and a flight that gets there (an air start at 50 km) ends in the error of a
    /// NaN still, ErrorCode::SIMULATION_ABORTED with "Simulation resulted in not-a-number (NaN)
    /// value for params.a, c=(NaN,NaN,NaN)".
    ///
    /// What the ranges keep out, each of which OpenRocket takes:
    /// - a wind of 1e300 m/s, which overflows on the way and ended in a BugError;
    /// - a huge time step, which makes one step very long: the Runge-Kutta steppers never take
    ///   a step shorter than a twentieth of the time step, also past the next event, and
    ///   PinkNoiseWindModel::getWindVelocity() catches up with the time it is asked for one
    ///   sample of 0.05 s at a time, so the first step costs about as many wind samples as the
    ///   time step has seconds, and no listener hook runs inside a step, so a stop that is
    ///   requested (simulate(stop_token)) waits for the step to end. (Measured in a Release
    ///   build: about 4 s for a time step of 1e8 s and 30 s for 1e9 s; above about 1e16 s the
    ///   loop is endless, because the time no longer changes when 0.05 s is added to it.)
    /// - a time step of zero, of less, or of a tiny fraction of a second. The steppers start
    ///   from a step of a millisecond at the least (AbstractSimulationStepper::kMinTimeStep),
    ///   but they may cut a step down to a twentieth of the time step as it is given, and do
    ///   whenever a limit binds, so the rows of a run grow with 1 / time step, and with a time
    ///   step of 0 the step is 0 and the run does not end (see SimulationInputRanges::
    ///   kTimeStep for the measurements). The range ends at 0.1 ms;
    /// - a lookup table with a cell of 1e300, which ended in the BugError of a NaN (since
    ///   decision D3 the NaN would be an ordinary error of the flight, but the range refuses
    ///   the table before anything runs).
    ///
    /// What the ranges do not keep out is a run that is long: a flight that never lands (a
    /// constant gravity of 0) is simulated until the maximum simulation time. The engine ends
    /// such a run when a flight data branch would get more than
    /// SimulationInputRanges::kMaxBranchRows rows (see simulate()).
    [[nodiscard]] Result<void> validateInputs() const;

    /// Simulates the flight (Java: simulate(SimulationListener...)).
    ///
    /// The simulated data is dropped first. Then, in Java's order: a simulation whose status is
    /// EXTERNAL cannot be simulated; the inputs are validated (validateInputs(), a step
    /// OpenRocket does not have); the options are turned into simulation conditions
    /// (SimulationOptions::toSimulationConditions()) that belong to this simulation; every
    /// extension is initialised with them (SimulationExtension::initialize()), in order;
    /// @p additionalListeners are appended to the conditions' listener list, in order (the very
    /// objects: see SimulationListener, "Clones", for what they see of the run); and the engine
    /// runs.
    ///
    /// Whatever happens after the data was dropped, also on a failure (Java: the finally block):
    /// the simulated conditions become a copy of the options, the simulated extensions a
    /// snapshot of the extensions (not in Java: OpenRocket bug 136), the configuration
    /// description the name of the flight configuration, the simulated modification id that of
    /// the flight configuration, the simulated data what the engine produced (null when it did
    /// not get to run), the status UPTODATE, and changed() is emitted. So a failed run leaves the
    /// simulation UPTODATE with the data it got to, as in Java; getStatus() makes that ABORTED
    /// when the data holds a SIM_ABORT event.
    ///
    /// Deviation from OpenRocket: Java throws; here simulate() is the boundary at which the
    /// SimulationException family is caught, and the failure is the Error of the Result:
    /// - ErrorCode::CANCELLED for a SimulationCancelledException (an InterruptListener whose
    ///   stop was requested), with the exception's message;
    /// - ErrorCode::SIMULATION_ABORTED for any other SimulationException (an imported
    ///   simulation, an extension that cannot run, a listener's exception, a calculation that
    ///   went wrong, and, which is not OpenRocket's, a flight data branch that would get more
    ///   than SimulationInputRanges::kMaxBranchRows rows:
    ///   BasicEventSimulationEngine::tooManyRows(), and a flight whose numbers became NaN or
    ///   whose position became a NaN location: AbstractSimulationStepper::checkNaN() and
    ///   addRocketPosition(), where Java throws a BugException, and checkFinite() of the
    ///   nozzle exit areas, where Java throws an IllegalArgumentException, decision D3), with
    ///   the exception's message;
    /// - toSimulationConditions()'s Error when the atmospheric model refuses the launch
    ///   conditions (Java: an IllegalArgumentException that leaves simulate());
    /// - ErrorCode::INVALID_ARGUMENT when an input is not finite or outside its range, with
    ///   validateInputs()'s text, which names the value. Nothing has run then: neither an
    ///   extension nor the engine was asked, and the bookkeeping above is that of an imported
    ///   simulation (no simulated data, the status UPTODATE, changed() emitted).
    /// A simulation that aborts (a SIM_ABORT event) is not a failure: simulate() succeeds and
    /// getStatus() is ABORTED. A BugError passes through, after the bookkeeping above.
    ///
    /// Inputs that are not finite or out of range: OpenRocket's simulate() does not validate
    /// the options or the design, and a NaN, an infinity or an absurd number among them surfaces
    /// where the computation first meets it, mostly as a BugException, some of them in the
    /// middle of the flight, or as a run that does not end. A BugError means a defect of the
    /// program, and these values come from outside it, so simulate() refuses them before
    /// anything runs (see validateInputs() for the list and SimulationInputRanges for the
    /// ranges). What the ranges do not cover, the dimensions of a design (no setter has a
    /// range) and the air the atmospheric model gives aloft, can still make the numbers of a
    /// flight NaN; that ends the flight with the ordinary error ErrorCode::SIMULATION_ABORTED
    /// "Simulation resulted in not-a-number (NaN) value for <what>..." (decision D3; a nose cone
    /// of 1e150 m, a parachute of 1e300 m, a mass at a radial position of 1e200 m, an air start
    /// at 50 km over humid air). The .ork reader does its part earlier: it does not apply a NaN,
    /// an infinity or a number outside its range that a file holds for a simulation option or
    /// for a delay or altitude of the design (it adds a warning, and the value stays what it
    /// was), so that a loaded simulation passes the validation unless the preference store its
    /// options start from holds such a value; the plugged ejection delay ("none" in a file) is a
    /// value like any other there. A number of an extension's configuration is taken as the
    /// file has it, and the validation refuses it when it is outside the range the extension
    /// gives it; it cannot be a NaN in a file read as OpenRocket reads it (the grammar of a
    /// "number" entry is BigDecimal's), and can be an infinity only as an integer too large for
    /// a double.
    [[nodiscard]] Result<void> simulate(
        std::span<const std::shared_ptr<SimulationListener>> additionalListeners = {});

    /// The same with the listeners written in place: simulate({listener}).
    [[nodiscard]] Result<void> simulate(
        std::initializer_list<std::shared_ptr<SimulationListener>> additionalListeners);

    /// simulate() with an InterruptListener for @p stopToken after @p additionalListeners (an
    /// addition: Java's callers add InterruptListener.INSTANCE themselves, which watches the
    /// thread's interrupt flag): a stop requested through the token's source ends the run with
    /// ErrorCode::CANCELLED after the step that is being taken.
    [[nodiscard]] Result<void> simulate(
        const std::stop_token&                               stopToken,
        std::span<const std::shared_ptr<SimulationListener>> additionalListeners = {});

    /// Takes over the record of a run that @p run, a duplicateForIndependentSimulation() of this
    /// simulation, has made (an addition, for SimulationRun::adoptInto(), which calls it): on the
    /// thread that owns this simulation, after the run has ended. Java has no such step: its
    /// run dialog and its background estimate run the document's own simulation on a worker
    /// thread, whose simulate() records the run there.
    ///
    /// What is recorded is what simulate() records (Java's finally block, Simulation.java:
    /// 557-570), in its order:
    /// - the simulated conditions become a copy of @p run's (the options the duplicate ran
    ///   with, Java's options.clone() at the end of the run), and the simulated extensions
    ///   @p run's (the snapshot of the clones of this simulation's extensions the duplicate ran
    ///   with; not in Java, OpenRocket bug 136);
    /// - the configuration description becomes @p run's (the name of the flight configuration
    ///   as the duplicate's copy of the rocket had it);
    /// - the simulated modification id becomes @p modIdAtDuplication: the modification id that
    ///   this simulation's flight configuration had when @p run was made from it
    ///   (SimulationRun::getModIdAtDuplication()). Java reads the id from the live
    ///   configuration at the end of the run. When @p run simulated another flight configuration
    ///   than this simulation's (setFlightConfigurationId() was called since), it becomes
    ///   ModId::invalid() instead, whatever @p modIdAtDuplication is: two configurations that
    ///   nothing has changed both have the id ModId::zero(), so their ids do not tell them apart;
    /// - the simulated data become @p run's (shared, not copied: the duplicate is done with
    ///   them; null when its run got no data);
    /// - the status becomes UPTODATE, and changed() is emitted.
    /// So a change of the design, of the options or of the extensions made while the duplicate
    /// ran leaves this simulation OUTDATED (getStatus()): the record is that of the design, the
    /// options and the extensions as they were when the run started, and getStatus() compares
    /// them with the current ones.
    /// Java, which reads the modification id when its run ends, calls the data of such a run up
    /// to date. Nothing else changes: the name, the configuration id, the options, the
    /// extensions and the plot appearances stay this simulation's.
    /// @throws BugError when @p run is this simulation, or has not recorded a run (it has no
    ///         simulated conditions: it was never simulated)
    void adoptRun(const Simulation& run, ModId modIdAtDuplication);

    // ------------------------------------------------------------ what was simulated

    /// The conditions used in the previous simulation, or null if the simulation has not been
    /// run.
    [[nodiscard]] SimulationOptions* getSimulatedConditions() noexcept
    {
        return m_simulatedConditions.has_value() ? &*m_simulatedConditions : nullptr;
    }
    [[nodiscard]] const SimulationOptions* getSimulatedConditions() const noexcept
    {
        return m_simulatedConditions.has_value() ? &*m_simulatedConditions : nullptr;
    }

    /// The snapshot of the extensions used in the previous simulation, or null if the
    /// simulation has not been run: there is one exactly when there are simulated conditions.
    /// An addition, the fix of OpenRocket bug 136 (see getStatus()).
    [[nodiscard]] const SimulationExtensionSnapshot* getSimulatedExtensions() const noexcept
    {
        return m_simulatedExtensions.has_value() ? &*m_simulatedExtensions : nullptr;
    }

    /// The warnings of the previous simulation: the warning set of the simulated data; null
    /// without data.
    [[nodiscard]] WarningSet*       getSimulatedWarnings() noexcept;
    [[nodiscard]] const WarningSet* getSimulatedWarnings() const noexcept;

    /// The description of the flight configuration of the previous simulation (its name, with
    /// the motors substituted); nullopt if the simulation has not been run.
    [[nodiscard]] const std::optional<std::string>& getSimulatedConfigurationDescription()
        const noexcept
    {
        return m_simulatedConfigurationDescription;
    }

    /// The flight data of the previous simulation, or null.
    [[nodiscard]] const std::shared_ptr<FlightData>& getSimulatedData() const noexcept
    {
        return m_simulatedData;
    }

    /// The modification id of the flight configuration when it was simulated; ModId::invalid()
    /// when it was not (an addition: Java reads the field).
    [[nodiscard]] ModId getSimulatedConfigurationModId() const noexcept
    {
        return m_simulatedConfigurationModId;
    }

    /// Whether the simulation has plottable flight data: data with at least one branch.
    [[nodiscard]] bool hasSimulationData() const noexcept;

    /// Whether the simulation has summary flight data: any data.
    [[nodiscard]] bool hasSummaryData() const noexcept { return m_simulatedData != nullptr; }

    // -------------------------------------------------------------------------- copying

    /// A copy for cut, copy and paste: the same rocket, document, name, configuration id and
    /// plot appearances (shared, see the class comment), copies of the options and of the
    /// landing dispersion settings and clones of the extensions, and nothing simulated: the
    /// status NOT_SIMULATED, no simulated conditions, extensions, description or data. As in
    /// Java, a change of the copy's options does not emit the copy's changed(). The application's
    /// clipboard keeps a document/SimulationCopy instead, which refers to neither the rocket nor
    /// the document.
    [[nodiscard]] std::unique_ptr<Simulation> copy() const;

    /// clone(true).
    [[nodiscard]] std::unique_ptr<Simulation> clone() const;

    /// A copy with everything: as copy(), plus the status, the simulated conditions (a copy),
    /// the simulated extensions (a copy of the snapshot, which the clones of the extensions
    /// match), the description, the simulated modification id and, with
    /// @p includeSimulatedData, a clone of the simulated data (FlightData::clone(); null
    /// otherwise). A change of the clone's options emits the clone's changed().
    [[nodiscard]] std::unique_ptr<Simulation> clone(bool includeSimulatedData) const;

    /// A copy for the undo history of a document: as clone(), but the simulated data is shared
    /// with this simulation, not cloned, and, as in Java, a change of the copy's options does
    /// not emit the copy's changed(). (Package-private in Java, for OpenRocketDocument.)
    [[nodiscard]] std::unique_ptr<Simulation> cloneForUndo() const;

    /// Loads @p simulation into this simulation: its name, configuration id, description and
    /// simulated modification id; the conditions of its options (copyConditionsFrom(), which
    /// emits changed() when they differ); its landing dispersion settings (without an event,
    /// as in Java); its simulated conditions (none, a copy, or their
    /// conditions when this simulation has some already) and its simulated extensions (a copy of
    /// the snapshot, or none); clones of its extensions (OpenRocket bug 137: Java takes the very
    /// objects, which the document's undo history then shares with the live simulation);
    /// its status and its simulated data (shared). When the loaded status says that the data
    /// is up to date and the configuration id is valid, the simulated modification id becomes
    /// that of this simulation's flight configuration. The plot appearances stay, as in Java.
    /// Loaded from itself, the simulation ends up without extensions, as in Java (whose
    /// copyExtensionsFrom() clears the list it then reads; kept, as nothing loads a simulation
    /// from itself).
    /// @throws BugError when @p simulation holds a null extension (it cannot be cloned)
    void loadFrom(const Simulation& simulation);

    /// A new simulation of @p newRocket in non-simulated state with this simulation's document,
    /// preferences, name, configuration id (as it is: the configuration is not created in
    /// @p newRocket), conditions (copyConditionsFrom() onto the new simulation's default
    /// options), landing dispersion settings, configuration description, clones of the
    /// extensions and copies of the plot appearances. @p newRocket must outlive the duplicate.
    /// The document stays this simulation's, as in Java, where it is the duplicate's change
    /// listener (OpenRocket bug 22 for a paste into another document); a paste goes through
    /// document/SimulationCopy, whose simulations belong to the document they are pasted into.
    [[nodiscard]] std::unique_ptr<Simulation> duplicateSimulation(Rocket& newRocket) const;

    /// A deep copy of this simulation for a run of its own: a not yet simulated simulation of a
    /// copy of the rocket (Rocket::copyRocketWithOriginalId()), which the duplicate owns,
    /// without a document, with the name, the configuration id, a full copy of the options, the
    /// landing dispersion settings and clones of the extensions. It may run on another thread
    /// without touching this simulation
    /// or its rocket; making it reads this simulation and its rocket, so it belongs to their
    /// thread. The one thing the duplicate shares with this simulation is the preference store
    /// (Java: the application preferences): simulate() reads the naming of the flight
    /// configuration from it on the thread it runs on, and a stepper method set in the
    /// duplicate's options is written to it. The store is thread-safe (see Preferences,
    /// "Threads"), so it may be written while duplicates run. The plot appearances are not
    /// copied, as in Java.
    [[nodiscard]] std::unique_ptr<Simulation> duplicateForIndependentSimulation() const;

    // ---------------------------------------------------------------------- change events

    /// Emitted when the simulation changes (ChangeSource; see the class comment).
    [[nodiscard]] Signal<>& changed() noexcept { return m_changed; }

    // ------------------------------------------------------------------------- equality

    /// Java's equals(): the same simulation, or the same name, the same configuration id, equal
    /// options (SimulationOptions::operator==, so never for two independently made simulations,
    /// whose wind models differ in their seeds), equal landing dispersion settings (both none,
    /// or LandingDispersionSettings::operator==), equal plot appearances, and extension lists of
    /// the same length whose extensions are pairwise the same object or have the same id and the
    /// same configuration entries (Config::sameEntries()). The status and everything simulated
    /// do not count.
    [[nodiscard]] bool operator==(const Simulation& other) const;

    /// Java's hashCode(): always 0.
    // NOLINTNEXTLINE(readability-convert-member-functions-to-static): Java's instance method
    [[nodiscard]] int hashCode() const noexcept { return 0; }

    // ----------------------------------------------------------------- plot appearances

    /// The plot appearance stored for @p type (a copy), or nullopt: also for a type whose
    /// symbol is empty or blank.
    [[nodiscard]] std::optional<PlotAppearance> getPlotAppearance(const FlightDataType& type) const;

    /// Stores @p appearance for @p type, by the type's symbol; nullopt or an empty appearance
    /// removes the stored one. Emits changed() (always), unless the type's symbol is empty or
    /// blank: nothing happens then.
    void setPlotAppearance(const FlightDataType&                type,
                           const std::optional<PlotAppearance>& appearance);

    /// A copy of the plot appearances, by symbol.
    [[nodiscard]] std::map<std::string, PlotAppearance> getPlotAppearances() const;

    /// Replaces the plot appearances by those of @p appearances that are not empty, by symbol,
    /// and emits changed() (an addition: Java's private setPlotAppearancesInternal(), which only
    /// its constructor calls). For document/SimulationCopy, whose pasted simulations take the
    /// appearances of the copy.
    void setPlotAppearances(const std::map<std::string, PlotAppearance>& appearances);

protected:
    /// Emits changed().
    void fireChangeEvent() const { m_changed.emit(); }

private:
    /// SimulationRun runs its duplicate through simulateForRun().
    friend class SimulationRun;

    /// What the constructors of a new simulation share: the flight configuration id of the
    /// rocket's selected configuration, and the options' change listener.
    void initialize();

    /// Makes a change of the options emit changed() (Java: the ConditionListener).
    void connectConditionListener();

    /// simulate(@p stopToken, @p additionalListeners), which also tells the name of the flight
    /// data branch of a SimulationCalculationException that ended the run: @p calculationBranch
    /// becomes that name when the exception names a branch, else nullopt. Java's run dialog
    /// names the branch in its message (SimulationRunDialog.java:455-466: "An error occurred
    /// during simulation branch \"<name>\""); here simulate() turns the exception into an
    /// Error, which has no room for it.
    [[nodiscard]] Result<void> simulateForRun(
        const std::stop_token&                               stopToken,
        std::span<const std::shared_ptr<SimulationListener>> additionalListeners,
        std::optional<std::string>&                          calculationBranch);

    /// simulate(@p additionalListeners), with simulateForRun()'s @p calculationBranch when it
    /// is not null.
    [[nodiscard]] Result<void> simulateNamingBranch(
        std::span<const std::shared_ptr<SimulationListener>> additionalListeners,
        std::optional<std::string>*                          calculationBranch);

    /// The part of simulate() that Java's try block holds: everything up to and including the
    /// engine's run. @p flightData receives what the engine produced; @p calculationBranch, when
    /// it is not null, the name of the branch of a SimulationCalculationException (see
    /// simulateForRun()).
    [[nodiscard]] Result<void> runSimulation(
        std::span<const std::shared_ptr<SimulationListener>> additionalListeners,
        std::shared_ptr<FlightData>& flightData, std::optional<std::string>* calculationBranch);

    /// Java's finally block of simulate(): records what was simulated (see simulate()).
    void recordSimulation(std::shared_ptr<FlightData> flightData);

    /// The preferences the configuration description is made with: those given to the
    /// constructor, or built-in defaults.
    [[nodiscard]] std::string describeConfiguration() const;

    /// Java's simulationExtensionsEqual().
    [[nodiscard]] static bool simulationExtensionsEqual(
        const std::vector<std::shared_ptr<SimulationExtension>>& a,
        const std::vector<std::shared_ptr<SimulationExtension>>& b);

    /// Java's setPlotAppearancesInternal(): replaces the plot appearances by the ones of
    /// @p appearances that are not empty.
    void setPlotAppearancesInternal(const std::map<std::string, PlotAppearance>& appearances,
                                    bool                                         notify);

    OpenRocketDocument* m_document{nullptr};
    Rocket*             m_rocket;
    /// The rocket when this simulation owns it (duplicateForIndependentSimulation()), else
    /// null.
    std::shared_ptr<Rocket> m_ownedRocket;
    Preferences*            m_preferences{nullptr};
    FlightConfigurationId   m_configId{FlightConfigurationId::errorId()};

    std::string m_name;

    Status m_status;

    /// The change signal; declared before the options, whose slot emits it.
    Signal<> m_changed;

    /** The conditions to use */
    SimulationOptions m_options;

    /// Optional user configuration for a landing-dispersion analysis, as a file states it.
    // HOOK(monte-carlo): Java's MonteCarloSettings, which the analysis reads, takes this place.
    std::optional<LandingDispersionSettings> m_landingDispersionSettings;

    std::vector<std::shared_ptr<SimulationExtension>> m_simulationExtensions;

    /** The conditions actually used in the previous simulation, or nullopt */
    std::optional<SimulationOptions> m_simulatedConditions;
    /// The extensions used in the previous simulation (OpenRocket bug 136), or nullopt: set and
    /// reset wherever m_simulatedConditions is.
    std::optional<SimulationExtensionSnapshot> m_simulatedExtensions;
    std::optional<std::string>                 m_simulatedConfigurationDescription;
    std::shared_ptr<FlightData>                m_simulatedData;
    ModId                                      m_simulatedConfigurationModId{ModId::invalid()};
    /// Optional per-series plot overrides, stored by FlightDataType symbol for stable
    /// persistence. Shared with the copies Java makes with Object.clone() (see the class
    /// comment).
    std::shared_ptr<std::map<std::string, PlotAppearance>> m_plotAppearances{
        std::make_shared<std::map<std::string, PlotAppearance>>()};
};

/// The constant's name, e.g. "NOT_SIMULATED" (Java: Status.name()).
[[nodiscard]] std::string_view name(Simulation::Status status) noexcept;

/// The key of the status's name in OpenRocket's messages.properties,
/// "Simulation.Status.<name>", e.g. "Simulation.Status.NOT_SIMULATED" (Java translates it in
/// the constant's constructor). With displayName() the GUI shows the status by its translated
/// text (EnumText).
[[nodiscard]] std::string_view displayKey(Simulation::Status status) noexcept;

/// The English name of the status (Java: Status.toString(), the text of
/// Simulation.Status.<name>), e.g. "Not Simulated Yet". ABORTED keeps OpenRocket's markup,
/// "<i><b>ABORTED</b></i>".
[[nodiscard]] std::string_view displayName(Simulation::Status status) noexcept;

/// The key of the status's description in OpenRocket's messages.properties,
/// "Simulation.Status.Description.<name>", e.g. "Simulation.Status.Description.UPTODATE": the
/// key of description(), whose text is its English one.
[[nodiscard]] std::string_view descriptionKey(Simulation::Status status) noexcept;

/// The English description of the status (the text of Simulation.Status.Description.<name>),
/// with OpenRocket's markup, e.g. "<i>Up to date</i>".
[[nodiscard]] std::string_view description(Simulation::Status status) noexcept;

/// Java's Status.getDescription(sim): a longer, more user-friendly description. It is
/// description(@p status), unless @p simulation's status (getStatus(), which is worked out
/// here) is ABORTED and its data has SIM_ABORT events: then, for every branch that has one,
/// description(@p status) followed by "<i>: ", the text of the first abort of the branch and
/// "</i><br>" (more than one branch can abort).
[[nodiscard]] std::string getDescription(Simulation::Status status, Simulation& simulation);

}  // namespace QtRocket
