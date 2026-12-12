#include "QtRocket/optimization/RocketOptimizationFunction.h"

#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/AbstractSimulationModifier.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/optimization/FunctionEvaluationData.h"
#include "QtRocket/optimization/IdentitySimulationDomain.h"
#include "QtRocket/optimization/MaximizationGoal.h"
#include "QtRocket/optimization/MaximumAltitudeParameter.h"
#include "QtRocket/optimization/MinimizationGoal.h"
#include "QtRocket/optimization/OptimizableParameter.h"
#include "QtRocket/optimization/OptimizationGoal.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/RocketOptimizationListener.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/optimization/StabilityDomain.h"
#include "QtRocket/optimization/StabilityParameter.h"
#include "QtRocket/optimization/ValueSeekGoal.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationRun.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "optimization/RocketOptimizationTestSupport.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::AbstractSimulationModifier;
using QtRocket::ComponentKind;
using QtRocket::FunctionEvaluationData;
using QtRocket::OptimizableParameter;
using QtRocket::OptimizationGoal;
using QtRocket::OptimizationPoint;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketOptimizationFunction;
using QtRocket::RocketOptimizationListener;
using QtRocket::Simulation;
using QtRocket::SimulationDomain;
using QtRocket::SimulationModifier;
using QtRocket::SimulationRun;
using QtRocket::Unit;
using QtRocket::UnitGroupId;
using QtRocket::Value;
using QtRocket::Test::loadSimpleModelRocketOptimization;
using QtRocket::Test::relativelyEqualOptimizationValue;
using QtRocket::Test::SimpleModelRocketOptimization;

using Modifiers = std::vector<std::shared_ptr<const SimulationModifier>>;

constexpr double kRelative = 1e-9;
constexpr double kMach     = 0.3;
constexpr double kNoLimit  = std::numeric_limits<double>::quiet_NaN();
constexpr double kMaxValue = std::numeric_limits<double>::max();

// ===================================================== the test doubles (Java: Mockito mocks)

/// The mocked OptimizableParameter: a value, the simulations it computed with and the calls of
/// getUnitGroup() (Java's verify() counts).
class RecordingParameter final : public OptimizableParameter
{
public:
    explicit RecordingParameter(double value) : m_value(value) { }

    [[nodiscard]] std::string      getName() const override { return "Recording"; }
    [[nodiscard]] std::string_view getNameKey() const override { return "Recording.name"; }
    [[nodiscard]] Result<double>   computeValue(const Simulation& simulation,
                                                const std::stop_token& /*stopToken*/) const override
    {
        computedWith.push_back(&simulation);
        return m_value;
    }
    [[nodiscard]] UnitGroupId getUnitGroup() const override
    {
        ++unitGroupCalls;
        return UnitGroupId::NONE;
    }

    mutable std::vector<const Simulation*> computedWith;
    mutable int                            unitGroupCalls{0};

private:
    double m_value;
};

/// The mocked OptimizationGoal: a value, and the arguments it was given.
class RecordingGoal final : public OptimizationGoal
{
public:
    explicit RecordingGoal(double value) : m_value(value) { }

    [[nodiscard]] double getMinimizationParameter(double value) const override
    {
        arguments.push_back(value);
        return m_value;
    }

    mutable std::vector<double> arguments;

private:
    double m_value;
};

/// The mocked SimulationDomain: a distance, and the simulations it checked.
class RecordingDomain final : public SimulationDomain
{
public:
    explicit RecordingDomain(Distance distance) : m_distance(distance) { }

    [[nodiscard]] Distance getDistanceToDomain(const Simulation& simulation) const override
    {
        checked.push_back(&simulation);
        return m_distance;
    }

    mutable std::vector<const Simulation*> checked;

private:
    Distance m_distance;
};

/// The mocked SimulationModifier: a current SI value in LENGTH, and its calls.
class RecordingModifier final : public AbstractSimulationModifier
{
public:
    explicit RecordingModifier(double current)
      : AbstractSimulationModifier(
            Texts{.nameKey        = "k",
                  .name           = "Recording",
                  .descriptionKey = "k.desc",
                  .description    = "d"},
            RelatedComponent{.id = QtRocket::Uuid::random(), .kind = ComponentKind::BODY_TUBE},
            UnitGroupId::LENGTH),
        m_current(current)
    {
    }

