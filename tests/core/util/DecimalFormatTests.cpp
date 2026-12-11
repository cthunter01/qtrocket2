#include "QtRocket/util/DecimalFormat.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/GaussianRandom.h"
#include "QtRocket/util/Sha256.h"

namespace
{

using QtRocket::BugError;
using QtRocket::DecimalFormat;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

// Every string below is what java.text.DecimalFormat prints on JDK 17 with Locale.US.

TEST(DecimalFormat, DigitCountsFollowJavasPatternRules)
{
    const DecimalFormat integer("#");
    EXPECT_EQ(integer.getMinimumIntegerDigits(), 0);
    EXPECT_EQ(integer.getMaximumIntegerDigits(), std::numeric_limits<int>::max());
    EXPECT_EQ(integer.getMinimumFractionDigits(), 0);
    EXPECT_EQ(integer.getMaximumFractionDigits(), 0);
    EXPECT_FALSE(integer.usesExponentialNotation());

    const DecimalFormat decimal("0.0##");
    EXPECT_EQ(decimal.getMinimumIntegerDigits(), 1);
    EXPECT_EQ(decimal.getMinimumFractionDigits(), 1);
    EXPECT_EQ(decimal.getMaximumFractionDigits(), 3);

    // "#.###" is read as "#0.###".
    const DecimalFormat hashes("#.###");
    EXPECT_EQ(hashes.getMinimumIntegerDigits(), 1);
    EXPECT_EQ(hashes.getMinimumFractionDigits(), 0);
    EXPECT_EQ(hashes.getMaximumFractionDigits(), 3);

    const DecimalFormat exponential("0.00E0");
    EXPECT_TRUE(exponential.usesExponentialNotation());
    EXPECT_EQ(exponential.getMinimumIntegerDigits(), 1);
    EXPECT_EQ(exponential.getMaximumIntegerDigits(), 1);
    EXPECT_EQ(exponential.getMinimumFractionDigits(), 2);
    EXPECT_EQ(exponential.getMaximumFractionDigits(), 2);

    const DecimalFormat engineering("##0.##E0");
    EXPECT_EQ(engineering.getMinimumIntegerDigits(), 1);
    EXPECT_EQ(engineering.getMaximumIntegerDigits(), 3);
}

TEST(DecimalFormat, IntegerPatternRoundsHalfEvenOnJavasDigits)
{
    EXPECT_EQ(DecimalFormat("#").format(0.0), "0");
    EXPECT_EQ(DecimalFormat("#").format(-0.0), "-0");
    EXPECT_EQ(DecimalFormat("#").format(0.3), "0");
    EXPECT_EQ(DecimalFormat("#").format(-0.3), "-0");
    EXPECT_EQ(DecimalFormat("#").format(0.5), "0");
    EXPECT_EQ(DecimalFormat("#").format(1.5), "2");
    EXPECT_EQ(DecimalFormat("#").format(2.5), "2");
    EXPECT_EQ(DecimalFormat("#").format(-2.5), "-2");
    EXPECT_EQ(DecimalFormat("#").format(3.5), "4");
    EXPECT_EQ(DecimalFormat("#").format(1235000.0), "1235000");
    // FloatingDecimal's digits, not the shortest ones ("590295810358705700000") nor the exact
    // binary value ("590295810358705651712").
    EXPECT_EQ(DecimalFormat("#").format(0x1p69), "590295810358705650000");
    EXPECT_EQ(DecimalFormat("#").format(1e23), "99999999999999990000000");
    EXPECT_EQ(DecimalFormat("#").format(1.245e19), "12450000000000000000");
    EXPECT_EQ(DecimalFormat("#").format(9.223372036854775807e18), "9223372036854776000");
    EXPECT_EQ(DecimalFormat("0").format(0.5), "0");
    EXPECT_EQ(DecimalFormat("0").format(-0.4), "-0");
}

TEST(DecimalFormat, FractionPatternsDecideTiesByFloatingDecimalsFlags)
{
    // 0.15 and 0.35 lie just below their ties, 0.05 and 0.45 just above, 0.25 is exact.
    EXPECT_EQ(DecimalFormat("0.#").format(0.05), "0.1");
    EXPECT_EQ(DecimalFormat("0.#").format(0.15), "0.1");
    EXPECT_EQ(DecimalFormat("0.#").format(0.25), "0.2");
    EXPECT_EQ(DecimalFormat("0.#").format(0.35), "0.3");
    EXPECT_EQ(DecimalFormat("0.#").format(0.45), "0.5");
    EXPECT_EQ(DecimalFormat("0.#").format(-0.04), "-0");
    EXPECT_EQ(DecimalFormat("0.#").format(-0.05), "-0.1");
    EXPECT_EQ(DecimalFormat("0.#").format(9.95), "9.9");
    EXPECT_EQ(DecimalFormat("0.#").format(0x1p69), "590295810358705650000");
    EXPECT_EQ(DecimalFormat("0.#").format(8.41e21), "8409999999999999000000");

    EXPECT_EQ(DecimalFormat("0.0").format(0.0), "0.0");
    EXPECT_EQ(DecimalFormat("0.0").format(-0.0), "-0.0");
    EXPECT_EQ(DecimalFormat("0.0").format(0.05), "0.1");
    EXPECT_EQ(DecimalFormat("0.0").format(0.25), "0.2");
    EXPECT_EQ(DecimalFormat("0.0").format(-1e-300), "-0.0");
    EXPECT_EQ(DecimalFormat("0.0").format(123.45), "123.5");

    EXPECT_EQ(DecimalFormat("0.0##").format(0.0), "0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(-0.0), "-0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(0.0005), "0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(-0.0004), "-0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(1.0005), "1.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(0.1235), "0.123");
    EXPECT_EQ(DecimalFormat("0.0##").format(2.675), "2.675");
    EXPECT_EQ(DecimalFormat("0.0##").format(99.9995), "99.999");
    EXPECT_EQ(DecimalFormat("0.0##").format(1e-12), "0.0");

    EXPECT_EQ(DecimalFormat("#.###").format(0.3), "0.3");
    EXPECT_EQ(DecimalFormat("#.###").format(-0.3), "-0.3");
    EXPECT_EQ(DecimalFormat("#.###").format(0.0), "0");
    EXPECT_EQ(DecimalFormat("#.###").format(0.0005), "0");
    EXPECT_EQ(DecimalFormat("#.###").format(1.0005), "1");
    EXPECT_EQ(DecimalFormat("#.###").format(2.0625), "2.062");
    EXPECT_EQ(DecimalFormat("#.###").format(1.1875), "1.188");
    EXPECT_EQ(DecimalFormat("#.###").format(123.456), "123.456");
}

TEST(DecimalFormat, RoundingIntoTheFirstDigitLooksAtTheTrailingZeros)
{
    // Double.toString(5e-6) is "5.0E-6": DecimalFormat starts from the digits "50", and a '5'
    // followed by a zero is no tie there, so it rounds down, where the exact value
    // (5.000000000000000409e-6) is above it.
    EXPECT_EQ(DecimalFormat("0.#####").format(5e-6), "0");
    EXPECT_EQ(DecimalFormat("0.#####").format(-5e-6), "-0");
    EXPECT_EQ(DecimalFormat("0.#####").format(1.5e-5), "0.00002");
    EXPECT_EQ(DecimalFormat("0.#####").format(2.5e-5), "0.00003");
    EXPECT_EQ(DecimalFormat("0.#####").format(4.9e-6), "0");
    EXPECT_EQ(DecimalFormat("0.#####").format(1.23456785), "1.23457");
}

TEST(DecimalFormat, ExponentialPatterns)
{
    EXPECT_EQ(DecimalFormat("0.00E0").format(0.0), "0.00E0");
    EXPECT_EQ(DecimalFormat("0.00E0").format(-0.0), "-0.00E0");
    // Integers below 2^63 are converted exactly but never flagged exact: their ties round up.
    EXPECT_EQ(DecimalFormat("0.00E0").format(1235000.0), "1.24E6");
    EXPECT_EQ(DecimalFormat("0.00E0").format(1245000.0), "1.25E6");
    EXPECT_EQ(DecimalFormat("0.00E0").format(1.245e19), "1.24E19");
    EXPECT_EQ(DecimalFormat("0.00E0").format(9.995e6), "1.00E7");
    EXPECT_EQ(DecimalFormat("0.00E0").format(0x1p69), "5.90E20");
    EXPECT_EQ(DecimalFormat("0.00E0").format(1e23), "1.00E23");
    EXPECT_EQ(DecimalFormat("0.00E0").format(4.9e-324), "4.90E-324");
    EXPECT_EQ(DecimalFormat("0.00E0").format(1.7976931348623157e308), "1.80E308");
    EXPECT_EQ(DecimalFormat("0.00E0").format(0.00012345), "1.23E-4");
    EXPECT_EQ(DecimalFormat("0.00E0").format(-2.5e-7), "-2.50E-7");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(12345.0), "12.345E3");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0.00012345), "123.45E-6");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0.0), "0E0");
    EXPECT_EQ(DecimalFormat("00.00E00").format(12345.0), "12.35E03");
    EXPECT_EQ(DecimalFormat("00.00E00").format(-0.00012345), "-12.34E-05");
}

