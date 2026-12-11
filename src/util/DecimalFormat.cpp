#include "QtRocket/util/DecimalFormat.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <string>
#include <string_view>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/FloatingDecimal.h"

// java.text.DecimalFormat's formatting of a double, for the patterns described in DecimalFormat.h,
// written from its documentation (the class description: pattern syntax, scientific notation,
// special values; RoundingMode.HALF_EVEN; the limits of 309 integer and 340 fraction digits for a
// double in setMaximumIntegerDigits and setMaximumFractionDigits) and from JDK 17's output, which
// the tests pin. Where JDK 17's results go beyond the documentation (the digits it starts from, how
// it decides a tie) the comments below say so.

namespace QtRocket
{

namespace
{

/// The most integer and fraction digits DecimalFormat writes for a double, whatever the pattern.
constexpr int kIntegerDigitLimit  = 309;
constexpr int kFractionDigitLimit = 340;

/// DecimalFormatSymbols.getInfinity() of Locale.US: U+221E.
constexpr std::string_view kInfinitySign = "\xE2\x88\x9E";

/// DecimalFormatSymbols.getGroupingSeparator() of Locale.US.
constexpr char kGroupingSeparator = ',';
/// The grouping and fraction digits of the patterns JDK 17 formats exactly ("#,##0.###").
constexpr int           kExactGroupingSize   = 3;
constexpr int           kExactFractionDigits = 3;
constexpr std::uint64_t kExactFractionScale  = 1000;
constexpr int           kExactIntegerDigits  = 1;
/// The largest magnitude JDK 17 formats exactly with such a pattern (Integer.MAX_VALUE).
constexpr double kExactMaximum = 2147483647.0;
/// The largest grouping size supported: JDK 17 keeps the size in a byte and groups nothing above.
constexpr int kMaxGroupingSize = 127;

/// A decimal number as its significant digits and the place of the point: the value is
/// 0.<digits> * 10^pointPosition. Zero has no digits and the point position 0; otherwise the
/// first digit is not a zero.
struct DecimalDigits
{
    std::string digits;
    int         pointPosition{0};

    [[nodiscard]] int count() const noexcept { return static_cast<int>(digits.size()); }

    [[nodiscard]] bool isZero() const noexcept { return digits.empty(); }

    /// The digit of 10^@p power, '0' where the number has none.
    [[nodiscard]] char digitOfPower(int power) const
    {
        const int index = pointPosition - 1 - power;
        return index >= 0 && index < count() ? digits[static_cast<std::size_t>(index)] : '0';
    }

    /// The power of ten of the last digit, the point position for zero.
    [[nodiscard]] int lastPower() const noexcept { return pointPosition - count(); }

    void dropTrailingZeros()
    {
        const std::size_t last = digits.find_last_not_of('0');
        digits.resize(last == std::string::npos ? 0 : last + 1);
    }

