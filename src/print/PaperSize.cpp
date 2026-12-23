#include "QtRocket/print/PaperSize.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

constexpr std::array<std::string_view, 2> kTabloidAlternatives{"Tabloid", "ANSI B"};
constexpr std::array<std::string_view, 2> kLetterAlternatives{"Letter", "ANSI A"};

/// getDefaultForCountry()'s letterCountries.
constexpr std::array<std::string_view, 14> kLetterCountries{
    "BZ", "CA", "CL", "CO", "CR", "SV", "GT", "MX", "NI", "PA", "PH", "PR", "US", "VE"};

[[nodiscard]] constexpr bool isAsciiLetter(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/// Whether @p c is a line terminator to Java's regex '.' (without DOTALL or UNIX_LINES).
[[nodiscard]] constexpr bool isRegexLineTerminator(char32_t c) noexcept
{
    // U+0085 (NEL), U+2028 (LINE SEPARATOR) and U+2029 (PARAGRAPH SEPARATOR) too
    return c == U'\n' || c == U'\r' || c == char32_t{0x0085} || c == char32_t{0x2028} ||
           c == char32_t{0x2029};
}

/// Java regex \s (without UNICODE_CHARACTER_CLASS): [ \t\n\x0B\f\r].
[[nodiscard]] constexpr bool isRegexWhitespace(char32_t c) noexcept
{
    return c == U' ' || c == U'\t' || c == U'\n' || c == U'\x0B' || c == U'\f' || c == U'\r';
}

/// line.matches("^\\s*(#.*|$)"): white space, then nothing, or '#' and characters '.' matches.
[[nodiscard]] bool isBlankOrComment(std::u32string_view line) noexcept
{
    std::size_t index = 0;
    while (index < line.size() && isRegexWhitespace(line[index]))
    {
        ++index;
    }
    if (index == line.size())
    {
        return true;
    }
    if (line[index] != U'#')
    {
        return false;
    }
    for (++index; index < line.size(); ++index)
    {
        if (isRegexLineTerminator(line[index]))
        {
            return false;
        }
    }
    return true;
}

}  // namespace

std::string_view paperSizeName(PaperSize size) noexcept
{
    switch (size)
    {
        case PaperSize::A1:
            return "A1";
        case PaperSize::A2:
            return "A2";
        case PaperSize::A3:
            return "A3";
        case PaperSize::A4:
            return "A4";
        case PaperSize::A5:
            return "A5";
        case PaperSize::ANSI_D:
            return "ANSI_D";
        case PaperSize::ANSI_C:
            return "ANSI_C";
        case PaperSize::TABLOID:
            return "TABLOID";
        case PaperSize::LEGAL:
            return "LEGAL";
        case PaperSize::LETTER:
            return "LETTER";
    }
    return "A4";  // not reached: the switch covers every size
}

std::optional<PaperSize> paperSizeFromName(std::string_view name) noexcept
{
    for (const PaperSize size : kAllPaperSizes)
    {
        if (paperSizeName(size) == name)
        {
            return size;
        }
    }
    return std::nullopt;
}

std::string_view displayName(PaperSize size) noexcept
{
    switch (size)
    {
        case PaperSize::A1:
            return "A1";
        case PaperSize::A2:
            return "A2";
        case PaperSize::A3:
            return "A3";
        case PaperSize::A4:
            return "A4";
        case PaperSize::A5:
            return "A5";
        case PaperSize::ANSI_D:
            return "ANSI D";
        case PaperSize::ANSI_C:
            return "ANSI C";
        case PaperSize::TABLOID:
            return "Tabloid (ANSI B)";
        case PaperSize::LEGAL:
            return "Legal";
        case PaperSize::LETTER:
            return "Letter (ANSI A)";
    }
    return "A4";  // not reached
}

std::span<const std::string_view> alternativeNames(PaperSize size) noexcept
{
    switch (size)
    {
        case PaperSize::TABLOID:
            return kTabloidAlternatives;
        case PaperSize::LETTER:
            return kLetterAlternatives;
        case PaperSize::A1:
        case PaperSize::A2:
        case PaperSize::A3:
        case PaperSize::A4:
        case PaperSize::A5:
        case PaperSize::ANSI_D:
        case PaperSize::ANSI_C:
        case PaperSize::LEGAL:
            return {};
    }
    return {};  // not reached
}