TEST(DecimalFormat, DecimalSeparatorAtEitherEnd)
{
    EXPECT_EQ(DecimalFormat(".00").format(0.5), ".50");
    EXPECT_EQ(DecimalFormat(".00").format(0.125), ".12");
    EXPECT_EQ(DecimalFormat("0.").format(1.5), "2.");
    EXPECT_EQ(DecimalFormat("0.").format(-0.0), "-0.");
}

TEST(DecimalFormat, PatternsWithoutARequiredDigit)
{
    // Without any '0', Java reads the '#' next to the point as one.
    const DecimalFormat hashes("##.##");
    EXPECT_EQ(hashes.getMinimumIntegerDigits(), 1);
    EXPECT_EQ(hashes.format(0.25), "0.25");
    const DecimalFormat fraction(".##");
    EXPECT_EQ(fraction.getMinimumIntegerDigits(), 0);
    EXPECT_EQ(fraction.getMinimumFractionDigits(), 1);
    EXPECT_EQ(fraction.getMaximumFractionDigits(), 2);
    EXPECT_EQ(fraction.format(0.25), ".25");
    EXPECT_EQ(fraction.format(0.0), ".0");
    EXPECT_EQ(fraction.format(1.5), "1.5");
    // A point alone requires no digit and is always shown.
    EXPECT_EQ(DecimalFormat(".").format(1.5), "2.");
    EXPECT_EQ(DecimalFormat(".").format(0.25), "0.");
    EXPECT_EQ(DecimalFormat("#.0").format(0.045), ".0");
    // Nor does scientific notation need an integer digit.
    EXPECT_EQ(DecimalFormat("#E0").format(1.5), ".2E1");
    EXPECT_EQ(DecimalFormat("#E0").format(-0.0), "-E0");
    EXPECT_EQ(DecimalFormat(".00E0").format(1e-5), ".10E-4");
}

