#include "print/ReportLayoutProbeTranscript.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportFlow.h"
#include "QtRocket/print/ReportFontMetrics.h"
#include "QtRocket/print/ReportParagraph.h"
#include "QtRocket/print/ReportTable.h"
#include "QtRocket/print/ReportTextMeasurer.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/Strings.h"
#include "TestPaths.h"

namespace QtRocket::Test
{

namespace
{

/// The whole transcript.
struct Transcript
{
    ReportProbeFont              font;
    std::vector<ReportProbeCase> cases;
};

/// The value of the field @p key ("x=") of @p line: the characters after the key up to the next
/// blank. The key must follow a blank.
[[nodiscard]] std::string_view fieldOf(std::string_view line, std::string_view key)
{
    const std::string marker = std::format(" {}", key);
    const std::size_t at     = line.find(marker);
    if (at == std::string_view::npos)
    {
        ADD_FAILURE() << "no field " << key << " in the probe's line: " << line;
        return {};
    }
    const std::size_t start = at + marker.size();
    const std::size_t end   = line.find(' ', start);
    return line.substr(start, end == std::string_view::npos ? end : end - start);
}

[[nodiscard]] double numberOf(std::string_view line, std::string_view key)
{
    const std::string_view      field = fieldOf(line, key);
    const std::optional<double> value = Strings::javaParseDouble(field);
    if (!value.has_value())
    {
        ADD_FAILURE() << "the field " << key << " is no number in the probe's line: " << line;
        return 0.0;
    }
    return *value;
}

[[nodiscard]] int hexDigit(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return 0;
}

/// The number written as the hexadecimal digits @p digits.
[[nodiscard]] char32_t hexNumber(std::string_view digits)
{
    char32_t value = 0;
    for (const char c : digits)
    {
        value = (value * 16) + static_cast<char32_t>(hexDigit(c));
    }
    return value;
}

/// The text between the first and the last quote of @p line, its "\uXXXX" escapes (UTF-16 code
/// units, as PdfReadBack.escape() writes them) read back, in UTF-8.
[[nodiscard]] std::string quotedText(std::string_view line)
{
    const std::size_t first = line.find('"');
    const std::size_t last  = line.rfind('"');
    if (first == std::string_view::npos || last == first)
    {
        ADD_FAILURE() << "no quoted text in the probe's line: " << line;
        return {};
    }
    const std::string_view escaped = line.substr(first + 1, last - first - 1);
    std::u32string         codePoints;
    std::size_t            i = 0;
    while (i < escaped.size())
    {
        if (escaped[i] != '\\' || i + 6 > escaped.size())
        {
            codePoints.push_back(static_cast<char32_t>(static_cast<unsigned char>(escaped[i])));
            ++i;
            continue;
        }
        const char32_t unit = hexNumber(escaped.substr(i + 2, 4));
        i += 6;
        const bool lowSurrogate = unit >= 0xDC00 && unit <= 0xDFFF;
        if (lowSurrogate && !codePoints.empty() && codePoints.back() >= 0xD800 &&
            codePoints.back() <= 0xDBFF)
        {
            codePoints.back() = 0x10000 + ((codePoints.back() - 0xD800) << 10) + (unit - 0xDC00);
            continue;
        }
        codePoints.push_back(unit);
    }
    return Strings::fromCodePoints(codePoints);
}

/// "x,y" as a point.
[[nodiscard]] Point2D pointOf(std::string_view text)
{
    const std::size_t           comma = text.find(',');
    const std::optional<double> x     = Strings::javaParseDouble(text.substr(0, comma));
    const std::optional<double> y     = comma == std::string_view::npos
                                            ? std::nullopt
                                            : Strings::javaParseDouble(text.substr(comma + 1));
    if (!x.has_value() || !y.has_value())
    {
        ADD_FAILURE() << "no point in the probe's path: " << text;
        return {};
    }
    return {*x, *y};
}

/// The sides of the box a "path op=stroke ... : M a L b L c L d Z" line draws.
void addBoxSides(std::string_view line, ReportProbePage& page)
{
    const std::size_t colon = line.find(" : ");
    if (!line.starts_with("path op=stroke ") || colon == std::string_view::npos)
    {
        ADD_FAILURE() << "a path of the probe that is no stroked box: " << line;
        return;
    }
    std::vector<Point2D> corners;
    std::istringstream   words{std::string(line.substr(colon + 3))};
    std::string          word;
    bool                 closed = false;
    while (words >> word)
    {
        if (word == "M" || word == "L")
        {
            continue;
        }
        if (word == "Z")
        {
            closed = true;
            continue;
        }
        corners.push_back(pointOf(word));
    }
    if (!closed || corners.size() != 4)
    {
        ADD_FAILURE() << "a path of the probe that is no stroked box: " << line;
        return;
    }
    const double width = numberOf(line, "w=");
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        page.lines.push_back(
            {.from = corners.at(i), .to = corners.at((i + 1) % corners.size()), .width = width});
    }
}

void addEntry(std::string_view line, ReportProbePage& page)
{
    if (line.starts_with("text "))
    {
        page.texts.push_back({.origin = {numberOf(line, "x="), numberOf(line, "y=")},
                              .width  = numberOf(line, "w="),
                              .size   = static_cast<float>(numberOf(line, "size=")),
                              .bold   = fieldOf(line, "mode=") == "2",
                              .text   = quotedText(line)});
        if (line.contains("\" angle="))
        {
            ADD_FAILURE() << "a text of the probe that does not run to the right: " << line;
        }
    }
    else if (line.starts_with("line "))
    {
        page.lines.push_back({.from  = {numberOf(line, "x1="), numberOf(line, "y1=")},
                              .to    = {numberOf(line, "x2="), numberOf(line, "y2=")},
                              .width = numberOf(line, "w=")});
    }
    else if (line.starts_with("image "))
    {
        page.images.push_back({.x      = numberOf(line, "x="),
                               .y      = numberOf(line, "y="),
                               .width  = numberOf(line, "w="),
                               .height = numberOf(line, "h=")});
    }
    else if (line.starts_with("path "))
    {
        addBoxSides(line, page);
    }
    else
    {
        ADD_FAILURE() << "a line of the probe's transcript that is not understood: " << line;
    }
}

/// "-- page 1 595.000x842.000" (and " rotated=90") as an empty page.
[[nodiscard]] ReportProbePage pageOf(std::string_view line)
{
    ReportProbePage   page;
    const std::size_t sizeStart = line.find(' ', std::string_view("-- page ").size());
    const std::size_t times     = line.find('x', sizeStart);
    const std::size_t sizeEnd   = line.find(' ', times);
    if (sizeStart == std::string_view::npos || times == std::string_view::npos)
    {
        ADD_FAILURE() << "a page line of the probe that is not understood: " << line;
        return page;
    }
    page.width =
        Strings::javaParseDouble(line.substr(sizeStart + 1, times - sizeStart - 1)).value_or(0.0);
    page.height = Strings::javaParseDouble(line.substr(times + 1, sizeEnd == std::string_view::npos
                                                                      ? sizeEnd
                                                                      : sizeEnd - times - 1))
                      .value_or(0.0);
    if (sizeEnd != std::string_view::npos)
    {
        page.rotation = static_cast<int>(numberOf(line, "rotated="));
    }
    return page;
}

void addFontLine(std::string_view line, ReportProbeFont& font)
{
    if (line.starts_with("glyph "))
    {
        font.glyphs.emplace_back(hexNumber(line.substr(6, 4)),
                                 Strings::parseInt(line.substr(11)).value_or(-1));
    }
    else if (line.starts_with("supplementary "))
    {
        font.supplementary.push_back(
            {.codePoint = hexNumber(line.substr(14, 5)),
             .exists    = fieldOf(line, "exists=") == "true",
             .width     = Strings::parseInt(fieldOf(line, "width=")).value_or(-1)});
    }
    else if (line.starts_with("width "))
    {
        // The fields follow the closing quote; the text may hold blanks.
        const std::string_view fields = line.substr(line.rfind('"') + 1);
        font.widths.push_back({.text  = quotedText(line),
                               .units = Strings::parseInt(fieldOf(fields, "units=")).value_or(-1),
                               .at9   = std::string(fieldOf(fields, "at9=")),
                               .at12  = std::string(fieldOf(fields, "at12="))});
    }
    else if (line.starts_with("ascent "))
    {
        // "ascent at9=6.8378906 descent at9=-2.1621094"
        const std::size_t descent = line.find(" descent ");
        if (descent == std::string_view::npos)
        {
            ADD_FAILURE() << "the probe's ascent line is not understood: " << line;
            return;
        }
        font.ascentAt9  = std::string(fieldOf(line.substr(0, descent), "at9="));
        font.descentAt9 = std::string(fieldOf(line.substr(descent), "at9="));
    }
    // "style" and "default leading" lines: what OpenRocket's fonts and iText's paragraphs give,
    // for the reader of the transcript; the tests pin them by hand.
}

[[nodiscard]] Transcript readTranscript()
{
    Transcript                  transcript;
    const std::filesystem::path path = dataDir().parent_path() / "tools" / "openrocket-print" /
                                       "probes" / "report-layout" / "expected.txt";
    const Result<std::string>   text = readTextFile(path);
    if (!text.has_value())
    {
        ADD_FAILURE() << "the probe report-layout's transcript: " << text.error().toString();
        return transcript;
    }
    bool               inFont = false;
    std::istringstream lines{*text};
    std::string        line;
    while (std::getline(lines, line))
    {
        if (line.empty())
        {
            continue;
        }
        if (line.starts_with("== font "))
        {
            inFont = true;
        }
        else if (line.starts_with("== case "))
        {
            inFont = false;
            transcript.cases.push_back({.name = line.substr(8), .pages = {}});
        }
        else if (inFont)
        {
            addFontLine(line, transcript.font);
        }
        else if (transcript.cases.empty())
        {
            ADD_FAILURE() << "a line of the probe's transcript before its first case: " << line;
        }
        else if (line.starts_with("-- page "))
        {
            transcript.cases.back().pages.push_back(pageOf(line));
        }
        else if (transcript.cases.back().pages.empty())
        {
            ADD_FAILURE() << "a line of the probe's transcript before its case's first page: "
                          << line;
        }
        else
        {
            addEntry(line, transcript.cases.back().pages.back());
        }
    }
    return transcript;
}

[[nodiscard]] const Transcript& transcript()
{
    static const Transcript kTranscript = readTranscript();
    return kTranscript;
}

[[nodiscard]] bool within(double a, double b, double tolerance) noexcept
{
    return std::abs(a - b) <= tolerance;
}

[[nodiscard]] bool nearPoint(Point2D a, Point2D b) noexcept
{
    return within(a.x, b.x, kReportLayoutTolerance) && within(a.y, b.y, kReportLayoutTolerance);
}

[[nodiscard]] bool sameText(const ReportProbeText& a, const ReportProbeText& b) noexcept
{
    return a.text == b.text && a.size == b.size && a.bold == b.bold &&
           nearPoint(a.origin, b.origin) && within(a.width, b.width, kReportWidthTolerance);
}

[[nodiscard]] bool sameLine(const ReportProbeLine& a, const ReportProbeLine& b) noexcept
{
    const bool sameWay  = nearPoint(a.from, b.from) && nearPoint(a.to, b.to);
    const bool otherWay = nearPoint(a.from, b.to) && nearPoint(a.to, b.from);
    return (sameWay || otherWay) && within(a.width, b.width, kReportWidthTolerance);
}

[[nodiscard]] bool sameImage(const Rectangle2D& a, const Rectangle2D& b) noexcept
{
    return within(a.x, b.x, kReportLayoutTolerance) && within(a.y, b.y, kReportLayoutTolerance) &&
           within(a.width, b.width, kReportLayoutTolerance) &&
           within(a.height, b.height, kReportLayoutTolerance);
}

[[nodiscard]] std::string describe(const ReportProbeText& text)
{
    return std::format("text \"{}\" at ({:.3f}, {:.3f}) width {:.3f} size {}{}", text.text,
                       text.origin.x, text.origin.y, text.width, text.size,
                       text.bold ? " bold" : "");
}

[[nodiscard]] std::string describe(const ReportProbeLine& line)
{
    return std::format("line ({:.3f}, {:.3f}) to ({:.3f}, {:.3f}) width {:.3f}", line.from.x,
                       line.from.y, line.to.x, line.to.y, line.width);
}

[[nodiscard]] std::string describe(const Rectangle2D& image)
{
    return std::format("picture at ({:.3f}, {:.3f}) size {:.3f} x {:.3f}", image.x, image.y,
                       image.width, image.height);
}

/// What differs between two lists whose order does not count: each of @p expected is taken by
/// the first of @p actual it is the same as that no other took.
template <class Entry, class Same>
void listDifferences(const std::vector<Entry>& actual, const std::vector<Entry>& expected,
                     Same same, std::vector<std::string>& differences)
{
    std::vector<bool> taken(actual.size(), false);
    for (const Entry& wanted : expected)
    {
        bool found = false;
        for (std::size_t i = 0; i < actual.size() && !found; ++i)
        {
            if (!taken[i] && same(actual[i], wanted))
            {
                taken[i] = true;
                found    = true;
            }
        }
        if (!found)
        {
            differences.push_back(std::format("  missing:    {}", describe(wanted)));
        }
    }
    for (std::size_t i = 0; i < actual.size(); ++i)
    {
        if (!taken[i])
        {
            differences.push_back(std::format("  unexpected: {}", describe(actual[i])));
        }
    }
}

/// A STROKE of straight segments as its lines (a border's one, a box's four), or nothing.
[[nodiscard]] std::vector<ReportProbeLine> linesOf(const PrintItem& item)
{
    const std::vector<PathSegment>& segments = item.path().segments();
    std::vector<ReportProbeLine>    lines;
    if (item.kind() != PrintItem::Kind::STROKE || segments.size() < 2 ||
        segments.front().type != PathSegment::Type::MOVE_TO)
    {
        return lines;
    }
    const auto    width = static_cast<double>(item.stroke().getLineWidth());
    const Point2D start = segments.front().points.front();
    Point2D       from  = start;
    for (std::size_t i = 1; i < segments.size(); ++i)
    {
        const bool closes =
            segments[i].type == PathSegment::Type::CLOSE && i + 1 == segments.size();
        if (segments[i].type != PathSegment::Type::LINE_TO && !closes)
        {
            return {};
        }
        const Point2D to = closes ? start : segments[i].points.front();
        lines.push_back({.from = from, .to = to, .width = width});
        from = to;
    }
    return lines;
}

/// The items of a page as the probe would read them back; an item it could not read back that
/// way is a difference.
[[nodiscard]] ReportProbePage readBack(std::span<const PrintItem> items,
                                       std::vector<std::string>&  differences)
{
    ReportProbePage page;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT && item.font() == PrintItem::Font::REPORT_SERIF &&
            item.rotation() == 0.0)
        {
            page.texts.push_back({.origin = item.origin(),
                                  .width  = static_cast<double>(item.width()),
                                  .size   = item.pointSize(),
                                  .bold   = item.bold(),
                                  .text   = std::string(item.textString())});
        }
        else if (const std::vector<ReportProbeLine> lines = linesOf(item); !lines.empty())
        {
            page.lines.insert(page.lines.end(), lines.begin(), lines.end());
        }
        else if (item.isBox())
        {
            page.images.push_back(item.bounds());
        }
        else
        {
            std::ostringstream text;
            text << item;
            differences.push_back(std::format("  no item of a report: {}", text.str()));
        }
    }
    return page;
}

}  // namespace

