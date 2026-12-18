#include "dialogs/optimization/OptimizationSavePathPins.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QChar>
#include <QString>

#include <gtest/gtest.h>

#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/util/Strings.h"
#include "dialogs/optimization/OptimizationSavePathProbeTranscript.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The hexadecimal digits of the transcript's escape of a character (a backslash, 'u', four
/// digits).
constexpr std::size_t kUnicodeEscapeDigits = 4;

/// The character of the hexadecimal @p digits of an escape of a character; nullopt when they are
/// not kUnicodeEscapeDigits hexadecimal digits.
[[nodiscard]] std::optional<char16_t> escapedCharacterOf(std::string_view digits)
{
    constexpr std::string_view kHexDigits = "0123456789abcdef";
    constexpr unsigned int     kRadix     = 16;
    if (digits.size() != kUnicodeEscapeDigits)
    {
        return std::nullopt;
    }
    unsigned int code = 0;
    for (const char digit : digits)
    {
        const std::size_t value = kHexDigits.find(digit);
        if (value == std::string_view::npos)
        {
            return std::nullopt;
        }
        code = (code * kRadix) + static_cast<unsigned int>(value);
    }
    return static_cast<char16_t>(code);
}

/// The text the transcript's @p escaped stands for (OptimizationSavePathProbe's escape(): a
/// backslash and 't' a tab, two backslashes one, a backslash, 'u' and four hexadecimal digits the
/// UTF-8 of that character); nullopt for another escape.
[[nodiscard]] std::optional<std::string> unescapedTranscriptText(std::string_view escaped)
{
    std::string text;
    for (std::size_t index = 0; index < escaped.size(); ++index)
    {
        if (escaped[index] != '\\')
        {
            text += escaped[index];
            continue;
        }
        const std::string_view escape = escaped.substr(index + 1);
        if (escape.starts_with('t') || escape.starts_with('\\'))
        {
            text += escape.starts_with('t') ? '\t' : '\\';
            ++index;
            continue;
        }
        const std::optional<char16_t> character =
            escape.starts_with('u') ? escapedCharacterOf(escape.substr(1, kUnicodeEscapeDigits))
                                    : std::nullopt;
        if (!character.has_value())
        {
            return std::nullopt;
        }
        text += QtStrings::toUtf8(QString(QChar(*character)));
        index += 1 + kUnicodeEscapeDigits;
    }
    return text;
}