TEST(DecimalFormat, DigitCountsAreLimitedForADouble)
{
    // At most 309 integer and 340 fraction digits, whatever the pattern asks for.
    const std::string zeros(400, '0');
    EXPECT_EQ(DecimalFormat("0." + zeros).format(1.0), "1." + std::string(340, '0'));
    EXPECT_EQ(DecimalFormat(zeros).format(1.0), std::string(308, '0') + "1");
    EXPECT_EQ(DecimalFormat("#." + std::string(400, '#')).format(4.9e-324),
              "0." + std::string(323, '0') + "49");
}

TEST(DecimalFormat, StartsFromJdk17sDigitsWhereTheyAreNotTheShortest)
{
    // FloatingDecimal's departures from the shortest digits (see FloatingDecimalTests.cpp) show
    // through: the wrapped 64-bit test, the end of the interval counted in with big integers, and
    // the quarter-gap margin of a subnormal power of two.
    EXPECT_EQ(DecimalFormat("#").format(0x1.7606c1e42a3b5p84), "28260635462337084000000000");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0x1.7606c1e42a3b5p84), "28.261E24");
    EXPECT_EQ(DecimalFormat("#").format(0x1.52d02c7e14af6p87), "204800000000000000000000000");
    EXPECT_EQ(DecimalFormat("0.00E0").format(0x1.52d02c7e14af6p87), "2.05E26");
    EXPECT_EQ(DecimalFormat("0.00E0").format(0x1p-1069), "1.58E-322");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0x1p-1069), "158E-324");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(1e-7), "100E-9");
    // Both ends counted as reached where ten times the margin overflows 64 bits, the lower end
    // never counted in.
    EXPECT_EQ(DecimalFormat("#").format(0x1.bebd5bef7b22dp85), "67509392340440295000000000");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0x1.bebd5bef7b22dp85), "67.509E24");
    EXPECT_EQ(DecimalFormat("#").format(0x1.de939eea19e52p63), "17242540750000001000");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(0x1.b657cace8930ap102), "8.6823E30");
}

