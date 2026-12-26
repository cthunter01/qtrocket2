#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/PrintReportGoldens.h"
#include "print/ReportLayoutProbeTranscript.h"

// The design report's model against the golden family print-report (tools/openrocket-print): for
// each of the family's 34 design reports, DesignReport::create() of the case's design on the
// case's paper with the case's figure rotation gives the family's pages (every text, border line
// and box, printReportPageDifferences()), the family's figure record and the raw values behind
// the printed numbers. The family is OpenRocket's own report read back from iText's PDF, with
// QtRocket's fixes applied by the generator (PrintReportGoldens.h), so this is the comparison of
// QtRocket's report with OpenRocket's.
//
// Nothing is flown: the family's designs hold their flight data, and the report prints what the
// document holds. The preferences are a fresh InMemoryPreferences and the default units are the
// ones UnitGroup starts with, as the generator's.

namespace
{

using QtRocket::DesignReport;
using QtRocket::DesignReportFigure;
using QtRocket::DesignReportPhysics;
using QtRocket::InMemoryPreferences;
using QtRocket::LoadedDocument;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::Rectangle2D;
using QtRocket::Result;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::kPrintReportDesignReport;
using QtRocket::Test::kPrintReportValueRelative;
using QtRocket::Test::loadPrintReportCase;
using QtRocket::Test::loadPrintReportDesign;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::PrintReportCaseData;
using QtRocket::Test::printReportCases;
using QtRocket::Test::printReportCaseTestName;
using QtRocket::Test::PrintReportConfiguration;
using QtRocket::Test::PrintReportFigure;
using QtRocket::Test::PrintReportFlight;
using QtRocket::Test::PrintReportMotor;
using QtRocket::Test::printReportPageDifferences;
using QtRocket::Test::PrintReportTotal;
using QtRocket::Test::PrintReportValues;

using Problems = std::vector<std::string>;

/// What a value that is zero but for its rounding may be, in the value's unit (metres, points,
/// kilograms): the off-axis part of a symmetric design's CG is some 1e-19 m in OpenRocket and in
/// QtRocket, each with its own last bits.
constexpr double kZeroFloor = 1e-12;

/// True when @p actual is the family's @p expected: within kPrintReportValueRelative of it (and
/// kZeroFloor), or both NaN, or the same infinity.
[[nodiscard]] bool sameNumber(double actual, double expected) noexcept
{
    if (std::isnan(actual) || std::isnan(expected))
    {
        return std::isnan(actual) && std::isnan(expected);
    }
    if (std::isinf(actual) || std::isinf(expected))
    {
        return actual == expected;
    }
    const double scale = std::max(std::abs(actual), std::abs(expected));
    return std::abs(actual - expected) <= (kPrintReportValueRelative * scale) + kZeroFloor;
}

/// Adds a line to @p problems when @p actual is not the family's @p expected.
void checkNumber(std::string_view what, double actual, double expected, Problems& problems)
{
    if (!sameNumber(actual, expected))
    {
        problems.push_back(std::format("{}: {}, the family has {}", what, actual, expected));
    }
}

/// Adds a line to @p problems when @p actual is not exactly the family's @p expected.
template <class T>
void checkExact(std::string_view what, const T& actual, const T& expected, Problems& problems)
{
    if (!(actual == expected))
    {
        problems.push_back(std::format("{}: {}, the family has {}", what, actual, expected));
    }
}

/// The file of @p reportCase, or nothing and a line in @p problems.
[[nodiscard]] const PrintReportCaseData* caseOf(const PrintReportCase& reportCase,
                                                Problems&              problems)
{
    const Result<PrintReportCaseData>& data = loadPrintReportCase(reportCase);
    if (!data.has_value())
    {
        problems.push_back(data.error().toString());
        return nullptr;
    }
    return &*data;
}

/// The design report of @p reportCase's design, on its paper and with its rotation, as the
/// family's generator made OpenRocket's: the design loaded without presets and settled, fresh
/// preferences, the bundled font's widths.
[[nodiscard]] Result<DesignReport> reportOf(const PrintReportCase& reportCase)
{
    const Result<LoadedDocument> loaded = loadPrintReportDesign(reportCase);
    if (!loaded.has_value())
    {
        return std::unexpected(loaded.error());
    }
    const InMemoryPreferences preferences;
    return DesignReport::create(*loaded->document, reportCase.pageSize, reportCase.rotation,
                                preferences, bundledReportMeasurer());
}

/// What differs between the pages of the report of @p reportCase and the family's.
[[nodiscard]] Problems pageProblems(const PrintReportCase& reportCase)
{
    Problems                         problems;
    const PrintReportCaseData* const data   = caseOf(reportCase, problems);
    const Result<DesignReport>       report = reportOf(reportCase);
    if (data == nullptr || !report.has_value())
    {
        problems.push_back(report.has_value() ? "no file" : report.error().toString());
        return problems;
    }
    const std::span<const std::vector<PrintItem>> pages = report->pages();
    if (pages.size() != data->pages.size())
    {
        problems.push_back(
            std::format("{} pages, the family has {}", pages.size(), data->pages.size()));
    }
    const std::size_t common = std::min(pages.size(), data->pages.size());
    for (std::size_t i = 0; i < common; ++i)
    {
        for (const std::string& difference : printReportPageDifferences(data->pages[i], pages[i]))
        {
            problems.push_back(std::format("page {}: {}", i + 1, difference));
        }
    }
    return problems;
}

/// Adds what differs between @p actual and the family's point @p expected.
void checkPoint(std::string_view what, Point2D actual, Point2D expected, Problems& problems)
{
    if (!sameNumber(actual.x, expected.x) || !sameNumber(actual.y, expected.y))
    {
        problems.push_back(std::format("{}: ({}, {}), the family has ({}, {})", what, actual.x,
                                       actual.y, expected.x, expected.y));
    }
}

/// Adds what differs between @p actual and the family's rectangle @p expected.
void checkRectangle(std::string_view what, const Rectangle2D& actual, const Rectangle2D& expected,
                    Problems& problems)
{
    if (!sameNumber(actual.x, expected.x) || !sameNumber(actual.y, expected.y) ||
        !sameNumber(actual.width, expected.width) || !sameNumber(actual.height, expected.height))
    {
        problems.push_back(std::format("{}: ({}, {}) {} x {}, the family has ({}, {}) {} x {}",
                                       what, actual.x, actual.y, actual.width, actual.height,
                                       expected.x, expected.y, expected.width, expected.height));
    }
}

/// The family's box of the subject on the page: its bounds under its transform.
[[nodiscard]] Rectangle2D boxOf(const PrintReportFigure& figure) noexcept
{
    const Rectangle2D& bounds = figure.subjectBounds;
    return {.x      = (figure.transform[0] * bounds.x) + figure.transform[4],
            .y      = (figure.transform[3] * (bounds.y + bounds.height)) + figure.transform[5],
            .width  = figure.transform[0] * bounds.width,
            .height = -figure.transform[3] * bounds.height};
}

/// What differs between @p figure and the family's record @p expected: the ints exactly, the
/// others as sameNumber() says.
[[nodiscard]] Problems figureDifferences(const DesignReportFigure& figure,
                                         const PrintReportFigure&  expected)
{
    Problems problems;
    checkExact("PW", figure.pageImageableWidth(), expected.pageImageableWidth, problems);
    checkExact("PH", figure.pageImageableHeight(), expected.pageImageableHeight, problems);
    checkExact("heightLimited", figure.heightLimited(), expected.heightLimited, problems);
    checkExact("figureHeightPoints", figure.figureHeightPoints(), expected.figHeightPts, problems);
    checkExact("diagramHeight", figure.diagramHeight(), expected.diagramHeight, problems);
    checkExact("the translation's x", figure.translationX(), expected.translationX, problems);
    checkExact("the translation's y", figure.translationY(), expected.translationY, problems);
    checkExact("the origin's x", figure.originX(), expected.originX, problems);
    checkExact("the origin's y", figure.originY(), expected.originY, problems);
    checkExact("the first line", figure.firstLine(), expected.firstLine, problems);
    checkNumber("the figure's bottom", figure.figureBottom(), expected.figureBottom, problems);
    checkNumber("the scale", figure.scale(), expected.scale, problems);
    checkNumber("the figure's width", figure.subjectBounds().width, expected.figureWidth, problems);
    checkNumber("the figure's height", figure.subjectBounds().height, expected.figureHeight,
                problems);
    checkRectangle("the subject bounds", figure.subjectBounds(), expected.subjectBounds, problems);

    // java.awt.geom.AffineTransform's flat matrix: m00, m10, m01, m11, m02, m12.
    const DesignReportFigure::Transform& transform = figure.transform();
    checkNumber("m00", transform.scaleX, expected.transform[0], problems);
    checkNumber("m10", 0.0, expected.transform[1], problems);
    checkNumber("m01", 0.0, expected.transform[2], problems);
    checkNumber("m11", transform.scaleY, expected.transform[3], problems);
    checkNumber("m02", transform.translateX, expected.transform[4], problems);
    checkNumber("m12", transform.translateY, expected.transform[5], problems);
    checkRectangle("the figure's box", figure.bounds(), boxOf(expected), problems);

    checkPoint("the CG caret", figure.cgCaretMetres(), expected.cg, problems);
    checkPoint("the CP caret", figure.cpCaretMetres(), expected.cp, problems);
    checkPoint("the CG caret on the page", figure.cgCaret(),
               {(expected.transform[0] * expected.cg.x) + expected.transform[4],
                (expected.transform[3] * expected.cg.y) + expected.transform[5]},
               problems);
    checkPoint("the CP caret on the page", figure.cpCaret(),
               {(expected.transform[0] * expected.cp.x) + expected.transform[4],
                (expected.transform[3] * expected.cp.y) + expected.transform[5]},
               problems);
    return problems;
}

/// The FIGURE items of @p items.
[[nodiscard]] std::vector<Rectangle2D> figureBoxesOf(std::span<const PrintItem> items)
{
    std::vector<Rectangle2D> boxes;
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::FIGURE)
        {
            boxes.push_back(item.bounds());
        }
    }
    return boxes;
}

