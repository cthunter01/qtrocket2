#include "QtRocket/optimization/DefaultSimulationModifierService.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/AbstractSimulationModifier.h"
#include "QtRocket/optimization/FlightConfigurationModifier.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "rocket/TestRockets.h"

namespace
{

using QtRocket::AbstractSimulationModifier;
using QtRocket::ComponentKind;
using QtRocket::DefaultSimulationModifierService;
using QtRocket::FlightConfigurationModifier;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::Simulation;
using QtRocket::SimulationModifier;
using QtRocket::UnitGroupId;
using QtRocket::Test::TestEstesAlphaIII;
using Modifiers = std::vector<std::shared_ptr<SimulationModifier>>;

/// A modifier whose current value is a number of its own (for setDefaultMinMax()); an infinite
/// one cannot be read.
class FixedValueModifier final : public AbstractSimulationModifier
{
public:
    explicit FixedValueModifier(double value)
      : AbstractSimulationModifier(
            SimulationModifier::Texts{.nameKey        = "key",
                                      .name           = "name",
                                      .descriptionKey = "key.desc",
                                      .description    = "description"},
            SimulationModifier::RelatedComponent{.id   = QtRocket::Uuid::random(),
                                                 .kind = ComponentKind::BODY_TUBE},
            UnitGroupId::LENGTH),
        m_value(value)
    {
    }

    [[nodiscard]] Result<double> getCurrentSIValue(const Simulation& /*simulation*/) const override
    {
        if (std::isinf(m_value))
        {
            return QtRocket::fail(QtRocket::ErrorCode::NOT_FOUND, "no value");
        }
        return m_value;
    }

    [[nodiscard]] Result<void> modify(Simulation& /*simulation*/,
                                      double /*scaledValue*/) const override
    {
        return {};
    }

private:
    double m_value;
};

/// The range setDefaultMinMax() gives a modifier of the value @p value.
[[nodiscard]] std::pair<double, double> defaultRangeOf(double value)
{
    const TestEstesAlphaIII estes;
    const Simulation        simulation(*estes.rocket);
    FixedValueModifier      modifier(value);
    DefaultSimulationModifierService::setDefaultMinMax(modifier, simulation);
    return {modifier.getMinValue(), modifier.getMaxValue()};
}

/// The Estes Alpha III with a component of every kind of OpenRocket's table and a few conditions
/// more: a negative cant angle of its fins (OpenRocket bug 167), a transition with its own radii
/// and a parameterized shape, and an aft body tube with an elliptical and a freeform fin set, a
/// streamer whose drag coefficient is not automatic and a mass component whose mass and CG are
/// overridden.
class DefaultSimulationModifierServiceTest : public testing::Test
{
protected:
    DefaultSimulationModifierServiceTest()
    {
        m_estes.fins->setCantAngle(-0.05);

        auto transition = std::make_unique<QtRocket::Transition>();
        transition->setName("Transition");
        transition->setShapeType(QtRocket::TransitionShape::POWER);
        transition->setForeRadiusAutomatic(false);
        transition->setAftRadiusAutomatic(false);
        transition->setForeRadius(0.012);
        transition->setAftRadius(0.015);
        transition->setLength(0.04);
        m_estes.stage->addChild(std::move(transition));

        auto aft = std::make_unique<QtRocket::BodyTube>(0.1, 0.015, 0.0005);
        aft->setName("Aft tube");
        m_aft = &m_estes.stage->addChild(std::move(aft));

        auto elliptical = std::make_unique<QtRocket::EllipticalFinSet>();
        elliptical->setName("Elliptical fins");
        m_aft->addChild(std::move(elliptical));
        auto freeform = std::make_unique<QtRocket::FreeformFinSet>();
        freeform->setName("Freeform fins");
        freeform->setCantAngle(0.02);
        m_aft->addChild(std::move(freeform));
        auto streamer = std::make_unique<QtRocket::Streamer>();
        streamer->setName("Streamer");
        streamer->setCDAutomatic(false);
        m_aft->addChild(std::move(streamer));
        auto ballast = std::make_unique<QtRocket::MassComponent>();
        ballast->setName("Ballast");
        ballast->setMassOverridden(true);
        ballast->setOverrideMass(0.05);
        ballast->setCGOverridden(true);
        ballast->setOverrideCGX(0.01);
        m_ballast = &m_aft->addChild(std::move(ballast));
    }