/// The value of @p key in @p line (" key=value", the value up to the next space); nullopt when the
/// line has none.
[[nodiscard]] std::optional<std::string_view> wordAfter(std::string_view line, std::string_view key)
{
    const std::string marker = " " + std::string(key) + "=";
    const std::size_t at     = line.find(marker);
    if (at == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view rest = line.substr(at + marker.size());
    return rest.substr(0, rest.find(' '));
}

/// The quoted value of @p key in @p line (" key=\"value\""), unescaped; nullopt when the line has
/// none.
[[nodiscard]] std::optional<std::string> quotedAfter(std::string_view line, std::string_view key)
{
    const std::string marker = " " + std::string(key) + "=\"";
    const std::size_t at     = line.find(marker);
    if (at == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view rest = line.substr(at + marker.size());
    const std::size_t      end  = rest.find('"');
    if (end == std::string_view::npos)
    {
        return std::nullopt;
    }
    return unescapedTranscriptText(rest.substr(0, end));
}

/// @p word as a whole number (Integer.parseInt()); nullopt when it is none.
[[nodiscard]] std::optional<int> wholeNumberOf(std::optional<std::string_view> word)
{
    return word.has_value() ? Strings::parseInt(*word) : std::nullopt;
}

/// @p word as Java's Boolean.toString() writes it; nullopt when it is neither "true" nor "false".
[[nodiscard]] std::optional<bool> truthOf(std::optional<std::string_view> word)
{
    if (word == std::optional<std::string_view>("true"))
    {
        return true;
    }
    if (word == std::optional<std::string_view>("false"))
    {
        return false;
    }
    return std::nullopt;
}

/// The CSV options of a SHOWN or CHOSEN line; nullopt when the line does not hold them all.
[[nodiscard]] std::optional<CsvOptionValues> csvOptionsOf(std::string_view line)
{
    const std::optional<std::string> separator   = quotedAfter(line, "separator");
    const std::optional<std::string> comment     = quotedAfter(line, "comment");
    const std::optional<int>         decimals    = wholeNumberOf(wordAfter(line, "decimals"));
    const std::optional<bool>        exponential = truthOf(wordAfter(line, "exponential"));
    const std::optional<bool>        header      = truthOf(wordAfter(line, "header"));
    if (!separator.has_value() || !comment.has_value() || !decimals.has_value() ||
        !exponential.has_value() || !header.has_value())
    {
        return std::nullopt;
    }
    CsvOptionValues options;
    options.fieldSeparator      = QtStrings::fromUtf8(*separator);
    options.commentCharacter    = QtStrings::fromUtf8(*comment);
    options.decimalPlaces       = *decimals;
    options.exponentialNotation = *exponential;
    options.commentOptions      = {*header};
    return options;
}

/// Reads a CASE line (its name the first word after "CASE ", the example up to " optimizer=")
/// into a new case of @p cases; whether it was of that form.
[[nodiscard]] bool readCaseLine(std::string_view line, std::vector<SavePathCasePin>& cases)
{
    const std::string_view                rest   = line.substr(std::string_view("CASE ").size());
    const std::optional<std::string_view> golden = wordAfter(line, "golden");
    const std::size_t                     from   = line.find(" example=");
    const std::size_t                     to     = line.find(" optimizer=");
    if (!golden.has_value() || from == std::string_view::npos || to == std::string_view::npos ||
        to < from)
    {
        return false;
    }
    const std::size_t exampleAt = from + std::string_view(" example=").size();
    cases.push_back({.name               = std::string(rest.substr(0, rest.find(' '))),
                     .golden             = std::string(*golden),
                     .example            = std::string(line.substr(exampleAt, to - exampleAt)),
                     .minimum            = false,
                     .maximum            = false,
                     .fragileModifiers   = -1,
                     .fragileStabilities = -1,
                     .fragileValues      = -1,
                     .saves              = {}});
    return true;
}

/// Reads a STABILITY or FRAGILE line into @p pin; whether it was of its form.
[[nodiscard]] bool readCaseFacts(std::string_view line, SavePathCasePin& pin)
{
    if (line.starts_with("STABILITY "))
    {
        const std::optional<bool> minimum = truthOf(wordAfter(line, "minimum"));
        const std::optional<bool> maximum = truthOf(wordAfter(line, "maximum"));
        pin.minimum                       = minimum.value_or(false);
        pin.maximum                       = maximum.value_or(false);
        return minimum.has_value() && maximum.has_value();
    }
    const std::optional<int> modifiers   = wholeNumberOf(wordAfter(line, "modifiers"));
    const std::optional<int> stabilities = wholeNumberOf(wordAfter(line, "stabilities"));
    const std::optional<int> values      = wholeNumberOf(wordAfter(line, "values"));
    pin.fragileModifiers                 = modifiers.value_or(-1);
    pin.fragileStabilities               = stabilities.value_or(-1);
    pin.fragileValues                    = values.value_or(-1);
    return modifiers.has_value() && stabilities.has_value() && values.has_value();
}

/// Whether the END line @p line closes @p save: its name, and the lines and bytes of its text,
/// which ends with a newline and holds no carriage return.
[[nodiscard]] bool closesTheSave(std::string_view line, const SavePathPin& save)
{
    const std::string_view rest  = line.substr(std::string_view("END ").size());
    const auto             lines = static_cast<std::size_t>(std::ranges::count(save.text, '\n'));
    return rest.substr(0, rest.find(' ')) == save.name &&
           wholeNumberOf(wordAfter(line, "lines")) == std::optional<int>(static_cast<int>(lines)) &&
           wholeNumberOf(wordAfter(line, "bytes")) ==
               std::optional<int>(static_cast<int>(save.text.size())) &&
           wordAfter(line, "newline-at-end") == std::optional<std::string_view>("true") &&
           wordAfter(line, "carriage-returns") == std::optional<std::string_view>("0");
}

/// Reads a line of a SAVE block (SAVE, SHOWN, CHOSEN, FILE, CSV| and END) into @p pin's saves;
/// whether it was of its form.
[[nodiscard]] bool readSaveLine(std::string_view line, SavePathCasePin& pin)
{
    if (line.starts_with("SAVE "))
    {
        pin.saves.push_back({.name   = std::string(line.substr(std::string_view("SAVE ").size())),
                             .shown  = {},
                             .chosen = {},
                             .text   = {}});
        return true;
    }
    if (pin.saves.empty())
    {
        return false;
    }
    SavePathPin& save = pin.saves.back();
    if (line.starts_with("SHOWN ") || line.starts_with("CHOSEN "))
    {
        const std::optional<CsvOptionValues> options = csvOptionsOf(line);
        (line.starts_with("SHOWN ") ? save.shown : save.chosen) =
            options.value_or(CsvOptionValues());
        return options.has_value();
    }
    if (line.starts_with("CSV|"))
    {
        const std::optional<std::string> text =
            unescapedTranscriptText(line.substr(std::string_view("CSV|").size()));
        save.text += text.value_or(std::string()) + "\n";
        return text.has_value();
    }
    if (line.starts_with("FILE "))
    {
        return line.substr(std::string_view("FILE ").size()) == save.name + ".csv";
    }
    return line.starts_with("END ") && closesTheSave(line, save);
}

/// Reads @p line of the transcript into @p cases; whether it was of the transcript's form.
[[nodiscard]] bool readTranscriptLine(std::string_view line, std::vector<SavePathCasePin>& cases)
{
    if (line.starts_with("CASE "))
    {
        return readCaseLine(line, cases);
    }
    if (cases.empty())
    {
        return false;
    }
    // What the probe printed of the dialog's choices and history: the tests read them from the
    // goldens' case.
    if (line.starts_with("PARAMETER ") || line.starts_with("MODIFIER ") ||
        line.starts_with("HISTORY "))
    {
        return true;
    }
    if (line.starts_with("STABILITY ") || line.starts_with("FRAGILE "))
    {
        return readCaseFacts(line, cases.back());
    }
    return readSaveLine(line, cases.back());
}

}  // namespace

std::vector<SavePathCasePin> optimizationSavePathCases()
{
    std::vector<SavePathCasePin> cases;
    for (std::size_t index = 0; index < kOptimizationSavePathProbeTranscript.size(); ++index)
    {
        const std::string_view line = kOptimizationSavePathProbeTranscript.at(index);
        if (!readTranscriptLine(line, cases))
        {
            ADD_FAILURE() << "line " << index + 1
                          << " of the optimization-save-path transcript: " << line;
        }
    }
    return cases;
}

SavePathCasePin optimizationSavePathCase(std::string_view name)
{
    for (SavePathCasePin& pin : optimizationSavePathCases())
    {
        if (pin.name == name)
        {
            return std::move(pin);
        }
    }
    ADD_FAILURE() << "the optimization-save-path probe has no case " << name;
    return {};
}

SavePathPin optimizationSavePath(std::string_view name)
{
    for (SavePathCasePin& pin : optimizationSavePathCases())
    {
        for (SavePathPin& save : pin.saves)
        {
            if (save.name == name)
            {
                return std::move(save);
            }
        }
    }
    ADD_FAILURE() << "the optimization-save-path probe has no save " << name;
    return {};
}

}  // namespace QtRocket::Gui::Test
