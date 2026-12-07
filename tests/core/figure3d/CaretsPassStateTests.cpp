// CaretsPassState (Milestone 6, run 2, part M2): the CPU part of OpenRocket's CaretsPass, the
// rules of CaretsPass.setPositions(), resize(), setDisplayScale() and render()'s uniforms
// (CaretsPass.java:129-137, 177-220) and RocketPanel.updateExtras()'s call (RocketPanel.java:
// 1535-1540). OpenRocket has no test of them (CaretsPass needs a GL context); CaretsPassTest's
// premise is tests/core/aero/carets_pass_tests.cpp's.

#include "QtRocket/figure3d/CaretsPassState.h"

#include <limits>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/CGCaretGenerator.h"
#include "QtRocket/figure3d/CPCaretGenerator.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/mass/MassCalculator.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{
namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// A CG of 0.5 kg and a CP of CNa 3, on the axis.
constexpr Coordinate kCg(0.3, 0.0, 0.0, 0.5);
constexpr Coordinate kCp(0.4, 0.0, 0.0, 3.0);

TEST(CaretsPassState, MakesBothMeshesAtItsQualityAndStartsWithoutCarets)
{
    const CaretsPassState state(RenderQuality::MEDIUM);
    EXPECT_EQ(state.quality(), RenderQuality::MEDIUM);
    EXPECT_EQ(state.cgMesh(), CGCaretGenerator::create(RenderQuality::MEDIUM));
    EXPECT_EQ(state.cpMesh(), CPCaretGenerator::create(RenderQuality::MEDIUM));
    EXPECT_EQ(&state.mesh(CaretsPassState::Caret::CG), &state.cgMesh());
    EXPECT_EQ(&state.mesh(CaretsPassState::Caret::CP), &state.cpMesh());

    // Java's CaretPositions(null, null, false): nothing to draw until a host gives positions.
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());
    EXPECT_TRUE(state.draws().empty());

    EXPECT_EQ(state.viewportHeight(), 1);
    EXPECT_EQ(state.displayScale(), 1.0F);
    EXPECT_EQ(state.fixedScaleFactor(), 21.0F);
}

TEST(CaretsPassState, PlacesTheCaretsAtWorldScaleInTheRocketsFrame)
{
    CaretsPassState state(RenderQuality::LOW);
    // An off-axis CG: z is not flipped (Java's CaretsPass does not flip it, the mesh builder's
    // model matrices do).
    state.setPositions(Coordinate(0.3, 0.01, 0.1, 0.5), Coordinate(0.4, -0.02, 0.0, 3.0));
    ASSERT_TRUE(state.cgPosition().has_value());
    ASSERT_TRUE(state.cpPosition().has_value());
    EXPECT_EQ(state.cgPosition().value_or(Vector3f()),
              Vector3f(static_cast<float>(0.3) * 20.0F, static_cast<float>(0.01) * 20.0F,
                       static_cast<float>(0.1) * 20.0F));
    EXPECT_EQ(state.cpPosition().value_or(Vector3f()),
              Vector3f(static_cast<float>(0.4) * 20.0F, static_cast<float>(-0.02) * 20.0F, 0.0F));
    EXPECT_GT(state.cgPosition().value_or(Vector3f()).z, 0.0F);
}

TEST(CaretsPassState, NarrowsToFloatBeforeItScales)
{
    // VectorUtils.coordinateToVector3f(cg).mul(WORLD_SCALE): (float) 0.457 * 20f in float, which
    // is not (float) (0.457 * 20).
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(Coordinate(0.457, 0.0, 0.0, 0.5), kCp);
    EXPECT_EQ(state.cgPosition().value_or(Vector3f()).x, static_cast<float>(0.457) * 20.0F);
    EXPECT_NE(state.cgPosition().value_or(Vector3f()).x, static_cast<float>(0.457 * 20.0));
}

TEST(CaretsPassState, DrawsTheCgOnlyAboveTheMinimumMass)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(kCg.setWeight(MassCalculator::kMinMass), kCp);
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_TRUE(state.cpPosition().has_value());

    state.setPositions(kCg.setWeight(MassCalculator::kMinMass * 2.0), kCp);
    EXPECT_TRUE(state.cgPosition().has_value());

    state.setPositions(kCg.setWeight(0.0), kCp);
    EXPECT_FALSE(state.cgPosition().has_value());
}

TEST(CaretsPassState, DrawsTheCpOnlyAboveEpsilon)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(kCg, kCp.setWeight(MathUtil::kEpsilon));
    EXPECT_TRUE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());

    state.setPositions(kCg, kCp.setWeight(MathUtil::kEpsilon * 2.0));
    EXPECT_TRUE(state.cpPosition().has_value());

    // getWorstCP()'s sentinel of a design without lift: x at Double.MAX_VALUE, weight 0.
    state.setPositions(kCg, Coordinate(std::numeric_limits<double>::max(), 0.0, 0.0, 0.0));
    EXPECT_FALSE(state.cpPosition().has_value());
}

