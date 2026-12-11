#include "QtRocket/util/ExpressionParser.h"

#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

#include "ExpressionParserTables.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"
#include "QtRocket/util/Strings.h"

// The port follows OpenRocket's ExpressionParser.parse() and modify(); the expression they hand
// over goes to the engine util/Exp4jExpressionBuilder (OpenRocket's copy of exp4j), as
// ExpressionBuilder(modified).build().calculate().getDoubleValue(), without variables and custom
// functions and with the engine's fixes off. Every exception Java throws on the way
// (InvalidExpressionException, UnparsableExpressionException, NumberFormatException,
// EmptyStackException, IllegalArgumentException, StringIndexOutOfBoundsException,
// ClassCastException, NullPointerException) is caught by ExpressionParser.parse(), so each one is
// an Error here.

namespace QtRocket
{
namespace
{

/// Java's String: UTF-16 code units.
using JavaString = std::u16string;

/// Chars.FRACTION, U+2044 FRACTION SLASH.
constexpr char16_t kFractionSlash = 0x2044;

/// The cause of a failure; parse() puts the text in front of it.
[[nodiscard]] std::unexpected<Error> invalid(
    std::string reason, std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::PARSE, std::move(reason), where);
}

// -----------------------------------------------------------------------------------------------
// What java.lang.Character and java.util.regex say about a char (ExpressionParserTables.h)

[[nodiscard]] constexpr bool isAsciiDigit(char16_t c) noexcept
{
    return c >= u'0' && c <= u'9';
}

/// [0-9.] of java.util.regex; \d is [0-9] there without UNICODE_CHARACTER_CLASS.
[[nodiscard]] constexpr bool isDigitOrPoint(char16_t c) noexcept
{
    return isAsciiDigit(c) || c == u'.';
}

/// \s of java.util.regex without UNICODE_CHARACTER_CLASS: [ \t\n\x0B\f\r].
[[nodiscard]] constexpr bool isRegexSpace(char16_t c) noexcept
{
    return c == u' ' || c == u'\t' || c == u'\n' || c == 0x000B || c == u'\f' || c == u'\r';
}

/// The line terminators of java.util.regex, which '.' does not match (no DOTALL, no
/// UNIX_LINES): \n, \r, U+0085 NEXT LINE, U+2028 LINE SEPARATOR and U+2029 PARAGRAPH
/// SEPARATOR.
[[nodiscard]] constexpr bool isLineTerminator(char16_t c) noexcept
{
    return c == u'\n' || c == u'\r' || c == 0x0085 || c == 0x2028 || c == 0x2029;
}

/// The ASCII digit of the value of Character.getNumericValue(c) when that is 0 to 9.
[[nodiscard]] std::optional<char16_t> javaDigitOf(char16_t c) noexcept
{
    for (const Detail::JavaDigitRun& run : Detail::kJavaDigitRuns)
    {
        if (c < run.first)
        {
            break;
        }
        if (c <= run.last)
        {
            return static_cast<char16_t>(u'0' + run.firstValue + (c - run.first));
        }
    }
    return std::nullopt;
}

/// The end of the run of chars from @p begin for which @p predicate holds.
template <class Predicate>
[[nodiscard]] std::size_t skipWhile(const JavaString& text, std::size_t begin,
                                    Predicate predicate) noexcept
{
    std::size_t end = begin;
    while (end < text.size() && predicate(text[end]))
    {
        ++end;
    }
    return end;
}

// -----------------------------------------------------------------------------------------------
// ExpressionParser.modify()

/// The loop at the start of modify(): a char whose numeric value is 0 to 9 becomes that ASCII
/// digit, Chars.FRACTION '/', and DECIMAL_SEPARATOR or ',' a '.'. The DECIMAL_SEPARATOR and
/// MINUS_SIGN of en_US are '.' and '-' (the class comment says why en_US), so the replacements of
/// '.' and of the minus sign by '-' change nothing.
void normalizeChars(JavaString& text) noexcept
{
    for (char16_t& c : text)
    {
        if (const std::optional<char16_t> digit = javaDigitOf(c))
        {
            c = *digit;
        }
        if (c == kFractionSlash)
        {
            c = u'/';
        }
        if (c == u',')
        {
            c = u'.';
        }
    }
}

/// A match of the mixed-fraction pattern and what replaces it.
struct MixedFraction
{
    /// Where the match ends.
    std::size_t end;
    /// "($1+$2/$3)".
    JavaString replacement;
};

/// The match of "(\d+)\s+(\d+)\s*/\s*(\d+)(?![\d.])" at @p begin, if any (the look-behind is the
/// caller's). Each group and each run of whitespace takes the whole run of its kind: a shorter one
/// would leave the pattern a char it cannot take next, so the greedy match is the only one.
[[nodiscard]] std::optional<MixedFraction> matchMixedFraction(const JavaString& text,
                                                              std::size_t       begin)
{
    const std::size_t wholeEnd = skipWhile(text, begin, isAsciiDigit);
    if (wholeEnd == begin)
    {
        return std::nullopt;
    }
    const std::size_t numeratorBegin = skipWhile(text, wholeEnd, isRegexSpace);
    if (numeratorBegin == wholeEnd)
    {
        return std::nullopt;
    }
    const std::size_t numeratorEnd = skipWhile(text, numeratorBegin, isAsciiDigit);
    const std::size_t slash        = skipWhile(text, numeratorEnd, isRegexSpace);
    if (numeratorEnd == numeratorBegin || slash == text.size() || text[slash] != u'/')
    {
        return std::nullopt;
    }
    const std::size_t denominatorBegin = skipWhile(text, slash + 1, isRegexSpace);
    const std::size_t denominatorEnd   = skipWhile(text, denominatorBegin, isAsciiDigit);
    if (denominatorEnd == denominatorBegin ||
        (denominatorEnd < text.size() && isDigitOrPoint(text[denominatorEnd])))
    {
        return std::nullopt;
    }
    JavaString replacement = u"(";
    replacement.append(text, begin, wholeEnd - begin);
    replacement.push_back(u'+');
    replacement.append(text, numeratorBegin, numeratorEnd - numeratorBegin);
    replacement.push_back(u'/');
    replacement.append(text, denominatorBegin, denominatorEnd - denominatorBegin);
    replacement.push_back(u')');
    return MixedFraction{.end = denominatorEnd, .replacement = std::move(replacement)};
}

/// exp.replaceAll("(?<![\\d.])(\\d+)\\s+(\\d+)\\s*/\\s*(\\d+)(?![\\d.])", "($1+$2/$3)"):
/// std::regex has no look-behind, so the match is written out. As replaceAll does, the search
/// goes on after each match, and the look-behind looks at the text, never at a replacement.
[[nodiscard]] JavaString replaceMixedFractions(const JavaString& text)
{
    JavaString  out;
    std::size_t at = 0;
    while (at < text.size())
    {
        if (at == 0 || !isDigitOrPoint(text[at - 1]))
        {
            if (std::optional<MixedFraction> match = matchMixedFraction(text, at))
            {
                out += match->replacement;
                at = match->end;
                continue;
            }
        }
        out.push_back(text[at]);
        ++at;
    }
    return out;
}

/// exp.matches(".*[0-9.]\\s+[0-9.].*"): somewhere a [0-9.], a run of \s and another [0-9.], with
/// every line terminator of the text (which '.' does not match) inside that run.
[[nodiscard]] bool hasExcessSpace(const JavaString& text) noexcept
{
    std::optional<std::size_t> firstTerminator;
    std::size_t                lastTerminator = 0;
    for (std::size_t at = 0; at < text.size(); ++at)
    {
        if (isLineTerminator(text[at]))
        {
            if (!firstTerminator)
            {
                firstTerminator = at;
            }
            lastTerminator = at;
        }
    }
    for (std::size_t at = 0; at < text.size(); ++at)
    {
        if (!isDigitOrPoint(text[at]))
        {
            continue;
        }
        const std::size_t next = skipWhile(text, at + 1, isRegexSpace);
        if (next == at + 1 || next == text.size() || !isDigitOrPoint(text[next]))
        {
            continue;
        }
        if (!firstTerminator || (*firstTerminator > at && lastTerminator < next))
        {
            return true;
        }
    }
    return false;
}

/// ExpressionParser.modify().
[[nodiscard]] Result<JavaString> modify(JavaString text)
{
    normalizeChars(text);
    JavaString replaced = replaceMixedFractions(text);
    if (hasExcessSpace(replaced))
    {
        return invalid("the expression contains excess space");
    }
    return replaced;
}

/// ExpressionParser.parse() of a text in Java's chars: modify(), then exp4j's
/// ExpressionBuilder(modified).build().calculate().getDoubleValue(). The engine's limit of
/// brackets is kMaxDepth; its fixes stay off (they change nothing here: modify() leaves no ',',
/// and there are no custom functions).
[[nodiscard]] Result<double> parseJavaString(JavaString text)
{
    Result<JavaString> modified = modify(std::move(text));
    if (!modified)
    {
        return std::unexpected(std::move(modified.error()));
    }
    const Exp4jExpressionBuilder::Options options{.maxBracketDepth = ExpressionParser::kMaxDepth};
    const Result<Exp4jCalculable>         calculable =
        Exp4jExpressionBuilder(std::move(*modified)).withOptions(options).build();
    if (!calculable)
    {
        return std::unexpected(calculable.error());
    }
    const Result<Exp4jVariable> value = calculable->calculate();
    if (!value)
    {
        return std::unexpected(value.error());
    }
    return value->doubleValue();
}

}  // namespace

Result<double> ExpressionParser::parse(std::string_view expression)
{
    if (expression.size() > kMaxLength)
    {
        return fail(ErrorCode::PARSE,
                    std::format("Invalid expression: longer than {} bytes", kMaxLength));
    }
    if (Strings::toValidUtf8(expression) != expression)
    {
        return fail(ErrorCode::PARSE, "Invalid expression: the text is not valid UTF-8");
    }
    Result<double> value = parseJavaString(Strings::toUtf16(expression));
    if (!value)
    {
        value.error().message =
            std::format("Invalid expression: {} ({})", expression, value.error().message);
    }
    return value;
}

}  // namespace QtRocket
