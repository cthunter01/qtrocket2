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
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Geometry2D.h"

namespace
{

using QtRocket::BugError;
using QtRocket::Color;
using QtRocket::FigurePath;
using QtRocket::PathSegment;
using QtRocket::Point2D;
using QtRocket::PrintItem;
using QtRocket::PrintStroke;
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

}  // namespace
