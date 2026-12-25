#include "QtRocket/print/PrintItem.h"

#include <cmath>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/figure/PathSegment.h"
#include "QtRocket/figure/WindingRule.h"
#include "QtRocket/print/PrintStroke.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace
{

using QtRocket::BugError;
using QtRocket::Color;
using QtRocket::ComponentKind;
using QtRocket::FigurePath;
using QtRocket::PathSegment;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::PrintStroke;
using QtRocket::Rectangle2D;
using QtRocket::WindingRule;
using Kind = PrintItem::Kind;
using Text = PrintItem::Text;

/// A Path2D.Float triangle with a coordinate a float cannot hold exactly.
[[nodiscard]] FigurePath floatTriangle()
{
    FigurePath path{FigurePath::Precision::FLOAT, WindingRule::NON_ZERO};
    path.moveTo(0.1, 0.2);
    path.lineTo(72.0, 85.03937);
    path.lineTo(144.0, 0.0);
    path.closePath();
    return path;
}

TEST(PrintItem, AStrokeKeepsItsPathPenAndColour)
{
    const PrintStroke dashed(1.0F, PrintStroke::Cap::BUTT, PrintStroke::Join::MITER, 10.0F, {4.0F},
                             0.0F);
    const PrintItem   item = PrintItem::stroke(floatTriangle(), dashed, Color(64, 64, 64));
    EXPECT_EQ(item.kind(), Kind::STROKE);
    EXPECT_EQ(item.path(), floatTriangle());
    EXPECT_EQ(item.stroke(), dashed);
    EXPECT_EQ(item.color(), Color(64, 64, 64));
    EXPECT_EQ(item.text(), Text::VERBATIM);
    EXPECT_TRUE(item.textString().empty());
}

TEST(PrintItem, AFillKeepsItsWindingRule)
{
    // A java.awt.Polygon fills by the even-odd rule.
    FigurePath polygon{FigurePath::Precision::DOUBLE, WindingRule::EVEN_ODD};
    polygon.moveTo(10, 5);
    polygon.lineTo(0, 0);
    polygon.lineTo(0, 10);
    polygon.closePath();
    const PrintItem item = PrintItem::fill(polygon, Color::black());
    EXPECT_EQ(item.kind(), Kind::FILL);
    EXPECT_EQ(item.path().windingRule(), WindingRule::EVEN_ODD);
    EXPECT_EQ(item.color(), Color::black());
}

TEST(PrintItem, FixedTextsHaveTheirKeysAndEnglish)
{
    EXPECT_EQ(PrintItem::textKey(Text::FIN_MARKING_GUIDE_FRONT), "FinMarkingGuide.lbl.Front");
    EXPECT_EQ(PrintItem::englishText(Text::FIN_MARKING_GUIDE_FRONT), "Front");
    // Rule.java writes its labels without a key.
    EXPECT_EQ(PrintItem::textKey(Text::RULE_IN_CM), "");
    EXPECT_EQ(PrintItem::englishText(Text::RULE_IN_CM), "in  cm");
    EXPECT_EQ(PrintItem::englishText(Text::RULE_CM), "cm");
    EXPECT_EQ(PrintItem::englishText(Text::RULE_IN), "in");
    EXPECT_EQ(PrintItem::textKey(Text::VERBATIM), "");
    EXPECT_EQ(PrintItem::englishText(Text::VERBATIM), "");
}

TEST(PrintItem, ATextIsLeftOnTheBaselineUnlessAligned)
{
    const PrintItem rule = PrintItem::text(Text::RULE_CM, {170, 188}, 10.0F, Color::black());
    EXPECT_EQ(rule.kind(), Kind::TEXT);
    EXPECT_EQ(rule.textString(), "cm");
    EXPECT_EQ(rule.origin(), Point2D(170, 188));
    EXPECT_EQ(rule.pointSize(), 10.0F);
    EXPECT_EQ(rule.rotation(), 0.0);
    EXPECT_EQ(rule.horizontalAlignment(), PrintItem::HorizontalAlignment::LEFT);
    EXPECT_EQ(rule.verticalAlignment(), PrintItem::VerticalAlignment::BASELINE);
    EXPECT_TRUE(rule.path().isEmpty());

    // The fin marking guide's "Front": drawString(text, x - stringWidth - 3, y + height / 2 - 3).
    const PrintItem front = PrintItem::text(Text::FIN_MARKING_GUIDE_FRONT, {158.0 - 3, 1000.0 - 3},
                                            PrintItem::kDefaultPointSize, Color::black())
                                .aligned(PrintItem::HorizontalAlignment::RIGHT,
                                         PrintItem::VerticalAlignment::HALF_LINE_BELOW);
    EXPECT_EQ(front.textString(), "Front");
    EXPECT_EQ(front.pointSize(), 12.0F);
    EXPECT_EQ(front.horizontalAlignment(), PrintItem::HorizontalAlignment::RIGHT);
    EXPECT_EQ(front.verticalAlignment(), PrintItem::VerticalAlignment::HALF_LINE_BELOW);
}

TEST(PrintItem, AVerbatimTextIsShownAsItIs)
{
    const double    cant = std::numbers::pi / 12;
    const PrintItem name =
        PrintItem::verbatimText("Fins \"A\"", {90, 40}, 12.0F, Color::black()).rotated(cant);
    EXPECT_EQ(name.text(), Text::VERBATIM);
    EXPECT_EQ(name.textString(), "Fins \"A\"");
    EXPECT_EQ(name.rotation(), cant);
}

TEST(PrintItem, OnlyTextsTurnOrAlign)
{
    const PrintItem stroke = PrintItem::stroke(floatTriangle(), PrintStroke(), Color::black());
    EXPECT_THROW(static_cast<void>(stroke.rotated(1.0)), BugError);
    EXPECT_THROW(static_cast<void>(stroke.aligned(PrintItem::HorizontalAlignment::RIGHT,
                                                  PrintItem::VerticalAlignment::BASELINE)),
                 BugError);
    EXPECT_THROW(static_cast<void>(PrintItem::text(Text::VERBATIM, {}, 12.0F, Color::black())),
                 BugError);
}

TEST(PrintItem, TranslatingMovesThePointsInDoubleArithmetic)
{
    // Graphics2D.translate(21, 35) before draw(): the Path2D.Float's floats plus the offset, in
    // double (Java's device coordinates), so 0.1f + 21, not (float) (0.1 + 21).
    const PrintItem item  = PrintItem::fill(floatTriangle(), Color(192, 192, 192));
    const PrintItem moved = item.translated(21, 35);
    const double    x0    = static_cast<double>(0.1F) + 21;
    const double    y0    = static_cast<double>(0.2F) + 35;
    const double    y1    = static_cast<double>(85.03937F) + 35;
    EXPECT_EQ(
        moved.path().segments(),
        (std::vector<PathSegment>{PathSegment::moveTo({x0, y0}), PathSegment::lineTo({93.0, y1}),
                                  PathSegment::lineTo({165.0, 35.0}), PathSegment::close()}));
    EXPECT_EQ(moved.path().precision(), FigurePath::Precision::DOUBLE);
    EXPECT_EQ(moved.path().windingRule(), WindingRule::NON_ZERO);
    EXPECT_EQ(moved.color(), item.color());

    // Nothing moves by (0, 0): the path stays the Path2D.Float it was, -0.0 included.
    FigurePath negativeZero;
    negativeZero.moveTo(-0.0, 1);
    const PrintItem still = PrintItem::stroke(negativeZero, PrintStroke(), Color::black());
    EXPECT_EQ(item.translated(0, 0), item);
    EXPECT_TRUE(std::signbit(still.translated(0, 0).path().segments().front().points[0].x));
}

TEST(PrintItem, TranslatingATextMovesItsOrigin)
{
    const PrintItem text =
        PrintItem::verbatimText("Body tube", {72, -2}, 12.0F, Color::black()).rotated(0.5);
    const PrintItem moved = text.translated(18.0, 300.5);
    EXPECT_EQ(moved.origin(), Point2D(90.0, 298.5));
    EXPECT_EQ(moved.rotation(), 0.5);
    EXPECT_EQ(moved.textString(), "Body tube");
}

TEST(PrintItem, PrintsForAFailureMessage)
{
    std::ostringstream text;
    text << PrintItem::text(Text::RULE_IN, {170, 202}, 10.0F, Color::black());
    EXPECT_NE(text.str().find("TEXT"), std::string::npos);
    EXPECT_NE(text.str().find("\"in\" at (170, 202)"), std::string::npos);
    std::ostringstream stroke;
    stroke << PrintItem::stroke(floatTriangle(), PrintStroke(), Color::black());
    EXPECT_NE(stroke.str().find("STROKE"), std::string::npos);
    EXPECT_NE(stroke.str().find(" | M "), std::string::npos);
}

/// The text of @p item as a failure message shows it.
[[nodiscard]] std::string printed(const PrintItem& item)
{
    std::ostringstream text;
    text << item;
    return text.str();
}

TEST(PrintItem, ATemplatesTextIsSansSerifAndPrintsAsBefore)
{
    // The reports' additions leave the templates' texts as they were: the sans-serif font,
    // not bold, no measured width, and the text of a failure message unchanged.
    const PrintItem key = PrintItem::text(Text::RULE_IN, {170, 202}, 10.0F, Color::black());
    EXPECT_EQ(key.font(), PrintItem::Font::SANS_SERIF);
    EXPECT_FALSE(key.bold());
    EXPECT_EQ(key.width(), 0.0F);
    EXPECT_FALSE(key.isBox());
    EXPECT_EQ(key.bounds(), Rectangle2D{});
    EXPECT_EQ(key.reference(), 0);
    EXPECT_TRUE(printed(key).starts_with("TEXT ")) << printed(key);
    EXPECT_TRUE(printed(key).ends_with(" \"in\" at (170, 202) size 10 rotation 0 alignment 0 0"))
        << printed(key);
    const PrintItem name = PrintItem::verbatimText("Fins", {90, 40}, 12.0F, Color::black());
    EXPECT_EQ(name.font(), PrintItem::Font::SANS_SERIF);
    EXPECT_EQ(printed(name).find(" report "), std::string::npos);
    const PrintItem stroke = PrintItem::stroke(floatTriangle(), PrintStroke(), Color::black());
    EXPECT_EQ(stroke.font(), PrintItem::Font::SANS_SERIF);
    EXPECT_FALSE(stroke.isBox());
    EXPECT_THROW(static_cast<void>(stroke.iconKind()), BugError);
}

TEST(PrintItem, AReportTextKeepsItsStyleAndWidth)
{
    const PrintItem title =
        PrintItem::reportText("Rocket Design", {36, 54}, 12.0F, true, Color(0, 0, 255), 88.032F);
    EXPECT_EQ(title.kind(), Kind::TEXT);
    EXPECT_EQ(title.text(), Text::VERBATIM);
    EXPECT_EQ(title.textString(), "Rocket Design");
    EXPECT_EQ(title.font(), PrintItem::Font::REPORT_SERIF);
    EXPECT_TRUE(title.bold());
    EXPECT_EQ(title.width(), 88.032F);
    EXPECT_EQ(title.pointSize(), 12.0F);
    EXPECT_EQ(title.color(), Color(0, 0, 255));
    EXPECT_EQ(title.origin(), Point2D(36.0, 54.0));
    EXPECT_EQ(title.rotation(), 0.0);
    EXPECT_EQ(title.horizontalAlignment(), PrintItem::HorizontalAlignment::LEFT);
    EXPECT_EQ(title.verticalAlignment(), PrintItem::VerticalAlignment::BASELINE);
    EXPECT_FALSE(title.isBox());
    // iText's simulated bold: a line of a thirtieth of the size (0.3 points at 9, 0.4 at 12).
    EXPECT_EQ(PrintItem::reportBoldStrokeWidth(12.0F), 0.4F);
    EXPECT_EQ(PrintItem::reportBoldStrokeWidth(9.0F), 0.3F);
    EXPECT_FLOAT_EQ(PrintItem::kReportBoldStrokeFactor * 12.0F, 0.4F);
    EXPECT_FLOAT_EQ(PrintItem::kReportBoldStrokeFactor * 9.0F, 0.3F);

    const PrintItem plain =
        PrintItem::reportText("Rocket Design", {36, 54}, 12.0F, false, Color(0, 0, 255), 88.032F);
    EXPECT_FALSE(plain.bold());
    EXPECT_NE(plain, title);
    EXPECT_NE(
        PrintItem::reportText("Rocket Design", {36, 54}, 12.0F, true, Color(0, 0, 255), 88.0F),
        title);
    EXPECT_NE(PrintItem::verbatimText("Rocket Design", {36, 54}, 12.0F, Color(0, 0, 255)), plain);
    EXPECT_EQ(
        PrintItem::reportText("Rocket Design", {36, 54}, 12.0F, true, Color(0, 0, 255), 88.032F),
        title);
    // An empty text is one, as a verbatim text's.
    EXPECT_EQ(PrintItem::reportText("", {0, 0}, 9.0F, false, Color::black(), 0.0F).textString(),
              "");
}

TEST(PrintItem, AReportTextPrintsItsStyleAndWidth)
{
    const std::string bold =
        printed(PrintItem::reportText("Altitude", {36, 54.5}, 9.0F, true, Color::black(), 36.25F));
    EXPECT_TRUE(
        bold.ends_with(" \"Altitude\" at (36, 54.5) size 9 rotation 0 alignment 0 0 "
                       "report bold width 36.25"))
        << bold;
    const std::string plain =
        printed(PrintItem::reportText("m", {0, 0}, 6.0F, false, Color::black(), 5.5F));
    EXPECT_TRUE(
        plain.ends_with(" \"m\" at (0, 0) size 6 rotation 0 alignment 0 0 "
                        "report plain width 5.5"))
        << plain;
}

TEST(PrintItem, TranslatingAReportTextMovesItsOrigin)
{
    const PrintItem text =
        PrintItem::reportText("Body tube", {72, 50}, 9.0F, true, Color::black(), 40.5F);
    const PrintItem moved = text.translated(18.0, 300.5);
    EXPECT_EQ(moved.origin(), Point2D(90.0, 350.5));
    EXPECT_EQ(moved.font(), PrintItem::Font::REPORT_SERIF);
    EXPECT_TRUE(moved.bold());
    EXPECT_EQ(moved.width(), 40.5F);
    EXPECT_EQ(text.translated(0, 0), text);
}

TEST(PrintItem, ABoxIsAFigureAChartOrAnIcon)
{
    const Rectangle2D bounds{.x = 98.5, .y = 69.0, .width = 100.0, .height = 150.0};
    const PrintItem   figure = PrintItem::box(Kind::FIGURE, bounds, 0);
    EXPECT_EQ(figure.kind(), Kind::FIGURE);
    EXPECT_TRUE(figure.isBox());
    EXPECT_EQ(figure.bounds(), bounds);
    EXPECT_EQ(figure.reference(), 0);
    EXPECT_TRUE(figure.path().segments().empty());
    EXPECT_EQ(figure.font(), PrintItem::Font::SANS_SERIF);
    EXPECT_THROW(static_cast<void>(figure.iconKind()), BugError);

    const PrintItem chart = PrintItem::box(Kind::CHART, bounds, 7);
    EXPECT_EQ(chart.kind(), Kind::CHART);
    EXPECT_TRUE(chart.isBox());
    EXPECT_EQ(chart.reference(), 7);
    EXPECT_NE(chart, figure);
    EXPECT_NE(chart, PrintItem::box(Kind::CHART, bounds, 8));
    EXPECT_NE(chart, PrintItem::box(Kind::FIGURE, bounds, 7));
    EXPECT_EQ(chart, PrintItem::box(Kind::CHART, bounds, 7));

    // Only the three kinds are boxes.
    EXPECT_THROW(static_cast<void>(PrintItem::box(Kind::TEXT, bounds, 0)), BugError);
    EXPECT_THROW(static_cast<void>(PrintItem::box(Kind::STROKE, bounds, 0)), BugError);
    EXPECT_THROW(static_cast<void>(PrintItem::box(Kind::FILL, bounds, 0)), BugError);
}

TEST(PrintItem, AnIconNamesItsComponentKind)
{
    const Rectangle2D bounds{.x = 36.0, .y = 54.8, .width = 14.4, .height = 14.4};
    const PrintItem   icon = PrintItem::icon(bounds, ComponentKind::BODY_TUBE);
    EXPECT_EQ(icon.kind(), Kind::ICON);
    EXPECT_TRUE(icon.isBox());
    EXPECT_EQ(icon.bounds(), bounds);
    EXPECT_EQ(icon.iconKind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ(icon.reference(), static_cast<int>(ComponentKind::BODY_TUBE));
    EXPECT_EQ(icon, PrintItem::box(Kind::ICON, bounds, static_cast<int>(ComponentKind::BODY_TUBE)));
    EXPECT_NE(icon, PrintItem::icon(bounds, ComponentKind::NOSE_CONE));
    for (const ComponentKind kind : QtRocket::kAllComponentKinds)
    {
        EXPECT_EQ(PrintItem::icon(bounds, kind).iconKind(), kind);
    }
    // A reference that names no kind of component.
    EXPECT_THROW(static_cast<void>(PrintItem::box(Kind::ICON, bounds, -1)), BugError);
    EXPECT_THROW(static_cast<void>(PrintItem::box(
                     Kind::ICON, bounds, static_cast<int>(QtRocket::kAllComponentKinds.size()))),
                 BugError);
}

TEST(PrintItem, ABoxNeitherTurnsNorAligns)
{
    const PrintItem chart =
        PrintItem::box(Kind::CHART, {.x = 1, .y = 2, .width = 3, .height = 4}, 0);
    EXPECT_THROW(static_cast<void>(chart.rotated(1.0)), BugError);
    EXPECT_THROW(static_cast<void>(chart.aligned(PrintItem::HorizontalAlignment::RIGHT,
                                                 PrintItem::VerticalAlignment::HALF_LINE_BELOW)),
                 BugError);
}

TEST(PrintItem, TranslatingABoxMovesItsBounds)
{
    const PrintItem chart =
        PrintItem::box(Kind::CHART, {.x = 36, .y = 70.5, .width = 300, .height = 200}, 2);
    const PrintItem moved = chart.translated(10.0, -20.25);
    EXPECT_EQ(moved.bounds(),
              (Rectangle2D{.x = 46.0, .y = 50.25, .width = 300.0, .height = 200.0}));
    EXPECT_EQ(moved.kind(), Kind::CHART);
    EXPECT_EQ(moved.reference(), 2);
    EXPECT_EQ(chart.translated(0, 0), chart);
}

TEST(PrintItem, ABoxPrintsItsReferenceAndBounds)
{
    const std::string chart =
        printed(PrintItem::box(Kind::CHART, {.x = 36, .y = 70.5, .width = 300, .height = 200}, 2));
    EXPECT_TRUE(chart.starts_with("CHART ")) << chart;
    EXPECT_NE(chart.find(" reference 2 in "), std::string::npos) << chart;
    EXPECT_NE(chart.find("70.5"), std::string::npos) << chart;
    EXPECT_TRUE(printed(PrintItem::box(Kind::FIGURE, {}, 0)).starts_with("FIGURE ")) << chart;
    EXPECT_TRUE(
        printed(PrintItem::icon({}, ComponentKind::TRAPEZOID_FIN_SET)).starts_with("ICON "));
}

}  // namespace
