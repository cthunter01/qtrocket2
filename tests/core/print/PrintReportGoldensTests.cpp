#include "print/PrintReportGoldens.h"

#include <algorithm>
#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"
#include "TestPaths.h"

// printReportPageDifferences(), the comparison the reports' models are held to the golden family
// print-report with, on a page made by hand: it finds every text, line and box whatever the
// items' order, and says what a page's items differ in: a moved text, a wrong width, a missing
// line, a left-over item, a wrong box. And printReportItemsOf(), which makes the items a page
// describes.

namespace
{

using QtRocket::Color;
using QtRocket::ComponentKind;
using QtRocket::FigurePath;
using QtRocket::PrintItem;
using QtRocket::PrintStroke;
using QtRocket::Rectangle2D;
using QtRocket::Test::dataDir;
using QtRocket::Test::kPrintReportPositionTolerance;
using QtRocket::Test::kPrintReportWidthTolerance;
using QtRocket::Test::PrintReportCase;
using QtRocket::Test::printReportDesignPath;
using QtRocket::Test::printReportItemsOf;
using QtRocket::Test::PrintReportPage;
using QtRocket::Test::printReportPageDifferences;
using QtRocket::Test::testDataDir;

using Differences = std::vector<std::string>;

/// A page as the family holds one: a title, two runs of a line, a border drawn twice (as two
/// cells that share a side draw it), another border, the figure and two icons.
[[nodiscard]] PrintReportPage handMadePage()
{
    PrintReportPage page;
    page.texts = {
        {.text   = "Rocket Design",
         .origin = {36.0, 52.0},
         .width  = 88.032,
         .size   = 12.0F,
         .bold   = true,
         .color  = Color::black()},
        {.text   = "Stages: ",
         .origin = {35.0, 276.0},
         .width  = 36.711,
         .size   = 9.0F,
         .bold   = false,
         .color  = Color::black()},
        {.text   = "1",
         .origin = {71.711, 276.0},
         .width  = 5.724,
         .size   = 9.0F,
         .bold   = false,
         .color  = Color::black()},
    };
    page.lines = {
        {.from = {170.75, 361.0}, .to = {170.75, 514.5}, .width = 0.5},
        {.from = {170.75, 361.0}, .to = {170.75, 514.5}, .width = 0.5},
        {.from = {36.0, 380.0}, .to = {170.5, 380.0}, .width = 0.5},
    };
    page.boxes = {
        {.kind        = "figure",
         .bounds      = {.x = 20.0, .y = 78.2, .width = 540.32, .height = 142.0},
         .component   = "",
         .pixelWidth  = 0,
         .pixelHeight = 0},
        {.kind        = "icon",
         .bounds      = {.x = 59.57, .y = 92.0, .width = 30.0, .height = 24.0},
         .component   = "NoseCone",
         .pixelWidth  = 50,
         .pixelHeight = 40},
        {.kind        = "icon",
         .bounds      = {.x = 59.57, .y = 130.0, .width = 30.0, .height = 24.0},
         .component   = "BodyTube",
         .pixelWidth  = 50,
         .pixelHeight = 40},
    };
    return page;
}

/// How many of @p differences start with @p start.
[[nodiscard]] std::ptrdiff_t countStarting(const Differences& differences, std::string_view start)
{
    return std::ranges::count_if(
        differences, [&](const std::string& difference) { return difference.starts_with(start); });
}

/// A black stroke from (@p x1, @p y1) to (@p x2, @p y2), 0.5 points wide.
[[nodiscard]] PrintItem thinLine(double x1, double y1, double x2, double y2)
{
    FigurePath path;
    path.moveTo(x1, y1);
    path.lineTo(x2, y2);
    return PrintItem::stroke(std::move(path), PrintStroke(0.5F), Color::black());
}

/// Whether @p item is a stroke of one segment.
[[nodiscard]] bool isLine(const PrintItem& item)
{
    return item.kind() == PrintItem::Kind::STROKE;
}

TEST(PrintReportGoldens, TheItemsOfAPageAreItsTextsLinesAndBoxes)
{
    const PrintReportPage        page  = handMadePage();
    const std::vector<PrintItem> items = printReportItemsOf(page);
    ASSERT_EQ(items.size(), 9U);

    // The texts: reports' texts with the family's width, in the page's order.
    EXPECT_EQ(items[0], PrintItem::reportText("Rocket Design", {36.0, 52.0}, 12.0F, true,
                                              Color::black(), 88.032F));
    EXPECT_EQ(items[1], PrintItem::reportText("Stages: ", {35.0, 276.0}, 9.0F, false,
                                              Color::black(), 36.711F));
    EXPECT_EQ(items[2].font(), PrintItem::Font::REPORT_SERIF);
    // The lines: black strokes of one segment.
    EXPECT_EQ(items[3], thinLine(170.75, 361.0, 170.75, 514.5));
    EXPECT_EQ(items[4], items[3]);
    EXPECT_EQ(items[5], thinLine(36.0, 380.0, 170.5, 380.0));
    // The boxes: the figure, and each icon of its component's kind.
    EXPECT_EQ(items[6], PrintItem::box(PrintItem::Kind::FIGURE, page.boxes[0].bounds, 0));
    EXPECT_EQ(items[7], PrintItem::icon(page.boxes[1].bounds, ComponentKind::NOSE_CONE));
    EXPECT_EQ(items[8], PrintItem::icon(page.boxes[2].bounds, ComponentKind::BODY_TUBE));
}

TEST(PrintReportGoldens, ABoxOfAnotherKindOrOfNoComponentMakesNoItem)
{
    PrintReportPage page;
    page.boxes = {
        {.kind        = "chart",
         .bounds      = {.x = 36.0, .y = 100.0, .width = 240.0, .height = 180.0},
         .component   = "",
         .pixelWidth  = 0,
         .pixelHeight = 0},
        {.kind        = "icon",
         .bounds      = {.x = 0.0, .y = 0.0, .width = 30.0, .height = 24.0},
         .component   = "NoSuchComponent",
         .pixelWidth  = 50,
         .pixelHeight = 40},
        {.kind        = "photograph",
         .bounds      = {.x = 0.0, .y = 0.0, .width = 30.0, .height = 24.0},
         .component   = "",
         .pixelWidth  = 0,
         .pixelHeight = 0},
    };
    const std::vector<PrintItem> items = printReportItemsOf(page);
    // The chart of the Monte Carlo report's family alone.
    ASSERT_EQ(items.size(), 1U);
    EXPECT_EQ(items.front(), PrintItem::box(PrintItem::Kind::CHART, page.boxes[0].bounds, 0));
    // The two others are missed, each as a box.
    const Differences differences = printReportPageDifferences(page, items);
    EXPECT_EQ(differences.size(), 2U);
    EXPECT_EQ(countStarting(differences, "missing box: "), 2);
}

TEST(PrintReportGoldens, NothingDiffersForTheItemsMadeFromThePage)
{
    const PrintReportPage        page  = handMadePage();
    const std::vector<PrintItem> items = printReportItemsOf(page);
    EXPECT_EQ(printReportPageDifferences(page, items), Differences{});
    // An empty page and no item.
    EXPECT_EQ(printReportPageDifferences(PrintReportPage{}, std::vector<PrintItem>{}),
              Differences{});
}

TEST(PrintReportGoldens, TheOrderOfTheItemsDoesNotCount)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    std::ranges::reverse(items);
    EXPECT_EQ(printReportPageDifferences(page, items), Differences{});
    std::ranges::rotate(items, items.begin() + 4);
    EXPECT_EQ(printReportPageDifferences(page, items), Differences{});
}

