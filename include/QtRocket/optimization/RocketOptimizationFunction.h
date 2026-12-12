#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <stop_token>
#include <vector>

#include "QtRocket/optimization/OptimizationFunction.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

class OptimizableParameter;
class OptimizationGoal;
class RocketOptimizationListener;
class Simulation;
class SimulationBasedParameter;
class SimulationListener;
class SimulationModifier;
class SimulationRun;

/// The function a rocket optimization minimizes (OpenRocket's
/// optimization/rocketoptimization/RocketOptimizationFunction): at a point of the unit cube, each
/// coordinate one modifier's scaled value, the goal's value of the parameter of a copy of the base
/// simulation that the modifiers have modified. Its dimension is the number of modifiers.
///
/// An evaluation, in Java's order:
/// 1. a new copy of the base simulation and its rocket (newSimulationInstance():
///    Simulation::duplicateForIndependentSimulation(), Java's
///    duplicateSimulation(rocket.copyWithOriginalID()));
/// 2. each modifier modifies the copy with its coordinate, in order;
/// 3. the domain's distance of the copy (SimulationDomain): outside the domain (a positive
///    distance, or NaN), the value is (distance + 1) * kOutsideDomainScale (1e200), or
///    Double.MAX_VALUE for a NaN distance, and the parameter is not computed;
/// 4. inside, the parameter's value of the copy (a flight for a SimulationBasedParameter) and the
///    goal's value to minimize of it; Double.MAX_VALUE when that is NaN;
/// 5. the listeners hear of the evaluation (FunctionEvaluationData: the point, each modifier's
///    getCurrentSIValue() of the copy in its group's default unit, the domain's reference, the
///    parameter's value in its group's default unit or none outside the domain, and the value);
///    the modifiers' values are read only when there is a listener, the parameter's unit group in
///    every evaluation inside the domain.
/// An Error of a modifier (a component not in the rocket) or of the parameter (a failed flight:
/// SimulationBasedParameter) ends the evaluation with it, and no listener hears of it (Java's
/// OptimizationException); a cancelled flight gives an Error with ErrorCode::CANCELLED (Java's
/// InterruptedException), which a driver treats as a stop.
///
/// The steps are split so that a driver can fly on an executor (run 3's OptimizationWorker):
/// prepare() makes the copy, modifies it, checks the domain and computes a parameter that needs
/// no flight (the stability) at once; finish() gives the value of a prepared point, from the
/// flight of a SimulationRun of PreparedPoint::simulation() when it needed one (needsFlight(): a
/// SimulationBasedParameter inside the domain; the run made on the thread that owns the prepared
/// point, run with fresh flightListeners() on any thread, and given to finish() back on the owning
/// thread). evaluate() does both on the calling thread, flying with its stop token, for the core's
/// tests and goldens (SynchronousOptimizationDriver) and for the stability goals.
///
/// The base simulation: the function never modifies it, it reads it at every prepare(), so it must
/// not change during an optimization and must outlive the function. OpenRocket bug 163: Java's
/// dialog evaluates copies of the very simulation that it writes each step's point into on the
/// event thread while its worker thread copies it, so a later evaluation can start from a drifted
/// base; the GUI's driver (run 3) fixes it by giving this function a frozen base, a
/// duplicateForIndependentSimulation() made when the optimization starts, and writes the steps
/// into the dialog's own working copy. The evaluation copies have no document (Java's copies tell
/// the user's document of every change from the worker thread, OpenRocket bug 162).
///
/// Threads: prepare(), finish() and evaluate() run on the thread that owns the base simulation;
/// only the flight of a prepared point runs elsewhere, as a SimulationRun (CLAUDE.md, Threads).
/// The parameter, the goal, the domain and the modifiers are read, never changed (the modifiers'
/// ranges must not change during an optimization: OpenRocket's dialog disables their table while
/// it runs).
///
/// Deviations from OpenRocket: the split into prepare() and finish(); Java's
/// IllegalArgumentException (no modifier, a point of another dimension) is a BugError; the
/// listeners are observers held by reference (removeRocketOptimizationListener() before they
/// go); Java's package-private newSimulationInstance() is protected (a test overrides it).
class RocketOptimizationFunction : public OptimizationFunction
{
public:
    /// The scale of the value of a point outside the domain (Java: OUTSIDE_DOMAIN_SCALE).
    static constexpr double kOutsideDomainScale = 1.0e200;