    [[nodiscard]] Result<double> getCurrentSIValue(const Simulation& simulation) const override
    {
        read.push_back(&simulation);
        return m_current;
    }
    [[nodiscard]] Result<void> modify(Simulation& simulation, double scaledValue) const override
    {
        modified.emplace_back(&simulation, scaledValue);
        return {};
    }
    [[nodiscard]] UnitGroupId getUnitGroup() const override
    {
        ++unitGroupCalls;
        return AbstractSimulationModifier::getUnitGroup();
    }

    mutable std::vector<std::pair<const Simulation*, double>> modified;
    mutable std::vector<const Simulation*>                    read;
    mutable int                                               unitGroupCalls{0};

private:
    double m_current;
};

/// The mocked RocketOptimizationListener: every evaluation it heard of.
class RecordingListener final : public RocketOptimizationListener
{
public:
    void evaluated(const FunctionEvaluationData& data) override { evaluations.push_back(data); }

    std::vector<FunctionEvaluationData> evaluations;
};

/// Java's tests override newSimulationInstance() to return the base simulation itself, so that
/// every mock sees it; here the instance is a duplicate whose address the function keeps, and
/// the test checks that every double saw that one instance.
class InstanceRecordingFunction final : public RocketOptimizationFunction
{
public:
    using RocketOptimizationFunction::RocketOptimizationFunction;

    /// The instance of the last evaluation.
    [[nodiscard]] const Simulation* instance() const noexcept { return m_instance; }

    /// newSimulationInstance(@p simulation), for the test of Java's package-private method.
    [[nodiscard]] std::unique_ptr<Simulation> instanceOf(const Simulation& simulation) const
    {
        return newSimulationInstance(simulation);
    }

protected:
    /// A duplicate of @p simulation, whose address the function keeps.
    [[nodiscard]] std::unique_ptr<Simulation> newSimulationInstance(
        const Simulation& simulation) const override
    {
        std::unique_ptr<Simulation> copy =
            RocketOptimizationFunction::newSimulationInstance(simulation);
        m_instance = copy.get();
        return copy;
    }

private:
    mutable const Simulation* m_instance{nullptr};
};

/// The doubles of a ported test, with their stubbed values.
struct Mocks
{
    std::shared_ptr<RecordingParameter> parameter;
    std::shared_ptr<RecordingGoal>      goal;
    std::shared_ptr<RecordingDomain>    domain;
    std::shared_ptr<RecordingModifier>  modifier1 = std::make_shared<RecordingModifier>(0.2);
    std::shared_ptr<RecordingModifier>  modifier2 = std::make_shared<RecordingModifier>(0.3);
};

[[nodiscard]] Mocks mocks(double parameterValue, double goalValue,
                          SimulationDomain::Distance distance)
{
    return Mocks{.parameter = std::make_shared<RecordingParameter>(parameterValue),
                 .goal      = std::make_shared<RecordingGoal>(goalValue),
                 .domain    = std::make_shared<RecordingDomain>(distance)};
}

/// A function of @p m over a new simulation of @p rocket.
struct MockedFunction
{
    Rocket                    rocket;
    Simulation                simulation{rocket};
    InstanceRecordingFunction function;

    explicit MockedFunction(const Mocks& m)
      : function(simulation, m.parameter, m.goal, m.domain, Modifiers{m.modifier1, m.modifier2})
    {
    }
};

/// The modifications @p modifier was asked for, as (instance, scaled value).
[[nodiscard]] std::vector<std::pair<const Simulation*, double>> modification(
    const Simulation* instance, double value)
{
    return {{instance, value}};
}

// ============================================== Port of TestRocketOptimizationFunction (5)

