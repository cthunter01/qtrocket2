#include "QtRocket/print/DesignReport.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <expected>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/DesignReportTexts.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Chars.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Signal.h"
#include "print/DesignReportTestSupport.h"
#include "print/ReportLayoutProbeTranscript.h"
#include "unit/DefaultUnitsGuard.h"

// DesignReport: the design report's model, OpenRocket's DesignReport.writeToDocument() without
// the defects QtRocket does not port. The golden family print-report compares its pages with
// OpenRocket's (design_report_golden_tests.cpp); these tests say what each rule is, on the
// family's synthetic designs, each made to show one of them.
//
// The defects, each where its rule is made (the markers stay on one line each, unbroken):
// clang-format off
//
// OpenRocket bug (to be numbered): The design report drops a configuration that has no simulation data
// OpenRocket bug (to be numbered): The first simulation of a configuration is taken even when it has no data
// OpenRocket bug (to be numbered): The design report's mass, stability, CG and CP are of the stages active in the design view
// OpenRocket bug (to be numbered): A configuration's heading is left alone at a page's foot
// OpenRocket bug (to be numbered): A slim rocket's data lines are printed over the figure; a wide rocket pushes the text off the page
// OpenRocket bug (to be numbered): stripBrackets removes every bracket of a configuration's name
// OpenRocket bug (to be numbered): Printing the design report changes the design: every simulation out of date, the active stages reset
// OpenRocket bug (to be numbered): An empty design prints 'Stability: 0 cal / NaN %' and divides by a zero figure width
// OpenRocket bug (to be numbered): The reports' labels are English constants without message keys
//
// clang-format on

namespace
{

using QtRocket::ComponentChangeEvent;
using QtRocket::ComponentChangeSignal;
using QtRocket::DesignReport;
using QtRocket::DesignReportFigure;
using QtRocket::DesignReportTexts;
using QtRocket::DocumentChangeEvent;
using QtRocket::ErrorCode;
using QtRocket::FlightConfiguration;
using QtRocket::InMemoryPreferences;
using QtRocket::LoadedDocument;
using QtRocket::ModId;
using QtRocket::OpenRocketDocument;
using QtRocket::PageSize;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::Simulation;
using QtRocket::unitGroup;
using QtRocket::UnitGroupId;
namespace Chars = QtRocket::Chars;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::designReportLetter;
using QtRocket::Test::designReportTextAfter;
using QtRocket::Test::designReportTextOrigin;
using QtRocket::Test::designReportTextsOf;
using QtRocket::Test::loadDesignReportDesign;

using Texts = std::vector<std::string>;

/// The design report of @p document on Letter, the figure not turned, with fresh preferences and
/// the bundled font's widths.
[[nodiscard]] Result<DesignReport> letterReportOf(const OpenRocketDocument& document,
                                                  const DesignReportTexts&  texts = {})
{
    const InMemoryPreferences preferences;
    return DesignReport::create(document, designReportLetter(), 0.0, preferences,
                                bundledReportMeasurer(), texts);
}

/// The report of the family's design @p name on Letter; an Error when the design does not load.
[[nodiscard]] Result<DesignReport> letterReportOfDesign(std::string_view         name,
                                                        const DesignReportTexts& texts = {})
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign(name);
    if (!loaded.has_value())
    {
        return std::unexpected(loaded.error());
    }
    return letterReportOf(*loaded->document, texts);
}

/// True for a configuration's heading: a text in the bold style of 9 points at the left margin.
[[nodiscard]] bool isHeading(const PrintItem& item)
{
    return item.kind() == PrintItem::Kind::TEXT && item.bold() && item.pointSize() == 9.0F &&
           item.origin().x == 36.0;
}

/// The headings of @p page, in their order.
[[nodiscard]] Texts headingsOf(std::span<const PrintItem> page)
{
    Texts headings;
    for (const PrintItem& item : page)
    {
        if (isHeading(item))
        {
            headings.emplace_back(item.textString());
        }
    }
    return headings;
}

/// The headings of every page of @p report.
[[nodiscard]] std::vector<Texts> headingsByPage(const DesignReport& report)
{
    std::vector<Texts> headings;
    for (const std::vector<PrintItem>& page : report.pages())
    {
        headings.push_back(headingsOf(page));
    }
    return headings;
}

/// The headings of the configurations of @p report.
[[nodiscard]] Texts headingsOf(const DesignReport& report)
{
    Texts headings;
    for (const DesignReport::Configuration& configuration : report.configurations())
    {
        headings.push_back(configuration.heading);
    }
    return headings;
}

/// The pages of @p report on which the lowest text is a heading: one left without its table.
[[nodiscard]] std::vector<std::size_t> pagesEndingInAHeading(const DesignReport& report)
{
    std::vector<std::size_t>                      pages;
    const std::span<const std::vector<PrintItem>> all = report.pages();
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const PrintItem* lowest = nullptr;
        for (const PrintItem& item : all[i])
        {
            if (item.kind() == PrintItem::Kind::TEXT &&
                (lowest == nullptr || item.origin().y > lowest->origin().y))
            {
                lowest = &item;
            }
        }
        if (lowest != nullptr && isHeading(*lowest))
        {
            pages.push_back(i + 1);
        }
    }
    return pages;
}

