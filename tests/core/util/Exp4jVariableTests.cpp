#include "QtRocket/util/Exp4jVariable.h"

#include <cmath>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"

// The values of the port of OpenRocket's copy of exp4j: de.congrace.exp4j.Variable's three
// constructors and its getters.

namespace
{

using QtRocket::BugError;
using QtRocket::Exp4jVariable;

// Variable(name): a placeholder, NaN as a double and {NaN} as an array, without a start and step.
TEST(Exp4jVariable, MakesAPlaceholder)
{
    const Exp4jVariable variable{"Unknown"};
    EXPECT_EQ(variable.name(), "Unknown");
    EXPECT_EQ(variable.primary(), Exp4jVariable::Primary::PLACEHOLDER);
    EXPECT_TRUE(std::isnan(variable.doubleValue()));
    ASSERT_EQ(variable.arrayValue().size(), 1U);
    EXPECT_TRUE(std::isnan(variable.arrayValue()[0]));
    EXPECT_TRUE(std::isnan(variable.start()));
    EXPECT_TRUE(std::isnan(variable.step()));
}

// Variable(name, d): a double, {d} as an array, without a start and step.
TEST(Exp4jVariable, MakesADouble)
{
    const Exp4jVariable variable{"h", -2.5};
    EXPECT_EQ(variable.name(), "h");
    EXPECT_EQ(variable.primary(), Exp4jVariable::Primary::DOUBLE);
    EXPECT_EQ(variable.doubleValue(), -2.5);
    ASSERT_EQ(variable.arrayValue().size(), 1U);
    EXPECT_EQ(variable.arrayValue()[0], -2.5);
    EXPECT_TRUE(std::isnan(variable.start()));
    EXPECT_TRUE(std::isnan(variable.step()));
}

// Variable(name, d[]) and Variable(name, d[], start, step): an array, its first value as a
// double.
TEST(Exp4jVariable, MakesAnArray)
{
    const Exp4jVariable range = Exp4jVariable::array("$0", {3.0, 4.0, 5.0}, 0.5, 0.05);
    EXPECT_EQ(range.name(), "$0");
    EXPECT_EQ(range.primary(), Exp4jVariable::Primary::ARRAY);
    EXPECT_EQ(range.doubleValue(), 3.0);
    EXPECT_EQ(std::vector<double>(range.arrayValue().begin(), range.arrayValue().end()),
              (std::vector<double>{3.0, 4.0, 5.0}));
    EXPECT_EQ(range.start(), 0.5);
    EXPECT_EQ(range.step(), 0.05);

    const Exp4jVariable plain = Exp4jVariable::array("r", {7.0});
    EXPECT_EQ(plain.primary(), Exp4jVariable::Primary::ARRAY);
    EXPECT_EQ(plain.doubleValue(), 7.0);
    EXPECT_TRUE(std::isnan(plain.start()));
    EXPECT_TRUE(std::isnan(plain.step()));
}

// An empty array is a programmer error, where Java's d[0] throws.
TEST(Exp4jVariable, RefusesAnEmptyArray)
{
    EXPECT_THROW(static_cast<void>(Exp4jVariable::array("r", {})), BugError);
}

// Copies share an array's values, which outlive the original.
TEST(Exp4jVariable, CopiesShareTheirValues)
{
    auto original = std::make_unique<Exp4jVariable>(Exp4jVariable::array("r", {1.0, 2.0}));
    const Exp4jVariable copy = *original;
    EXPECT_EQ(copy.arrayValue().data(), original->arrayValue().data());
    original.reset();
    EXPECT_EQ(copy.arrayValue()[1], 2.0);
    Exp4jVariable       moved  = copy;
    const Exp4jVariable target = std::move(moved);
    EXPECT_EQ(target.arrayValue().size(), 2U);
}

}  // namespace
