#include "QtRocket/optimization/OptimizationPoint.h"

#include <cstdint>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"
#include "optimization/OptimizerPathTranscript.h"

// OpenRocket's Point against what the probe optimizer-paths (tools/openrocket-probes) printed of
// it: Java's hash codes (with the int arithmetic's wrap and the (int) cast's saturation), its
// tolerant equals(), its arithmetic. Every value is made of + - * / and sqrt, which round alike on
// every platform.

namespace
{

using QtRocket::OptimizationPoint;
using QtRocket::Test::sameOptimizationPoint;
using QtRocket::Test::sameOptimizerDouble;

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

struct HashCase
{
    std::vector<double> coordinates;
    std::int32_t        hash;
};

struct EqualsCase
{
    std::vector<double> a;
    std::vector<double> b;
    bool                equals;
    std::int32_t        hashA;
    std::int32_t        hashB;
};

/// The probe's HASH lines.
[[nodiscard]] std::vector<HashCase> hashCases()
{
    return {
        {.coordinates = {0.5}, .hash = 500},
        {.coordinates = {0.5, 0.5}, .hash = 19000},
        {.coordinates = {0.1}, .hash = 100},
        {.coordinates = {0.0015}, .hash = 1},
        {.coordinates = {-0.0001}, .hash = 0},
        {.coordinates = {-0.0015}, .hash = -1},
        {.coordinates = {kNaN}, .hash = 0},
        {.coordinates = {1.0E7}, .hash = 2147483647},
        {.coordinates = {-1.0E7}, .hash = -2147483647 - 1},
        {.coordinates = {kInfinity}, .hash = 2147483647},
        {.coordinates = {2.5, -3.75, 1.0E7, 0.123456}, .hash = -2025984812},
        {.coordinates = {1000.0, 1000.0, 1000.0, 1000.0}, .hash = 520392448},
        {.coordinates = {0.2, 0.4, 0.6, 0.8, 1.0, 0.3, 0.7}, .hash = 883385104},
    };
}

/// The probe's EQUALS lines.
[[nodiscard]] std::vector<EqualsCase> equalsCases()
{
    return {
        {.a = {0.1}, .b = {0.1 - 1.0E-12}, .equals = true, .hashA = 100, .hashB = 99},
        {.a = {0.3}, .b = {0.3 + 1.0E-10}, .equals = true, .hashA = 300, .hashB = 300},
        {.a = {0.3}, .b = {0.3 + 1.0E-8}, .equals = false, .hashA = 300, .hashB = 300},
        {.a = {0.0}, .b = {4.0E-9}, .equals = true, .hashA = 0, .hashB = 0},
        {.a = {4.0E-9}, .b = {0.0}, .equals = true, .hashA = 0, .hashB = 0},
        {.a = {0.0}, .b = {6.0E-9}, .equals = false, .hashA = 0, .hashB = 0},
        {.a = {6.0E-9}, .b = {0.0}, .equals = false, .hashA = 0, .hashB = 0},
        {.a = {0.0}, .b = {-0.0}, .equals = true, .hashA = 0, .hashB = 0},
        {.a = {1.0, 2.0}, .b = {1.0, 2.0 + 1.0E-9}, .equals = true, .hashA = 39000, .hashB = 39000},
        {.a = {1.0, 2.0}, .b = {1.0}, .equals = false, .hashA = 39000, .hashB = 1000},
        {.a = {kNaN}, .b = {kNaN}, .equals = false, .hashA = 0, .hashB = 0},
    };
}

[[nodiscard]] testing::AssertionResult hashesAreJavas()
{
    for (const HashCase& hashCase : hashCases())
    {
        const OptimizationPoint point(hashCase.coordinates);
        if (point.hashCode() != hashCase.hash)
        {
            return testing::AssertionFailure() << point.toString() << ": hash " << point.hashCode()
                                               << ", Java's " << hashCase.hash;
        }
    }
    return testing::AssertionSuccess();
}

[[nodiscard]] testing::AssertionResult equalsAreJavas()
{
    for (const EqualsCase& equalsCase : equalsCases())
    {
        const OptimizationPoint a(equalsCase.a);
        const OptimizationPoint b(equalsCase.b);
        if (a.equals(b) != equalsCase.equals || a.hashCode() != equalsCase.hashA ||
            b.hashCode() != equalsCase.hashB)
        {
            return testing::AssertionFailure()
                   << a.toString() << " " << b.toString() << ": equals " << a.equals(b)
                   << ", hashes " << a.hashCode() << " " << b.hashCode();
        }
    }
    return testing::AssertionSuccess();
}

}  // namespace

TEST(OptimizationPoint, HashCodeIsJavas)
{
    EXPECT_TRUE(hashesAreJavas());
}

TEST(OptimizationPoint, EqualsIsJavas)
{
    EXPECT_TRUE(equalsAreJavas());
}

// Java's equals() starts with `this == obj`, so a point equals itself even with a NaN coordinate.
TEST(OptimizationPoint, EqualsItselfWithANaNCoordinate)
{
    const OptimizationPoint point{kNaN, 0.5};
    const OptimizationPoint same{kNaN, 0.5};
    EXPECT_TRUE(point.equals(point));
    EXPECT_FALSE(point.equals(same));
}

TEST(OptimizationPoint, ComputesAsJava)
{
    const OptimizationPoint a{0.25, 0.75};
    const OptimizationPoint b{0.125, -0.5};

    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.375, 0.25}, a.add(b)));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.125, 1.25}, a.sub(b)));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.5, 1.5}, a.mul(2)));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.25, 0.5}, a.set(1, 0.5)));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.25, 0.75}, a));
    EXPECT_EQ(a.length2(), 0.625);
    EXPECT_EQ(a.length(), 0.7905694150420949);
    EXPECT_EQ((OptimizationPoint{3.0, 4.0}).length(), 5.0);
    EXPECT_EQ((OptimizationPoint{0.1, 0.2, 0.3}).length(), 0.37416573867739417);
    EXPECT_EQ((OptimizationPoint{0.1, 0.2, 0.3}).length2(), 0.14);
}

TEST(OptimizationPoint, IsFilledAndWrittenAsJava)
{
    const OptimizationPoint filled = OptimizationPoint::filled(3, 0.5);
    EXPECT_EQ(filled.dim(), 3U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.5, 0.5, 0.5}, filled));
    EXPECT_TRUE(
        sameOptimizationPoint(OptimizationPoint{0.0, 0.0}, OptimizationPoint::filled(2, 0.0)));
    EXPECT_EQ((OptimizationPoint{0.5, 1.0E-9}).toString(), "Point[0.5, 1.0E-9]");
    EXPECT_TRUE(sameOptimizerDouble((OptimizationPoint{-0.0}).get(0), -0.0));
}

// Java: IllegalArgumentException "Invalid dimensionality 0" and "Zero-dimensional point not
// allowed"; an index out of range is an ArrayIndexOutOfBoundsException.
TEST(OptimizationPoint, NeedsADimension)
{
    EXPECT_THROW(static_cast<void>(OptimizationPoint::filled(0, 0.5)), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(OptimizationPoint(std::vector<double>{})), QtRocket::BugError);
    const OptimizationPoint point{0.5};
    EXPECT_THROW(static_cast<void>(point.get(1)), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(point.set(1, 0.0)), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(point.add(OptimizationPoint{0.5, 0.5})), QtRocket::BugError);
    EXPECT_THROW(static_cast<void>(point.sub(OptimizationPoint{0.5, 0.5})), QtRocket::BugError);
}
