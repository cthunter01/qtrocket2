#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/ReportTextStyle.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "goldens/GoldenExamples.h"
#include "print/PrintReportGoldens.h"
#include "print/ReportLayoutProbeTranscript.h"

// The golden family print-report (tools/openrocket-print/README.md) as it is committed: its
// manifest, its files and what the cases promise each other. The family holds OpenRocket's design
// report and parts detail read back from iText's PDF, with QtRocket's fixes of seven OpenRocket
// bugs applied by the generator (tool fixes: copies of DesignReport and
// PartsDetailVisitorStrategy with each fix behind a switch); the reports' models compare with it
// (printReportPageDifferences()). Here: the cases are the ones the plan names and every file is
// one of theirs; the tool fixes are the seven switches, each with its marker and the cases it
// changes; a case names a fix exactly when OpenRocket's own pages differ from QtRocket's; every
// design loads and settles; every text is as wide as the reports' font makes it
// (ReportTextMeasurer, so no golden holds a character DejaVu Serif lacks: iText gives such a
// character no width, QtRocket the missing glyph's); a design report has its title, its six data
// lines and a figure record that says where they are, a parts detail its title; and what is kept
// as OpenRocket has it is there to be seen.

namespace
{

using QtRocket::Color;
using QtRocket::LoadedDocument;
using QtRocket::PageSize;
using QtRocket::PaperOrientation;
using QtRocket::PaperSize;
using QtRocket::PrintItem;
using QtRocket::Rectangle2D;
using QtRocket::ReportTextStyle;
using QtRocket::Result;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::goldenExamples;
using QtRocket::Test::kPrintReportDesignReport;
using QtRocket::Test::kPrintReportPartsDetail;
using QtRocket::Test::kPrintReportWidthTolerance;
using QtRocket::Test::loadPrintReportCase;
using QtRocket::Test::loadPrintReportDesign;
using QtRocket::Test::PrintReportBox;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::PrintReportCaseData;
using QtRocket::Test::printReportCases;
using QtRocket::Test::printReportCaseTestName;
using QtRocket::Test::PrintReportConfiguration;
using QtRocket::Test::PrintReportFigure;
using QtRocket::Test::printReportGoldenDir;
using QtRocket::Test::printReportItemsOf;
using QtRocket::Test::PrintReportManifest;
using QtRocket::Test::printReportManifest;
using QtRocket::Test::PrintReportMotor;
using QtRocket::Test::PrintReportPage;
using QtRocket::Test::printReportPageDifferences;
using QtRocket::Test::PrintReportText;
using QtRocket::Test::PrintReportToolFix;
using QtRocket::Test::PrintReportTotal;
using QtRocket::Test::PrintReportValues;

using Problems = std::vector<std::string>;

/// A switch of the generator and the marker of the OpenRocket bug it fixes.
struct SwitchMarker
{
    std::string_view switchName;
    std::string_view kind;
    std::string_view bug;
};

// The seven tool fixes, in the manifest's order. Each marker is on one line, unbroken, so that it
// is found when the bugs get their numbers.
// clang-format off
constexpr std::array<SwitchMarker, 7> kSwitches{{
    {.switchName = "design-report-dropped-configuration", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): The design report drops a configuration that has no simulation data"},
    {.switchName = "design-report-first-simulation-with-data", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): The first simulation of a configuration is taken even when it has no data"},
    {.switchName = "design-report-all-stages", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): The design report's mass, stability, CG and CP are of the stages active in the design view"},
    {.switchName = "design-report-figure-band", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): A slim rocket's data lines are printed over the figure; a wide rocket pushes the text off the page"},
    {.switchName = "design-report-strip-brackets", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): stripBrackets removes every bracket of a configuration's name"},
    {.switchName = "parts-detail-stage-selection", .kind = kPrintReportPartsDetail,
     .bug = "OpenRocket bug (to be numbered): The parts detail ignores the stage selection"},
    {.switchName = "design-report-heading-with-table", .kind = kPrintReportDesignReport,
     .bug = "OpenRocket bug (to be numbered): A configuration's heading is left alone at a page's foot"},
}};
// clang-format on

/// The three examples whose design report is also printed on other papers and turned, and the
/// ends of those cases' names.
constexpr std::array<std::string_view, 3> kVariedExamples{
    "example-a-simple-model-rocket",
    "example-three-stage-low-power-rocket",
    "example-parallel-booster-staging",
};
constexpr std::array<std::string_view, 7> kVariants{
    "-a4",           "-a3-landscape", "-letter-rotated", "-a5", "-letter-landscape",
    "-a4-landscape", "-a5-landscape",
};

/// The synthetic designs of the design report.
constexpr std::array<std::string_view, 10> kSyntheticReports{
    "report-no-data",     "report-inactive-stage", "report-many-configurations",
    "report-no-motors",   "report-empty",          "report-slim",
    "report-wide",        "report-brackets",       "report-parallel",
    "report-many-motors",
};

/// The parts detail's cases beside the 16 examples.
constexpr std::array<std::string_view, 8> kOtherPartsDetails{
    "parts-every-kind",
    "parts-every-kind-a4",
    "parts-every-kind-a5",
    "parts-every-kind-letter-landscape",
    "parts-every-kind-a4-landscape",
    "parts-every-kind-a5-landscape",
    "example-three-stage-low-power-rocket-stage-2",
    "parts-presets",
};

/// The manifest, or after a failure of the current test an empty one.
[[nodiscard]] const PrintReportManifest& manifestOrFail()
{
    static const PrintReportManifest   kNone;
    const Result<PrintReportManifest>& manifest = printReportManifest();
    if (!manifest.has_value())
    {
        ADD_FAILURE() << manifest.error().toString();
        return kNone;
    }
    return *manifest;
}

/// The file of @p reportCase, or after a failure of the current test an empty one.
[[nodiscard]] const PrintReportCaseData& caseOrFail(const PrintReportCase& reportCase)
{
    static const PrintReportCaseData   kNone;
    const Result<PrintReportCaseData>& data = loadPrintReportCase(reportCase);
    if (!data.has_value())
    {
        ADD_FAILURE() << data.error().toString();
        return kNone;
    }
    return *data;
}

[[nodiscard]] std::vector<std::string> namesOf(const std::vector<PrintReportCase>& cases)
{
    std::vector<std::string> names;
    names.reserve(cases.size());
    for (const PrintReportCase& reportCase : cases)
    {
        names.push_back(reportCase.name);
    }
    return names;
}

/// The names of the 16 examples' golden inputs ("example-a-simple-model-rocket"), in order.
[[nodiscard]] std::vector<std::string> exampleNames()
{
    std::vector<std::string> names;
    names.reserve(goldenExamples().size());
    for (const GoldenExample& example : goldenExamples())
    {
        names.push_back(example.name);
    }
    return names;
}

/// The design report's cases as the plan names them: the examples, the three examples' variants,
/// the synthetic designs.
[[nodiscard]] std::vector<std::string> plannedDesignReports()
{
    std::vector<std::string> names = exampleNames();
    for (const std::string_view example : kVariedExamples)
    {
        for (const std::string_view variant : kVariants)
        {
            names.push_back(std::format("{}{}", example, variant));
        }
    }
    names.insert(names.end(), kSyntheticReports.begin(), kSyntheticReports.end());
    return names;
}

[[nodiscard]] std::vector<std::string> plannedPartsDetails()
{
    std::vector<std::string> names = exampleNames();
    names.insert(names.end(), kOtherPartsDetails.begin(), kOtherPartsDetails.end());
    return names;
}

constexpr std::string_view kLandscape = "-landscape";

/// The paper the name of a case ends with, before its orientation: Letter when it names none.
[[nodiscard]] PaperSize paperNamedBy(std::string_view name)
{
    if (name.ends_with(kLandscape))
    {
        name.remove_suffix(kLandscape.size());
    }
    if (name.ends_with("-a3"))
    {
        return PaperSize::A3;
    }
    if (name.ends_with("-a4"))
    {
        return PaperSize::A4;
    }
    if (name.ends_with("-a5"))
    {
        return PaperSize::A5;
    }
    return PaperSize::LETTER;
}

/// What is wrong with the paper, the rotation and the presets of the manifest's cases.
[[nodiscard]] Problems caseSettingProblems(const PrintReportManifest& manifest)
{
    Problems problems;
    for (const PrintReportCase& reportCase : manifest.cases)
    {
        const std::string_view name      = reportCase.name;
        const bool             turned    = name.ends_with("-letter-rotated");
        const bool             landscape = reportCase.orientation == PaperOrientation::LANDSCAPE;
        if (reportCase.paper != paperNamedBy(name) || landscape != name.ends_with(kLandscape))
        {
            problems.push_back(std::format("{}: another paper or orientation", name));
        }
        // A turned figure is turned by a quarter; the family writes Math.PI / 2 as it is.
        const double rotation = turned ? std::numbers::pi / 2.0 : 0.0;
        if (reportCase.rotation != rotation)
        {
            problems.push_back(std::format("{}: rotation {}", name, reportCase.rotation));
        }
        if (reportCase.examplePresets != (name == "parts-presets"))
        {
            problems.push_back(std::format("{}: presets", name));
        }
        if (reportCase.pages < 1)
        {
            problems.push_back(std::format("{}: no page", name));
        }
    }
    return problems;
}

/// The files below @p directory, relative to it, with '/' between the parts.
[[nodiscard]] std::set<std::string> filesBelow(const std::filesystem::path& directory)
{
    std::set<std::string> files;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(directory))
    {
        if (entry.is_regular_file())
        {
            files.insert(entry.path().lexically_relative(directory).generic_string());
        }
    }
    return files;
}