    /// What prepare() made of a point: the modified copy of the base simulation, the domain's
    /// distance and, for a parameter that needs no flight inside the domain, its value. Movable,
    /// not copyable; it owns the copy (and the copy its rocket).
    class PreparedPoint
    {
    public:
        PreparedPoint(const PreparedPoint&)            = delete;
        PreparedPoint& operator=(const PreparedPoint&) = delete;
        PreparedPoint(PreparedPoint&&) noexcept;
        PreparedPoint& operator=(PreparedPoint&&) noexcept;
        ~PreparedPoint();

        /// The point.
        [[nodiscard]] const OptimizationPoint& point() const noexcept { return m_point; }

        /// The copy of the base simulation that the modifiers modified: what a flight flies
        /// (SimulationRun(simulation())).
        [[nodiscard]] Simulation&       simulation() noexcept { return *m_simulation; }
        [[nodiscard]] const Simulation& simulation() const noexcept { return *m_simulation; }

        /// The domain's distance and reference of the copy.
        [[nodiscard]] const SimulationDomain::Distance& domainDistance() const noexcept
        {
            return m_domainDistance;
        }

        /// Whether the copy is in the domain (a distance neither positive nor NaN).
        [[nodiscard]] bool isInDomain() const noexcept;

        /// Whether the value needs a flight first: the copy is in the domain and the parameter is
        /// a SimulationBasedParameter.
        [[nodiscard]] bool needsFlight() const noexcept { return m_needsFlight; }

        /// The parameter's value, computed by prepare() for a parameter that needs no flight
        /// inside the domain; none otherwise.
        [[nodiscard]] const std::optional<double>& parameterValue() const noexcept
        {
            return m_parameterValue;
        }

    private:
        friend class RocketOptimizationFunction;

        PreparedPoint(OptimizationPoint point, std::unique_ptr<Simulation> simulation,
                      SimulationDomain::Distance domainDistance);

        OptimizationPoint           m_point;
        std::unique_ptr<Simulation> m_simulation;
        SimulationDomain::Distance  m_domainDistance;
        bool                        m_needsFlight{false};
        std::optional<double>       m_parameterValue;
    };

    /// The function that optimizes @p parameter towards @p goal within @p domain by modifying
    /// copies of @p baseSimulation with @p modifiers (in order: coordinate i is modifier i's
    /// scaled value). @p baseSimulation must outlive the function and stay unchanged while it is
    /// used (see the class comment).
    /// @throws BugError when there is no modifier (Java: IllegalArgumentException "No
    ///         SimulationModifiers specified"), or the parameter, the goal, the domain or a
    ///         modifier is null
    RocketOptimizationFunction(const Simulation&                           baseSimulation,
                               std::shared_ptr<const OptimizableParameter> parameter,
                               std::shared_ptr<const OptimizationGoal>     goal,
                               std::shared_ptr<const SimulationDomain>     domain,
                               std::vector<std::shared_ptr<const SimulationModifier>> modifiers);

    RocketOptimizationFunction(const RocketOptimizationFunction&)            = delete;
    RocketOptimizationFunction(RocketOptimizationFunction&&)                 = delete;
    RocketOptimizationFunction& operator=(const RocketOptimizationFunction&) = delete;
    RocketOptimizationFunction& operator=(RocketOptimizationFunction&&)      = delete;
    ~RocketOptimizationFunction() override;

    /// The value at @p point (see the class comment): prepare(), then finish(), with a flight on
    /// this thread when the prepared point needs one (a SimulationRun of its simulation, run with
    /// flightListeners() and @p stopToken).
    /// @throws BugError when @p point's dimension is not the number of modifiers
    [[nodiscard]] Result<double> evaluate(const OptimizationPoint& point,
                                          const std::stop_token&   stopToken) override;

