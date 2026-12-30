#include "QtRocket/print/TemplatePrintPlan.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReport.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/MonteCarloReportCharts.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/MonteCarloReportModel.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PartsDetail.h"
#include "QtRocket/print/PartsDetailTexts.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/Rule.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "print/DesignReportTestSupport.h"
#include "print/MonteCarloReportTestSupport.h"
#include "print/PrintTemplateDesigns.h"
#include "print/PrintedDesignState.h"
#include "print/ReportLayoutProbeTranscript.h"

// TemplatePrintPlan: the template pages of Print design info as OpenRocket's PrintController
// writes them. The pages of the examples are OpenRocket's (commit 5f164fd0e), from the
// print-templates scout's LayoutProbe of the Milestone 8 scouting (the golden family
// print-templates of tools/openrocket-print holds the same pages: its layouts' "java" records),
// where QtRocket fixes no OpenRocket bug: the fin marking guide's height (bug 193) changes whether
// it fits a page and how many tiles it takes ("Two stage high power rocket": 2 tiles, OpenRocket's
// 3), and a guide that draws nothing gets no page (bug 194). The 48 layouts of the 16 examples are
// the print-templates golden family's.

namespace
{

using QtRocket::LoadedDocument;
using QtRocket::OpenRocketDocument;
using QtRocket::PaperSize;
using QtRocket::PrintableKind;
using QtRocket::PrintItem;
using QtRocket::PrintSelection;
using QtRocket::PrintSettings;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::TemplatePrintPlan;

using PartKind = TemplatePrintPlan::PartKind;
using PageKind = TemplatePrintPlan::PageKind;

/// The example @p file of data/examples, loaded and settled (a failure and null when it does not
/// load).
[[nodiscard]] std::unique_ptr<OpenRocketDocument> loadExample(std::string_view file)
{
    Result<LoadedDocument> loaded = QtRocket::Test::loadSettledPrintDesign(
        QtRocket::Test::dataDir() / "examples" / std::string(file));
    if (!loaded)
    {
        ADD_FAILURE() << file << ": " << loaded.error().message;
        return nullptr;
    }
    return std::move(loaded->document);
}

/// Every template item: the nose cones, transitions, centering rings, fins of every stage of
/// @p rocket and the fin marking guide.
[[nodiscard]] PrintSelection everyTemplate(const Rocket& rocket)
{
    PrintSelection selection;
    selection.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::TRANSITION_TEMPLATE);
    selection.add(std::nullopt, PrintableKind::CENTERING_RING_TEMPLATE);
    for (const QtRocket::AxialStage* const stage : rocket.getStageList())
    {
        selection.add(stage->getStageNumber(), PrintableKind::FIN_TEMPLATE);
    }
    selection.add(std::nullopt, PrintableKind::FIN_MARKING_GUIDE);
    return selection;
}

[[nodiscard]] std::string_view partKindText(PartKind kind)
{
    switch (kind)
    {
        case PartKind::NOSE_CONE:
            return "NOSE_CONE";
        case PartKind::TRANSITION:
            return "TRANSITION";
        case PartKind::CENTERING_RING:
            return "CENTERING_RING";
        case PartKind::FIN_SET:
            return "FIN_SET";
        case PartKind::FIN_MARKING_GUIDE:
            return "FIN_MARKING_GUIDE";
        case PartKind::RULE:
            return "RULE";
    }
    return "?";
}

[[nodiscard]] std::string_view pageKindText(PageKind kind)
{
    switch (kind)
    {
        case PageKind::TILE:
            return "TILE";
        case PageKind::ONE_PAGE:
            return "ONE_PAGE";
        case PageKind::PAGE_FIT:
            return "PAGE_FIT";
        case PageKind::REPORT:
            return "REPORT";
    }
    return "?";
}

/// A placement as "<part kind> <name> <x>,<y>", with " crop <x>,<y> <w>x<h>" for a tile.
[[nodiscard]] std::string placementText(const TemplatePrintPlan&            plan,
                                        const TemplatePrintPlan::Placement& placement)
{
    const TemplatePrintPlan::Part& part = plan.getParts().at(placement.part);
    std::string                    text =
        std::format("{}{}{} {},{}", partKindText(part.kind), part.componentName.empty() ? "" : " ",
                    part.componentName, placement.x, placement.y);
    if (placement.crop.has_value())
    {
        const QtRocket::IntRectangle& crop = *placement.crop;
        text += std::format(" crop {},{} {}x{}", crop.x, crop.y, crop.width, crop.height);
    }
    return text;
}

/// The plan as lines: "[<item>]" for each section ("[PAGE_FIT]" for the last), "<page kind>" for
/// each of its pages, and "  <placement>" for each of the page's placements.
[[nodiscard]] std::vector<std::string> planLines(const TemplatePrintPlan& plan)
{
    std::vector<std::string> lines;
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        lines.push_back(std::format("[{}]", section.item.has_value()
                                                ? QtRocket::printableKindName(*section.item)
                                                : std::string_view("PAGE_FIT")));
        for (const TemplatePrintPlan::Page& page : section.pages)
        {
            lines.emplace_back(pageKindText(page.kind));
            for (const TemplatePrintPlan::Placement& placement : page.placements)
            {
                lines.push_back("  " + placementText(plan, placement));
            }
        }
    }
    return lines;
}

/// The plan of every template of the example @p file on @p paper in @p orientation, as
/// planLines() (empty, with a failure, when it does not load or plan).
[[nodiscard]] std::vector<std::string> examplePlanLines(
    std::string_view file, PaperSize paper,
    QtRocket::PaperOrientation orientation = QtRocket::PaperOrientation::PORTRAIT)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample(file);
    if (design == nullptr)
    {
        return {};
    }
    PrintSettings settings(paper);
    settings.setPaperOrientation(orientation);
    const Result<TemplatePrintPlan> plan = TemplatePrintPlan::create(
        design->getRocket(), everyTemplate(design->getRocket()), settings);
    if (!plan)
    {
        ADD_FAILURE() << file << ": " << plan.error().message;
        return {};
    }
    return planLines(*plan);
}

/// The plan of @p selection of @p rocket on Letter (a failure, and null, when it is refused).
[[nodiscard]] std::unique_ptr<TemplatePrintPlan> letterPlan(const Rocket&         rocket,
                                                            const PrintSelection& selection)
{
    Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(rocket, selection, PrintSettings(PaperSize::LETTER));
    if (!plan)
    {
        ADD_FAILURE() << plan.error().message;
        return nullptr;
    }
    return std::make_unique<TemplatePrintPlan>(std::move(*plan));
}