    /// The modifiers of the rocket.
    [[nodiscard]] Modifiers modifiers() const
    {
        return DefaultSimulationModifierService::getModifiers(*m_estes.rocket);
    }

    /// "<component name>|<key>" of each of @p modifiers.
    [[nodiscard]] std::vector<std::string> describe(const Modifiers& modifiers) const
    {
        std::vector<std::string> lines;
        for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
        {
            const RocketComponent* const component =
                m_estes.rocket->findComponent(modifier->getRelatedComponent().id);
            lines.push_back((component == nullptr ? std::string("?") : component->getName()) + "|" +
                            modifier->getNameKey());
        }
        return lines;
    }

    /// The modifier of the component named @p component with the key @p key, or null.
    [[nodiscard]] std::shared_ptr<SimulationModifier> find(const Modifiers&   modifiers,
                                                           const std::string& component,
                                                           const std::string& key) const
    {
        const std::vector<std::string> lines  = describe(modifiers);
        std::string                    wanted = component;
        wanted += '|';
        wanted += key;
        for (std::size_t i = 0; i < lines.size(); ++i)
        {
            if (lines[i] == wanted)
            {
                return modifiers[i];
            }
        }
        ADD_FAILURE() << "no modifier " << component << "|" << key;
        return nullptr;
    }

    /// Whether the modifier of @p component with @p key has the range [@p min, @p max].
    [[nodiscard]] testing::AssertionResult rangeIs(const std::string& component,
                                                   const std::string& key, double min,
                                                   double max) const
    {
        const std::shared_ptr<SimulationModifier> modifier = find(modifiers(), component, key);
        if (modifier == nullptr)
        {
            return testing::AssertionFailure() << "none";
        }
        if (modifier->getMinValue() != min || modifier->getMaxValue() != max)
        {
            return testing::AssertionFailure()
                   << "[" << modifier->getMinValue() << ", " << modifier->getMaxValue() << "]";
        }
        return testing::AssertionSuccess();
    }