    void becomeZero()
    {
        digits.clear();
        pointPosition = 0;
    }
};

/// The number DecimalFormat rounds, with FloatingDecimal's two flags, which tell where the double
/// lies relative to its digits.
struct StartingDigits
{
    DecimalDigits number;
    bool          convertedUp{false};
    bool          convertedExact{false};
};

/// JDK 17's DecimalFormat starts from FloatingDecimal's digits in the compatible format (not the
/// shortest ones), which it reads back from Double.toString's text. That text adds zeros (up to
/// the point and one after it for a whole number below 10^7, "980.0", and a second digit in
/// E-form), but they never change a result, so they are left out here. Rounding drops trailing
/// zeros before it cuts whenever it keeps at least one digit. It keeps none only for a number
/// below one unit of the last place kept (point position -maxFraction, at most 0), where the text
/// adds a zero only in E-form, below 10^-3, and there the conversion has already forced a second
/// digit ("50" for 5e-6).
[[nodiscard]] StartingDigits startingDigits(double magnitude)
{
    const FloatingDecimal::BinaryToAscii converted = FloatingDecimal::binaryToAscii(magnitude);
    StartingDigits                       start{.number         = {},
                                               .convertedUp    = converted.digitsRoundedUp,
                                               .convertedExact = converted.decimalDigitsExact};
    if (converted.digits != "0")
    {
        start.number.digits        = converted.digits;
        start.number.pointPosition = converted.decimalExponent;
    }
    return start;
}

/// Where the digits from index @p keep on lie against half a unit of the last kept digit: -1
/// below, 0 at, 1 above, for the double these digits stand for, as JDK 17 decides it. A first
/// dropped digit other than 5 decides alone. After a 5, any non-zero digit is above, and zeros
/// alone count as half a unit; they occur only when nothing is kept, as the conversion's own
/// trailing zeros, and JDK 17 does not look further there: with "0.#####" it formats 5e-6, whose
/// double lies above 5e-6 and whose digits are "50", as "0". A 5 that is the last digit is half a
/// unit in the digits only: the double is there when the conversion was exact, below when the
/// conversion rounded up to the 5, and above otherwise.
[[nodiscard]] int compareDroppedWithHalf(const StartingDigits& start, std::size_t keep)
{
    const std::string& digits = start.number.digits;
    const char         first  = digits[keep];
    if (first != '5')
    {
        return first < '5' ? -1 : 1;
    }
    if (keep + 1 < digits.size())
    {
        return digits.find_first_not_of('0', keep + 1) == std::string::npos ? 0 : 1;
    }
    if (start.convertedExact)
    {
        return 0;
    }
    return start.convertedUp ? -1 : 1;
}

/// Keeps the first @p keep digits of the number (@p keep >= 0), rounding the double it stands for
/// with RoundingMode.HALF_EVEN: up above half a unit of the last kept digit, and at half a unit
/// only to an even digit (zero counting as even when nothing is kept). A carry out of the first
/// digit leaves "1" one place higher; trailing zeros are dropped.
void keepRounded(StartingDigits& start, int keep)
{
    DecimalDigits& number = start.number;
    if (keep >= number.count())
    {
        return;
    }
    auto       length  = static_cast<std::size_t>(keep);
    const int  dropped = compareDroppedWithHalf(start, length);
    const bool odd     = length > 0 && (number.digits[length - 1] - '0') % 2 != 0;
    if (dropped > 0 || (dropped == 0 && odd))
    {
        while (length > 0 && number.digits[length - 1] == '9')
        {
            --length;
        }
        if (length == 0)
        {
            number.digits = "1";
            ++number.pointPosition;
            return;
        }
        ++number.digits[length - 1];
    }
    number.digits.resize(length);
    number.dropTrailingZeros();
    if (number.isZero())
    {
        number.becomeZero();
    }
}

/// Rounds the number half to even, as JDK 17 does, to @p maxFraction fraction digits.
void roundToFractionDigits(StartingDigits& start, int maxFraction)
{
    const int keep = maxFraction + start.number.pointPosition;
    if (keep < 0)
    {
        start.number.becomeZero();  // below half of the last place
        return;
    }
    if (keep > 0)
    {
        start.number.dropTrailingZeros();
    }
    keepRounded(start, keep);
}

/// @p magnitude (finite, not negative, at most kExactMaximum) rounded half to even to 3 decimals
/// exactly, from its binary value: the mantissa times 1000, shifted by the exponent, the bits
/// shifted out compared with half of the last bit kept.
[[nodiscard]] DecimalDigits exactlyRounded(double magnitude)
{
    constexpr int           kMantissaBits = 52;
    constexpr int           kBias         = 1075;  // the exponent of the mantissa's lowest bit
    constexpr int           kWordBits     = 64;
    constexpr std::uint64_t kFractionMask = (std::uint64_t{1} << kMantissaBits) - 1;
    const auto              bits          = std::bit_cast<std::uint64_t>(magnitude);
    const auto biased = static_cast<int>((bits >> static_cast<unsigned>(kMantissaBits)) & 0x7ffU);
    std::uint64_t mantissa = bits & kFractionMask;
    int           exponent = 1 - kBias;  // a subnormal's
    if (biased != 0)
    {
        mantissa |= std::uint64_t{1} << kMantissaBits;
        exponent = biased - kBias;
    }
    // Below 2^53 * 1000 < 2^63; the exponent is negative below 2^52.
    const std::uint64_t scaled = mantissa * kExactFractionScale;
    const int           shift  = -exponent;
    std::uint64_t       units  = 0;
    if (shift < kWordBits)
    {
        const auto          places    = static_cast<unsigned>(shift);
        const std::uint64_t remainder = scaled & ((std::uint64_t{1} << places) - 1);
        const std::uint64_t half      = std::uint64_t{1} << (places - 1);
        units                         = scaled >> places;
        if (remainder > half || (remainder == half && (units & 1U) != 0))
        {
            ++units;
        }
    }
    // else: scaled < 2^63 <= half of the last place kept, so the value rounds to 0.
    DecimalDigits number;
    if (units != 0)
    {
        number.digits        = std::format("{}", units);
        number.pointPosition = number.count() - kExactFractionDigits;
        number.dropTrailingZeros();
    }
    return number;
}

/// Rounds the number half to even, as JDK 17 does, to @p maxDigits significant digits.
void roundToSignificantDigits(StartingDigits& start, int maxDigits)
{
    start.number.dropTrailingZeros();
    keepRounded(start, maxDigits);
}

/// floor(@p numerator / @p denominator) for a positive denominator.
[[nodiscard]] int floorDivide(int numerator, int denominator)
{
    const int quotient = numerator / denominator;
    return (numerator % denominator != 0 && numerator < 0) ? quotient - 1 : quotient;
}

/// The digit counts in effect for a double: the pattern's, within the limits above.
struct DigitCounts
{
    int  minInteger{0};
    int  maxInteger{0};
    int  minFraction{0};
    int  maxFraction{0};
    bool pointAlwaysShown{false};
    int  minExponentDigits{0};
    int  groupingSize{0};