/// The height of @p plan's fin marking guide (-1, with a failure, without one).
[[nodiscard]] int guideHeightIn(const TemplatePrintPlan& plan)
{
    const QtRocket::FinMarkingGuide* const guide = plan.getFinMarkingGuide();
    if (guide == nullptr)
    {
        ADD_FAILURE() << "no fin marking guide";
        return -1;
    }
    return guide->getHeight();
}

/// print() of @p plan's fin marking guide (nothing, with a failure, without one).
[[nodiscard]] std::vector<PrintItem> guidePrintIn(const TemplatePrintPlan& plan)
{
    const QtRocket::FinMarkingGuide* const guide = plan.getFinMarkingGuide();
    if (guide == nullptr)
    {
        ADD_FAILURE() << "no fin marking guide";
        return {};
    }
    return guide->print();
}

/// A selection of @p kind alone (no stage).
[[nodiscard]] PrintSelection only(PrintableKind kind)
{
    PrintSelection selection;
    selection.add(std::nullopt, kind);
    return selection;
}

TEST(TemplatePrintPlan, ThePartsThatFitShareThePagesWrittenLast)
{
    // "ARC payload rocket" on Letter: the guide on the first page; the fins, the rule and the
    // rings on the second, the nose cone, too tall for a row left on it, on the third.
    const std::vector<std::string> expected{
        "[NOSE_CONE_TEMPLATE]",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "[FIN_MARKING_GUIDE]",
        "ONE_PAGE",
        "  FIN_MARKING_GUIDE 0,0",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  FIN_SET Trapezoidal fin set #1 21,21",
        "  FIN_SET Trapezoidal fin set #2 256,21",
        "  FIN_SET Trapezoidal fin set #3 21,221",
        "  RULE 256,221",
        "  CENTERING_RING Centering ring 21,439",
        "  CENTERING_RING Centering ring 198,439",
        "PAGE_FIT",
        "  NOSE_CONE Nose cone 21,21",
    };
    EXPECT_EQ(examplePlanLines("ARC payload rocket.ork", PaperSize::LETTER), expected);
}

TEST(TemplatePrintPlan, APartTooLargeForAPageIsTiledInItsItemsPlace)
{
    // "Chute release" on Letter: the nose cone cut down the page, the fin across it with a
    // sliver 1 point wide, before the guide and the page-fit page.
    const std::vector<std::string> expected{
        "[NOSE_CONE_TEMPLATE]",
        "TILE",
        "  NOSE_CONE Nose cone 21,21 crop 0,0 183x750",
        "TILE",
        "  NOSE_CONE Nose cone 21,-729 crop 0,750 183x130",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "TILE",
        "  FIN_SET Trapezoidal fin set 21,21 crop 0,0 570x275",
        "TILE",
        "  FIN_SET Trapezoidal fin set -549,21 crop 570,0 1x275",
        "[FIN_MARKING_GUIDE]",
        "ONE_PAGE",
        "  FIN_MARKING_GUIDE 0,0",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  RULE 21,21",
        "  CENTERING_RING Centering ring 218,21",
        "  CENTERING_RING Centering ring 414,21",
    };
    EXPECT_EQ(examplePlanLines("Chute release.ork", PaperSize::LETTER), expected);
}

TEST(TemplatePrintPlan, AGuideTallerThanThePageIsTiled)
{
    // "Two stage high power rocket" on Letter: the guide, 963 points tall (OpenRocket's 1844, bug
    // 193), is tiled from its raster of 511 x 988 points: 2 pages where OpenRocket has 3. The
    // page-fit pages are OpenRocket's.
    const std::vector<std::string> expected{
        "[NOSE_CONE_TEMPLATE]",
        "TILE",
        "  NOSE_CONE Nose Cone 21,21 crop 0,0 291x750",
        "TILE",
        "  NOSE_CONE Nose Cone 21,-729 crop 0,750 291x315",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "[FIN_MARKING_GUIDE]",
        "TILE",
        "  FIN_MARKING_GUIDE 21,21 crop 0,0 511x750",
        "TILE",
        "  FIN_MARKING_GUIDE 21,-729 crop 0,750 511x238",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  FIN_SET Trapezoidal Fin Set 21,21",
        "PAGE_FIT",
        "  FIN_SET Trapezoidal Fin Set 21,21",
        "  CENTERING_RING Centering Ring 21,528",
        "  CENTERING_RING Centering Ring 257,528",
        "PAGE_FIT",
        "  CENTERING_RING Centering Ring 21,21",
        "  RULE 322,21",
        "  CENTERING_RING Centering Ring 21,343",
        "PAGE_FIT",
        "  CENTERING_RING Centering Ring 21,21",
        "  CENTERING_RING Centering Ring 21,343",
        "PAGE_FIT",
        "  CENTERING_RING Centering Ring 21,21",
        "  CENTERING_RING Centering Ring 21,343",
    };
    EXPECT_EQ(examplePlanLines("Two stage high power rocket.ork", PaperSize::LETTER), expected);
}

TEST(TemplatePrintPlan, ATiledGuideGetsNoRowOfPagesBelowItsLastTab)
{
    // "Clustered motors" on A5, 420 x 595: the guide, 548 points tall with the margin below its
    // last tab (OpenRocket bug 193), is drawn down to 530, within the 553 points of a tile. Its
    // raster of 511 x 573 points would take a second row of pages with nothing on them; that of
    // OpenRocket's guide, 532 points tall, takes one row too.
    const std::vector<std::string> expected{
        "[NOSE_CONE_TEMPLATE]",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "[FIN_MARKING_GUIDE]",
        "TILE",
        "  FIN_MARKING_GUIDE 21,21 crop 0,0 378x553",
        "TILE",
        "  FIN_MARKING_GUIDE -357,21 crop 378,0 133x553",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  RULE 21,21",
        "  FIN_SET Elliptical fin set 218,21",
        "  CENTERING_RING Centering ring 21,239",
        "  CENTERING_RING Centering ring 192,239",
        "PAGE_FIT",
        "  NOSE_CONE Nose cone 21,21",
        "  CENTERING_RING Centering ring 201,21",
        "PAGE_FIT",
        "  CENTERING_RING Centering ring 21,21",
    };
    EXPECT_EQ(examplePlanLines("Clustered motors.ork", PaperSize::A5), expected);
}

TEST(TemplatePrintPlan, ALandscapePageIsLaidOutOnItsTurnedSides)
{
    // "ARC payload rocket" on Letter landscape, 792 x 612.
    const std::vector<std::string> expected{
        "[NOSE_CONE_TEMPLATE]",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "[FIN_MARKING_GUIDE]",
        "ONE_PAGE",
        "  FIN_MARKING_GUIDE 0,0",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  FIN_SET Trapezoidal fin set #1 21,21",
        "  FIN_SET Trapezoidal fin set #2 256,21",
        "  FIN_SET Trapezoidal fin set #3 491,21",
        "  RULE 21,221",
        "  CENTERING_RING Centering ring 218,221",
        "  CENTERING_RING Centering ring 395,221",
        "PAGE_FIT",
        "  NOSE_CONE Nose cone 21,21",
    };
    EXPECT_EQ(examplePlanLines("ARC payload rocket.ork", PaperSize::LETTER,
                               QtRocket::PaperOrientation::LANDSCAPE),
              expected);
}