/// The files the manifest promises: itself, a file for each case and the synthetic designs.
[[nodiscard]] std::set<std::string> promisedFiles(const PrintReportManifest& manifest)
{
    constexpr std::string_view kFamily = "tests/data/goldens/print/print-report/";
    std::set<std::string>      files{"manifest.json"};
    for (const PrintReportCase& reportCase : manifest.cases)
    {
        files.insert(reportCase.file);
    }
    for (const std::string& design : manifest.designs)
    {
        const std::string_view source = design;
        files.insert(
            std::string{source.starts_with(kFamily) ? source.substr(kFamily.size()) : source});
    }
    return files;
}

/// What is wrong with the manifest's tool fixes against kSwitches.
[[nodiscard]] Problems toolFixProblems(const PrintReportManifest& manifest)
{
    Problems problems;
    if (manifest.toolFixes.size() != kSwitches.size())
    {
        problems.push_back(std::format("{} tool fixes", manifest.toolFixes.size()));
        return problems;
    }
    for (std::size_t i = 0; i < kSwitches.size(); ++i)
    {
        const PrintReportToolFix& fix      = manifest.toolFixes[i];
        const SwitchMarker&       expected = kSwitches.at(i);
        if (fix.switchName != expected.switchName || fix.kind != expected.kind)
        {
            problems.push_back(std::format("the fix {} is {} of {}", i, fix.switchName, fix.kind));
        }
        if (fix.bug != expected.bug)
        {
            problems.push_back(std::format("{}: the marker is \"{}\"", fix.switchName, fix.bug));
        }
        if (fix.source.empty() || fix.java.empty() || fix.qtrocket.empty() || fix.rule.empty())
        {
            problems.push_back(std::format("{}: a text is empty", fix.switchName));
        }
        if (fix.cases.empty())
        {
            problems.push_back(std::format("{}: no case shows it", fix.switchName));
        }
        const std::vector<std::string> known = namesOf(printReportCases(fix.kind));
        for (const std::string& name : fix.cases)
        {
            if (std::ranges::find(known, name) == known.end())
            {
                problems.push_back(
                    std::format("{}: no {} case {}", fix.switchName, fix.kind, name));
            }
        }
    }
    return problems;
}