/// The FIGURE items of @p page.
[[nodiscard]] std::vector<PrintItem> figureItemsOf(std::span<const PrintItem> page)
{
    std::vector<PrintItem> figures;
    for (const PrintItem& item : page)
    {
        if (item.kind() == PrintItem::Kind::FIGURE)
        {
            figures.push_back(item);
        }
    }
    return figures;
}

/// True when @p texts hold @p text.
[[nodiscard]] bool holds(const Texts& texts, std::string_view text)
{
    return std::ranges::find(texts, text) != texts.end();
}

/// The 25 texts of @p texts, in the order of DesignReportTexts.
[[nodiscard]] std::array<std::string, 25> allOf(const DesignReportTexts& texts)
{
    return {texts.rocketDesign,
            texts.stages,
            texts.massWithMotors,
            texts.massWithMotor,
            texts.massEmpty,
            texts.stability,
            texts.cg,
            texts.cp,
            texts.motor,
            texts.averageThrust,
            texts.burnTime,
            texts.maxThrust,
            texts.totalImpulse,
            texts.thrustToWeight,
            texts.motorWeight,
            texts.size,
            texts.altitude,
            texts.flightTime,
            texts.optimumDelay,
            texts.timeToApogee,
            texts.velocityOffPad,
            texts.maxVelocity,
            texts.deploymentVelocity,
            texts.landingVelocity,
            texts.total};
}

/// Texts of another language: "t00" to "t24", in the order of allOf().
[[nodiscard]] DesignReportTexts otherTexts()
{
    return {.rocketDesign       = "t00",
            .stages             = "t01",
            .massWithMotors     = "t02",
            .massWithMotor      = "t03",
            .massEmpty          = "t04",
            .stability          = "t05",
            .cg                 = "t06",
            .cp                 = "t07",
            .motor              = "t08",
            .averageThrust      = "t09",
            .burnTime           = "t10",
            .maxThrust          = "t11",
            .totalImpulse       = "t12",
            .thrustToWeight     = "t13",
            .motorWeight        = "t14",
            .size               = "t15",
            .altitude           = "t16",
            .flightTime         = "t17",
            .optimumDelay       = "t18",
            .timeToApogee       = "t19",
            .velocityOffPad     = "t20",
            .maxVelocity        = "t21",
            .deploymentVelocity = "t22",
            .landingVelocity    = "t23",
            .total              = "t24"};
}

/// Which of @p wanted the texts @p printed lack.
[[nodiscard]] Texts missingFrom(const Texts& printed, std::span<const std::string> wanted)
{
    Texts missing;
    for (const std::string& text : wanted)
    {
        if (!holds(printed, text))
        {
            missing.push_back(text);
        }
    }
    return missing;
}

/// Which of @p unwanted the texts @p printed hold.
[[nodiscard]] Texts foundIn(const Texts& printed, std::span<const std::string> unwanted)
{
    Texts found;
    for (const std::string& text : unwanted)
    {
        if (holds(printed, text))
        {
            found.push_back(text);
        }
    }
    return found;
}

/// Counts the change events of a design: its rocket's and its document's.
class ChangeCounter
{
public:
    explicit ChangeCounter(OpenRocketDocument& document)
      : m_rocket(document.getRocket().addComponentChangeListener(
            [this](const ComponentChangeEvent&) { ++m_count; })),
        m_document(
            document.documentChanged().connect([this](const DocumentChangeEvent&) { ++m_count; }))
    {
    }

    ChangeCounter(const ChangeCounter&)            = delete;
    ChangeCounter& operator=(const ChangeCounter&) = delete;
    ChangeCounter(ChangeCounter&&)                 = delete;
    ChangeCounter& operator=(ChangeCounter&&)      = delete;
    ~ChangeCounter()                               = default;

    [[nodiscard]] int count() const noexcept { return m_count; }

private:
    /// Declared before the connections, which are so disconnected before it goes.
    int                                                            m_count{0};
    ComponentChangeSignal::ScopedConnection                        m_rocket;
    QtRocket::Signal<const DocumentChangeEvent&>::ScopedConnection m_document;
};

/// What a print must leave as it is: the statuses of the simulations, the active stages of
/// every configuration and the rocket's modification ids.
struct DesignState
{
    std::vector<Simulation::Status> statuses;
    std::vector<std::vector<bool>>  activeStages;
    ModId                           modId;
    ModId                           functionalModId;

    [[nodiscard]] bool operator==(const DesignState&) const = default;
};

/// The stages of @p configuration that are active.
[[nodiscard]] std::vector<bool> activeStagesOf(const FlightConfiguration& configuration)
{
    std::vector<bool> active;
    active.reserve(static_cast<std::size_t>(configuration.getStageCount()));
    for (int stage = 0; stage < configuration.getStageCount(); ++stage)
    {
        active.push_back(configuration.isStageActive(stage));
    }
    return active;
}

