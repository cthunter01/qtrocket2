// CoaxialGenerator (Milestone 6, run 2, part G1): the cylinder of a coaxial component. The
// comparisons with OpenRocket's meshes of the coaxial components are
// tube_generators_golden_tests.cpp's.

#include "QtRocket/figure3d/CoaxialGenerator.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{
namespace
{

TEST(CoaxialGenerator, MakesTheCylinderOfTheOuterRadiusAndTheWallAtTheComplexCount)
{
    const BodyTube tube(0.1, 0.02, 0.002);
    // The COMPLEX counts (24, 32, 48), not the SEGMENT ones: 12 n + 4 vertices.
    EXPECT_EQ(CoaxialGenerator::create(tube, RenderQuality::LOW).vertices().size(), 292U);
    EXPECT_EQ(CoaxialGenerator::create(tube, RenderQuality::MEDIUM).vertices().size(), 388U);
    EXPECT_EQ(
        CoaxialGenerator::create(tube, RenderQuality::HIGH),
        TubeGenerator::create(0.02F, static_cast<float>(0.02 - (0.02 - 0.002)), 0.1F, 48, false));
}

TEST(CoaxialGenerator, FillsOnlyAFilledBodyTube)
{
    BodyTube filled(0.1, 0.02);
    filled.setFilled(true);
    EXPECT_EQ(CoaxialGenerator::create(filled, RenderQuality::LOW),
              TubeGenerator::create(0.02F, 0.02F, 0.1F, 24, true));

    // Every other coaxial component is a hollow tube of its own wall: a bulkhead's wall is its
    // radius.
    Bulkhead bulkhead;
    bulkhead.setOuterRadiusAutomatic(false);
    bulkhead.setOuterRadius(0.02);
    bulkhead.setLength(0.005);
    EXPECT_EQ(CoaxialGenerator::create(bulkhead, RenderQuality::LOW),
              TubeGenerator::create(0.02F, 0.02F, 0.005F, 24, false));

    LaunchLug lug;
    lug.setOuterRadius(0.004);
    lug.setThickness(0.0005);
    lug.setLength(0.03);
    EXPECT_EQ(CoaxialGenerator::create(lug, RenderQuality::LOW),
              TubeGenerator::create(0.004F,
                                    static_cast<float>(lug.getOuterRadius() - lug.getInnerRadius()),
                                    0.03F, 24, false));
}

TEST(CoaxialGenerator, RefusesAComponentThatIsNotCoaxial)
{
    const TrapezoidFinSet fins;
    EXPECT_THROW(static_cast<void>(CoaxialGenerator::create(fins, RenderQuality::LOW)), BugError);
}

}  // namespace
}  // namespace QtRocket