/// The switches of the manifest's fixes that list @p reportCase, in the manifest's order.
[[nodiscard]] std::vector<std::string> fixesListing(const PrintReportManifest& manifest,
                                                    const PrintReportCase&     reportCase)
{
    std::vector<std::string> switches;
    for (const PrintReportToolFix& fix : manifest.toolFixes)
    {
        if (fix.kind == reportCase.kind &&
            std::ranges::find(fix.cases, reportCase.name) != fix.cases.end())
        {
            switches.push_back(fix.switchName);
        }
    }
    return switches;
}

/// True when the two lists of pages hold the same things at the same places.
[[nodiscard]] bool samePages(const std::vector<PrintReportPage>& a,
                             const std::vector<PrintReportPage>& b)
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        const std::vector<PrintItem> items = printReportItemsOf(b[i]);
        if (!printReportPageDifferences(a[i], items).empty())
        {
            return false;
        }
    }
    return true;
}

/// What the items made from each page of @p pages differ in from the page: nothing.
[[nodiscard]] Problems roundTripProblems(const std::vector<PrintReportPage>& pages,
                                         std::string_view                    what)
{
    Problems problems;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        const std::vector<PrintItem> items = printReportItemsOf(pages[i]);
        const std::size_t            count =
            pages[i].texts.size() + pages[i].lines.size() + pages[i].boxes.size();
        if (items.size() != count)
        {
            problems.push_back(
                std::format("{} {}: {} items of {} entries", what, i + 1, items.size(), count));
        }
        for (const std::string& difference : printReportPageDifferences(pages[i], items))
        {
            problems.push_back(std::format("{} {}: {}", what, i + 1, difference));
        }
    }
    return problems;
}

/// The texts of @p pages that the reports' font does not make as wide as the family says, or
/// that are in no style of the reports.
[[nodiscard]] Problems textWidthProblems(const std::vector<PrintReportPage>& pages,
                                         std::string_view                    what)
{
    Problems problems;
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        for (const PrintReportText& text : pages[i].texts)
        {
            const ReportTextStyle style{.size = text.size, .bold = text.bold, .color = text.color};
            const auto            width =
                static_cast<double>(bundledReportMeasurer().textWidth(text.text, style));
            if (std::abs(width - text.width) > kPrintReportWidthTolerance)
            {
                problems.push_back(std::format("{} {}: \"{}\" is {} wide, measured {}", what, i + 1,
                                               text.text, text.width, width));
            }
            if (text.color != Color::black() || text.text.empty())
            {
                problems.push_back(
                    std::format("{} {}: \"{}\" is empty or not black", what, i + 1, text.text));
            }
        }
    }
    return problems;
}

