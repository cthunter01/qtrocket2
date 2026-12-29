#include "QtRocket/gui/print/PdfDocument.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <QByteArray>
#include <QIODevice>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QRect>
#include <QSizeF>
#include <QString>
#include <QtTypes>

#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

constexpr double kPointsPerInch = 72.0;

/// Whether @p side of a page can be written exactly: a whole number of points, not above the
/// largest.
[[nodiscard]] bool isPageSide(float side) noexcept
{
    return side >= 1.0F && side <= PdfDocument::kMaximumSide && std::floor(side) == side;
}

// ---- The structure of the PDF Qt wrote (withViewerPreferences()) -------------------------------

/// PDF's white space (ISO 32000-1, table 1).
constexpr std::string_view kWhiteSpace{"\0\t\n\f\r ", 6};
/// What a hexadecimal string holds between its brackets.
constexpr std::string_view kHexDigits = "0123456789abcdefABCDEF";

/// Why a file was refused.
[[nodiscard]] std::unexpected<Error> refused(
    std::string_view reason, std::source_location where = std::source_location::current())
{
    return fail(ErrorCode::PARSE, std::format("The PDF cannot be added to: {}", reason), where);
}

/// Reads the bytes of a file forwards from a place. A step reads what it names and says so, or
/// says that something else is there; none goes beyond the end.
class Reader
{
public:
    Reader(std::string_view file, std::size_t position)
      : m_file(file), m_position(std::min(position, file.size()))
    {
    }

    [[nodiscard]] std::size_t position() const noexcept { return m_position; }
    [[nodiscard]] bool        atEnd() const noexcept { return m_position == m_file.size(); }

    /// Reads @p text.
    [[nodiscard]] bool take(std::string_view text)
    {
        if (!rest().starts_with(text))
        {
            return false;
        }
        m_position += text.size();
        return true;
    }

    /// Reads the characters of @p set up to the next other one; how many there were.
    std::size_t takeAnyOf(std::string_view set)
    {
        const std::size_t count = std::min(rest().find_first_not_of(set), rest().size());
        m_position += count;
        return count;
    }

    /// Reads @p text and the white space after it, of which there must be some.
    [[nodiscard]] bool takeWord(std::string_view text)
    {
        return take(text) && takeAnyOf(kWhiteSpace) > 0;
    }

    /// Reads @p count bytes.
    [[nodiscard]] std::optional<std::string_view> takeBytes(std::size_t count)
    {
        if (count > rest().size())
        {
            return std::nullopt;
        }
        const std::string_view bytes = rest().substr(0, count);
        m_position += count;
        return bytes;
    }

    /// Reads a number of 1 to 10 digits, the longest an offset in a PDF has.
    [[nodiscard]] std::optional<std::size_t> takeNumber()
    {
        constexpr std::size_t kLongest = 10;
        constexpr std::size_t kBase    = 10;
        const std::size_t count = std::min(rest().find_first_not_of("0123456789"), rest().size());
        if (count == 0 || count > kLongest)
        {
            return std::nullopt;
        }
        std::size_t number = 0;
        for (const char digit : rest().substr(0, count))
        {
            number = (number * kBase) + static_cast<std::size_t>(digit - '0');
        }
        m_position += count;
        return number;
    }

    /// Reads a number and the white space after it, of which there must be some.
    [[nodiscard]] std::optional<std::size_t> takeNumberWord()
    {
        const std::optional<std::size_t> number = takeNumber();
        return takeAnyOf(kWhiteSpace) > 0 ? number : std::nullopt;
    }

    /// Reads a reference to an object ("3 0 R"): its number.
    [[nodiscard]] std::optional<std::size_t> takeReference()
    {
        const std::optional<std::size_t> object = takeNumberWord();
        return object.has_value() && takeWord("0") && take("R") ? object : std::nullopt;
    }