TEST(DecimalFormat, FirstDigitsAroundTheForcedSecondDigit)
{
    // 1e-4 and 5e-4 have the digits "10" and "50" (a second digit forced below 10^-3), 1e-3 "1".
    // With nothing kept, 5e-4's "50" is a tie, rounded to the even zero, although its double lies
    // above 5e-4.
    EXPECT_EQ(DecimalFormat("0.0##").format(1e-4), "0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(5e-4), "0.0");
    EXPECT_EQ(DecimalFormat("0.0##").format(9e-4), "0.001");
    EXPECT_EQ(DecimalFormat("0.0##").format(1e-3), "0.001");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(1e-4), "100E-6");
    EXPECT_EQ(DecimalFormat("0.00E0").format(5e-4), "5.00E-4");
    EXPECT_EQ(DecimalFormat("#").format(1e19), "10000000000000000000");
    EXPECT_EQ(DecimalFormat("##0.##E0").format(1e19), "10E18");
}

TEST(DecimalFormat, NaNAndInfinities)
{
    EXPECT_EQ(DecimalFormat("0.0##").format(kNaN), "NaN");
    EXPECT_EQ(DecimalFormat("0.0##").format(-kNaN), "NaN");
    EXPECT_EQ(DecimalFormat("#").format(kInf), "∞");
    EXPECT_EQ(DecimalFormat("#").format(-kInf), "-∞");
    EXPECT_EQ(DecimalFormat("0.00E0").format(kInf), "∞");
}

TEST(DecimalFormat, ToPatternIsTheOneJavaWrites)
{
    // The "PATTERN" lines of tools/openrocket-probes/plot-model's expected.txt: JDK 17's
    // toPattern() of each pattern.
    struct Case
    {
        Case(std::string_view casePattern, std::string_view caseJava)
          : pattern(casePattern), java(caseJava)
        {
        }
        std::string_view pattern;
        std::string_view java;
    };
    for (const Case& c : {
             Case("#", "#"),
             Case("##", "#"),
             Case("0", "#0"),
             Case("00", "#00"),
             Case("000", "#000"),
             Case("#0", "#0"),
             Case("##0", "#0"),
             Case("0.0", "#0.0"),
             Case("0.#", "#0.#"),
             Case("0.0##", "#0.0##"),
             Case("#.###", "#0.###"),
             Case("0.00", "#0.00"),
             Case("0.##", "#0.##"),
             Case("#.##", "#0.##"),
             Case("#.00", "#.00"),
             Case("#.000", "#.000"),
             Case("#.#", "#0.#"),
             Case("##0.#", "#0.#"),
             Case("00.##", "#00.##"),
             Case("#0.0#", "#0.0#"),
             Case("#.####", "#0.####"),
             Case(".##", "#.0#"),
             Case(".00", "#.00"),
             Case(".0#", "#.0#"),
             Case("#.", "#0."),
             Case("0.", "#0."),
             Case("0.00E0", "0.00E0"),
             Case("##0.##E0", "##0.##E0"),
             Case("0.###E0", "0.###E0"),
             Case("00.0E00", "00.0E00"),
             Case("#E0", "#E0"),
             Case("0E0", "0E0"),
             Case("#.#E0", "0.#E0"),
             Case("#0.0E0", "#0.0E0"),
         })
    {
        EXPECT_EQ(DecimalFormat(c.pattern).toPattern(), c.java) << c.pattern;
        // Java's pattern makes the same format.
        const DecimalFormat again(DecimalFormat(c.pattern).toPattern());
        EXPECT_EQ(again.toPattern(), c.java) << c.pattern;
    }
}

TEST(DecimalFormat, MalformedAndUnsupportedPatternsAreBugs)
{
    // Malformed in Java too (IllegalArgumentException).
    EXPECT_THROW(DecimalFormat("0.0.0"), BugError);
    EXPECT_THROW(DecimalFormat("#.0#0"), BugError);
    EXPECT_THROW(DecimalFormat("#0#"), BugError);
    EXPECT_THROW(DecimalFormat("0.00E"), BugError);
    // Valid in Java, outside the supported subset ("E0" is the prefix "E" and "0").
    EXPECT_THROW(DecimalFormat("E0"), BugError);
    EXPECT_THROW(DecimalFormat(""), BugError);
    EXPECT_THROW(DecimalFormat("#,##0.00E0"), BugError);
    EXPECT_THROW(DecimalFormat("0.0%"), BugError);
    EXPECT_THROW(DecimalFormat("0.0;(0.0)"), BugError);
    EXPECT_THROW(DecimalFormat("0.00E0 m"), BugError);
}