/// How many texts of @p page are @p content in the bold style of @p size points.
[[nodiscard]] std::ptrdiff_t countBold(const PrintReportPage& page, std::string_view content,
                                       float size)
{
    return std::ranges::count_if(page.texts, [&](const PrintReportText& text) {
        return text.text == content && text.bold && text.size == size;
    });
}

/// The runs of @p page that start at the data lines' left edge, x = 35, in the file's order.
[[nodiscard]] std::vector<PrintReportText> dataLinesOf(const PrintReportPage& page)
{
    constexpr double             kLeft = 35.0;
    std::vector<PrintReportText> lines;
    for (const PrintReportText& text : page.texts)
    {
        if (text.origin.x == kLeft)
        {
            lines.push_back(text);
        }
    }
    return lines;
}

/// What is wrong with the six data lines of a design report's first page: the rocket's name,
/// then the five labels, 16 points apart in the normal style.
[[nodiscard]] Problems dataLineProblems(const PrintReportPage& page)
{
    constexpr double                          kLeading = 16.0;
    constexpr std::array<std::string_view, 5> kLabels{"Stages: ", "Mass (",
                                                      "Stability: ", "CG: ", "CP: "};
    const std::vector<PrintReportText>        lines = dataLinesOf(page);
    Problems                                  problems;
    if (lines.size() != kLabels.size() + 1)
    {
        problems.push_back(std::format("{} data lines", lines.size()));
        return problems;
    }
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const double baseline = lines.front().origin.y + (kLeading * static_cast<double>(i));
        if (lines[i].origin.y != baseline || lines[i].size != ReportTextStyle::kNormalSize ||
            lines[i].bold)
        {
            problems.push_back(std::format("the line {} is at {}", i, lines[i].origin.y));
        }
        if (i > 0 && !lines[i].text.starts_with(kLabels.at(i - 1)))
        {
            problems.push_back(std::format("the line {} is \"{}\"", i, lines[i].text));
        }
    }
    return problems;
}

/// The figure's boxes of @p page.
[[nodiscard]] std::vector<PrintReportBox> figureBoxesOf(const PrintReportPage& page)
{
    std::vector<PrintReportBox> boxes;
    for (const PrintReportBox& box : page.boxes)
    {
        if (box.kind == "figure")
        {
            boxes.push_back(box);
        }
    }
    return boxes;
}

/// What is wrong with the figure record of a design report on a page of @p pageSize whose first
/// page is @p page: the numbers follow from the page and from each other as the manifest's rule
/// of design-report-figure-band says, the box is the subject bounds on the page, and the first
/// data line is where the record puts it.
[[nodiscard]] Problems figureProblems(const PrintReportFigure& figure, const PageSize& pageSize,
                                      const PrintReportPage& page)
{
    constexpr double kNear = 1e-9;
    Problems         problems;
    const int        pw = static_cast<int>(pageSize.width) + 2;
    const int        ph = (static_cast<int>(pageSize.height) / 2) + 1;
    if (figure.pageImageableWidth != pw || figure.pageImageableHeight != ph ||
        figure.graphicsOffsetY != static_cast<double>(pageSize.height) - (2.0 * ph))
    {
        problems.emplace_back("the page's numbers");
    }
    // The first line: 70 + figHeightPts + 16 below the Graphics2D's origin, or below the figure.
    const bool   below       = static_cast<double>(figure.firstLine) < figure.figureBottom;
    const int    lowered     = static_cast<int>(std::ceil(figure.figureBottom)) + 9;
    const int    firstLine   = below ? lowered : figure.firstLine;
    const int    band        = 2 * ph;
    const int    diagram     = below ? band - lowered + 16 : band - 70 - figure.figHeightPts;
    const auto   lines       = dataLinesOf(page);
    const double firstOnPage = lines.empty() ? 0.0 : lines.front().origin.y;
    if (figure.firstLine != 70 + figure.figHeightPts + 16 || figure.diagramHeight != diagram ||
        firstOnPage != figure.graphicsOffsetY + firstLine)
    {
        problems.push_back(std::format("the first line is at {}, the record says {} and {}",
                                       firstOnPage, figure.firstLine, figure.figureBottom));
    }
    if (figure.heightLimited && figure.figHeightPts != ph)
    {
        problems.emplace_back("a figure as high as the band has figHeightPts = PH");
    }
    // The box: the subject bounds under the transform (y up in metres, down on the page), none
    // for a subject without width or height.
    const std::vector<PrintReportBox> boxes  = figureBoxesOf(page);
    const Rectangle2D&                bounds = figure.subjectBounds;
    const bool                        empty  = bounds.width == 0.0 || bounds.height == 0.0;
    if (boxes.size() != (empty ? 0U : 1U))
    {
        problems.push_back(std::format("{} figure boxes", boxes.size()));
        return problems;
    }
    if (empty)
    {
        return problems;
    }
    const double left   = (figure.transform[0] * bounds.x) + figure.transform[4];
    const double top    = (figure.transform[3] * (bounds.y + bounds.height)) + figure.transform[5];
    const double width  = figure.transform[0] * bounds.width;
    const double height = -figure.transform[3] * bounds.height;
    const Rectangle2D& box = boxes.front().bounds;
    if (std::abs(box.x - left) > kNear || std::abs(box.y - top) > kNear ||
        std::abs(box.width - width) > kNear || std::abs(box.height - height) > kNear)
    {
        problems.push_back(
            std::format("the box is at ({}, {}) of {} x {}, the record says "
                        "({}, {}) of {} x {}",
                        box.x, box.y, box.width, box.height, left, top, width, height));
    }
    return problems;
}

