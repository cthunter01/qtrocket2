#include "QtRocket/figure/IntRectangle.h"

#include <array>
#include <limits>
#include <span>
#include <sstream>

#include <gtest/gtest.h>

#include "QtRocket/figure/FigurePath.h"
#include "QtRocket/util/Geometry2D.h"

namespace
{

using QtRocket::FigurePath;
using QtRocket::IntRectangle;
using QtRocket::Rectangle2D;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

/// A rectangle and the java.awt.Rectangle that Rectangle2D.Double.getBounds() gives for it.
struct BoundsCase
{
    Rectangle2D  rect;
    IntRectangle bounds;
};

// Every answer is Java's (JDK 17, new Rectangle2D.Double(x, y, w, h).getBounds(), printed by
// the probe print-foundation of tools/openrocket-print/probes).
constexpr std::array<BoundsCase, 15> kBoundsCases{{
    {.rect   = {.x = 0, .y = 0, .width = 0, .height = 0},
     .bounds = {.x = 0, .y = 0, .width = 0, .height = 0}},
    {.rect   = {.x = 0.5, .y = 1.5, .width = 2, .height = 3},
     .bounds = {.x = 0, .y = 1, .width = 3, .height = 4}},
    {.rect   = {.x = -0.5, .y = -1.5, .width = 2.25, .height = 3.75},
     .bounds = {.x = -1, .y = -2, .width = 3, .height = 5}},
    // A negative extent: the empty Rectangle().
    {.rect   = {.x = 1, .y = 2, .width = -1, .height = 3},
     .bounds = {.x = 0, .y = 0, .width = 0, .height = 0}},
    // -0.0 is not negative.
    {.rect   = {.x = 1, .y = 2, .width = 3, .height = -0.0},
     .bounds = {.x = 1, .y = 2, .width = 3, .height = 0}},
    // A NaN corner or extent narrows to 0.
    {.rect   = {.x = kNaN, .y = 1, .width = 2, .height = 3},
     .bounds = {.x = 0, .y = 1, .width = 0, .height = 3}},
    {.rect   = {.x = 1, .y = 2, .width = kNaN, .height = 3},
     .bounds = {.x = 1, .y = 2, .width = 0, .height = 3}},
    {.rect   = {.x = -3, .y = -4, .width = 0, .height = 0},
     .bounds = {.x = -3, .y = -4, .width = 0, .height = 0}},
    // The extents are taken in double before the narrowing.
    {.rect   = {.x = 2147483646.5, .y = 0, .width = 10, .height = 1},
     .bounds = {.x = 2147483646, .y = 0, .width = 11, .height = 1}},
    {.rect   = {.x = -2147483649.5, .y = -1, .width = 1, .height = 1},
     .bounds = {.x = std::numeric_limits<int>::min(), .y = -1, .width = 2, .height = 1}},
    {.rect   = {.x = 1e300, .y = 0, .width = 1, .height = 1},
     .bounds = {.x = std::numeric_limits<int>::max(), .y = 0, .width = 0, .height = 1}},
    {.rect   = {.x = 0.1, .y = 0.2, .width = 0.3, .height = 0.4},
     .bounds = {.x = 0, .y = 0, .width = 1, .height = 1}},
    {.rect   = {.x = -0.0, .y = -0.0, .width = 1, .height = 1},
     .bounds = {.x = 0, .y = 0, .width = 1, .height = 1}},
    {.rect   = {.x = 3, .y = 4, .width = kInf, .height = 1},
     .bounds = {.x = 3, .y = 4, .width = std::numeric_limits<int>::max(), .height = 1}},
    {.rect   = {.x = 2.0000000001, .y = 3.9999999999, .width = 1, .height = 1},
     .bounds = {.x = 2, .y = 3, .width = 2, .height = 2}},
}};

void expectBoundsAsJava(std::span<const BoundsCase> cases)
{
    for (const BoundsCase& c : cases)
    {
        EXPECT_EQ(IntRectangle::boundsOf(c.rect), c.bounds) << c.rect;
    }
}

TEST(IntRectangle, BoundsOfARectangleAsJava)
{
    expectBoundsAsJava(kBoundsCases);
}

TEST(IntRectangle, BoundsOfAPathTakeJdk17sBoundsWithControlPoints)
{
    // Path2D.Float: moveTo(0.3f, -1.7f), curveTo(10.2f, 3.1f, 20.9f, -5.5f, 30.0f, 0.5f);
    // Java: getBounds2D() (0.30000001192092896, -5.5, 29.700000762939453, 8.600000381469727),
    // getBounds() (0, -6, 31, 10): the control points reach y = -5.5 and 3.1.
    FigurePath path{FigurePath::Precision::FLOAT};
    path.moveTo(0.3, -1.7);
    path.curveTo(10.2, 3.1, 20.9, -5.5, 30.0, 0.5);
    EXPECT_EQ(path.bounds(), (Rectangle2D{.x      = 0.30000001192092896,
                                          .y      = -5.5,
                                          .width  = 29.700000762939453,
                                          .height = 8.600000381469727}));
    EXPECT_EQ(IntRectangle::boundsOf(path),
              (IntRectangle{.x = 0, .y = -6, .width = 31, .height = 10}));
    // An empty path: (0, 0, 0, 0).
    EXPECT_EQ(IntRectangle::boundsOf(FigurePath{}), IntRectangle{});
}

TEST(IntRectangle, PrintsForAFailureMessage)
{
    std::ostringstream text;
    text << IntRectangle{.x = 1, .y = -2, .width = 3, .height = 4};
    EXPECT_EQ(text.str(), "IntRectangle[x=1, y=-2, w=3, h=4]");
}

}  // namespace
