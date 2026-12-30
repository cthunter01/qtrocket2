#pragma once

#include <memory>
#include <string_view>

#include <QFont>
#include <QString>

#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

/// The two fonts of the printed pages, embedded in the program (gui/resources/CMakeLists.txt, the
/// bytes of data/fonts/dejavu/) and registered with Qt as application fonts: everything the area
/// print draws, and measures, a text with. The reports' own texts are in DejaVu Serif, the font
/// OpenRocket's reports have (ITextHelper.getBaseFont(), which embeds the same file); the
/// templates' texts, which OpenRocket's PDF has in Helvetica (Java's default sans-serif font
/// through iText's PdfGraphics2D), and the charts', which are pictures there, drawn with the
/// computer's sans-serif font (MonteCarloReportCharts.java:60-64), are in DejaVu Sans of the same
/// release (the user's decision for Milestone 8: a font QtRocket ships, so that a page looks the
/// same on every machine). A font of the same family that is installed on the machine is never
/// drawn with: its glyphs and widths may be another version's.
///
/// font() is the em font: kEmPixels pixels high, so that one of its units is a thousandth of the
/// font size, the unit of ReportFontMetrics. Whoever draws a text of s points scales the
/// painter's coordinate system by s / kEmPixels and draws with font() in it. Never a font of s
/// points: Qt resolves a size in points by the resolution of the device (1200 dpi in a
/// QPdfWriter), on top of the painter's own scale.
///
/// The fonts have no bold face, and font() is never made bold: Qt would embolden the outlines by a
/// rule of its own, or take a bold face installed on the machine. A bold report text is filled and
/// stroked with a line of PrintItem::reportBoldStrokeWidth(), as iText draws it.
///
/// OpenRocket bug 239: Characters DejaVu Serif lacks vanish from the reports. The reports' layout
/// measures such a character as wide as glyph 0, the box a font shows for a missing character
/// (ReportTextMeasurer), and font() draws exactly that box: Qt never takes the glyph from another
/// font (QFont::NoFontMerging), which would have another width and be another font in the file.
///
/// instance() registers the fonts at its first call and never again (registering the same bytes
/// twice would give a second font). The registration is process-wide, but it is a cache, as
/// ComponentIcons' icons are: Qt knows two more families, no font, palette or style of the
/// application is set, and no widget gets a font event. One thing can change outside the area: an
/// application whose own font is an installed DejaVu Sans or DejaVu Serif draws its texts with the
/// bundled version of it from then on, with the same family and size; every other font stays. So
/// nothing registers the fonts when the program starts.
///
/// On Windows the PDF holds the text as text only with Qt 6.9.1 or newer. Qt draws the program's
/// texts with DirectWrite there, and before 6.9.1 its loader gives a font registered from memory
/// no file name; without one QPdfWriter writes a text as filled outlines: the page looks the same,
/// but its text can be neither selected nor searched, and the file lists no font. (Read in the
/// sources of Qt 6.8.3 to 6.12.1; that the text can be selected was seen on Windows on 2026-12-30,
/// the outlines were not.) The tests run on Qt's offscreen platform, whose fonts are FreeType's on
/// Windows too, so they show neither.
///
/// Everything here needs a QGuiApplication and is called on the GUI thread.
class PdfFonts
{
public:
    /// The fonts by their use.
    enum class Face
    {
        /// DejaVu Sans: the templates' texts and the charts' (Java's sans-serif).
        SANS,
        /// DejaVu Serif: the reports' own texts.
        SERIF,
    };

    /// The size of font() in pixels, and so of a font's em square in its coordinates.
    static constexpr int kEmPixels = 1000;

    /// The face a text of the font @p font is drawn in: SANS_SERIF is SANS, REPORT_SERIF is SERIF.
    [[nodiscard]] static Face faceOf(PrintItem::Font font);

    /// The fonts of the program: the one instance, made at the first call; an Error that names the
    /// font when a resource is missing or Qt does not take it (then nothing can be printed; the
    /// Error stays for every later call).
    /// @throws BugError without a QGuiApplication and off the GUI thread
    [[nodiscard]] static const Result<PdfFonts>& instance();

    /// What instance() makes of resourcePath(): the fonts of the files @p sansFile and
    /// @p serifFile, registered with Qt when both are TrueType fonts. For the tests of the errors;
    /// every other caller takes instance(), as each call registers its fonts anew.
    [[nodiscard]] static Result<PdfFonts> create(const QString& sansFile, const QString& serifFile);

    /// The em font of @p face (see the class comment), made at each call: kEmPixels pixels,
    /// outlines without hinting, kerning or shaping (no ligature), each character's glyph at its
    /// own advance as the core measures it, never another font's glyph, neither bold nor italic.
    /// Every property is set, so that a painter fills in none from its device's font (the
    /// application's: QPainter::setFont() resolves what a font leaves open).
    [[nodiscard]] QFont font(Face face) const;

    /// The metrics of @p face's file as the core reads them.
    [[nodiscard]] const ReportFontMetrics& metrics(Face face) const noexcept;

    /// The core's measurer over metrics(@p face) (ReportTextMeasurer::forFont()): SERIF's is the
    /// one the printed reports are laid out with (ReportInputs).
    [[nodiscard]] const ReportTextMeasurer& measurer(Face face) const noexcept;

    /// The width of the UTF-8 @p text in @p face at @p size points, by measurer(): a character the
    /// font lacks is as wide as glyph 0, a control character has no width.
    [[nodiscard]] float textWidth(Face face, std::string_view text, float size) const;

    /// How far @p face reaches above the baseline, as a share of the font size (Qt's ascent of
    /// font(), FontMetrics.getAscent() in Java: 0.928 for DejaVu Sans).
    [[nodiscard]] double ascent(Face face) const noexcept;

    /// How far @p face reaches below the baseline, as a share of the font size, positive (Qt's
    /// descent of font(): 0.236 for DejaVu Sans).
    [[nodiscard]] double descent(Face face) const noexcept;

    /// The resource of @p face's file: ":/fonts/dejavu-sans.ttf" or ":/fonts/dejavu-serif.ttf".
    [[nodiscard]] static QString resourcePath(Face face);

    /// Whether Qt draws @p font with the embedded file of @p face, and with no other version of it
    /// that is installed on the machine: the font's table head, which holds the file's checksum
    /// and dates, is the embedded file's. Registers nothing: before instance() the answer is of
    /// the fonts installed.
    [[nodiscard]] static bool isBundledFace(const QFont& font, Face face);

private:
    /// A registered font. No QFont, QRawFont or pixmap: the instance outlives the QApplication.
    struct FaceFont
    {
        QString                             family;
        ReportFontMetrics                   metrics;
        std::unique_ptr<ReportTextMeasurer> measurer;
        double                              ascent{0.0};
        double                              descent{0.0};
    };

    PdfFonts(FaceFont sans, FaceFont serif) noexcept;

    /// The em font of the family @p family.
    [[nodiscard]] static QFont emFont(const QString& family);

    /// The font of @p family, which was registered from the file that @p metrics are of.
    [[nodiscard]] static FaceFont makeFaceFont(const QString& family, ReportFontMetrics metrics);

    [[nodiscard]] const FaceFont& faceFont(Face face) const noexcept
    {
        return face == Face::SANS ? m_sans : m_serif;
    }

    FaceFont m_sans;
    FaceFont m_serif;
};

}  // namespace QtRocket::Gui
