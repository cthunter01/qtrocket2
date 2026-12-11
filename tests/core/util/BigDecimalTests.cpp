#include "QtRocket/util/BigDecimal.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/util/FloatingDecimal.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Sha256.h"

namespace
{

using QtRocket::BigDecimal;

// OpenRocket has no test of java.math.BigDecimal. Every expectation below is what JDK 17 prints
// for the same text (probes/options-extensions-impl/BigDecimalProbe.java): the unscaled value,
// the scale, toString(), intValue(), longValue() and Double.toString(doubleValue()), or "NFE"
// where the constructor throws NumberFormatException. The same probe's random mode was compared
// with this implementation over 20000 generated texts.

/// The six values of @p value as the probe prints them.
[[nodiscard]] std::string describeAll(const BigDecimal& value)
{
    return std::format("{} {} {} {} {} {}", value.unscaledValue(), value.scale(), value.toString(),
                       value.intValue(), value.longValue(),
                       QtRocket::FloatingDecimal::toJavaFormatString(value.doubleValue()));
}

/// describeAll() of the BigDecimal @p text parses to, or "NFE".
[[nodiscard]] std::string describe(std::string_view text)
{
    const std::optional<BigDecimal> value = BigDecimal::parse(text);
    return value.has_value() ? describeAll(*value) : "NFE";
}

/// The unscaled value, scale and toString() of @p value.
[[nodiscard]] std::string describe(const BigDecimal& value)
{
    return std::format("{} {} {}", value.unscaledValue(), value.scale(), value.toString());
}

/// describe() of BigDecimal.valueOf(@p value), or "NFE".
[[nodiscard]] std::string describeValueOf(double value)
{
    const std::optional<BigDecimal> big = BigDecimal::valueOfDouble(value);
    return big.has_value() ? describe(*big) : "NFE";
}

/// The BigDecimal @p text parses to; zero (and a failed expectation) when it does not parse.
[[nodiscard]] BigDecimal parsed(std::string_view text)
{
    const std::optional<BigDecimal> value = BigDecimal::parse(text);
    EXPECT_TRUE(value.has_value()) << text;
    return value.value_or(BigDecimal{});
}

TEST(BigDecimal, DefaultIsZero)
{
    const BigDecimal zero;
    EXPECT_EQ(describeAll(zero), "0 0 0 0 0 0.0");
    EXPECT_EQ(zero.signum(), 0);
    EXPECT_TRUE(zero == parsed("0"));
}

TEST(BigDecimal, Zeros)
{
    // Every zero has the unscaled value 0, whatever its sign, and keeps its scale.
    EXPECT_EQ(describe("0"), "0 0 0 0 0 0.0");
    EXPECT_EQ(describe("-0"), "0 0 0 0 0 0.0");
    EXPECT_EQ(describe("+0"), "0 0 0 0 0 0.0");
    EXPECT_EQ(describe("0.00"), "0 2 0.00 0 0 0.0");
    EXPECT_EQ(describe("-0.00"), "0 2 0.00 0 0 0.0");
    EXPECT_EQ(describe("0E+3"), "0 -3 0E+3 0 0 0.0");
    EXPECT_EQ(describe("0E-10"), "0 10 0E-10 0 0 0.0");
    EXPECT_EQ(describe("000"), "0 0 0 0 0 0.0");
    EXPECT_EQ(parsed("-0.00").signum(), 0);
}

TEST(BigDecimal, Integers)
{
    EXPECT_EQ(describe("1"), "1 0 1 1 1 1.0");
    EXPECT_EQ(describe("-1"), "-1 0 -1 -1 -1 -1.0");
    EXPECT_EQ(describe("+1"), "1 0 1 1 1 1.0");
    EXPECT_EQ(describe("123"), "123 0 123 123 123 123.0");
    EXPECT_EQ(describe("-123"), "-123 0 -123 -123 -123 -123.0");
    EXPECT_EQ(parsed("123").signum(), 1);
    EXPECT_EQ(parsed("-123").signum(), -1);
}

TEST(BigDecimal, IntValueKeepsTheLowBits)
{
    // intValue() and longValue() wrap, where the (int) cast of a double saturates.
    EXPECT_EQ(describe("2147483647"),
              "2147483647 0 2147483647 2147483647 2147483647 2.147483647E9");
    EXPECT_EQ(describe("2147483648"),
              "2147483648 0 2147483648 -2147483648 2147483648 2.147483648E9");
    EXPECT_EQ(describe("-2147483648"),
              "-2147483648 0 -2147483648 -2147483648 -2147483648 -2.147483648E9");
    EXPECT_EQ(describe("-2147483649"),
              "-2147483649 0 -2147483649 2147483647 -2147483649 -2.147483649E9");
    EXPECT_EQ(describe("4294967296"), "4294967296 0 4294967296 0 4294967296 4.294967296E9");
    EXPECT_EQ(describe("9223372036854775807"),
              "9223372036854775807 0 9223372036854775807 -1 "
              "9223372036854775807 9.223372036854776E18");
    EXPECT_EQ(describe("9223372036854775808"),
              "9223372036854775808 0 9223372036854775808 0 "
              "-9223372036854775808 9.223372036854776E18");
    EXPECT_EQ(describe("-9223372036854775808"),
              "-9223372036854775808 0 -9223372036854775808 0 "
              "-9223372036854775808 -9.223372036854776E18");
    EXPECT_EQ(describe("-9223372036854775809"),
              "-9223372036854775809 0 -9223372036854775809 -1 "
              "9223372036854775807 -9.223372036854776E18");
    EXPECT_EQ(describe("18446744073709551616"),
              "18446744073709551616 0 18446744073709551616 0 0 1.8446744073709552E19");
    EXPECT_EQ(describe("18446744073709551617"),
              "18446744073709551617 0 18446744073709551617 1 1 1.8446744073709552E19");
    EXPECT_EQ(describe("123456789012345678901234567890"),
              "123456789012345678901234567890 0 123456789012345678901234567890 1312754386 "
              "-4362896299872285998 1.2345678901234568E29");
    EXPECT_EQ(describe("-123456789012345678901234567890"),
              "-123456789012345678901234567890 0 -123456789012345678901234567890 -1312754386 "
              "4362896299872285998 -1.2345678901234568E29");
}

TEST(BigDecimal, Fractions)
{
    // The fraction is dropped by intValue() and longValue(), towards zero.
    EXPECT_EQ(describe("00.10"), "10 2 0.10 0 0 0.1");
    EXPECT_EQ(describe("0.10"), "10 2 0.10 0 0 0.1");
    EXPECT_EQ(describe("1.5"), "15 1 1.5 1 1 1.5");
    EXPECT_EQ(describe("-1.5"), "-15 1 -1.5 -1 -1 -1.5");
    EXPECT_EQ(describe("2.9999"), "29999 4 2.9999 2 2 2.9999");
    EXPECT_EQ(describe("-2.9999"), "-29999 4 -2.9999 -2 -2 -2.9999");
    EXPECT_EQ(describe("0.1"), "1 1 0.1 0 0 0.1");
    EXPECT_EQ(describe("0.5"), "5 1 0.5 0 0 0.5");
    EXPECT_EQ(describe(".5"), "5 1 0.5 0 0 0.5");
    EXPECT_EQ(describe("5."), "5 0 5 5 5 5.0");
    EXPECT_EQ(describe("-.5"), "-5 1 -0.5 0 0 -0.5");
    EXPECT_EQ(describe("0.30000000000000004"),
              "30000000000000004 17 0.30000000000000004 0 0 0.30000000000000004");
}

TEST(BigDecimal, Exponents)
{
    EXPECT_EQ(describe("1E3"), "1 -3 1E+3 1000 1000 1000.0");
    EXPECT_EQ(describe("1e3"), "1 -3 1E+3 1000 1000 1000.0");
    EXPECT_EQ(describe("1E+3"), "1 -3 1E+3 1000 1000 1000.0");
    EXPECT_EQ(describe("1E-3"), "1 3 0.001 0 0 0.001");
    EXPECT_EQ(describe("1.0E-4"), "10 5 0.00010 0 0 1.0E-4");
    EXPECT_EQ(describe("1.00E+2"), "100 0 100 100 100 100.0");
    EXPECT_EQ(describe("12.34E+1"), "1234 1 123.4 123 123 123.4");
    EXPECT_EQ(describe("12.34E-1"), "1234 3 1.234 1 1 1.234");
    EXPECT_EQ(describe("100E-2"), "100 2 1.00 1 1 1.0");
    EXPECT_EQ(describe("1E+0000000000000000001"), "1 -1 1E+1 10 10 10.0");
}

TEST(BigDecimal, ToStringTurnsScientificBelowAnAdjustedExponentOfMinusSix)
{
    EXPECT_EQ(describe("1E-6"), "1 6 0.000001 0 0 1.0E-6");
    EXPECT_EQ(describe("1E-7"), "1 7 1E-7 0 0 1.0E-7");
    EXPECT_EQ(describe("0.000001"), "1 6 0.000001 0 0 1.0E-6");
    EXPECT_EQ(describe("0.0000001"), "1 7 1E-7 0 0 1.0E-7");
    EXPECT_EQ(describe("123E-9"), "123 9 1.23E-7 0 0 1.23E-7");
    EXPECT_EQ(describe("1.23E-7"), "123 9 1.23E-7 0 0 1.23E-7");
    EXPECT_EQ(describe("12345.6789E-10"), "123456789 14 0.00000123456789 0 0 1.23456789E-6");
}

TEST(BigDecimal, TrailingZerosOfANegativeScale)
{
    // The low bits of 10^n: none are left from 10^64 on.
    EXPECT_EQ(describe("1E+20"), "1 -20 1E+20 1661992960 7766279631452241920 1.0E20");
    EXPECT_EQ(describe("1E+63"), "1 -63 1E+63 0 -9223372036854775808 1.0E63");
    EXPECT_EQ(describe("1E+64"), "1 -64 1E+64 0 0 1.0E64");
    EXPECT_EQ(describe("3E+63"), "3 -63 3E+63 0 -9223372036854775808 3.0E63");
    EXPECT_EQ(describe("-3E+63"), "-3 -63 -3E+63 0 -9223372036854775808 -3.0E63");
    EXPECT_EQ(describe("7E+19"), "7 -19 7E+19 -984088576 -3786976294838206464 7.0E19");
}

TEST(BigDecimal, DoubleValueIsCorrectlyRounded)
{
    // The exact expansion of the double pi, which Java's new BigDecimal(Math.PI) gives.
    EXPECT_EQ(describe("3.141592653589793115997963468544185161590576171875"),
              "3141592653589793115997963468544185161590576171875 48 "
              "3.141592653589793115997963468544185161590576171875 3 3 3.141592653589793");
    EXPECT_EQ(describe("3.141592653589793"),
              "3141592653589793 15 3.141592653589793 3 3 3.141592653589793");
    // Ties go to the even double.
    EXPECT_EQ(describe("9007199254740993"),
              "9007199254740993 0 9007199254740993 1 9007199254740993 9.007199254740992E15");
    EXPECT_EQ(describe("9007199254740992.5"),
              "90071992547409925 1 9007199254740992.5 0 9007199254740992 9.007199254740992E15");
}

TEST(BigDecimal, DoubleValueBeyondTheDoubleRange)
{
    EXPECT_EQ(describe("1E+400"), "1 -400 1E+400 0 0 Infinity");
    EXPECT_EQ(describe("-1E+400"), "-1 -400 -1E+400 0 0 -Infinity");
    EXPECT_EQ(describe("1E-400"), "1 400 1E-400 0 0 0.0");
    EXPECT_EQ(describe("4.9E-324"), "49 325 4.9E-324 0 0 4.9E-324");
    EXPECT_EQ(describe("2.4E-324"), "24 325 2.4E-324 0 0 0.0");
    EXPECT_EQ(describe("2.5E-324"), "25 325 2.5E-324 0 0 4.9E-324");
    EXPECT_EQ(describe("1.7976931348623157E+308"),
              "17976931348623157 -292 1.7976931348623157E+308 0 0 1.7976931348623157E308");
    EXPECT_EQ(describe("1.7976931348623159E+308"),
              "17976931348623159 -292 1.7976931348623159E+308 0 0 Infinity");
    // A negative value below the double range is a negative zero (ConfigProbe: -1E-400).
    const double underflow = parsed("-1E-400").doubleValue();
    EXPECT_EQ(underflow, 0.0);
    EXPECT_TRUE(std::signbit(underflow));
    EXPECT_FALSE(std::signbit(parsed("-0.00").doubleValue()));
}

TEST(BigDecimal, ANegativeValueFarBeyondTheDoubleRangeKeepsItsSign)
{
    // Further out than the texts above the exponent alone decides, without parsing the text
    // (BigNegativeProbe: -Infinity, bits fff0000000000000, and -0.0, bits 8000000000000000).
    EXPECT_EQ(describe("-1E+401"), "-1 -401 -1E+401 0 0 -Infinity");
    EXPECT_EQ(describe("-9.99E+400"), "-999 -398 -9.99E+400 0 0 -Infinity");
    EXPECT_EQ(describe("-1E+2147483647"), "-1 -2147483647 -1E+2147483647 0 0 -Infinity");
    EXPECT_EQ(parsed("-1E+401").doubleValue(), -std::numeric_limits<double>::infinity());
    EXPECT_EQ(parsed("-1E+2147483647").doubleValue(), -std::numeric_limits<double>::infinity());
    EXPECT_EQ(describe("-1E-401"), "-1 401 -1E-401 0 0 -0.0");
    EXPECT_EQ(describe("-1E-2147483647"), "-1 2147483647 -1E-2147483647 0 0 -0.0");
    const double tiny = parsed("-1E-401").doubleValue();
    EXPECT_EQ(tiny, 0.0);
    EXPECT_TRUE(std::signbit(tiny));
    const double tiniest = parsed("-1E-2147483647").doubleValue();
    EXPECT_EQ(tiniest, 0.0);
    EXPECT_TRUE(std::signbit(tiniest));
    // The positive twins stay positive.
    EXPECT_EQ(parsed("1E+401").doubleValue(), std::numeric_limits<double>::infinity());
    EXPECT_FALSE(std::signbit(parsed("1E-401").doubleValue()));
}

TEST(BigDecimal, ScaleLimits)
{
    EXPECT_EQ(describe("1E+2147483647"), "1 -2147483647 1E+2147483647 0 0 Infinity");
    EXPECT_EQ(describe("1E-2147483647"), "1 2147483647 1E-2147483647 0 0 0.0");
    // The exponent must fit an int, and so must the scale.
    EXPECT_EQ(describe("1E+2147483648"), "NFE");
    EXPECT_EQ(describe("1E-2147483648"), "NFE");
    EXPECT_EQ(describe("1.5E-2147483647"), "NFE");
    // toString()'s exponent is the adjusted one, which may exceed an int (and then does not read
    // back, in Java either).
    EXPECT_EQ(describe("10E+2147483647"), "10 -2147483647 1.0E+2147483648 0 0 Infinity");
    EXPECT_EQ(describe("1.0E+2147483648"), "NFE");
    EXPECT_EQ(describe("0.1E+2147483647"), "1 -2147483646 1E+2147483646 0 0 Infinity");
    // More than ten exponent digits once the leading zeros beyond ten characters are skipped.
    EXPECT_EQ(describe("1E+12345678901"), "NFE");
}

TEST(BigDecimal, RejectsWhatJavaRejects)
{
    EXPECT_EQ(describe(""), "NFE");
    EXPECT_EQ(describe("+"), "NFE");
    EXPECT_EQ(describe("-"), "NFE");
    EXPECT_EQ(describe("."), "NFE");
    EXPECT_EQ(describe("E5"), "NFE");
    EXPECT_EQ(describe("1E"), "NFE");
    EXPECT_EQ(describe("1E+"), "NFE");
    EXPECT_EQ(describe("1.2.3"), "NFE");
    EXPECT_EQ(describe(" 1"), "NFE");
    EXPECT_EQ(describe("1 "), "NFE");
    EXPECT_EQ(describe("1x"), "NFE");
    EXPECT_EQ(describe("0x10"), "NFE");
    EXPECT_EQ(describe("NaN"), "NFE");
    EXPECT_EQ(describe("Infinity"), "NFE");
    EXPECT_EQ(describe("1,5"), "NFE");
    EXPECT_EQ(describe("--1"), "NFE");
    EXPECT_EQ(describe("+-1"), "NFE");
    EXPECT_EQ(describe("1E5E5"), "NFE");
    EXPECT_EQ(describe("1e+-5"), "NFE");
    EXPECT_EQ(describe("1_000"), "NFE");
    EXPECT_EQ(describe("1d"), "NFE");
    EXPECT_EQ(describe("1f"), "NFE");
}

TEST(BigDecimal, DigitsOfOtherScriptsAreRejected)
{
    // Deviation: Java reads the Arabic-Indic digit one (U+0661) as 1.
    EXPECT_EQ(describe("\xD9\xA1"), "NFE");
}

TEST(BigDecimal, ValueOfLong)
{
    EXPECT_EQ(describe(BigDecimal::valueOf(0)), "0 0 0");
    EXPECT_EQ(describe(BigDecimal::valueOf(1)), "1 0 1");
    EXPECT_EQ(describe(BigDecimal::valueOf(-1)), "-1 0 -1");
    EXPECT_EQ(describe(BigDecimal::valueOf(100)), "100 0 100");
    EXPECT_EQ(describe(BigDecimal::valueOf(std::numeric_limits<std::int64_t>::max())),
              "9223372036854775807 0 9223372036854775807");
    EXPECT_EQ(describe(BigDecimal::valueOf(std::numeric_limits<std::int64_t>::min())),
              "-9223372036854775808 0 -9223372036854775808");
    EXPECT_EQ(BigDecimal::valueOf(std::numeric_limits<std::int64_t>::min()).longValue(),
              std::numeric_limits<std::int64_t>::min());
    EXPECT_TRUE(BigDecimal::valueOf(-5) == parsed("-5"));
}

TEST(BigDecimal, ValueOfDouble)
{
    // BigDecimal.valueOf(double) goes through Double.toString, so 100.0 has scale 1. The
    // expectations are BigDecimal.valueOf() of JDK 21.0.10 (the probe of tier 10a S1,
    // FloatProbe bigdecimal): current Java's Double.toString (decision O9 of tier 10).
    EXPECT_EQ(describeValueOf(0.0), "0 1 0.0");
    EXPECT_EQ(describeValueOf(-0.0), "0 1 0.0");
    EXPECT_EQ(describeValueOf(1.0), "10 1 1.0");
    EXPECT_EQ(describeValueOf(0.1), "1 1 0.1");
    EXPECT_EQ(describeValueOf(100.0), "1000 1 100.0");
    EXPECT_EQ(describeValueOf(1.0E-4), "10 5 0.00010");
    EXPECT_EQ(describeValueOf(1.0E7), "10 -6 1.0E+7");
    // JDK 17 prints 1.0E23 as 9.999999999999999E22, which made 9999999999999999 with scale -7.
    EXPECT_EQ(describeValueOf(1.0E23), "10 -22 1.0E+23");
    EXPECT_EQ(describeValueOf(123456.789), "123456789 3 123456.789");
    EXPECT_EQ(describeValueOf(3.141592653589793), "3141592653589793 15 3.141592653589793");
    EXPECT_EQ(describeValueOf(std::numeric_limits<double>::denorm_min()), "49 325 4.9E-324");
    EXPECT_EQ(describeValueOf(std::numeric_limits<double>::max()),
              "17976931348623157 -292 1.7976931348623157E+308");
    EXPECT_EQ(describeValueOf(-2.5), "-25 1 -2.5");
    EXPECT_EQ(describeValueOf(1.0E-5), "10 6 0.000010");
    EXPECT_EQ(describeValueOf(9.007199254740992E15), "9007199254740992 0 9007199254740992");
    // 2^60: JDK 17 gave 115292150460684698 with scale -1.
    EXPECT_EQ(describeValueOf(1.15292150460684698E18), "1152921504606847 -3 1.152921504606847E+18");
    // 2^-61: JDK 17 gave 43368086899420177 with scale 35.
    EXPECT_EQ(describeValueOf(4.3368086899420177E-19), "4336808689942018 34 4.336808689942018E-19");
    // JDK 17 gave 68423234599999996 with scale -3.
    EXPECT_EQ(describeValueOf(6.84232346E19), "684232346 -11 6.84232346E+19");
    // Twice Double.MIN_VALUE: JDK 17 gave 10 with scale 324 (1.0E-323).
    EXPECT_EQ(describeValueOf(2 * std::numeric_limits<double>::denorm_min()), "99 325 9.9E-324");
    EXPECT_EQ(describeValueOf(5.0), "50 1 5.0");
    EXPECT_EQ(describeValueOf(2.5), "25 1 2.5");
}

TEST(BigDecimal, ValueOfDoubleRejectsNaNAndInfinities)
{
    EXPECT_EQ(describeValueOf(std::numeric_limits<double>::quiet_NaN()), "NFE");
    EXPECT_EQ(describeValueOf(std::numeric_limits<double>::infinity()), "NFE");
    EXPECT_EQ(describeValueOf(-std::numeric_limits<double>::infinity()), "NFE");
}

TEST(BigDecimal, EqualityIncludesTheScale)
{
    EXPECT_FALSE(parsed("1.0") == parsed("1.00"));
    EXPECT_TRUE(parsed("1.0") == parsed("1.0"));
    EXPECT_TRUE(parsed("0") == parsed("-0"));
    EXPECT_FALSE(parsed("0") == parsed("0.0"));
    EXPECT_FALSE(parsed("1E+2") == parsed("100"));
    EXPECT_TRUE(parsed("100") == parsed("100"));
    EXPECT_FALSE(parsed("-5") == parsed("5"));
    EXPECT_FALSE(parsed("0.10") == parsed("0.1"));
    EXPECT_TRUE(parsed("1E+2") == parsed("1E2"));
    EXPECT_TRUE(parsed("0.10") != parsed("0.1"));
}

TEST(BigDecimal, ToStringReadsBackAsAnEqualValue)
{
    EXPECT_TRUE(parsed(parsed("12345.6789E-10").toString()) == parsed("12345.6789E-10"));
    EXPECT_TRUE(parsed(parsed("-1.00E+2").toString()) == parsed("-1.00E+2"));
    EXPECT_TRUE(parsed(parsed("0E-10").toString()) == parsed("0E-10"));
    EXPECT_TRUE(parsed(parsed("7E+19").toString()) == parsed("7E+19"));
}

// setScale() with HALF_UP and stripTrailingZeros(), which the component analysis' parameter sweep
// rounds its values with (CAParameterSweep.generateSweepValues() and determineScale()). Every
// expectation below is what JDK 17 printed (tools/openrocket-probes/big-decimal, BigDecimalProbe):
// the unscaled value, the scale and toString() as describe() prints them, and the bits of
// doubleValue(); the sweep values are those of OpenRocket's own CAParameterSweep.

using RoundingMode = QtRocket::BigDecimal::RoundingMode;

/// A text and describe() of its stripTrailingZeros() as JDK 17 printed it.
struct StripCase
{
    std::string_view text;
    std::string_view stripped;
};

// BigDecimalProbe's STRIP lines.
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kStripCases = {
    StripCase{"0", "0 0 0"},
    StripCase{"0.000", "0 0 0"},
    StripCase{"-0.00", "0 0 0"},
    StripCase{"0E+5", "0 0 0"},
    StripCase{"100", "1 -2 1E+2"},
    StripCase{"100.0", "1 -2 1E+2"},
    StripCase{"1.0E-5", "1 5 0.00001"},
    StripCase{"1E+3", "1 -3 1E+3"},
    StripCase{"-1.2300", "-123 2 -1.23"},
    StripCase{"0.025", "25 3 0.025"},
    StripCase{"0.10471975511965977", "10471975511965977 17 0.10471975511965977"},
    StripCase{"123456789000", "123456789 -3 1.23456789E+11"},
    StripCase{"1E-10", "1 10 1E-10"},
    StripCase{"1.000000000000000000000000000000", "1 0 1"},
    StripCase{"-120.00", "-12 -1 -1.2E+2"},
    StripCase{"10E+2147483646", "1 -2147483647 1E+2147483647"},
    StripCase{"100E+2147483646", "1 -2147483648 1E+2147483648"},
};
// NOLINTEND(modernize-use-designated-initializers)

/// The bits of a double and describe() of the stripTrailingZeros() of its BigDecimal.valueOf().
struct ValueOfStripCase
{
    std::uint64_t    bits;
    std::string_view stripped;
};

// BigDecimalProbe's VALUEOFSTRIP lines, the step sizes of the sweep among them, but for 1.0E23,
// 2.0E23 and 2^60, whose Double.toString() JDK 17 prints with more digits than valueOfDouble()
// takes (ValueOfDouble above; TheLongerDigitsOfJdk17 below).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kValueOfStripCases = {
    ValueOfStripCase{0x3fbacee9f37bebd5ULL, "10471975511965977 17 0.10471975511965977"},  // pi/30
    ValueOfStripCase{0x3f5c987103b761f5ULL,
                     "17453292519943296 19 0.0017453292519943296"},  // pi/1800
    ValueOfStripCase{0x3f9999999999999aULL, "25 3 0.025"},
    ValueOfStripCase{0x3f50624dd2f1a9fcULL, "1 3 0.001"},
    ValueOfStripCase{0x400921fb54442d18ULL, "3141592653589793 15 3.141592653589793"},   // pi
    ValueOfStripCase{0x3fd41b2f769cf0e0ULL, "3141592653589793 16 0.3141592653589793"},  // pi/10
    ValueOfStripCase{0x3fd0000000000000ULL, "25 2 0.25"},
    ValueOfStripCase{0x3fa999999999999aULL, "5 2 0.05"},
    ValueOfStripCase{0x3ff0000000000000ULL, "1 0 1"},
    ValueOfStripCase{0x4059000000000000ULL, "1 -2 1E+2"},
    ValueOfStripCase{0x3ee4f8b588e368f1ULL, "1 5 0.00001"},
    ValueOfStripCase{0x3d7a636641c4df1aULL, "15 13 1.5E-12"},
    ValueOfStripCase{0x3fd3333333333334ULL, "30000000000000004 17 0.30000000000000004"},
    ValueOfStripCase{0x4480f0cf064dd592ULL, "1 -22 1E+22"},
    ValueOfStripCase{0x0000000000000001ULL, "49 325 4.9E-324"},
    ValueOfStripCase{0x0010000000000000ULL, "22250738585072014 324 2.2250738585072014E-308"},
    ValueOfStripCase{0x40fe240c9fbe76c9ULL, "123456789 3 123456.789"},
    ValueOfStripCase{0x0000000000000000ULL, "0 0 0"},
    ValueOfStripCase{0x8000000000000000ULL, "0 0 0"},
    ValueOfStripCase{0x3f81df46a2529d39ULL, "8726646259971648 18 0.008726646259971648"},
    ValueOfStripCase{0x3f91df46a2529d39ULL, "17453292519943295 18 0.017453292519943295"},
    ValueOfStripCase{0x4004000000000000ULL, "25 1 2.5"},
};
// NOLINTEND(modernize-use-designated-initializers)