/// True when @p stages are the numbers from 0 up, at least one.
[[nodiscard]] bool isEveryStage(const std::vector<int>& stages)
{
    int next = 0;
    return !stages.empty() &&
           std::ranges::all_of(stages, [&next](int stage) { return stage == next++; });
}

/// What is wrong with the stages the parts details print: every stage of the design, the numbers
/// from 0 up, but for the one case that prints the second of three stages alone.
[[nodiscard]] Problems stageProblems(const std::vector<PrintReportCase>& partsDetails)
{
    Problems problems;
    for (const PrintReportCase& reportCase : partsDetails)
    {
        const bool one = reportCase.name == "example-three-stage-low-power-rocket-stage-2";
        const bool right =
            one ? reportCase.stages == std::vector<int>{1} : isEveryStage(reportCase.stages);
        if (!right)
        {
            problems.push_back(
                std::format("{}: {} stages", reportCase.name, reportCase.stages.size()));
        }
    }
    return problems;
}

/// The values of a design report's @p data, or after a failure of the current test none.
[[nodiscard]] const PrintReportValues& valuesOrFail(const PrintReportCaseData& data)
{
    static const PrintReportValues kNone;
    if (!data.values.has_value())
    {
        ADD_FAILURE() << data.info.name << " has no values";
        return kNone;
    }
    return *data.values;
}

/// The figure record of a design report's @p data, or after a failure of the current test none.
[[nodiscard]] const PrintReportFigure& figureOrFail(const PrintReportCaseData& data)
{
    static const PrintReportFigure kNone;
    if (!data.figure.has_value())
    {
        ADD_FAILURE() << data.info.name << " has no figure";
        return kNone;
    }
    return *data.figure;
}

/// The Total row of @p configuration, or after a failure of the current test an empty one.
[[nodiscard]] PrintReportTotal totalOrFail(const PrintReportConfiguration& configuration)
{
    if (!configuration.total.has_value())
    {
        ADD_FAILURE() << "the configuration " << configuration.id << " has no Total row";
        return {};
    }
    return *configuration.total;
}

/// The sum of count times thrust-to-weight over the motors of @p configuration, of the stage
/// @p stage alone or of every stage.
[[nodiscard]] double thrustToWeightOf(const PrintReportConfiguration& configuration,
                                      std::optional<int>              stage)
{
    double sum = 0.0;
    for (const PrintReportMotor& motor : configuration.motors)
    {
        if (!stage.has_value() || motor.stage == *stage)
        {
            sum += motor.thrustToWeight * motor.count;
        }
    }
    return sum;
}

/// The case @p name of @p kind, or after a failure of the current test an empty one.
[[nodiscard]] PrintReportCase caseNamed(std::string_view kind, std::string_view name)
{
    for (const PrintReportCase& reportCase : printReportCases(kind))
    {
        if (reportCase.name == name)
        {
            return reportCase;
        }
    }
    ADD_FAILURE() << "no " << kind << " case " << name;
    return {};
}

/// True when a text of the first page of @p pages starts with @p start.
[[nodiscard]] bool firstPageHasTextStarting(const std::vector<PrintReportPage>& pages,
                                            std::string_view                    start)
{
    return !pages.empty() &&
           std::ranges::any_of(pages.front().texts, [&](const PrintReportText& text) {
               return text.text.starts_with(start);
           });
}

// ------------------------------------------------------------------------------------------------
// The manifest
// ------------------------------------------------------------------------------------------------

TEST(PrintReportGolden, TheManifestNamesTheFamily)
{
    const PrintReportManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.family, "print-report");
    EXPECT_EQ(manifest.itext, "5.5.13.3");
    // The commit of the OpenRocket checkout: 40 hex digits.
    EXPECT_EQ(manifest.openRocketCommit.size(), 40U);
    EXPECT_EQ(manifest.openRocketCommit.find_first_not_of("0123456789abcdef"), std::string::npos);
}

TEST(PrintReportGolden, TheCasesAreThePlans)
{
    const PrintReportManifest& manifest = manifestOrFail();
    // 47 design reports: the 16 examples, three of them on six other papers and orientations and
    // turned, and ten synthetic designs.
    const std::vector<std::string> reports = namesOf(printReportCases(kPrintReportDesignReport));
    EXPECT_EQ(reports.size(), 47U);
    EXPECT_EQ(reports, plannedDesignReports());
    // 24 parts details: the 16 examples, every kind of part on six papers and orientations, one
    // stage of three, and the presets.
    const std::vector<std::string> parts = namesOf(printReportCases(kPrintReportPartsDetail));
    EXPECT_EQ(parts.size(), 24U);
    EXPECT_EQ(parts, plannedPartsDetails());
    // No case of another kind.
    EXPECT_EQ(manifest.cases.size(), reports.size() + parts.size());
    EXPECT_EQ(caseSettingProblems(manifest), Problems{});
}

