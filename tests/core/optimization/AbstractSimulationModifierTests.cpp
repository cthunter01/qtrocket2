#include "QtRocket/optimization/AbstractSimulationModifier.h"

#include <cmath>
#include <limits>
#include <string>
#include <utility>

#include <gtest/gtest.h>

#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"

namespace
{

using QtRocket::AbstractSimulationModifier;
using QtRocket::ComponentKind;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::Simulation;
using QtRocket::SimulationModifier;
using QtRocket::UnitGroupId;
using QtRocket::Uuid;

constexpr Uuid kComponent{0x0123456789abcdefULL, 0xfedcba9876543210ULL};
constexpr Uuid kOtherComponent{0x0123456789abcdefULL, 0xfedcba9876543211ULL};

[[nodiscard]] SimulationModifier::Texts texts(std::string name, std::string description)
{
    return SimulationModifier::Texts{.nameKey        = "key." + name,
                                     .name           = std::move(name),
                                     .descriptionKey = "key.desc",
                                     .description    = std::move(description)};
}

/// A modifier whose current value is a number of its own, or the Error of a value it cannot
/// read.
class ValueModifier : public AbstractSimulationModifier
{
public:
    explicit ValueModifier(SimulationModifier::Texts            texts,
                           SimulationModifier::RelatedComponent related =
                               {.id = kComponent, .kind = ComponentKind::BODY_TUBE},
                           UnitGroupId unitGroup = UnitGroupId::LENGTH)
      : AbstractSimulationModifier(std::move(texts), related, unitGroup)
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

