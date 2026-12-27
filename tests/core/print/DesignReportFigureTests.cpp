#include "QtRocket/print/DesignReportFigure.h"

#include <cmath>
#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReportPhysics.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Geometry2D.h"
#include "print/DesignReportTestSupport.h"

// DesignReportFigure: where the design report has its figure and where the text below it
// starts, the numbers of OpenRocket's DesignReport.writeToDocument() and paintRocketDiagram()
// with the two rules that are QtRocket's (the scale of a high subject and the text below a
// figure that reaches further down than OpenRocket's first line).
//
// The numbers pinned here are the golden family print-report's figure records, which its
// generator took from OpenRocket's own run (with the two rules as tool fixes).

namespace
{

using QtRocket::DesignReportFigure;
using QtRocket::DesignReportPhysics;
using QtRocket::FlightConfiguration;
using QtRocket::InMemoryPreferences;
using QtRocket::LoadedDocument;
using QtRocket::PageSize;
using QtRocket::Point2D;
using QtRocket::Rectangle2D;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::Test::designReportA3Landscape;
using QtRocket::Test::designReportA4;
using QtRocket::Test::designReportLetter;
using QtRocket::Test::loadDesignReportDesign;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The side view's extent of "A simple model rocket", in metres (the family's figure record).
constexpr Rectangle2D kSimpleModelRocket{.x      = 0.0,
                                         .y      = -0.05589616641898764,
                                         .width  = 0.42539999999999994,
                                         .height = 0.11179233283797528};

/// A figure without carets of the subject @p subject on a page of @p pageSize.
[[nodiscard]] DesignReportFigure figureOf(const PageSize& pageSize, const Rectangle2D& subject)
{
    return DesignReportFigure::create(pageSize, 0.0, subject, {kNaN, kNaN}, {kNaN, kNaN});
}

/// The figure of "A simple model rocket" itself, every stage of its selected configuration, on a
/// page of @p pageSize, turned by @p rotation; a figure that is not drawn after a failure of the
/// current test.
[[nodiscard]] DesignReportFigure simpleModelRocketFigure(const PageSize& pageSize, double rotation)
{
    const Result<LoadedDocument> loaded = loadDesignReportDesign("example-a-simple-model-rocket");
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return {};
    }
    const Rocket&       rocket        = loaded->document->getRocket();
    FlightConfiguration configuration = rocket.getSelectedConfiguration().clone();
    configuration.setAllStages();
    const InMemoryPreferences preferences;
    const DesignReportPhysics physics =
        DesignReportPhysics::compute(rocket, configuration, preferences);
    return DesignReportFigure::create(pageSize, configuration, rotation, physics);
}

/// True when the figure of @p subject on Letter is not drawn, has the scale 0 and its text
/// where the empty design has it, every number finite.
[[nodiscard]] bool hasNoScale(const Rectangle2D& subject)
{
    const DesignReportFigure figure = figureOf(designReportLetter(), subject);
    return !figure.drawn() && figure.scale() == 0.0 && figure.figureHeightPoints() == 0 &&
           figure.diagramHeight() == 649 && std::isfinite(figure.figureBottom()) &&
           std::isfinite(figure.transform().translateX) &&
           std::isfinite(figure.transform().translateY);
}

}  // namespace

TEST(DesignReportFigure, ASimpleModelRocketOnLetter)
{
    const DesignReportFigure figure = simpleModelRocketFigure(designReportLetter(), 0.0);

    EXPECT_TRUE(figure.drawn());
    EXPECT_EQ(figure.pageImageableWidth(), 614);
    EXPECT_EQ(figure.pageImageableHeight(), 397);
    EXPECT_EQ(figure.figureHeightPoints(), 141);
    EXPECT_EQ(figure.diagramHeight(), 583);
    EXPECT_FALSE(figure.heightLimited());
    // PW x 2.2 / width.
    EXPECT_NEAR(figure.scale(), 3175.3643629525163, 1e-9);
    EXPECT_NEAR(figure.subjectBounds().width, kSimpleModelRocket.width, 1e-12);
    EXPECT_NEAR(figure.subjectBounds().height, kSimpleModelRocket.height, 1e-12);
    // The first line stands 5 points below the figure: OpenRocket's own place.
    EXPECT_EQ(figure.firstLine(), 227);
    EXPECT_NEAR(figure.figureBottom(), 222.19627794900663, 1e-9);
    EXPECT_EQ(figure.lineBaseline(0), 225.0F);
    EXPECT_EQ(figure.lineBaseline(5), 305.0F);
    // The box on the page.
    EXPECT_NEAR(figure.bounds().x, 20.0, 1e-9);
    EXPECT_NEAR(figure.bounds().y, 78.20372205099338, 1e-9);
    EXPECT_NEAR(figure.bounds().width, 540.32, 1e-9);
    EXPECT_NEAR(figure.bounds().height, 141.99255589801322, 1e-9);
    EXPECT_EQ(figure.pageSize(), designReportLetter());
}