/// A text, a scale, and describe() and the doubleValue() bits of its setScale(scale, HALF_UP).
struct SetScaleCase
{
    std::string_view text;
    std::int32_t     scale;
    std::string_view rounded;
    std::uint64_t    doubleBits;
};

// BigDecimalProbe's SETSCALE lines.
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kSetScaleCases = {
    SetScaleCase{"2.5", 0, "3 0 3", 0x4008000000000000ULL},
    SetScaleCase{"-2.5", 0, "-3 0 -3", 0xc008000000000000ULL},
    SetScaleCase{"2.4999", 0, "2 0 2", 0x4000000000000000ULL},
    SetScaleCase{"3.5", 0, "4 0 4", 0x4010000000000000ULL},
    SetScaleCase{"0.125", 2, "13 2 0.13", 0x3fc0a3d70a3d70a4ULL},
    SetScaleCase{"-0.125", 2, "-13 2 -0.13", 0xbfc0a3d70a3d70a4ULL},
    SetScaleCase{"9.995", 2, "1000 2 10.00", 0x4024000000000000ULL},
    SetScaleCase{"-9.995", 2, "-1000 2 -10.00", 0xc024000000000000ULL},
    SetScaleCase{"0.0004", 2, "0 2 0.00", 0x0000000000000000ULL},
    SetScaleCase{"-0.0004", 2, "0 2 0.00", 0x0000000000000000ULL},
    SetScaleCase{"0.005", 2, "1 2 0.01", 0x3f847ae147ae147bULL},
    SetScaleCase{"-0.005", 2, "-1 2 -0.01", 0xbf847ae147ae147bULL},
    SetScaleCase{"0.0049999", 2, "0 2 0.00", 0x0000000000000000ULL},
    SetScaleCase{"1.5", 5, "150000 5 1.50000", 0x3ff8000000000000ULL},
    SetScaleCase{"-1.5", 5, "-150000 5 -1.50000", 0xbff8000000000000ULL},
    SetScaleCase{"0", 3, "0 3 0.000", 0x0000000000000000ULL},
    SetScaleCase{"0.000", 0, "0 0 0", 0x0000000000000000ULL},
    SetScaleCase{"0.000", -2, "0 -2 0E+2", 0x0000000000000000ULL},
    SetScaleCase{"1250", -2, "13 -2 1.3E+3", 0x4094500000000000ULL},
    SetScaleCase{"1249", -2, "12 -2 1.2E+3", 0x4092c00000000000ULL},
    SetScaleCase{"-1250", -2, "-13 -2 -1.3E+3", 0xc094500000000000ULL},
    SetScaleCase{"999", -3, "1 -3 1E+3", 0x408f400000000000ULL},
    SetScaleCase{"999", -4, "0 -4 0E+4", 0x0000000000000000ULL},
    SetScaleCase{"5000", -4, "1 -4 1E+4", 0x40c3880000000000ULL},
    SetScaleCase{"4999", -4, "0 -4 0E+4", 0x0000000000000000ULL},
    SetScaleCase{"1E+3", 2, "100000 2 1000.00", 0x408f400000000000ULL},
    SetScaleCase{"123.456", -1, "12 -1 1.2E+2", 0x405e000000000000ULL},
    SetScaleCase{"123.456", 1, "1235 1 123.5", 0x405ee00000000000ULL},
    SetScaleCase{"99.96", 1, "1000 1 100.0", 0x4059000000000000ULL},
    SetScaleCase{"0.05", 1, "1 1 0.1", 0x3fb999999999999aULL},
    SetScaleCase{"0.95", 0, "1 0 1", 0x3ff0000000000000ULL},
    SetScaleCase{"0.45", 0, "0 0 0", 0x0000000000000000ULL},
    SetScaleCase{"5", -1, "1 -1 1E+1", 0x4024000000000000ULL},
    SetScaleCase{"1.23", 2, "123 2 1.23", 0x3ff3ae147ae147aeULL},
    SetScaleCase{"12345678901234567890.123456789", 3,
                 "12345678901234567890123 3 12345678901234567890.123", 0x43e56a95319d63e1ULL},
    SetScaleCase{"-0.999999999999", 10, "-10000000000 10 -1.0000000000", 0xbff0000000000000ULL},
    SetScaleCase{"0.99999999995", 10, "10000000000 10 1.0000000000", 0x3ff0000000000000ULL},
    SetScaleCase{"0.99999999994999", 10, "9999999999 10 0.9999999999", 0x3feffffffff24190ULL},
};
// NOLINTEND(modernize-use-designated-initializers)