TEST(TemplatePrintPlan, ARocketWithoutFinsGetsNoBlankGuidePage)
{
    // OpenRocket bug 194: Java prints the guide of a rocket without fins on a page of its own,
    // which stays blank, before the rule's page. Here the guide gets no page.
    const QtRocket::Test::EdgeRingsDesign    design = QtRocket::Test::makeEdgeRingsDesign();
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design.document->getRocket(), only(PrintableKind::FIN_MARKING_GUIDE));
    ASSERT_NE(plan, nullptr);
    const std::vector<std::string> expected{"[FIN_MARKING_GUIDE]", "[PAGE_FIT]", "PAGE_FIT",
                                            "  RULE 21,21"};
    EXPECT_EQ(planLines(*plan), expected);
    EXPECT_EQ(guideHeightIn(*plan), 0);
    EXPECT_TRUE(plan->addsRule());
}

TEST(TemplatePrintPlan, TheReportsHaveTheirSlotsFirst)
{
    // The items in their kinds' order whatever the order they were chosen in; a report's section
    // is its slot, without pages. The design's four rings are 215 points wide, wider than the
    // rule.
    const QtRocket::Test::EdgeRingsDesign design = QtRocket::Test::makeEdgeRingsDesign();
    PrintSelection                        selection;
    selection.add(std::nullopt, PrintableKind::CENTERING_RING_TEMPLATE);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    selection.add(std::nullopt, PrintableKind::MONTE_CARLO_REPORT);
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design.document->getRocket(), selection);
    ASSERT_NE(plan, nullptr);
    const std::vector<std::string> expected{
        "[DESIGN_REPORT]",
        "[MONTE_CARLO_REPORT]",
        "[PARTS_DETAIL]",
        "[CENTERING_RING_TEMPLATE]",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  CENTERING_RING cluster ring 21,21",
        "  CENTERING_RING split ring 257,21",
        "  CENTERING_RING off-centre ring 21,278",
        "  CENTERING_RING long ring 257,278",
        "  RULE 21,535",
    };
    EXPECT_EQ(planLines(*plan), expected);
    EXPECT_EQ(plan->getPageCount(), 1U);
}

TEST(TemplatePrintPlan, NoNoseConeNoRule)
{
    // The rule comes with the nose cone or transition templates only when one was made.
    const std::unique_ptr<OpenRocketDocument> empty =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    const std::unique_ptr<TemplatePrintPlan> cones =
        letterPlan(empty->getRocket(), only(PrintableKind::NOSE_CONE_TEMPLATE));
    ASSERT_NE(cones, nullptr);
    EXPECT_FALSE(cones->addsRule());
    EXPECT_EQ(planLines(*cones), (std::vector<std::string>{"[NOSE_CONE_TEMPLATE]", "[PAGE_FIT]"}));
    EXPECT_EQ(cones->getPageCount(), 0U);

    const QtRocket::Test::EdgeRingsDesign    design = QtRocket::Test::makeEdgeRingsDesign();
    const std::unique_ptr<TemplatePrintPlan> transitions =
        letterPlan(design.document->getRocket(), only(PrintableKind::TRANSITION_TEMPLATE));
    ASSERT_NE(transitions, nullptr);
    EXPECT_FALSE(transitions->addsRule());
    const std::unique_ptr<TemplatePrintPlan> cone =
        letterPlan(design.document->getRocket(), only(PrintableKind::NOSE_CONE_TEMPLATE));
    ASSERT_NE(cone, nullptr);
    EXPECT_TRUE(cone->addsRule());
}

TEST(TemplatePrintPlan, TheFinTemplatesPrintTheirStagesAlone)
{
    // "Three stage low power rocket": the fins of stage 1 alone; no stage, no fin but the rule.
    // The nose cones ignore the stages they are given.
    const std::unique_ptr<OpenRocketDocument> design =
        loadExample("Three stage low power rocket.ork");
    ASSERT_NE(design, nullptr);
    PrintSelection stageOne;
    stageOne.add(1, PrintableKind::FIN_TEMPLATE);
    stageOne.add(7, PrintableKind::NOSE_CONE_TEMPLATE);
    const std::unique_ptr<TemplatePrintPlan> plan = letterPlan(design->getRocket(), stageOne);
    ASSERT_NE(plan, nullptr);
    const std::vector<std::string> expected{"[NOSE_CONE_TEMPLATE]",
                                            "[FIN_TEMPLATE]",
                                            "[PAGE_FIT]",
                                            "PAGE_FIT",
                                            "  FIN_SET Freeform fin set 21,21",
                                            "  RULE 340,21",
                                            "  NOSE_CONE Nose cone 21,239"};
    EXPECT_EQ(planLines(*plan), expected);

    const std::unique_ptr<TemplatePrintPlan> none =
        letterPlan(design->getRocket(), only(PrintableKind::FIN_TEMPLATE));
    ASSERT_NE(none, nullptr);
    EXPECT_EQ(planLines(*none), (std::vector<std::string>{"[FIN_TEMPLATE]", "[PAGE_FIT]",
                                                          "PAGE_FIT", "  RULE 21,21"}));
}

TEST(TemplatePrintPlan, AnEqualRadiiTransitionKeepsItsPlaceAndDrawsNothing)
{
    const std::unique_ptr<OpenRocketDocument> design =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    auto transition = std::make_unique<QtRocket::Transition>();
    transition->setName("straight");
    transition->setForeRadiusAutomatic(false);
    transition->setAftRadiusAutomatic(false);
    transition->setForeRadius(0.02);
    transition->setAftRadius(0.02);
    transition->setLength(0.05);
    design->getRocket().getStage(0)->addChild(std::move(transition));
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design->getRocket(), only(PrintableKind::TRANSITION_TEMPLATE));
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(planLines(*plan),
              (std::vector<std::string>{"[TRANSITION_TEMPLATE]", "[PAGE_FIT]", "PAGE_FIT",
                                        "  RULE 21,21", "  TRANSITION straight 218,21"}));
    const TemplatePrintPlan::Page& page = *plan->getPages().at(0);
    EXPECT_TRUE(plan->drawingOf(page.placements.at(1)).empty());
}