// The same subject on a shorter band: OpenRocket's first line, 224 below the Graphics2D's
// origin, would stand on the figure, which reaches 225.4, so the line moves below it.
TEST(DesignReportFigure, ASimpleModelRocketOnA4)
{
    const DesignReportFigure figure = simpleModelRocketFigure(designReportA4(), 0.0);

    EXPECT_EQ(figure.pageImageableWidth(), 597);
    EXPECT_EQ(figure.pageImageableHeight(), 422);
    EXPECT_EQ(figure.figureHeightPoints(), 138);
    EXPECT_EQ(figure.firstLine(), 224);
    EXPECT_NEAR(figure.figureBottom(), 225.43058295693314, 1e-9);
    // 2 x 422 - ceil(225.4) - 9 + 16, where OpenRocket has 2 x 422 - 70 - 138 = 636.
    EXPECT_EQ(figure.diagramHeight(), 625);
    EXPECT_NEAR(figure.scale(), 3087.447108603668, 1e-9);
    EXPECT_NEAR(figure.bounds().y, 85.36941704306687, 1e-9);
    EXPECT_NEAR(figure.bounds().width, 525.36, 1e-9);
}

TEST(DesignReportFigure, ASimpleModelRocketOnA3Landscape)
{
    const DesignReportFigure figure = simpleModelRocketFigure(designReportA3Landscape(), 0.0);

    EXPECT_EQ(figure.pageImageableWidth(), 1193);
    EXPECT_EQ(figure.pageImageableHeight(), 422);
    EXPECT_EQ(figure.figureHeightPoints(), 275);
    EXPECT_EQ(figure.diagramHeight(), 499);
    EXPECT_NEAR(figure.scale(), 6169.722614010345, 1e-9);
    EXPECT_NEAR(figure.bounds().width, 1049.84, 1e-9);
    EXPECT_NEAR(figure.bounds().height, 275.89107359337095, 1e-9);
}

// The side view's extent is the same whatever the rotation (its height is the largest radius
// about the axis), and so is the figure; it keeps the rotation for whoever paints it.
TEST(DesignReportFigure, ATurnedFigureHasTheSameNumbers)
{
    const double             quarter = std::numbers::pi / 2.0;
    const DesignReportFigure figure  = simpleModelRocketFigure(designReportLetter(), quarter);

    EXPECT_EQ(figure.rotation(), quarter);
    EXPECT_EQ(figure.figureHeightPoints(), 141);
    EXPECT_EQ(figure.diagramHeight(), 583);
    EXPECT_NEAR(figure.scale(), 3175.3643629525163, 1e-9);
    EXPECT_NEAR(figure.bounds().height, 141.99255589801322, 1e-9);
}

// The band rule's first branch: OpenRocket's line, when it is at or below the figure's bottom.
TEST(DesignReportFigure, TheTextStaysWhereOpenRocketHasItBelowTheFigure)
{
    const DesignReportFigure figure = figureOf(designReportLetter(), kSimpleModelRocket);

    ASSERT_GE(static_cast<double>(figure.firstLine()), figure.figureBottom());
    EXPECT_EQ(figure.firstLine(), 70 + figure.figureHeightPoints() + 16);
    EXPECT_EQ(figure.diagramHeight(), (2 * 397) - 70 - figure.figureHeightPoints());
    EXPECT_EQ(figure.diagramHeight(), 583);
}

// The band rule's second branch, the golden family's report-slim: a rocket 3 m long and 34 mm
// across has a figure 6 points high in the middle of a band half a page high, and OpenRocket's
// line, 92 below the Graphics2D's origin, is 62 points above the figure's bottom.
TEST(DesignReportFigure, TheTextMovesBelowAFigureThatReachesFurtherDown)
{
    const Rectangle2D slim{
        .x = 0.0, .y = -0.01697056274847714, .width = 3.0, .height = 0.03394112549695428};

    const DesignReportFigure figure = figureOf(designReportLetter(), slim);

    EXPECT_NEAR(figure.scale(), 450.2666666666667, 1e-9);
    EXPECT_EQ(figure.figureHeightPoints(), 6);
    EXPECT_EQ(figure.firstLine(), 92);
    EXPECT_NEAR(figure.figureBottom(), 154.25651148808572, 1e-9);
    ASSERT_LT(static_cast<double>(figure.firstLine()), figure.figureBottom());
    // 2 x 397 - ceil(154.3) - 9 + 16, where OpenRocket has 2 x 397 - 70 - 6 = 718.
    EXPECT_EQ(figure.diagramHeight(), 646);
    // The first line: 9 points and its leading below the figure's bottom on the page.
    const double bottom = figure.bounds().y + figure.bounds().height;
    EXPECT_NEAR(bottom, 152.25651148808572, 1e-9);
    EXPECT_EQ(figure.lineBaseline(0), 162.0F);
    EXPECT_EQ(figure.lineBaseline(1), 178.0F);
}

