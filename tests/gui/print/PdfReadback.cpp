#include "print/PdfReadback.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QChar>
#include <QString>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui::Test
{

namespace
{

constexpr std::string_view kDigits     = "0123456789";
constexpr std::string_view kHexDigits  = "0123456789abcdef";
constexpr std::string_view kWhiteSpace = std::string_view("\0\t\n\f\r ", 6);
/// What ends a name, a number or a keyword besides white space.
constexpr std::string_view kDelimiters = "()<>[]{}/%";

[[nodiscard]] std::unexpected<Error> damaged(
    std::string message, std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::PARSE, std::move(message), where);
}

/// The value of the hexadecimal digit @p digit, or nothing.
[[nodiscard]] std::optional<int> hexValue(char digit)
{
    const std::size_t value = kHexDigits.find(Strings::toLower(std::string_view(&digit, 1)));
    return value == std::string_view::npos ? std::nullopt : std::optional(static_cast<int>(value));
}

/// A PDF object's value.
struct Value
{
    enum class Kind
    {
        /// true, false, null, or what is none of the others.
        KEYWORD,
        NUMBER,
        NAME,
        STRING,
        ARRAY,
        DICTIONARY,
        REFERENCE,
    };

    Kind kind{Kind::KEYWORD};
    /// The keyword, the number as written, the name without its '/' or the string's bytes.
    std::string text;
    /// The number of the object a REFERENCE names.
    std::size_t object{0};
    /// A DICTIONARY's keys, each the name of the item at the same place.
    std::vector<std::string> keys;
    /// The items of an ARRAY or a DICTIONARY.
    std::vector<Value> items;

    /// The value of @p key in a DICTIONARY, or null.
    [[nodiscard]] const Value* find(std::string_view key) const
    {
        const auto place = std::ranges::find(keys, key);
        return place == keys.end()
                   ? nullptr
                   : &items[static_cast<std::size_t>(std::ranges::distance(keys.begin(), place))];
    }

    /// Whether the DICTIONARY has the name @p name under @p key.
    [[nodiscard]] bool isNamed(std::string_view key, std::string_view name) const
    {
        const Value* const value = find(key);
        return value != nullptr && value->kind == Kind::NAME && value->text == name;
    }
};

/// Reads PDF objects from a place of the file on. The first thing that is not as it must be is
/// kept in problem(), and from then on nothing is read.
class Parser
{
public:
    Parser(std::string_view file, std::size_t position) : m_file(file), m_position(position)
    {
        if (position > file.size())
        {
            refuse(std::format("the offset {} is beyond the end", position));
        }
    }

    /// What was not as it must be, empty when all was read.
    [[nodiscard]] const std::string& problem() const noexcept { return m_problem; }

    /// Reads @p token after white space, if it is there.
    [[nodiscard]] bool take(std::string_view token)
    {
        skipBlanks();
        if (!rest().starts_with(token))
        {
            return false;
        }
        m_position += token.size();
        return true;
    }

    void expect(std::string_view token)
    {
        if (!take(token))
        {
            refuse(std::format("'{}' is missing at {}", token, m_position));
        }
    }

    /// Reads a number without a sign or a point.
    [[nodiscard]] std::size_t integer()
    {
        skipBlanks();
        const std::string_view      digits = takeWhile(kDigits);
        const std::optional<double> number = Strings::parseDouble(digits);
        if (!number.has_value())
        {
            refuse(std::format("a number is missing at {}", m_position));
            return 0;
        }
        return static_cast<std::size_t>(*number);
    }

    /// Reads @p count bytes as they are.
    [[nodiscard]] std::string_view bytes(std::size_t count)
    {
        if (count > rest().size())
        {
            refuse(std::format("{} bytes are missing at {}", count, m_position));
            return {};
        }
        const std::string_view text = rest().substr(0, count);
        m_position += count;
        return text;
    }

    /// Reads any object.
    [[nodiscard]] Value value(int depth = 0)
    {
        constexpr int kDeepest = 32;
        if (depth > kDeepest)
        {
            refuse(std::format("objects are nested too deeply at {}", m_position));
            return {};
        }
        if (take("<<"))
        {
            return dictionary(depth);
        }
        if (take("["))
        {
            return array(depth);
        }
        if (take("("))
        {
            return literalString();
        }
        if (take("<"))
        {
            return hexadecimalString();
        }
        if (take("/"))
        {
            return {.kind = Value::Kind::NAME, .text = name(), .keys = {}, .items = {}};
        }
        return numberOrKeyword();
    }

    /// Reads white space and comments.
    void skipBlanks()
    {
        takeWhile(kWhiteSpace);
        while (rest().starts_with('%'))
        {
            m_position += std::min(rest().find_first_of("\r\n"), rest().size());
            takeWhile(kWhiteSpace);
        }
    }

private:
    [[nodiscard]] std::string_view rest() const { return m_file.substr(m_position); }

    void refuse(std::string problem)
    {
        if (m_problem.empty())
        {
            m_problem = std::move(problem);
        }
        m_position = m_file.size();
    }

    std::string_view takeWhile(std::string_view set)
    {
        const std::size_t      count = std::min(rest().find_first_not_of(set), rest().size());
        const std::string_view text  = rest().substr(0, count);
        m_position += count;
        return text;
    }

    /// Reads up to the next white space or delimiter.
    std::string_view takeToken()
    {
        const std::size_t count = std::min(
            {rest().find_first_of(kWhiteSpace), rest().find_first_of(kDelimiters), rest().size()});
        const std::string_view text = rest().substr(0, count);
        m_position += count;
        return text;
    }

    /// Reads the rest of a name, "#41" in it as the character of the code 0x41.
    [[nodiscard]] std::string name()
    {
        const std::string_view written = takeToken();
        std::string            text;
        for (std::size_t place = 0; place < written.size(); ++place)
        {
            const std::optional<int> code =
                written[place] == '#' ? hexPair(written.substr(place + 1)) : std::nullopt;
            text.push_back(code.has_value() ? static_cast<char>(*code) : written[place]);
            place += code.has_value() ? 2U : 0U;
        }
        return text;
    }

    /// The byte the first two hexadecimal digits of @p text write, or nothing.
    [[nodiscard]] static std::optional<int> hexPair(std::string_view text)
    {
        constexpr int kBase = 16;
        if (text.size() < 2)
        {
            return std::nullopt;
        }
        const std::optional<int> high = hexValue(text[0]);
        const std::optional<int> low  = hexValue(text[1]);
        if (!high.has_value() || !low.has_value())
        {
            return std::nullopt;
        }
        return (*high * kBase) + *low;
    }

    /// Reads a number, a reference ("3 0 R") or a keyword.
    [[nodiscard]] Value numberOrKeyword()
    {
        const std::string_view token = takeToken();
        if (token.empty())
        {
            refuse(std::format("an object is missing at {}", m_position));
            return {};
        }
        if (token.find_first_not_of("0123456789+-.") != std::string_view::npos)
        {
            return {.text = std::string(token), .keys = {}, .items = {}};
        }
        Value number{
            .kind = Value::Kind::NUMBER, .text = std::string(token), .keys = {}, .items = {}};
        if (token.find_first_not_of(kDigits) == std::string_view::npos)
        {
            const std::size_t after = m_position;
            takeWhile(kWhiteSpace);
            const std::string_view generation = takeWhile(kDigits);
            takeWhile(kWhiteSpace);
            if (!generation.empty() && takeToken() == "R")
            {
                number.kind = Value::Kind::REFERENCE;
                number.object =
                    static_cast<std::size_t>(Strings::parseDouble(number.text).value_or(0.0));
                return number;
            }
            m_position = after;
        }
        return number;
    }

    /// Reads the rest of an array.
    [[nodiscard]] Value array(int depth)
    {
        Value result{.kind = Value::Kind::ARRAY, .text = {}, .keys = {}, .items = {}};
        while (m_problem.empty() && !take("]"))
        {
            result.items.push_back(value(depth + 1));
        }
        return result;
    }

    /// Reads the rest of a dictionary.
    [[nodiscard]] Value dictionary(int depth)
    {
        Value result{.kind = Value::Kind::DICTIONARY, .text = {}, .keys = {}, .items = {}};
        while (m_problem.empty() && !take(">>"))
        {
            expect("/");
            std::string key = name();
            if (result.find(key) != nullptr)
            {
                refuse(std::format("the key {} is there twice before {}", key, m_position));
            }
            result.keys.push_back(std::move(key));
            result.items.push_back(value(depth + 1));
        }
        return result;
    }

    /// Reads the rest of a hexadecimal string: a digit without a second one is followed by a 0.
    [[nodiscard]] Value hexadecimalString()
    {
        std::string digits;
        while (m_problem.empty() && !take(">"))
        {
            const std::string_view digit = bytes(1);
            if (!digit.empty() && !hexValue(digit.front()).has_value())
            {
                refuse(std::format("a hexadecimal digit is missing at {}", m_position));
            }
            digits.append(digit);
        }
        digits.append(digits.size() % 2, '0');
        Value result{.kind = Value::Kind::STRING, .text = {}, .keys = {}, .items = {}};
        for (std::size_t place = 0; place < digits.size(); place += 2)
        {
            const std::string_view pair = std::string_view(digits).substr(place);
            result.text.push_back(static_cast<char>(hexPair(pair).value_or(0)));
        }
        return result;
    }

    /// Reads the rest of a literal string.
    [[nodiscard]] Value literalString()
    {
        Value result{.kind = Value::Kind::STRING, .text = {}, .keys = {}, .items = {}};
        int   open = 1;
        while (m_problem.empty())
        {
            const std::string_view next = bytes(1);
            if (next == "\\")
            {
                result.text.append(escaped());
                continue;
            }
            open += next == "(" ? 1 : 0;
            open -= next == ")" ? 1 : 0;
            if (open == 0)
            {
                break;
            }
            result.text.append(next == "\r" ? endOfLine() : next);
        }
        return result;
    }

    /// The end of a line in a literal string is one line feed, however it is written: reads the
    /// line feed after a carriage return.
    [[nodiscard]] std::string_view endOfLine()
    {
        m_position += rest().starts_with('\n') ? 1U : 0U;
        return "\n";
    }

    /// Reads what follows a backslash in a literal string: the characters it stands for.
    [[nodiscard]] std::string escaped()
    {
        constexpr std::string_view kOctalDigits = "01234567";
        constexpr std::size_t      kMostDigits  = 3;
        constexpr int              kOctalBase   = 8;
        constexpr std::string_view kLetters     = "nrtbf";
        constexpr std::string_view kMeanings    = "\n\r\t\b\f";

        int               code = 0;
        const std::size_t digits =
            std::min({rest().find_first_not_of(kOctalDigits), rest().size(), kMostDigits});
        if (digits > 0)
        {
            for (const char digit : bytes(digits))
            {
                code = (code * kOctalBase) + (digit - '0');
            }
            return {static_cast<char>(code)};
        }
        const std::string_view next = bytes(1);
        if (next == "\r" || next == "\n")
        {
            // A line that goes on in the next one.
            static_cast<void>(next == "\r" ? endOfLine() : next);
            return {};
        }
        const std::size_t letter = next.empty() ? std::string_view::npos : kLetters.find(next);
        return std::string(letter == std::string_view::npos ? next : kMeanings.substr(letter, 1));
    }

    std::string_view m_file;
    std::size_t      m_position;
    std::string      m_problem;
};

/// The objects of a file by their numbers, each as its newest version.
using Objects = std::map<std::size_t, Value>;

/// The value @p value, or what it refers to; null for null and for an object that is not there.
[[nodiscard]] const Value* resolved(const Objects& objects, const Value* value)
{
    if (value == nullptr || value->kind != Value::Kind::REFERENCE)
    {
        return value;
    }
    const auto object = objects.find(value->object);
    return object == objects.end() ? nullptr : &object->second;
}

/// The dictionary under @p key of @p owner, or null.
[[nodiscard]] const Value* dictionaryOf(const Objects& objects, const Value& owner,
                                        std::string_view key)
{
    const Value* const value = resolved(objects, owner.find(key));
    return value != nullptr && value->kind == Value::Kind::DICTIONARY ? value : nullptr;
}

/// The cross-reference sections of a file, and its newest trailer.
struct CrossReferences
{
    /// The newest entry of each object: its place, or nothing for one that is free.
    std::map<std::size_t, std::optional<std::size_t>> places;
    Value                                             trailer;
    int                                               sectionCount{0};
};

/// Reads the object @p object at @p place: its value, a stream's dictionary for a stream.
[[nodiscard]] Result<Value> objectAt(std::string_view file, std::size_t object, std::size_t place)
{
    // The number stands at the very place, without white space before it.
    if (place > file.size() || !file.substr(place).starts_with(std::format("{} 0 obj", object)))
    {
        return damaged(std::format("the object {} is not at {}", object, place));
    }
    Parser parser(file, place);
    static_cast<void>(parser.integer());
    static_cast<void>(parser.integer());
    parser.expect("obj");
    Value value = parser.value();
    if (!parser.take("stream"))
    {
        parser.expect("endobj");
    }
    if (!parser.problem().empty())
    {
        return damaged(std::format("the object {}: {}", object, parser.problem()));
    }
    return value;
}

/// Reads the entry of 20 bytes @p entry of the object @p object in @p file into @p references,
/// unless a newer section has one.
[[nodiscard]] Result<void> readEntry(std::string_view file, std::size_t object,
                                     std::string_view entry, CrossReferences& references)
{
    constexpr std::size_t kOffsetSize     = 10;
    constexpr std::size_t kGenerationSize = 5;
    constexpr std::size_t kGeneration     = kOffsetSize + 1;
    constexpr std::size_t kState          = kGeneration + kGenerationSize + 1;

    const std::string_view offset     = entry.substr(0, kOffsetSize);
    const std::string_view generation = entry.substr(kGeneration, kGenerationSize);
    const char             state      = entry[kState];
    const std::string_view end        = entry.substr(kState + 1);
    if (offset.find_first_not_of(kDigits) != std::string_view::npos ||
        generation.find_first_not_of(kDigits) != std::string_view::npos ||
        entry[kOffsetSize] != ' ' || entry[kState - 1] != ' ' || (state != 'n' && state != 'f') ||
        (end != " \n" && end != " \r" && end != "\r\n"))
    {
        return damaged(std::format("the cross-reference entry of the object {}", object));
    }
    if (state == 'f')
    {
        references.places.try_emplace(object, std::nullopt);
        return {};
    }
    const auto place = static_cast<std::size_t>(Strings::parseDouble(offset).value_or(0.0));
    if (const Result<Value> value = objectAt(file, object, place); !value.has_value())
    {
        return std::unexpected(value.error());
    }
    references.places.try_emplace(object, place);
    return {};
}

/// Reads the cross-reference section at @p offset into @p references: the /Prev of its trailer.
[[nodiscard]] Result<std::optional<std::size_t>> readSection(std::string_view file,
                                                             std::size_t      offset,
                                                             CrossReferences& references)
{
    constexpr std::size_t kEntrySize = 20;
    if (offset > file.size() || !file.substr(offset).starts_with("xref"))
    {
        return damaged(std::format("there is no cross-reference section at {}", offset));
    }
    Parser parser(file, offset);
    parser.expect("xref");
    while (parser.problem().empty() && !parser.take("trailer"))
    {
        const std::size_t first = parser.integer();
        const std::size_t count = parser.integer();
        parser.skipBlanks();
        for (std::size_t index = 0; index < count && parser.problem().empty(); ++index)
        {
            const std::string_view entry = parser.bytes(kEntrySize);
            if (entry.empty())
            {
                break;
            }
            const Result<void> read = readEntry(file, first + index, entry, references);
            if (!read.has_value())
            {
                return std::unexpected(read.error());
            }
        }
    }
    Value trailer = parser.value();
    parser.expect("startxref");
    if (!parser.problem().empty())
    {
        return damaged(
            std::format("the cross-reference section at {}: {}", offset, parser.problem()));
    }
    const Value* const         previous = trailer.find("Prev");
    std::optional<std::size_t> older;
    if (previous != nullptr)
    {
        older = static_cast<std::size_t>(Strings::parseDouble(previous->text).value_or(0.0));
    }
    if (references.sectionCount == 0)
    {
        references.trailer = std::move(trailer);
    }
    ++references.sectionCount;
    return older;
}

/// Reads the sections of @p file from the last "startxref" on.
[[nodiscard]] Result<CrossReferences> readCrossReferences(std::string_view file)
{
    const std::size_t start = file.rfind("startxref");
    if (start == std::string_view::npos)
    {
        return damaged("there is no startxref");
    }
    Parser parser(file, start);
    parser.expect("startxref");
    const std::size_t newest = parser.integer();
    if (!parser.problem().empty())
    {
        return damaged("the startxref has no offset");
    }
    const std::size_t end = file.find("%%EOF", start);
    if (end == std::string_view::npos)
    {
        return damaged("the end is missing");
    }

    CrossReferences            references;
    std::set<std::size_t>      seen;
    std::optional<std::size_t> offset = newest;
    while (offset.has_value())
    {
        if (!seen.insert(*offset).second)
        {
            return damaged("the cross-reference sections lead back to one before");
        }
        const Result<std::optional<std::size_t>> older = readSection(file, *offset, references);
        if (!older.has_value())
        {
            return std::unexpected(older.error());
        }
        offset = *older;
    }
    return references;
}

/// Reads the newest version of every object in use.
[[nodiscard]] Result<Objects> readObjects(std::string_view file, const CrossReferences& references)
{
    const Value* const size = references.trailer.find("Size");
    const double most = size == nullptr ? 0.0 : Strings::parseDouble(size->text).value_or(0.0);
    Objects      objects;
    for (const auto& [object, place] : references.places)
    {
        if (static_cast<double>(object) >= most)
        {
            return damaged(std::format("the object {} is not below the size {}", object, most));
        }
        if (!place.has_value())
        {
            continue;
        }
        Result<Value> value = objectAt(file, object, *place);
        if (!value.has_value())
        {
            return std::unexpected(value.error());
        }
        objects.emplace(object, std::move(*value));
    }
    return objects;
}

/// The box @p value writes, or nothing when it is not four numbers.
[[nodiscard]] std::optional<PdfReadback::Box> boxOf(const Value* value)
{
    PdfReadback::Box box{};
    if (value == nullptr || value->kind != Value::Kind::ARRAY || value->items.size() != box.size())
    {
        return std::nullopt;
    }
    for (std::size_t side = 0; side < box.size(); ++side)
    {
        const std::optional<double> number = Strings::parseDouble(value->items[side].text);
        if (value->items[side].kind != Value::Kind::NUMBER || !number.has_value())
        {
            return std::nullopt;
        }
        box.at(side) = *number;
    }
    return box;
}

/// The text of the string @p value: UTF-16 behind its byte order mark, else Latin-1 (what
/// PDFDocEncoding shares with it); empty for null and what is no string.
[[nodiscard]] QString textOf(const Value* value)
{
    if (value == nullptr || value->kind != Value::Kind::STRING)
    {
        return {};
    }
    const std::string_view bytes = value->text;
    if (!bytes.starts_with("\xFE\xFF"))
    {
        return QString::fromLatin1(QByteArray::fromStdString(value->text));
    }
    QString text;
    for (std::size_t place = 2; place + 1 < bytes.size(); place += 2)
    {
        text.append(QChar(static_cast<unsigned char>(bytes[place + 1]),
                          static_cast<unsigned char>(bytes[place])));
    }
    return text;
}

/// @p name without the prefix of an embedded subset.
[[nodiscard]] std::string withoutSubsetPrefix(const std::string& name)
{
    constexpr std::size_t kPrefixLetters = 6;
    const bool isSubset = name.size() > kPrefixLetters && name[kPrefixLetters] == '+' &&
                          name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") == kPrefixLetters;
    return isSubset ? name.substr(kPrefixLetters + 1) : name;
}

/// The names of the fonts of @p objects.
[[nodiscard]] std::set<std::string> fontNamesOf(const Objects& objects)
{
    std::set<std::string> names;
    for (const auto& [number, object] : objects)
    {
        const Value* const font = object.find("BaseFont");
        if (font != nullptr && font->kind == Value::Kind::NAME)
        {
            names.insert(withoutSubsetPrefix(font->text));
        }
    }
    return names;
}

/// How many of @p objects are pictures and no other picture's mask.
[[nodiscard]] int imageCountOf(const Objects& objects)
{
    std::set<std::size_t> pictures;
    std::set<std::size_t> masks;
    for (const auto& [number, object] : objects)
    {
        if (!object.isNamed("Subtype", "Image"))
        {
            continue;
        }
        pictures.insert(number);
        for (const std::string_view key : {"SMask", "Mask"})
        {
            const Value* const mask = object.find(key);
            if (mask != nullptr && mask->kind == Value::Kind::REFERENCE)
            {
                masks.insert(mask->object);
            }
        }
    }
    return static_cast<int>(std::ranges::count_if(
        pictures, [&](std::size_t picture) { return !masks.contains(picture); }));
}

/// The pages the page tree @p pages of @p objects names, one level deep.
[[nodiscard]] Result<std::vector<const Value*>> pagesOf(const Objects& objects, const Value& pages)
{
    const Value* const kids  = resolved(objects, pages.find("Kids"));
    const Value* const count = resolved(objects, pages.find("Count"));
    if (kids == nullptr || kids->kind != Value::Kind::ARRAY || count == nullptr ||
        Strings::parseInt(count->text) != static_cast<int>(kids->items.size()))
    {
        return damaged("the page tree does not hold as many pages as it counts");
    }
    std::vector<const Value*> found;
    for (const Value& kid : kids->items)
    {
        const Value* const page =
            kid.kind == Value::Kind::REFERENCE ? resolved(objects, &kid) : nullptr;
        if (page == nullptr || !page->isNamed("Type", "Page"))
        {
            return damaged(std::format("the page {} is none", found.size() + 1));
        }
        found.push_back(page);
    }
    return found;
}

}  // namespace