TEST(PrintReportGolden, ThePartsDetailsPrintEveryStageButOne)
{
    const std::vector<PrintReportCase> partsDetails = printReportCases(kPrintReportPartsDetail);
    EXPECT_EQ(stageProblems(partsDetails), Problems{});
    // The second of the three stages alone, and the three of the design itself.
    EXPECT_EQ(
        caseNamed(kPrintReportPartsDetail, "example-three-stage-low-power-rocket-stage-2").stages,
        std::vector<int>{1});
    EXPECT_EQ(caseNamed(kPrintReportPartsDetail, "example-three-stage-low-power-rocket").stages,
              (std::vector<int>{0, 1, 2}));
}

TEST(PrintReportGolden, EveryFileOfTheFamilyIsACasesOrADesigns)
{
    const PrintReportManifest& manifest = manifestOrFail();
    // 71 case files, the manifest and the eleven synthetic designs, and nothing else.
    const std::set<std::string> promised = promisedFiles(manifest);
    EXPECT_EQ(promised.size(), 1U + manifest.cases.size() + manifest.designs.size());
    EXPECT_EQ(manifest.designs.size(), 11U);
    EXPECT_EQ(filesBelow(printReportGoldenDir()), promised);
}

TEST(PrintReportGolden, TheToolFixesAreTheSevenSwitches)
{
    EXPECT_EQ(toolFixProblems(manifestOrFail()), Problems{});
}

TEST(PrintReportGolden, WhatIsKeptHasACaseThatShowsIt)
{
    const PrintReportManifest& manifest = manifestOrFail();
    std::vector<std::string>   cases;
    for (const auto& kept : manifest.kept)
    {
        EXPECT_FALSE(kept.text.empty());
        cases.push_back(kept.caseName);
    }
    // The Total thrust-to-weight of parallel stages, 'Mass (with motor)' by the stage count, and
    // the empty design's stability.
    EXPECT_EQ(cases, (std::vector<std::string>{"report-parallel", "example-clustered-motors",
                                               "report-empty"}));
}

// OpenRocket's Total row: the thrust-to-weight of the last stage's motors alone, also for stages
// that burn together (addMotorData() starts the sum again at every stage). Kept as it is.
TEST(PrintReportGolden, TheParallelDesignsTotalThrustToWeightIsItsLastStages)
{
    const PrintReportCaseData& data =
        caseOrFail(caseNamed(kPrintReportDesignReport, "report-parallel"));
    const PrintReportValues& values = valuesOrFail(data);
    EXPECT_TRUE(data.fixes.empty());
    ASSERT_EQ(values.configurations.size(), 1U);
    const PrintReportConfiguration& configuration = values.configurations.front();
    const PrintReportTotal          total         = totalOrFail(configuration);
    ASSERT_EQ(configuration.motors.size(), 2U);
    // The core's motor and the boosters' three, which is the last stage.
    EXPECT_EQ(configuration.motors.front().stage, 0);
    EXPECT_EQ(configuration.motors.back().stage, 1);
    EXPECT_EQ(total.stage, 1);
    EXPECT_EQ(total.motorCount, 4);
    const double last  = thrustToWeightOf(configuration, 1);
    const double every = thrustToWeightOf(configuration, std::nullopt);
    EXPECT_GT(last, 0.0);
    EXPECT_GT(every, last * 1.2);
    EXPECT_EQ(total.thrustToWeight, last);
    // Both stages burn at launch, and both rows are of the whole rocket's mass.
    EXPECT_EQ(configuration.motors.front().stageMass, configuration.motors.back().stageMass);
}

// 'Mass (with motor): ' for one stage, however many motors it has. Kept as it is.
TEST(PrintReportGolden, TheMassLabelGoesByTheStageCount)
{
    const PrintReportCaseData& clustered =
        caseOrFail(caseNamed(kPrintReportDesignReport, "example-clustered-motors"));
    const PrintReportValues& clusteredValues = valuesOrFail(clustered);
    EXPECT_EQ(clusteredValues.configurationStageCount, 1);
    ASSERT_FALSE(clusteredValues.configurations.empty());
    ASSERT_FALSE(clusteredValues.configurations.front().motors.empty());
    EXPECT_EQ(clusteredValues.configurations.front().motors.front().count, 4);
    EXPECT_TRUE(firstPageHasTextStarting(clustered.pages, "Mass (with motor): "));

    const PrintReportCaseData& staged =
        caseOrFail(caseNamed(kPrintReportDesignReport, "example-three-stage-low-power-rocket"));
    EXPECT_EQ(valuesOrFail(staged).configurationStageCount, 3);
    EXPECT_TRUE(firstPageHasTextStarting(staged.pages, "Mass (with motors): "));

    const PrintReportCaseData& bare =
        caseOrFail(caseNamed(kPrintReportDesignReport, "report-no-motors"));
    EXPECT_FALSE(valuesOrFail(bare).hasMotors);
    EXPECT_TRUE(firstPageHasTextStarting(bare.pages, "Mass (Empty): "));
}

