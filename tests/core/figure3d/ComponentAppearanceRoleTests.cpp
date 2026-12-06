#include "QtRocket/figure3d/ComponentAppearanceRole.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/SurfaceId.h"

// The SECONDARY role's surfaces (RocketMeshBuilder.usesSecondaryAppearance()).

namespace QtRocket
{
namespace
{

// The inside and a fin's right side always take the secondary appearance; the caps and edges only
// when the edges are the same as the inside; the outside never.
TEST(ComponentAppearanceRole, TheSecondarySurfaces)
{
    EXPECT_TRUE(usesSecondaryAppearance(SurfaceId::INSIDE, false));
    EXPECT_TRUE(usesSecondaryAppearance(SurfaceId::RIGHT, false));
    EXPECT_FALSE(usesSecondaryAppearance(SurfaceId::OUTSIDE, false));
    EXPECT_FALSE(usesSecondaryAppearance(SurfaceId::OUTSIDE, true));
    EXPECT_FALSE(usesSecondaryAppearance(SurfaceId::FORE, false));
    EXPECT_FALSE(usesSecondaryAppearance(SurfaceId::AFT, false));
    EXPECT_FALSE(usesSecondaryAppearance(SurfaceId::EDGE, false));
    EXPECT_TRUE(usesSecondaryAppearance(SurfaceId::FORE, true));
    EXPECT_TRUE(usesSecondaryAppearance(SurfaceId::AFT, true));
    EXPECT_TRUE(usesSecondaryAppearance(SurfaceId::EDGE, true));
}

// Java's ordinals.
TEST(ComponentAppearanceRole, Ordinals)
{
    EXPECT_EQ(0, static_cast<int>(ComponentAppearanceRole::PRIMARY));
    EXPECT_EQ(1, static_cast<int>(ComponentAppearanceRole::SECONDARY));
}

}  // namespace
}  // namespace QtRocket