const PdfReadback::Page& PdfReadback::pageAt(int page) const
{
    QTROCKET_ASSERT(page >= 0 && page < pageCount());
    return m_pages[static_cast<std::size_t>(page)];
}

PdfReadback::Box PdfReadback::mediaBox(int page) const
{
    return pageAt(page).mediaBox;
}

std::optional<PdfReadback::Box> PdfReadback::cropBox(int page) const
{
    return pageAt(page).cropBox;
}

std::optional<double> PdfReadback::rotate(int page) const
{
    return pageAt(page).rotate;
}

Result<PdfReadback> PdfReadback::read(std::span<const std::byte> pdf)
{
    const std::string             file       = bytesToString(pdf);
    const Result<CrossReferences> references = readCrossReferences(file);
    if (!references.has_value())
    {
        return std::unexpected(references.error());
    }
    const Result<Objects> objects = readObjects(file, *references);
    if (!objects.has_value())
    {
        return std::unexpected(objects.error());
    }
    const Value* const catalog = dictionaryOf(*objects, references->trailer, "Root");
    if (catalog == nullptr || !catalog->isNamed("Type", "Catalog"))
    {
        return damaged("there is no catalog");
    }
    const Value* const tree = dictionaryOf(*objects, *catalog, "Pages");
    if (tree == nullptr)
    {
        return damaged("there is no page tree");
    }
    const Result<std::vector<const Value*>> pages = pagesOf(*objects, *tree);
    if (!pages.has_value())
    {
        return std::unexpected(pages.error());
    }

    PdfReadback result;
    for (const Value* const page : *pages)
    {
        const std::optional<Box> mediaBox = boxOf(resolved(*objects, page->find("MediaBox")));
        if (!mediaBox.has_value())
        {
            return damaged(std::format("the page {} has no size", result.pageCount() + 1));
        }
        const Value* const rotation = resolved(*objects, page->find("Rotate"));
        result.m_pages.push_back(
            {.mediaBox = *mediaBox,
             .cropBox  = boxOf(resolved(*objects, page->find("CropBox"))),
             .rotate = rotation == nullptr ? std::nullopt : Strings::parseDouble(rotation->text)});
    }
    if (const Value* const info = dictionaryOf(*objects, references->trailer, "Info");
        info != nullptr)
    {
        result.m_title    = textOf(resolved(*objects, info->find("Title")));
        result.m_creator  = textOf(resolved(*objects, info->find("Creator")));
        result.m_producer = textOf(resolved(*objects, info->find("Producer")));
    }
    if (const Value* const preferences = dictionaryOf(*objects, *catalog, "ViewerPreferences");
        preferences != nullptr)
    {
        for (std::size_t entry = 0; entry < preferences->keys.size(); ++entry)
        {
            result.m_viewerPreferences.emplace(preferences->keys[entry],
                                               preferences->items[entry].text);
        }
    }
    result.m_fontNames    = fontNamesOf(*objects);
    result.m_imageCount   = imageCountOf(*objects);
    result.m_sectionCount = references->sectionCount;
    return result;
}

}  // namespace QtRocket::Gui::Test