const ReportFontMetrics& bundledReportFont()
{
    static const ReportFontMetrics kFont = [] {
        Result<ReportFontMetrics> font = ReportFontMetrics::fromFile(
            dataDir() / pathFromUtf8(ReportFontMetrics::kBundledFontPath));
        if (!font.has_value())
        {
            // The test that asked fails with the reason; the next one asks again.
            throw std::runtime_error(
                std::format("the reports' font cannot be read: {}", font.error().toString()));
        }
        return std::move(*font);
    }();
    return kFont;
}

const ReportTextMeasurer& bundledReportMeasurer()
{
    static const std::unique_ptr<ReportTextMeasurer> kMeasurer =
        ReportTextMeasurer::forFont(bundledReportFont());
    return *kMeasurer;
}

const ReportProbeFont& reportProbeFont()
{
    return transcript().font;
}

std::vector<std::string> reportProbeCaseNames()
{
    std::vector<std::string> names;
    for (const ReportProbeCase& probeCase : transcript().cases)
    {
        names.push_back(probeCase.name);
    }
    return names;
}

const ReportProbeCase& reportProbeCase(std::string_view name)
{
    static const ReportProbeCase        kNone;
    const std::vector<ReportProbeCase>& cases = transcript().cases;
    const auto found = std::ranges::find(cases, name, &ReportProbeCase::name);
    if (found == cases.end())
    {
        ADD_FAILURE() << "the probe report-layout has no case " << name;
        return kNone;
    }
    return *found;
}