TEST(TemplatePrintPlan, ATileDrawsThePartMovedAndClippedToItsCrop)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("Chute release.ork");
    ASSERT_NE(design, nullptr);
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design->getRocket(), only(PrintableKind::NOSE_CONE_TEMPLATE));
    ASSERT_NE(plan, nullptr);
    ASSERT_EQ(plan->getPageCount(), 3U);
    const TemplatePrintPlan::Placement tile = plan->getPages().at(1)->placements.at(0);
    EXPECT_EQ(TemplatePrintPlan::clipOf(tile),
              (QtRocket::IntRectangle{.x = 21, .y = 21, .width = 183, .height = 130}));

    const QtRocket::PrintableComponent* const cone = plan->getPrintable(tile.part);
    ASSERT_NE(cone, nullptr);
    std::vector<PrintItem> expected = cone->paintComponent();
    for (PrintItem& item : expected)
    {
        item = item.translated(21, -729);
    }
    EXPECT_EQ(plan->drawingOf(tile), expected);
}

TEST(TemplatePrintPlan, APageFitPartIsDrawnAtItsPlace)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("Chute release.ork");
    ASSERT_NE(design, nullptr);
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design->getRocket(), everyTemplate(design->getRocket()));
    ASSERT_NE(plan, nullptr);
    const std::vector<const TemplatePrintPlan::Page*> pages = plan->getPages();
    ASSERT_EQ(pages.size(), 6U);

    // The rule at (21, 21) of the last page, as a rule printed there.
    const TemplatePrintPlan::Placement rulePlacement = pages.at(5)->placements.at(0);
    EXPECT_FALSE(TemplatePrintPlan::clipOf(rulePlacement).has_value());
    QtRocket::Rule rule(QtRocket::Rule::Orientation::BOTTOM);
    rule.setPrintOffset(21, 21);
    EXPECT_EQ(plan->drawingOf(rulePlacement), rule.print());

    // The guide on its own page, at the page's corner.
    const TemplatePrintPlan::Placement guide = pages.at(4)->placements.at(0);
    EXPECT_EQ(plan->drawingOf(guide), guidePrintIn(*plan));
    EXPECT_EQ(plan->getPrintable(guide.part), nullptr);
}

TEST(TemplatePrintPlan, TooManyTilesAreRefused)
{
    // A nose cone 3 km long: 8.5 million points down the page, more than 10000 Letter pages.
    const std::unique_ptr<OpenRocketDocument> design =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    design->getRocket().getStage(0)->addChild(
        std::make_unique<QtRocket::NoseCone>(QtRocket::TransitionShape::OGIVE, 3000.0, 0.02));
    const Result<TemplatePrintPlan> plan =
        TemplatePrintPlan::create(design->getRocket(), only(PrintableKind::NOSE_CONE_TEMPLATE),
                                  PrintSettings(PaperSize::LETTER));
    ASSERT_FALSE(plan.has_value());
    EXPECT_EQ(plan.error().code, QtRocket::ErrorCode::INVALID_ARGUMENT);
}

TEST(TemplatePrintPlan, APartToTileWithoutAreaGetsNoPage)
{
    // A nose cone 800 km wide: its width, (int) of more than Integer.MAX_VALUE points plus 4,
    // wraps below 0 while it is taller than the page; Java's raster of it throws.
    const std::unique_ptr<OpenRocketDocument> design =
        QtRocket::OpenRocketDocumentFactory::createNewRocket();
    design->getRocket().getStage(0)->addChild(
        std::make_unique<QtRocket::NoseCone>(QtRocket::TransitionShape::CONICAL, 1.0, 4.0e5));
    const std::unique_ptr<TemplatePrintPlan> plan =
        letterPlan(design->getRocket(), only(PrintableKind::NOSE_CONE_TEMPLATE));
    ASSERT_NE(plan, nullptr);
    ASSERT_EQ(plan->getParts().size(), 2U);
    EXPECT_LT(plan->getParts().at(0).width, 0);
    EXPECT_EQ(planLines(*plan), (std::vector<std::string>{"[NOSE_CONE_TEMPLATE]", "[PAGE_FIT]",
                                                          "PAGE_FIT", "  RULE 21,21"}));
}

// The report pages of the plan (Milestone 8 run 2): create() of ReportInputs puts the design
// report's, the Monte Carlo report's and the parts detail's pages into their sections, in
// PrintController's order, before the templates' pages, which stay what create() of the rocket
// alone gives.

using QtRocket::DesignReport;
using QtRocket::DesignReportFigure;
using QtRocket::InMemoryPreferences;
using QtRocket::MonteCarloReportCharts;
using QtRocket::MonteCarloReportData;
using QtRocket::MonteCarloReportModel;
using QtRocket::PageSize;
using QtRocket::PartsDetail;
using QtRocket::ReportInputs;
using QtRocket::Simulation;
using QtRocket::Test::bundledReportMeasurer;
using QtRocket::Test::designReportTextsOf;
using QtRocket::Test::editAPart;
using QtRocket::Test::handMadeLandingAt;
using QtRocket::Test::handMadeReportData;
using QtRocket::Test::handMadeResult;
using QtRocket::Test::leavesTheDesignAsItWas;
using QtRocket::Test::removeMotorsOf;
using QtRocket::Test::storesAnOldStatus;

using PlanPages = std::vector<std::vector<PrintItem>>;

// A page is copied where a section's pages grow (MSVC copies an element that is not
// nothrow-movable).
static_assert(std::is_copy_constructible_v<TemplatePrintPlan::Page>);
static_assert(std::is_copy_assignable_v<TemplatePrintPlan::Page>);

/// What the reports of @p document are made from in these tests: the figure turned by
/// @p rotation, @p preferences and the bundled font's widths.
[[nodiscard]] ReportInputs reportInputsOf(const OpenRocketDocument&  document,
                                          const InMemoryPreferences& preferences,
                                          double                     rotation = 0.0)
{
    return ReportInputs{.document       = document,
                        .figureRotation = rotation,
                        .preferences    = preferences,
                        .measurer       = bundledReportMeasurer()};
}

/// The plan of @p selection of @p inputs' design with its reports on @p settings' paper (a
/// failure, and null, when it is refused).
[[nodiscard]] std::unique_ptr<TemplatePrintPlan> reportPlan(
    const ReportInputs& inputs, const PrintSelection& selection,
    const PrintSettings& settings = PrintSettings(PaperSize::LETTER))
{
    Result<TemplatePrintPlan> plan = TemplatePrintPlan::create(inputs, selection, settings);
    if (!plan)
    {
        ADD_FAILURE() << plan.error().message;
        return nullptr;
    }
    return std::make_unique<TemplatePrintPlan>(std::move(*plan));
}

/// The first text of @p items; "(no text)" without one.
[[nodiscard]] std::string firstTextOf(const std::vector<PrintItem>& items)
{
    for (const PrintItem& item : items)
    {
        if (item.kind() == PrintItem::Kind::TEXT)
        {
            return std::string(item.textString());
        }
    }
    return "(no text)";
}