// Grouping (Milestone 7): every string and count below is a line of the probe
// decimal-format-grouping of tools/openrocket-probes (JDK 17, the symbols of Locale.US).

/// Whether Java reads @p pattern as @p javaPattern grouping by @p groupingSize with @p minInteger
/// to all integer digits and @p minFraction to @p maxFraction fraction digits, and reads
/// @p javaPattern the same way (its "PATTERN" lines).
[[nodiscard]] testing::AssertionResult readsAsJava(std::string_view pattern,
                                                   std::string_view javaPattern, int groupingSize,
                                                   int minInteger, int minFraction, int maxFraction)
{
    const DecimalFormat format(pattern);
    const DecimalFormat again(format.toPattern());
    if (format.toPattern() != javaPattern || again.toPattern() != javaPattern ||
        format.getGroupingSize() != groupingSize || format.isGroupingUsed() != (groupingSize > 0) ||
        format.getMinimumIntegerDigits() != minInteger ||
        format.getMaximumIntegerDigits() != std::numeric_limits<int>::max() ||
        format.getMinimumFractionDigits() != minFraction ||
        format.getMaximumFractionDigits() != maxFraction)
    {
        return testing::AssertionFailure()
               << "\"" << pattern << "\": " << format.toPattern() << " grouping "
               << format.getGroupingSize() << " int " << format.getMinimumIntegerDigits()
               << " fraction " << format.getMinimumFractionDigits() << ".."
               << format.getMaximumFractionDigits();
    }
    return testing::AssertionSuccess();
}

TEST(DecimalFormat, GroupingFollowsJavasPatternRules)
{
    EXPECT_TRUE(readsAsJava("#,##0.###", "#,##0.###", 3, 1, 0, 3));
    EXPECT_TRUE(readsAsJava("#,##0", "#,##0", 3, 1, 0, 0));
    EXPECT_TRUE(readsAsJava("#,##0.00", "#,##0.00", 3, 1, 2, 2));
    EXPECT_TRUE(readsAsJava("#,##0.0#", "#,##0.0#", 3, 1, 1, 2));
    EXPECT_TRUE(readsAsJava("#,###.##", "#,##0.##", 3, 1, 0, 2));
    EXPECT_TRUE(readsAsJava("0,000", "#0,000", 3, 4, 0, 0));
    EXPECT_TRUE(readsAsJava("00,000.0", "#00,000.0", 3, 5, 1, 1));
    // The last interval is the grouping size.
    EXPECT_TRUE(readsAsJava("#,##,###,####", "#,####", 4, 0, 0, 0));
    EXPECT_TRUE(readsAsJava("######,####", "#,####", 4, 0, 0, 0));
    EXPECT_TRUE(readsAsJava("##,####,####", "#,####", 4, 0, 0, 0));
    EXPECT_TRUE(readsAsJava("#,#", "#,#", 1, 0, 0, 0));
    EXPECT_TRUE(readsAsJava("#,##", "#,##", 2, 0, 0, 0));
    EXPECT_TRUE(readsAsJava("##,#0", "#,#0", 2, 1, 0, 0));
    EXPECT_TRUE(readsAsJava("#,#,#", "#,#", 1, 0, 0, 0));
    // A separator may start the pattern.
    EXPECT_TRUE(readsAsJava(",##0", "#,##0", 3, 1, 0, 0));
    EXPECT_TRUE(readsAsJava(",0", "#,0", 1, 1, 0, 0));
    // Without a separator, nothing is grouped.
    EXPECT_TRUE(readsAsJava("0.###", "#0.###", 0, 1, 0, 3));
    EXPECT_TRUE(readsAsJava("#", "#", 0, 0, 0, 0));

    const DecimalFormat pointShown("#,##0.");
    EXPECT_EQ(pointShown.toPattern(), "#,##0.");
    EXPECT_EQ(pointShown.getGroupingSize(), 3);

    // The largest grouping size JDK 17 keeps: 127 (126 '#' and a '0' after the separator).
    const std::string widest = "#," + std::string(126, '#') + "0";
    EXPECT_EQ(DecimalFormat(widest).getGroupingSize(), 127);
    EXPECT_EQ(DecimalFormat(widest).toPattern(), widest);
}

/// @p text @p count times.
[[nodiscard]] std::string repeatedText(std::string_view text, int count)
{
    std::string repeated;
    for (int i = 0; i < count; ++i)
    {
        repeated += text;
    }
    return repeated;
}