// Port of TestRocketOptimizationFunction.testNormalEvaluation.
TEST(RocketOptimizationFunction, NormalEvaluation)
{
    const double            p1          = 0.4;
    const double            p2          = 0.7;
    const double            ddist       = -0.43;
    const Value             dref        = Value(ddist, Unit::noUnit());
    const double            pvalue      = 9.81;
    const Value             pvalueValue = Value(9.81, Unit::noUnit());
    const double            gvalue      = 8.81;
    const OptimizationPoint point{p1, p2};

    const Mocks       m = mocks(pvalue, gvalue, {.distance = ddist, .reference = dref});
    MockedFunction    f(m);
    RecordingListener listener;
    f.function.addRocketOptimizationListener(listener);

    const Result<double> value = f.function.evaluate(point, {});
    EXPECT_EQ(value.value_or(0.0), gvalue);

    // Verify the interactions
    const Simulation* const simulation = f.function.instance();
    ASSERT_NE(simulation, nullptr);
    EXPECT_EQ(m.modifier1->modified, modification(simulation, p1));
    EXPECT_EQ(m.modifier2->modified, modification(simulation, p2));
    EXPECT_EQ(m.domain->checked, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.parameter->computedWith, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.parameter->unitGroupCalls, 1);
    EXPECT_EQ(m.goal->arguments, std::vector<double>{pvalue});
    EXPECT_EQ(m.modifier1->read, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.modifier1->unitGroupCalls, 1);
    EXPECT_EQ(m.modifier2->read, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.modifier2->unitGroupCalls, 1);
    ASSERT_EQ(listener.evaluations.size(), 1U);
    const FunctionEvaluationData& data = listener.evaluations.front();
    EXPECT_EQ(data.point.coordinates(), point.coordinates());
    ASSERT_EQ(data.state.size(), 2U);
    EXPECT_EQ(data.state[0].getValue(), 0.2);
    EXPECT_EQ(data.state[1].getValue(), 0.3);
    EXPECT_TRUE(data.domainReference.has_value() && *data.domainReference == dref);
    EXPECT_TRUE(data.parameterValue.has_value() && *data.parameterValue == pvalueValue);
    EXPECT_EQ(data.goalValue, gvalue);
}

// Port of TestRocketOptimizationFunction.testNaNValue.
TEST(RocketOptimizationFunction, NaNValue)
{
    const double p1     = 0.4;
    const double p2     = 0.7;
    const double ddist  = -0.43;
    const Value  dref   = Value(0.33, Unit::noUnit());
    const double pvalue = 9.81;

    const Mocks    m = mocks(pvalue, std::nan(""), {.distance = ddist, .reference = dref});
    MockedFunction f(m);

    const Result<double> value = f.function.evaluate(OptimizationPoint{p1, p2}, {});
    EXPECT_EQ(value.value_or(0.0), kMaxValue);

    // Verify that the methods have been called with the specified parameters
    const Simulation* const simulation = f.function.instance();
    EXPECT_EQ(m.modifier1->modified, modification(simulation, p1));
    EXPECT_EQ(m.modifier2->modified, modification(simulation, p2));
    EXPECT_EQ(m.domain->checked, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.parameter->computedWith, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.parameter->unitGroupCalls, 1);
    EXPECT_EQ(m.goal->arguments, std::vector<double>{pvalue});
    // No listener: the modifiers' values are not read.
    EXPECT_TRUE(m.modifier1->read.empty());
    EXPECT_EQ(m.modifier1->unitGroupCalls, 0);
}

// Port of TestRocketOptimizationFunction.testOutsideDomain.
TEST(RocketOptimizationFunction, OutsideDomain)
{
    const double            p1    = 0.4;
    const double            p2    = 0.7;
    const double            ddist = 0.98;
    const Value             dref  = Value(ddist, Unit::noUnit());
    const OptimizationPoint point{p1, p2};

    const Mocks       m = mocks(9.81, 8.81, {.distance = ddist, .reference = dref});
    MockedFunction    f(m);
    RecordingListener listener;
    f.function.addRocketOptimizationListener(listener);

    const Result<double> value = f.function.evaluate(point, {});
    EXPECT_GT(value.value_or(0.0), 1.0e100);

    // Verify the interactions
    const Simulation* const simulation = f.function.instance();
    EXPECT_EQ(m.modifier1->modified, modification(simulation, p1));
    EXPECT_EQ(m.modifier2->modified, modification(simulation, p2));
    EXPECT_EQ(m.domain->checked, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.modifier1->read, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.modifier1->unitGroupCalls, 1);
    EXPECT_EQ(m.modifier2->read, std::vector<const Simulation*>{simulation});
    EXPECT_EQ(m.modifier2->unitGroupCalls, 1);
    // Outside the domain the parameter and the goal are not asked.
    EXPECT_TRUE(m.parameter->computedWith.empty());
    EXPECT_EQ(m.parameter->unitGroupCalls, 0);
    EXPECT_TRUE(m.goal->arguments.empty());

    // For verifying the call to listener.evaluated with complex arguments
    ASSERT_EQ(listener.evaluations.size(), 1U);
    const FunctionEvaluationData& data = listener.evaluations.front();
    EXPECT_EQ(data.point.coordinates(), point.coordinates());
    ASSERT_EQ(data.state.size(), 2U);
    EXPECT_EQ(data.state[0].getValue(), 0.2);
    EXPECT_EQ(data.state[1].getValue(), 0.3);
    EXPECT_EQ(&data.state[0].getUnit(), &QtRocket::unitGroup(UnitGroupId::LENGTH).getDefaultUnit());
    EXPECT_EQ(&data.state[1].getUnit(), &QtRocket::unitGroup(UnitGroupId::LENGTH).getDefaultUnit());
    EXPECT_TRUE(data.domainReference.has_value() && *data.domainReference == dref);
    EXPECT_FALSE(data.parameterValue.has_value());
    EXPECT_EQ(data.goalValue, 1.98E200);
}

