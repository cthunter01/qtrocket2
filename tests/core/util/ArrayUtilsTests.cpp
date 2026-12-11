#include "QtRocket/util/ArrayUtils.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

// The first tests port OpenRocket's ArrayUtilsTest: 14 of its 22 tests. The other 8 test copyOf()
// and copyOfRange(), which are not ported (ArrayUtils.h): testCopyOfRange_NullArg,
// testCopyOfRange_StartTooBig, testCopyOfRange_StartTooSmall, testCopyOfRange_IllegalRange,
// testCopyOfRange, testCopyOfRange_ZeroSize, testCopyOfRangeForPrimitiveDoubles and
// testCopyOfRangeForPrimitiveBytes. The rest pin what the probe array-utils
// (tools/openrocket-probes) printed of OpenRocket's ArrayUtils, bit for bit: every result is made
// of + - * / and sqrt, which round alike on every platform.

namespace
{

namespace ArrayUtils = QtRocket::ArrayUtils;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

/// Java's assertEquals(double, double, 0.0) apart from the zeros: the same bits, or both NaN.
[[nodiscard]] bool sameJavaDouble(double expected, double actual)
{
    return std::bit_cast<std::uint64_t>(expected) == std::bit_cast<std::uint64_t>(actual) ||
           (std::isnan(expected) && std::isnan(actual));
}

/// The values of ArrayUtilsTest.testRange4's loop: d from 0.0 while below @p end, d += 0.5.
[[nodiscard]] std::vector<double> javaHalfSteps(double end)
{
    std::vector<double> values;
    double              d = 0.0;
    while (d < end)
    {
        values.push_back(d);
        d += 0.5;
    }
    return values;
}

/// ArrayUtilsTest.testRangeProducesMonotonicSequence's check: every sample at least @p minimum
/// above the one before it.
[[nodiscard]] testing::AssertionResult stepsAtLeast(std::span<const double> samples, double minimum)
{
    for (std::size_t i = 1; i < samples.size(); i++)
    {
        if (!(samples[i] - samples[i - 1] >= minimum))
        {
            return testing::AssertionFailure() << "samples " << (i - 1) << " and " << i << " are "
                                               << samples[i - 1] << " and " << samples[i];
        }
    }
    return testing::AssertionSuccess();
}

/// Whether the first of @p samples is -0.0.
[[nodiscard]] bool startsWithNegativeZero(std::span<const double> samples)
{
    return !samples.empty() && sameJavaDouble(-0.0, samples.front());
}

// ---- Ported from ArrayUtilsTest.java ----

// Port of ArrayUtilsTest.testRante0 (sic).
TEST(ArrayUtils, Range0)
{
    const std::vector<double> ary = ArrayUtils::range(0.0, 0.0, 1.0);
    EXPECT_EQ(1U, ary.size());
    EXPECT_EQ((std::vector<double>{0.0}), ary);
}

// Port of ArrayUtilsTest.testRange1.
TEST(ArrayUtils, Range1)
{
    const std::vector<double> ary = ArrayUtils::range(0.0, 0.5, 1.0);
    EXPECT_EQ(1U, ary.size());
    EXPECT_EQ((std::vector<double>{0.0}), ary);
}

// Port of ArrayUtilsTest.testRange2.
TEST(ArrayUtils, Range2)
{
    const std::vector<double> ary = ArrayUtils::range(0.0, 1.0, 0.5);
    EXPECT_EQ(3U, ary.size());
    EXPECT_EQ((std::vector<double>{0.0, 0.5, 1.0}), ary);
}

// Port of ArrayUtilsTest.testRange3.
TEST(ArrayUtils, Range3)
{
    const std::vector<double> ary = ArrayUtils::range(0.0, 1.0, 0.4);
    EXPECT_EQ(3U, ary.size());
    EXPECT_EQ((std::vector<double>{0.0, 0.4, 0.8}), ary);
}

// Port of ArrayUtilsTest.testRange4: Java compares each sample with its loop's d and then the
// loop's count with the length; here the loop's values are gathered first.
TEST(ArrayUtils, Range4)
{
    const std::vector<double> ary = ArrayUtils::range(0.0, 10.0, 0.5);
    EXPECT_EQ(21U, ary.size());
    EXPECT_EQ(javaHalfSteps(10.2), ary);
}

// Port of ArrayUtilsTest.testMeanVarianceDerivedStatistics.
TEST(ArrayUtils, MeanVarianceDerivedStatistics)
{
    const std::vector<double> values{1.0, 2.0, 3.0, 4.0};

    EXPECT_NEAR(2.5, ArrayUtils::mean(values), 1.0e-12);
    EXPECT_EQ(4.0, ArrayUtils::max(values));
    EXPECT_EQ(1.0, ArrayUtils::min(values));
    EXPECT_NEAR(1.25, ArrayUtils::variance(values), 1.0e-12);
    EXPECT_NEAR(std::sqrt(1.25), ArrayUtils::stdev(values), 1.0e-12);
    EXPECT_NEAR(std::sqrt((2.5 * 2.5) + 1.25), ArrayUtils::rms(values), 1.0e-12);
}

// Port of ArrayUtilsTest.testTrapzMatchesExpectedArea.
TEST(ArrayUtils, TrapzMatchesExpectedArea)
{
    const std::vector<double> samples{0.0, 1.0, 2.0, 3.0};

    EXPECT_EQ(0.0, ArrayUtils::trapz(samples, 0.0));
    EXPECT_NEAR(4.5, ArrayUtils::trapz(samples, 1.0), 1.0e-12);
}

// Port of ArrayUtilsTest.testTrapzSkipsNaNSegments.
TEST(ArrayUtils, TrapzSkipsNaNSegments)
{
    const std::vector<double> samples{0.0, kNaN, 2.0};

    EXPECT_EQ(0.0, ArrayUtils::trapz(samples, 1.0));
}

// Port of ArrayUtilsTest.testTrapzWithDegenerateInputsReturnsZero.
TEST(ArrayUtils, TrapzWithDegenerateInputsReturnsZero)
{
    EXPECT_EQ(0.0, ArrayUtils::trapz(std::vector<double>{1.0}, 1.0));
    EXPECT_EQ(0.0, ArrayUtils::trapz(std::vector<double>{1.0, 2.0}, -1.0));
}

// Port of ArrayUtilsTest.testTnear. Java comments out two more cases, which expect 10.0 for 9.9
// and 20.0 for 100: the range of one sample gives 0.0 for them too (TnearOfJavasValues).
TEST(ArrayUtils, Tnear)
{
    const std::vector<double> range   = ArrayUtils::range(0.0, 10.0, 20.0);
    double                    nearest = ArrayUtils::tnear(range, 3.1, 0.0, 2.0);
    EXPECT_EQ(0.0, nearest);

    nearest = ArrayUtils::tnear(range, -1.0, 0.0, 2.0);
    EXPECT_EQ(0.0, nearest);
}

// Port of ArrayUtilsTest.testRangeWithDegenerateInputsReturnsEmpty.
TEST(ArrayUtils, RangeWithDegenerateInputsReturnsEmpty)
{
    // stop before start would previously compute a negative array size
    EXPECT_EQ(0U, ArrayUtils::range(5.0, 0.0, 0.05).size());
    EXPECT_EQ(0U, ArrayUtils::range(1.0e9, 5.0, 0.05).size());
    EXPECT_EQ(0U, ArrayUtils::range(0.0, 10.0, 0.0).size());
    EXPECT_EQ(0U, ArrayUtils::range(0.0, 10.0, -1.0).size());
    EXPECT_EQ(0U, ArrayUtils::range(kNaN, 10.0, 1.0).size());
    EXPECT_EQ(0U, ArrayUtils::range(0.0, kNaN, 1.0).size());
}

// Port of ArrayUtilsTest.testStatisticsIgnoreNaNValues.
TEST(ArrayUtils, StatisticsIgnoreNaNValues)
{
    const std::vector<double> values{1.0, kNaN, 3.0};

    EXPECT_NEAR(2.0, ArrayUtils::mean(values), 1.0e-12);
    EXPECT_NEAR(1.0, ArrayUtils::variance(values), 1.0e-12);
}

// Port of ArrayUtilsTest.testStatisticsOfEmptyArray.
TEST(ArrayUtils, StatisticsOfEmptyArray)
{
    const std::vector<double> empty;

    EXPECT_TRUE(std::isnan(ArrayUtils::mean(empty)));
    EXPECT_TRUE(std::isnan(ArrayUtils::max(empty)));
    EXPECT_TRUE(std::isnan(ArrayUtils::min(empty)));
    EXPECT_TRUE(std::isnan(ArrayUtils::variance(empty)));
}

// Port of ArrayUtilsTest.testRangeProducesMonotonicSequence.
TEST(ArrayUtils, RangeProducesMonotonicSequence)
{
    const std::vector<double> ary = ArrayUtils::range(-1.0, 1.0, 0.25);
    EXPECT_TRUE(stepsAtLeast(ary, 0.25 - 1.0e-12));
}

// ---- The probe array-utils' values ----

// RANGE: each sample is the one before it plus the step (Java's x = x + step), so the samples
// carry the rounding of every addition, and there are floor((stop - start) / step) + 1 of them
// ((0.3 - 0.0) / 0.1 is 2.9999999999999996: 0.3 is no sample).
TEST(ArrayUtils, RangeAddsTheStepToThePreviousSample)
{
    EXPECT_EQ(ArrayUtils::range(0.0, 1.0, 0.1),
              (std::vector<double>{0.0, 0.1, 0.2, 0.30000000000000004, 0.4, 0.5, 0.6, 0.7,
                                   0.7999999999999999, 0.8999999999999999, 0.9999999999999999}));
    EXPECT_EQ(ArrayUtils::range(0.1, 0.7, 0.1),
              (std::vector<double>{0.1, 0.2, 0.30000000000000004, 0.4, 0.5, 0.6}));
    EXPECT_EQ(ArrayUtils::range(0.0, 0.3, 0.1), (std::vector<double>{0.0, 0.1, 0.2}));
    EXPECT_EQ(ArrayUtils::range(1.0, 2.0, 0.05), (std::vector<double>{1.0,
                                                                      1.05,
                                                                      1.1,
                                                                      1.1500000000000001,
                                                                      1.2000000000000002,
                                                                      1.2500000000000002,
                                                                      1.3000000000000003,
                                                                      1.3500000000000003,
                                                                      1.4000000000000004,
                                                                      1.4500000000000004,
                                                                      1.5000000000000004,
                                                                      1.5500000000000005,
                                                                      1.6000000000000005,
                                                                      1.6500000000000006,
                                                                      1.7000000000000006,
                                                                      1.7500000000000007,
                                                                      1.8000000000000007,
                                                                      1.8500000000000008,
                                                                      1.9000000000000008,
                                                                      1.9500000000000008,
                                                                      2.000000000000001}));
    EXPECT_EQ(ArrayUtils::range(1.0e16, 1.0e16 + 2.0, 1.0),
              (std::vector<double>{1.0e16, 1.0e16, 1.0e16}));
    EXPECT_EQ(ArrayUtils::range(-1.0, 1.0, 0.25),
              (std::vector<double>{-1.0, -0.75, -0.5, -0.25, 0.0, 0.25, 0.5, 0.75, 1.0}));
    EXPECT_EQ(ArrayUtils::range(0.0, 0.0, 0.05), (std::vector<double>{0.0}));
}

// RANGE: a start of -0.0 is the first sample as it is.
TEST(ArrayUtils, RangeStartsAtTheStartAsItIs)
{
    const std::vector<double> samples = ArrayUtils::range(-0.0, 1.0, 0.5);
    EXPECT_EQ(samples, (std::vector<double>{0.0, 0.5, 1.0}));
    EXPECT_TRUE(startsWithNegativeZero(samples));
}

// RANGE: a NaN or infinite step, infinite bounds and a step far above the span.
TEST(ArrayUtils, RangeOfInfiniteOrNaNArguments)
{
    EXPECT_TRUE(ArrayUtils::range(0.0, 10.0, kNaN).empty());
    EXPECT_EQ(ArrayUtils::range(0.0, 10.0, kInf), (std::vector<double>{0.0}));
    EXPECT_TRUE(ArrayUtils::range(kInf, kInf, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(-kInf, -kInf, 1.0).empty());
    EXPECT_EQ(ArrayUtils::range(0.0, 1.0e-300, 1.0e300), (std::vector<double>{0.0}));
}

// QtRocket's bound (ArrayUtils.h, kMaxRangeSize; a deviation). Java makes 16777216 samples of the
// first range and 16777217 of the second; for every other range here its (int) cast of the count
// asks for more than its heap (OutOfMemoryError: "Java heap space" for 10^9 samples at -Xmx2g)
// or saturates at 2^31 - 1, which the JVM refuses ("Requested array size exceeds VM limit"),
// where a C++ cast would be undefined (UBSan reports it). QtRocket gives no samples above the
// bound.
TEST(ArrayUtils, RangeGivesNoSamplesAboveItsBound)
{
    EXPECT_EQ(ArrayUtils::kMaxRangeSize, 16777216U);
    EXPECT_EQ(ArrayUtils::rangeSize(0.0, 16777215.0, 1.0), ArrayUtils::kMaxRangeSize);
    EXPECT_EQ(ArrayUtils::rangeSize(0.0, 16777216.0, 1.0), 0U);
    EXPECT_TRUE(ArrayUtils::range(0.0, 16777216.0, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(0.0, 1.0e9, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(0.0, 3.0e9, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(0.0, kInf, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(-kInf, 0.0, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(0.0, 1.0e300, 1.0e-300).empty());
    EXPECT_TRUE(ArrayUtils::range(-1.0e308, 1.0e308, 1.0).empty());
    EXPECT_TRUE(ArrayUtils::range(0.0, 10.0, std::numeric_limits<double>::denorm_min()).empty());
}

/// The arguments of a range.
struct RangeArguments
{
    double start;
    double stop;
    double step;
};

/// Whether rangeSize() counts what range() gives for @p arguments.
[[nodiscard]] testing::AssertionResult rangeSizeCountsRange(const RangeArguments& arguments)
{
    const std::size_t size = ArrayUtils::rangeSize(arguments.start, arguments.stop, arguments.step);
    const std::size_t made =
        ArrayUtils::range(arguments.start, arguments.stop, arguments.step).size();
    if (size != made)
    {
        return testing::AssertionFailure()
               << "range(" << arguments.start << ", " << arguments.stop << ", " << arguments.step
               << "): " << made << " samples, rangeSize() " << size;
    }
    return testing::AssertionSuccess();
}

// rangeSize() is range()'s count without the samples.
TEST(ArrayUtils, RangeSizeCountsTheSamplesOfRange)
{
    constexpr std::array<RangeArguments, 12> kCases{{
        {.start = 0.0, .stop = 0.0, .step = 1.0},
        {.start = 0.0, .stop = 10.0, .step = 0.5},
        {.start = 0.0, .stop = 1.0, .step = 0.1},
        {.start = 0.0, .stop = 0.3, .step = 0.1},
        {.start = 1.0, .stop = 2.0, .step = 0.05},
        {.start = 5.0, .stop = 0.0, .step = 0.05},
        {.start = 0.0, .stop = 10.0, .step = 0.0},
        {.start = 0.0, .stop = 10.0, .step = -1.0},
        {.start = kNaN, .stop = 10.0, .step = 1.0},
        {.start = 0.0, .stop = 10.0, .step = kInf},
        {.start = kInf, .stop = kInf, .step = 1.0},
        {.start = 0.0, .stop = kInf, .step = 1.0},
    }};
    for (const RangeArguments& arguments : kCases)
    {
        EXPECT_TRUE(rangeSizeCountsRange(arguments));
    }
}

/// A STATS line of the probe: an array and its statistics.
struct StatisticsCase
{
    std::vector<double> values;
    double              mean;
    double              max;
    double              min;
    double              variance;
    double              stdev;
    double              rms;
};

/// The probe's STATS lines.
[[nodiscard]] std::vector<StatisticsCase> probeStatistics()
{
    return {
        {.values   = {1.0, 2.0, 3.0, 4.0},
         .mean     = 2.5,
         .max      = 4.0,
         .min      = 1.0,
         .variance = 1.25,
         .stdev    = 1.118033988749895,
         .rms      = 2.7386127875258306},
        {.values   = {1.0, kNaN, 3.0},
         .mean     = 2.0,
         .max      = kNaN,
         .min      = kNaN,
         .variance = 1.0,
         .stdev    = 1.0,
         .rms      = 2.23606797749979},
        {.values   = {},
         .mean     = kNaN,
         .max      = kNaN,
         .min      = kNaN,
         .variance = kNaN,
         .stdev    = kNaN,
         .rms      = kNaN},
        {.values   = {kNaN},
         .mean     = kNaN,
         .max      = kNaN,
         .min      = kNaN,
         .variance = kNaN,
         .stdev    = kNaN,
         .rms      = kNaN},
        {.values   = {kNaN, kNaN},
         .mean     = kNaN,
         .max      = kNaN,
         .min      = kNaN,
         .variance = kNaN,
         .stdev    = kNaN,
         .rms      = kNaN},
        {.values   = {kNaN, 1.0, 2.0},
         .mean     = 1.5,
         .max      = kNaN,
         .min      = kNaN,
         .variance = 0.25,
         .stdev    = 0.5,
         .rms      = 1.5811388300841898},
        {.values   = {1.0, kNaN, 2.0},
         .mean     = 1.5,
         .max      = kNaN,
         .min      = kNaN,
         .variance = 0.25,
         .stdev    = 0.5,
         .rms      = 1.5811388300841898},
        {.values   = {1.0, 2.0, kNaN},
         .mean     = 1.5,
         .max      = kNaN,
         .min      = kNaN,
         .variance = 0.25,
         .stdev    = 0.5,
         .rms      = 1.5811388300841898},
        {.values   = {0.1, 0.2, 0.3},
         .mean     = 0.20000000000000004,
         .max      = 0.3,
         .min      = 0.1,
         .variance = 0.006666666666666665,
         .stdev    = 0.0816496580927726,
         .rms      = 0.21602468994692872},
        {.values   = {0.3, 0.2, 0.1},
         .mean     = 0.19999999999999998,
         .max      = 0.3,
         .min      = 0.1,
         .variance = 0.006666666666666665,
         .stdev    = 0.0816496580927726,
         .rms      = 0.21602468994692867},
        {.values   = {1.0e16, 1.0, -1.0e16},
         .mean     = 0.0,
         .max      = 1.0e16,
         .min      = -1.0e16,
         .variance = 6.666666666666667e31,
         .stdev    = 8.16496580927726e15,
         .rms      = 8.16496580927726e15},
        {.values   = {0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35},
         .mean     = 0.19999999999999998,
         .max      = 0.35,
         .min      = 0.05,
         .variance = 0.009999999999999998,
         .stdev    = 0.09999999999999999,
         .rms      = 0.22360679774997894},
        {.values   = {3.0, -1.5, 7.25, 2.0, -0.5},
         .mean     = 2.05,
         .max      = 7.25,
         .min      = -1.5,
         .variance = 9.41,
         .stdev    = 3.0675723300355937,
         .rms      = 3.689512162874653},
        {.values   = {-0.0, 0.0},
         .mean     = 0.0,
         .max      = 0.0,
         .min      = -0.0,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = 0.0},
        {.values   = {0.0, -0.0},
         .mean     = 0.0,
         .max      = 0.0,
         .min      = -0.0,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = 0.0},
        {.values   = {-0.0},
         .mean     = 0.0,
         .max      = -0.0,
         .min      = -0.0,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = 0.0},
        {.values   = {-0.0, -0.0},
         .mean     = 0.0,
         .max      = -0.0,
         .min      = -0.0,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = 0.0},
        {.values   = {2.5},
         .mean     = 2.5,
         .max      = 2.5,
         .min      = 2.5,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = 2.5},
        {.values   = {kInf, -kInf},
         .mean     = kNaN,
         .max      = kInf,
         .min      = -kInf,
         .variance = kNaN,
         .stdev    = kNaN,
         .rms      = kNaN},
        {.values   = {kInf, 1.0},
         .mean     = kInf,
         .max      = kInf,
         .min      = 1.0,
         .variance = kNaN,
         .stdev    = kNaN,
         .rms      = kNaN},
        {.values   = {1.0e308, 1.0e308},
         .mean     = kInf,
         .max      = 1.0e308,
         .min      = 1.0e308,
         .variance = kInf,
         .stdev    = kInf,
         .rms      = kInf},
        {.values   = {1.0e200, 1.0e200},
         .mean     = 1.0e200,
         .max      = 1.0e200,
         .min      = 1.0e200,
         .variance = 0.0,
         .stdev    = 0.0,
         .rms      = kInf},
    };
}

/// Whether the value @p name of the case @p index is Java's.
[[nodiscard]] testing::AssertionResult javaValueIs(std::size_t index, std::string_view name,
                                                   double expected, double actual)
{
    if (!sameJavaDouble(expected, actual))
    {
        return testing::AssertionFailure()
               << "case " << index << ": " << name << " is " << actual << ", Java's " << expected;
    }
    return testing::AssertionSuccess();
}

/// One statistic of a STATS line: its name, Java's value and QtRocket's.
struct Statistic
{
    std::string_view name;
    double           expected;
    double           actual;
};

/// Whether the six statistics of the STATS line @p c, the case @p index, are Java's.
[[nodiscard]] testing::AssertionResult statisticsAreJavas(std::size_t           index,
                                                          const StatisticsCase& c)
{
    const std::span<const double>  values{c.values};
    const std::array<Statistic, 6> statistics{{
        {.name = "mean", .expected = c.mean, .actual = ArrayUtils::mean(values)},
        {.name = "max", .expected = c.max, .actual = ArrayUtils::max(values)},
        {.name = "min", .expected = c.min, .actual = ArrayUtils::min(values)},
        {.name = "variance", .expected = c.variance, .actual = ArrayUtils::variance(values)},
        {.name = "stdev", .expected = c.stdev, .actual = ArrayUtils::stdev(values)},
        {.name = "rms", .expected = c.rms, .actual = ArrayUtils::rms(values)},
    }};
    for (const Statistic& statistic : statistics)
    {
        if (!sameJavaDouble(statistic.expected, statistic.actual))
        {
            return javaValueIs(index, statistic.name, statistic.expected, statistic.actual);
        }
    }
    return testing::AssertionSuccess();
}

/// Checks the six statistics of every STATS line of the probe.
void expectProbeStatistics()
{
    std::size_t i = 0;
    for (const StatisticsCase& c : probeStatistics())
    {
        EXPECT_TRUE(statisticsAreJavas(i, c));
        i++;
    }
}

// STATS: mean() and variance() skip NaN, max() and min() give NaN for any NaN; the sums run from
// the first value to the last (0.1, 0.2, 0.3 and 0.3, 0.2, 0.1 have different means); the sum
// starts from +0.0; signed zeros, infinities and overflow.
TEST(ArrayUtils, StatisticsOfJavasValues)
{
    expectProbeStatistics();
}

/// A TRAPZ line of the probe.
struct TrapzCase
{
    std::vector<double> y;
    double              dt;
    double              trapz;
};

/// Checks every TRAPZ line of the probe.
void expectProbeTrapz()
{
    const std::vector<TrapzCase> cases{
        {.y = {0.0, 1.0, 2.0, 3.0}, .dt = 0.0, .trapz = 0.0},
        {.y = {0.0, 1.0, 2.0, 3.0}, .dt = 1.0, .trapz = 4.5},
        {.y = {0.0, kNaN, 2.0}, .dt = 1.0, .trapz = 0.0},
        {.y = {1.0}, .dt = 1.0, .trapz = 0.0},
        {.y = {1.0, 2.0}, .dt = -1.0, .trapz = 0.0},
        {.y = {}, .dt = 1.0, .trapz = 0.0},
        {.y = {1.0, 2.0}, .dt = kNaN, .trapz = kNaN},
        {.y = {1.0, 2.0, 3.0}, .dt = kInf, .trapz = kInf},
        {.y = {1.0, 2.0}, .dt = -0.0, .trapz = 0.0},
        {.y = {0.1, 0.2, 0.3, 0.4}, .dt = 0.05, .trapz = 0.037500000000000006},
        {.y = {0.3, 0.2, 0.1, 0.7}, .dt = 0.01, .trapz = 0.008},
        {.y = {kInf, -kInf, 1.0}, .dt = 1.0, .trapz = -kInf},
        {.y = {kNaN, kNaN}, .dt = 1.0, .trapz = 0.0},
        {.y = {1.0e308, 1.0e308}, .dt = 0.1, .trapz = kInf},
        {.y = {std::numeric_limits<double>::denorm_min(), 0.0}, .dt = 4.0, .trapz = 0.0},
    };
    std::size_t i = 0;
    for (const TrapzCase& c : cases)
    {
        EXPECT_TRUE(javaValueIs(i, "trapz", c.trapz, ArrayUtils::trapz(c.y, c.dt)));
        i++;
    }
}

// TRAPZ: (sum * 0.5) * dt of the sums of neighbours that are not NaN, in that order (half the
// smallest subnormal is zero before dt multiplies it); zero for fewer than two samples or a step
// that is not above zero (-0.0 included), NaN for a NaN step.
TEST(ArrayUtils, TrapzOfJavasValues)
{
    expectProbeTrapz();
}

/// A TNEAR line of the probe.
struct TnearCase
{
    std::vector<double> samples;
    double              target;
    double              start;
    double              step;
    double              tnear;
};

/// Checks every TNEAR line of the probe.
void expectProbeTnear()
{
    const std::vector<TnearCase> cases{
        {.samples = {0.0}, .target = 3.1, .start = 0.0, .step = 2.0, .tnear = 0.0},
        {.samples = {0.0}, .target = -1.0, .start = 0.0, .step = 2.0, .tnear = 0.0},
        {.samples = {0.0}, .target = 9.9, .start = 0.0, .step = 2.0, .tnear = 0.0},
        {.samples = {0.0}, .target = 100.0, .start = 0.0, .step = 2.0, .tnear = 0.0},
        {.samples = {1.0, 5.0, 3.0, 5.0}, .target = 5.0, .start = 0.0, .step = 1.0, .tnear = 1.0},
        {.samples = {4.0, 3.0, 2.0}, .target = 2.4, .start = 1.0, .step = 0.5, .tnear = 2.0},
        {.samples = {1.0, 3.0}, .target = 2.0, .start = 0.0, .step = 1.0, .tnear = 0.0},
        {.samples = {kNaN, 2.0}, .target = 2.0, .start = 0.0, .step = 1.0, .tnear = 1.0},
        {.samples = {1.0, 2.0}, .target = kNaN, .start = 0.5, .step = 1.0, .tnear = 0.5},
        {.samples = {}, .target = 1.0, .start = 0.5, .step = 1.0, .tnear = 0.5},
        {.samples = {1.0, 2.0}, .target = 2.0, .start = 0.0, .step = kNaN, .tnear = kNaN},
        {.samples = {}, .target = 1.0, .start = 0.0, .step = kInf, .tnear = kNaN},
        {.samples = {1.0, 2.0}, .target = kInf, .start = 3.0, .step = 1.0, .tnear = 3.0},
        {.samples = {0.1, 0.2, 0.30000000000000004},
         .target  = 0.3,
         .start   = 0.1,
         .step    = 0.1,
         .tnear   = 0.30000000000000004},
        {.samples = {5.0, 6.0, 7.0}, .target = 7.0, .start = -0.0, .step = 0.25, .tnear = 0.5},
    };
    std::size_t i = 0;
    for (const TnearCase& c : cases)
    {
        EXPECT_TRUE(javaValueIs(i, "tnear", c.tnear,
                                ArrayUtils::tnear(c.samples, c.target, c.start, c.step)));
        i++;
    }
}

// TNEAR: start + i * step of the first nearest sample; i = 0 without a finite distance; the
// range of one sample of ArrayUtilsTest.testTnear gives 0.0 for 9.9 and 100 too.
TEST(ArrayUtils, TnearOfJavasValues)
{
    expectProbeTnear();
}

}  // namespace