TEST(DecimalFormat, NumberInstancePatternGroupsThousands)
{
    // NumberFormat.getNumberInstance(Locale.US) is the pattern "#,##0.###" (HALF_EVEN), and
    // formats each of these as the pattern does ("FORMAT NUMBER_INSTANCE").
    const DecimalFormat format("#,##0.###");
    EXPECT_EQ(format.format(0.0), "0");
    EXPECT_EQ(format.format(-0.0), "-0");
    EXPECT_EQ(format.format(0.5), "0.5");
    EXPECT_EQ(format.format(999.0), "999");
    EXPECT_EQ(format.format(1000.0), "1,000");
    EXPECT_EQ(format.format(1234.0), "1,234");
    EXPECT_EQ(format.format(99999.0), "99,999");
    EXPECT_EQ(format.format(123456.0), "123,456");
    EXPECT_EQ(format.format(1000000.0), "1,000,000");
    EXPECT_EQ(format.format(12345678901.0), "12,345,678,901");
    EXPECT_EQ(format.format(-1234.5), "-1,234.5");
    EXPECT_EQ(format.format(1234.5678), "1,234.568");
    EXPECT_EQ(format.format(1234.5675), "1,234.568");
    EXPECT_EQ(format.format(1234.5665), "1,234.566");
    // Rounding carries into a new group.
    EXPECT_EQ(format.format(999.9995), "1,000");
    EXPECT_EQ(format.format(999.9994), "999.999");
    EXPECT_EQ(format.format(999999.9996), "1,000,000");
    EXPECT_EQ(format.format(9999.9999), "10,000");
    EXPECT_EQ(format.format(100000.0005), "100,000");
    EXPECT_EQ(format.format(0.0001234), "0");
    EXPECT_EQ(format.format(0.0005), "0.001");
    EXPECT_EQ(format.format(0.0015), "0.002");
    EXPECT_EQ(format.format(0.12345), "0.123");
    EXPECT_EQ(format.format(12.3456789), "12.346");
    EXPECT_EQ(format.format(1234567.891), "1,234,567.891");
    EXPECT_EQ(format.format(-1234567.891), "-1,234,567.891");
    EXPECT_EQ(format.format(-0.0004), "-0");
    EXPECT_EQ(format.format(1e15), "1,000,000,000,000,000");
    EXPECT_EQ(format.format(1e20), "100,000,000,000,000,000,000");
    EXPECT_EQ(format.format(1e23), "99,999,999,999,999,990,000,000");
    EXPECT_EQ(format.format(0x1p69), "590,295,810,358,705,650,000");
    EXPECT_EQ(format.format(9.223372036854775807e18), "9,223,372,036,854,776,000");
    EXPECT_EQ(format.format(std::numeric_limits<double>::denorm_min()), "0");
    EXPECT_EQ(format.format(kNaN), "NaN");
    EXPECT_EQ(format.format(kInf), "\u221e");
    EXPECT_EQ(format.format(-kInf), "-\u221e");
    // The largest double: "179,769,313,486,231,570" and 97 groups of zeros.
    EXPECT_EQ(format.format(std::numeric_limits<double>::max()),
              "179,769,313,486,231,570" + repeatedText(",000", 97));
}