// Port of TestRocketOptimizationFunction.testOutsideDomain2.
TEST(RocketOptimizationFunction, OutsideDomain2)
{
    const double p1    = 0.4;
    const double p2    = 0.7;
    const double ddist = std::nan("");
    const Value  dref  = Value(0.33, Unit::noUnit());

    const Mocks    m = mocks(9.81, 8.81, {.distance = ddist, .reference = dref});
    MockedFunction f(m);

    const Result<double> value = f.function.evaluate(OptimizationPoint{p1, p2}, {});
    EXPECT_EQ(value.value_or(0.0), kMaxValue);

    // Verify the interactions
    const Simulation* const simulation = f.function.instance();
    EXPECT_EQ(m.modifier1->modified, modification(simulation, p1));
    EXPECT_EQ(m.modifier2->modified, modification(simulation, p2));
    EXPECT_EQ(m.domain->checked, std::vector<const Simulation*>{simulation});
}

// Port of TestRocketOptimizationFunction.testNewSimulationNames.
TEST(RocketOptimizationFunction, NewSimulationNames)
{
    Rocket rocket;
    rocket.setName("Foobar");
    Simulation simulation(rocket);
    simulation.setName("MySim");

    const Mocks                     m = mocks(0, 0, {});
    const InstanceRecordingFunction function(simulation, m.parameter, m.goal, m.domain,
                                             Modifiers{m.modifier1, m.modifier2});

    const std::unique_ptr<Simulation> sim = function.instanceOf(simulation);
    EXPECT_NE(&simulation, sim.get());
    EXPECT_EQ(sim->getName(), "MySim");
    EXPECT_NE(&rocket, &sim->getRocket());
    EXPECT_EQ(sim->getRocket().getName(), "Foobar");
}

// ============================================================ the function's own rules

// RocketOptimizationFunction.java:59-61, 77-80: IllegalArgumentException, a BugError here.
TEST(RocketOptimizationFunction, RefusesWhatItCannotUse)
{
    Rocket           rocket;
    const Simulation simulation(rocket);
    const Mocks      m = mocks(0, 0, {});
    EXPECT_THROW(RocketOptimizationFunction(simulation, m.parameter, m.goal, m.domain, {}),
                 QtRocket::BugError);
    EXPECT_THROW(
        RocketOptimizationFunction(simulation, nullptr, m.goal, m.domain, Modifiers{m.modifier1}),
        QtRocket::BugError);
    EXPECT_THROW(RocketOptimizationFunction(simulation, m.parameter, m.goal, m.domain,
                                            Modifiers{m.modifier1, nullptr}),
                 QtRocket::BugError);
    RocketOptimizationFunction function(simulation, m.parameter, m.goal, m.domain,
                                        Modifiers{m.modifier1, m.modifier2});
    EXPECT_EQ(function.dim(), 2U);
    EXPECT_THROW(std::ignore = function.evaluate(OptimizationPoint{0.5}, {}), QtRocket::BugError);
    EXPECT_THROW(std::ignore = function.prepare(OptimizationPoint{0.5, 0.5, 0.5}),
                 QtRocket::BugError);
}

// A modifier that cannot modify (Java's OptimizationException) ends the evaluation with its
// Error; no listener hears of it.
TEST(RocketOptimizationFunction, FailsWithTheErrorOfAModifier)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const auto missing = std::make_shared<QtRocket::ComponentModifier>(
        QtRocket::Test::noseConeLengthDefinition(), QtRocket::Uuid::random());
    RocketOptimizationFunction function(
        *rocket->simulation, std::make_shared<QtRocket::StabilityParameter>(false, kMach),
        std::make_shared<QtRocket::MinimizationGoal>(),
        std::make_shared<QtRocket::IdentitySimulationDomain>(), Modifiers{missing});
    RecordingListener listener;
    function.addRocketOptimizationListener(listener);
    const Result<double> value = function.evaluate(OptimizationPoint{0.5}, {});
    ASSERT_FALSE(value.has_value());
    EXPECT_EQ(value.error().message, "Could not find component of type NoseCone with correct ID");
    EXPECT_TRUE(listener.evaluations.empty());
}

