#pragma once

// What a PDF file holds, read back from its bytes: its pages with their sizes, its title, creator
// and producer, the names of its fonts, its viewer preferences and how many pictures it has. The
// tests of PdfDocument use it, and the exit of Print design info. It reads the structure
// QPdfWriter writes (ISO 32000-1, 7.3 and 7.5: classic cross-reference sections, objects outside
// object streams), and nothing of what is drawn: the content streams are compressed, and what is
// painted is compared on a RecordingPaintDevice (print/PaintedItems.h). It shares no code with
// PdfDocument, whose own reading of the file it checks.

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <QString>

#include "QtRocket/util/Error.h"

namespace QtRocket::Gui::Test
{

/// A PDF file read back.
class PdfReadback
{
public:
    /// The four numbers of a page's box: the left, lower, right and upper side in points.
    using Box = std::array<double, 4>;

    /// Reads the PDF @p pdf from its last "startxref" on, through every cross-reference section
    /// that a /Prev leads to, the newest entry of an object first. An Error for a file whose
    /// structure is not whole: an offset (of a section, or of any object in use, an older version
    /// too) that does not lead to what it names, an object numbered beyond the trailer's /Size, a
    /// page tree whose /Kids are not as many pages as its /Count says (QPdfWriter's has one
    /// level), a page without a /MediaBox.
    [[nodiscard]] static Result<PdfReadback> read(std::span<const std::byte> pdf);

    [[nodiscard]] int pageCount() const noexcept { return static_cast<int>(m_pages.size()); }
    /// The /MediaBox of the page @p page, from 0.
    [[nodiscard]] Box mediaBox(int page) const;
    /// The page's /CropBox, if it has one.
    [[nodiscard]] std::optional<Box> cropBox(int page) const;
    /// The page's /Rotate in degrees, if it has one.
    [[nodiscard]] std::optional<double> rotate(int page) const;

    /// The /Title of the document's information, empty when it has none. A string without a byte
    /// order mark is read as Latin-1.
    [[nodiscard]] const QString& title() const noexcept { return m_title; }
    /// The /Creator (the program that made the document), empty when it has none.
    [[nodiscard]] const QString& creator() const noexcept { return m_creator; }
    /// The /Producer (what wrote the PDF), empty when it has none.
    [[nodiscard]] const QString& producer() const noexcept { return m_producer; }

    /// The PostScript names of the fonts (every /BaseFont), without the prefix of an embedded
    /// subset, six capital letters and a '+'.
    [[nodiscard]] const std::set<std::string>& fontNames() const noexcept { return m_fontNames; }

    /// The catalog's /ViewerPreferences: each key with its name, number or boolean, the names
    /// without their '/' ("PrintScaling": "None").
    [[nodiscard]] const std::map<std::string, std::string>& viewerPreferences() const noexcept
    {
        return m_viewerPreferences;
    }

    /// How many pictures the file holds: the objects of the /Subtype /Image that are no picture's
    /// /SMask or /Mask.
    [[nodiscard]] int imageCount() const noexcept { return m_imageCount; }

    /// How many cross-reference sections the file has: 1 as QPdfWriter writes it, one more for each
    /// update appended.
    [[nodiscard]] int sectionCount() const noexcept { return m_sectionCount; }

private:
    struct Page
    {
        Box                   mediaBox{};
        std::optional<Box>    cropBox;
        std::optional<double> rotate;
    };

    /// The page @p page; a BugError for a number that is none.
    [[nodiscard]] const Page& pageAt(int page) const;

    std::vector<Page>                  m_pages;
    QString                            m_title;
    QString                            m_creator;
    QString                            m_producer;
    std::set<std::string>              m_fontNames;
    std::map<std::string, std::string> m_viewerPreferences;
    int                                m_imageCount{0};
    int                                m_sectionCount{0};
};

}  // namespace QtRocket::Gui::Test
