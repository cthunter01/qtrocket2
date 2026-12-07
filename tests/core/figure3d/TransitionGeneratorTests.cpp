// TransitionGenerator (Milestone 6, run 2, part G1): the profiles of the transition shapes and the
// segment count. The comparisons with OpenRocket's meshes of transitions and nose cones are
// tube_generators_golden_tests.cpp's.

#include "QtRocket/figure3d/TransitionGenerator.h"

#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"

namespace QtRocket
{
namespace
{

/// A free-standing transition of @p shape and parameter @p parameter from a fore radius of 0.02 m
/// to an aft radius of @p aftRadius, 0.05 m long, 2 mm thick.
void shapeTransition(Transition& transition, TransitionShape shape, double parameter,
                     double aftRadius)
{
    transition.setForeRadiusAutomatic(false);
    transition.setForeRadius(0.02);
    transition.setAftRadiusAutomatic(false);
    transition.setAftRadius(aftRadius);
    transition.setLength(0.05);
    transition.setShapeType(shape);
    transition.setShapeParameter(parameter);
    transition.setThickness(0.002);
}

/// Whether a transition of @p shape and @p parameter is a straight cone.
[[nodiscard]] bool isConical(TransitionShape shape, double parameter)
{
    Transition transition;
    shapeTransition(transition, shape, parameter, 0.03);
    return TransitionGenerator::isConical(transition);
}

TEST(TransitionGenerator, TakesFourShapesForAStraightCone)
{
    EXPECT_TRUE(isConical(TransitionShape::CONICAL, 0.0));
    EXPECT_TRUE(isConical(TransitionShape::OGIVE, 0.0));
    EXPECT_FALSE(isConical(TransitionShape::OGIVE, 1.0));
    EXPECT_TRUE(isConical(TransitionShape::POWER, 1.0));
    EXPECT_FALSE(isConical(TransitionShape::POWER, 0.5));
    EXPECT_TRUE(isConical(TransitionShape::PARABOLIC, 0.0));
    EXPECT_FALSE(isConical(TransitionShape::PARABOLIC, 0.5));
    EXPECT_FALSE(isConical(TransitionShape::ELLIPSOID, 0.0));
    EXPECT_FALSE(isConical(TransitionShape::HAACK, 0.0));
}

TEST(TransitionGenerator, GivesAStraightConeTwoProfilePoints)
{
    Transition transition;
    shapeTransition(transition, TransitionShape::CONICAL, 0.0, 0.03);
    const std::vector<TubeGenerator::RadiusPoint> profile =
        TransitionGenerator::profileOf(transition);
    ASSERT_EQ(profile.size(), 2U);
    EXPECT_EQ(profile[0].position, 0.0F);
    EXPECT_EQ(profile[0].radius, 0.02F);
    EXPECT_EQ(profile[1].position, 1.0F);
    EXPECT_EQ(profile[1].radius, 0.03F);
}

TEST(TransitionGenerator, BiasesACurvedProfileTowardsItsTip)
{
    // Widening aft, the tip is fore: t^2. Narrowing aft, it is aft: 1 - (1 - t)^2.
    Transition widening;
    shapeTransition(widening, TransitionShape::ELLIPSOID, 0.0, 0.03);
    const std::vector<TubeGenerator::RadiusPoint> fore = TransitionGenerator::profileOf(widening);
    ASSERT_EQ(fore.size(), 31U);
    // (float) Math.pow((float) 1 / 30, 2.0): the float squared in double, rounded to float.
    const auto linear = static_cast<double>(1.0F / 30.0F);
    EXPECT_EQ(fore[1].position, static_cast<float>(linear * linear));
    EXPECT_EQ(fore[15].position, 0.25F);
    EXPECT_EQ(fore[30].position, 1.0F);
    EXPECT_EQ(fore[15].radius,
              static_cast<float>(widening.getRadius(static_cast<double>(0.25F) * 0.05)));

    Transition narrowing;
    shapeTransition(narrowing, TransitionShape::ELLIPSOID, 0.0, 0.01);
    const std::vector<TubeGenerator::RadiusPoint> aft = TransitionGenerator::profileOf(narrowing);
    ASSERT_EQ(aft.size(), 31U);
    EXPECT_EQ(aft[0].position, 0.0F);
    EXPECT_EQ(aft[15].position, 0.75F);
    EXPECT_EQ(aft[30].position, 1.0F);
}

TEST(TransitionGenerator, TakesTheComplexSegmentCount)
{
    // A hollow straight cone without shoulders: 12 n + 4 vertices, n = 24, 32, 48.
    Transition transition;
    shapeTransition(transition, TransitionShape::CONICAL, 0.0, 0.03);
    EXPECT_EQ(TransitionGenerator::create(transition, RenderQuality::LOW).vertices().size(), 292U);
    EXPECT_EQ(TransitionGenerator::create(transition, RenderQuality::MEDIUM).vertices().size(),
              388U);
    EXPECT_EQ(TransitionGenerator::create(transition, RenderQuality::HIGH).vertices().size(), 580U);
}

TEST(TransitionGenerator, BuildsTheShouldersOfANoseCone)
{
    // A nose cone's shoulder is its aft shoulder; the tip has no cap, the base none either (its
    // shoulder's connector closes it).
    NoseCone nose(TransitionShape::CONICAL, 0.1, 0.02);
    nose.setShoulderRadius(0.019);
    nose.setShoulderLength(0.02);
    nose.setShoulderThickness(0.001);
    nose.setShoulderCapped(true);
    const Mesh mesh = TransitionGenerator::create(nose, RenderQuality::LOW);
    // Walls 2 x 2 (n + 1), the connectors 2 x 4 n, the shoulder's tube 4 (n + 1) and its unused
    // fore ring cap 4 n and aft ring cap 4 n, its two filled caps 2 (n + 2).
    constexpr std::size_t kN = 24;
    EXPECT_EQ(mesh.vertices().size(),
              (4 * (kN + 1)) + (8 * kN) + (4 * (kN + 1)) + (8 * kN) + (2 * (kN + 2)));
    EXPECT_FLOAT_EQ(mesh.boundsMax().x, 0.05F + 0.02F);
}

}  // namespace
}  // namespace QtRocket
