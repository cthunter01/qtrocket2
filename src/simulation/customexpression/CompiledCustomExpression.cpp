#include "QtRocket/simulation/customexpression/CompiledCustomExpression.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CustomExpressionSupport.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFlight.h"
#include "QtRocket/simulation/customexpression/CustomExpressionFunctions.h"
#include "QtRocket/simulation/customexpression/IndexExpression.h"
#include "QtRocket/simulation/customexpression/RangeExpression.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Exp4jCalculable.h"
#include "QtRocket/util/Exp4jExpressionBuilder.h"
#include "QtRocket/util/Exp4jVariable.h"

// The port of CustomExpression.setExpression(), subTimeIndexes(), subTimeRanges(), evaluate()
// and evaluateDouble() (CustomExpression.java:90-171, :380-450). Java finds the sub-expressions
// with the regular expressions variableRegex() + "\\[[^:]*?\\]" and variableRegex() +
// "\\[[^\\]]*:.*?\\]", whose variableRegex() is "(" + the symbols joined by '|' + ")"; the
// matching here does what those patterns do with symbols taken literally (OpenRocket bug 147),
// without std::regex. The texts are UTF-8: a symbol (well-formed UTF-8) can only match at the
// start of a character, as in Java's UTF-16.

namespace QtRocket
{
namespace
{

/// Which of Java's two patterns.
enum class SubExpressionKind : std::uint8_t
{
    INDEX,  ///< symbol + "\[[^:]*?\]"
    RANGE,  ///< symbol + "\[[^\]]*:.*?\]"
};

/// A match of a pattern: the matched text, the symbol it starts with and what lies between its
/// brackets.
struct SubExpressionMatch
{
    std::string text;
    std::string symbol;
    std::string inner;
};

/// Whether @p text holds a line terminator of Java's regular expressions ('.' matches none of
/// them): \n, \r, U+0085, U+2028 and U+2029.
[[nodiscard]] bool hasLineTerminator(std::string_view text) noexcept
{
    return text.find_first_of("\n\r") != std::string_view::npos || text.contains("\xC2\x85") ||
           text.contains("\xE2\x80\xA8") || text.contains("\xE2\x80\xA9");
}

/// The match of the @p kind pattern at @p at of @p text with @p symbol as its symbol, if any.
[[nodiscard]] std::optional<SubExpressionMatch> matchAt(std::string_view text, std::size_t at,
                                                        std::string_view  symbol,
                                                        SubExpressionKind kind)
{
    if (!text.substr(at).starts_with(symbol))
    {
        return std::nullopt;
    }
    const std::size_t open = at + symbol.size();
    if (open >= text.size() || text[open] != '[')
    {
        return std::nullopt;
    }
    // Both patterns end at the first ']' after the '[': the index's lazy [^:]*? stops there, the
    // range's [^\]]* cannot pass it and its lazy .*? stops there.
    const std::size_t close = text.find(']', open + 1);
    if (close == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view inner = text.substr(open + 1, close - open - 1);
    const std::size_t      colon = inner.rfind(':');
    if (kind == SubExpressionKind::INDEX)
    {
        // [^:]*? cannot pass a ':' to the ']'.
        if (colon != std::string_view::npos)
        {
            return std::nullopt;
        }
    }
    else if (colon == std::string_view::npos || hasLineTerminator(inner.substr(colon + 1)))
    {
        // The ':' the greedy [^\]]* backs off to is the last one; the lazy .*? after it cannot
        // pass a line terminator, and backing off to an earlier ':' leaves it in the way.
        return std::nullopt;
    }
    return SubExpressionMatch{.text   = std::string(text.substr(at, close + 1 - at)),
                              .symbol = std::string(symbol),
                              .inner  = std::string(inner)};
}

/// Matcher.find() of the @p kind pattern over @p text, all the matches from left to right: at
/// each position the symbols are tried in their order (the alternatives of variableRegex()), and
/// the next search starts after a match.
[[nodiscard]] std::vector<SubExpressionMatch> findMatches(std::string_view             text,
                                                          std::span<const std::string> symbols,
                                                          SubExpressionKind            kind)
{
    std::vector<SubExpressionMatch> matches;
    std::size_t                     at = 0;
    while (at < text.size())
    {
        std::optional<SubExpressionMatch> match;
        for (const std::string& symbol : symbols)
        {
            match = matchAt(text, at, symbol, kind);
            if (match)
            {
                break;
            }
        }
        if (match)
        {
            at += match->text.size();
            matches.push_back(std::move(*match));
        }
        else
        {
            ++at;
        }
    }
    return matches;
}

/// String.replace(target, replacement): every occurrence of @p target in @p text, from left to
/// right and without overlaps.
[[nodiscard]] std::string replaceAll(std::string_view text, std::string_view target,
                                     std::string_view replacement)
{
    std::string replaced;
    std::size_t from = 0;
    for (std::size_t at = text.find(target); at != std::string_view::npos;
         at             = text.find(target, from))
    {
        replaced.append(text.substr(from, at - from));
        replaced.append(replacement);
        from = at + target.size();
    }
    replaced.append(text.substr(from));
    return replaced;
}

/// The names of the sub-expressions of a text (see the class comment, "Deviations").
class SubExpressionNames
{
public:
    SubExpressionNames(std::string_view text, std::span<const FlightDataType* const> documentTypes)
    {
        // Every sub-expression holds a '[' of the text of its own, so there are at most as many
        // as the text has '['; names of one length are no prefix of each other.
        const auto  brackets = static_cast<std::size_t>(std::ranges::count(text, '['));
        std::size_t largest  = brackets == 0 ? 0 : brackets - 1;
        while (largest >= 10)
        {
            largest /= 10;
            ++m_width;
        }
        for (m_prefix = "$";; m_prefix += '$')
        {
            if (isFree(text, documentTypes))
            {
                return;
            }
        }
    }

    /// The name of the sub-expression @p index.
    [[nodiscard]] std::string name(std::size_t index) const
    {
        const std::string digits = std::to_string(index);
        return m_prefix + std::string(m_width > digits.size() ? m_width - digits.size() : 0, '0') +
               digits;
    }

private:
    /// Whether no name of the current prefix occurs in @p text (the prefix followed by a digit)
    /// or is a symbol of the document (the prefix followed by m_width digits).
    [[nodiscard]] bool isFree(std::string_view                       text,
                              std::span<const FlightDataType* const> types) const
    {
        for (char digit = '0'; digit <= '9'; ++digit)
        {
            if (text.contains(m_prefix + digit))
            {
                return false;
            }
        }
        return std::ranges::none_of(types, [this](const FlightDataType* type) {
            const std::string_view symbol = type->getSymbol();
            return symbol.size() == m_prefix.size() + m_width && symbol.starts_with(m_prefix) &&
                   std::ranges::all_of(symbol.substr(m_prefix.size()),
                                       [](char c) { return c >= '0' && c <= '9'; });
        });
    }

    std::string m_prefix;
    std::size_t m_width{1};
};

/// The name given to the sub-expression @p text, made by @p make the first time.
template <class Make>
[[nodiscard]] std::string nameFor(std::vector<std::pair<std::string, std::string>>& named,
                                  const std::string& text, const SubExpressionNames& names,
                                  Make&& make)
{
    const auto found = std::ranges::find(named, text, &std::pair<std::string, std::string>::first);
    if (found != named.end())
    {
        return found->second;
    }
    std::string name = names.name(named.size());
    named.emplace_back(text, name);
    std::forward<Make>(make)(name);
    return name;
}

}  // namespace

CompiledCustomExpression::CompiledCustomExpression(std::string                  substituted,
                                                   std::vector<IndexExpression> indexes,
                                                   std::vector<RangeExpression> ranges,
                                                   Result<Exp4jCalculable>      program)
  : m_substituted(std::move(substituted)),
    m_indexes(std::move(indexes)),
    m_ranges(std::move(ranges)),
    m_program(std::move(program))
{
}

CompiledCustomExpression CompiledCustomExpression::compile(
    const CustomExpression& expression, std::span<const FlightDataType* const> documentTypes)
{
    const std::string&             original = expression.getExpressionString();
    const std::vector<std::string> symbols =
        Detail::documentSymbolsExcept(documentTypes, expression.getSymbol());
    const SubExpressionNames                         names(original, documentTypes);
    std::vector<std::pair<std::string, std::string>> named;
    std::vector<IndexExpression>                     indexes;
    std::vector<RangeExpression>                     ranges;

    // Replace any indexed variables (subTimeIndexes(): the matches of the original text, each
    // replaced in the text as it stands).
    std::string substituted = original;
    for (const SubExpressionMatch& match : findMatches(original, symbols, SubExpressionKind::INDEX))
    {
        const std::string name = nameFor(named, match.text, names, [&](const std::string& n) {
            indexes.emplace_back(n, match.symbol, match.inner, documentTypes);
        });
        substituted            = replaceAll(substituted, match.text, name);
    }
    // subTimeRanges(): the matches of the text the indexes were replaced in, split at the first
    // ':'.
    const std::string withIndexes = substituted;
    for (const SubExpressionMatch& match :
         findMatches(withIndexes, symbols, SubExpressionKind::RANGE))
    {
        const std::string name = nameFor(named, match.text, names, [&](const std::string& n) {
            const std::size_t colon = match.inner.find(':');
            ranges.emplace_back(n, match.symbol, match.inner.substr(0, colon),
                                match.inner.substr(colon + 1), documentTypes);
        });
        substituted            = replaceAll(substituted, match.text, name);
    }

    Exp4jExpressionBuilder builder(substituted);
    for (const std::string& symbol : symbols)
    {
        builder.withVariable(Exp4jVariable{symbol});
    }
    for (const auto& [text, name] : named)
    {
        builder.withVariable(Exp4jVariable{name});
    }
    builder.withCustomFunctions(CustomExpressionFunctions::functions());
    builder.withOptions(CustomExpressionFunctions::engineOptions());
    Result<Exp4jCalculable> program = builder.build();
    return {std::move(substituted), std::move(indexes), std::move(ranges), std::move(program)};
}

Result<double> CompiledCustomExpression::evaluateValue(const CustomExpressionFlight& flight) const
{
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    if (!m_program)
    {
        // buildExpression() gives null for a text that does not parse: Variable("Unknown").
        if (Detail::isCaughtBuildFailure(m_program.error()))
        {
            return kNaN;
        }
        return std::unexpected(m_program.error());
    }

    // Evaluate any sub expressions and set associated variables in the calculable, then every
    // type's last value by its symbol (later values replace earlier ones of the same name).
    std::vector<Exp4jVariable> values;
    values.reserve(m_indexes.size() + m_ranges.size() + flight.lastValues().size());
    for (const IndexExpression& index : m_indexes)
    {
        Result<Exp4jVariable> value = index.evaluate(flight);
        if (!value)
        {
            return std::unexpected(std::move(value.error()));
        }
        values.push_back(std::move(*value));
    }
    for (const RangeExpression& range : m_ranges)
    {
        Result<Exp4jVariable> value = range.evaluate(flight);
        if (!value)
        {
            return std::unexpected(std::move(value.error()));
        }
        values.push_back(std::move(*value));
    }
    values.insert(values.end(), flight.lastValues().begin(), flight.lastValues().end());

    const Result<Exp4jVariable> result = m_program->calculate(values);
    if (!result)
    {
        if (Detail::isCaughtCalculationFailure(result.error()))
        {
            return kNaN;
        }
        return std::unexpected(result.error());
    }
    return result->doubleValue();
}

double CompiledCustomExpression::evaluateDouble(const CustomExpressionFlight& flight) const
{
    // OpenRocket bug 152: a failure Java's evaluate() does not catch fails the simulation there.
    const Result<double> value = evaluateValue(flight);
    if (!value || std::isinf(*value))
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return *value;
}

double CompiledCustomExpression::evaluateDouble(const SimulationStatus& status) const
{
    return evaluateDouble(CustomExpressionFlight(status));
}

}  // namespace QtRocket