TEST(RocketOptimizationFunction, RemovesAListener)
{
    const Mocks       m = mocks(1.0, 2.0, {.distance = -1.0, .reference = std::nullopt});
    MockedFunction    f(m);
    RecordingListener first;
    RecordingListener second;
    f.function.addRocketOptimizationListener(first);
    f.function.addRocketOptimizationListener(second);
    f.function.addRocketOptimizationListener(first);
    f.function.removeRocketOptimizationListener(first);
    EXPECT_TRUE(f.function.evaluate(OptimizationPoint{0.1, 0.2}, {}).has_value());
    EXPECT_EQ(first.evaluations.size(), 1U);
    EXPECT_EQ(second.evaluations.size(), 1U);
    f.function.removeRocketOptimizationListener(first);
    f.function.removeRocketOptimizationListener(first);
    EXPECT_TRUE(f.function.evaluate(OptimizationPoint{0.1, 0.2}, {}).has_value());
    EXPECT_EQ(first.evaluations.size(), 1U);
    EXPECT_EQ(second.evaluations.size(), 2U);
}

// ================================================== the probe's evaluations (FUNCTION lines)

/// What the probe printed of one evaluation (EVAL and VALUE lines): the point, the state, the
/// domain's reference and the parameter's value with their units, and the value.
struct EvaluationPin
{
    std::vector<double>   point;
    std::vector<double>   state;
    std::optional<double> domain;
    std::string_view      domainUnit;
    std::optional<double> parameter;
    std::string_view      parameterUnit;
    double                goal;
};

/// Whether @p actual is @p expected within kRelative in the unit @p unit.
[[nodiscard]] testing::AssertionResult sameValue(std::string_view             what,
                                                 const std::optional<double>& expected,
                                                 std::string_view             unit,
                                                 const std::optional<Value>&  actual)
{
    if (expected.has_value() != actual.has_value())
    {
        return testing::AssertionFailure() << what << (expected ? " missing" : " not null");
    }
    if (!expected.has_value() || !actual.has_value())
    {
        return testing::AssertionSuccess();
    }
    if (const testing::AssertionResult same =
            relativelyEqualOptimizationValue(*expected, actual->getValue(), kRelative);
        !same)
    {
        return testing::AssertionFailure() << what << ": " << same.message();
    }
    if (actual->getUnit().getUnit() != unit)
    {
        return testing::AssertionFailure() << what << " in " << actual->getUnit().getUnit();
    }
    return testing::AssertionSuccess();
}

/// Whether the listener's evaluation @p data and the value @p value are @p pin's (the state
/// exactly, in cm: the modifiers' ranges are + - * / only).
[[nodiscard]] testing::AssertionResult matchesEvaluationPin(const EvaluationPin&          pin,
                                                            const FunctionEvaluationData& data,
                                                            double                        value)
{
    std::vector<double> state;
    for (const Value& v : data.state)
    {
        if (v.getUnit().getUnit() != "cm")
        {
            return testing::AssertionFailure() << "a state in " << v.getUnit().getUnit();
        }
        state.push_back(v.getValue());
    }
    if (data.point.coordinates() != pin.point || state != pin.state)
    {
        return testing::AssertionFailure() << "another point or state";
    }
    for (const testing::AssertionResult& same :
         {sameValue("domain", pin.domain, pin.domainUnit, data.domainReference),
          sameValue("parameter", pin.parameter, pin.parameterUnit, data.parameterValue),
          relativelyEqualOptimizationValue(pin.goal, data.goalValue, kRelative),
          relativelyEqualOptimizationValue(pin.goal, value, kRelative)})
    {
        if (!same)
        {
            return same;
        }
    }
    return testing::AssertionSuccess();
}