// The scale's second term, the golden family's report-wide: a rocket 0.3 m long with fins 2.86 m
// across. At OpenRocket's scale, 614 x 2.2 / 0.3, its figure would be 5157 points high.
TEST(DesignReportFigure, AHighSubjectIsScaledToTheBand)
{
    const Rectangle2D wide{.x      = 0.0,
                           .y      = -1.4318912319027588,
                           .width  = 0.30000000000000004,
                           .height = 2.8637824638055176};

    const DesignReportFigure figure = figureOf(designReportLetter(), wide);

    EXPECT_TRUE(figure.heightLimited());
    // PH / (0.4 x height): the figure is as high as the band.
    EXPECT_NEAR(figure.scale(), 346.5696199148881, 1e-9);
    EXPECT_EQ(figure.figureHeightPoints(), 397);
    EXPECT_EQ(figure.diagramHeight(), 327);
    EXPECT_NEAR(figure.bounds().x, 122.4, 1e-9);
    EXPECT_NEAR(figure.bounds().y, 77.9, 1e-9);
    EXPECT_NEAR(figure.bounds().width, 41.58835438978658, 1e-9);
    EXPECT_NEAR(figure.bounds().height, 397.0, 1e-9);
    // The six lines are on the page.
    EXPECT_EQ(figure.lineBaseline(0), 481.0F);
    EXPECT_LT(figure.lineBaseline(5), 792.0F - 36.0F);
}

// The golden family's report-empty: a design without components has the subject (0, -0, 1, 0).
// Its figure has no height, so it is not drawn, and the text stands below the middle of the
// band, where the figure would be.
TEST(DesignReportFigure, AnEmptyDesignsFigureIsNotDrawn)
{
    const DesignReportFigure figure =
        figureOf(designReportLetter(), {.x = 0.0, .y = -0.0, .width = 1.0, .height = 0.0});

    EXPECT_FALSE(figure.drawn());
    EXPECT_FALSE(figure.heightLimited());
    EXPECT_NEAR(figure.scale(), 1350.8, 1e-9);
    EXPECT_EQ(figure.figureHeightPoints(), 0);
    EXPECT_EQ(figure.firstLine(), 86);
    EXPECT_NEAR(figure.figureBottom(), 151.2, 1e-9);
    EXPECT_EQ(figure.diagramHeight(), 649);
    EXPECT_EQ(figure.lineBaseline(0), 159.0F);
}

// OpenRocket bug 236, "An empty design prints 'Stability: 0 cal / NaN %' and divides by a zero
// figure width" (DesignReportFigure.h): a subject without a width has the scale 0 and finite
// numbers.
TEST(DesignReportFigure, ASubjectWithoutAWidthHasNoScale)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();

    EXPECT_TRUE(hasNoScale({.x = 0.0, .y = 0.0, .width = 0.0, .height = 0.0}));
    EXPECT_TRUE(hasNoScale({.x = 0.0, .y = -0.1, .width = 0.0, .height = 0.2}));
    EXPECT_TRUE(hasNoScale({.x = 0.0, .y = -0.1, .width = -1.0, .height = 0.2}));
    EXPECT_TRUE(hasNoScale({.x = 0.0, .y = -0.1, .width = kNaN, .height = 0.2}));
    EXPECT_TRUE(hasNoScale({.x = 0.0, .y = -0.1, .width = kInfinity, .height = 0.2}));
    // A subject with a width has one.
    EXPECT_FALSE(hasNoScale({.x = 0.0, .y = -0.1, .width = 1.0, .height = 0.2}));
}

TEST(DesignReportFigure, AFigureMadeOfNothingIsNotDrawn)
{
    const DesignReportFigure figure;

    EXPECT_FALSE(figure.drawn());
    EXPECT_EQ(figure.scale(), 0.0);
    EXPECT_EQ(figure.bounds(), Rectangle2D{});
}

