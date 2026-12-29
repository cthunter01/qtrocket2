#pragma once

// A small PDF file written by hand, object by object, for the tests of what reads one
// (PdfReadback, PdfDocument::withViewerPreferences()): the forms QPdfWriter never writes, updates
// appended to a file, and files that are damaged.

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace QtRocket::Gui::Test
{

/// The text of a PDF file: a header, then what object() and section() append.
class HandMadePdf
{
public:
    /// Appends the object @p number with the value @p value, a new version of it when there is one
    /// already.
    HandMadePdf& object(std::size_t number, std::string_view value);

    /// Appends a classic cross-reference section of the objects appended since the last one, with
    /// the trailer "<< @p entries >>", its offset and the end of the file: the first section in one
    /// run from the free object 0, which every number up to the largest must have an object for, a
    /// later one an update with a run for each object, and /Prev in its trailer.
    HandMadePdf& section(std::string_view entries);

    /// The file as it stands.
    [[nodiscard]] const std::string& text() const noexcept { return m_text; }

    /// Where the last version of the object @p number stands; the end of the file for one that is
    /// not there.
    [[nodiscard]] std::size_t offsetOf(std::size_t number) const;
    /// Where the last cross-reference section stands (0 before the first).
    [[nodiscard]] std::size_t sectionOffset() const noexcept { return m_section.value_or(0); }

    /// A whole file of @p pageCount pages of 612 x 792 points: the catalog (the object 1) with
    /// @p catalogEntries after its /Type and /Pages, the page tree (2), the information (3) with
    /// @p infoEntries, and the pages from the object 4 on; the trailer of kTrailer with the size.
    [[nodiscard]] static HandMadePdf withPages(std::size_t      pageCount,
                                               std::string_view catalogEntries = {},
                                               std::string_view infoEntries    = {});

    /// The trailer's entries for a file of @p size objects, the free one included.
    [[nodiscard]] static std::string trailerOf(std::size_t size);

private:
    std::string                        m_text{"%PDF-1.4\n"};
    std::map<std::size_t, std::size_t> m_offsets;
    /// The objects appended since the last section.
    std::map<std::size_t, std::size_t> m_unlisted;
    std::optional<std::size_t>         m_section;
};

}  // namespace QtRocket::Gui::Test