    TestEstesAlphaIII        m_estes;
    QtRocket::BodyTube*      m_aft{nullptr};
    QtRocket::MassComponent* m_ballast{nullptr};
};

// DefaultSimulationModifierService.java:130-304: the components in pre-order, each with the
// table's modifiers of its exact class, then the overridden mass and CG, the motor mount's, the
// positions, the recovery device's and the shape parameter.
TEST_F(DefaultSimulationModifierServiceTest, ListsTheModifiersInOpenRocketsOrder)
{
    const std::vector<std::string> expected{
        "Nose Cone|optimization.modifier.nosecone.length",
        "Nose Cone|optimization.modifier.nosecone.diameter",
        "Nose Cone|optimization.modifier.nosecone.thickness",
        "Nose Cone|optimization.modifier.nosecone.shapeparameter",
        "Body Tube|optimization.modifier.bodytube.length",
        "Body Tube|optimization.modifier.bodytube.outerDiameter",
        "Body Tube|optimization.modifier.bodytube.thickness",
        "3 Fin Set|optimization.modifier.trapezoidfinset.rootChord",
        "3 Fin Set|optimization.modifier.trapezoidfinset.tipChord",
        "3 Fin Set|optimization.modifier.trapezoidfinset.sweep",
        "3 Fin Set|optimization.modifier.trapezoidfinset.height",
        "3 Fin Set|optimization.modifier.finset.cant",
        "3 Fin Set|optimization.modifier.finset.position",
        "Launch Lugs|optimization.modifier.launchlug.length",
        "Launch Lugs|optimization.modifier.launchlug.outerDiameter",
        "Launch Lugs|optimization.modifier.launchlug.thickness",
        "Launch Lugs|optimization.modifier.launchlug.position",
        "Motor Mount Tube|optimization.modifier.motormount.overhang",
        "Motor Mount Tube|optimization.modifier.motormount.delay",
        "Motor Mount Tube|optimization.modifier.internalcomponent.position",
        "Engine Block|optimization.modifier.internalcomponent.position",
        "Parachute|optimization.modifier.parachute.diameter",
        "Parachute|optimization.modifier.parachute.coefficient",
        "Parachute|optimization.modifier.rocketcomponent.overrideMass",
        "Parachute|optimization.modifier.internalcomponent.position",
        "Parachute|optimization.modifier.recoverydevice.deployDelay",
        "Parachute|optimization.modifier.recoverydevice.deployAltitude",
        "Centering Rings|optimization.modifier.internalcomponent.position",
        "Transition|optimization.modifier.transition.length",
        "Transition|optimization.modifier.transition.forediameter",
        "Transition|optimization.modifier.transition.aftdiameter",
        "Transition|optimization.modifier.transition.thickness",
        "Transition|optimization.modifier.transition.shapeparameter",
        "Aft tube|optimization.modifier.bodytube.length",
        "Aft tube|optimization.modifier.bodytube.outerDiameter",
        "Aft tube|optimization.modifier.bodytube.thickness",
        "Elliptical fins|optimization.modifier.ellipticalfinset.length",
        "Elliptical fins|optimization.modifier.ellipticalfinset.height",
        "Elliptical fins|optimization.modifier.finset.cant",
        "Elliptical fins|optimization.modifier.finset.position",
        "Freeform fins|optimization.modifier.finset.cant",
        "Freeform fins|optimization.modifier.finset.position",
        "Streamer|optimization.modifier.streamer.length",
        "Streamer|optimization.modifier.streamer.width",
        "Streamer|optimization.modifier.streamer.aspectRatio",
        "Streamer|optimization.modifier.streamer.coefficient",
        "Streamer|optimization.modifier.internalcomponent.position",
        "Streamer|optimization.modifier.recoverydevice.deployDelay",
        "Streamer|optimization.modifier.recoverydevice.deployAltitude",
        "Ballast|optimization.modifier.masscomponent.mass",
        "Ballast|optimization.modifier.rocketcomponent.overrideMass",
        "Ballast|optimization.modifier.rocketcomponent.overrideCG",
        "Ballast|optimization.modifier.internalcomponent.position",
    };
    EXPECT_EQ(describe(modifiers()), expected);
}

// DefaultSimulationModifierService.java:138-143: a value set to automatic has no modifier.
TEST_F(DefaultSimulationModifierServiceTest, LeavesOutAutomaticValues)
{
    m_estes.body->setOuterRadiusAutomatic(true);
    m_estes.nose->setFilled(true);
    const std::vector<std::string> lines = describe(modifiers());
    EXPECT_EQ(std::ranges::count(lines, "Body Tube|optimization.modifier.bodytube.outerDiameter"),
              0);
    EXPECT_EQ(std::ranges::count(lines, "Nose Cone|optimization.modifier.nosecone.thickness"), 0);
    EXPECT_EQ(std::ranges::count(lines, "Body Tube|optimization.modifier.bodytube.length"), 1);
}

// DefaultSimulationModifierService.java:309-316: the default range is [v / 2, v * 2].
TEST_F(DefaultSimulationModifierServiceTest, GivesTheDefaultRangeAroundTheCurrentValue)
{
    EXPECT_TRUE(rangeIs("Nose Cone", "optimization.modifier.nosecone.length", 0.035, 0.14));
    EXPECT_TRUE(rangeIs("Body Tube", "optimization.modifier.bodytube.outerDiameter", 0.012, 0.048));
    EXPECT_TRUE(
        rangeIs("Ballast", "optimization.modifier.rocketcomponent.overrideMass", 0.025, 0.1));
    const std::shared_ptr<SimulationModifier> altitude =
        find(modifiers(), "Parachute", "optimization.modifier.recoverydevice.deployAltitude");
    ASSERT_NE(altitude, nullptr);
    const Simulation simulation(*m_estes.rocket);
    const double     current = altitude->getCurrentSIValue(simulation).value_or(0.0);
    EXPECT_GT(current, 0.0);
    EXPECT_EQ(altitude->getMinValue(), current / 2);
    EXPECT_EQ(altitude->getMaxValue(), current * 2);
}

// OpenRocket bug 167: Java's range of a negative value is [2v, 2v] (setMaxValue(2v) pulls the
// minimum v / 2 down to it), a singular range that changes nothing; QtRocket's is [2v, v / 2].
TEST_F(DefaultSimulationModifierServiceTest, GivesANegativeValueARangeThatIsNotSingular)
{
    EXPECT_TRUE(rangeIs("3 Fin Set", "optimization.modifier.finset.cant", -0.1, -0.025));
    const std::shared_ptr<SimulationModifier> cant =
        find(modifiers(), "3 Fin Set", "optimization.modifier.finset.cant");
    ASSERT_NE(cant, nullptr);
    Simulation simulation(*m_estes.rocket);
    ASSERT_TRUE(cant->modify(simulation, 0.0).has_value());
    EXPECT_EQ(m_estes.fins->getCantAngle(), -0.1);
    ASSERT_TRUE(cant->modify(simulation, 1.0).has_value());
    EXPECT_NEAR(m_estes.fins->getCantAngle(), -0.025, 1e-15);
}

// Kept as OpenRocket has it (plan 14.4): a value of zero gives the range [0, 0].
TEST_F(DefaultSimulationModifierServiceTest, GivesAZeroValueTheRangeZeroToZero)
{
    EXPECT_TRUE(rangeIs("Elliptical fins", "optimization.modifier.finset.cant", 0.0, 0.0));
    EXPECT_TRUE(rangeIs("Freeform fins", "optimization.modifier.finset.cant", 0.01, 0.04));
}

// DefaultSimulationModifierService.java:170-171, 198-199, 213-214, 227-228, 241-242, 261-262,
// 299-300.
TEST_F(DefaultSimulationModifierServiceTest, GivesTheFixedRanges)
{
    EXPECT_TRUE(rangeIs("Ballast", "optimization.modifier.rocketcomponent.overrideCG", 0.0,
                        m_ballast->getLength()));
    EXPECT_TRUE(rangeIs("Ballast", "optimization.modifier.internalcomponent.position", 0.0, 0.1));
    EXPECT_TRUE(rangeIs("Motor Mount Tube", "optimization.modifier.motormount.delay", 0.0, 5.0));
    EXPECT_TRUE(
        rangeIs("Parachute", "optimization.modifier.recoverydevice.deployDelay", 0.0, 10.0));
    EXPECT_TRUE(rangeIs("3 Fin Set", "optimization.modifier.finset.position", 0.0, 0.2));
    EXPECT_TRUE(rangeIs("Launch Lugs", "optimization.modifier.launchlug.position", 0.0, 0.2));
    EXPECT_TRUE(rangeIs("Transition", "optimization.modifier.transition.shapeparameter", 0.0, 1.0));
}

// A conditional modifier is of the component's own class (Java: c.getClass()); the delays and the
// deployment altitude are FlightConfigurationModifiers.
TEST_F(DefaultSimulationModifierServiceTest, ConditionalModifiersAreOfTheComponentsKind)
{
    const Modifiers                           all = modifiers();
    const std::shared_ptr<SimulationModifier> overhang =
        find(all, "Motor Mount Tube", "optimization.modifier.motormount.overhang");
    ASSERT_NE(overhang, nullptr);
    EXPECT_EQ(overhang->getRelatedComponent().kind, ComponentKind::INNER_TUBE);
    EXPECT_EQ(overhang->getRelatedComponent().id, m_estes.inner->getId());
    const auto delay = std::dynamic_pointer_cast<FlightConfigurationModifier>(
        find(all, "Motor Mount Tube", "optimization.modifier.motormount.delay"));
    ASSERT_NE(delay, nullptr);
    EXPECT_EQ(delay->getParameter(), FlightConfigurationModifier::Parameter::IGNITION_DELAY);
    const auto altitude = std::dynamic_pointer_cast<FlightConfigurationModifier>(
        find(all, "Streamer", "optimization.modifier.recoverydevice.deployAltitude"));
    ASSERT_NE(altitude, nullptr);
    EXPECT_EQ(altitude->getParameter(),
              FlightConfigurationModifier::Parameter::DEPLOYMENT_ALTITUDE);
    EXPECT_EQ(altitude->getRelatedComponent().kind, ComponentKind::STREAMER);
    const std::shared_ptr<SimulationModifier> mass =
        find(all, "Parachute", "optimization.modifier.rocketcomponent.overrideMass");
    ASSERT_NE(mass, nullptr);
    EXPECT_EQ(mass->getRelatedComponent().kind, ComponentKind::PARACHUTE);
    EXPECT_EQ(mass->getUnitGroup(), UnitGroupId::MASS);
}

// The service reads the rocket and gives new modifiers on every call.
TEST_F(DefaultSimulationModifierServiceTest, LeavesTheRocketAsItWas)
{
    const QtRocket::ModId before = m_estes.rocket->getModId();
    const Modifiers       first  = modifiers();
    const Modifiers       second = modifiers();
    EXPECT_EQ(m_estes.rocket->getModId(), before);
    ASSERT_EQ(first.size(), second.size());
    EXPECT_NE(first.front().get(), second.front().get());
    EXPECT_TRUE(first.front()->equals(*second.front()));
}

// A shape without a parameter has no shape parameter modifier.
TEST_F(DefaultSimulationModifierServiceTest, LeavesOutTheShapeParameterOfAShapeWithoutOne)
{
    m_estes.nose->setShapeType(QtRocket::TransitionShape::CONICAL);
    const std::vector<std::string> lines = describe(modifiers());
    EXPECT_EQ(std::ranges::count(lines, "Nose Cone|optimization.modifier.nosecone.shapeparameter"),
              0);
}

// A motor mount that is not a mount has no motor modifiers.
TEST_F(DefaultSimulationModifierServiceTest, LeavesOutTheMotorOfATubeThatIsNoMount)
{
    m_estes.inner->setMotorMount(false);
    const std::vector<std::string> lines = describe(modifiers());
    EXPECT_EQ(
        std::ranges::count(lines, "Motor Mount Tube|optimization.modifier.motormount.overhang"), 0);
    EXPECT_EQ(std::ranges::count(lines, "Motor Mount Tube|optimization.modifier.motormount.delay"),
              0);
}

// DefaultSimulationModifierService.java:309-316 for a positive value and zero.
TEST(DefaultSimulationModifierService, DefaultRangeOfAPositiveValueOrZeroIsOpenRockets)
{
    EXPECT_EQ(defaultRangeOf(0.3), std::make_pair(0.15, 0.6));
    EXPECT_EQ(defaultRangeOf(5.0), std::make_pair(2.5, 10.0));
    EXPECT_EQ(defaultRangeOf(0.0), std::make_pair(0.0, 0.0));
}

// OpenRocket bug 167: [2v, v / 2], where OpenRocket gives [2v, 2v].
TEST(DefaultSimulationModifierService, DefaultRangeOfANegativeValueIsNotSingular)
{
    EXPECT_EQ(defaultRangeOf(-0.3), std::make_pair(-0.6, -0.15));
    EXPECT_EQ(defaultRangeOf(-5.0), std::make_pair(-10.0, -2.5));
}

// A negative value so close to zero that MathUtil::equals() takes both v / 2 and 2v for zero
// (|v| < 2.5e-9: a zero but for rounding, as -2.47e-17 of an example) keeps a singular range, as
// zero keeps [0, 0]: the tolerant setters ignore the second near-zero end, whatever their order, so
// the range is [v / 2, v / 2] (OpenRocket's: [2v, 2v]). From 2.5e-9 on, bug 167's [2v, v / 2].
TEST(DefaultSimulationModifierService, DefaultRangeOfANegativeValueWithinZerosToleranceIsSingular)
{
    EXPECT_EQ(defaultRangeOf(-1e-12), std::make_pair(-5e-13, -5e-13));
    EXPECT_EQ(defaultRangeOf(-2.47e-17), std::make_pair(-1.235e-17, -1.235e-17));
    EXPECT_EQ(defaultRangeOf(-2e-9), std::make_pair(-1e-9, -1e-9));
    EXPECT_EQ(defaultRangeOf(-2.5e-9), std::make_pair(-5e-9, -1.25e-9));
    EXPECT_EQ(defaultRangeOf(-1e-8), std::make_pair(-2e-8, -5e-9));
}

// -0.0 and NaN take OpenRocket's order: -0.0 changes nothing of the minimum 0 (MathUtil.equals())
// and becomes the maximum; NaN becomes both ends.
TEST(DefaultSimulationModifierService, DefaultRangeOfMinusZeroAndNaNIsOpenRockets)
{
    const auto [zeroMin, zeroMax] = defaultRangeOf(-0.0);
    EXPECT_EQ(zeroMin, 0.0);
    EXPECT_FALSE(std::signbit(zeroMin));
    EXPECT_EQ(zeroMax, 0.0);
    EXPECT_TRUE(std::signbit(zeroMax));
    const auto [nanMin, nanMax] = defaultRangeOf(std::numeric_limits<double>::quiet_NaN());
    EXPECT_TRUE(std::isnan(nanMin));
    EXPECT_TRUE(std::isnan(nanMax));
}

// Java: BugException "Simulation modifier threw exception".
TEST(DefaultSimulationModifierService, DefaultRangeOfAnUnreadableValueIsABug)
{
    EXPECT_THROW(static_cast<void>(defaultRangeOf(std::numeric_limits<double>::infinity())),
                 QtRocket::BugError);
}

}  // namespace