/// The state of @p document, its statuses worked out anew (Simulation::getStatus()): a design
/// whose rocket changed has its simulations out of date.
[[nodiscard]] DesignState stateOf(const OpenRocketDocument& document)
{
    const Rocket& rocket = document.getRocket();
    DesignState   state{.statuses        = {},
                        .activeStages    = {activeStagesOf(rocket.getSelectedConfiguration())},
                        .modId           = rocket.getModId(),
                        .functionalModId = rocket.getFunctionalModId()};
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        state.statuses.push_back(simulation->getStatus());
    }
    for (const auto& fcid : rocket.getIds())
    {
        state.activeStages.push_back(activeStagesOf(rocket.getFlightConfiguration(fcid)));
    }
    return state;
}

/// The change events a report of @p name's design fires, and whether the design is afterwards as
/// it was; -1 events after a failure of the current test.
[[nodiscard]] std::pair<int, bool> eventsAndSamenessAfterAReportOf(std::string_view name)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign(name);
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return {-1, false};
    }
    OpenRocketDocument& document = *loaded->document;
    const DesignState   before   = stateOf(document);
    const ChangeCounter changes(document);

    const Result<DesignReport> report = letterReportOf(document);

    if (!report.has_value())
    {
        ADD_FAILURE() << report.error().toString();
        return {-1, false};
    }
    return {changes.count(), stateOf(document) == before};
}

/// True when the empty design has no report on a page of @p page, by an Error of the code
/// INVALID_ARGUMENT.
[[nodiscard]] bool isRefused(const PageSize& page)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-empty");
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return false;
    }
    const InMemoryPreferences  preferences;
    const Result<DesignReport> report =
        DesignReport::create(*loaded->document, page, 0.0, preferences, bundledReportMeasurer());
    return !report.has_value() && report.error().code == ErrorCode::INVALID_ARGUMENT;
}

}  // namespace

// DesignReport.writeToDocument(): the title, the figure, the six lines, and the configurations
// on their pages.
TEST(DesignReport, PrintsTheTitleTheFigureTheSixLinesAndTheConfigurations)
{
    const Result<DesignReport> report = letterReportOfDesign("example-a-simple-model-rocket");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    ASSERT_EQ(report->pages().size(), 2U);
    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_EQ(report->pageSize(), designReportLetter());
    // The title on iText's first line, 16 below the margin.
    EXPECT_EQ(designReportTextOrigin(first, "Rocket Design"), (Point2D{36.0, 52.0}));
    // The six lines, 16 apart, each value where its label ends.
    EXPECT_EQ(designReportTextOrigin(first, "A simple model rocket"), (Point2D{35.0, 225.0}));
    EXPECT_EQ(designReportTextOrigin(first, "Stages: "), (Point2D{35.0, 241.0}));
    EXPECT_EQ(designReportTextAfter(first, "Stages: "), "1");
    EXPECT_NEAR(designReportTextOrigin(first, "1").x, 71.711, 1e-3);
    EXPECT_EQ(designReportTextAfter(first, "Mass (with motor): "), "71.3 g");
    EXPECT_EQ(designReportTextAfter(first, "Stability: "), "2.83 cal / 16.6 %");
    EXPECT_EQ(designReportTextAfter(first, "CG: "), "26 cm");
    EXPECT_EQ(designReportTextAfter(first, "CP: "), "33.1 cm");
    EXPECT_EQ(designReportTextOrigin(first, "CP: "), (Point2D{35.0, 305.0}));
    // The first heading stands where the flow is, below the figure and the lines.
    EXPECT_EQ(designReportTextOrigin(first, "A8-3"), (Point2D{36.0, 341.0}));
    EXPECT_EQ(headingsByPage(*report),
              (std::vector<Texts>{{"A8-3", "B4-4"}, {"C6-3", "C6-5", "C6-7"}}));
    EXPECT_EQ(report->stageCount(), 1);
    EXPECT_TRUE(report->hasMotors());
}

// The FIGURE item: the figure's box on the first page, the report's only figure.
TEST(DesignReport, ItsFigureItemIsTheFiguresBox)
{
    const Result<DesignReport> report = letterReportOfDesign("example-a-simple-model-rocket");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    const DesignReportFigure&    figure  = report->figure();
    const std::vector<PrintItem> figures = figureItemsOf(report->pages().front());
    ASSERT_EQ(figures.size(), 1U);
    EXPECT_TRUE(figure.drawn());
    EXPECT_EQ(figures.front().bounds(), figure.bounds());
    EXPECT_EQ(figures.front().reference(), DesignReport::kFigureReference);
    EXPECT_EQ(figure.diagramHeight(), 583);
    EXPECT_TRUE(figureItemsOf(report->pages().back()).empty());
}