    /// Reads a hexadecimal string and the white space after it.
    [[nodiscard]] bool takeHexString()
    {
        if (!take("<"))
        {
            return false;
        }
        takeAnyOf(kHexDigits);
        const bool closed = take(">");
        takeAnyOf(kWhiteSpace);
        return closed;
    }

private:
    [[nodiscard]] std::string_view rest() const { return m_file.substr(m_position); }

    std::string_view m_file;
    std::size_t      m_position;
};

/// A trailer's dictionary, of the keys QPdfWriter writes and an update's /Prev.
struct Trailer
{
    std::optional<std::size_t> size;
    std::optional<std::size_t> info;
    std::optional<std::size_t> root;
    /// The two hexadecimal strings in their brackets, as the file has them.
    std::optional<std::string_view> id;
    std::optional<std::size_t>      previous;
};

/// A run of entries of a cross-reference section, one for each object from the first.
struct Subsection
{
    std::size_t firstObject{0};
    /// The entries, kEntrySize bytes each.
    std::string_view entries;
};

/// The bytes of a cross-reference entry: ten digits, five digits, a letter and the line's end.
constexpr std::size_t kEntrySize = 20;

/// A cross-reference section with its trailer.
struct CrossReferences
{
    std::vector<Subsection> subsections;
    Trailer                 trailer;
};

/// Reads the value of /ID, "[ <...> <...> ]", as the file has it.
[[nodiscard]] std::optional<std::string_view> takeId(Reader& reader, std::string_view file)
{
    const std::size_t begin = reader.position();
    if (!reader.take("["))
    {
        return std::nullopt;
    }
    reader.takeAnyOf(kWhiteSpace);
    if (!reader.takeHexString() || !reader.takeHexString() || !reader.take("]"))
    {
        return std::nullopt;
    }
    return file.substr(begin, reader.position() - begin);
}

/// Gives @p value what was read for it; false when it has a value already or nothing was read.
template <class T>
[[nodiscard]] bool setOnce(std::optional<T>& value, const std::optional<T>& read)
{
    const bool first = !value.has_value();
    value            = read;
    return first && value.has_value();
}

/// Reads an entry of a trailer's dictionary into @p trailer; false for another key, one that was
/// there before, or another kind of value.
[[nodiscard]] bool takeTrailerEntry(Reader& reader, std::string_view file, Trailer& trailer)
{
    if (reader.takeWord("/Size"))
    {
        return setOnce(trailer.size, reader.takeNumber());
    }
    if (reader.takeWord("/Info"))
    {
        return setOnce(trailer.info, reader.takeReference());
    }
    if (reader.takeWord("/Root"))
    {
        return setOnce(trailer.root, reader.takeReference());
    }
    if (reader.takeWord("/ID"))
    {
        return setOnce(trailer.id, takeId(reader, file));
    }
    return reader.takeWord("/Prev") && setOnce(trailer.previous, reader.takeNumber());
}

/// Reads the dictionary of a trailer.
[[nodiscard]] std::optional<Trailer> takeTrailer(Reader& reader, std::string_view file)
{
    if (!reader.take("<<"))
    {
        return std::nullopt;
    }
    Trailer trailer;
    reader.takeAnyOf(kWhiteSpace);
    while (!reader.take(">>"))
    {
        if (!takeTrailerEntry(reader, file, trailer))
        {
            return std::nullopt;
        }
        reader.takeAnyOf(kWhiteSpace);
    }
    return trailer;
}