/// The bits of a double, a scale, and describe() and the doubleValue() bits of the setScale(scale,
/// HALF_UP) of its BigDecimal.valueOf().
struct ValueOfSetScaleCase
{
    std::uint64_t    bits;
    std::int32_t     scale;
    std::string_view rounded;
    std::uint64_t    doubleBits;
};

// BigDecimalProbe's VALUEOF lines (without its repeated values, and without 1.0E23 and 2^60, see
// kValueOfStripCases).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kValueOfSetScaleCases = {
    // 0.1
    ValueOfSetScaleCase{0x3fb999999999999aULL, 0, "0 0 0", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3fb999999999999aULL, 1, "1 1 0.1", 0x3fb999999999999aULL},
    ValueOfSetScaleCase{0x3fb999999999999aULL, 2, "10 2 0.10", 0x3fb999999999999aULL},
    ValueOfSetScaleCase{0x3fb999999999999aULL, 3, "100 3 0.100", 0x3fb999999999999aULL},
    ValueOfSetScaleCase{0x3fb999999999999aULL, 10, "1000000000 10 0.1000000000",
                        0x3fb999999999999aULL},
    // 0.15
    ValueOfSetScaleCase{0x3fc3333333333333ULL, 0, "0 0 0", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3fc3333333333333ULL, 1, "2 1 0.2", 0x3fc999999999999aULL},
    ValueOfSetScaleCase{0x3fc3333333333333ULL, 2, "15 2 0.15", 0x3fc3333333333333ULL},
    ValueOfSetScaleCase{0x3fc3333333333333ULL, 10, "1500000000 10 0.1500000000",
                        0x3fc3333333333333ULL},
    // 0.25 and 0.35
    ValueOfSetScaleCase{0x3fd0000000000000ULL, 1, "3 1 0.3", 0x3fd3333333333333ULL},
    ValueOfSetScaleCase{0x3fd0000000000000ULL, 3, "250 3 0.250", 0x3fd0000000000000ULL},
    ValueOfSetScaleCase{0x3fd6666666666666ULL, 1, "4 1 0.4", 0x3fd999999999999aULL},
    ValueOfSetScaleCase{0x3fd6666666666666ULL, 2, "35 2 0.35", 0x3fd6666666666666ULL},
    // 2.675 (a double below 2.675, but BigDecimal.valueOf() rounds the shortest digits)
    ValueOfSetScaleCase{0x4005666666666666ULL, 0, "3 0 3", 0x4008000000000000ULL},
    ValueOfSetScaleCase{0x4005666666666666ULL, 1, "27 1 2.7", 0x400599999999999aULL},
    ValueOfSetScaleCase{0x4005666666666666ULL, 2, "268 2 2.68", 0x400570a3d70a3d71ULL},
    ValueOfSetScaleCase{0x4005666666666666ULL, 3, "2675 3 2.675", 0x4005666666666666ULL},
    ValueOfSetScaleCase{0x4005666666666666ULL, 10, "26750000000 10 2.6750000000",
                        0x4005666666666666ULL},
    // 1.005
    ValueOfSetScaleCase{0x3ff0147ae147ae14ULL, 0, "1 0 1", 0x3ff0000000000000ULL},
    ValueOfSetScaleCase{0x3ff0147ae147ae14ULL, 1, "10 1 1.0", 0x3ff0000000000000ULL},
    ValueOfSetScaleCase{0x3ff0147ae147ae14ULL, 2, "101 2 1.01", 0x3ff028f5c28f5c29ULL},
    // 0.1 + 0.2
    ValueOfSetScaleCase{0x3fd3333333333334ULL, 0, "0 0 0", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3fd3333333333334ULL, 2, "30 2 0.30", 0x3fd3333333333333ULL},
    ValueOfSetScaleCase{0x3fd3333333333334ULL, 10, "3000000000 10 0.3000000000",
                        0x3fd3333333333333ULL},
    // pi and -pi
    ValueOfSetScaleCase{0x400921fb54442d18ULL, 0, "3 0 3", 0x4008000000000000ULL},
    ValueOfSetScaleCase{0x400921fb54442d18ULL, 1, "31 1 3.1", 0x4008cccccccccccdULL},
    ValueOfSetScaleCase{0x400921fb54442d18ULL, 2, "314 2 3.14", 0x40091eb851eb851fULL},
    ValueOfSetScaleCase{0x400921fb54442d18ULL, 3, "3142 3 3.142", 0x400922d0e5604189ULL},
    ValueOfSetScaleCase{0x400921fb54442d18ULL, 10, "31415926536 10 3.1415926536",
                        0x400921fb544486e0ULL},
    ValueOfSetScaleCase{0xc00921fb54442d18ULL, 0, "-3 0 -3", 0xc008000000000000ULL},
    ValueOfSetScaleCase{0xc00921fb54442d18ULL, 3, "-3142 3 -3.142", 0xc00922d0e5604189ULL},
    ValueOfSetScaleCase{0xc00921fb54442d18ULL, 10, "-31415926536 10 -3.1415926536",
                        0xc00921fb544486e0ULL},
    // 7 pi/30
    ValueOfSetScaleCase{0x3fe7750cb50c6e5aULL, 0, "1 0 1", 0x3ff0000000000000ULL},
    ValueOfSetScaleCase{0x3fe7750cb50c6e5aULL, 3, "733 3 0.733", 0x3fe774bc6a7ef9dbULL},
    ValueOfSetScaleCase{0x3fe7750cb50c6e5aULL, 10, "7330382858 10 0.7330382858",
                        0x3fe7750cb50742c6ULL},
    // 1.0E-11, 5.0E-11, 4.9999999999E-11 and -5.0E-11 at the sweep's largest scale
    ValueOfSetScaleCase{0x3da5fd7fe1796495ULL, 3, "0 3 0.000", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3da5fd7fe1796495ULL, 10, "0 10 0E-10", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3dcb7cdfd9d7bdbbULL, 3, "0 3 0.000", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x3dcb7cdfd9d7bdbbULL, 10, "1 10 1E-10", 0x3ddb7cdfd9d7bdbbULL},
    ValueOfSetScaleCase{0x3dcb7cdfd9d56144ULL, 10, "0 10 0E-10", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0xbdcb7cdfd9d7bdbbULL, 3, "0 3 0.000", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0xbdcb7cdfd9d7bdbbULL, 10, "-1 10 -1E-10", 0xbddb7cdfd9d7bdbbULL},
    // 1.0E22
    ValueOfSetScaleCase{0x4480f0cf064dd592ULL, 0,
                        "10000000000000000000000 0 10000000000000000000000", 0x4480f0cf064dd592ULL},
    ValueOfSetScaleCase{0x4480f0cf064dd592ULL, 10,
                        "100000000000000000000000000000000 10 10000000000000000000000.0000000000",
                        0x4480f0cf064dd592ULL},
    // 123456789.123456789
    ValueOfSetScaleCase{0x419d6f34547e6b75ULL, 0, "123456789 0 123456789", 0x419d6f3454000000ULL},
    ValueOfSetScaleCase{0x419d6f34547e6b75ULL, 1, "1234567891 1 123456789.1",
                        0x419d6f3454666666ULL},
    ValueOfSetScaleCase{0x419d6f34547e6b75ULL, 2, "12345678912 2 123456789.12",
                        0x419d6f34547ae148ULL},
    ValueOfSetScaleCase{0x419d6f34547e6b75ULL, 3, "123456789123 3 123456789.123",
                        0x419d6f34547df3b6ULL},
    ValueOfSetScaleCase{0x419d6f34547e6b75ULL, 10, "1234567891234567900 10 123456789.1234567900",
                        0x419d6f34547e6b75ULL},
    // the zeros and the smallest double
    ValueOfSetScaleCase{0x8000000000000000ULL, 0, "0 0 0", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x8000000000000000ULL, 10, "0 10 0E-10", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x0000000000000000ULL, 2, "0 2 0.00", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x0000000000000001ULL, 0, "0 0 0", 0x0000000000000000ULL},
    ValueOfSetScaleCase{0x0000000000000001ULL, 10, "0 10 0E-10", 0x0000000000000000ULL},
    // 0.7250000000000001
    ValueOfSetScaleCase{0x3fe7333333333334ULL, 0, "1 0 1", 0x3ff0000000000000ULL},
    ValueOfSetScaleCase{0x3fe7333333333334ULL, 2, "73 2 0.73", 0x3fe75c28f5c28f5cULL},
    ValueOfSetScaleCase{0x3fe7333333333334ULL, 3, "725 3 0.725", 0x3fe7333333333333ULL},
    // -40 pi, the default lowest roll rate of the sweep
    ValueOfSetScaleCase{0xc05f6a7a2955385eULL, 0, "-126 0 -126", 0xc05f800000000000ULL},
    ValueOfSetScaleCase{0xc05f6a7a2955385eULL, 1, "-1257 1 -125.7", 0xc05f6ccccccccccdULL},
    ValueOfSetScaleCase{0xc05f6a7a2955385eULL, 2, "-12566 2 -125.66", 0xc05f6a3d70a3d70aULL},
    ValueOfSetScaleCase{0xc05f6a7a2955385eULL, 3, "-125664 3 -125.664", 0xc05f6a7ef9db22d1ULL},
    ValueOfSetScaleCase{0xc05f6a7a2955385eULL, 10, "-1256637061436 10 -125.6637061436",
                        0xc05f6a7a29553aa4ULL},
    // 10 pi/30
    ValueOfSetScaleCase{0x3ff0c152382d7365ULL, 1, "10 1 1.0", 0x3ff0000000000000ULL},
    ValueOfSetScaleCase{0x3ff0c152382d7365ULL, 2, "105 2 1.05", 0x3ff0cccccccccccdULL},
    ValueOfSetScaleCase{0x3ff0c152382d7365ULL, 3, "1047 3 1.047", 0x3ff0c083126e978dULL},
    ValueOfSetScaleCase{0x3ff0c152382d7365ULL, 10, "10471975512 10 1.0471975512",
                        0x3ff0c152382daf40ULL},
};
// NOLINTEND(modernize-use-designated-initializers)