::testing::AssertionResult reportPagesMatchProbe(std::span<const std::vector<PrintItem>> pages,
                                                 const ReportProbeCase&                  expected)
{
    constexpr std::size_t    kMostDifferences = 40;
    std::vector<std::string> differences;
    if (pages.size() != expected.pages.size())
    {
        differences.push_back(
            std::format("  {} pages, the probe's has {}", pages.size(), expected.pages.size()));
    }
    for (std::size_t i = 0; i < std::min(pages.size(), expected.pages.size()); ++i)
    {
        std::vector<std::string> onPage;
        const ReportProbePage    actual = readBack(pages[i], onPage);
        listDifferences(actual.texts, expected.pages[i].texts, sameText, onPage);
        listDifferences(actual.lines, expected.pages[i].lines, sameLine, onPage);
        listDifferences(actual.images, expected.pages[i].images, sameImage, onPage);
        if (!onPage.empty())
        {
            differences.push_back(std::format(" page {}:", i + 1));
            differences.insert(differences.end(), onPage.begin(), onPage.end());
        }
    }
    if (differences.empty())
    {
        return ::testing::AssertionSuccess();
    }
    ::testing::AssertionResult failure = ::testing::AssertionFailure();
    failure << "not the probe's case " << expected.name << ":";
    for (std::size_t i = 0; i < std::min(differences.size(), kMostDifferences); ++i)
    {
        failure << "\n" << differences[i];
    }
    if (differences.size() > kMostDifferences)
    {
        failure << "\n  ... and " << (differences.size() - kMostDifferences) << " more lines";
    }
    return failure;
}

