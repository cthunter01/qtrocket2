#pragma once

#include <string>
#include <string_view>

namespace QtRocket
{

/// java.text.DecimalFormat for the number patterns OpenRocket's units use ("#", "0", "0.0",
/// "0.#", "0.0##", "#.###", "0.00", "0.##", "0.00E0", ...), formatting doubles digit for digit as
/// JDK 17 to 25 do. It starts from the digits of FloatingDecimal's conversion (not the shortest
/// ones, see FloatingDecimal.h) and rounds them half to even, telling from the conversion whether
/// a final 5 lies above, below or exactly at the double: with "0.#", 0.15 gives "0.1" (the double
/// is just below 0.15), 0.45 gives "0.5" (just above) and 0.25 "0.2" (exact, to even); with
/// "0.00E0", 1235000 gives "1.24E6" (an integer below 2^63 is never marked exact, so its ties
/// round up); with "#", 2^69 gives "590295810358705650000".
///
/// A negative value that rounds to zero keeps its sign ("-0", "-0.0"), as does -0.0; NaN is "NaN"
/// and the infinities "∞" (U+221E) and "-∞". The symbols are those of Locale.US (a point, a comma
/// to group) whatever the process locale; OpenRocket follows the default locale.
///
/// Supported pattern syntax: integer digits '#'* '0'*, optionally a '.' and fraction digits
/// '0'* '#'*, optionally "E" and one or more '0' for the exponent. Prefixes, suffixes, percent and
/// negative subpatterns are not supported.
///
/// Grouping (Milestone 7: "#,##0.###", NumberFormat.getNumberInstance(Locale.US), the numbers of
/// the Monte Carlo landing chart's tool tips, JFreeChart's StandardXYToolTipGenerator): a pattern
/// without an exponent may hold ',' among its integer digits. The grouping size is the number of
/// digits after the last ',' (Java: "#,##,###,####" is "######,####", grouping by 4), from 1 to
/// 127; the integer digits of a formatted number, the leading zeros of the minimum included, are
/// then separated by ',' in groups of that size from the point ("#,##0.###": 1234567.891 is
/// "1,234,567.891"; "00,000.0": 1 is "00,001.0"). As in Java, a ',' that ends the integer part
/// ("#,", "#,##0,.0") or stands among the fraction digits is malformed, and a ',' may start the
/// pattern (",##0" is "#,##0"). Not supported: a ',' in an exponential pattern (Java's
/// documentation forbids it; JDK 17 reads it, counts its '#' as integer digits and groups nothing)
/// and a grouping size above 127 (JDK 17 then groups nothing). The tool tips' format is the
/// pattern "#,##0.###" itself: NumberFormat.getNumberInstance(Locale.US) is a DecimalFormat of that
/// pattern, rounding HALF_EVEN, which formats every double as the pattern does (the probe
/// decimal-format-grouping of tools/openrocket-probes, which DecimalFormatTests pins).
///
/// The exact path (JDK 17's output, not its documentation): a pattern that groups by 3 with one
/// required integer digit and up to 3 optional fraction digits ("#,##0.###", "#,###.###") formats
/// a value of magnitude up to 2^31 - 1 from the exact value of its double rounded half to even,
/// not from FloatingDecimal's digits: 5e-4, whose double lies above 5e-4, is "0.001" there and
/// "0" with "0.###" (whose digits "50" make a tie). Elsewhere the two agree but on such ties.
/// format() reproduces Java's DecimalFormat.format(double) (NumberFormat.format(double), whose
/// fast path this is), and so JFreeChart's tool tips, which format a double. Java takes the
/// general path, FloatingDecimal's digits, everywhere else: format(Object) of a Double, a Swing
/// NumberFormatter (a JSpinner's NumberEditor, a JFormattedTextField) and MessageFormat's
/// "{0,number}" give "0" for 5e-4 with "#,##0.###" too. A port of those formats with the pattern
/// without its ',' ("0.###"), which never takes the exact path, and groups the digits itself, as
/// the GUI's NumberSpinBox::valueText() does.
class DecimalFormat
{
public:
    /// @throws BugError for a pattern that is malformed (Java: IllegalArgumentException) or uses
    ///         syntax outside the supported subset
    explicit DecimalFormat(std::string_view pattern);

    /// DecimalFormat.format(double).
    [[nodiscard]] std::string format(double value) const;

    /// DecimalFormat.toPattern(): the pattern Java writes for the format's digit counts, which is
    /// not always the pattern it was made from. Without an exponent: one '#' and a '0' for every
    /// required integer digit ("#" for "#" and "##", "#0" for "0", "#0.##" for "#.##", "#.0#" for
    /// ".##"), then the point when there are fraction digits or the point is always shown ("#0."
    /// for "#."), a '0' for every required fraction digit and a '#' for every further one. With an
    /// exponent: as many integer digits as at most, the required ones as '0' ("##0.##E0", "0.#E0"
    /// for "#.#E0"), and "E" with a '0' for every required exponent digit. With grouping, the
    /// integer part has one digit more than the larger of the grouping size and the required
    /// digits, a '#' first, and a ',' before every digit whose place from the point (1 for the
    /// last) is a multiple of the grouping size, the first digit excepted ("#,##0" for "#,##0",
    /// "#0,000" for "0,000", "#,####" for "#,##,###,####", "#,#0" for "##,#0").
    [[nodiscard]] std::string toPattern() const;

    [[nodiscard]] int  getMinimumIntegerDigits() const noexcept { return m_minIntegerDigits; }
    [[nodiscard]] int  getMaximumIntegerDigits() const noexcept { return m_maxIntegerDigits; }
    [[nodiscard]] int  getMinimumFractionDigits() const noexcept { return m_minFractionDigits; }
    [[nodiscard]] int  getMaximumFractionDigits() const noexcept { return m_maxFractionDigits; }
    [[nodiscard]] bool usesExponentialNotation() const noexcept { return m_useExponentialNotation; }
    /// The number of integer digits between two ',' (DecimalFormat.getGroupingSize()); 0 for a
    /// pattern without ',', which groups nothing (isGroupingUsed() false).
    [[nodiscard]] int getGroupingSize() const noexcept { return m_groupingSize; }
    /// Whether the pattern groups its integer digits (DecimalFormat.isGroupingUsed()).
    [[nodiscard]] bool isGroupingUsed() const noexcept { return m_groupingSize > 0; }

private:
    /// Whether format() writes @p magnitude by the exact path (see the class comment).
    [[nodiscard]] bool formatsExactly(double magnitude) const noexcept;

    int  m_minIntegerDigits{1};
    int  m_maxIntegerDigits{0};
    int  m_minFractionDigits{0};
    int  m_maxFractionDigits{0};
    bool m_useExponentialNotation{false};
    int  m_minExponentDigits{0};
    bool m_decimalSeparatorAlwaysShown{false};
    int  m_groupingSize{0};
};

}  // namespace QtRocket