/// A text and the bits of its doubleValue().
struct DoubleValueCase
{
    std::string_view text;
    std::uint64_t    doubleBits;
};

// BigDecimalProbe's DOUBLEVALUE lines.
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kDoubleValueCases = {
    DoubleValueCase{"0.1047197551", 0x3fbacee9f3664e1aULL},
    DoubleValueCase{"1.3", 0x3ff4cccccccccccdULL},
    DoubleValueCase{"-125.6637061436", 0xc05f6a7a29553aa4ULL},
    DoubleValueCase{"0.0000000001", 0x3ddb7cdfd9d7bdbbULL},
    DoubleValueCase{"5E-324", 0x0000000000000001ULL},
    DoubleValueCase{"1.7976931348623157E+308", 0x7fefffffffffffffULL},
    DoubleValueCase{"9007199254740993", 0x4340000000000000ULL},
    DoubleValueCase{"4503599627370497.5", 0x4330000000000002ULL},
    DoubleValueCase{"0.3000000000", 0x3fd3333333333333ULL},
    DoubleValueCase{"123456789012345678901234567890E-10", 0x43e56a95319d63e1ULL},
};
// NOLINTEND(modernize-use-designated-initializers)

/// A sweep of CAParameterSweep.generateSweepValues() as BigDecimalProbe printed it: its bounds and
/// step (bits), the scale determineScale() gave, the number of values and the SHA-256 digest of
/// their bits (eight bytes each, big-endian).
struct SweepCase
{
    std::string_view name;
    std::uint64_t    minBits;
    std::uint64_t    maxBits;
    std::uint64_t    deltaBits;
    std::int32_t     scale;
    std::size_t      count;
    std::string_view digest;
};

