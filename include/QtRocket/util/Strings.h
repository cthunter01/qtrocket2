#pragma once

#include <concepts>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// Locale-independent text helpers: OpenRocket's TextUtil and StringUtils plus the parsing the
/// .ork reader needs. Every function here treats text as UTF-8 bytes and never consults the C or
/// C++ locale, so the strings written to and read from files are the same on every machine.
namespace QtRocket::Strings
{

/// Decimal places for values shown to the user (TextUtil.DEFAULT_DECIMAL_PLACES).
inline constexpr int kDefaultDecimalPlaces = 3;
/// Decimal places for values written to .ork files (TextUtil.STORAGE_DECIMAL_PLACES).
inline constexpr int kStorageDecimalPlaces = 6;

/// Formats @p value the way OpenRocket stores doubles (TextUtil.doubleToString). A value within
/// MathUtil.EPSILON / 2 of zero gives "0", NaN gives "NaN" and the infinities "Inf" / "-Inf".
/// Otherwise the value's decimal digits, taken as Java's Formatter takes them (an integer below
/// 2^63 exactly, anything else as the shortest digits that read back as the same double), are
/// rounded half-up to @p decimalPlaces decimals, trailing zeros are dropped, and when
/// @p exponentialNotation is set a magnitude below 0.001 or of 10000 and above is written as
/// mantissa + "e" + exponent ("3.142e-5", "3.1e4"). A negative @p decimalPlaces counts as 0.
/// Deviation: from 2^63 (9.2e18) upwards, and for subnormals, OpenRocket on JDK 17 still takes
/// its digits from FloatingDecimal's older algorithm, which often differ from the shortest ones:
/// longer, or not the closest ("8.638e20" for 8.6385e20, here "8.639e20"). The shortest digits
/// are what JDK 21+ (JDK-8300869) prints.
[[nodiscard]] std::string doubleToString(double value, int decimalPlaces, bool exponentialNotation);

/// doubleToString(value, decimalPlaces, true).
[[nodiscard]] std::string doubleToString(double value, int decimalPlaces);

/// doubleToString(value, kDefaultDecimalPlaces, true).
[[nodiscard]] std::string doubleToString(double value);

/// Java's String.format(Locale.ENGLISH, "%.<precision>f", value), which FixedPrecisionUnit
/// formats with: the value's decimal digits, taken as doubleToString() takes them, rounded half-up
/// to @p precision decimals and written in full, trailing zeros included ("1.50"; "0" for
/// precision 0; "100000000000000000000.0" for 1e20). NaN gives "NaN" and the infinities
/// "Infinity" / "-Infinity"; a negative value keeps its sign even when its digits round to zero
/// ("-0.0"), as does a negative zero. A negative @p precision counts as 0. Deviation: the digits
/// of a value from 2^63 up are the shortest ones, as in doubleToString(), so "%.0f" of
/// 6.84232346E19 is "68423234600000000000" here and "68423234599999996000" on JDK 17.
[[nodiscard]] std::string formatFixed(double value, int precision);

/// Java's String.format(Locale.ENGLISH, "%.<precision>e", value): one leading digit, a point and
/// exactly @p precision decimals (no point for precision 0), "e", the exponent's sign and at
/// least two exponent digits ("1.25e+06", "5e-04", "1.00e+100"), the digits rounded half-up as
/// formatFixed() rounds them. NaN, the infinities and the sign are as in formatFixed().
[[nodiscard]] std::string formatScientific(double value, int precision);

/// Java's String.format(Locale.ENGLISH, "%.<precision>g", value) on JDK 17: @p precision
/// significant digits (a precision below 1 counts as 1), rounded half-up, trailing zeros kept.
/// The value rounded to that many digits decides the notation, as java.util.Formatter does: from
/// 10^-4 up to but excluding 10^precision it is written in the fixed notation of formatFixed()
/// with the decimals the significant digits leave ("0.05000", "12.35" and "1235" for precision
/// 4), otherwise in the scientific notation of formatScientific() with precision - 1 decimals
/// ("1.235e+04", "9.999e-05"). Zero is "0" followed by precision - 1 decimals ("0.000"). NaN, the
/// infinities and the sign are as in formatFixed(). The debug dumps of the fin sets format their
/// points with it (FinSet::getPointDescr()).
/// Unlike formatFixed() and formatScientific(), which follow the shortest digits (see
/// doubleToString()), this takes the value's digits from FloatingDecimal::binaryToAscii(value,
/// false), JDK 17's own conversion, and so matches it for every value: also for subnormals
/// ("4.900e-324" for Double.MIN_VALUE, where the shortest digits would give "5.000e-324") and
/// from 15 significant digits on. JDK 21+ prints the shortest digits there.
[[nodiscard]] std::string formatGeneral(double value, int precision);

/// Java's Double.toString(value) as current Java specifies it (the specification of JDK 19 and
/// later, JDK-4511638), the form a double takes in a string concatenation
/// (Material.toStorableString, Tick.toString): "NaN", "Infinity", "-Infinity", "0.0", "-0.0", and
/// for every other value the sign and a decimal that is selected and then written out.
///
/// The decimal: of all decimals that round to the double, the closest of those with the fewest
/// digits, that is the shortest digits that read back as the double. Where the fewest is one
/// digit, the specification takes the closest of those with one or two digits instead. That
/// makes a difference for eight of the smallest subnormals only, among them Double.MIN_VALUE,
/// which is "4.9E-324" (its shortest decimal is 5E-324), and twice that, "9.9E-324"; the
/// others are 10, 12, 14, 16, 18 and 20 times Double.MIN_VALUE ("4.9E-323" to "9.9E-323").
///
/// Its form: a decimal from 0.001 up to but excluding 1e7 as integer digits, a point and at
/// least one fraction digit ("980.0", "0.001", "123456.789"); any other as one digit, a point,
/// at least one fraction digit, "E" and the exponent ("1.0E7", "3.0E-4", "2.6E10"). Every form
/// reads back as the same double.
///
/// Differences from JDK 17, the Java that OpenRocket's releases bundle and that wrote the
/// goldens (its Double.toString() is FloatingDecimal's, ported as
/// FloatingDecimal::toJavaFormatString()). They are the defects of JDK-4511638, which current
/// Java no longer has; JDK 17's text reads back as the same double too:
/// - A whole number from 2^53 up to but excluding 2^63 has 17 or 18 digits there, nearly all
///   the digits it has: "1.15292150460684698E18" for 2^60, which is 1152921504606846976, here
///   "1.152921504606847E18". Most of these numbers differ (three in four of numbers drawn
///   evenly from that range).
/// - For a few other doubles JDK 17's digits are longer than the shortest ones:
///   "4.3368086899420177E-19" for 2^-61 (here "4.336808689942018E-19"),
///   "6.8423234599999996E19" for 6.84232346E19, "9.999999999999999E22" for 1e23 (here
///   "1.0E23"), "1.58E-322" for 32 times Double.MIN_VALUE (here "1.6E-322"). They are powers
///   of two and short decimals of a very large or very small magnitude for the most part: 4 of
///   a million doubles of random bits, and none of 250000 between 1e-8 and 1e12.
/// - From 2^63 upwards JDK 17's digits, where they are as short, are sometimes not the closest
///   (13 of a million doubles of random bits): "3.8189059803482716E25" where this prints
///   "3.8189059803482717E25".
/// - Twice and twenty times Double.MIN_VALUE are "1.0E-323" and "1.0E-322" in JDK 17, here
///   "9.9E-324" and "9.9E-323" (the rule of one or two digits above).
[[nodiscard]] std::string javaDoubleToString(double value);

/// Java's Float.toString(value) as current Java specifies it (JDK 19 and later): the rule and the
/// layout of javaDoubleToString(), applied to the float's own set of decimals that round to it.
/// "1.5", "0.1", "1.0E10", "3.4028235E38", "1.1754944E-38" for Float.MIN_NORMAL; for the smallest
/// subnormals the closest decimal of one or two digits, "1.4E-45" for Float.MIN_VALUE (whose
/// shortest decimal is 1E-45) and "9.8E-45" for seven times it. The .ork writer prints a Float of
/// an extension's configuration (Config) with it.
///
/// Difference from JDK 17, which OpenRocket's releases bundle: its Float.toString() often prints
/// more digits than the shortest ("2.2856919E9" where this prints "2.285692E9",
/// "1.17549435E-38" for Float.MIN_NORMAL, "2.24E-44" for sixteen times Float.MIN_VALUE): about
/// one float in ten of random bits. Every such text reads back as the same float.
[[nodiscard]] std::string javaFloatToString(float value);

/// Parses what Java's Double.parseDouble accepts of the values OpenRocket writes: an optional
/// sign, decimal digits with an optional fraction and exponent ("1.5", ".5", "5.", "1e-5",
/// "-2.5E3"), "NaN", "Infinity" and OpenRocket's own "Inf", each with an optional sign, and
/// whitespace (characters at or below U+0020) at either end. Anything else, including a partial
/// match such as "1.5x", hexadecimal floats and Java's "1.0d" suffixes, gives nullopt. A literal
/// below the smallest subnormal double ("1e-400") gives the zero of its sign, as in Java; one
/// above the largest double ("1e999") gives nullopt where Java gives an infinity.
[[nodiscard]] std::optional<double> parseDouble(std::string_view text) noexcept;

/// Java's Double.parseDouble exactly: whitespace (characters at or below U+0020) trimmed at
/// either end, an optional sign, then "NaN", "Infinity", a decimal number (digits with an
/// optional point and fraction, at least one digit, and an optional exponent: "1.5", ".5", "5.",
/// "-2.5E3", "1e+05") or a hexadecimal one with a binary exponent ("0x1.8p1", "0X.8P-3"), either
/// number optionally followed by one of f, F, d, D ("1.5d", which parses as a double all the
/// same). The result is correctly rounded; a magnitude above the largest double gives an
/// infinity and one below the smallest subnormal a zero, each with the sign. Anything else,
/// OpenRocket's "Inf" included, gives nullopt (Java's NumberFormatException).
[[nodiscard]] std::optional<double> javaParseDouble(std::string_view text) noexcept;

/// Parses a decimal integer as Java's Integer.parseInt does: an optional sign and digits only, no
/// whitespace, and nullopt when the value does not fit an int.
[[nodiscard]] std::optional<int> parseInt(std::string_view text) noexcept;

/// StringUtils.convertToDouble: parses a number written with either a dot or a comma as the
/// decimal separator, taking the last of them as the separator and the others as thousands
/// separators ("1.500,61" and "1,500.61" both give 1500.61), then parses the result with
/// javaParseDouble() (Double.parseDouble), so it fails the same way.
[[nodiscard]] std::optional<double> convertToDouble(std::string_view text);

/// Java's String.trim(): @p text without leading and trailing characters at or below U+0020. The
/// result views the caller's characters, so a temporary std::string cannot be trimmed (the view
/// would dangle once it is destroyed): that overload is deleted.
[[nodiscard]] std::string_view trim(std::string_view text) noexcept;
template <std::same_as<std::string> String>
std::string_view trim(const String&& text) = delete;

/// StringUtils.isEmpty: true when @p text trims to nothing.
[[nodiscard]] bool isEmpty(std::string_view text) noexcept;

/// ASCII letters lower-cased; every other byte, including UTF-8 sequences, is kept as it is
/// (Java's toLowerCase(Locale.ENGLISH) also folds non-ASCII letters).
[[nodiscard]] std::string toLower(std::string_view text);

/// ASCII letters upper-cased; every other byte, including UTF-8 sequences, is kept as it is
/// (Java's toUpperCase() also folds non-ASCII letters, "ß" becoming "SS").
[[nodiscard]] std::string toUpper(std::string_view text);

/// text.replaceAll("\\s+", " ").trim(): every run of Java regex whitespace (space, tab, \n,
/// \x0B, \f, \r) becomes one space, then characters at or below U+0020 are trimmed at either end
/// as trim() does. OpenRocket normalises motor comments this way before digesting or comparing
/// them.
[[nodiscard]] std::string collapseWhitespace(std::string_view text);

/// True when @p a and @p b are the same once ASCII letters are lower-cased as toLower() does;
/// every other byte must match exactly (Java's equalsIgnoreCase also folds non-ASCII letters;
/// see javaEqualsIgnoreCase()).
[[nodiscard]] bool equalsIgnoreAsciiCase(std::string_view a, std::string_view b) noexcept;

// The Java String operations below read UTF-8 text as the String it stands for: its code points,
// and for compareTo and hashCode their UTF-16 code units (a code point above U+FFFF is a
// surrogate pair). A byte that does not start a well-formed UTF-8 sequence reads as U+FFFD, as
// Java's decoder replaces it.

/// The code points of UTF-8 @p text, what String.codePoints() gives for the String.
[[nodiscard]] std::u32string toCodePoints(std::string_view text);

/// The UTF-8 encoding of @p codePoints, the inverse of toCodePoints() for well-formed text; a
/// surrogate or a value beyond U+10FFFF is written as U+FFFD.
[[nodiscard]] std::string fromCodePoints(std::u32string_view codePoints);

/// The String Java's UTF-8 decoder (InputStreamReader, JDK 17's sun.nio.cs.UTF_8) makes of the
/// bytes @p text, encoded back to UTF-8: well-formed text, a byte-order mark included, comes back
/// unchanged, and each malformed sequence becomes one U+FFFD. The decoder's rules decide how many
/// bytes a malformed sequence spans: one for a byte that cannot start a sequence (0x80..0xC1,
/// 0xF5..0xFF), or when the second byte is no continuation byte or is out of range for the lead
/// (E0 80..9F, F0 80..8F, F4 90..BF); the lead and its valid continuation bytes when a later byte
/// is missing or wrong ("\xE2\x82" before an ASCII byte is one U+FFFD); all three bytes of an
/// encoded surrogate (ED A0..BF xx, as in CESU-8); and, at the end of @p text, whatever is left
/// of a sequence that was well-formed so far.
[[nodiscard]] std::string toValidUtf8(std::string_view text);

/// The UTF-8 encoding of ISO-8859-1 (Latin-1) @p bytes: every byte is the code point of the same
/// value, as Java's ISO-8859-1 decoder reads it (so "\xE9" becomes "\xC3\xA9", U+00E9).
[[nodiscard]] std::string latin1ToUtf8(std::string_view bytes);

/// String.equalsIgnoreCase: the same length, and every pair of characters equal after
/// Character.toUpperCase and then Character.toLowerCase (JDK 17's Unicode 13 case data). Beyond
/// ASCII this matches "µm" with "μm" (U+00B5 and U+03BC), "Ölpapier" with "ölpapier", and the
/// Kelvin sign (U+212A) with "k", the long s (U+017F) with "s", U+0130 and U+0131 with "i".
[[nodiscard]] bool javaEqualsIgnoreCase(std::string_view a, std::string_view b) noexcept;

/// The case fold javaEqualsIgnoreCase() compares: every code point of @p text replaced by
/// Character.toLowerCase(Character.toUpperCase(c)), as UTF-8 (a malformed byte becomes U+FFFD).
/// Two strings are javaEqualsIgnoreCase() exactly when their folds are equal, so the fold keys
/// hash codes and maps that must agree with it. It is String.toLowerCase(Locale.ENGLISH) except
/// for the lower-case letters that fold to another one (the micro sign U+00B5 gives U+03BC, the
/// long s U+017F gives "s", final sigma U+03C2 gives U+03C3) and for toLowerCase's special cases
/// (U+0130 gives "i", not "i" U+0307; a final capital sigma gives U+03C3, not U+03C2).
[[nodiscard]] std::string javaCaseFold(std::string_view text);

/// String.compareTo: the difference of the first differing UTF-16 code units, else of the
/// lengths in code units. This orders a code point above U+FFFF (a surrogate pair, D800-DFFF)
/// before U+E000-U+FFFF, where the UTF-8 bytes order it after.
[[nodiscard]] int javaCompareTo(std::string_view a, std::string_view b) noexcept;

/// String.hashCode: h = 31 * h + unit over the UTF-16 code units, wrapping as a Java int.
[[nodiscard]] int javaHashCode(std::string_view text) noexcept;

/// String.length(): the number of UTF-16 code units (a code point above U+FFFF counts twice).
[[nodiscard]] std::size_t javaLength(std::string_view text) noexcept;

/// Java's String.format("%<width>s", text): @p text right-aligned in @p width UTF-16 code units
/// (javaLength()), so padded with width - javaLength(text) spaces in front, and unchanged when it
/// is at least that long. std::format's "{:>N}" pads to an estimated display width instead, in
/// which an East Asian wide character or an emoji counts as two columns.
[[nodiscard]] std::string javaPadLeft(std::string_view text, std::size_t width);

/// The code point at @p position of UTF-8 @p text, read as toCodePoints() reads it (a byte that
/// does not start a well-formed sequence reads alone as U+FFFD), and moves @p position past it.
/// @p position must be below text.size().
[[nodiscard]] char32_t nextCodePoint(std::string_view text, std::size_t& position) noexcept;

/// Character.isLetterOrDigit(codePoint) of JDK 17 (Unicode 13.0): true for the general categories
/// Lu, Ll, Lt, Lm, Lo and Nd. "ª", "µ" and "º" are letters; "²" (No), "Ⅰ" (Nl), "×" (Sm), the
/// no-break space and U+FFFD are neither letters nor digits.
[[nodiscard]] bool javaIsLetterOrDigit(char32_t codePoint) noexcept;

/// Character.getType(codePoint) == NON_SPACING_MARK (general category Mn) of JDK 17, such as the
/// combining acute accent U+0301.
[[nodiscard]] bool javaIsNonSpacingMark(char32_t codePoint) noexcept;

/// Character.isWhitespace(codePoint) of JDK 17 (Unicode 13.0): the separators of Unicode (the
/// general categories Zs, Zl and Zp) but the no-break spaces U+00A0, U+2007 and U+202F, and the
/// controls tab, line feed, U+000B, form feed, carriage return and U+001C to U+001F. The zero
/// width space U+200B and U+0085 are no white space.
[[nodiscard]] bool javaIsWhitespace(char32_t codePoint) noexcept;

/// String.isBlank(): whether @p text is empty or only white space, javaIsWhitespace() of every
/// code point as nextCodePoint() reads it (a malformed byte reads as U+FFFD, no white space).
/// So a text of em spaces (U+2003) is blank, one with a no-break space is not.
[[nodiscard]] bool javaIsBlank(std::string_view text) noexcept;

/// Whether Java's regex boundary \b matches at @p index (0 to size()) of the text whose code
/// points are @p codePoints, as JDK 17's Pattern (without UNICODE_CHARACTER_CLASS) decides it for
/// a matcher over the whole text: exactly one of the code points before and at @p index is a
/// word character. A word character is '_', a letter or digit (javaIsLetterOrDigit()), or a
/// non-spacing mark whose nearest preceding code point that is not one is a letter or digit ('_'
/// is no such base). Java looks for that base over UTF-16 code units, so a code point above
/// U+FFFF met on the way (the non-spacing mark before @p index itself included) ends the search
/// without a base. Note that \b is not \w's boundary: "×", "—", "·" and the no-break space end a
/// word, while "é" and "µ" do not.
[[nodiscard]] bool javaRegexWordBoundary(std::u32string_view codePoints,
                                         std::size_t         index) noexcept;

/// String.toCharArray(): the UTF-16 code units of the String, javaLength() of them (a code
/// point above U+FFFF becomes its surrogate pair, a malformed byte U+FFFD). The preset digest
/// needs them for DataOutputStream.writeBytes, which writes the low byte of each.
[[nodiscard]] std::u16string toUtf16(std::string_view text);

/// Collator.getInstance(Locale.US).compare(a, b) with the strength set to PRIMARY, which
/// OpenRocket sorts manufacturer names and motor designations with: -1, 0 or 1. Case and accents
/// are ignored ("AeroTech" equals "aerotech", "été" equals "ete"), expansions apply ("Æ" equals
/// "ae", "ß" equals "ss"), and spaces, hyphens and control characters are ignorable ("a-b"
/// equals "ab") while most other punctuation is not ("a.b" sorts before "ab"); characters the
/// rules do not map (CJK, for one) sort after all mapped ones by UTF-16 code unit, as there. It is
/// JavaCollator::compare(a, b, JavaCollator::Strength::PRIMARY): Collator.getInstance(Locale.US)
/// and the default locale's Collator.getInstance() are one collator in en_US, and the weights are
/// JDK 17's, generated from the JDK (util/JavaCollator.h).
[[nodiscard]] int javaPrimaryCollatorCompare(std::string_view a, std::string_view b);

/// Splits at every @p separator, keeping empty fields: "a,,b" gives {"a", "", "b"} and "" gives
/// {""}.
[[nodiscard]] std::vector<std::string> split(std::string_view text, char separator);

/// Java's String.split(String) for a one-character separator: as split(), but trailing empty
/// fields are dropped, so "a,,b,," gives {"a", "", "b"} and "," gives {} (no fields at all);
/// text without the separator gives {text}, so "" gives {""}.
[[nodiscard]] std::vector<std::string> splitJava(std::string_view text, char separator);

/// The .ork spelling of a Java enum constant that OpenRocket's DocumentConfig.findEnum() matches
/// against: the constant's name with ASCII letters lower-cased and every '_' removed
/// ("UPPER_IGNITION" gives "upperignition"). DesignType.getStorableString() and the stage
/// separation saver write exactly this.
[[nodiscard]] std::string toOrkEnumName(std::string_view enumName);

/// DocumentConfig.findEnum()'s test for one constant: @p text, trimmed as String.trim() does,
/// equals toOrkEnumName(@p enumName). Note that the plain lower-cased name the savers write for
/// some enums ("mirror_xy") does not match a name with an underscore, exactly as in OpenRocket.
[[nodiscard]] bool orkEnumNameMatches(std::string_view text, std::string_view enumName);

/// StringUtils.join: the values formatted with std::format("{}") and separated by @p separator;
/// an empty range gives "". Deviation: OpenRocket omits the separator after a leading empty
/// element; here every element is separated.
template <std::ranges::input_range Range>
    requires std::formattable<std::ranges::range_reference_t<const Range&>, char>
[[nodiscard]] std::string join(std::string_view separator, const Range& values)
{
    std::string out;
    bool        first = true;
    for (const auto& value : values)
    {
        if (!first)
        {
            out.append(separator);
        }
        first = false;
        std::format_to(std::back_inserter(out), "{}", value);
    }
    return out;
}

/// TextUtil.hexString: the bytes as lowercase hexadecimal, two characters per byte, no
/// separators ("" for no bytes). OpenRocket's bytesToHex gives the same string.
[[nodiscard]] std::string hexString(std::span<const std::byte> bytes);

/// TextUtil.asciiBytes: the US-ASCII encoding of UTF-8 @p text, with every non-ASCII code point
/// replaced by '?' as Java's encoder does.
[[nodiscard]] std::vector<std::byte> asciiBytes(std::string_view text);

/// TextUtil.escapeXML: escapes &, <, >, " as entities and ', DEL and every control character
/// except tab, newline and carriage return as numeric references ("&#39;"), byte by byte (a byte
/// of a UTF-8 sequence passes as it is). The result is NOT always well-formed XML, whatever
/// OpenRocket's comment says: XML 1.0 allows no reference to a control character other than tab,
/// newline and carriage return, so "&#1;" makes a document that OpenRocket's parser and QtRocket's
/// loader both refuse; neither are invalid UTF-8 nor U+FFFE and U+FFFF taken care of. The .ork
/// writer therefore does not hand it such text (OrkWriter::escape()).
[[nodiscard]] std::string escapeXml(std::string_view text);

/// StringUtils.escapeHtml: escapes &, <, >, " and ' and turns newlines into "<br>".
[[nodiscard]] std::string escapeHtml(std::string_view text);

/// @p text, which a design's file gave (a name, a warning that quotes one), as a part of
/// QtRocket's own HTML: '&' and '<' as entities, so that no tag and no entity of its own is left
/// in it. '>' and quotes stay as they are (OpenRocket escapes nothing in these texts, and the
/// goldens hold them), so it may stand between tags only, never in an attribute.
[[nodiscard]] std::string escapeMarkup(std::string_view text);

/// The plain text of @p html, a line of QtRocket's own HTML around texts that went through
/// escapeMarkup(): its tags removed (removeHtmlTags()) and those texts as they were before.
[[nodiscard]] std::string withoutMarkup(std::string_view html);

/// StringUtils.escapeCSV: quotes @p text, doubling its quotes, when it holds a quote, a comma, a
/// carriage return or a newline; otherwise returns it unchanged.
[[nodiscard]] std::string escapeCsv(std::string_view text);

/// StringUtils.removeHTMLTags: removes every "<...>" run; a '<' without a closing '>' is kept.
[[nodiscard]] std::string removeHtmlTags(std::string_view text);

}  // namespace QtRocket::Strings