// The flight table and the motor table of a configuration (addFlightData(), addMotorData()).
TEST(DesignReport, PrintsAConfigurationsFlightDataAndMotors)
{
    const Result<DesignReport> report = letterReportOfDesign("report-no-data");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_EQ(designReportTextAfter(first, "Altitude"), "60.5 m");
    EXPECT_EQ(designReportTextAfter(first, "Flight Time"), "18 s");
    EXPECT_EQ(designReportTextAfter(first, "Time to Apogee"), "4 s");
    EXPECT_EQ(designReportTextAfter(first, "Optimum Delay"), "3.75 s");
    EXPECT_EQ(designReportTextAfter(first, "Velocity off Pad"), "12.5 m/s");
    EXPECT_EQ(designReportTextAfter(first, "Max Velocity"), "31.2 m/s");
    // The narrow column breaks the label; the value stands on its first line.
    EXPECT_EQ(designReportTextAfter(first, "Velocity at"), "2.5 m/s");
    EXPECT_EQ(designReportTextAfter(first, "Landing Velocity"), "4.5 m/s");
    // The motor's row, in the order of the headings.
    EXPECT_EQ(designReportTextAfter(first, "Motor"), "Avg Thrust");
    EXPECT_EQ(designReportTextAfter(first, "A8"), "4.08 N");
    EXPECT_EQ(designReportTextAfter(first, "4.08 N"), "0.527 s");
    EXPECT_EQ(designReportTextAfter(first, "0.527 s"), "9.56 N");
    EXPECT_EQ(designReportTextAfter(first, "9.56 N"), "2.15 Ns");
    EXPECT_EQ(designReportTextAfter(first, "2.15 Ns"), "6.92:1");
    EXPECT_EQ(designReportTextAfter(first, "6.92:1"), "3.3 g");
    EXPECT_EQ(designReportTextAfter(first, "3.3 g"), "18/70 mm");
    // One motor: no row of sums.
    EXPECT_FALSE(holds(designReportTextsOf(report->pages()), "Total:"));
    ASSERT_EQ(report->configurations().size(), 3U);
    const DesignReport::Configuration& configuration = report->configurations().front();
    ASSERT_TRUE(configuration.flight.has_value());
    EXPECT_EQ(configuration.flight.value_or(DesignReport::FlightValues{}).maxAltitude, 60.5);
    ASSERT_EQ(configuration.motors.size(), 1U);
    EXPECT_EQ(configuration.motors.front().designation, "A8");
    EXPECT_EQ(configuration.motors.front().stage, 0);
    EXPECT_FALSE(configuration.total.has_value());
}

// The defect "The design report drops a configuration that has no simulation data": the third
// configuration, C6-5, has no simulation. OpenRocket prints neither its name nor its motor.
TEST(DesignReport, KeepsAConfigurationThatHasNoFlightData)
{
    const Result<DesignReport> report = letterReportOfDesign("report-no-data");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(headingsOf(*report), (Texts{"A8-3", "B6-4", "C6-5"}));
    EXPECT_EQ(headingsByPage(*report), (std::vector<Texts>{{"A8-3", "B6-4"}, {"C6-5"}}));
    ASSERT_EQ(report->configurations().size(), 3U);
    const DesignReport::Configuration& last = report->configurations().back();
    EXPECT_FALSE(last.flight.has_value());
    ASSERT_EQ(last.motors.size(), 1U);
    EXPECT_EQ(last.motors.front().designation, "C6");
    // Its page: the heading and the motor table, without a flight table.
    const std::span<const PrintItem> second = report->pages().back();
    const Texts                      texts  = designReportTextsOf(second);
    EXPECT_EQ(designReportTextAfter(second, "C6"), "4.81 N");
    EXPECT_TRUE(holds(texts, "Motor"));
    EXPECT_FALSE(holds(texts, "Altitude"));
    EXPECT_FALSE(holds(texts, "Landing Velocity"));
}

// The defect "The first simulation of a configuration is taken even when it has no data": the
// second configuration's first simulation was never run, its second has an apogee of 121 m.
TEST(DesignReport, PrintsTheDataOfTheFirstSimulationThatHasSome)
{
    const Result<DesignReport> report = letterReportOfDesign("report-no-data");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    ASSERT_EQ(report->configurations().size(), 3U);
    const DesignReport::Configuration& second = report->configurations()[1];
    EXPECT_EQ(second.heading, "B6-4");
    ASSERT_TRUE(second.flight.has_value());
    EXPECT_EQ(second.flight.value_or(DesignReport::FlightValues{}).maxAltitude, 121.0);
    EXPECT_TRUE(holds(designReportTextsOf(report->pages().front()), "121 m"));
}

// The defect "The design report's mass, stability, CG and CP are of the stages active in the
// design view": the design's booster is inactive in its selected configuration, and OpenRocket
// prints the sustainer's 60.1 g below a figure of both stages.
TEST(DesignReport, ItsNumbersAreOfEveryStage)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-inactive-stage");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const FlightConfiguration& selected = loaded->document->getRocket().getSelectedConfiguration();
    ASSERT_FALSE(selected.isStageActive(1));

    const Result<DesignReport> report = letterReportOf(*loaded->document);
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_EQ(designReportTextAfter(first, "Stages: "), "2");
    EXPECT_EQ(designReportTextAfter(first, "Mass (with motors): "), "101 g");
    EXPECT_EQ(designReportTextAfter(first, "Stability: "), "1.96 cal / 10.4 %");
    EXPECT_EQ(designReportTextAfter(first, "CG: "), "33 cm");
    EXPECT_EQ(designReportTextAfter(first, "CP: "), "37.9 cm");
    EXPECT_NEAR(report->physics().mass, 0.10082387090231118, 1e-12);
    // The figure is of both stages, 0.47 m long.
    EXPECT_NEAR(report->figure().subjectBounds().width, 0.47, 1e-12);
    // The booster is still inactive in the design.
    EXPECT_FALSE(selected.isStageActive(1));
}

