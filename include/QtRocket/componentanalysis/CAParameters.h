#pragma once

#include <source_location>

#include "QtRocket/util/Mutable.h"
#include "QtRocket/util/Signal.h"

namespace QtRocket
{

class FlightConfiguration;
class Preferences;
class Rocket;
class Unit;

/// The flight conditions the component analysis computes at (OpenRocket's
/// componentanalysis/CAParameters): the wind direction theta, the angle of attack, the Mach number
/// and the roll rate, in SI units (rad, rad, -, rad/s), with the unit each is shown in, over the
/// selected configuration of a rocket. The General tab's spinners and sliders edit them, the
/// design view shows them (its CP conditions, DesignPhysics::setCP*), and a parameter sweep
/// (CAParameterSweep) runs over a copy of them.
///
/// Listeners (Java: CAParametersListener, one method per parameter): every setter emits the
/// parameter's signal (thetaChanged(), aoaChanged(), machChanged(), rollRateChanged()) with the
/// new value, then changed(). Java's setters fire on every call, whether the value changed or not,
/// and so do these. changed() is QtRocket's: the GUI's bindings follow an object through one
/// Signal<> (ObjectSelection::make<CAParameters>()). The unit setters emit nothing, as in Java.
///
/// Copies (Java: clone()): a copy has the values, the units, the rocket and the mutability of the
/// original at the time of the copy, but no connections. OpenRocket bug 128: Java's clone() is
/// shallow and shares the listener list (CAParameters.java:144-150), so the sweep's clone, made
/// when the dialog opens, drives the design view at every point of every sweep
/// (CAParameterSweep.java:28); and as it is made when the dialog opens, the sweeps run at the
/// General tab's conditions of that moment, except that each sweep leaves its swept parameter at
/// the General tab's value of its end, which the later sweeps of the other parameters use (fixed in
/// CAParameterSweep, which copies the live parameters at every sweep). Java's clone also shares the
/// Mutable, so immute() of a clone made the original immutable too; a copy here has its own
/// (nothing in OpenRocket immutes these). A CAParameters is copied, never assigned or moved, so
/// that no connection changes its object.
///
/// Immutability (Java: Mutable): after immute() every setter of a value throws BugError (Java:
/// IllegalStateException), raised at its caller; the unit setters are no changes, as in Java.
///
/// The rocket must outlive the parameters and their copies; the selected configuration is read
/// from it at every call, so it follows the rocket's selection (and an undo, which keeps the
/// Rocket object). Not thread-safe: the GUI thread's, like the rocket.
class CAParameters
{
public:
    /// Parameters over @p rocket: theta @p initialTheta (Java: the 2D figure's rotation when the
    /// dialog opens), an angle of attack of 0, the default Mach number of @p preferences
    /// (Preferences::getDefaultMach(); Java reads the application's preferences) and a roll rate
    /// of 0, no units.
    CAParameters(const Rocket& rocket, double initialTheta, const Preferences& preferences);

    ~CAParameters() = default;

    /// A copy without connections (see the class comment).
    CAParameters(const CAParameters& other);
    CAParameters& operator=(const CAParameters&) = delete;
    CAParameters(CAParameters&&)                 = delete;
    CAParameters& operator=(CAParameters&&)      = delete;

    /// The lateral wind direction theta in rad.
    [[nodiscard]] double getTheta() const noexcept { return m_theta; }
    /// @throws BugError when the parameters are immutable
    void setTheta(double theta, std::source_location where = std::source_location::current());
    [[nodiscard]] const Unit* getThetaUnit() const noexcept { return m_thetaUnit; }
    void setThetaUnit(const Unit* thetaUnit) noexcept { m_thetaUnit = thetaUnit; }
    /// Theta as the constructor set it.
    [[nodiscard]] double getInitialTheta() const noexcept { return m_initialTheta; }

    /// The angle of attack in rad.
    [[nodiscard]] double getAOA() const noexcept { return m_aoa; }
    /// @throws BugError when the parameters are immutable
    void setAOA(double aoa, std::source_location where = std::source_location::current());
    [[nodiscard]] const Unit* getAOAUnit() const noexcept { return m_aoaUnit; }
    void                      setAOAUnit(const Unit* aoaUnit) noexcept { m_aoaUnit = aoaUnit; }

    /// The Mach number.
    [[nodiscard]] double getMach() const noexcept { return m_mach; }
    /// @throws BugError when the parameters are immutable
    void setMach(double mach, std::source_location where = std::source_location::current());
    [[nodiscard]] const Unit* getMachUnit() const noexcept { return m_machUnit; }
    void                      setMachUnit(const Unit* machUnit) noexcept { m_machUnit = machUnit; }

    /// The roll rate in rad/s.
    [[nodiscard]] double getRollRate() const noexcept { return m_rollRate; }
    /// @throws BugError when the parameters are immutable
    void setRollRate(double rollRate, std::source_location where = std::source_location::current());
    [[nodiscard]] const Unit* getRollRateUnit() const noexcept { return m_rollRateUnit; }
    void setRollRateUnit(const Unit* rollRateUnit) noexcept { m_rollRateUnit = rollRateUnit; }

    /// The rocket's selected configuration.
    [[nodiscard]] const FlightConfiguration& getSelectedConfiguration() const;

    /// Makes the parameters immutable for good; @p where, the call site by default, is what a
    /// refused change reports.
    void immute(std::source_location where = std::source_location::current()) noexcept
    {
        m_mutable.immute(where);
    }
    [[nodiscard]] bool isMutable() const noexcept { return m_mutable.isMutable(); }

    /// Emitted by setTheta() with the new theta (Java: onThetaChanged()).
    [[nodiscard]] Signal<double>& thetaChanged() noexcept { return m_thetaChanged; }
    /// Emitted by setAOA() with the new angle of attack (Java: onAOAChanged()).
    [[nodiscard]] Signal<double>& aoaChanged() noexcept { return m_aoaChanged; }
    /// Emitted by setMach() with the new Mach number (Java: onMachChanged()).
    [[nodiscard]] Signal<double>& machChanged() noexcept { return m_machChanged; }
    /// Emitted by setRollRate() with the new roll rate (Java: onRollRateChanged()).
    [[nodiscard]] Signal<double>& rollRateChanged() noexcept { return m_rollRateChanged; }
    /// Emitted after every value setter, after the parameter's own signal.
    [[nodiscard]] Signal<>& changed() noexcept { return m_changed; }

private:
    /// Emits @p parameterChanged with @p value, then changed().
    void announce(const Signal<double>& parameterChanged, double value) const;

    Mutable       m_mutable;
    const Rocket* m_rocket;

    double m_theta{0.0};
    double m_initialTheta{0.0};
    double m_aoa{0.0};
    double m_mach{0.0};
    double m_rollRate{0.0};

    const Unit* m_thetaUnit{nullptr};
    const Unit* m_aoaUnit{nullptr};
    const Unit* m_machUnit{nullptr};
    const Unit* m_rollRateUnit{nullptr};

    Signal<double> m_thetaChanged;
    Signal<double> m_aoaChanged;
    Signal<double> m_machChanged;
    Signal<double> m_rollRateChanged;
    Signal<>       m_changed;
};

}  // namespace QtRocket