/// What differs between the figure of the report of @p reportCase and the family's record, and
/// what is wrong with the report's FIGURE item: one on the first page with the figure's bounds
/// when the figure is drawn, none elsewhere.
[[nodiscard]] Problems figureProblems(const PrintReportCase& reportCase)
{
    Problems                         problems;
    const PrintReportCaseData* const data   = caseOf(reportCase, problems);
    const Result<DesignReport>       report = reportOf(reportCase);
    if (data == nullptr || !data->figure.has_value() || !report.has_value())
    {
        problems.push_back(report.has_value() ? "no figure record" : report.error().toString());
        return problems;
    }
    const DesignReportFigure& figure = report->figure();
    problems                         = figureDifferences(figure, *data->figure);
    checkNumber("the rotation", figure.rotation(), reportCase.rotation, problems);

    const std::span<const std::vector<PrintItem>> pages = report->pages();
    for (std::size_t i = 0; i < pages.size(); ++i)
    {
        const std::vector<Rectangle2D> boxes  = figureBoxesOf(pages[i]);
        const std::size_t              wanted = i == 0 && figure.drawn() ? 1 : 0;
        if (boxes.size() != wanted)
        {
            problems.push_back(std::format("page {}: {} FIGURE items", i + 1, boxes.size()));
        }
        else if (wanted == 1 && boxes.front() != figure.bounds())
        {
            problems.emplace_back("the FIGURE item is not at the figure's bounds");
        }
    }
    return problems;
}