/// The plan as planLines() gives it, but each report page as "REPORT <its first text>".
[[nodiscard]] std::vector<std::string> reportPlanLines(const TemplatePrintPlan& plan)
{
    std::vector<std::string> lines;
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        lines.push_back(std::format("[{}]", section.item.has_value()
                                                ? QtRocket::printableKindName(*section.item)
                                                : std::string_view("PAGE_FIT")));
        for (const TemplatePrintPlan::Page& page : section.pages)
        {
            if (page.kind == PageKind::REPORT)
            {
                lines.push_back("REPORT " + firstTextOf(page.items));
                continue;
            }
            lines.emplace_back(pageKindText(page.kind));
            for (const TemplatePrintPlan::Placement& placement : page.placements)
            {
                lines.push_back("  " + placementText(plan, placement));
            }
        }
    }
    return lines;
}

/// The pages of the section of @p item in @p plan (none, with a failure, without the section).
[[nodiscard]] std::vector<TemplatePrintPlan::Page> pagesOfItem(const TemplatePrintPlan& plan,
                                                               PrintableKind            item)
{
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        if (section.item == item)
        {
            return section.pages;
        }
    }
    ADD_FAILURE() << "no section " << QtRocket::printableKindName(item);
    return {};
}

/// The items of the pages of the section of @p item in @p plan.
[[nodiscard]] PlanPages itemsOfItem(const TemplatePrintPlan& plan, PrintableKind item)
{
    PlanPages pages;
    for (const TemplatePrintPlan::Page& page : pagesOfItem(plan, item))
    {
        pages.push_back(page.items);
    }
    return pages;
}

/// @p pages as a vector of their own.
[[nodiscard]] PlanPages pagesOf(std::span<const std::vector<PrintItem>> pages)
{
    return {pages.begin(), pages.end()};
}

/// How many of the pages of @p plan are report pages that come after a page that is none, are
/// without items or have a placement: what no plan has.
[[nodiscard]] std::size_t misplacedReportPages(const TemplatePrintPlan& plan)
{
    std::size_t misplaced = 0;
    bool        templates = false;
    for (const TemplatePrintPlan::Page* const page : plan.getPages())
    {
        if (page->kind != PageKind::REPORT)
        {
            templates = true;
            misplaced += page->items.empty() ? 0U : 1U;
        }
        else if (templates || page->items.empty() || !page->placements.empty())
        {
            ++misplaced;
        }
    }
    return misplaced;
}

/// How many pages of @p plan are report pages.
[[nodiscard]] std::size_t reportPageCount(const TemplatePrintPlan& plan)
{
    std::size_t count = 0;
    for (const TemplatePrintPlan::Page* const page : plan.getPages())
    {
        count += page->kind == PageKind::REPORT ? 1U : 0U;
    }
    return count;
}

/// The FIGURE items of @p pages.
[[nodiscard]] std::vector<PrintItem> figureItemsIn(const PlanPages& pages)
{
    std::vector<PrintItem> figures;
    for (const std::vector<PrintItem>& page : pages)
    {
        for (const PrintItem& item : page)
        {
            if (item.kind() == PrintItem::Kind::FIGURE)
            {
                figures.push_back(item);
            }
        }
    }
    return figures;
}

/// The names of the template items whose sections' pages are not the same in @p a and @p b.
[[nodiscard]] std::vector<std::string> templateItemsWithOtherPages(const TemplatePrintPlan& a,
                                                                   const TemplatePrintPlan& b)
{
    std::vector<std::string> different;
    for (const PrintableKind item :
         {PrintableKind::NOSE_CONE_TEMPLATE, PrintableKind::TRANSITION_TEMPLATE,
          PrintableKind::CENTERING_RING_TEMPLATE, PrintableKind::FIN_TEMPLATE,
          PrintableKind::FIN_MARKING_GUIDE})
    {
        if (pagesOfItem(a, item) != pagesOfItem(b, item))
        {
            different.emplace_back(QtRocket::printableKindName(item));
        }
    }
    return different;
}

/// Every template of @p rocket with the design report and the parts detail of the stage 0.
[[nodiscard]] PrintSelection everyTemplateAndBothReports(const Rocket& rocket)
{
    PrintSelection selection = everyTemplate(rocket);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    return selection;
}

/// The texts of the design report in the plan of @p inputs; none after a failure of the current
/// test.
[[nodiscard]] std::vector<std::string> designReportTextsIn(const ReportInputs& inputs)
{
    const std::unique_ptr<TemplatePrintPlan> plan =
        reportPlan(inputs, only(PrintableKind::DESIGN_REPORT));
    if (plan == nullptr)
    {
        return {};
    }
    return designReportTextsOf(itemsOfItem(*plan, PrintableKind::DESIGN_REPORT));
}

/// The names of the simulations of @p document that cannot run. Asks every simulation for its
/// status, which stores it.
[[nodiscard]] std::vector<std::string> simulationsThatCannotRun(const OpenRocketDocument& document)
{
    std::vector<std::string> names;
    for (const std::shared_ptr<Simulation>& simulation : document.getSimulations())
    {
        if (simulation->getStatus() == Simulation::Status::CANT_RUN)
        {
            names.push_back(simulation->getName());
        }
    }
    return names;
}

TEST(TemplatePrintPlan, TheReportsPagesComeInOrderBeforeTheTemplatesPages)
{
    // "ARC payload rocket" on Letter: the design report's page and the parts detail's, then the
    // pages of ThePartsThatFitShareThePagesWrittenLast.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("ARC payload rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan = reportPlan(
        reportInputsOf(*design, preferences), everyTemplateAndBothReports(design->getRocket()));
    ASSERT_NE(plan, nullptr);
    const std::vector<std::string> expected{
        "[DESIGN_REPORT]",
        "REPORT Rocket Design",
        "[PARTS_DETAIL]",
        "REPORT Parts Detail",
        "[NOSE_CONE_TEMPLATE]",
        "[TRANSITION_TEMPLATE]",
        "[CENTERING_RING_TEMPLATE]",
        "[FIN_TEMPLATE]",
        "[FIN_MARKING_GUIDE]",
        "ONE_PAGE",
        "  FIN_MARKING_GUIDE 0,0",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  FIN_SET Trapezoidal fin set #1 21,21",
        "  FIN_SET Trapezoidal fin set #2 256,21",
        "  FIN_SET Trapezoidal fin set #3 21,221",
        "  RULE 256,221",
        "  CENTERING_RING Centering ring 21,439",
        "  CENTERING_RING Centering ring 198,439",
        "PAGE_FIT",
        "  NOSE_CONE Nose cone 21,21",
    };
    EXPECT_EQ(reportPlanLines(*plan), expected);
    EXPECT_EQ(plan->getPageCount(), 5U);
    EXPECT_EQ(reportPageCount(*plan), 2U);
    // A report's page has its items and no placement, and none comes after a template's page:
    // what follows a report starts on a new page, and no page between is empty.
    EXPECT_EQ(misplacedReportPages(*plan), 0U);
}

