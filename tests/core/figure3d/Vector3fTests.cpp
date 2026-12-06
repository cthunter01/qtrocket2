#include "QtRocket/figure3d/Vector3f.h"

#include <cmath>
#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{
namespace
{

TEST(Vector3f, Construction)
{
    EXPECT_EQ(Vector3f(0.0F, 0.0F, 0.0F), Vector3f());
    EXPECT_EQ(Vector3f(2.5F, 2.5F, 2.5F), Vector3f(2.5F));
    Vector3f v(1.0F, 2.0F, 3.0F);
    EXPECT_EQ(Vector3f(4.0F, 5.0F, 6.0F), v.set(4.0F, 5.0F, 6.0F));
    EXPECT_EQ(Vector3f(), v.zero());
}

TEST(Vector3f, OperationsChangeTheVectorAndChain)
{
    // As in Java: new Vector3f(a).sub(b).normalize() changes the copy and returns it.
    Vector3f       v(3.0F, 0.0F, 4.0F);
    const Vector3f result = Vector3f(v).sub(Vector3f(0.0F, 0.0F, 4.0F)).mul(2.0F);
    EXPECT_EQ(Vector3f(6.0F, 0.0F, 0.0F), result);
    EXPECT_EQ(Vector3f(3.0F, 0.0F, 4.0F), v);
    EXPECT_EQ(&v, &v.add(1.0F, 1.0F, 1.0F));
    EXPECT_EQ(Vector3f(4.0F, 1.0F, 5.0F), v);
}

TEST(Vector3f, DestinationOverloadsLeaveThisAlone)
{
    const Vector3f a(1.0F, 2.0F, 3.0F);
    const Vector3f b(4.0F, 5.0F, 6.0F);
    Vector3f       dest;
    EXPECT_EQ(Vector3f(5.0F, 7.0F, 9.0F), a.add(b, dest));
    EXPECT_EQ(Vector3f(-3.0F, -3.0F, -3.0F), a.sub(b, dest));
    EXPECT_EQ(Vector3f(4.0F, 10.0F, 18.0F), a.mul(b, dest));
    EXPECT_EQ(Vector3f(-1.0F, -2.0F, -3.0F), a.negate(dest));
    EXPECT_EQ(Vector3f(-3.0F, 6.0F, -3.0F), a.cross(b, dest));
    EXPECT_EQ(Vector3f(1.0F, 2.0F, 3.0F), a);
}

TEST(Vector3f, CrossIntoItself)
{
    // JOML computes every component before writing, so a vector crossed with itself is 0.
    Vector3f v(1.5F, -2.0F, 0.25F);
    EXPECT_EQ(Vector3f(0.0F, 0.0F, 0.0F), v.cross(v));
    Vector3f x(1.0F, 0.0F, 0.0F);
    EXPECT_EQ(Vector3f(0.0F, 0.0F, 1.0F), x.cross(0.0F, 1.0F, 0.0F));
}

TEST(Vector3f, LengthAndNormalize)
{
    const Vector3f v(3.0F, 4.0F, 12.0F);
    EXPECT_EQ(169.0F, v.lengthSquared());
    EXPECT_EQ(13.0F, v.length());
    EXPECT_EQ(13.0F, Vector3f::length(3.0F, 4.0F, 12.0F));
    EXPECT_EQ(169.0F, Vector3f::lengthSquared(3.0F, 4.0F, 12.0F));
    const Vector3f unit = Vector3f(0.0F, 0.0F, -2.0F).normalize();
    EXPECT_EQ(Vector3f(0.0F, 0.0F, -1.0F), unit);
}

TEST(Vector3f, NormalizingZeroGivesNaN)
{
    // 0 * (1 / sqrt(0)) = 0 * inf: NaN, as in Java.
    const Vector3f v = Vector3f().normalize();
    EXPECT_TRUE(std::isnan(v.x));
    EXPECT_TRUE(std::isnan(v.y));
    EXPECT_TRUE(std::isnan(v.z));
}

TEST(Vector3f, DivMultipliesByTheReciprocal)
{
    // JOML: x * (1 / s), which may differ in the last bit from x / s.
    const Vector3f v(1.0F, 2.0F, 3.0F);
    Vector3f       dest;
    v.div(3.0F, dest);
    const float inverse = 1.0F / 3.0F;
    EXPECT_EQ(1.0F * inverse, dest.x);
    EXPECT_EQ(2.0F * inverse, dest.y);
    EXPECT_EQ(3.0F * inverse, dest.z);
}

TEST(Vector3f, DotLerpAndFma)
{
    EXPECT_EQ(32.0F, Vector3f(1.0F, 2.0F, 3.0F).dot(Vector3f(4.0F, 5.0F, 6.0F)));
    EXPECT_EQ(Vector3f(2.5F, 5.0F, 7.5F),
              Vector3f(0.0F, 0.0F, 0.0F).lerp(Vector3f(10.0F, 20.0F, 30.0F), 0.25F));
    EXPECT_EQ(Vector3f(3.0F, 5.0F, 7.0F),
              Vector3f(1.0F, 1.0F, 1.0F).fma(2.0F, Vector3f(1.0F, 2.0F, 3.0F)));
}

TEST(Vector3f, MinAndMaxTakeTheOtherOnNaNAndEqualZeros)
{
    // JOML: x < v.x ? x : v.x (and >): a NaN on either side or two equal zeros give v's component.
    const float    nan = std::numeric_limits<float>::quiet_NaN();
    Vector3f       a(1.0F, nan, 0.0F);
    const Vector3f b(2.0F, 5.0F, -0.0F);
    Vector3f       minimum;
    a.min(b, minimum);
    EXPECT_EQ(1.0F, minimum.x);
    EXPECT_EQ(5.0F, minimum.y);
    EXPECT_TRUE(std::signbit(minimum.z));
    Vector3f maximum;
    a.max(b, maximum);
    EXPECT_EQ(2.0F, maximum.x);
    EXPECT_EQ(5.0F, maximum.y);
    EXPECT_TRUE(std::signbit(maximum.z));
    EXPECT_EQ(Vector3f(1.0F, 5.0F, -0.0F), a.min(b));
}

TEST(Vector3f, QuarterTurns)
{
    const Vector3f v(1.0F, 2.0F, 3.0F);
    Vector3f       dest;
    const float    quarter = 1.5707964F;
    v.rotateX(quarter, dest);
    EXPECT_NEAR(1.0, static_cast<double>(dest.x), 1e-6);
    EXPECT_NEAR(-3.0, static_cast<double>(dest.y), 1e-6);
    EXPECT_NEAR(2.0, static_cast<double>(dest.z), 1e-6);
    v.rotateY(quarter, dest);
    EXPECT_NEAR(3.0, static_cast<double>(dest.x), 1e-6);
    EXPECT_NEAR(2.0, static_cast<double>(dest.y), 1e-6);
    EXPECT_NEAR(-1.0, static_cast<double>(dest.z), 1e-6);
    v.rotateZ(quarter, dest);
    EXPECT_NEAR(-2.0, static_cast<double>(dest.x), 1e-6);
    EXPECT_NEAR(1.0, static_cast<double>(dest.y), 1e-6);
    EXPECT_NEAR(3.0, static_cast<double>(dest.z), 1e-6);
}

TEST(Vector3f, RotateAxisAlongACoordinateAxisIsThatRotation)
{
    // rotateAxis(angle, +-1, 0, 0) is rotateX(+-angle), and so on: the same bits.
    const Vector3f v(1.5F, -2.25F, 3.125F);
    Vector3f       viaAxis;
    Vector3f       direct;
    EXPECT_EQ(v.rotateX(0.9F, direct), v.rotateAxis(0.9F, 1.0F, 0.0F, 0.0F, viaAxis));
    EXPECT_EQ(v.rotateY(-0.9F, direct), v.rotateAxis(0.9F, 0.0F, -1.0F, 0.0F, viaAxis));
    EXPECT_EQ(v.rotateZ(0.9F, direct), v.rotateAxis(0.9F, 0.0F, 0.0F, 1.0F, viaAxis));
}

TEST(Vector3f, RotateAxisAboutADiagonal)
{
    // A third of a turn about (1, 1, 1) / sqrt(3) cycles the axes: x -> y -> z.
    const float k    = std::numbers::inv_sqrt3_v<float>;
    const float turn = 2.0943952F;
    Vector3f    dest;
    Vector3f(1.0F, 0.0F, 0.0F).rotateAxis(turn, k, k, k, dest);
    EXPECT_NEAR(0.0, static_cast<double>(dest.x), 1e-6);
    EXPECT_NEAR(1.0, static_cast<double>(dest.y), 1e-6);
    EXPECT_NEAR(0.0, static_cast<double>(dest.z), 1e-6);
}

TEST(Vector3f, ThroughMatrices)
{
    Matrix4f translation;
    translation.translation(1.0F, 2.0F, 3.0F);
    Vector3f p(1.0F, 1.0F, 1.0F);
    EXPECT_EQ(Vector3f(2.0F, 3.0F, 4.0F), p.mulPosition(translation));
    Vector3f d(1.0F, 1.0F, 1.0F);
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F), d.mulDirection(translation));
    Matrix4f scale;
    scale.scaling(2.0F, 3.0F, 4.0F);
    Vector3f q(1.0F, 1.0F, 1.0F);
    EXPECT_EQ(Vector3f(2.0F, 3.0F, 4.0F), q.mulProject(scale));
    const Matrix4f identity;
    Vector3f       dest(9.0F, 9.0F, 9.0F);
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F), Vector3f(1.0F, 1.0F, 1.0F).mulPosition(identity, dest));
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F), dest);
}

TEST(Vector3f, EqualsWithinADelta)
{
    const Vector3f a(1.0F, 2.0F, 3.0F);
    EXPECT_TRUE(a.equals(Vector3f(1.0F, 2.0F, 3.0F), 0.0F));
    EXPECT_TRUE(a.equals(Vector3f(1.0F, 2.0F, 3.0F + 1.0e-7F), 1.0e-6F));
    EXPECT_FALSE(a.equals(Vector3f(1.0F, 2.0F + 1.0e-5F, 3.0F), 1.0e-6F));
}

}  // namespace
}  // namespace QtRocket