TEST(DecimalFormat, GroupingCountsTheRequiredDigitsAndOtherSizes)
{
    // Leading zeros of the minimum integer digits are grouped too.
    EXPECT_EQ(DecimalFormat("0,000").format(0.0), "0,000");
    EXPECT_EQ(DecimalFormat("0,000").format(-0.0), "-0,000");
    EXPECT_EQ(DecimalFormat("0,000").format(12.0), "0,012");
    EXPECT_EQ(DecimalFormat("0,000").format(1234567.891), "1,234,568");
    EXPECT_EQ(DecimalFormat("0,000").format(-0.0004), "-0,000");
    EXPECT_EQ(DecimalFormat("00,000.0").format(1.0), "00,001.0");
    EXPECT_EQ(DecimalFormat("00,000.0").format(1234.5), "01,234.5");
    EXPECT_EQ(DecimalFormat("00,000.0").format(999.9995), "01,000.0");
    EXPECT_EQ(DecimalFormat("00,000.0").format(1234567.891), "1,234,567.9");
    EXPECT_EQ(DecimalFormat("#,##0.00").format(0.5), "0.50");
    EXPECT_EQ(DecimalFormat("#,##0.00").format(1234.5675), "1,234.57");
    EXPECT_EQ(DecimalFormat("#,##0.00").format(-1234567.891), "-1,234,567.89");
    EXPECT_EQ(DecimalFormat("#,##0.0#").format(1000.0), "1,000.0");
    EXPECT_EQ(DecimalFormat("#,###.##").format(1234567.891), "1,234,567.89");
    EXPECT_EQ(DecimalFormat("#,##0.").format(1234567.891), "1,234,568.");
    EXPECT_EQ(DecimalFormat("#,##0.").format(0.5), "0.");
    EXPECT_EQ(DecimalFormat(",##0").format(12345678901.0), "12,345,678,901");
    // Other sizes.
    EXPECT_EQ(DecimalFormat("#,#").format(12.0), "1,2");
    EXPECT_EQ(DecimalFormat("#,#").format(1234.5), "1,2,3,4");
    EXPECT_EQ(DecimalFormat("#,#").format(0.5), "0");
    EXPECT_EQ(DecimalFormat("##,#0").format(999.0), "9,99");
    EXPECT_EQ(DecimalFormat("##,#0").format(12345678901.0), "1,23,45,67,89,01");
    EXPECT_EQ(DecimalFormat("##,#0").format(-1234567.891), "-1,23,45,68");
    EXPECT_EQ(DecimalFormat("#,##,###,####").format(1000.0), "1000");
    EXPECT_EQ(DecimalFormat("#,##,###,####").format(12345678901.0), "123,4567,8901");
    EXPECT_EQ(DecimalFormat("#,##,###,####").format(1e20), "1,0000,0000,0000,0000,0000");
}

TEST(DecimalFormat, MalformedAndUnsupportedGroupingAreBugs)
{
    // Malformed in Java (IllegalArgumentException "Malformed pattern"): a separator that ends the
    // integer digits or stands among the fraction digits.
    EXPECT_THROW(DecimalFormat("#,##0,"), BugError);
    EXPECT_THROW(DecimalFormat("#,##0,.0"), BugError);
    EXPECT_THROW(DecimalFormat(","), BugError);
    EXPECT_THROW(DecimalFormat("#,"), BugError);
    EXPECT_THROW(DecimalFormat("0,"), BugError);
    EXPECT_THROW(DecimalFormat("0.#,#"), BugError);
    EXPECT_THROW(DecimalFormat("0.0,"), BugError);
    // Valid in Java, outside the supported subset: grouping in an exponential pattern (JDK 17
    // groups nothing there), a negative subpattern, a percent, and a grouping size above 127
    // (JDK 17 then groups nothing).
    EXPECT_THROW(DecimalFormat("#,##0.###E0"), BugError);
    EXPECT_THROW(DecimalFormat("##,##0.##E0"), BugError);
    EXPECT_THROW(DecimalFormat("#,##0;(#,##0)"), BugError);
    EXPECT_THROW(DecimalFormat("#,##0%"), BugError);
    EXPECT_THROW(DecimalFormat("#," + std::string(127, '#') + "0"), BugError);
}

TEST(DecimalFormat, TheNumberInstancePatternRoundsTheExactValue)
{
    // JDK 17 formats "#,##0.###" (with one required integer digit and up to 3 fraction digits,
    // grouped by 3) from the exact value of the double ("FAST" lines): 5e-4 lies above 5e-4, so it
    // rounds up, where "0.###" and patterns that differ in a digit count or the grouping round the
    // digits "50" of Double.toString half to even, down.
    EXPECT_EQ(DecimalFormat("#,##0.###").format(5e-4), "0.001");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(-5e-4), "-0.001");
    EXPECT_EQ(DecimalFormat("#,###.###").format(5e-4), "0.001");
    EXPECT_EQ(DecimalFormat("##,##0.###").format(5e-4), "0.001");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(5e-5), "0");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(2147483646.0005), "2,147,483,646");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(2147483647.0005), "2,147,483,647");
    EXPECT_EQ(DecimalFormat("0.###").format(5e-4), "0");
    EXPECT_EQ(DecimalFormat("0,000.###").format(5e-4), "0,000");
    EXPECT_EQ(DecimalFormat("#,####.###").format(5e-4), "0");
    EXPECT_EQ(DecimalFormat("#,##0.0##").format(5e-4), "0.0");
    EXPECT_EQ(DecimalFormat("#,##0.####").format(5e-4), "0.0005");
    EXPECT_EQ(DecimalFormat("#,##0.####").format(5e-5), "0");
    EXPECT_EQ(DecimalFormat("#,##0.##").format(0.005), "0.01");
    // Exact ties go to the even digit.
    EXPECT_EQ(DecimalFormat("#,##0.###").format(2.0625), "2.062");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(1.1875), "1.188");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(1e-300), "0");
    EXPECT_EQ(DecimalFormat("#,##0.###").format(std::numeric_limits<double>::denorm_min()), "0");
}