TEST(PrintReportGoldens, ALineMayRunTheOtherWayAndABoxOfLinesIsItsSides)
{
    PrintReportPage page;
    page.lines = {
        {.from = {10.0, 10.0}, .to = {50.0, 10.0}, .width = 0.5},
        {.from = {50.0, 10.0}, .to = {50.0, 30.0}, .width = 0.5},
        {.from = {50.0, 30.0}, .to = {10.0, 30.0}, .width = 0.5},
        {.from = {10.0, 30.0}, .to = {10.0, 10.0}, .width = 0.5},
    };
    // Each side drawn from its other end.
    const std::vector<PrintItem> reversed{
        thinLine(50.0, 10.0, 10.0, 10.0),
        thinLine(50.0, 30.0, 50.0, 10.0),
        thinLine(10.0, 30.0, 50.0, 30.0),
        thinLine(10.0, 10.0, 10.0, 30.0),
    };
    EXPECT_EQ(printReportPageDifferences(page, reversed), Differences{});

    // The four sides as one closed stroke, a cell's box.
    FigurePath box;
    box.moveTo(10.0, 10.0);
    box.lineTo(50.0, 10.0);
    box.lineTo(50.0, 30.0);
    box.lineTo(10.0, 30.0);
    box.closePath();
    const std::vector<PrintItem> closed{
        PrintItem::stroke(std::move(box), PrintStroke(0.5F), Color::black())};
    EXPECT_EQ(printReportPageDifferences(page, closed), Differences{});
}