TEST(TemplatePrintPlan, TheTemplatesPagesAreTheSameWithTheReports)
{
    // The plan of the rocket alone has the reports' slots without pages; the plan with the
    // reports has the same parts and, but for the reports' pages, the same pages.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("ARC payload rocket.ork");
    ASSERT_NE(design, nullptr);
    const PrintSelection selection = everyTemplateAndBothReports(design->getRocket());
    const std::unique_ptr<TemplatePrintPlan> templates = letterPlan(design->getRocket(), selection);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> reports =
        reportPlan(reportInputsOf(*design, preferences), selection);
    ASSERT_NE(templates, nullptr);
    ASSERT_NE(reports, nullptr);

    EXPECT_EQ(reportPageCount(*templates), 0U);
    EXPECT_EQ(misplacedReportPages(*templates), 0U);
    EXPECT_FALSE(templates->designReportFigure().has_value());
    EXPECT_EQ(pagesOfItem(*templates, PrintableKind::DESIGN_REPORT).size(), 0U);
    EXPECT_EQ(pagesOfItem(*templates, PrintableKind::PARTS_DETAIL).size(), 0U);
    EXPECT_EQ(templates->getPageCount(), 3U);

    EXPECT_EQ(reports->getPageSize(), templates->getPageSize());
    EXPECT_EQ(reports->getParts().size(), templates->getParts().size());
    EXPECT_EQ(reports->addsRule(), templates->addsRule());
    ASSERT_EQ(reports->getSections().size(), templates->getSections().size());
    EXPECT_EQ(templateItemsWithOtherPages(*reports, *templates), std::vector<std::string>{});
    EXPECT_EQ(reports->getSections().back().pages, templates->getSections().back().pages);
}

TEST(TemplatePrintPlan, TheDesignReportAloneIsDesignReportsPages)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences                preferences;
    const double                             rotation = 0.5;
    const std::unique_ptr<TemplatePrintPlan> plan     = reportPlan(
        reportInputsOf(*design, preferences, rotation), only(PrintableKind::DESIGN_REPORT));
    ASSERT_NE(plan, nullptr);

    const Result<DesignReport> report =
        DesignReport::create(*design, QtRocket::paperPageSize(PaperSize::LETTER), rotation,
                             preferences, bundledReportMeasurer());
    ASSERT_TRUE(report.has_value()) << report.error().message;
    ASSERT_EQ(report->pages().size(), 2U);

    // The report's section, its second page beginning with a configuration's heading, and the
    // page-fit pages' section, which has none.
    EXPECT_EQ(reportPlanLines(*plan),
              (std::vector<std::string>{"[DESIGN_REPORT]", "REPORT Rocket Design", "REPORT C6-3",
                                        "[PAGE_FIT]"}));
    const PlanPages pages = itemsOfItem(*plan, PrintableKind::DESIGN_REPORT);
    EXPECT_EQ(pages, pagesOf(report->pages()));
    EXPECT_EQ(plan->getPageCount(), 2U);
    EXPECT_EQ(misplacedReportPages(*plan), 0U);
    EXPECT_TRUE(plan->getParts().empty());
    EXPECT_FALSE(plan->addsRule());

    // The figure the FIGURE item refers to, turned as the inputs say.
    const std::optional<DesignReportFigure>& figure = plan->designReportFigure();
    ASSERT_TRUE(figure.has_value());
    EXPECT_EQ(figure.value_or(report->figure()).rotation(), rotation);
    EXPECT_EQ(figure.value_or(report->figure()).bounds(), report->figure().bounds());
    EXPECT_EQ(figure.value_or(report->figure()).scale(), report->figure().scale());
    const std::vector<PrintItem> figures = figureItemsIn(pages);
    ASSERT_EQ(figures.size(), 1U);
    EXPECT_EQ(figures.front().reference(), DesignReport::kFigureReference);
    EXPECT_EQ(figures.front().bounds(), report->figure().bounds());
    EXPECT_EQ(figureItemsIn({pages.front()}).size(), 1U);
}

/// Success when the plan of every template and both reports of the example @p file, edited after
/// it was loaded, fires no change event and leaves the design as it was, the statuses its
/// simulations have stored among it (leavesTheDesignAsItWas()).
[[nodiscard]] ::testing::AssertionResult aPlanChangesNothingOf(std::string_view file)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample(file);
    if (design == nullptr)
    {
        return ::testing::AssertionFailure() << file << " does not load";
    }
    OpenRocketDocument& document = *design;
    editAPart(document);
    const InMemoryPreferences        preferences;
    const PrintSelection             selection = everyTemplateAndBothReports(document.getRocket());
    const ::testing::AssertionResult unchanged = leavesTheDesignAsItWas(document, [&] {
        return TemplatePrintPlan::create(reportInputsOf(document, preferences), selection,
                                         PrintSettings(PaperSize::LETTER));
    });
    if (unchanged && !storesAnOldStatus(document))
    {
        return ::testing::AssertionFailure() << file << " stores no status a plan could renew";
    }
    return unchanged;
}

// The reports' and the templates' models read the design: no change event, the active stages, the
// modification ids and the simulations' stored statuses as they were (OpenRocket's design report
// leaves the simulations out of date and the active stages reset, DesignReport.h).
TEST(TemplatePrintPlan, ThePlanOfTheReportsChangesNothingOfTheDesign)
{
    EXPECT_TRUE(aPlanChangesNothingOf("A simple model rocket.ork"));
    EXPECT_TRUE(aPlanChangesNothingOf("Three stage low power rocket.ork"));
}

// "Update simulation data" (ReportInputs::simulationsUpdated) reaches the design report:
// "A simple model rocket", whose first simulation flew before its configuration lost its motors.
// OpenRocket (a probe over its DesignReport) prints "Altitude 50.6 m" for that configuration
// without the update, and no flight data with it.
TEST(TemplatePrintPlan, AnUpdatedDesignReportLeavesOutASimulationThatCannotRun)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    removeMotorsOf(design->getRocket(), design->getSimulation(0)->getId());
    // What "Update simulation data" asks each simulation first.
    ASSERT_EQ(simulationsThatCannotRun(*design), std::vector<std::string>{"Simulation 1"});
    const InMemoryPreferences preferences;
    ReportInputs              inputs = reportInputsOf(*design, preferences);

    const std::vector<std::string> before = designReportTextsIn(inputs);
    EXPECT_EQ(std::ranges::count(before, "No motors"), 1);
    EXPECT_EQ(std::ranges::count(before, "50.6 m"), 1);

    inputs.simulationsUpdated              = true;
    const std::vector<std::string> updated = designReportTextsIn(inputs);
    EXPECT_EQ(std::ranges::count(updated, "No motors"), 1);
    EXPECT_EQ(std::ranges::count(updated, "50.6 m"), 0);
    // The other configurations' flight data stays.
    EXPECT_EQ(std::ranges::count(updated, "Altitude"), std::ranges::count(before, "Altitude") - 1);
    EXPECT_GT(std::ranges::count(updated, "Altitude"), 0);
}