// BigDecimalProbe's SWEEP lines: the four default ranges of the component analysis' domain types
// (wind direction, Mach number, angle of attack and roll rate), the same at their smallest steps,
// and others a user can set (the step sizes typed in degrees go through the angle unit).
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kSweepCases = {
    SweepCase{"wind-direction", 0x0000000000000000ULL, 0x401921fb54442d18ULL, 0x3fbacee9f37bebd5ULL,
              10, 61, "616ec12b4031e64b6da0645d712d79c227e2c1550afbe139b8727b118ecc0af0"},
    SweepCase{"mach", 0x0000000000000000ULL, 0x4014000000000000ULL, 0x3f9999999999999aULL, 3, 201,
              "8eb50b877685689ce830f601192212e12098e50fa08cb04ba6a0b35c33c6f14c"},
    SweepCase{"aoa", 0x0000000000000000ULL, 0x400921fb54442d18ULL, 0x3fbacee9f37bebd5ULL, 10, 31,
              "042244e9e9609f14eaf95f8785c578168b1cadfddee5db3c0a5afc92ca157c75"},
    SweepCase{"roll-rate", 0xc05f6a7a2955385eULL, 0x405f6a7a2955385eULL, 0x400921fb54442d18ULL, 10,
              81, "e10312a52a0900f1a2050ab34c8e08adf37933adec7bf3db7ac64cea5584e2af"},
    SweepCase{"wind-direction-fine", 0x0000000000000000ULL, 0x401921fb54442d18ULL,
              0x3f5c987103b761f5ULL, 10, 3601,
              "9c1e205b9e6fd6d0b61549150317bf50174917045ce42022e3645aebbb5c1c83"},
    SweepCase{"mach-fine", 0x0000000000000000ULL, 0x4014000000000000ULL, 0x3f50624dd2f1a9fcULL, 3,
              5001, "b8138d5f9e681a3f4fe23fb7e4423d9361bc238dc635790a205f96808edb4ba0"},
    SweepCase{"roll-rate-fine", 0xc05f6a7a2955385eULL, 0x405f6a7a2955385eULL, 0x3fd41b2f769cf0e0ULL,
              10, 801, "b123dffc6ddd223d86faf9f23d1379670ad4d62e863c5bd347bd808572eb95fa"},
    SweepCase{"mach-quarter", 0x0000000000000000ULL, 0x4000000000000000ULL, 0x3fd0000000000000ULL,
              2, 9, "bb82bfd1501bd008d49eef87344a389e7573c93cfd445a0cbd5c6d6f7ffa4e71"},
    SweepCase{"aoa-half-degree", 0x0000000000000000ULL, 0x3fc657184ae74487ULL,
              0x3f81df46a2529d39ULL, 10, 21,
              "70c915508a93a411e3c828beee016d902ba573fe57c876bc45c65790144b9358"},
    SweepCase{"wind-degree", 0x0000000000000000ULL, 0x3ff921fb54442d18ULL, 0x3f91df46a2529d39ULL,
              10, 91, "44f97e92521e72d39b77cacb5111f5dd8f3b955de1e941ef188cbd21fbc780bd"},
    SweepCase{"step-1.5", 0x3fd3333333333333ULL, 0x4013333333333333ULL, 0x3ff8000000000000ULL, 1, 4,
              "f484d632eb8e537ef2e1660134d27df0758baecd065791ad60d12688e205e3db"},
    SweepCase{"tiny-step", 0x0000000000000000ULL, 0x3da5fd7fe1796495ULL, 0x3d719799812dea11ULL, 10,
              11, "10eef285deef7a4b7c82b22aa53589b7833df29de3814649c772bbd5c832f365"},
    SweepCase{"symmetric", 0xbff0cccccccccccdULL, 0x3ff0cccccccccccdULL, 0x3fc3333333333333ULL, 2,
              15, "18451289f9ca5cf1a4d389e89f591d3f1a8218ab1b0a9a4ece1e6347cc41eb27"},
    SweepCase{"step-0.1", 0x0000000000000000ULL, 0x4008000000000000ULL, 0x3fb999999999999aULL, 1,
              31, "82fdc442095ebc8d6993b8b241989ec85edab9b571cc6557a55d21e7ae344a0d"},
    SweepCase{"step-0.3", 0x3fb999999999999aULL, 0x4000000000000000ULL, 0x3fd3333333333333ULL, 1, 7,
              "cf4fc8de5365421bfad23a3524a693242d8cc02f56b4da8ccec7765c95a991a2"},
    SweepCase{"empty-delta", 0x0000000000000000ULL, 0x3ff0000000000000ULL, 0x0000000000000000ULL, 0,
              0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    SweepCase{"empty-range", 0x3ff0000000000000ULL, 0x0000000000000000ULL, 0x3fb999999999999aULL, 1,
              0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    SweepCase{"one-point", 0x3fe0000000000000ULL, 0x3fe0000000000000ULL, 0x3fb999999999999aULL, 1,
              1, "ace5732151a42e3c2ce91e039d0bd2d3a86dce1bccb6b874852b1aaa7f01d3bd"},
};
// NOLINTEND(modernize-use-designated-initializers)

/// One value of a sweep of kSweepCases as BigDecimalProbe printed it.
struct SweepValueCase
{
    std::string_view name;
    std::size_t      index;
    std::uint64_t    bits;
};

// Some of BigDecimalProbe's SWEEP value lines: the first three and the last three values of the
// default ranges.
// NOLINTBEGIN(modernize-use-designated-initializers): a table printed by the Java probe
constexpr std::array kSweepValueCases = {
    SweepValueCase{"wind-direction", 1, 0x3fbacee9f3664e1aULL},   // 0.1047197551
    SweepValueCase{"wind-direction", 2, 0x3fcacee9f3664e1aULL},   // 0.2094395102
    SweepValueCase{"wind-direction", 58, 0x40184b8404a79ca1ULL},  // 6.0737457969
    SweepValueCase{"wind-direction", 59, 0x4018b6bfac76eda7ULL},  // 6.1784655521
    SweepValueCase{"wind-direction", 60, 0x401921fb544486e0ULL},  // 6.2831853072
    SweepValueCase{"mach", 0, 0x0000000000000000ULL},             // 0.0
    SweepValueCase{"mach", 1, 0x3f9999999999999aULL},             // 0.025
    SweepValueCase{"mach", 198, 0x4013cccccccccccdULL},           // 4.95
    SweepValueCase{"mach", 199, 0x4013e66666666666ULL},           // 4.975
    SweepValueCase{"mach", 200, 0x4014000000000000ULL},           // 5.0
    SweepValueCase{"aoa", 28, 0x4007750cb50e21feULL},             // 2.9321531434
    SweepValueCase{"aoa", 29, 0x40084b8404a9546fULL},             // 3.0368728985
    SweepValueCase{"aoa", 30, 0x400921fb544486e0ULL},             // 3.1415926536
    SweepValueCase{"roll-rate", 0, 0xc05f6a7a29553aa4ULL},        // -125.6637061436
    SweepValueCase{"roll-rate", 1, 0xc05ea16a4eb3166dULL},        // -122.52211349
    SweepValueCase{"roll-rate", 80, 0x405f6a7a29553aa4ULL},       // 125.6637061436
    SweepValueCase{"aoa-half-degree", 1, 0x3f81df46a3b2b50fULL},  // 0.0087266463
    SweepValueCase{"step-1.5", 1, 0x3ffccccccccccccdULL},         // 1.8
    SweepValueCase{"tiny-step", 10, 0x0000000000000000ULL},       // 0.0
    SweepValueCase{"symmetric", 1, 0xbfeccccccccccccdULL},        // -0.9
    SweepValueCase{"step-0.3", 6, 0x3ffe666666666666ULL},         // 1.9
};
// NOLINTEND(modernize-use-designated-initializers)

[[nodiscard]] double fromBits(std::uint64_t bits)
{
    return std::bit_cast<double>(bits);
}

/// BigDecimal.valueOf(@p value) of a finite double; zero (and a failed expectation) otherwise.
[[nodiscard]] BigDecimal valueOfFinite(double value)
{
    const std::optional<BigDecimal> big = BigDecimal::valueOfDouble(value);
    EXPECT_TRUE(big.has_value()) << value;
    return big.value_or(BigDecimal{});
}

/// describe() of stripTrailingZeros(), or "overflow" where Java throws ArithmeticException.
[[nodiscard]] std::string describeStripped(const BigDecimal& value)
{
    const std::optional<BigDecimal> stripped = value.stripTrailingZeros();
    return stripped.has_value() ? describe(*stripped) : "overflow";
}

/// CAParameterSweep.determineScale(): the decimals of the step, from 0 to 10.
[[nodiscard]] std::int32_t sweepScaleOf(double delta)
{
    const std::optional<BigDecimal> stripped = valueOfFinite(std::abs(delta)).stripTrailingZeros();
    EXPECT_TRUE(stripped.has_value()) << delta;
    return QtRocket::MathUtil::clamp(stripped.value_or(BigDecimal{}).scale(), 0, 10);
}

/// The values of CAParameterSweep.generateSweepValues(): min + i * delta for every i up to
/// (max - min) / delta (with a margin of 1e-9 steps), each rounded through BigDecimal to the
/// decimals of the step. CAParameterSweep ports the sweep itself; here it shows that this
/// BigDecimal rounds as JDK 17's does.
[[nodiscard]] std::vector<double> sweepValuesOf(double min, double max, double delta)
{
    std::vector<double> values;
    if (!(delta > 0) || std::isnan(min) || std::isnan(max) || max < min)
    {
        return values;
    }
    const std::int32_t scale = sweepScaleOf(delta);
    const auto         steps = static_cast<int>(std::floor(((max - min) / delta) + 1.0e-9));
    for (int i = 0; i <= steps; ++i)
    {
        const double value = min + (static_cast<double>(i) * delta);
        values.push_back(valueOfFinite(value).setScale(scale, RoundingMode::HALF_UP).doubleValue());
    }
    return values;
}

/// The SHA-256 digest of @p values, eight bytes of bits each, big-endian (Java's ByteBuffer).
[[nodiscard]] std::string digestOfValues(const std::vector<double>& values)
{
    std::vector<std::byte> bytes;
    bytes.reserve(values.size() * 8);
    for (const double value : values)
    {
        const auto bits = std::bit_cast<std::uint64_t>(value);
        for (int shift = 56; shift >= 0; shift -= 8)
        {
            bytes.push_back(static_cast<std::byte>((bits >> shift) & 0xffU));
        }
    }
    return QtRocket::sha256Hex(bytes);
}

[[nodiscard]] testing::AssertionResult stripsAsJdk17(const StripCase& strip)
{
    const std::string actual = describeStripped(parsed(strip.text));
    if (actual == strip.stripped)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << strip.text << " stripped is " << actual << ", JDK 17: " << strip.stripped;
}

[[nodiscard]] testing::AssertionResult stripsValueOfAsJdk17(const ValueOfStripCase& strip)
{
    const std::string actual = describeStripped(valueOfFinite(fromBits(strip.bits)));
    if (actual == strip.stripped)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure() << std::format("{:016x}", strip.bits) << " stripped is "
                                       << actual << ", JDK 17: " << strip.stripped;
}

/// Whether @p value, the setScale() result of @p what, is describe() @p rounded with a
/// doubleValue() of the bits @p doubleBits.
[[nodiscard]] testing::AssertionResult roundsTo(const BigDecimal& value, std::string_view what,
                                                std::string_view rounded, std::uint64_t doubleBits)
{
    const std::string actual     = describe(value);
    const auto        actualBits = std::bit_cast<std::uint64_t>(value.doubleValue());
    if (actual == rounded && actualBits == doubleBits)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << what << " is " << actual << std::format(" ({:016x})", actualBits)
           << ", JDK 17: " << rounded << std::format(" ({:016x})", doubleBits);
}

[[nodiscard]] testing::AssertionResult setsScaleAsJdk17(const SetScaleCase& scale)
{
    return roundsTo(parsed(scale.text).setScale(scale.scale, RoundingMode::HALF_UP),
                    std::format("{} at scale {}", scale.text, scale.scale), scale.rounded,
                    scale.doubleBits);
}

[[nodiscard]] testing::AssertionResult setsScaleOfValueOfAsJdk17(const ValueOfSetScaleCase& scale)
{
    return roundsTo(
        valueOfFinite(fromBits(scale.bits)).setScale(scale.scale, RoundingMode::HALF_UP),
        std::format("{:016x} at scale {}", scale.bits, scale.scale), scale.rounded,
        scale.doubleBits);
}

[[nodiscard]] testing::AssertionResult convertsAsJdk17(const DoubleValueCase& conversion)
{
    const auto actual = std::bit_cast<std::uint64_t>(parsed(conversion.text).doubleValue());
    if (actual == conversion.doubleBits)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << conversion.text
           << std::format(" is {:016x}, JDK 17: {:016x}", actual, conversion.doubleBits);
}

[[nodiscard]] testing::AssertionResult sweepsAsJdk17(const SweepCase& sweep)
{
    const double              delta = fromBits(sweep.deltaBits);
    const std::vector<double> values =
        sweepValuesOf(fromBits(sweep.minBits), fromBits(sweep.maxBits), delta);
    const std::int32_t scale  = sweepScaleOf(delta);
    const std::string  digest = digestOfValues(values);
    if (scale == sweep.scale && values.size() == sweep.count && digest == sweep.digest)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << sweep.name << ": scale " << scale << ", " << values.size() << " values, digest "
           << digest << "; JDK 17: scale " << sweep.scale << ", " << sweep.count
           << " values, digest " << sweep.digest;
}

/// The sweep of kSweepCases named @p name, or null.
[[nodiscard]] const SweepCase* sweepNamed(std::string_view name)
{
    for (const SweepCase& sweep : kSweepCases)
    {
        if (sweep.name == name)
        {
            return &sweep;
        }
    }
    return nullptr;
}

[[nodiscard]] testing::AssertionResult sweepValueIsJdk17s(const SweepValueCase& expected)
{
    const SweepCase* const sweep = sweepNamed(expected.name);
    if (sweep == nullptr)
    {
        return testing::AssertionFailure() << "no sweep " << expected.name;
    }
    const std::vector<double> values = sweepValuesOf(
        fromBits(sweep->minBits), fromBits(sweep->maxBits), fromBits(sweep->deltaBits));
    if (expected.index >= values.size())
    {
        return testing::AssertionFailure()
               << expected.name << " has " << values.size() << " values";
    }
    const auto actual = std::bit_cast<std::uint64_t>(values.at(expected.index));
    if (actual == expected.bits)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << expected.name << "[" << expected.index << "]"
           << std::format(" is {:016x}, JDK 17: {:016x}", actual, expected.bits);
}

template <class Case, std::size_t N>
[[nodiscard]] testing::AssertionResult allPass(const std::array<Case, N>& cases,
                                               testing::AssertionResult (*check)(const Case&))
{
    testing::AssertionResult result = testing::AssertionSuccess();
    for (const Case& oneCase : cases)
    {
        const testing::AssertionResult passed = check(oneCase);
        if (!static_cast<bool>(passed))
        {
            result = testing::AssertionFailure() << passed.message();
            break;
        }
    }
    return result;
}

TEST(BigDecimal, StripTrailingZerosAsJdk17)
{
    EXPECT_TRUE(allPass(kStripCases, stripsAsJdk17));
    // Java: ArithmeticException "Overflow", the scale below the int range.
    EXPECT_EQ(describeStripped(parsed("1000E+2147483646")), "overflow");
    EXPECT_EQ(describeStripped(parsed("-100E+2147483646")), "-1 -2147483648 -1E+2147483648");
}

TEST(BigDecimal, StripTrailingZerosOfValueOfDoubleAsJdk17)
{
    EXPECT_TRUE(allPass(kValueOfStripCases, stripsValueOfAsJdk17));
}

TEST(BigDecimal, SetScaleHalfUpAsJdk17)
{
    EXPECT_TRUE(allPass(kSetScaleCases, setsScaleAsJdk17));
    // The same scale gives the value itself.
    EXPECT_TRUE(parsed("1.50").setScale(2, RoundingMode::HALF_UP) == parsed("1.50"));
}

TEST(BigDecimal, SetScaleHalfUpOfValueOfDoubleAsJdk17)
{
    EXPECT_TRUE(allPass(kValueOfSetScaleCases, setsScaleOfValueOfAsJdk17));
}

TEST(BigDecimal, DoubleValueOfShortDecimalsAsJdk17)
{
    EXPECT_TRUE(allPass(kDoubleValueCases, convertsAsJdk17));
}

TEST(BigDecimal, TheComponentAnalysisSweepValuesAreJdk17s)
{
    EXPECT_TRUE(allPass(kSweepCases, sweepsAsJdk17));
    EXPECT_TRUE(allPass(kSweepValueCases, sweepValueIsJdk17s));
}

TEST(BigDecimal, TheLongerDigitsOfJdk17)
{
    // JDK 17's Double.toString() prints 1.0E23 as 9.999999999999999E22 and 2^60 as
    // 1.15292150460684698E18 (BigDecimalProbe's VALUEOFSTRIP lines), which this BigDecimal does
    // not (valueOfDouble(), the deviation of decision O9 of tier 10): the digits a setScale()
    // keeps differ, the doubleValue() does not.
    EXPECT_EQ(describeStripped(valueOfFinite(1.0E23)),
              "1 -23 1E+23");  // JDK 17: 9999999999999999 -7
    EXPECT_EQ(describe(valueOfFinite(1.0E23).setScale(0, RoundingMode::HALF_UP)),
              "100000000000000000000000 0 100000000000000000000000");
    EXPECT_EQ(valueOfFinite(1.0E23).setScale(0, RoundingMode::HALF_UP).doubleValue(), 1.0E23);
    EXPECT_EQ(describeStripped(valueOfFinite(0x1p60)), "1152921504606847 -3 1.152921504606847E+18");
    EXPECT_EQ(valueOfFinite(0x1p60).setScale(10, RoundingMode::HALF_UP).doubleValue(), 0x1p60);
}

}  // namespace