TEST(PrintReportGoldens, AMovedTextIsReported)
{
    PrintReportPage        page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // The title two points lower.
    page.texts[0].origin.y        = 54.0;
    const Differences differences = printReportPageDifferences(page, items);
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "moved text: text \"Rocket Design\" 12 pt bold color 0,0,0 at "
              "(36.000, 54.000) width 88.032, found at (36.000, 52.000) "
              "width 88.032");
}

TEST(PrintReportGoldens, ATextIsWhereItIsWithinTheTolerance)
{
    const PrintReportPage page = handMadePage();
    // Just inside the tolerance on both axes, and just outside on one.
    PrintReportPage inside = page;
    inside.texts[1].origin.x += kPrintReportPositionTolerance * 0.9;
    inside.texts[1].origin.y -= kPrintReportPositionTolerance * 0.9;
    EXPECT_EQ(printReportPageDifferences(page, printReportItemsOf(inside)), Differences{});

    PrintReportPage outside = page;
    outside.texts[1].origin.x += kPrintReportPositionTolerance * 1.5;
    const Differences differences = printReportPageDifferences(page, printReportItemsOf(outside));
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_TRUE(differences.front().starts_with("moved text: text \"Stages: \""))
        << differences.front();
}

TEST(PrintReportGoldens, AWrongWidthIsReported)
{
    const PrintReportPage page = handMadePage();
    // A width within the tolerance is the width.
    PrintReportPage inside = page;
    inside.texts[2].width += kPrintReportWidthTolerance * 0.5;
    EXPECT_EQ(printReportPageDifferences(page, printReportItemsOf(inside)), Differences{});

    // One a hundredth of a point off is not.
    PrintReportPage wider         = page;
    wider.texts[2].width          = 5.734;
    const Differences differences = printReportPageDifferences(page, printReportItemsOf(wider));
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "wrong width: text \"1\" 9 pt color 0,0,0 at (71.711, 276.000) "
              "width 5.724, found at (71.711, 276.000) width 5.734");
}

TEST(PrintReportGoldens, ATextInAnotherStyleIsAnotherText)
{
    const PrintReportPage page = handMadePage();
    // The title in the plain style: the bold one is missing, the plain one left over.
    PrintReportPage plain   = page;
    plain.texts[0].bold     = false;
    Differences differences = printReportPageDifferences(page, printReportItemsOf(plain));
    ASSERT_EQ(differences.size(), 2U);
    EXPECT_TRUE(differences[0].starts_with("missing text: text \"Rocket Design\" 12 pt bold"))
        << differences[0];
    EXPECT_TRUE(differences[1].starts_with("left-over item: text \"Rocket Design\" 12 pt color"))
        << differences[1];

    // Another size, another colour, another text: the same.
    PrintReportPage smaller = page;
    smaller.texts[0].size   = 9.0F;
    EXPECT_EQ(printReportPageDifferences(page, printReportItemsOf(smaller)).size(), 2U);
    PrintReportPage red = page;
    red.texts[0].color  = Color::darkRed();
    EXPECT_EQ(printReportPageDifferences(page, printReportItemsOf(red)).size(), 2U);
    PrintReportPage other = page;
    other.texts[0].text   = "Rocket design";
    differences           = printReportPageDifferences(page, printReportItemsOf(other));
    EXPECT_EQ(countStarting(differences, "missing text: "), 1);
    EXPECT_EQ(countStarting(differences, "left-over item: "), 1);
}

TEST(PrintReportGoldens, AMissingLineIsReported)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // Without the horizontal border.
    std::erase(items, thinLine(36.0, 380.0, 170.5, 380.0));
    Differences differences = printReportPageDifferences(page, items);
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "missing line: line (36.000, 380.000) to (170.500, 380.000) width 0.500");

    // A border the page has twice needs two items: one alone leaves the other missing.
    items = printReportItemsOf(page);
    items.erase(std::ranges::find_if(items, isLine));
    differences = printReportPageDifferences(page, items);
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "missing line: line (170.750, 361.000) to (170.750, 514.500) width 0.500");
}