// The heading of the selected configuration names the motors of every stage, as OpenRocket's
// does after its setAllStages(); here on a copy of the rocket.
TEST(DesignReport, TheSelectedConfigurationsHeadingNamesEveryStagesMotors)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-inactive-stage");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences  preferences;
    const FlightConfiguration& selected = loaded->document->getRocket().getSelectedConfiguration();
    // The design view's name: the sustainer's motor alone.
    const std::string shown = selected.getName(preferences);

    const Result<DesignReport> report = letterReportOf(*loaded->document);
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(headingsOf(*report), (Texts{"A8-5; B6-0"}));
    EXPECT_NE(shown, "[A8-5; B6-0]");
    EXPECT_EQ(selected.getName(preferences), shown);
    // The motor table: a row per stage, the booster's below a border, and the sums.
    ASSERT_EQ(report->configurations().size(), 1U);
    const DesignReport::Configuration& configuration = report->configurations().front();
    ASSERT_EQ(configuration.motors.size(), 2U);
    EXPECT_EQ(configuration.motors.front().stage, 0);
    EXPECT_EQ(configuration.motors.back().stage, 1);
    // The thrust-to-weight is by the weight of the stages through the motor's own.
    EXPECT_NEAR(configuration.motors.front().stageMass, 0.0601, 5e-5);
    EXPECT_NEAR(configuration.motors.back().stageMass, 0.10082387090231118, 1e-12);
    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_EQ(designReportTextAfter(first, "6.48 Ns"), "5.27:1");
    EXPECT_EQ(designReportTextAfter(first, "Total:"), "6.48 Ns");
}

// The defect "A configuration's heading is left alone at a page's foot": the design has twelve
// configurations, and OpenRocket prints the heading B6-6 at the foot of the second page and its
// table on the third.
TEST(DesignReport, KeepsAHeadingWithItsTable)
{
    const Result<DesignReport> report = letterReportOfDesign("report-many-configurations");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(pagesEndingInAHeading(*report), std::vector<std::size_t>{});
    EXPECT_EQ(headingsByPage(*report), (std::vector<Texts>{{"A8-3", "A8-5"},
                                                           {"B4-2", "B4-4", "B6-4"},
                                                           {"B6-6", "C6-3", "C6-5"},
                                                           {"C6-7", "B6-2", "A8-0"},
                                                           {"C6-0"}}));
    // A heading that starts a page stands a line below the margin.
    ASSERT_EQ(report->pages().size(), 5U);
    EXPECT_EQ(designReportTextOrigin(report->pages()[2], "B6-6"), (Point2D{36.0, 61.0}));
}

// The defect "A slim rocket's data lines are printed over the figure; a wide rocket pushes the
// text off the page", its first half: the lines start below the figure.
TEST(DesignReport, PutsTheLinesBelowASlimRocketsFigure)
{
    const Result<DesignReport> report = letterReportOfDesign("report-slim");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    const std::span<const PrintItem> first  = report->pages().front();
    const DesignReportFigure&        figure = report->figure();
    const double                     bottom = figure.bounds().y + figure.bounds().height;
    const Point2D                    name   = designReportTextOrigin(first, "report-slim");
    // OpenRocket's first baseline is at 90, where the figure is from 146 to 152.
    EXPECT_NEAR(bottom, 152.25651148808572, 1e-9);
    EXPECT_EQ(name, (Point2D{35.0, 162.0}));
    // The text of 9 points reaches less than 9 above its baseline.
    EXPECT_GT(name.y - 9.0, bottom);
    EXPECT_EQ(designReportTextOrigin(first, "C6-3"), (Point2D{36.0, 278.0}));
}

// ... and its second half: the figure of a rocket with fins 2.86 m across is as high as its
// band, and the lines and the table stay on the first page.
TEST(DesignReport, KeepsAWideRocketsTextOnThePage)
{
    const Result<DesignReport> report = letterReportOfDesign("report-wide");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    ASSERT_EQ(report->pages().size(), 1U);
    const std::span<const PrintItem> first  = report->pages().front();
    const DesignReportFigure&        figure = report->figure();
    EXPECT_TRUE(figure.heightLimited());
    EXPECT_NEAR(figure.bounds().height, 397.0, 1e-9);
    EXPECT_EQ(designReportTextOrigin(first, "report-wide"), (Point2D{35.0, 481.0}));
    EXPECT_EQ(designReportTextOrigin(first, "CP: "), (Point2D{35.0, 561.0}));
    EXPECT_EQ(designReportTextOrigin(first, "C6-3"), (Point2D{36.0, 597.0}));
    // OpenRocket's own place, 6 points below the figure's bottom.
    EXPECT_NEAR(figure.bounds().y + figure.bounds().height, 474.9, 1e-9);
}

