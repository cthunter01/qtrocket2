#include "QtRocket/optimization/GenericModifier.h"

#include <gtest/gtest.h>

#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace
{

using QtRocket::GenericModifier;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::Simulation;
using QtRocket::SimulationModifier;
using QtRocket::UnitGroupId;
using QtRocket::MathUtil::kEpsilon;

/// TestGenericModifier.TestValue: the object the modifier modifies.
struct TestValue
{
    double d{0.0};
};

/// TestGenericModifier's anonymous GenericModifier: the modified object is a TestValue, whose
/// getValue()/setValue() Java finds by reflection; getModifiedObject() asserts that the simulation
/// is the test's.
class TestModifier final : public GenericModifier
{
public:
    TestModifier(TestValue& value, const Simulation& simulation, double multiplier)
      : GenericModifier(
            SimulationModifier::Texts{.nameKey        = "test.modifier",
                                      .name           = "Test modifier",
                                      .descriptionKey = "test.modifier.desc",
                                      .description    = "Description"},
            SimulationModifier::RelatedComponent{.id   = QtRocket::Uuid::random(),
                                                 .kind = QtRocket::ComponentKind::ROCKET},
            UnitGroupId::NONE, multiplier),
        m_value(&value),
        m_simulation(&simulation)
    {
    }

protected:
    [[nodiscard]] Result<double> readValue(const Simulation& simulation) const override
    {
        EXPECT_EQ(&simulation, m_simulation);
        return m_value->d;
    }

    [[nodiscard]] Result<void> writeValue(Simulation& simulation, double value) const override
    {
        EXPECT_EQ(&simulation, m_simulation);
        m_value->d = value;
        return {};
    }

private:
    TestValue*        m_value;
    const Simulation* m_simulation;
};

/// TestGenericModifier.setup(): a modifier with the multiplier 2.0 and the range 0.5 ... 5.5.
class GenericModifierTest : public testing::Test
{
protected:
    GenericModifierTest()
    {
        m_gm.setMinValue(0.5);
        m_gm.setMaxValue(5.5);
    }

    [[nodiscard]] double currentValue() const { return m_gm.getCurrentSIValue(m_sim).value(); }
    [[nodiscard]] double currentScaledValue() const
    {
        return m_gm.getCurrentScaledValue(m_sim).value();
    }
    void modify(double scaledValue) { ASSERT_TRUE(m_gm.modify(m_sim, scaledValue).has_value()); }

    TestValue    m_value;
    Rocket       m_rocket;
    Simulation   m_sim{m_rocket};
    TestModifier m_gm{m_value, m_sim, 2.0};
};

// Port of TestGenericModifier.testGetCurrentValue.
TEST_F(GenericModifierTest, GetCurrentValue)
{
    m_value.d = 1.0;
    EXPECT_NEAR(2.0, currentValue(), kEpsilon);
    m_value.d = 2.0;
    EXPECT_NEAR(4.0, currentValue(), kEpsilon);
}

// Port of TestGenericModifier.testGetCurrentScaledValue.
TEST_F(GenericModifierTest, GetCurrentScaledValue)
{
    m_value.d = 0.0;
    EXPECT_NEAR(-0.1, currentScaledValue(), kEpsilon);
    m_value.d = 1.0;
    EXPECT_NEAR(0.3, currentScaledValue(), kEpsilon);
    m_value.d = 2.0;
    EXPECT_NEAR(0.7, currentScaledValue(), kEpsilon);
    m_value.d = 3.0;
    EXPECT_NEAR(1.1, currentScaledValue(), kEpsilon);
}

// Port of TestGenericModifier.testModify.
TEST_F(GenericModifierTest, Modify)
{
    m_value.d = 0.0;
    modify(-0.5);
    EXPECT_NEAR(-1.0, m_value.d, kEpsilon);

    modify(0.0);
    EXPECT_NEAR(0.25, m_value.d, kEpsilon);

    modify(0.5);
    EXPECT_NEAR(1.5, m_value.d, kEpsilon);

    modify(1.0);
    EXPECT_NEAR(2.75, m_value.d, kEpsilon);

    modify(1.5);
    EXPECT_NEAR(4.0, m_value.d, kEpsilon);
}

// Port of TestGenericModifier.testSingularRange.
TEST_F(GenericModifierTest, SingularRange)
{
    m_gm.setMinValue(1.0);
    m_gm.setMaxValue(1.0);
    m_value.d = 0.25;
    EXPECT_NEAR(0.0, currentScaledValue(), kEpsilon);
    m_value.d = 0.5;
    EXPECT_NEAR(0.5, currentScaledValue(), kEpsilon);
    m_value.d = 0.50001;
    EXPECT_NEAR(1.0, currentScaledValue(), kEpsilon);
}

// A singular range makes every scaled value its minimum (MathUtil.map() of a singular
// destination): the modifier changes nothing (OpenRocket's [0, 0] range of a current value of 0).
TEST_F(GenericModifierTest, SingularRangeModifiesToItsMinimum)
{
    m_gm.setMinValue(1.0);
    m_gm.setMaxValue(1.0);
    modify(0.0);
    EXPECT_EQ(m_value.d, 0.5);
    modify(0.9);
    EXPECT_EQ(m_value.d, 0.5);
}

TEST_F(GenericModifierTest, KeepsItsMultiplier)
{
    EXPECT_EQ(m_gm.getMultiplier(), 2.0);
}

// GenericModifier.java:273-275: a multiplier of zero (within MathUtil.equals()) is refused.
TEST(GenericModifier, RefusesAMultiplierOfZero)
{
    TestValue        value;
    Rocket           rocket;
    const Simulation simulation(rocket);
    EXPECT_THROW(TestModifier(value, simulation, 0.0), QtRocket::BugError);
    EXPECT_THROW(TestModifier(value, simulation, 1e-12), QtRocket::BugError);
    EXPECT_NO_THROW(TestModifier(value, simulation, -1.0));
}

}  // namespace