// The empty design: no figure box, and the stability as it is computed. Kept as it is.
TEST(PrintReportGolden, TheEmptyDesignsStabilityIsPrintedAsComputed)
{
    const PrintReportCaseData& data =
        caseOrFail(caseNamed(kPrintReportDesignReport, "report-empty"));
    const PrintReportValues& values = valuesOrFail(data);
    const PrintReportFigure& figure = figureOrFail(data);
    ASSERT_FALSE(data.pages.empty());
    EXPECT_EQ(values.stabilityPrimary, 0.0);
    EXPECT_TRUE(std::isnan(values.stabilitySecondary));
    EXPECT_TRUE(std::isnan(figure.cg.x));
    EXPECT_TRUE(std::isnan(figure.cp.x));
    EXPECT_TRUE(values.configurations.empty());
    EXPECT_TRUE(data.pages.front().boxes.empty());
    const auto stability =
        std::ranges::find(data.pages.front().texts, "0 cal / NaN %", &PrintReportText::text);
    EXPECT_NE(stability, data.pages.front().texts.end());
}

// ------------------------------------------------------------------------------------------------
// Every case
// ------------------------------------------------------------------------------------------------

class PrintReportGoldenCase : public ::testing::TestWithParam<PrintReportCase>
{ };

TEST_P(PrintReportGoldenCase, ItsFileIsTheManifestsCase)
{
    const PrintReportCase&     reportCase = GetParam();
    const PrintReportCaseData& data       = caseOrFail(reportCase);
    EXPECT_EQ(data.info.name, reportCase.name);
    EXPECT_EQ(data.info.kind, reportCase.kind);
    EXPECT_EQ(data.info.design, reportCase.design);
    EXPECT_EQ(data.info.paper, reportCase.paper);
    EXPECT_EQ(data.info.orientation, reportCase.orientation);
    // The file's page size is the paper's in the orientation, a landscape page turned.
    EXPECT_EQ(data.info.pageSize, reportCase.pageSize);
    EXPECT_EQ(data.info.rotation, reportCase.rotation);
    EXPECT_EQ(data.info.stages, reportCase.stages);
    EXPECT_EQ(data.info.examplePresets, reportCase.examplePresets);
    EXPECT_EQ(data.info.pages, reportCase.pages);
    EXPECT_EQ(std::format("{}-{}.json", reportCase.kind, reportCase.name), reportCase.file);
    // A design report has its figure and its values, a parts detail neither.
    const bool report = reportCase.kind == kPrintReportDesignReport;
    EXPECT_EQ(data.figure.has_value(), report);
    EXPECT_EQ(data.values.has_value(), report);
}

TEST_P(PrintReportGoldenCase, NamesAFixExactlyWhenOpenRocketPrintsOtherwise)
{
    const PrintReportCase&     reportCase = GetParam();
    const PrintReportCaseData& data       = caseOrFail(reportCase);
    // The fixes it names are those that list it.
    EXPECT_EQ(data.fixes, fixesListing(manifestOrFail(), reportCase));
    // Java's pages are there exactly for a case a fix changes, and then they are other pages.
    EXPECT_EQ(data.javaPages.empty(), data.fixes.empty());
    if (!data.javaPages.empty())
    {
        EXPECT_FALSE(samePages(data.pages, data.javaPages));
    }
    // A fix that shows only beside another one is named apart, once: the figure that keeps its
    // band moves a heading of this example to the foot of an A5 page.
    const bool withOthers = reportCase.kind == kPrintReportDesignReport &&
                            reportCase.name == "example-parallel-booster-staging-a5";
    EXPECT_EQ(data.fixesWithOthers,
              withOthers ? std::vector<std::string>{"design-report-heading-with-table"}
                         : std::vector<std::string>{});
}