ReportFlow probeFlow(const PageSize& pageSize)
{
    return {pageSize, bundledReportMeasurer()};
}

::testing::AssertionResult reportFlowMatchesProbe(const ReportFlow& flow, std::string_view caseName)
{
    return reportPagesMatchProbe(flow.pages(), reportProbeCase(caseName));
}

ReportTable probeTable(std::vector<float> widths)
{
    ReportTable table(std::move(widths));
    table.setSpacingBefore(5.0F);
    table.setSpacingAfter(10.0F);
    return table;
}

ReportCell probeBodyCell(std::string_view value)
{
    return ReportCell::ofPhrase(std::string(value), ReportTextStyle::smallStyle(), 3.0F);
}

void addProbeHeaderRow(ReportTable& table, std::initializer_list<std::string_view> values)
{
    for (const std::string_view value : values)
    {
        ReportCell cell                   = probeBodyCell(value);
        cell.borderBottom                 = true;
        cell.paragraphs.front().alignment = ReportAlignment::CENTER;
        table.addCell(std::move(cell));
    }
    table.setHeaderRows(1);
}

void addProbeLabelValue(ReportTable& table, std::string_view label, std::string_view value)
{
    table.addCell(ReportCell::ofPhrase(std::string(label), ReportTextStyle::boldStyle(), 3.0F));
    table.addCell(probeBodyCell(value));
}