/// Reads the classic cross-reference section at @p offset with its trailer.
[[nodiscard]] Result<CrossReferences> crossReferencesAt(std::string_view file, std::size_t offset)
{
    Reader reader(file, offset);
    if (!reader.takeWord("xref"))
    {
        return refused(std::format("there is no cross-reference table at {}", offset));
    }
    CrossReferences references;
    while (!reader.takeWord("trailer"))
    {
        const std::optional<std::size_t> first = reader.takeNumberWord();
        const std::optional<std::size_t> count = reader.takeNumberWord();
        if (!first.has_value() || !count.has_value() || *count > file.size() / kEntrySize)
        {
            return refused("a cross-reference table is damaged");
        }
        const std::optional<std::string_view> entries = reader.takeBytes(*count * kEntrySize);
        if (!entries.has_value())
        {
            return refused("a cross-reference table is cut off");
        }
        references.subsections.push_back({.firstObject = *first, .entries = *entries});
    }
    const std::optional<Trailer> trailer = takeTrailer(reader, file);
    if (!trailer.has_value())
    {
        return refused("a trailer is not one of Qt's");
    }
    references.trailer = *trailer;
    return references;
}

/// The entry of @p object in @p references, or an empty text when they have none.
[[nodiscard]] std::string_view entryOf(const CrossReferences& references, std::size_t object)
{
    for (const Subsection& subsection : references.subsections)
    {
        if (object >= subsection.firstObject &&
            object - subsection.firstObject < subsection.entries.size() / kEntrySize)
        {
            return subsection.entries.substr((object - subsection.firstObject) * kEntrySize,
                                             kEntrySize);
        }
    }
    return {};
}

/// The place of the object the entry @p entry is of: ten digits, the generation 0 and an "n", for
/// an object in use.
[[nodiscard]] std::optional<std::size_t> offsetOf(std::string_view entry)
{
    constexpr std::size_t            kOffsetSize = 10;
    Reader                           reader(entry, 0);
    const std::optional<std::size_t> offset = reader.takeNumber();
    const bool whole = reader.position() == kOffsetSize && reader.take(" 00000 n");
    return whole ? offset : std::nullopt;
}

/// The offset the last "startxref" of @p file gives, which "%%EOF" must follow at the file's end.
[[nodiscard]] Result<std::size_t> lastCrossReferences(std::string_view file)
{
    const std::size_t start = file.rfind("startxref");
    if (start == std::string_view::npos)
    {
        return refused("it has no startxref");
    }
    Reader reader(file, start);
    if (!reader.takeWord("startxref"))
    {
        return refused("its startxref is damaged");
    }
    const std::optional<std::size_t> offset = reader.takeNumberWord();
    if (!offset.has_value() || !reader.take("%%EOF"))
    {
        return refused("its startxref is damaged");
    }
    reader.takeAnyOf(kWhiteSpace);
    if (!reader.atEnd())
    {
        return refused("something follows its end");
    }
    return *offset;
}

/// The place of @p object, looked for in @p newest and, by each trailer's /Prev, in the older
/// sections of @p file, which must lie before the section that names them.
[[nodiscard]] Result<std::size_t> placeOf(std::string_view file, std::size_t object,
                                          const CrossReferences& newest, std::size_t newestOffset)
{
    std::string_view           entry    = entryOf(newest, object);
    std::optional<std::size_t> previous = newest.trailer.previous;
    std::size_t                offset   = newestOffset;
    while (entry.empty() && previous.has_value())
    {
        if (*previous >= offset)
        {
            return refused("an older cross-reference table does not lie before the newer one");
        }
        const Result<CrossReferences> older = crossReferencesAt(file, *previous);
        if (!older.has_value())
        {
            return std::unexpected(older.error());
        }
        offset   = *previous;
        entry    = entryOf(*older, object);
        previous = older->trailer.previous;
    }
    const std::optional<std::size_t> place = offsetOf(entry);
    if (!place.has_value())
    {
        return refused(std::format("the object {} has no place", object));
    }
    return *place;
}