// The defect "stripBrackets removes every bracket of a configuration's name".
TEST(DesignReport, StripsTheBracketsAroundAWholeNameAlone)
{
    EXPECT_EQ(DesignReport::strippedOfBrackets("[A8-3]"), "A8-3");
    EXPECT_EQ(DesignReport::strippedOfBrackets("Test [calm]"), "Test [calm]");
    EXPECT_EQ(DesignReport::strippedOfBrackets("[A8-3] windy"), "[A8-3] windy");
    EXPECT_EQ(DesignReport::strippedOfBrackets("[[x]]"), "[x]");
    EXPECT_EQ(DesignReport::strippedOfBrackets("windy [A8-3]"), "windy [A8-3]");
    EXPECT_EQ(DesignReport::strippedOfBrackets("[]"), "");
    EXPECT_EQ(DesignReport::strippedOfBrackets("["), "[");
    EXPECT_EQ(DesignReport::strippedOfBrackets("]"), "]");
    EXPECT_EQ(DesignReport::strippedOfBrackets(""), "");
    EXPECT_EQ(DesignReport::strippedOfBrackets("A8-3"), "A8-3");
    EXPECT_EQ(DesignReport::strippedOfBrackets("[a][b]"), "a][b");
}

// ... in the report: a name the user gave keeps its brackets, the default name loses its pair.
TEST(DesignReport, AHeadingKeepsTheBracketsInsideItsName)
{
    const Result<DesignReport> report = letterReportOfDesign("report-brackets");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(headingsOf(*report), (Texts{"Test [calm]", "[A8-3] windy", "B6-4"}));
    EXPECT_EQ(headingsByPage(*report),
              (std::vector<Texts>{{"Test [calm]", "[A8-3] windy"}, {"B6-4"}}));
}

// The defect "Printing the design report changes the design: every simulation out of date, the
// active stages reset": no change event of the rocket or of the document, the simulations'
// statuses, the configurations' active stages and the rocket's modification ids as they were.
TEST(DesignReport, ChangesNothingOfTheDesign)
{
    // The booster inactive in the design; a simulation with data.
    EXPECT_EQ(eventsAndSamenessAfterAReportOf("report-inactive-stage"), std::pair(0, true));
    // Three configurations, simulations of three statuses.
    EXPECT_EQ(eventsAndSamenessAfterAReportOf("report-no-data"), std::pair(0, true));
    // Two stages that burn together.
    EXPECT_EQ(eventsAndSamenessAfterAReportOf("report-parallel"), std::pair(0, true));
}

// ... nor of an example with loaded simulations, three stages and five configurations.
TEST(DesignReport, ChangesNothingOfAnExample)
{
    EXPECT_EQ(eventsAndSamenessAfterAReportOf("example-three-stage-low-power-rocket"),
              std::pair(0, true));
}

// The defect "An empty design prints 'Stability: 0 cal / NaN %' and divides by a zero figure
// width": a design without components has no figure, finite numbers and its six lines; the
// stability's text is kept as OpenRocket prints it.
TEST(DesignReport, AnEmptyDesignHasItsLinesAndNoFigure)
{
    const Result<DesignReport> report = letterReportOfDesign("report-empty");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    ASSERT_EQ(report->pages().size(), 1U);
    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_FALSE(report->figure().drawn());
    EXPECT_TRUE(figureItemsOf(first).empty());
    EXPECT_TRUE(std::isfinite(report->figure().scale()));
    EXPECT_EQ(report->figure().diagramHeight(), 649);
    EXPECT_EQ(designReportTextsOf(first),
              (Texts{"Rocket Design", "report-empty", "Stages: ", "1", "Mass (Empty): ", "0 g",
                     "Stability: ", "0 cal / NaN %", "CG: ", "0 cm", "CP: ", "0 cm"}));
    EXPECT_EQ(designReportTextOrigin(first, "report-empty"), (Point2D{35.0, 159.0}));
    EXPECT_TRUE(report->configurations().empty());
    EXPECT_FALSE(report->hasMotors());
}

// The defect "The reports' labels are English constants without message keys": the texts are
// the caller's.
TEST(DesignReport, PrintsTheTextsItIsGiven)
{
    const std::array<std::string, 25> english = allOf(DesignReportTexts{});
    const std::array<std::string, 25> other   = allOf(otherTexts());

    // Two stages with motors, flight data and a row of sums: every text but the two other mass
    // labels.
    const Result<DesignReport> report = letterReportOfDesign("report-parallel", otherTexts());
    ASSERT_TRUE(report.has_value()) << report.error().toString();
    const Texts printed = designReportTextsOf(report->pages());
    EXPECT_EQ(missingFrom(printed, other), (Texts{"t03", "t04"}));
    EXPECT_EQ(foundIn(printed, english), Texts{});
    EXPECT_EQ(designReportTextAfter(report->pages().front(), "t02"), "175 g");

    // A single stage with a motor, and a design without motors.
    const Result<DesignReport> single = letterReportOfDesign("report-no-data", otherTexts());
    ASSERT_TRUE(single.has_value()) << single.error().toString();
    EXPECT_EQ(designReportTextAfter(single->pages().front(), "t03"), "60.1 g");
    const Result<DesignReport> empty = letterReportOfDesign("report-empty", otherTexts());
    ASSERT_TRUE(empty.has_value()) << empty.error().toString();
    EXPECT_EQ(designReportTextAfter(empty->pages().front(), "t04"), "0 g");
}

