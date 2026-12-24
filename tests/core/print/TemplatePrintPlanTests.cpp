#include "QtRocket/print/TemplatePrintPlan.h"

#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/figure/IntRectangle.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/print/FinMarkingGuide.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableComponent.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/Rule.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/Error.h"
#include "TestPaths.h"
#include "print/PrintTemplateDesigns.h"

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

}  // namespace
