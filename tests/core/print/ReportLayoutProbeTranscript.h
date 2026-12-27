#pragma once

// What the probe report-layout of tools/openrocket-print/probes printed
// (tools/openrocket-print/probes/report-layout/expected.txt, read from the source tree): the
// reports' font as iText 5.5.13.3 reads it, and the layout iText gives the paragraphs, tables and
// images of OpenRocket's reports, case by case, each a PDF read back by
// tools/openrocket-print/shared/PdfReadBack.java in PrintItem's frame (points, y down from the
// page's top left corner). The tests of ReportFontMetrics, ReportTextMeasurer, ReportParagraph,
// ReportTable and ReportFlow build every case again and compare with it.
//
//   == font DejaVuSerif
//   glyph 0041 722                                 a code point with a glyph, its width
//   supplementary 1D538 exists=true width=775
//   width "Altitude" units=4037 at9=36.333 at12=48.444
//   ascent at9=6.8378906 descent at9=-2.1621094
//   == case paragraphs
//   -- page 1 595.000x842.000                      (a landscape page ends " rotated=90")
//   text x=36.000 y=54.000 w=170.712 size=12.0 mode=2 stroke=0.400 color=0,0,0 "Monte Carlo ..."
//   line x1=36.000 y1=80.000 x2=287.040 y2=80.000 w=0.500 color=0,0,0
//   path op=stroke rule=-1 w=0.500 color=0,0,0 : M 36.000,384.000 L 92.250,384.000 L ... Z
//   image x=98.500 y=69.000 w=100.000 h=150.000
//
// A text is one run on one line (mode 2: bold), a line one side of a cell's border, a stroked
// path of four corners a cell's box (read as its four sides), an image a picture's box.