TEST(CaretsPassState, DrawsNoCaretWithANaN)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(kCg.setX(kNaN), kCp.setY(kNaN));
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());

    state.setPositions(kCg.setZ(kNaN), kCp.setWeight(kNaN));
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());

    state.setPositions(kCg.setWeight(kNaN), kCp.setX(kNaN));
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());
}

TEST(CaretsPassState, ReplacesThePositionsEachTime)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(kCg, kCp);
    state.setPositions(Coordinate(kNaN, kNaN), kCp.setX(0.5));
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_EQ(state.cpPosition().value_or(Vector3f()),
              Vector3f(static_cast<float>(0.5) * 20.0F, 0.0F, 0.0F));
}

TEST(CaretsPassState, GivesTheDesignsCaretsOnlyWhenItHasALength)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositionsOfDesign(kCg, kCp, 0.5);
    EXPECT_TRUE(state.cgPosition().has_value());
    EXPECT_TRUE(state.cpPosition().has_value());

    state.setPositionsOfDesign(kCg, kCp, 0.0);
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());

    state.setPositionsOfDesign(kCg, kCp, 0.5);
    state.setPositionsOfDesign(kCg, kCp, kNaN);
    EXPECT_FALSE(state.cgPosition().has_value());
    EXPECT_FALSE(state.cpPosition().has_value());

    state.setPositionsOfDesign(kCg, kCp, -1.0);
    EXPECT_TRUE(state.draws().empty());
}

TEST(CaretsPassState, DrawsTheCgFirstThenTheCp)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setPositions(kCg, kCp);
    const std::vector<CaretsPassState::Draw> both = state.draws();
    ASSERT_EQ(both.size(), 2U);
    EXPECT_EQ(both.front().caret, CaretsPassState::Caret::CG);
    EXPECT_EQ(both.front().center, state.cgPosition().value_or(Vector3f()));
    EXPECT_EQ(both.back().caret, CaretsPassState::Caret::CP);
    EXPECT_EQ(both.back().center, state.cpPosition().value_or(Vector3f()));

    state.setPositions(kCg.setWeight(0.0), kCp);
    const std::vector<CaretsPassState::Draw> cpOnly = state.draws();
    ASSERT_EQ(cpOnly.size(), 1U);
    EXPECT_EQ(cpOnly.front().caret, CaretsPassState::Caret::CP);
}

TEST(CaretsPassState, KeepsTheViewportHeightOfAtLeastOne)
{
    CaretsPassState state(RenderQuality::LOW);
    state.resize(640, 480);
    EXPECT_EQ(state.viewportHeight(), 480);
    state.resize(640, 0);
    EXPECT_EQ(state.viewportHeight(), 1);
    state.resize(640, -7);
    EXPECT_EQ(state.viewportHeight(), 1);
}

TEST(CaretsPassState, CountsADisplayScaleNotAboveZeroAsOne)
{
    CaretsPassState state(RenderQuality::LOW);
    state.setDisplayScale(2.0F);
    EXPECT_EQ(state.displayScale(), 2.0F);
    EXPECT_EQ(state.fixedScaleFactor(), 42.0F);
    state.setDisplayScale(1.25F);
    EXPECT_EQ(state.fixedScaleFactor(), 21.0F * 1.25F);
    state.setDisplayScale(0.0F);
    EXPECT_EQ(state.displayScale(), 1.0F);
    state.setDisplayScale(-2.0F);
    EXPECT_EQ(state.displayScale(), 1.0F);
    state.setDisplayScale(std::numeric_limits<float>::quiet_NaN());
    EXPECT_EQ(state.displayScale(), 1.0F);
}

TEST(CaretsPassState, SetsTheFramesUniformsAsCaretsPassRenderDoes)
{
    CaretsPassState                      state(RenderQuality::LOW);
    VisualEffectsSettings                effects;
    const CaretsPassState::FrameUniforms defaults = state.frameUniforms(effects);
    EXPECT_EQ(defaults.scaleWithView, 0.0F);
    EXPECT_EQ(defaults.fixedScaleFactor, 21.0F);
    EXPECT_EQ(defaults.viewportHeight, 1.0F);

    effects.setCaretScaleWithView(true);
    state.resize(800, 600);
    state.setDisplayScale(2.0F);
    const CaretsPassState::FrameUniforms scaled = state.frameUniforms(effects);
    EXPECT_EQ(scaled.scaleWithView, 1.0F);
    EXPECT_EQ(scaled.fixedScaleFactor, 42.0F);
    EXPECT_EQ(scaled.viewportHeight, 600.0F);
}

}  // namespace
}  // namespace QtRocket