TEST(TemplatePrintPlan, TheReportsAreLaidOutOnThePlansPage)
{
    // A4 turned: the plan's page is the settings' paper in its orientation, the reports' too.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    PrintSettings settings(PaperSize::A4);
    settings.setPaperOrientation(QtRocket::PaperOrientation::LANDSCAPE);
    const PageSize page{.width = 842.0F, .height = 595.0F, .rotation = 90};
    ASSERT_EQ(settings.getPageSize(), page);
    PrintSelection selection = only(PrintableKind::DESIGN_REPORT);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan =
        reportPlan(reportInputsOf(*design, preferences), selection, settings);
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(plan->getPageSize(), page);

    const Result<DesignReport> report =
        DesignReport::create(*design, page, 0.0, preferences, bundledReportMeasurer());
    const Result<PartsDetail> detail =
        PartsDetail::create(design->getRocket(), {0}, page, bundledReportMeasurer());
    ASSERT_TRUE(report.has_value()) << report.error().message;
    ASSERT_TRUE(detail.has_value()) << detail.error().message;
    EXPECT_EQ(itemsOfItem(*plan, PrintableKind::DESIGN_REPORT), pagesOf(report->pages()));
    EXPECT_EQ(itemsOfItem(*plan, PrintableKind::PARTS_DETAIL), pagesOf(detail->pages()));
    // Not what Letter gives.
    const Result<PartsDetail> letter =
        PartsDetail::create(design->getRocket(), {0}, QtRocket::paperPageSize(PaperSize::LETTER),
                            bundledReportMeasurer());
    ASSERT_TRUE(letter.has_value()) << letter.error().message;
    EXPECT_NE(itemsOfItem(*plan, PrintableKind::PARTS_DETAIL), pagesOf(letter->pages()));
}

TEST(TemplatePrintPlan, TheStagesReachThePartsDetail)
{
    // "Three stage low power rocket": the parts detail of the second stage alone.
    const std::unique_ptr<OpenRocketDocument> design =
        loadExample("Three stage low power rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    const ReportInputs        inputs = reportInputsOf(*design, preferences);
    const PageSize            letter = QtRocket::paperPageSize(PaperSize::LETTER);
    PrintSelection            second;
    second.add(1, PrintableKind::PARTS_DETAIL);
    const std::unique_ptr<TemplatePrintPlan> plan = reportPlan(inputs, second);
    ASSERT_NE(plan, nullptr);

    const Result<PartsDetail> ofSecond =
        PartsDetail::create(design->getRocket(), {1}, letter, bundledReportMeasurer());
    const Result<PartsDetail> ofAll =
        PartsDetail::create(design->getRocket(), {0, 1, 2}, letter, bundledReportMeasurer());
    ASSERT_TRUE(ofSecond.has_value()) << ofSecond.error().message;
    ASSERT_TRUE(ofAll.has_value()) << ofAll.error().message;
    ASSERT_NE(pagesOf(ofSecond->pages()), pagesOf(ofAll->pages()));
    EXPECT_EQ(itemsOfItem(*plan, PrintableKind::PARTS_DETAIL), pagesOf(ofSecond->pages()));
    EXPECT_FALSE(plan->designReportFigure().has_value());

    // Every stage ticked.
    PrintSelection all;
    all.add(0, PrintableKind::PARTS_DETAIL);
    all.add(2, PrintableKind::PARTS_DETAIL);
    all.add(1, PrintableKind::PARTS_DETAIL);
    const std::unique_ptr<TemplatePrintPlan> planOfAll = reportPlan(inputs, all);
    ASSERT_NE(planOfAll, nullptr);
    EXPECT_EQ(itemsOfItem(*planOfAll, PrintableKind::PARTS_DETAIL), pagesOf(ofAll->pages()));

    // The item without a stage: the title alone.
    const std::unique_ptr<TemplatePrintPlan> planOfNone =
        reportPlan(inputs, only(PrintableKind::PARTS_DETAIL));
    ASSERT_NE(planOfNone, nullptr);
    EXPECT_EQ(reportPlanLines(*planOfNone),
              (std::vector<std::string>{"[PARTS_DETAIL]", "REPORT Parts Detail", "[PAGE_FIT]"}));
    const PlanPages none = itemsOfItem(*planOfNone, PrintableKind::PARTS_DETAIL);
    ASSERT_EQ(none.size(), 1U);
    EXPECT_EQ(none.front().size(), 1U);
}

TEST(TemplatePrintPlan, TheReportsTextsReachTheReports)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ReportInputs              inputs      = reportInputsOf(*design, preferences);
    inputs.designReportTexts.rocketDesign = "Der Entwurf";
    inputs.partsDetailTexts.partsDetail   = "Die Teile";
    PrintSelection selection              = only(PrintableKind::DESIGN_REPORT);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    const std::unique_ptr<TemplatePrintPlan> plan = reportPlan(inputs, selection);
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(reportPlanLines(*plan),
              (std::vector<std::string>{"[DESIGN_REPORT]", "REPORT Der Entwurf", "REPORT C6-3",
                                        "[PARTS_DETAIL]", "REPORT Die Teile", "[PAGE_FIT]"}));
}

/// The data of a Monte Carlo report of one analysis: two landings of the sustainer.
[[nodiscard]] MonteCarloReportData oneAnalysis()
{
    return handMadeReportData(
        handMadeResult(handMadeLandingAt(-3.0, 0.0, 120.0), {handMadeLandingAt(0.0, 100.0, 110.0),
                                                             handMadeLandingAt(0.0, 300.0, 130.0)}),
        "Wind survey");
}

/// The references of the CHART items of @p pages, in their order.
[[nodiscard]] std::vector<int> chartReferencesIn(const PlanPages& pages)
{
    std::vector<int> references;
    for (const std::vector<PrintItem>& page : pages)
    {
        for (const PrintItem& item : page)
        {
            if (item.kind() == PrintItem::Kind::CHART)
            {
                references.push_back(item.reference());
            }
        }
    }
    return references;
}