/// Evaluates @p function at each pin's point and compares the evaluation with the pin.
[[nodiscard]] testing::AssertionResult matchesEvaluationPins(RocketOptimizationFunction& function,
                                                             const std::vector<EvaluationPin>& pins)
{
    RecordingListener listener;
    function.addRocketOptimizationListener(listener);
    for (const EvaluationPin& pin : pins)
    {
        const Result<double> value = function.evaluate(OptimizationPoint(pin.point), {});
        if (!value.has_value() || listener.evaluations.empty())
        {
            function.removeRocketOptimizationListener(listener);
            return testing::AssertionFailure() << "no evaluation at " << pin.point.front();
        }
        const testing::AssertionResult matched =
            matchesEvaluationPin(pin, listener.evaluations.back(), *value);
        if (!matched)
        {
            function.removeRocketOptimizationListener(listener);
            return testing::AssertionFailure()
                   << std::format("at {}: ", pin.point.front()) << matched.message();
        }
    }
    function.removeRocketOptimizationListener(listener);
    return testing::AssertionSuccess();
}

/// The probe's function over @p rocket's first simulation with @p modifiers.
[[nodiscard]] RocketOptimizationFunction probeFunction(
    const SimpleModelRocketOptimization& rocket, bool absolute,
    std::shared_ptr<const OptimizationGoal> goal, std::shared_ptr<const SimulationDomain> domain,
    Modifiers modifiers)
{
    return {*rocket.simulation, std::make_shared<QtRocket::StabilityParameter>(absolute, kMach),
            std::move(goal), std::move(domain), std::move(modifiers)};
}

// The probe's "FUNCTION seek 2 cal, min 1 cal": the golden section search's points of the scout's
// stability-1D case.
TEST(RocketOptimizationFunction, IsOpenRocketsSeekingAStability)
{
    const QtRocket::Test::DefaultUnitsGuard              guard;
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function =
        probeFunction(*rocket, false, std::make_shared<QtRocket::ValueSeekGoal>(2.0),
                      std::make_shared<QtRocket::StabilityDomain>(1, false, kNoLimit, false, kMach),
                      Modifiers{rocket->height});
    EXPECT_TRUE(matchesEvaluationPins(function, {{.point         = {0.0},
                                                  .state         = {0.015},
                                                  .domain        = 1.1537254256935492,
                                                  .domainUnit    = "cal",
                                                  .parameter     = 1.1537254256935492,
                                                  .parameterUnit = "cal",
                                                  .goal          = 0.8462745743064508},
                                                 {.point         = {0.5},
                                                  .state         = {0.0375},
                                                  .domain        = 3.6383474289314877,
                                                  .domainUnit    = "cal",
                                                  .parameter     = 3.6383474289314877,
                                                  .parameterUnit = "cal",
                                                  .goal          = 1.6383474289314877},
                                                 {.point         = {1.0},
                                                  .state         = {0.06},
                                                  .domain        = 3.9035126298578193,
                                                  .domainUnit    = "cal",
                                                  .parameter     = 3.9035126298578193,
                                                  .parameterUnit = "cal",
                                                  .goal          = 1.9035126298578193},
                                                 {.point         = {0.07893370497854901},
                                                  .state         = {0.018552016724034705},
                                                  .domain        = 2.0000164759578443,
                                                  .domainUnit    = "cal",
                                                  .parameter     = 2.0000164759578443,
                                                  .parameterUnit = "cal",
                                                  .goal          = 1.6475957844264144E-5}}));
}

// The probe's "FUNCTION maximize absolute, identity": no reference.
TEST(RocketOptimizationFunction, IsOpenRocketsMaximizingWithoutADomain)
{
    const QtRocket::Test::DefaultUnitsGuard              guard;
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function =
        probeFunction(*rocket, true, std::make_shared<QtRocket::MaximizationGoal>(),
                      std::make_shared<QtRocket::IdentitySimulationDomain>(),
                      Modifiers{rocket->height, rocket->length});
    EXPECT_TRUE(matchesEvaluationPins(function, {{.point         = {0.25, 0.75},
                                                  .state         = {0.02625, 0.16250000000000003},
                                                  .domain        = std::nullopt,
                                                  .domainUnit    = "",
                                                  .parameter     = 0.09118644627883388,
                                                  .parameterUnit = "cm",
                                                  .goal          = -0.09118644627883388},
                                                 {.point         = {1.0, 0.0},
                                                  .state         = {0.06, 0.05},
                                                  .domain        = std::nullopt,
                                                  .domainUnit    = "",
                                                  .parameter     = 0.08334811277751125,
                                                  .parameterUnit = "cm",
                                                  .goal          = -0.08334811277751125}}));
}

