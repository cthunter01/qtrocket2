#include "QtRocket/figure3d/ViewportDimensions.h"

#include <limits>

#include <gtest/gtest.h>

// Every size and rounding is also compared with OpenRocket's in
// figure3d_preferences_probe_tests.cpp.

namespace QtRocket
{
namespace
{

TEST(ViewportDimensions, KeepsAndUpdatesItsFourSizes)
{
    ViewportDimensions viewport(800, 600, 1600, 1200);
    EXPECT_EQ(800, viewport.getWindowWidth());
    EXPECT_EQ(600, viewport.getWindowHeight());
    EXPECT_EQ(1600, viewport.getFramebufferWidth());
    EXPECT_EQ(1200, viewport.getFramebufferHeight());
    viewport.update(1, 2, 3, 4);
    EXPECT_EQ(ViewportDimensions(1, 2, 3, 4), viewport);
    EXPECT_NE(ViewportDimensions(1, 2, 3, 5), viewport);
}

TEST(ViewportDimensions, ScalesAreOneForAnEmptyWindow)
{
    const ViewportDimensions empty(0, 0, 0, 0);
    EXPECT_EQ(1.0F, empty.getAspectRatio());
    EXPECT_EQ(1.0F, empty.getHorizontalScale());
    EXPECT_EQ(1.0F, empty.getVerticalScale());
    const ViewportDimensions hiDpi(640, 480, 960, 720);
    EXPECT_EQ(1.5F, hiDpi.getHorizontalScale());
    EXPECT_EQ(1.5F, hiDpi.getVerticalScale());
    EXPECT_EQ(960.0F / 720.0F, hiDpi.getAspectRatio());
}

TEST(ViewportDimensions, RoundsHalvesTowardPositiveInfinityAsJava)
{
    // Math.round(float) is floor(x + 1/2): 1.5 gives 2, -1.5 gives -1 and -4.5 gives -4.
    const ViewportDimensions hiDpi(640, 480, 960, 720);
    EXPECT_EQ(2, hiDpi.windowToFramebufferX(1));
    EXPECT_EQ(-1, hiDpi.windowToFramebufferX(-1));
    EXPECT_EQ(-4, hiDpi.windowToFramebufferY(-3));
    EXPECT_EQ(5, hiDpi.windowToFramebufferY(3));
}

TEST(ViewportDimensions, SaturatesAtTheIntRange)
{
    const ViewportDimensions huge(1, 1, std::numeric_limits<int>::max(), 1);
    EXPECT_EQ(std::numeric_limits<int>::max(), huge.windowToFramebufferX(1000));
    EXPECT_EQ(std::numeric_limits<int>::min(), huge.windowToFramebufferX(-1000));
}

}  // namespace
}  // namespace QtRocket