#include <array>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Test
{

/// The metrics of the bundled DejaVu Serif (TestPaths.h's dataDir(), ReportFontMetrics::
/// kBundledFontPath), read once per process; a std::runtime_error, which fails the test that
/// asked, when the file cannot be read (nothing of a report can be laid out without them).
[[nodiscard]] const ReportFontMetrics& bundledReportFont();

/// The reports' measurer over bundledReportFont() (ReportTextMeasurer::forFont()), made once per
/// process.
[[nodiscard]] const ReportTextMeasurer& bundledReportMeasurer();

/// How far a position may be from the transcript's, in points: iText writes two decimals into the
/// PDF, each run of a line from the one before it.
inline constexpr double kReportLayoutTolerance = 0.05;

/// How far a width may be from the transcript's, in points (three decimals of a float sum).
inline constexpr double kReportWidthTolerance = 0.001;

/// A text run as the probe read it back.
struct ReportProbeText
{
    /// Where its baseline starts.
    Point2D origin;
    double  width{0.0};
    float   size{0.0F};
    bool    bold{false};
    /// The text, in UTF-8.
    std::string text;
};

/// A stroked line as the probe read it back (a side of a cell's border).
struct ReportProbeLine
{
    Point2D from;
    Point2D to;
    double  width{0.0};
};

/// One page of a case.
struct ReportProbePage
{
    double                       width{0.0};
    double                       height{0.0};
    int                          rotation{0};
    std::vector<ReportProbeText> texts;
    std::vector<ReportProbeLine> lines;
    /// The pictures' boxes.
    std::vector<Rectangle2D> images;
};

/// One case of the probe: a document's pages.
struct ReportProbeCase
{
    std::string                  name;
    std::vector<ReportProbePage> pages;
};

/// A "width" line of the probe's font section.
struct ReportProbeWidth
{
    /// The text, in UTF-8.
    std::string text;
    int         units{0};
    /// Float.toString() of the width at 9 and at 12 points.
    std::string at9;
    std::string at12;
};

/// The probe's font section.
struct ReportProbeFont
{
    /// Every code point of the Basic Multilingual Plane with a glyph and its width in
    /// thousandths of the font size, in increasing order.
    std::vector<std::pair<char32_t, int>> glyphs;
    /// The probed code points beyond it: code point, whether it has a glyph, its width.
    struct Supplementary
    {
        char32_t codePoint{0};
        bool     exists{false};
        int      width{0};
    };
    std::vector<Supplementary>    supplementary;
    std::vector<ReportProbeWidth> widths;
    /// Float.toString() of the ascent and the descent at 9 points.
    std::string ascentAt9;
    std::string descentAt9;
};

/// The transcript's font section (read once per process; a failure of the current test and an
/// empty section when the file cannot be read).
[[nodiscard]] const ReportProbeFont& reportProbeFont();

/// The names of the transcript's cases, in its order. ReportFlowTests.cpp checks that every one
/// is built by a test (EveryCaseOfTheTranscriptIsBuiltByATest).
[[nodiscard]] std::vector<std::string> reportProbeCaseNames();

/// The case @p name of the transcript (a failure of the current test and a case without pages
/// when it has none of that name).
[[nodiscard]] const ReportProbeCase& reportProbeCase(std::string_view name);

/// Success when @p pages hold what @p expected holds, page by page: as many pages, and on each
/// the same texts (a TEXT in the reports' font: its text, size and style exactly, its baseline's
/// start within kReportLayoutTolerance, its width within kReportWidthTolerance), the same lines
/// (a STROKE of one segment: its ends, in either order, and its width) and the same pictures (a
/// FIGURE, CHART or ICON: its bounds), in any order on the page. Otherwise a failure that lists
/// what is missing and what is there instead.
[[nodiscard]] ::testing::AssertionResult reportPagesMatchProbe(
    std::span<const std::vector<PrintItem>> pages, const ReportProbeCase& expected);

// ---- The probe's documents again: what ReportLayoutProbe.java's helpers make, in QtRocket's
// ---- vocabulary (each names the Java helper it stands for).

/// iText's PageSize.A4, A6, A6.rotate() and A5.rotate().
inline constexpr PageSize kProbeA4{.width = 595.0F, .height = 842.0F, .rotation = 0};
inline constexpr PageSize kProbeA6{.width = 297.0F, .height = 420.0F, .rotation = 0};
inline constexpr PageSize kProbeA6Landscape{.width = 420.0F, .height = 297.0F, .rotation = 90};
inline constexpr PageSize kProbeA5Landscape{.width = 595.0F, .height = 420.0F, .rotation = 90};

/// run(): a flow on pages of @p pageSize, measured by bundledReportMeasurer().
[[nodiscard]] ReportFlow probeFlow(const PageSize& pageSize);

/// Success when @p flow's pages hold the transcript's case @p caseName
/// (reportPagesMatchProbe()).
[[nodiscard]] ::testing::AssertionResult reportFlowMatchesProbe(const ReportFlow& flow,
                                                                std::string_view  caseName);

/// LONG_TEXT.
inline constexpr std::string_view kProbeLongText =
    "No valid cached results were available for: First, Second, with a comma and then many more "
    "words so that this paragraph has to wrap onto a second line of the page at some place.";

/// WRAPPING_TEXTS.
inline constexpr std::array<std::string_view, 12> kProbeWrappingTexts{
    "Maximum Mach number (\u200b)",
    "Maximum acceleration during the whole flight (m/s\u00b2)",
    "Supercalifragilisticexpialidocious-word-with-hyphens-in-it",
    "123456789012345678901234567890",
    "AeroTech-H128W-M",
    "Launched 2026-12-24 or 24-12-2026 or 1-2-3 or 12-24",
    "two  blanks   and three, a trailing blank ",
    " a leading blank and a word",
    "zero\u200bwidth\u200bspaces\u200bbetween\u200bthe\u200bwords\u200bof\u200bthis\u200btext",
    "a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q-r-s-t-u-v-w-x-y-z-a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q",
    "x",
    "",
};

/// table(): a table of the columns @p widths with the spacings 5 and 10
/// (MonteCarloReport.table()).
[[nodiscard]] ReportTable probeTable(std::vector<float> widths);

/// bodyCell(): a cell made from a phrase in the small style, padding 3, no border.
[[nodiscard]] ReportCell probeBodyCell(std::string_view value);

/// addHeaderRow(): a row of small, centred cells with a bottom border, as the one header row.
void addProbeHeaderRow(ReportTable& table, std::initializer_list<std::string_view> values);

/// addLabelValue(): a bold cell made from a phrase and a body cell.
void addProbeLabelValue(ReportTable& table, std::string_view label, std::string_view value);

/// addTitle(), addHeading(), addSubheading() and addParagraph()'s paragraphs.
[[nodiscard]] ReportParagraph probeTitle(std::string_view text);
[[nodiscard]] ReportParagraph probeHeading(std::string_view text);
[[nodiscard]] ReportParagraph probeSubheading(std::string_view text);
[[nodiscard]] ReportParagraph probeParagraph(std::string_view text);

/// line(): a paragraph in the normal style with a leading and spacings.
[[nodiscard]] ReportParagraph probeLine(std::string_view text, float leading, float before,
                                        float after);

/// hugeWord(): the letters a to z again and again, @p length of them.
[[nodiscard]] std::string probeHugeWord(int length);

/// lines(): @p count paragraphs "line 0", "line 1", ... of the leading @p leading.
void addProbeLines(ReportFlow& flow, int count, float leading);

/// ITextHelper.createCell(text, border, font) without a border: the caller sets its borders.
[[nodiscard]] ReportCell probeCreatedCell(
    std::string_view text, const ReportTextStyle& style = ReportTextStyle::normalStyle());

/// nameCell(): PartsDetailVisitorStrategy.createNameCell() at @p level, with or without a
/// preset's line.
[[nodiscard]] ReportCell probeNameCell(std::string_view name, int level,
                                       std::optional<std::string_view> preset);

/// designReportConfiguration(): one configuration of DesignReport, its heading (none: no flight
/// data either), the table of @p labelRows labels and values and the motor table. With
/// @p keptTogether (the probe's splitsAtOnce) heading and table are added as QtRocket's report
/// adds them, ReportFlow::add(heading, table), which needs a heading.
void addProbeConfiguration(ReportFlow& flow, std::optional<std::string_view> heading, float leading,
                           int labelRows, const std::vector<std::vector<std::string>>& motors,
                           bool total, bool keptTogether = false);

/// The texts of @p page as the transcript orders them, for a test that compares the texts alone.
[[nodiscard]] std::vector<std::string> reportProbeTexts(const ReportProbePage& page);

}  // namespace QtRocket::Test