// OpenRocket's English constants (DesignReport.java:89-126), the defaults.
TEST(DesignReport, ItsDefaultTextsAreOpenRocketsConstants)
{
    EXPECT_EQ(allOf(DesignReportTexts{}), (std::array<std::string, 25>{"Rocket Design",
                                                                       "Stages: ",
                                                                       "Mass (with motors): ",
                                                                       "Mass (with motor): ",
                                                                       "Mass (Empty): ",
                                                                       "Stability: ",
                                                                       "CG: ",
                                                                       "CP: ",
                                                                       "Motor",
                                                                       "Avg Thrust",
                                                                       "Burn Time",
                                                                       "Max Thrust",
                                                                       "Total Impulse",
                                                                       "Thrust to Wt",
                                                                       "Motor Wt",
                                                                       "Size",
                                                                       "Altitude",
                                                                       "Flight Time",
                                                                       "Optimum Delay",
                                                                       "Time to Apogee",
                                                                       "Velocity off Pad",
                                                                       "Max Velocity",
                                                                       "Velocity at Deployment",
                                                                       "Landing Velocity",
                                                                       "Total:"}));
}

// Kept as OpenRocket has it (DesignReport.java:431-432): the sum of the thrust-to-weight ratios
// starts again at every stage, so the Total row's is the last stage's alone: the three boosters'
// 3 x 3.04, without the core's 2.81, although the four motors burn together.
TEST(DesignReport, TheTotalThrustToWeightIsTheLastStagesAlone)
{
    const Result<DesignReport> report = letterReportOfDesign("report-parallel");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    ASSERT_EQ(report->configurations().size(), 1U);
    const DesignReport::Configuration& configuration = report->configurations().front();
    EXPECT_EQ(configuration.heading, std::format("C6-5; 3{} B6-0", Chars::kTimes));
    ASSERT_EQ(configuration.motors.size(), 2U);
    const DesignReport::MotorRow& core     = configuration.motors.front();
    const DesignReport::MotorRow& boosters = configuration.motors.back();
    EXPECT_EQ(core.count, 1);
    EXPECT_EQ(boosters.count, 3);
    // Both rows by the weight of the whole rocket: the boosters are the last stage of the tree.
    EXPECT_EQ(core.stageMass, boosters.stageMass);
    ASSERT_TRUE(configuration.total.has_value());
    const DesignReport::MotorTotal total = configuration.total.value_or(DesignReport::MotorTotal{});
    EXPECT_EQ(total.stage, 1);
    EXPECT_EQ(total.motorCount, 4);
    EXPECT_EQ(total.thrustToWeight, boosters.thrustToWeight * 3);
    // The other sums are of every motor.
    EXPECT_NEAR(total.totalImpulse, core.totalImpulse + (3 * boosters.totalImpulse), 1e-12);
    EXPECT_NEAR(total.propellantMass, core.propellantMass + (3 * boosters.propellantMass), 1e-15);

    const std::span<const PrintItem> first = report->pages().front();
    // A mount's motors are counted in its row.
    EXPECT_EQ(designReportTextAfter(first, std::format("B6 ({}3)", Chars::kTimes)), "5.21 N");
    EXPECT_EQ(designReportTextAfter(first, "Total:"), "21.8 Ns");
    EXPECT_EQ(designReportTextAfter(first, "21.8 Ns"), "9.12:1");
    EXPECT_EQ(designReportTextAfter(first, "9.12:1"), "27.6 g");
}

// Kept as OpenRocket has it (DesignReport.java:261-270): the mass's label goes by the stages,
// not by the motors. A single stage with a cluster of motors has "Mass (with motor): ".
TEST(DesignReport, TheMassLabelGoesByTheStageCount)
{
    const Result<DesignReport> cluster = letterReportOfDesign("example-clustered-motors");
    ASSERT_TRUE(cluster.has_value()) << cluster.error().toString();
    const Result<DesignReport> stages = letterReportOfDesign("report-parallel");
    ASSERT_TRUE(stages.has_value()) << stages.error().toString();
    const Result<DesignReport> none = letterReportOfDesign("report-no-motors");
    ASSERT_TRUE(none.has_value()) << none.error().toString();

    const Texts clusterTexts = designReportTextsOf(cluster->pages().front());
    EXPECT_EQ(cluster->stageCount(), 1);
    EXPECT_TRUE(holds(clusterTexts, "Mass (with motor): "));
    EXPECT_FALSE(holds(clusterTexts, "Mass (with motors): "));
    EXPECT_TRUE(holds(designReportTextsOf(stages->pages().front()), "Mass (with motors): "));
    // The selected configuration has no motor.
    EXPECT_FALSE(none->hasMotors());
    EXPECT_TRUE(holds(designReportTextsOf(none->pages().front()), "Mass (Empty): "));
}