TEST(TemplatePrintPlan, TheThreeReportsComeInPrintControllersOrder)
{
    // The design report, the Monte Carlo report, the parts detail (PrintController's cases 1, 2
    // and 3), whatever the order they were chosen in, then the templates.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("ARC payload rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ReportInputs              inputs = reportInputsOf(*design, preferences);
    inputs.monteCarloReportData      = oneAnalysis();
    PrintSelection selection         = only(PrintableKind::FIN_MARKING_GUIDE);
    selection.add(0, PrintableKind::PARTS_DETAIL);
    selection.add(std::nullopt, PrintableKind::MONTE_CARLO_REPORT);
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    const std::unique_ptr<TemplatePrintPlan> plan = reportPlan(inputs, selection);
    ASSERT_NE(plan, nullptr);
    // The analysis' overview, its landing section, the metrics' table and the charts of the one
    // metric.
    const std::vector<std::string> expected{
        "[DESIGN_REPORT]",
        "REPORT Rocket Design",
        "[MONTE_CARLO_REPORT]",
        "REPORT Monte Carlo analysis report",
        "REPORT Landing dispersion - Sustainer",
        "REPORT Flight metrics - Sustainer",
        "REPORT (no text)",
        "[PARTS_DETAIL]",
        "REPORT Parts Detail",
        "[FIN_MARKING_GUIDE]",
        "ONE_PAGE",
        "  FIN_MARKING_GUIDE 0,0",
        "[PAGE_FIT]",
        "PAGE_FIT",
        "  RULE 21,21",
    };
    EXPECT_EQ(reportPlanLines(*plan), expected);
    EXPECT_EQ(reportPageCount(*plan), 6U);
    EXPECT_EQ(misplacedReportPages(*plan), 0U);

    // The plan of the rocket alone keeps the item's slot, without pages or charts.
    const std::unique_ptr<TemplatePrintPlan> templates = letterPlan(design->getRocket(), selection);
    ASSERT_NE(templates, nullptr);
    EXPECT_EQ(pagesOfItem(*templates, PrintableKind::MONTE_CARLO_REPORT).size(), 0U);
    EXPECT_TRUE(templates->monteCarloCharts().empty());
}

TEST(TemplatePrintPlan, TheMonteCarloReportsPagesAreTheModels)
{
    // On A4 turned, where the charts are smaller: the plan's page is the model's.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ReportInputs              inputs = reportInputsOf(*design, preferences);
    inputs.monteCarloReportData      = oneAnalysis();
    PrintSettings settings(PaperSize::A4);
    settings.setPaperOrientation(QtRocket::PaperOrientation::LANDSCAPE);
    const std::unique_ptr<TemplatePrintPlan> plan =
        reportPlan(inputs, only(PrintableKind::MONTE_CARLO_REPORT), settings);
    ASSERT_NE(plan, nullptr);
    const Result<MonteCarloReportModel> model = MonteCarloReportModel::create(
        inputs.monteCarloReportData, settings.getPageSize(), bundledReportMeasurer());
    ASSERT_TRUE(model.has_value()) << model.error().message;
    const PlanPages pages = itemsOfItem(*plan, PrintableKind::MONTE_CARLO_REPORT);
    EXPECT_EQ(pages, pagesOf(model->pages()));
    EXPECT_EQ(plan->getPageCount(), pages.size());
    EXPECT_FALSE(plan->designReportFigure().has_value());

    // A CHART item's reference is an index into monteCarloCharts(): the model's charts, each
    // once, in the pages' order.
    const std::vector<MonteCarloReportCharts::Chart>& charts = plan->monteCarloCharts();
    ASSERT_EQ(charts.size(), model->charts().size());
    EXPECT_EQ(chartReferencesIn(pages), (std::vector<int>{0, 1, 2}));
    for (std::size_t i = 0; i < charts.size(); ++i)
    {
        EXPECT_EQ(charts[i].chart(), model->charts()[i]) << i;
    }
    EXPECT_EQ(charts.front().title(), "Monte Carlo landing dispersion - Wind survey");
}

TEST(TemplatePrintPlan, WithoutAnAnalysisTheMonteCarloReportSaysSo)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences                preferences;
    const std::unique_ptr<TemplatePrintPlan> plan =
        reportPlan(reportInputsOf(*design, preferences), only(PrintableKind::MONTE_CARLO_REPORT));
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(reportPlanLines(*plan),
              (std::vector<std::string>{"[MONTE_CARLO_REPORT]",
                                        "REPORT Monte Carlo analysis report", "[PAGE_FIT]"}));
    const PlanPages pages = itemsOfItem(*plan, PrintableKind::MONTE_CARLO_REPORT);
    ASSERT_EQ(pages.size(), 1U);
    // The title and the sentence that there are no results, in as many lines as it takes.
    EXPECT_GE(pages.front().size(), 2U);
    EXPECT_EQ(chartReferencesIn(pages), std::vector<int>{});
    EXPECT_TRUE(plan->monteCarloCharts().empty());
}

TEST(TemplatePrintPlan, TheMonteCarloReportsTextsReachItAndItsCharts)
{
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ReportInputs              inputs               = reportInputsOf(*design, preferences);
    inputs.monteCarloReportData                    = oneAnalysis();
    inputs.monteCarloReportTexts.title             = "Der Bericht";
    inputs.monteCarloReportChartTexts.landingTitle = "Landungen: %1";
    const std::unique_ptr<TemplatePrintPlan> plan =
        reportPlan(inputs, only(PrintableKind::MONTE_CARLO_REPORT));
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(firstTextOf(itemsOfItem(*plan, PrintableKind::MONTE_CARLO_REPORT).front()),
              "Der Bericht");
    ASSERT_FALSE(plan->monteCarloCharts().empty());
    EXPECT_EQ(plan->monteCarloCharts().front().title(), "Landungen: Wind survey");
}

TEST(TemplatePrintPlan, AnEntryWithoutAResultIsRefused)
{
    // The Monte Carlo report's error is the plan's, but only when the report is chosen.
    const std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    const InMemoryPreferences preferences;
    ReportInputs              inputs        = reportInputsOf(*design, preferences);
    inputs.monteCarloReportData             = handMadeReportData(nullptr, "Never analysed");
    const Result<TemplatePrintPlan> refused = TemplatePrintPlan::create(
        inputs, only(PrintableKind::MONTE_CARLO_REPORT), PrintSettings(PaperSize::LETTER));
    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error().code, QtRocket::ErrorCode::INVALID_ARGUMENT);
    EXPECT_NE(refused.error().message.find("Never analysed"), std::string::npos);
    EXPECT_NE(reportPlan(inputs, only(PrintableKind::DESIGN_REPORT)), nullptr);
}

}  // namespace