    [[nodiscard]] DigitCounts limitedForADouble() const
    {
        DigitCounts limited = *this;
        limited.minInteger  = std::min(minInteger, kIntegerDigitLimit);
        limited.maxInteger  = std::min(maxInteger, kIntegerDigitLimit);
        limited.minFraction = std::min(minFraction, kFractionDigitLimit);
        limited.maxFraction = std::min(maxFraction, kFractionDigitLimit);
        return limited;
    }
};

/// Plain notation: the integer digits, at least minInteger of them (leading zeros) and no more
/// than maxInteger (the lowest ones), with a grouping separator after every digit of a power of
/// ten above zero that is a multiple of the grouping size (none without grouping), a zero when
/// there would be none and no fraction follows; then the fraction digits, at least minFraction of
/// them, more while significant digits remain, no more than maxFraction.
void writePlain(std::string& text, const DecimalDigits& number, const DigitCounts& counts)
{
    const int integerDigits =
        std::min(std::max(counts.minInteger, number.pointPosition), counts.maxInteger);
    for (int power = integerDigits - 1; power >= 0; --power)
    {
        text += number.digitOfPower(power);
        if (counts.groupingSize > 0 && power > 0 && power % counts.groupingSize == 0)
        {
            text += kGroupingSeparator;
        }
    }
    const bool fraction = counts.minFraction > 0 || (number.count() > 0 && number.lastPower() < 0);
    if (integerDigits == 0 && !fraction)
    {
        text += '0';
    }
    if (fraction || counts.pointAlwaysShown)
    {
        text += '.';
    }
    for (int place = 1; place <= counts.maxFraction; ++place)
    {
        if (place > counts.minFraction && -place < number.lastPower())
        {
            break;
        }
        text += number.digitOfPower(-place);
    }
}

/// Scientific notation. With more maximum than minimum integer digits, and more than one, the
/// exponent is a multiple of the maximum and one to that many digits come before the point
/// ("##0.##E0": 12345 is "12.345E3"); otherwise the minimum integer digits come before it. The
/// mantissa has at least the minimum integer plus minimum fraction digits, padded with zeros.
/// Zero has the exponent 0 and, before the point, one digit or the minimum integer digits.
void writeScientific(std::string& text, const DecimalDigits& number, const DigitCounts& counts)
{
    const bool repeating   = counts.maxInteger > 1 && counts.maxInteger > counts.minInteger;
    int        exponent    = 0;
    int        beforePoint = repeating ? 1 : counts.minInteger;
    if (!number.isZero())
    {
        exponent =
            repeating ? floorDivide(number.pointPosition - 1, counts.maxInteger) * counts.maxInteger
                      : number.pointPosition - counts.minInteger;
        beforePoint = number.pointPosition - exponent;
    }
    std::string mantissa = number.digits;
    mantissa.resize(static_cast<std::size_t>(std::max(
                        {number.count(), counts.minInteger + counts.minFraction, beforePoint})),
                    '0');
    const auto point = static_cast<std::size_t>(beforePoint);
    if (point < mantissa.size())
    {
        mantissa.insert(point, 1, '.');
    }
    else if (counts.pointAlwaysShown)
    {
        mantissa += '.';
    }
    text += mantissa;
    text += std::format("E{}{:0{}}", exponent < 0 ? "-" : "", std::abs(exponent),
                        counts.minExponentDigits);
}

/// The parts of a pattern: integer digits '#'* '0'* (with grouping separators among them, left
/// out here), then optionally '.' and fraction digits '0'* '#'*, then optionally 'E' and one or
/// more '0'.
struct PatternParts
{
    std::string      integer;
    std::string_view fraction;
    bool             point{false};
    bool             exponent{false};
    int              exponentDigits{0};
    /// The number of integer digits after the last grouping separator; 0 without one.
    int groupingSize{0};
};

/// Whether @p digits is @p first repeated, then @p second repeated.
[[nodiscard]] bool isRun(std::string_view digits, char first, char second)
{
    const std::size_t split = digits.find_first_not_of(first);
    return split == std::string_view::npos ||
           digits.find_first_not_of(second, split) == std::string_view::npos;
}

/// The integer digits of @p integer (the integer part of a pattern without an exponent) without
/// its grouping separators into @p parts, with the grouping size: what follows its last separator
/// (JDK 17's output for "#,##,###,####": grouping by 4). A separator that ends the part is
/// malformed in Java ("#,", "#,##0,.0").
void splitGrouping(std::string_view pattern, std::string_view integer, PatternParts& parts)
{
    const std::size_t last = integer.rfind(kGroupingSeparator);
    if (last == std::string_view::npos)
    {
        parts.integer = integer;
        return;
    }
    if (last + 1 == integer.size())
    {
        bug(std::format("Malformed DecimalFormat pattern \"{}\"", pattern));
    }
    const auto size = static_cast<int>(integer.size() - last - 1);
    if (size > kMaxGroupingSize)
    {
        bug(std::format("Unsupported grouping size {} of DecimalFormat pattern \"{}\"", size,
                        pattern));
    }
    parts.groupingSize = size;
    parts.integer.reserve(integer.size());
    for (const char c : integer)
    {
        if (c != kGroupingSeparator)
        {
            parts.integer += c;
        }
    }
}

/// Splits @p pattern into its parts, rejecting what Java rejects (a '0' after an optional
/// fraction '#', '#' after a required integer '0' without a point between, two points, an
/// exponent without digits on either side, a grouping separator among the fraction digits or at
/// the end of the integer ones) and what is outside the subset (prefixes, suffixes, grouping in an
/// exponential pattern or by more than 127 digits, percent, quotes, negative subpatterns, the
/// empty pattern).
[[nodiscard]] PatternParts splitPattern(std::string_view pattern)
{
    if (pattern.empty())
    {
        bug("Unsupported DecimalFormat pattern \"\"");
    }
    PatternParts      parts;
    std::string_view  number = pattern;
    const std::size_t e      = pattern.find('E');
    if (e != std::string_view::npos)
    {
        const std::string_view digits = pattern.substr(e + 1);
        if (digits.empty() || digits.find_first_not_of('0') != std::string_view::npos ||
            pattern.substr(0, e).find_first_of("#0") == std::string_view::npos ||
            pattern.substr(0, e).contains(kGroupingSeparator))
        {
            bug(std::format("Malformed or unsupported exponential pattern \"{}\"", pattern));
        }
        parts.exponent       = true;
        parts.exponentDigits = static_cast<int>(digits.size());
        number               = pattern.substr(0, e);
    }
    if (number.find_first_not_of("#0.,") != std::string_view::npos)
    {
        bug(std::format("Unsupported DecimalFormat pattern \"{}\"", pattern));
    }
    const std::size_t point = number.find('.');
    parts.point             = point != std::string_view::npos;
    parts.fraction          = parts.point ? number.substr(point + 1) : std::string_view();
    if (parts.fraction.contains(kGroupingSeparator))
    {
        bug(std::format("Malformed DecimalFormat pattern \"{}\"", pattern));
    }
    splitGrouping(pattern, number.substr(0, point), parts);
    if (parts.fraction.contains('.') || !isRun(parts.integer, '#', '0') ||
        !isRun(parts.fraction, '0', '#'))
    {
        bug(std::format("Malformed DecimalFormat pattern \"{}\"", pattern));
    }
    return parts;
}

}  // namespace

DecimalFormat::DecimalFormat(std::string_view pattern)
{
    const PatternParts parts          = splitPattern(pattern);
    const auto         integerZeros   = static_cast<int>(std::ranges::count(parts.integer, '0'));
    const auto         fractionZeros  = static_cast<int>(std::ranges::count(parts.fraction, '0'));
    const auto         integerLength  = static_cast<int>(parts.integer.size());
    const auto         fractionLength = static_cast<int>(parts.fraction.size());

    m_minIntegerDigits  = integerZeros;
    m_minFractionDigits = fractionZeros;
    if (parts.point && integerZeros == 0 && fractionZeros == 0)
    {
        // Without any '0', Java reads the '#' next to the point as one: "#.##" as "0.##" and
        // ".##" as ".0#".
        if (integerLength > 0)
        {
            m_minIntegerDigits = 1;
        }
        else if (fractionLength > 0)
        {
            m_minFractionDigits = 1;
        }
    }
    m_maxIntegerDigits       = parts.exponent ? integerLength : std::numeric_limits<int>::max();
    m_maxFractionDigits      = fractionLength;
    m_useExponentialNotation = parts.exponent;
    m_minExponentDigits      = parts.exponentDigits;
    m_decimalSeparatorAlwaysShown = parts.point && (integerLength == 0 || fractionLength == 0);
    m_groupingSize                = parts.groupingSize;
}

std::string DecimalFormat::toPattern() const
{
    // From JDK 17's output for the supported patterns (the probes plot-model and
    // decimal-format-grouping of tools/openrocket-probes): the integer part has one digit more
    // than the required ones (than the grouping size, when that is larger), a '#' first, with the
    // grouping separators where they would be in a number, unless the exponent fixes its length
    // at the most integer digits.
    std::string pattern;
    if (m_useExponentialNotation)
    {
        for (int digit = m_maxIntegerDigits; digit > 0; --digit)
        {
            pattern += digit <= m_minIntegerDigits ? '0' : '#';
        }
    }
    else
    {
        // The places of the digits from the point: the last integer digit's is 1.
        const int digits = std::max(m_groupingSize, m_minIntegerDigits) + 1;
        for (int place = digits; place > 0; --place)
        {
            if (m_groupingSize > 0 && place != digits && place % m_groupingSize == 0)
            {
                pattern += kGroupingSeparator;
            }
            pattern += place <= m_minIntegerDigits ? '0' : '#';
        }
    }
    if (m_maxFractionDigits > 0 || m_decimalSeparatorAlwaysShown)
    {
        pattern += '.';
    }
    pattern.append(static_cast<std::size_t>(m_minFractionDigits), '0');
    pattern.append(static_cast<std::size_t>(m_maxFractionDigits - m_minFractionDigits), '#');
    if (m_useExponentialNotation)
    {
        pattern += 'E';
        pattern.append(static_cast<std::size_t>(m_minExponentDigits), '0');
    }
    return pattern;
}

bool DecimalFormat::formatsExactly(double magnitude) const noexcept
{
    // JDK 17's output: "#,##0.###" formats 5e-4 (whose double lies above 5e-4) as "0.001" where
    // "0.###" and "0,000.###" give "0" (the general path's tie of the digits "50"), and agrees
    // with the exact value rounded half to even on every double of the probe
    // decimal-format-grouping; 2^69 keeps its Double.toString digits (the general path), and from
    // 2^31 to 2^53 the two paths agree.
    return m_groupingSize == kExactGroupingSize && m_minIntegerDigits == kExactIntegerDigits &&
           m_minFractionDigits == 0 && m_maxFractionDigits == kExactFractionDigits &&
           !m_useExponentialNotation && !m_decimalSeparatorAlwaysShown &&
           magnitude <= kExactMaximum;
}

std::string DecimalFormat::format(double value) const
{
    if (std::isnan(value))
    {
        return "NaN";
    }
    // The sign of a negative value stays, also when it rounds to zero, and so does -0.0's.
    std::string text = std::signbit(value) ? "-" : "";
    if (std::isinf(value))
    {
        return text + std::string(kInfinitySign);
    }
    const DigitCounts counts    = DigitCounts{.minInteger        = m_minIntegerDigits,
                                              .maxInteger        = m_maxIntegerDigits,
                                              .minFraction       = m_minFractionDigits,
                                              .maxFraction       = m_maxFractionDigits,
                                              .pointAlwaysShown  = m_decimalSeparatorAlwaysShown,
                                              .minExponentDigits = m_minExponentDigits,
                                              .groupingSize      = m_groupingSize}
                                      .limitedForADouble();
    const double      magnitude = std::abs(value);
    if (formatsExactly(magnitude))
    {
        writePlain(text, exactlyRounded(magnitude), counts);
        return text;
    }
    StartingDigits start = startingDigits(magnitude);
    if (m_useExponentialNotation)
    {
        roundToSignificantDigits(start, counts.maxInteger + counts.maxFraction);
        writeScientific(text, start.number, counts);
    }
    else
    {
        roundToFractionDigits(start, counts.maxFraction);
        writePlain(text, start.number, counts);
    }
    return text;
}

}  // namespace QtRocket