TEST_P(PrintReportGoldenCase, ItsDesignLoadsAndSettles)
{
    const Result<LoadedDocument> loaded = loadPrintReportDesign(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_NE(loaded->document, nullptr);
}

TEST_P(PrintReportGoldenCase, ItsTextsAreAsWideAsTheReportsFontMakesThem)
{
    const PrintReportCaseData& data = caseOrFail(GetParam());
    EXPECT_FALSE(data.pages.empty());
    EXPECT_EQ(textWidthProblems(data.pages, "page"), Problems{});
    EXPECT_EQ(textWidthProblems(data.javaPages, "Java's page"), Problems{});
}

// printReportItemsOf() makes an item of every text, line and box of the family (so every icon is
// a component kind's), and printReportPageDifferences() finds them all again.
TEST_P(PrintReportGoldenCase, ItsPagesAreMadeOfAReportsItems)
{
    const PrintReportCaseData& data = caseOrFail(GetParam());
    EXPECT_EQ(roundTripProblems(data.pages, "page"), Problems{});
    EXPECT_EQ(roundTripProblems(data.javaPages, "Java's page"), Problems{});
}

INSTANTIATE_TEST_SUITE_P(DesignReport, PrintReportGoldenCase,
                         ::testing::ValuesIn(printReportCases(kPrintReportDesignReport)),
                         printReportCaseTestName);
INSTANTIATE_TEST_SUITE_P(PartsDetail, PrintReportGoldenCase,
                         ::testing::ValuesIn(printReportCases(kPrintReportPartsDetail)),
                         printReportCaseTestName);

// ------------------------------------------------------------------------------------------------
// The design reports
// ------------------------------------------------------------------------------------------------

class PrintReportGoldenDesignReport : public ::testing::TestWithParam<PrintReportCase>
{ };

TEST_P(PrintReportGoldenDesignReport, HasItsTitleAndItsSixLines)
{
    const PrintReportCaseData& data = caseOrFail(GetParam());
    ASSERT_FALSE(data.pages.empty());
    // The title, 12 points bold at the top left margin, once in the report.
    std::ptrdiff_t titles = 0;
    for (const PrintReportPage& page : data.pages)
    {
        titles += countBold(page, "Rocket Design", ReportTextStyle::kBigSize);
    }
    EXPECT_EQ(titles, 1);
    EXPECT_EQ(countBold(data.pages.front(), "Rocket Design", ReportTextStyle::kBigSize), 1);
    EXPECT_EQ(dataLineProblems(data.pages.front()), Problems{});
    if (!data.javaPages.empty())
    {
        EXPECT_EQ(countBold(data.javaPages.front(), "Rocket Design", ReportTextStyle::kBigSize), 1);
        EXPECT_EQ(dataLineProblems(data.javaPages.front()), Problems{});
    }
}

TEST_P(PrintReportGoldenDesignReport, ItsFigureRecordSaysWhereTheFigureAndTheLinesAre)
{
    const PrintReportCase&     reportCase = GetParam();
    const PrintReportCaseData& data       = caseOrFail(reportCase);
    const PrintReportFigure&   figure     = figureOrFail(data);
    ASSERT_FALSE(data.pages.empty());
    EXPECT_EQ(figureProblems(figure, reportCase.pageSize, data.pages.front()), Problems{});
    // The figure is painted at (20, 72) under a scale of 0.4.
    EXPECT_EQ(figure.translationX, 20);
    EXPECT_EQ(figure.translationY, 72);
    // The drawing is kept for a design on Letter that is not turned.
    const bool kept = reportCase.paper == PaperSize::LETTER &&
                      reportCase.orientation == PaperOrientation::PORTRAIT &&
                      reportCase.rotation == 0.0;
    EXPECT_EQ(!figure.drawing.empty(), kept);
    // No figure on a later page.
    for (std::size_t i = 1; i < data.pages.size(); ++i)
    {
        EXPECT_TRUE(data.pages[i].boxes.empty()) << "page " << i + 1;
    }
}

INSTANTIATE_TEST_SUITE_P(Cases, PrintReportGoldenDesignReport,
                         ::testing::ValuesIn(printReportCases(kPrintReportDesignReport)),
                         printReportCaseTestName);

// ------------------------------------------------------------------------------------------------
// The parts details
// ------------------------------------------------------------------------------------------------

class PrintReportGoldenPartsDetail : public ::testing::TestWithParam<PrintReportCase>
{ };

TEST_P(PrintReportGoldenPartsDetail, HasItsTitle)
{
    const PrintReportCaseData& data = caseOrFail(GetParam());
    ASSERT_FALSE(data.pages.empty());
    // The title, 12 points bold, once and on the first page; no figure anywhere.
    std::ptrdiff_t titles = 0;
    for (const PrintReportPage& page : data.pages)
    {
        titles += countBold(page, "Parts Detail", ReportTextStyle::kBigSize);
        EXPECT_TRUE(figureBoxesOf(page).empty());
    }
    EXPECT_EQ(titles, 1);
    EXPECT_EQ(countBold(data.pages.front(), "Parts Detail", ReportTextStyle::kBigSize), 1);
    if (!data.javaPages.empty())
    {
        EXPECT_EQ(countBold(data.javaPages.front(), "Parts Detail", ReportTextStyle::kBigSize), 1);
    }
}

INSTANTIATE_TEST_SUITE_P(Cases, PrintReportGoldenPartsDetail,
                         ::testing::ValuesIn(printReportCases(kPrintReportPartsDetail)),
                         printReportCaseTestName);

}  // namespace