TEST(PrintReportGoldens, ALineOfAnotherWidthOrPlaceIsAnotherLine)
{
    PrintReportPage page;
    page.lines = {{.from = {10.0, 10.0}, .to = {50.0, 10.0}, .width = 0.5}};

    FigurePath path;
    path.moveTo(10.0, 10.0);
    path.lineTo(50.0, 10.0);
    const std::vector<PrintItem> thick{PrintItem::stroke(path, PrintStroke(1.0F), Color::black())};
    Differences                  differences = printReportPageDifferences(page, thick);
    ASSERT_EQ(differences.size(), 2U);
    EXPECT_EQ(differences[0],
              "missing line: line (10.000, 10.000) to (50.000, 10.000) width 0.500");
    EXPECT_EQ(differences[1],
              "left-over item: line (10.000, 10.000) to (50.000, 10.000) width 1.000");

    const std::vector<PrintItem> shorter{thinLine(10.0, 10.0, 49.9, 10.0)};
    differences = printReportPageDifferences(page, shorter);
    EXPECT_EQ(countStarting(differences, "missing line: "), 1);
    EXPECT_EQ(countStarting(differences, "left-over item: line "), 1);

    // Within the tolerance at both ends it is the line.
    const std::vector<PrintItem> close{thinLine(10.04, 9.96, 50.04, 10.04)};
    EXPECT_EQ(printReportPageDifferences(page, close), Differences{});

    // A border is black: the same stroke in another colour is no line of a report.
    const std::vector<PrintItem> red{PrintItem::stroke(path, PrintStroke(0.5F), Color::darkRed())};
    differences = printReportPageDifferences(page, red);
    EXPECT_EQ(countStarting(differences, "missing line: "), 1);
    EXPECT_EQ(countStarting(differences, "left-over item: "), 1);
}

TEST(PrintReportGoldens, ALeftOverItemIsReported)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // A text, a line and an icon the page does not have.
    items.push_back(
        PrintItem::reportText("Total:", {180.0, 500.0}, 9.0F, false, Color::black(), 26.5F));
    items.push_back(thinLine(1.0, 2.0, 3.0, 4.0));
    items.push_back(PrintItem::icon({.x = 59.57, .y = 170.0, .width = 30.0, .height = 24.0},
                                    ComponentKind::PARACHUTE));
    const Differences differences = printReportPageDifferences(page, items);
    EXPECT_EQ(differences,
              (Differences{
                  "left-over item: text \"Total:\" 9 pt color 0,0,0 at (180.000, 500.000) width "
                  "26.500",
                  "left-over item: line (1.000, 2.000) to (3.000, 4.000) width 0.500",
                  "left-over item: icon Parachute at (59.570, 170.000) size 30.000 x 24.000",
              }));
}

TEST(PrintReportGoldens, AnItemThatIsNoneOfAReportIsLeftOver)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // A filled shape, a curve, a text in the templates' font and a turned text of a report.
    FigurePath square;
    square.moveTo(0.0, 0.0);
    square.lineTo(5.0, 0.0);
    square.lineTo(5.0, 5.0);
    square.closePath();
    FigurePath curve;
    curve.moveTo(0.0, 0.0);
    curve.quadTo(5.0, 5.0, 10.0, 0.0);
    const std::vector<PrintItem> others{
        PrintItem::fill(square, Color::black()),
        PrintItem::stroke(curve, PrintStroke(0.5F), Color::black()),
        PrintItem::verbatimText("Rocket Design", {36.0, 52.0}, 12.0F, Color::black()),
        PrintItem::reportText("Stages: ", {35.0, 276.0}, 9.0F, false, Color::black(), 36.711F)
            .rotated(1.0),
    };
    items.insert(items.end(), others.begin(), others.end());
    const Differences differences = printReportPageDifferences(page, items);
    ASSERT_EQ(differences.size(), others.size());
    for (std::size_t i = 0; i < others.size(); ++i)
    {
        // Each as PrintItem prints it.
        std::ostringstream printed;
        printed << others[i];
        EXPECT_EQ(differences[i], "left-over item: " + printed.str());
    }
}