/// Adds what differs between the flight values @p actual of @p where and the family's.
void checkFlight(std::string_view where, const std::optional<DesignReport::FlightValues>& actual,
                 const std::optional<PrintReportFlight>& expected, Problems& problems)
{
    if (actual.has_value() != expected.has_value())
    {
        problems.push_back(std::format("{}: flight data {}, the family's {}", where,
                                       actual.has_value(), expected.has_value()));
        return;
    }
    if (!actual.has_value())
    {
        return;
    }
    const DesignReport::FlightValues&              flight = *actual;
    const PrintReportFlight&                       wanted = *expected;
    const std::array<std::pair<double, double>, 8> values{{
        {flight.maxAltitude, wanted.maxAltitude},
        {flight.flightTime, wanted.flightTime},
        {flight.timeToApogee, wanted.timeToApogee},
        {flight.optimumDelay, wanted.optimumDelay},
        {flight.launchRodVelocity, wanted.launchRodVelocity},
        {flight.maxVelocity, wanted.maxVelocity},
        {flight.deploymentVelocity, wanted.deploymentVelocity},
        {flight.groundHitVelocity, wanted.groundHitVelocity},
    }};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        checkNumber(std::format("{}: flight value {}", where, i), values.at(i).first,
                    values.at(i).second, problems);
    }
}

/// Adds what differs between the motor row @p actual of @p where and the family's.
void checkMotor(std::string_view where, const DesignReport::MotorRow& actual,
                const PrintReportMotor& expected, Problems& problems)
{
    checkExact(std::format("{}: stage", where), actual.stage, expected.stage, problems);
    checkExact(std::format("{}: designation", where), actual.designation, expected.designation,
               problems);
    checkExact(std::format("{}: count", where), actual.count, expected.count, problems);
    const std::array<std::pair<double, double>, 9> values{{
        {actual.stageMass, expected.stageMass},
        {actual.averageThrust, expected.averageThrust},
        {actual.burnTime, expected.burnTime},
        {actual.maxThrust, expected.maxThrust},
        {actual.totalImpulse, expected.totalImpulse},
        {actual.thrustToWeight, expected.thrustToWeight},
        {actual.propellantMass, expected.propellantMass},
        {actual.diameter, expected.diameter},
        {actual.length, expected.length},
    }};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        checkNumber(std::format("{}: motor value {}", where, i), values.at(i).first,
                    values.at(i).second, problems);
    }
}