// The probe's "FUNCTION minimize relative, min 0.02 m max 0.08 m": inside and on both sides of
// an absolute domain ((distance + 1) * 1e200 outside, no parameter value).
TEST(RocketOptimizationFunction, IsOpenRocketsWithinAnAbsoluteDomain)
{
    const QtRocket::Test::DefaultUnitsGuard              guard;
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function =
        probeFunction(*rocket, false, std::make_shared<QtRocket::MinimizationGoal>(),
                      std::make_shared<QtRocket::StabilityDomain>(0.02, true, 0.08, true, kMach),
                      Modifiers{rocket->height, rocket->length});
    EXPECT_TRUE(matchesEvaluationPins(function, {{.point         = {0.5, 0.5},
                                                  .state         = {0.0375, 0.125},
                                                  .domain        = 0.0978494840244114,
                                                  .domainUnit    = "cm",
                                                  .parameter     = std::nullopt,
                                                  .parameterUnit = "",
                                                  .goal          = 1.0178494840244114E200},
                                                 {.point         = {0.0, 0.0},
                                                  .state         = {0.015, 0.05},
                                                  .domain        = 0.02075079109668182,
                                                  .domainUnit    = "cm",
                                                  .parameter     = 0.8300316438672728,
                                                  .parameterUnit = "cal",
                                                  .goal          = 0.8300316438672728},
                                                 {.point         = {1.0, 1.0},
                                                  .state         = {0.06, 0.2},
                                                  .domain        = 0.1271892118282436,
                                                  .domainUnit    = "cm",
                                                  .parameter     = std::nullopt,
                                                  .parameterUnit = "",
                                                  .goal          = 1.0471892118282435E200}}));
}

// The probe's "FUNCTION seek 3 cal, min 4 cal max 5 cal": every point below the domain.
TEST(RocketOptimizationFunction, IsOpenRocketsOutsideARelativeDomain)
{
    const QtRocket::Test::DefaultUnitsGuard              guard;
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function =
        probeFunction(*rocket, false, std::make_shared<QtRocket::ValueSeekGoal>(3.0),
                      std::make_shared<QtRocket::StabilityDomain>(4, false, 5, false, kMach),
                      Modifiers{rocket->height});
    EXPECT_TRUE(matchesEvaluationPins(function, {{.point         = {0.0},
                                                  .state         = {0.015},
                                                  .domain        = 1.1537254256935492,
                                                  .domainUnit    = "cal",
                                                  .parameter     = std::nullopt,
                                                  .parameterUnit = "",
                                                  .goal          = 3.84627457430645E200},
                                                 {.point         = {1.0},
                                                  .state         = {0.06},
                                                  .domain        = 3.9035126298578193,
                                                  .domainUnit    = "cal",
                                                  .parameter     = std::nullopt,
                                                  .parameterUnit = "",
                                                  .goal          = 1.0964873701421806E200}}));
}

// =========================================================== prepare() and finish()

// The function never changes its base: every evaluation modifies a new copy.
TEST(RocketOptimizationFunction, LeavesItsBaseAsItWas)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function =
        probeFunction(*rocket, false, std::make_shared<QtRocket::MinimizationGoal>(),
                      std::make_shared<QtRocket::IdentitySimulationDomain>(),
                      Modifiers{rocket->height, rocket->length});
    EXPECT_TRUE(function.evaluate(OptimizationPoint{1.0, 0.0}, {}).has_value());
    EXPECT_EQ(rocket->height->getCurrentSIValue(*rocket->simulation).value_or(0.0), 0.03);
    EXPECT_EQ(rocket->length->getCurrentSIValue(*rocket->simulation).value_or(0.0), 0.1);
    EXPECT_EQ(&function.getBaseSimulation(), rocket->simulation.get());
}

