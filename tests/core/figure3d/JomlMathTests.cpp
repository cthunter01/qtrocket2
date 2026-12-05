#include "QtRocket/figure3d/JomlMath.h"

#include <bit>
#include <cmath>
#include <limits>

#include <gtest/gtest.h>

namespace QtRocket
{
namespace
{

TEST(JomlMath, FmaRoundsTheProductBeforeTheSum)
{
    // JOML's Math.fma without joml.useMathFma is a * b + c with two roundings. (1 + 2^-12)^2 = 1 +
    // 2^-11 + 2^-24 rounds to 1 + 2^-11 (a tie to even), so the sum with -(1 + 2^-11) is 0; a fused
    // multiply-add would keep 2^-24.
    const float a = 1.0F + std::ldexp(1.0F, -12);
    const float c = -(1.0F + std::ldexp(1.0F, -11));
    EXPECT_EQ(0.0F, JomlMath::fma(a, a, c));
    EXPECT_NE(0.0F, std::fma(a, a, c));
}

TEST(JomlMath, TrigonometryGoesThroughDouble)
{
    EXPECT_EQ(static_cast<float>(std::sin(0.5)), JomlMath::sin(0.5F));
    EXPECT_EQ(static_cast<float>(std::cos(0.5)), JomlMath::cos(0.5F));
    EXPECT_EQ(static_cast<float>(std::tan(0.5)), JomlMath::tan(0.5F));
    EXPECT_EQ(0.0F, JomlMath::sin(0.0F));
    EXPECT_EQ(1.0F, JomlMath::cos(0.0F));
}

TEST(JomlMath, CosFromSinTakesTheSignOfTheQuadrant)
{
    // sqrt(1 - sin^2), negative from pi/2 to 3 pi/2 (shifted by pi/2: from pi to 2 pi), in every
    // turn.
    EXPECT_GT(JomlMath::cosFromSin(JomlMath::sin(1.0F), 1.0F), 0.0F);
    EXPECT_LT(JomlMath::cosFromSin(JomlMath::sin(2.0F), 2.0F), 0.0F);
    EXPECT_LT(JomlMath::cosFromSin(JomlMath::sin(4.0F), 4.0F), 0.0F);
    EXPECT_GT(JomlMath::cosFromSin(JomlMath::sin(5.5F), 5.5F), 0.0F);
    EXPECT_GT(JomlMath::cosFromSin(JomlMath::sin(-0.5F), -0.5F), 0.0F);
    EXPECT_LT(JomlMath::cosFromSin(JomlMath::sin(-2.0F), -2.0F), 0.0F);
    EXPECT_LT(JomlMath::cosFromSin(JomlMath::sin(-4.0F), -4.0F), 0.0F);
    EXPECT_GT(JomlMath::cosFromSin(JomlMath::sin(7.0F), 7.0F), 0.0F);
    EXPECT_EQ(1.0F, JomlMath::cosFromSin(0.0F, 0.0F));
}

TEST(JomlMath, CosFromSinIsSqrtOfOneMinusSinSquared)
{
    // Not always the float of cos: at 1 radian JOML's value is one ulp above (float) Math.cos(1)
    // (the probe).
    const float sin = JomlMath::sin(1.0F);
    EXPECT_EQ(std::sqrt(1.0F - (sin * sin)), JomlMath::cosFromSin(sin, 1.0F));
}

TEST(JomlMath, CosFromSinOfAnyAngleIsDefined)
{
    // (int) (a / 2 pi) is Java's f2i: a NaN gives 0 and a huge angle saturates, where a plain cast
    // would be undefined (UBSan checks).
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_TRUE(std::isnan(JomlMath::cosFromSin(nan, nan)));
    const float huge = 1.0e30F;
    EXPECT_FALSE(std::isnan(JomlMath::cosFromSin(0.0F, huge)));
    EXPECT_FALSE(std::isnan(JomlMath::cosFromSin(0.0F, -huge)));
    // An infinite angle saturates too: inf - INT_MAX * 2 pi is inf, past pi, so -sqrt(1 - 0).
    const float infinity = std::numeric_limits<float>::infinity();
    EXPECT_EQ(-1.0F, JomlMath::cosFromSin(0.0F, infinity));
}

TEST(JomlMath, SquareRoots)
{
    EXPECT_EQ(2.0F, JomlMath::sqrt(4.0F));
    EXPECT_EQ(0.5F, JomlMath::invsqrt(4.0F));
    EXPECT_EQ(std::sqrt(2.0F), JomlMath::sqrt(2.0F));
    EXPECT_EQ(1.0F / std::sqrt(2.0F), JomlMath::invsqrt(2.0F));
    EXPECT_EQ(std::numeric_limits<float>::infinity(), JomlMath::invsqrt(0.0F));
}

TEST(JomlMath, AbsEqualsOne)
{
    EXPECT_TRUE(JomlMath::absEqualsOne(1.0F));
    EXPECT_TRUE(JomlMath::absEqualsOne(-1.0F));
    EXPECT_FALSE(JomlMath::absEqualsOne(std::nextafter(1.0F, 0.0F)));
    EXPECT_FALSE(JomlMath::absEqualsOne(std::nextafter(1.0F, 2.0F)));
    EXPECT_FALSE(JomlMath::absEqualsOne(0.0F));
    EXPECT_FALSE(JomlMath::absEqualsOne(std::numeric_limits<float>::quiet_NaN()));
}

TEST(JomlMath, EqualsAsRuntimeEquals)
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // The same Float.floatToIntBits: every NaN equals every NaN, whatever the delta.
    EXPECT_TRUE(JomlMath::equals(nan, nan, 0.0F));
    EXPECT_TRUE(JomlMath::equals(nan, std::bit_cast<float>(0x7fc00001U), 0.0F));
    EXPECT_FALSE(JomlMath::equals(nan, 1.0F, 1.0e9F));
    // Otherwise within the delta: 0 and -0 differ in bits but by 0.
    EXPECT_TRUE(JomlMath::equals(0.0F, -0.0F, 0.0F));
    EXPECT_TRUE(JomlMath::equals(1.0F, 1.5F, 0.5F));
    EXPECT_FALSE(JomlMath::equals(1.0F, 1.5F, 0.25F));
    const float infinity = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(JomlMath::equals(infinity, infinity, 0.0F));
}

TEST(JomlMath, Constants)
{
    EXPECT_EQ(static_cast<float>(3.141592653589793), JomlMath::kPi);
    EXPECT_EQ(static_cast<float>(6.283185307179586), JomlMath::kPiTimes2);
    EXPECT_EQ(static_cast<float>(1.5707963267948966), JomlMath::kPiOver2);
}

}  // namespace
}  // namespace QtRocket