// A configuration without a motor: its heading, the flight cell and the motor table's headings.
TEST(DesignReport, AConfigurationWithoutMotorsHasTheHeadingsAlone)
{
    const Result<DesignReport> report = letterReportOfDesign("report-no-motors");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(headingsOf(*report), (Texts{"B6-4", "No motors"}));
    ASSERT_EQ(report->configurations().size(), 2U);
    const DesignReport::Configuration& none = report->configurations().back();
    EXPECT_TRUE(none.motors.empty());
    EXPECT_FALSE(none.total.has_value());
    EXPECT_FALSE(none.flight.has_value());
    ASSERT_EQ(report->pages().size(), 1U);
    const Texts texts = designReportTextsOf(report->pages().front());
    // Two tables' headings, one motor row.
    EXPECT_EQ(std::ranges::count(texts, "Motor"), 2);
    EXPECT_EQ(std::ranges::count(texts, "18/70 mm"), 1);
}

// The numbers are in the default units of the moment.
TEST(DesignReport, PrintsInTheDefaultUnits)
{
    const DefaultUnitsGuard units;
    ASSERT_TRUE(unitGroup(UnitGroupId::DISTANCE).setDefaultUnit("ft"));
    ASSERT_TRUE(unitGroup(UnitGroupId::VELOCITY).setDefaultUnit("mph"));
    ASSERT_TRUE(unitGroup(UnitGroupId::MASS).setDefaultUnit("oz"));
    ASSERT_TRUE(unitGroup(UnitGroupId::MOTOR_DIMENSIONS).setDefaultUnit("cm"));

    const Result<DesignReport> report = letterReportOfDesign("report-no-data");
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    const std::span<const PrintItem> first = report->pages().front();
    EXPECT_EQ(designReportTextAfter(first, "Altitude"), "198 ft");
    EXPECT_EQ(designReportTextAfter(first, "Max Velocity"), "69.9 mph");
    EXPECT_EQ(designReportTextAfter(first, "Mass (with motor): "), "2.12 oz");
    EXPECT_EQ(designReportTextAfter(first, "6.92:1"), "0.116 oz");
    EXPECT_EQ(designReportTextAfter(first, "0.116 oz"), "1.8/7 cm");
    // The values are the same.
    EXPECT_EQ(
        report->configurations().front().flight.value_or(DesignReport::FlightValues{}).maxAltitude,
        60.5);
}

// The preferences' secondary stability switch reaches the line.
TEST(DesignReport, ReadsThePreferences)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    InMemoryPreferences preferences;
    preferences.setDisplaySecondaryStability(false);

    const Result<DesignReport> report = DesignReport::create(
        *loaded->document, designReportLetter(), 0.0, preferences, bundledReportMeasurer());
    ASSERT_TRUE(report.has_value()) << report.error().toString();

    EXPECT_EQ(designReportTextAfter(report->pages().front(), "Stability: "), "2.03 cal");
}

// A page without room for iText's margins of 36 points, or without a size, has no report.
TEST(DesignReport, RefusesAPageWithoutRoom)
{
    constexpr float kNaN      = std::numeric_limits<float>::quiet_NaN();
    constexpr float kInfinity = std::numeric_limits<float>::infinity();

    EXPECT_TRUE(isRefused({.width = 72.0F, .height = 792.0F, .rotation = 0}));
    EXPECT_TRUE(isRefused({.width = 612.0F, .height = 72.0F, .rotation = 0}));
    EXPECT_TRUE(isRefused({.width = 0.0F, .height = 0.0F, .rotation = 0}));
    EXPECT_TRUE(isRefused({.width = -612.0F, .height = 792.0F, .rotation = 0}));
    EXPECT_TRUE(isRefused({.width = kNaN, .height = 792.0F, .rotation = 0}));
    EXPECT_TRUE(isRefused({.width = 612.0F, .height = kInfinity, .rotation = 0}));
    // Letter is not.
    EXPECT_FALSE(isRefused(designReportLetter()));
}

TEST(DesignReport, RefusesARotationThatIsNotFinite)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-empty");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;

    const Result<DesignReport> report = DesignReport::create(
        *loaded->document, designReportLetter(), std::numeric_limits<double>::quiet_NaN(),
        preferences, bundledReportMeasurer());

    ASSERT_FALSE(report.has_value());
    EXPECT_EQ(report.error().code, ErrorCode::INVALID_ARGUMENT);
}

// The figure's rotation is the report's; nothing else of the report follows it.
TEST(DesignReport, ATurnedFigureLeavesTheTextWhereItIs)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("report-no-data");
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const InMemoryPreferences preferences;

    const Result<DesignReport> turned = DesignReport::create(
        *loaded->document, designReportLetter(), 1.0, preferences, bundledReportMeasurer());
    ASSERT_TRUE(turned.has_value()) << turned.error().toString();
    const Result<DesignReport> straight = letterReportOf(*loaded->document);
    ASSERT_TRUE(straight.has_value()) << straight.error().toString();

    EXPECT_EQ(turned->figure().rotation(), 1.0);
    EXPECT_EQ(straight->figure().rotation(), 0.0);
    ASSERT_EQ(turned->pages().size(), straight->pages().size());
    EXPECT_EQ(designReportTextsOf(turned->pages()), designReportTextsOf(straight->pages()));
    EXPECT_EQ(turned->figure().diagramHeight(), straight->figure().diagramHeight());
}