// A parameter without a flight: prepare() computes it at once; finish() gives the value.
TEST(RocketOptimizationFunction, PreparesAStabilityAtOnce)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const RocketOptimizationFunction function =
        probeFunction(*rocket, false, std::make_shared<QtRocket::ValueSeekGoal>(2.0),
                      std::make_shared<QtRocket::StabilityDomain>(1, false, kNoLimit, false, kMach),
                      Modifiers{rocket->height});
    const Result<RocketOptimizationFunction::PreparedPoint> prepared =
        function.prepare(OptimizationPoint{0.0});
    ASSERT_TRUE(prepared.has_value());
    EXPECT_TRUE(prepared->isInDomain());
    EXPECT_FALSE(prepared->needsFlight());
    EXPECT_TRUE(relativelyEqualOptimizationValue(
        1.1537254256935492, prepared->parameterValue().value_or(0.0), kRelative));
    EXPECT_EQ(prepared->point().coordinates(), std::vector<double>{0.0});
    EXPECT_EQ(rocket->height->getCurrentSIValue(prepared->simulation()).value_or(0.0), 0.015);
    EXPECT_TRUE(relativelyEqualOptimizationValue(
        0.8462745743064508, function.finish(*prepared).value_or(0.0), kRelative));
    EXPECT_THROW(std::ignore = function.flightListeners(), QtRocket::BugError);
}

// Outside the domain nothing is computed and nothing is flown.
TEST(RocketOptimizationFunction, PreparesAPointOutsideTheDomainWithoutAFlight)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const RocketOptimizationFunction function(
        *rocket->simulation, std::make_shared<QtRocket::MaximumAltitudeParameter>(),
        std::make_shared<QtRocket::MaximizationGoal>(),
        std::make_shared<QtRocket::StabilityDomain>(4, false, 5, false, kMach),
        Modifiers{rocket->height});
    const Result<RocketOptimizationFunction::PreparedPoint> prepared =
        function.prepare(OptimizationPoint{1.0});
    ASSERT_TRUE(prepared.has_value());
    EXPECT_FALSE(prepared->isInDomain());
    EXPECT_FALSE(prepared->needsFlight());
    EXPECT_FALSE(prepared->parameterValue().has_value());
    EXPECT_TRUE(relativelyEqualOptimizationValue(
        1.0964873701421806E200, function.finish(*prepared).value_or(0.0), kRelative));
}

// A flight parameter inside the domain: prepare() leaves the flight to the caller, whose
// SimulationRun of the prepared simulation, run with flightListeners(), finish() reads; the
// value is evaluate()'s (the same flight in this process).
TEST(RocketOptimizationFunction, FinishesAFlightTheCallerFlew)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        QtRocket::Test::loadStableSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function(
        *rocket->simulation, std::make_shared<QtRocket::MaximumAltitudeParameter>(),
        std::make_shared<QtRocket::MaximizationGoal>(),
        std::make_shared<QtRocket::IdentitySimulationDomain>(), Modifiers{rocket->length});
    Result<RocketOptimizationFunction::PreparedPoint> prepared =
        function.prepare(OptimizationPoint{0.5});
    ASSERT_TRUE(prepared.has_value());
    EXPECT_TRUE(prepared->isInDomain());
    EXPECT_TRUE(prepared->needsFlight());
    EXPECT_FALSE(prepared->parameterValue().has_value());
    EXPECT_THROW(std::ignore = function.finish(*prepared), QtRocket::BugError);

    SimulationRun run(prepared->simulation());
    EXPECT_THROW(std::ignore = function.finish(*prepared, run), QtRocket::BugError);
    run.run(std::stop_token{}, function.flightListeners());
    const Result<double> value = function.finish(*prepared, run);
    ASSERT_TRUE(value.has_value());
    EXPECT_LT(*value, -10.0);
    EXPECT_EQ(function.evaluate(OptimizationPoint{0.5}, {}).value_or(0.0), *value);
}

// A stop requested during evaluate()'s flight: Java's InterruptedException, ErrorCode::CANCELLED.
TEST(RocketOptimizationFunction, IsCancelledByAStopDuringAFlight)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    RocketOptimizationFunction function(
        *rocket->simulation, std::make_shared<QtRocket::MaximumAltitudeParameter>(),
        std::make_shared<QtRocket::MaximizationGoal>(),
        std::make_shared<QtRocket::IdentitySimulationDomain>(), Modifiers{rocket->length});
    RecordingListener listener;
    function.addRocketOptimizationListener(listener);
    // Held through a pointer: request_stop() is a const member in libstdc++ only.
    const auto source = std::make_shared<std::stop_source>();
    source->request_stop();
    const Result<double> value = function.evaluate(OptimizationPoint{0.5}, source->get_token());
    ASSERT_FALSE(value.has_value());
    EXPECT_EQ(value.error().code, QtRocket::ErrorCode::CANCELLED);
    EXPECT_TRUE(listener.evaluations.empty());
}

}  // namespace
