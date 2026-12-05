#include "QtRocket/figure3d/RenderingConstants.h"

#include <cstdint>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{
namespace
{

TEST(RenderingConstants, SegmentCountsPerQuality)
{
    // RenderingConstants.java: SEGMENT 18/24/32, COMPLEX 24/32/48.
    EXPECT_EQ(18, RenderingConstants::segmentCount(RenderQuality::LOW));
    EXPECT_EQ(24, RenderingConstants::segmentCount(RenderQuality::MEDIUM));
    EXPECT_EQ(32, RenderingConstants::segmentCount(RenderQuality::HIGH));
    EXPECT_EQ(24, RenderingConstants::complexSegmentCount(RenderQuality::LOW));
    EXPECT_EQ(32, RenderingConstants::complexSegmentCount(RenderQuality::MEDIUM));
    EXPECT_EQ(48, RenderingConstants::complexSegmentCount(RenderQuality::HIGH));
}

TEST(RenderingConstants, FinCountsPerQuality)
{
    // Root 3/5/7 across and 4/6/8 along, fillet 6/8/10 around and 4/6/8 along.
    EXPECT_EQ(3, RenderingConstants::finRootSegments(RenderQuality::LOW));
    EXPECT_EQ(5, RenderingConstants::finRootSegments(RenderQuality::MEDIUM));
    EXPECT_EQ(7, RenderingConstants::finRootSegments(RenderQuality::HIGH));
    EXPECT_EQ(4, RenderingConstants::finRootXSegments(RenderQuality::LOW));
    EXPECT_EQ(6, RenderingConstants::finRootXSegments(RenderQuality::MEDIUM));
    EXPECT_EQ(8, RenderingConstants::finRootXSegments(RenderQuality::HIGH));
    EXPECT_EQ(6, RenderingConstants::finFilletSegments(RenderQuality::LOW));
    EXPECT_EQ(8, RenderingConstants::finFilletSegments(RenderQuality::MEDIUM));
    EXPECT_EQ(10, RenderingConstants::finFilletSegments(RenderQuality::HIGH));
    EXPECT_EQ(4, RenderingConstants::finFilletXSegments(RenderQuality::LOW));
    EXPECT_EQ(6, RenderingConstants::finFilletXSegments(RenderQuality::MEDIUM));
    EXPECT_EQ(8, RenderingConstants::finFilletXSegments(RenderQuality::HIGH));
}

TEST(RenderingConstants, NamedConstantsMatchTheFunctions)
{
    EXPECT_EQ(RenderingConstants::kLowSegmentCount,
              RenderingConstants::segmentCount(RenderQuality::LOW));
    EXPECT_EQ(RenderingConstants::kHighComplexSegmentCount,
              RenderingConstants::complexSegmentCount(RenderQuality::HIGH));
    EXPECT_EQ(RenderingConstants::kMediumFinRootSegments,
              RenderingConstants::finRootSegments(RenderQuality::MEDIUM));
    EXPECT_EQ(RenderingConstants::kMediumFinFilletXSegments,
              RenderingConstants::finFilletXSegments(RenderQuality::MEDIUM));
}

TEST(RenderingConstants, WorldScaleAndLights)
{
    EXPECT_EQ(20.0F, RenderingConstants::kWorldScale);
    EXPECT_EQ(10, RenderingConstants::kMaxLights);
}

TEST(RenderingConstants, HollowTubeCountsTakeTheComplexSegments)
{
    // The CoaxialGenerator trap (CoaxialGenerator.java:24-28): a body tube is a hollow tube of N =
    // COMPLEX segments, 12N + 4 vertices and 8N triangles: 580 and 384 at HIGH, the meshes scout's
    // counts.
    const int n = RenderingConstants::complexSegmentCount(RenderQuality::HIGH);
    EXPECT_EQ(580, (12 * n) + 4);
    EXPECT_EQ(384, 8 * n);
}

TEST(RenderQuality, OrdinalsAreJavas)
{
    // Figure3DPreferences stores the quality by its ordinal.
    EXPECT_EQ(0, static_cast<std::uint8_t>(RenderQuality::LOW));
    EXPECT_EQ(1, static_cast<std::uint8_t>(RenderQuality::MEDIUM));
    EXPECT_EQ(2, static_cast<std::uint8_t>(RenderQuality::HIGH));
    EXPECT_EQ(3, kRenderQualityCount);
}

}  // namespace
}  // namespace QtRocket