    void setValue(double value) { m_value = value; }

private:
    double m_value{0.0};
};

/// Another class with the same texts.
class OtherValueModifier final : public ValueModifier
{
public:
    using ValueModifier::ValueModifier;
};

/// Counts the change events of @p modifier while it lives.
class ChangeCounter
{
public:
    explicit ChangeCounter(SimulationModifier& modifier)
      : m_connection(modifier.changed().connect([this] { ++m_count; }))
    {
    }

    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    int                                  m_count{0};
    QtRocket::Signal<>::ScopedConnection m_connection;
};

TEST(AbstractSimulationModifier, StartsWithTheRangeZeroToOne)
{
    const ValueModifier modifier(texts("Length", "Optimize the length."));
    EXPECT_EQ(modifier.getMinValue(), 0.0);
    EXPECT_EQ(modifier.getMaxValue(), 1.0);
    EXPECT_EQ(modifier.getName(), "Length");
    EXPECT_EQ(modifier.getNameKey(), "key.Length");
    EXPECT_EQ(modifier.getDescription(), "Optimize the length.");
    EXPECT_EQ(modifier.getDescriptionKey(), "key.desc");
    EXPECT_EQ(modifier.getUnitGroup(), UnitGroupId::LENGTH);
    EXPECT_EQ(modifier.getRelatedComponent().id, kComponent);
    EXPECT_EQ(modifier.getRelatedComponent().kind, ComponentKind::BODY_TUBE);
}

// AbstractSimulationModifier.java:125-147: a new minimum above the maximum raises the maximum, a
// new maximum below the minimum lowers the minimum; each change fires one event.
TEST(AbstractSimulationModifier, CouplesTheMinimumAndTheMaximum)
{
    ValueModifier       modifier(texts("Length", "d"));
    const ChangeCounter changes(modifier);
    modifier.setMinValue(3.0);
    EXPECT_EQ(modifier.getMinValue(), 3.0);
    EXPECT_EQ(modifier.getMaxValue(), 3.0);
    modifier.setMaxValue(5.0);
    EXPECT_EQ(modifier.getMinValue(), 3.0);
    EXPECT_EQ(modifier.getMaxValue(), 5.0);
    modifier.setMaxValue(-2.0);
    EXPECT_EQ(modifier.getMinValue(), -2.0);
    EXPECT_EQ(modifier.getMaxValue(), -2.0);
    EXPECT_EQ(changes.count(), 3);
}

// A value within MathUtil.equals() of the current one changes nothing and fires nothing.
TEST(AbstractSimulationModifier, IgnoresAnEqualValue)
{
    ValueModifier modifier(texts("Length", "d"));
    modifier.setMinValue(0.25);
    modifier.setMaxValue(4.0);
    const ChangeCounter changes(modifier);
    modifier.setMinValue(0.25 * (1 + 1e-9));
    modifier.setMaxValue(4.0 * (1 - 1e-9));
    EXPECT_EQ(modifier.getMinValue(), 0.25);
    EXPECT_EQ(modifier.getMaxValue(), 4.0);
    EXPECT_EQ(changes.count(), 0);
}

// OpenRocket's service sets a negative current value's range as current / 2, then current * 2:
// the maximum below the minimum pulls the minimum down to it, a singular range. That is these
// setters' behaviour, kept; OpenRocket bug 167 is the service's, which fixes it where it sets the
// range.
TEST(AbstractSimulationModifier, CollapsesARangeSetBackwards)
{
    ValueModifier modifier(texts("Position", "d"));
    modifier.setMinValue(-0.045 / 2);
    modifier.setMaxValue(-0.045 * 2);
    EXPECT_EQ(modifier.getMinValue(), -0.09);
    EXPECT_EQ(modifier.getMaxValue(), -0.09);
}

TEST(AbstractSimulationModifier, ScalesTheCurrentValue)
{
    Rocket           rocket;
    ValueModifier    modifier(texts("Length", "d"));
    const Simulation simulation(rocket);
    modifier.setMinValue(1.0);
    modifier.setMaxValue(3.0);
    modifier.setValue(2.5);
    EXPECT_EQ(modifier.getCurrentScaledValue(simulation).value_or(0.0), 0.75);
    modifier.setValue(-1.0);
    EXPECT_EQ(modifier.getCurrentScaledValue(simulation).value_or(0.0), -1.0);
    modifier.setValue(std::numeric_limits<double>::infinity());
    const Result<double> failed = modifier.getCurrentScaledValue(simulation);
    ASSERT_FALSE(failed.has_value());
    EXPECT_EQ(failed.error().message, "no value");
}

TEST(AbstractSimulationModifier, InitializesNothing)
{
    Rocket              rocket;
    Simulation          simulation(rocket);
    const ValueModifier modifier(texts("Length", "d"));
    EXPECT_TRUE(modifier.initialize(simulation).has_value());
}

// AbstractSimulationModifier.java:178-198: the same class, description, name, related object
// (RocketComponent.equals(): its class and id) and unit group; the range does not count.
TEST(AbstractSimulationModifier, EqualsTheSameModification)
{
    ValueModifier       modifier(texts("Length", "d"));
    const ValueModifier same(texts("Length", "d"));
    modifier.setMaxValue(7.0);
    EXPECT_TRUE(modifier.equals(modifier));
    EXPECT_TRUE(modifier.equals(same));
    EXPECT_TRUE(same.equals(modifier));
    EXPECT_FALSE(modifier.equals(ValueModifier(texts("Height", "d"))));
    EXPECT_FALSE(modifier.equals(ValueModifier(texts("Length", "e"))));
    EXPECT_FALSE(modifier.equals(ValueModifier(
        texts("Length", "d"), {.id = kOtherComponent, .kind = ComponentKind::BODY_TUBE})));
    EXPECT_FALSE(modifier.equals(ValueModifier(
        texts("Length", "d"), {.id = kComponent, .kind = ComponentKind::INNER_TUBE})));
    EXPECT_FALSE(modifier.equals(ValueModifier(texts("Length", "d"),
                                               {.id = kComponent, .kind = ComponentKind::BODY_TUBE},
                                               UnitGroupId::MASS)));
    EXPECT_FALSE(modifier.equals(OtherValueModifier(texts("Length", "d"))));
}

}  // namespace
