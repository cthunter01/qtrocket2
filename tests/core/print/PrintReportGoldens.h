#pragma once

// The golden family print-report (tools/openrocket-print, its README.md): what OpenRocket's Print
// design info prints as the design report and the parts detail, read back from the PDF iText
// 5.5.13.3 writes, with QtRocket's fixes of seven OpenRocket bugs applied by the generator, in
// tests/data/goldens/print/print-report/. Its manifest.json lists the cases (a report of a design
// on a paper: the 16 examples and the family's synthetic designs, whose .ork files it holds in
// designs/), the fixes with the cases each changes, and what is kept as OpenRocket has it; each
// case's <kind>-<name>.json holds its pages in PrintItem's frame (points, y down from the page's
// top left corner): the text runs as iText wrote them, the tables' border lines, and the boxes of
// the figure and of the icons. Where a fix changes a case, the file holds OpenRocket's own pages
// beside QtRocket's ("javaPages") and names the fixes. A design report's file also holds the
// numbers of its figure, the figure's drawing calls (a design on Letter that is not turned) and
// the raw values behind the printed numbers.

#include <array>
#include <filesystem>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Test
{

/// How far a position (a text's baseline start, an end of a line, a side of a box) may be from the
/// family's, in points: iText writes two decimals into the PDF, each run of a line from the one
/// before it.
inline constexpr double kPrintReportPositionTolerance = 0.05;

/// How far a text's width may be from the family's, in points (three decimals of a float sum).
inline constexpr double kPrintReportWidthTolerance = 0.001;

/// How far a raw value (a mass, a flight value, a motor's number) may be from the family's,
/// relative to it.
inline constexpr double kPrintReportValueRelative = 1e-9;

/// The kinds of the family's cases.
inline constexpr std::string_view kPrintReportDesignReport = "design-report";
inline constexpr std::string_view kPrintReportPartsDetail  = "parts-detail";

/// A case of the family: a report of a design on a paper.
struct PrintReportCase
{
    /// Its name, unique among the cases of its kind: the design's for a design's first case
    /// ("example-a-simple-model-rocket", "report-no-data", "parts-every-kind"), with what differs
    /// for another ("example-a-simple-model-rocket-a4", "...-a3-landscape", "...-letter-rotated",
    /// "example-three-stage-low-power-rocket-stage-2", "example-parallel-booster-staging-stage-2",
    /// "parts-presets").
    std::string name;
    /// kPrintReportDesignReport or kPrintReportPartsDetail.
    std::string kind;
    /// The design file, relative to the repository ("data/examples/A simple model rocket.ork",
    /// "tests/data/goldens/print/print-report/designs/report-no-data.ork").
    std::string design;
    PaperSize   paper{PaperSize::LETTER};
    /// The paper's orientation (the case's key "orientation").
    PaperOrientation orientation{PaperOrientation::PORTRAIT};
    /// The page the report is laid out on: orient(orientation, paperPageSize(paper)).
    PageSize pageSize;
    /// A design report's figure rotation, in radians (0 for a parts detail).
    double rotation{0.0};
    /// The stages a parts detail prints the parts of (the dialog's ticked stages), by stage
    /// number, in increasing order; empty for a design report.
    std::vector<int> stages;
    /// True for the one case whose design is loaded with the examples' component presets
    /// (parts-presets, the case's key "presets": DesignFileEnvironment::Presets::EXAMPLES);
    /// every other design is loaded without presets.
    bool examplePresets{false};
    /// Its file of the family ("design-report-report-no-data.json").
    std::string file;
    /// How many pages it has.
    int pages{0};
};

/// What GoogleTest prints for the case of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
inline void PrintTo(const PrintReportCase& reportCase, std::ostream* out)
{
    *out << reportCase.name;
}

/// A text run of a page: one chunk on one line, as iText wrote it.
struct PrintReportText
{
    /// The text, in UTF-8 (a run may begin or end with blanks).
    std::string text;
    /// Where its baseline starts.
    Point2D origin;
    double  width{0.0};
    float   size{0.0F};
    bool    bold{false};
    Color   color{Color::black()};
};

/// A stroked line of a page: one side of a cell's border, in black.
struct PrintReportLine
{
    Point2D from;
    Point2D to;
    double  width{0.0};
};

/// A picture's box on a page.
struct PrintReportBox
{
    /// What it shows, as the file says: "figure" (the design report's figure: the rocket's bounds
    /// on the page) or "icon" (a component's icon of the parts detail); the Monte Carlo report's
    /// family adds "chart".
    std::string kind;
    Rectangle2D bounds;
    /// An icon's component: its Java class's simple name ("NoseCone"), className() of its
    /// ComponentKind; empty for the others.
    std::string component;
    /// An icon's size in pixels (its bounds are 0.6 times it); 0 for the others.
    int pixelWidth{0};
    int pixelHeight{0};
    /// A chart's index in its case's list of charts (the family monte-carlo-report, whose boxes
    /// of the kind "chart" have the key "chart"); -1 for a box without one.
    int chart{-1};
};

/// One page of a case.
struct PrintReportPage
{
    std::vector<PrintReportText> texts;
    std::vector<PrintReportLine> lines;
    std::vector<PrintReportBox>  boxes;
};

/// The numbers of a design report's figure, as DesignReport computes them with QtRocket's fixes
/// (the manifest's rule of design-report-figure-band).
struct PrintReportFigure
{
    /// pageImageableWidth and pageImageableHeight: (int) width + 2 and (int) height / 2 + 1.
    int pageImageableWidth{0};
    int pageImageableHeight{0};
    /// The figure's scale, in pixels per metre.
    double scale{0.0};
    /// True when the figure's height limits the scale (the fix's second scale is the smaller).
    bool heightLimited{false};
    /// The figure's width and height in metres (PrintFigure.getFigureWidth() and
    /// getFigureHeight()).
    double figureWidth{0.0};
    double figureHeight{0.0};
    int    figHeightPts{0};
    int    diagramHeight{0};
    /// The translation the figure is painted under, before its scale of 0.4.
    int translationX{0};
    int translationY{0};
    /// The figure's origin in pixels (AbstractScaleFigure.getSubjectOrigin()).
    int originX{0};
    int originY{0};
    /// The subject bounds in metres (PrintFigure.getDimensions()).
    Rectangle2D subjectBounds;
    /// Where the Graphics2D's origin is below the page's top: the page's height minus twice
    /// pageImageableHeight.
    double graphicsOffsetY{0.0};
    /// From metres to the page, java.awt.geom.AffineTransform's flat matrix m00, m10, m01, m11,
    /// m02, m12: x = m00 * X + m02, y = m11 * Y + m12.
    std::array<double, 6> transform{};
    /// The carets' positions in metres (NaN for a design without components).
    Point2D cg;
    Point2D cp;
    /// The fix's B and L0: the figure's bottom and the first data line below the Graphics2D's
    /// origin.
    double figureBottom{0.0};
    int    firstLine{0};
    /// The figure's drawing calls in the page's frame (tools/openrocket-print's
    /// RecordingGraphics notation, stroke widths in metres), for a design on Letter that is not
    /// turned; empty for the others.
    std::vector<std::string> drawing;
};

/// The eight values of a configuration's flight table.
struct PrintReportFlight
{
    double maxAltitude{0.0};
    double flightTime{0.0};
    double timeToApogee{0.0};
    double optimumDelay{0.0};
    double launchRodVelocity{0.0};
    double maxVelocity{0.0};
    double deploymentVelocity{0.0};
    double groundHitVelocity{0.0};
};

/// A row of a configuration's motor table.
struct PrintReportMotor
{
    /// The stage whose row precedes it (DesignReport.addMotorData()'s walk), and the mass the
    /// thrust-to-weight is taken of.
    int         stage{0};
    double      stageMass{0.0};
    std::string designation;
    int         count{0};
    double      averageThrust{0.0};
    double      burnTime{0.0};
    double      maxThrust{0.0};
    double      totalImpulse{0.0};
    double      thrustToWeight{0.0};
    double      propellantMass{0.0};
    double      diameter{0.0};
    double      length{0.0};
};

/// The motor table's Total row.
struct PrintReportTotal
{
    /// The last stage of the walk: the one whose motors alone make thrustToWeight.
    int    stage{0};
    int    motorCount{0};
    double totalImpulse{0.0};
    double thrustToWeight{0.0};
    double propellantMass{0.0};
};

/// A flight configuration of a design report.
struct PrintReportConfiguration
{
    /// The configuration's id.
    std::string id;
    /// The heading as it is printed.
    std::optional<std::string> heading;
    /// Nothing for a configuration without flight data.
    std::optional<PrintReportFlight> flight;
    std::vector<PrintReportMotor>    motors;
    /// Nothing unless the configuration has more than one motor.
    std::optional<PrintReportTotal> total;
};

/// The raw values behind a design report's printed numbers.
struct PrintReportValues
{
    /// Rocket.getStageCount() and the selected configuration's getStageCount() and hasMotors().
    int  stageCount{0};
    int  configurationStageCount{0};
    bool hasMotors{false};
    /// In SI units.
    double mass{0.0};
    double cg{0.0};
    double cp{0.0};
    /// cp - cg, and it in the two stability units (calibers and per cent of the length).
    double                                stability{0.0};
    double                                stabilityPrimary{0.0};
    double                                stabilitySecondary{0.0};
    std::vector<PrintReportConfiguration> configurations;
};

/// A case's file.
struct PrintReportCaseData
{
    /// The file's own description of the case (as the manifest's, but for the page count).
    PrintReportCase info;
    /// The switches of the fixes that change the case, in the manifest's order.
    std::vector<std::string> fixes;
    /// The switches that change the case only where another one does, too (an example on a paper
    /// where a figure that keeps its band moves a heading to the page's foot); most often none.
    std::vector<std::string> fixesWithOthers;
    /// The pages with every fix: what QtRocket prints.
    std::vector<PrintReportPage> pages;
    /// OpenRocket's own pages; empty unless a fix changes the case.
    std::vector<PrintReportPage> javaPages;
    /// A design report's figure and values; nothing for a parts detail.
    std::optional<PrintReportFigure> figure;
    std::optional<PrintReportValues> values;
};

/// A fix the generator applies (a "toolFixes" entry of the manifest).
struct PrintReportToolFix
{
    /// Its switch ("design-report-figure-band").
    std::string switchName;
    /// The number of the OpenRocket bug it fixes ("234").
    std::string bug;
    /// The kind of the cases it can change.
    std::string kind;
    std::string source;
    std::string java;
    std::string qtrocket;
    /// The rule, stated exactly.
    std::string rule;
    /// The names of the cases it changes.
    std::vector<std::string> cases;
};

/// What the family keeps as OpenRocket has it, and the design report's case that shows it.
struct PrintReportKept
{
    std::string caseName;
    std::string text;
};

/// The family's manifest.
struct PrintReportManifest
{
    std::string family;
    /// The commit of the OpenRocket checkout the family was made from.
    std::string openRocketCommit;
    /// iText's release.
    std::string                     itext;
    std::vector<PrintReportToolFix> toolFixes;
    std::vector<PrintReportKept>    kept;
    /// The files of the family's synthetic designs, relative to the repository.
    std::vector<std::string> designs;
    /// The cases: the design reports, then the parts details.
    std::vector<PrintReportCase> cases;
};

/// tests/data/goldens/print/print-report in the source tree.
[[nodiscard]] std::filesystem::path printReportGoldenDir();

/// The family's manifest (read once per test process), or why it cannot be read.
[[nodiscard]] const Result<PrintReportManifest>& printReportManifest();

/// The cases of @p kind (kPrintReportDesignReport or kPrintReportPartsDetail) in the manifest's
/// order; none when the manifest cannot be read, which PrintReportGolden reports.
[[nodiscard]] std::vector<PrintReportCase> printReportCases(std::string_view kind);

/// The name of the test of a case, for INSTANTIATE_TEST_SUITE_P: its name with '_' for '-'.
[[nodiscard]] std::string printReportCaseTestName(
    const ::testing::TestParamInfo<PrintReportCase>& info);

/// The file of @p reportCase (each file is read and parsed once per test process and kept), or
/// why it cannot be read.
[[nodiscard]] const Result<PrintReportCaseData>& loadPrintReportCase(
    const PrintReportCase& reportCase);

/// The design file of @p reportCase in the source tree.
[[nodiscard]] std::filesystem::path printReportDesignPath(const PrintReportCase& reportCase);

/// Loads the design of @p reportCase as the generator loaded it, and settles it: without
/// component presets (loadSettledPrintDesign() of PrintTemplateDesigns.h), or for a case with
/// examplePresets with the examples' presets.
[[nodiscard]] Result<LoadedDocument> loadPrintReportDesign(const PrintReportCase& reportCase);

/// The pages of the array @p pages of a file of the print goldens (a case's "pages" or
/// "javaPages"; the family monte-carlo-report's files hold theirs in this family's form), each
/// named @p what and its number in what goes into @p problems: a member that is missing or of
/// another type.
[[nodiscard]] std::vector<PrintReportPage> printReportPagesOf(const nlohmann::json&     pages,
                                                              std::string_view          what,
                                                              std::vector<std::string>& problems);

/// The items a page of the family describes: a report's text for each text (PrintItem::
/// reportText()), a stroke of one segment for each line, and a FIGURE, CHART or ICON for each
/// box (reference 0; an icon of its component's kind). A box of another kind, or an icon of a
/// class that is no component's, makes no item.
[[nodiscard]] std::vector<PrintItem> printReportItemsOf(const PrintReportPage& page);

/// What differs between @p expected and the items of a page, one line each; empty when every
/// text, line and box of @p expected has exactly one item of the same content and no item is left
/// over. Items are matched by content and position, never by order:
/// - a text by a TEXT in the reports' font that is not turned: the same text, size, style and
///   colour, its baseline's start within kPrintReportPositionTolerance and its width within
///   kPrintReportWidthTolerance;
/// - a line by a black STROKE of one straight segment of that width, its ends within
///   kPrintReportPositionTolerance in either direction (a STROKE of several straight segments, a
///   cell's box, counts as its sides);
/// - a box by a FIGURE, CHART or ICON of its kind within kPrintReportPositionTolerance on every
///   side, an icon of its component.
/// A text or a box that is there with another position, width or size is reported as such (and
/// its item is not also left over); any other item is left over.
[[nodiscard]] std::vector<std::string> printReportPageDifferences(const PrintReportPage& expected,
                                                                  std::span<const PrintItem> items);

}  // namespace QtRocket::Test