ReportParagraph probeTitle(std::string_view text)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::bigBoldStyle());
    paragraph.spacingAfter = 10.0F;
    return paragraph;
}

ReportParagraph probeHeading(std::string_view text)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::bigBoldStyle());
    paragraph.spacingBefore = 6.0F;
    paragraph.spacingAfter  = 6.0F;
    return paragraph;
}

ReportParagraph probeSubheading(std::string_view text)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::boldStyle());
    paragraph.spacingBefore = 8.0F;
    paragraph.spacingAfter  = 3.0F;
    return paragraph;
}

ReportParagraph probeParagraph(std::string_view text)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::normalStyle());
    paragraph.spacingAfter = 8.0F;
    return paragraph;
}

ReportParagraph probeLine(std::string_view text, float leading, float before, float after)
{
    ReportParagraph paragraph =
        ReportParagraph::ofText(std::string(text), ReportTextStyle::normalStyle(), leading);
    paragraph.spacingBefore = before;
    paragraph.spacingAfter  = after;
    return paragraph;
}

std::string probeHugeWord(int length)
{
    std::string word;
    word.reserve(static_cast<std::size_t>(length));
    for (int i = 0; i < length; ++i)
    {
        word += static_cast<char>('a' + (i % 26));
    }
    return word;
}