// java.awt.geom.AffineTransform of the Graphics2D and the figure's projection: the figure's
// metres to the page's points, y turned.
TEST(DesignReportFigure, ItsTransformTakesTheFiguresMetresToThePage)
{
    const DesignReportFigure figure = figureOf(designReportLetter(), kSimpleModelRocket);

    const DesignReportFigure::Transform& transform = figure.transform();
    // 0.4 points for each of the scale's pixels.
    EXPECT_NEAR(transform.scaleX, 1270.1457451810065, 1e-9);
    EXPECT_EQ(transform.scaleY, -transform.scaleX);
    EXPECT_EQ(transform.scaleX, DesignReportFigure::kFudgeFactor * figure.scale());
    // The nose tip on the axis: 20 points from the left, and the Graphics2D's origin, 2 points
    // above the page, the translation of 72 and 0.4 times the origin's 198 pixels down.
    EXPECT_EQ(figure.translationX(), 20);
    EXPECT_EQ(figure.translationY(), 72);
    EXPECT_EQ(figure.originX(), 0);
    EXPECT_EQ(figure.originY(), 198);
    EXPECT_NEAR(transform.translateX, 20.0, 1e-9);
    EXPECT_NEAR(transform.translateY, 149.2, 1e-9);

    const Point2D tip = transform.map({0.0, 0.0});
    EXPECT_NEAR(tip.x, 20.0, 1e-9);
    EXPECT_NEAR(tip.y, 149.2, 1e-9);
    // A point above the axis is higher on the page.
    EXPECT_LT(transform.map({0.1, 0.05}).y, tip.y);
    EXPECT_GT(transform.map({0.1, 0.05}).x, tip.x);
    // The box is the subject under the transform.
    const Point2D topLeft =
        transform.map({kSimpleModelRocket.x, kSimpleModelRocket.y + kSimpleModelRocket.height});
    EXPECT_NEAR(figure.bounds().x, topLeft.x, 1e-9);
    EXPECT_NEAR(figure.bounds().y, topLeft.y, 1e-9);
}

// The carets: the CG's and the CP's places on the page, and none for a caret that is not shown.
TEST(DesignReportFigure, ItsCaretsAreOnThePage)
{
    const Point2D cg{0.259812312416435, 9.52418032191465e-05};
    const Point2D cp{0.33055802703513604, 0.0};

    const DesignReportFigure figure =
        DesignReportFigure::create(designReportLetter(), 0.0, kSimpleModelRocket, cg, cp);
    const DesignReportFigure without = figureOf(designReportLetter(), kSimpleModelRocket);

    EXPECT_EQ(figure.cgCaretMetres(), cg);
    EXPECT_EQ(figure.cpCaretMetres(), cp);
    EXPECT_NEAR(figure.cgCaret().x, 20.0 + (1270.1457451810065 * cg.x), 1e-9);
    EXPECT_NEAR(figure.cgCaret().y, 149.2 - (1270.1457451810065 * cg.y), 1e-9);
    EXPECT_NEAR(figure.cpCaret().x, 20.0 + (1270.1457451810065 * cp.x), 1e-9);
    EXPECT_NEAR(figure.cpCaret().y, 149.2, 1e-9);
    // A caret is 0.4 times as large as in the design view.
    EXPECT_EQ(DesignReportFigure::kCaretScale, 0.4);
    EXPECT_TRUE(std::isnan(without.cgCaret().x));
    EXPECT_TRUE(std::isnan(without.cpCaret().y));
    // The carets move nothing.
    EXPECT_EQ(without.diagramHeight(), figure.diagramHeight());
    EXPECT_EQ(without.bounds(), figure.bounds());
}

// The figure with the report's own carets: DesignReportPhysics' through the configuration.
TEST(DesignReportFigure, TakesItsCaretsFromThePhysics)
{
    const DesignReportFigure figure = simpleModelRocketFigure(designReportLetter(), 0.0);

    EXPECT_NEAR(figure.cgCaretMetres().x, 0.259812312416435, 1e-12);
    EXPECT_NEAR(figure.cgCaretMetres().y, 9.52418032191465e-05, 1e-12);
    EXPECT_NEAR(figure.cpCaretMetres().x, 0.33055802703513604, 1e-12);
    EXPECT_EQ(figure.cpCaretMetres().y, 0.0);
}

// (int) pageSize.getWidth() + 2 and (int) pageSize.getHeight() / 2 + 1, the division the ints'.
TEST(DesignReportFigure, ThePagesNumbersAreJavasInts)
{
    const PageSize odd{.width = 419.9F, .height = 595.5F, .rotation = 0};

    const DesignReportFigure figure = figureOf(odd, kSimpleModelRocket);

    EXPECT_EQ(figure.pageImageableWidth(), 421);
    EXPECT_EQ(figure.pageImageableHeight(), 298);
    EXPECT_EQ(figure.pageSize(), odd);
}