    /// Steps 1 to 3 of an evaluation and, inside the domain, the parameter's value when it needs
    /// no flight; an Error of a modifier or of that parameter.
    /// @throws BugError when @p point's dimension is not the number of modifiers
    [[nodiscard]] Result<PreparedPoint> prepare(const OptimizationPoint& point) const;

    /// The value of @p prepared, which needs no flight: the goal's value of its parameter value,
    /// or the value outside the domain; the listeners hear of it. An Error of a modifier that
    /// cannot read its value for the listeners.
    /// @throws BugError when @p prepared needs a flight
    [[nodiscard]] Result<double> finish(const PreparedPoint& prepared) const;

    /// The value of @p prepared, which needed a flight, from @p run: a SimulationRun of
    /// @p prepared's simulation() that has run with flightListeners()
    /// (SimulationBasedParameter::resultOf(): NaN for a failed calculation, an Error for a
    /// cancelled run or another failure, which no listener hears of); then as finish(prepared).
    /// @throws BugError when @p prepared needs no flight, or @p run has not run
    /// @throws what an EXCEPTION run holds (rethrown)
    [[nodiscard]] Result<double> finish(const PreparedPoint& prepared,
                                        const SimulationRun& run) const;

    /// New listeners for the flight of a prepared point that needs one (the parameter's
    /// SimulationBasedParameter::simulationListeners()).
    /// @throws BugError when the parameter needs no flight
    [[nodiscard]] std::vector<std::shared_ptr<SimulationListener>> flightListeners() const;

    /// Adds a listener of the evaluations (Java: addRocketOptimizationListener()); the same
    /// listener twice hears every evaluation twice. It must outlive the function or be removed.
    void addRocketOptimizationListener(RocketOptimizationListener& listener);

    /// Removes the first registration of @p listener, if any.
    void removeRocketOptimizationListener(const RocketOptimizationListener& listener);

    /// The number of modifiers: the dimension of the points.
    [[nodiscard]] std::size_t dim() const noexcept { return m_modifiers.size(); }

    [[nodiscard]] const Simulation& getBaseSimulation() const noexcept { return *m_baseSimulation; }
    [[nodiscard]] const OptimizableParameter& getParameter() const noexcept { return *m_parameter; }
    [[nodiscard]] const OptimizationGoal&     getGoal() const noexcept { return *m_goal; }
    [[nodiscard]] const SimulationDomain&     getDomain() const noexcept { return *m_domain; }
    [[nodiscard]] const std::vector<std::shared_ptr<const SimulationModifier>>& getModifiers()
        const noexcept
    {
        return m_modifiers;
    }

protected:
    /// A new deep copy of @p simulation and its rocket: duplicateForIndependentSimulation() (Java:
    /// package-private for its tests, which override it).
    [[nodiscard]] virtual std::unique_ptr<Simulation> newSimulationInstance(
        const Simulation& simulation) const;

private:
    /// Steps 4 and 5 inside the domain, from the parameter's value.
    [[nodiscard]] Result<double> finishInDomain(const PreparedPoint& prepared,
                                                double               parameterValue) const;

    /// Steps 3 and 5 outside the domain.
    [[nodiscard]] Result<double> finishOutsideDomain(const PreparedPoint& prepared) const;

    /// Tells the listeners (Java: fireEvent()); nothing without a listener.
    [[nodiscard]] Result<void> fireEvent(const PreparedPoint&        prepared,
                                         const std::optional<Value>& parameterValue,
                                         double                      goalValue) const;

    const Simulation*                                      m_baseSimulation;
    std::shared_ptr<const OptimizableParameter>            m_parameter;
    std::shared_ptr<const OptimizationGoal>                m_goal;
    std::shared_ptr<const SimulationDomain>                m_domain;
    std::vector<std::shared_ptr<const SimulationModifier>> m_modifiers;
    /// The parameter as a SimulationBasedParameter, or null when it needs no flight.
    const SimulationBasedParameter*          m_simulationBased{nullptr};
    std::vector<RocketOptimizationListener*> m_listeners;
};

}  // namespace QtRocket