void addProbeLines(ReportFlow& flow, int count, float leading)
{
    for (int i = 0; i < count; ++i)
    {
        flow.add(probeLine(std::format("line {}", i), leading, 0.0F, 0.0F));
    }
}

ReportCell probeCreatedCell(std::string_view text, const ReportTextStyle& style)
{
    return ReportCell::ofText(std::string(text), style);
}

ReportCell probeNameCell(std::string_view name, int level, std::optional<std::string_view> preset)
{
    ReportParagraph paragraph;
    paragraph.leading = 12.0F;
    paragraph.indent  = static_cast<float>((level - 2) * 10);
    paragraph.runs.push_back({.text = std::string(name), .style = ReportTextStyle::normalStyle()});
    if (preset.has_value())
    {
        paragraph.runs.back().text += '\n';
        paragraph.runs.push_back(
            {.text = std::string(*preset), .style = ReportTextStyle::smallStyle()});
    }
    ReportCell cell   = ReportCell::ofParagraph(std::move(paragraph));
    cell.colspan      = 2;
    cell.borderBottom = true;
    return cell;
}

namespace
{

/// DesignReport.addFlightData()'s table of labels and values.
[[nodiscard]] ReportTable probeLabelTable(int labelRows)
{
    static constexpr std::array<std::string_view, 8> kLabels{
        "Altitude",         "Flight Time",  "Time to Apogee",         "Optimum Delay",
        "Velocity off Pad", "Max Velocity", "Velocity at Deployment", "Landing Velocity"};
    static constexpr std::array<std::string_view, 8> kValues{
        "50.6 m", "22.4 s", "3.01 s", "1.24 s", "14.2 m/s", "30.7 m/s", "2.64 m/s", "7.36 m/s"};
    ReportTable labels({3.0F, 2.0F});
    for (std::size_t i = 0; std::cmp_less(i, labelRows); ++i)
    {
        labels.addCell(probeCreatedCell(kLabels.at(i % kLabels.size())));
        labels.addCell(probeCreatedCell(kValues.at(i % kValues.size())));
    }
    return labels;
}

/// A cell of DesignReport.addMotorData()'s table.
[[nodiscard]] ReportCell probeMotorCell(std::string_view text, const ReportTextStyle& style,
                                        bool first, bool top, bool bottom)
{
    ReportCell cell   = probeCreatedCell(text, style);
    cell.borderTop    = top;
    cell.borderBottom = bottom;
    if (first)
    {
        cell.paddingLeft = 10.0F;
    }
    return cell;
}

/// DesignReport.addMotorData()'s table.
[[nodiscard]] ReportTable probeMotorTable(const std::vector<std::vector<std::string>>& motors,
                                          bool                                         total)
{
    static constexpr std::array<std::string_view, 8> kHeads{
        "Motor",         "Avg Thrust",   "Burn Time", "Max Thrust",
        "Total Impulse", "Thrust to Wt", "Motor Wt",  "Size"};
    ReportTable table = ReportTable::ofColumns(8);
    for (std::size_t i = 0; i < kHeads.size(); ++i)
    {
        table.addCell(
            probeMotorCell(kHeads.at(i), ReportTextStyle::smallStyle(), i == 0, false, true));
    }
    bool top = true;
    for (const std::vector<std::string>& motor : motors)
    {
        for (std::size_t i = 0; i < motor.size(); ++i)
        {
            table.addCell(
                probeMotorCell(motor[i], ReportTextStyle::normalStyle(), i == 0, top, false));
        }
        top = false;
    }
    if (total)
    {
        static constexpr std::array<std::string_view, 8> kTotals{"Total:",  "",        "",      "",
                                                                 "4.64 Ns", "10.98:1", "6.6 g", ""};
        for (std::size_t i = 0; i < kTotals.size(); ++i)
        {
            table.addCell(
                probeMotorCell(kTotals.at(i), ReportTextStyle::normalStyle(), i == 0, true, false));
        }
    }
    return table;
}

}  // namespace