TEST(PrintReportGoldens, AWrongBoxIsReported)
{
    const PrintReportPage page = handMadePage();
    // The figure a point higher than the page's.
    PrintReportPage taller        = page;
    taller.boxes[0].bounds.height = 143.0;
    Differences differences       = printReportPageDifferences(page, printReportItemsOf(taller));
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "wrong box: figure at (20.000, 78.200) size 540.320 x 142.000, found at (20.000, "
              "78.200) size 540.320 x 143.000");

    // An icon moved: the page's is reported with where the nearest of its component is.
    PrintReportPage moved   = page;
    moved.boxes[1].bounds.x = 61.0;
    differences             = printReportPageDifferences(page, printReportItemsOf(moved));
    ASSERT_EQ(differences.size(), 1U);
    EXPECT_EQ(differences.front(),
              "wrong box: icon NoseCone at (59.570, 92.000) size 30.000 x 24.000, found at "
              "(61.000, 92.000) size 30.000 x 24.000");

    // Within the tolerance on every side it is the box.
    PrintReportPage close = page;
    close.boxes[0].bounds.x += 0.04;
    close.boxes[0].bounds.width -= 0.08;
    EXPECT_EQ(printReportPageDifferences(page, printReportItemsOf(close)), Differences{});
}

TEST(PrintReportGoldens, AnIconOfAnotherComponentOrABoxOfAnotherKindIsAnotherBox)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // The nose cone's icon as a transition's, where it was.
    items[7]                = PrintItem::icon(page.boxes[1].bounds, ComponentKind::TRANSITION);
    Differences differences = printReportPageDifferences(page, items);
    EXPECT_EQ(differences,
              (Differences{
                  "missing box: icon NoseCone at (59.570, 92.000) size 30.000 x 24.000",
                  "left-over item: icon Transition at (59.570, 92.000) size 30.000 x 24.000",
              }));

    // The figure as a chart.
    items       = printReportItemsOf(page);
    items[6]    = PrintItem::box(PrintItem::Kind::CHART, page.boxes[0].bounds, 0);
    differences = printReportPageDifferences(page, items);
    EXPECT_EQ(differences, (Differences{
                               "missing box: figure at (20.000, 78.200) size 540.320 x 142.000",
                               "left-over item: chart at (20.000, 78.200) size 540.320 x 142.000",
                           }));
}

TEST(PrintReportGoldens, EveryDifferenceOfAPageIsReportedAtOnce)
{
    const PrintReportPage  page  = handMadePage();
    std::vector<PrintItem> items = printReportItemsOf(page);
    // The title moved, the "1" wider, a border gone, the figure wrong, a line too many: the
    // texts' differences first, then the lines', then the boxes'.
    items[0] =
        PrintItem::reportText("Rocket Design", {36.0, 61.0}, 12.0F, true, Color::black(), 88.032F);
    items[2] = PrintItem::reportText("1", {71.711, 276.0}, 9.0F, false, Color::black(), 6.0F);
    items[5] = thinLine(1.0, 2.0, 3.0, 4.0);
    items[6] = PrintItem::box(PrintItem::Kind::FIGURE,
                              Rectangle2D{.x = 0.0, .y = 0.0, .width = 10.0, .height = 10.0}, 0);
    const Differences differences = printReportPageDifferences(page, items);
    ASSERT_EQ(differences.size(), 5U);
    EXPECT_TRUE(differences[0].starts_with("moved text: ")) << differences[0];
    EXPECT_TRUE(differences[1].starts_with("wrong width: ")) << differences[1];
    EXPECT_TRUE(differences[2].starts_with("missing line: ")) << differences[2];
    EXPECT_TRUE(differences[3].starts_with("left-over item: line ")) << differences[3];
    EXPECT_TRUE(differences[4].starts_with("wrong box: figure ")) << differences[4];
}

TEST(PrintReportGoldens, ACasePrintsAsItsNameAndFindsItsDesign)
{
    PrintReportCase reportCase;
    reportCase.name   = "example-a-simple-model-rocket-a4";
    reportCase.design = "data/examples/A simple model rocket.ork";
    std::ostringstream printed;
    PrintTo(reportCase, &printed);
    EXPECT_EQ(printed.str(), "example-a-simple-model-rocket-a4");
    // A shipped example is in the data directory, a design of the family among the test data.
    EXPECT_EQ(printReportDesignPath(reportCase),
              dataDir() / "examples" / "A simple model rocket.ork");
    reportCase.design = "tests/data/goldens/print/print-report/designs/report-slim.ork";
    EXPECT_EQ(printReportDesignPath(reportCase),
              testDataDir() / "goldens" / "print" / "print-report" / "designs" / "report-slim.ork");
}

}  // namespace