/// Adds what differs between the Total row @p actual of @p where and the family's.
void checkTotal(std::string_view where, const std::optional<DesignReport::MotorTotal>& actual,
                const std::optional<PrintReportTotal>& expected, Problems& problems)
{
    if (actual.has_value() != expected.has_value())
    {
        problems.push_back(std::format("{}: a Total row {}, the family's {}", where,
                                       actual.has_value(), expected.has_value()));
        return;
    }
    if (!actual.has_value())
    {
        return;
    }
    const DesignReport::MotorTotal& total  = *actual;
    const PrintReportTotal&         wanted = *expected;
    checkExact(std::format("{}: the total's stage", where), total.stage, wanted.stage, problems);
    checkExact(std::format("{}: the motor count", where), total.motorCount, wanted.motorCount,
               problems);
    checkNumber(std::format("{}: the total impulse", where), total.totalImpulse,
                wanted.totalImpulse, problems);
    checkNumber(std::format("{}: the total thrust-to-weight", where), total.thrustToWeight,
                wanted.thrustToWeight, problems);
    checkNumber(std::format("{}: the total propellant mass", where), total.propellantMass,
                wanted.propellantMass, problems);
}

/// Adds what differs between the configuration @p actual and the family's.
void checkConfiguration(const DesignReport::Configuration& actual,
                        const PrintReportConfiguration& expected, Problems& problems)
{
    const std::string where = expected.id;
    checkExact(std::format("{}: id", where), actual.id.toString(), expected.id, problems);
    checkExact(std::format("{}: heading", where), actual.heading,
               expected.heading.value_or(std::string{"(none)"}), problems);
    checkFlight(where, actual.flight, expected.flight, problems);
    if (actual.motors.size() != expected.motors.size())
    {
        problems.push_back(std::format("{}: {} motor rows, the family has {}", where,
                                       actual.motors.size(), expected.motors.size()));
        return;
    }
    for (std::size_t i = 0; i < actual.motors.size(); ++i)
    {
        checkMotor(std::format("{} motor {}", where, i), actual.motors[i], expected.motors[i],
                   problems);
    }
    checkTotal(where, actual.total, expected.total, problems);
}

/// What differs between the raw values of the report of @p reportCase and the family's.
[[nodiscard]] Problems valueProblems(const PrintReportCase& reportCase)
{
    Problems                         problems;
    const PrintReportCaseData* const data   = caseOf(reportCase, problems);
    const Result<DesignReport>       report = reportOf(reportCase);
    if (data == nullptr || !data->values.has_value() || !report.has_value())
    {
        problems.push_back(report.has_value() ? "no values" : report.error().toString());
        return problems;
    }
    const PrintReportValues&   values  = *data->values;
    const DesignReportPhysics& physics = report->physics();
    checkExact("the stage count", report->stageCount(), values.stageCount, problems);
    checkExact("hasMotors", report->hasMotors(), values.hasMotors, problems);
    checkNumber("the mass", physics.mass, values.mass, problems);
    checkNumber("the CG", physics.cg, values.cg, problems);
    checkNumber("the CP", physics.cp, values.cp, problems);
    checkNumber("the stability", physics.stability, values.stability, problems);
    checkNumber("the stability in its unit", physics.stabilityPrimary, values.stabilityPrimary,
                problems);
    checkNumber("the stability in the secondary unit", physics.stabilitySecondary,
                values.stabilitySecondary, problems);

    const std::vector<DesignReport::Configuration>& configurations = report->configurations();
    if (configurations.size() != values.configurations.size())
    {
        problems.push_back(std::format("{} configurations, the family has {}",
                                       configurations.size(), values.configurations.size()));
        return problems;
    }
    for (std::size_t i = 0; i < configurations.size(); ++i)
    {
        checkConfiguration(configurations[i], values.configurations[i], problems);
    }
    return problems;
}

class DesignReportGolden : public ::testing::TestWithParam<PrintReportCase>
{ };

}  // namespace

TEST(DesignReportGoldenFamily, HasTheThirtyFourDesignReports)
{
    EXPECT_EQ(printReportCases(kPrintReportDesignReport).size(), 34U);
}

TEST_P(DesignReportGolden, PrintsTheFamilysPages)
{
    EXPECT_EQ(pageProblems(GetParam()), Problems{});
}

TEST_P(DesignReportGolden, HasTheFamilysFigure)
{
    EXPECT_EQ(figureProblems(GetParam()), Problems{});
}

TEST_P(DesignReportGolden, PrintsTheFamilysValues)
{
    EXPECT_EQ(valueProblems(GetParam()), Problems{});
}

INSTANTIATE_TEST_SUITE_P(Cases, DesignReportGolden,
                         ::testing::ValuesIn(printReportCases(kPrintReportDesignReport)),
                         printReportCaseTestName);