void addProbeConfiguration(ReportFlow& flow, std::optional<std::string_view> heading, float leading,
                           int labelRows, const std::vector<std::vector<std::string>>& motors,
                           bool total, bool keptTogether)
{
    ReportTable     parent({1.0F, 3.0F});
    ReportParagraph paragraph;
    if (heading.has_value())
    {
        paragraph =
            ReportParagraph::ofText(std::string(*heading), ReportTextStyle::boldStyle(), leading);
        paragraph.spacingAfter = 3.0F;
        if (!keptTogether)
        {
            flow.add(paragraph);
        }
        ReportCell labels   = ReportCell::ofTable(probeLabelTable(labelRows));
        labels.borderRight  = true;
        labels.insetBorders = true;
        parent.addCell(std::move(labels));
    }
    ReportCell motorCell   = ReportCell::ofTable(probeMotorTable(motors, total));
    motorCell.borderLeft   = true;
    motorCell.insetBorders = true;
    parent.addCell(std::move(motorCell));
    if (keptTogether)
    {
        flow.add(paragraph, parent);
        return;
    }
    flow.add(parent);
}

std::vector<std::string> reportProbeTexts(const ReportProbePage& page)
{
    std::vector<std::string> texts;
    texts.reserve(page.texts.size());
    for (const ReportProbeText& text : page.texts)
    {
        texts.push_back(text.text);
    }
    return texts;
}

}  // namespace QtRocket::Test