/// The dictionary of @p object, which stands at @p place of @p file, with its brackets.
[[nodiscard]] Result<std::string_view> dictionaryAt(std::string_view file, std::size_t object,
                                                    std::size_t place)
{
    Reader reader(file, place);
    if (!reader.takeWord(std::format("{} 0 obj", object)))
    {
        return refused(std::format("the object {} is not in its place", object));
    }
    const std::size_t begin = reader.position();
    const std::size_t end   = file.find("endobj", begin);
    if (end == std::string_view::npos)
    {
        return refused(std::format("the object {} has no end", object));
    }
    std::string_view dictionary = file.substr(begin, end - begin);
    dictionary = dictionary.substr(0, dictionary.find_last_not_of(kWhiteSpace) + 1);
    if (!dictionary.starts_with("<<") || !dictionary.ends_with(">>"))
    {
        return refused(std::format("the object {} is no dictionary", object));
    }
    return dictionary;
}

/// The catalog of @p file and the section of cross-references that names it.
struct Catalog
{
    std::size_t      crossReferences{0};
    std::size_t      size{0};
    std::size_t      info{0};
    std::size_t      object{0};
    std::string_view id;
    std::string_view dictionary;
};

[[nodiscard]] Result<Catalog> catalogOf(std::string_view file)
{
    const Result<std::size_t> offset = lastCrossReferences(file);
    if (!offset.has_value())
    {
        return std::unexpected(offset.error());
    }
    const Result<CrossReferences> references = crossReferencesAt(file, *offset);
    if (!references.has_value())
    {
        return std::unexpected(references.error());
    }
    const Trailer& trailer = references->trailer;
    if (!trailer.size.has_value() || !trailer.info.has_value() || !trailer.root.has_value() ||
        !trailer.id.has_value())
    {
        return refused("its trailer lacks a key");
    }
    const Result<std::size_t> place = placeOf(file, *trailer.root, *references, *offset);
    if (!place.has_value())
    {
        return std::unexpected(place.error());
    }
    const Result<std::string_view> dictionary = dictionaryAt(file, *trailer.root, *place);
    if (!dictionary.has_value())
    {
        return std::unexpected(dictionary.error());
    }
    return Catalog{.crossReferences = *offset,
                   .size            = *trailer.size,
                   .info            = *trailer.info,
                   .object          = *trailer.root,
                   .id              = *trailer.id,
                   .dictionary      = *dictionary};
}

/// What the update appends at @p end of the file: the catalog @p catalog with the viewer
/// preferences, its cross-reference section and trailer.
[[nodiscard]] std::string updateOf(const Catalog& catalog, std::size_t end)
{
    constexpr std::size_t  kBracketSize = 2;
    const std::string_view inside =
        catalog.dictionary.substr(0, catalog.dictionary.size() - kBracketSize);
    const std::string object = std::format(
        "{} 0 obj\n{}\n/ViewerPreferences << /PrintScaling /None /PickTrayByPDFSize true >>\n"
        ">>\nendobj\n",
        catalog.object, inside.substr(0, inside.find_last_not_of(kWhiteSpace) + 1));
    return std::format(
        "{}xref\n{} 1\n{:010} 00000 n \ntrailer\n<<\n/Size {}\n/Info {} 0 R\n/Root {} 0 R\n/ID {}\n"
        "/Prev {}\n>>\nstartxref\n{}\n%%EOF\n",
        object, catalog.object, end, catalog.size, catalog.info, catalog.object, catalog.id,
        catalog.crossReferences, end + object.size());
}

/// @p bytes as the core takes them.
[[nodiscard]] std::vector<std::byte> bytesOf(const QByteArray& bytes)
{
    const std::span<const std::byte> view = std::as_bytes(std::span<const char>(bytes));
    return {view.begin(), view.end()};
}

}  // namespace

PdfDocument::PdfDocument(Key /*key*/, const QString& title)
  : m_buffer(&m_bytes), m_writer(&m_buffer)
{
    m_writer.setTitle(title);
    m_writer.setCreator(BuildInfo::versionText());
}

PdfDocument::~PdfDocument()
{
    // Qt warns about a writer that is still painted on, and about a painter with a state saved.
    if (m_painter.isActive())
    {
        endPage();
        m_painter.end();
    }
}

