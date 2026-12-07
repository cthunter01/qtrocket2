// massObjectRadius() and massObjectArcHeight(), OpenRocket's
// RocketComponentUtils.getMassObjectRadius and getMassObjectArcHeight (no JUnit test of their
// own: MassObjectGeneratorTest and the gui-pins family figure3d-meshes cover them through the
// meshes).

#include "QtRocket/figure3d/MassObjectRadius.h"

#include <cmath>
#include <memory>

#include <gtest/gtest.h>

#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

TEST(MassObjectRadius, ArcHeightIsTheSmallerOfLengthAndDiameterTimesTheFloatLiteral)
{
    // The float literal 0.35f widened to double, not 0.35.
    const MassComponent longObject(0.20, 0.03, 0.1);
    EXPECT_EQ(massObjectArcHeight(longObject), 0.06 * static_cast<double>(0.35F));
    EXPECT_NE(massObjectArcHeight(longObject), 0.06 * 0.35);

    const MassComponent shortObject(0.02, 0.03, 0.1);
    EXPECT_EQ(massObjectArcHeight(shortObject), 0.02 * static_cast<double>(0.35F));
}

TEST(MassObjectRadius, IsZeroAtBothEndsAndTheRadiusBetweenTheArcs)
{
    const MassComponent object(0.20, 0.03, 0.1);
    EXPECT_EQ(massObjectRadius(object, 0.0), 0.0);
    EXPECT_EQ(massObjectRadius(object, 0.20), 0.0);
    EXPECT_EQ(massObjectRadius(object, 0.1), 0.03);
    // Exactly at the arc's end: the radius (z < arc fails).
    const double arc = massObjectArcHeight(object);
    EXPECT_EQ(massObjectRadius(object, arc), 0.03);
}

TEST(MassObjectRadius, FollowsTheArcsAtTheEnds)
{
    const MassComponent object(0.20, 0.03, 0.1);
    const double        arc = massObjectArcHeight(object);

    // The fore end: (r - arc) + sqrt(arc^2 - (z - arc)^2), Java's order of operations.
    const double foreZ  = 0.005;
    const double foreZz = foreZ - arc;
    EXPECT_EQ(massObjectRadius(object, foreZ),
              (0.03 - arc) + std::sqrt((arc * arc) - (foreZz * foreZz)));

    // The aft end: zz = (z - length) + arc, symmetric to the fore end within rounding.
    const double aftZ  = 0.195;
    const double aftZz = (aftZ - 0.20) + arc;
    EXPECT_EQ(massObjectRadius(object, aftZ),
              (0.03 - arc) + std::sqrt((arc * arc) - (aftZz * aftZz)));
    EXPECT_NEAR(massObjectRadius(object, aftZ), massObjectRadius(object, foreZ), 1e-15);

    // Between the end and the arc's end the radius grows towards the full radius.
    EXPECT_LT(massObjectRadius(object, 0.001), massObjectRadius(object, 0.01));
    EXPECT_LT(massObjectRadius(object, 0.01), 0.03);
}

TEST(MassObjectRadius, TakesTheAutomaticRadiusOfTheParent)
{
    BodyTube   tube(0.3, 0.025, 0.001);
    Parachute& chute = tube.addChild(std::make_unique<Parachute>());
    chute.setRadiusAutomatic(true);

    // The body tube's inner radius, 0.024, in the middle; the arcs of the length that keeps the
    // packed volume at that radius. getRadius() stores both (getLength() alone would read the
    // length of the stored radius, as Java's does).
    static_cast<void>(chute.getRadius());
    const double length = chute.getLength();
    EXPECT_DOUBLE_EQ(massObjectRadius(chute, length / 2.0), 0.024);
    EXPECT_EQ(
        massObjectArcHeight(chute),
        MathUtil::javaMin(chute.getLength(), 2.0 * chute.getRadius()) * static_cast<double>(0.35F));
}

}  // namespace
}  // namespace QtRocket