PageSize paperPageSize(PaperSize size) noexcept
{
    // iText's PageSize constants (RectangleReadOnly(width, height)); ANSI D and C are
    // new Rectangle(22 * POINTS_PER_INCH, 34 * POINTS_PER_INCH) and (17 * 72, 22 * 72).
    switch (size)
    {
        case PaperSize::A1:
            return {.width = 1684.0F, .height = 2384.0F, .rotation = 0};
        case PaperSize::A2:
            return {.width = 1191.0F, .height = 1684.0F, .rotation = 0};
        case PaperSize::A3:
            return {.width = 842.0F, .height = 1191.0F, .rotation = 0};
        case PaperSize::A4:
            return {.width = 595.0F, .height = 842.0F, .rotation = 0};
        case PaperSize::A5:
            return {.width = 420.0F, .height = 595.0F, .rotation = 0};
        case PaperSize::ANSI_D:
            return {.width = 1584.0F, .height = 2448.0F, .rotation = 0};
        case PaperSize::ANSI_C:
            return {.width = 1224.0F, .height = 1584.0F, .rotation = 0};
        case PaperSize::TABLOID:
            return {.width = 792.0F, .height = 1224.0F, .rotation = 0};
        case PaperSize::LEGAL:
            return {.width = 612.0F, .height = 1008.0F, .rotation = 0};
        case PaperSize::LETTER:
            return {.width = 612.0F, .height = 792.0F, .rotation = 0};
    }
    return {.width = 595.0F, .height = 842.0F, .rotation = 0};  // not reached
}

std::optional<PaperSize> paperSizeFromString(std::optional<std::string_view> text)
{
    if (!text.has_value())
    {
        return std::nullopt;
    }
    const std::string_view trimmed = Strings::trim(*text);
    for (const PaperSize size : kAllPaperSizes)
    {
        if (Strings::javaEqualsIgnoreCase(displayName(size), trimmed))
        {
            return size;
        }
        for (const std::string_view alternative : alternativeNames(size))
        {
            if (Strings::javaEqualsIgnoreCase(alternative, trimmed))
            {
                return size;
            }
        }
    }
    return std::nullopt;
}

std::optional<PaperSize> defaultPaperSizeForCountry(
    std::optional<std::string_view> country) noexcept
{
    // country.matches("^[a-zA-Z][a-zA-Z]$")
    if (!country.has_value() || country->size() != 2 || !isAsciiLetter((*country)[0]) ||
        !isAsciiLetter((*country)[1]))
    {
        return std::nullopt;
    }
    const auto upper = [](char c) {
        return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
    };
    const std::array<char, 2> code{upper((*country)[0]), upper((*country)[1])};
    const std::string_view    upperCountry{code.data(), code.size()};
    for (const std::string_view letterCountry : kLetterCountries)
    {
        if (letterCountry == upperCountry)
        {
            return PaperSize::LETTER;
        }
    }
    return PaperSize::A4;
}

std::string papersizeFilePath(std::optional<std::string_view> paperconf)
{
    return std::string(paperconf.value_or(kEtcPapersizePath));
}

std::optional<PaperSize> paperSizeFromPapersizeFile(std::optional<std::string_view> fileText)
{
    if (!fileText.has_value())
    {
        return std::nullopt;
    }
    const std::u32string text = Strings::toCodePoints(Strings::toValidUtf8(*fileText));
    // BufferedReader.readLine(): a line ends at "\n", "\r" or "\r\n"; the text after the last
    // terminator is a line when it is not empty.
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = start;
        while (end < text.size() && text[end] != U'\n' && text[end] != U'\r')
        {
            ++end;
        }
        const std::u32string_view line = std::u32string_view(text).substr(start, end - start);
        if (!isBlankOrComment(line))
        {
            return paperSizeFromString(Strings::fromCodePoints(line));
        }
        if (end < text.size() && text[end] == U'\r' && end + 1 < text.size() &&
            text[end + 1] == U'\n')
        {
            ++end;
        }
        start = end + 1;
    }
    return std::nullopt;
}

PaperSize defaultPaperSizeFor(std::optional<std::string_view> environmentText,
                              std::optional<std::string_view> papersizeFileText,
                              std::optional<std::string_view> userCountry,
                              std::optional<std::string_view> localeCountry)
{
    if (const std::optional<PaperSize> size = paperSizeFromString(environmentText))
    {
        return *size;
    }
    if (const std::optional<PaperSize> size = paperSizeFromPapersizeFile(papersizeFileText))
    {
        return *size;
    }
    if (const std::optional<PaperSize> size = defaultPaperSizeForCountry(userCountry))
    {
        return *size;
    }
    if (const std::optional<PaperSize> size = defaultPaperSizeForCountry(localeCountry))
    {
        return *size;
    }
    return PaperSize::A4;
}

}  // namespace QtRocket