Result<std::unique_ptr<PdfDocument>> PdfDocument::create(const PageSize& size, const QString& title)
{
    if (!isPageSide(size.width) || !isPageSide(size.height))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("A page of {} x {} points cannot be printed: its sides must be "
                                "whole numbers from 1 to {}",
                                size.width, size.height, kMaximumSide));
    }
    auto document = std::make_unique<PdfDocument>(Key(), title);
    if (!document->m_buffer.open(QIODevice::WriteOnly) || !document->setPageSize(size))
    {
        return fail(ErrorCode::UNKNOWN, std::format("Qt cannot write a page of {} x {} points",
                                                    size.width, size.height));
    }
    return document;
}

bool PdfDocument::setPageSize(const PageSize& size)
{
    const QPageSize page(QSizeF(static_cast<double>(size.width), static_cast<double>(size.height)),
                         QPageSize::Point, QString(), QPageSize::ExactMatch);
    // Qt's own margins, 10 mm, would move the origin. They are set for the new size.
    if (!m_writer.setPageSize(page) || !m_writer.setPageMargins(QMarginsF(), QPageLayout::Point))
    {
        return false;
    }
    const QRect       sheet(0, 0, static_cast<int>(size.width), static_cast<int>(size.height));
    const QPageLayout layout = m_writer.pageLayout();
    return layout.fullRectPoints() == sheet && layout.paintRectPoints() == sheet;
}

Result<void> PdfDocument::beginPage()
{
    QTROCKET_ASSERT(!m_finished);
    endPage();
    const bool begun = m_pageCount > 0 ? m_writer.newPage() : m_painter.begin(&m_writer);
    if (!begun)
    {
        return fail(ErrorCode::IO,
                    std::format("Qt cannot begin the page {} of the PDF", m_pageCount + 1));
    }
    ++m_pageCount;
    m_pageOpen = true;
    // The state every page starts from, which endPage() restores.
    m_painter.save();
    const double scale = m_writer.resolution() / kPointsPerInch;
    m_painter.scale(scale, scale);
    return {};
}

void PdfDocument::endPage()
{
    if (m_pageOpen)
    {
        m_painter.restore();
        m_pageOpen = false;
    }
}

QPainter& PdfDocument::painter()
{
    QTROCKET_ASSERT(m_pageOpen);
    return m_painter;
}

Result<std::vector<std::byte>> PdfDocument::finish()
{
    QTROCKET_ASSERT(!m_finished);
    if (m_pageCount == 0)
    {
        if (Result<void> blank = beginPage(); !blank.has_value())
        {
            return std::unexpected(blank.error());
        }
    }
    m_finished = true;
    endPage();
    if (!m_painter.end())
    {
        return fail(ErrorCode::IO, "Qt cannot end the PDF");
    }
    m_buffer.close();
    const Result<QByteArray> withPreferences = withViewerPreferences(m_bytes);
    return bytesOf(withPreferences.has_value() ? *withPreferences : m_bytes);
}

Result<QByteArray> PdfDocument::withViewerPreferences(const QByteArray& pdf)
{
    const std::string_view file(pdf.constData(), static_cast<std::size_t>(pdf.size()));
    const Result<Catalog>  catalog = catalogOf(file);
    if (!catalog.has_value())
    {
        return std::unexpected(catalog.error());
    }
    if (catalog->dictionary.contains("/ViewerPreferences"))
    {
        return refused("its catalog has viewer preferences already");
    }
    // The update starts on a line of its own.
    QByteArray updated = pdf;
    if (!file.ends_with('\n'))
    {
        updated.append('\n');
    }
    updated.append(
        QByteArray::fromStdString(updateOf(*catalog, static_cast<std::size_t>(updated.size()))));
    return updated;
}

Result<FileReplacement> PdfDocument::writeFile(const std::filesystem::path& path,
                                               std::span<const std::byte>   pdf)
{
    return replaceFile(path, pdf);
}

}  // namespace QtRocket::Gui