/// The values the probe decimal-format-grouping formats for its "DIGEST" lines (its values()):
/// SplitMix64 from the seed 20261211 (GaussianRandom::nextBits()); for each value 64 bits b and,
/// by the index modulo 5, the generator's next double times 10^((b & 15) - 6); ((b >> 33) + 0.5) /
/// 1000 moved by (b & 7) - 3 units in the last place; the same over 100; ((b >> 54) + 0.5) / 1e6
/// moved alike; 1 + (b >> 60) % 9 over 10^(3 + ((b >> 56) & 3)); negative when bit 32 of b is set.
[[nodiscard]] std::vector<double> probeDigestValues()
{
    static constexpr std::array<double, 16> kPowers{1e-6, 1e-5, 1e-4, 1e-3, 1e-2, 1e-1, 1e0, 1e1,
                                                    1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8, 1e9};
    constexpr std::uint64_t                 kSeed  = 20261211;
    constexpr std::size_t                   kCount = 25000;
    QtRocket::GaussianRandom                random(kSeed);
    std::vector<double>                     values;
    values.reserve(kCount);
    for (std::size_t i = 0; i < kCount; ++i)
    {
        const std::uint64_t bits  = random.nextBits();
        const int           steps = static_cast<int>(bits & 7U) - 3;
        double              value = 0.0;
        switch (i % 5)
        {
            case 0:
                value = random.nextDouble() * kPowers.at(bits & 15U);
                break;
            case 1:
                value = (static_cast<double>(bits >> 33U) + 0.5) / 1000.0;
                break;
            case 2:
                value = (static_cast<double>(bits >> 33U) + 0.5) / 100.0;
                break;
            case 3:
                value = (static_cast<double>(bits >> 54U) + 0.5) / 1e6;
                break;
            default:
                value = static_cast<double>(1 + ((bits >> 60U) % 9)) /
                        kPowers.at(9 + ((bits >> 56U) & 3U));
                break;
        }
        if (i % 5 != 0 && i % 5 != 4)
        {
            for (int step = 0; step < steps; ++step)
            {
                value = std::nextafter(value, std::numeric_limits<double>::infinity());
            }
            for (int step = 0; step > steps; --step)
            {
                value = std::nextafter(value, -std::numeric_limits<double>::infinity());
            }
        }
        values.push_back(((bits >> 32U) & 1U) != 0 ? -value : value);
    }
    return values;
}

/// The SHA-256 of what @p pattern makes of @p values, each text followed by a line feed.
[[nodiscard]] std::string formatDigest(std::string_view pattern, std::span<const double> values)
{
    const DecimalFormat format(pattern);
    std::string         texts;
    for (const double value : values)
    {
        texts += format.format(value);
        texts += '\n';
    }
    return QtRocket::sha256Hex(std::as_bytes(std::span(texts)));
}

TEST(DecimalFormat, FormatsTheProbesDoublesAsJava)
{
    // The "DIGEST" lines of the probe decimal-format-grouping: 25000 doubles near the ties of 2
    // and 3 decimals and elsewhere, formatted with grouping (the exact path among them) and
    // without.
    const std::vector<double> values = probeDigestValues();
    ASSERT_EQ(values.size(), 25000U);
    EXPECT_EQ(formatDigest("#,##0.###", values),
              "992986011885459c76bc646443c88a80659e5adbff3027064315c61f1fac851b");
    EXPECT_EQ(formatDigest("#,##0.00", values),
              "6940ffc0e865b8aa66a426c98571d7c33188853b3467554ce1b55423e7326d2e");
    EXPECT_EQ(formatDigest("#,##0", values),
              "356f7bcef3d7285ccfe35dd2268a6f15ae8a4662b7ff78cdb65fb9f4d4f85c8e");
    EXPECT_EQ(formatDigest("00,000.0", values),
              "47d6c55bfdc26c9e1bb3dcee19b48b605abbfe571b877ea8475fd25087867422");
    EXPECT_EQ(formatDigest("0.###", values),
              "cd800233191f02e807d06c4a88f9871b06641d12e354fef0aa76c4d02edcff0f");
}

}  // namespace
