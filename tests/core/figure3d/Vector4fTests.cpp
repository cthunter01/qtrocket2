#include "QtRocket/figure3d/Vector4f.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{
namespace
{

TEST(Vector4f, DefaultsToTheOrigin)
{
    // new Vector4f() is (0, 0, 0, 1).
    EXPECT_EQ(Vector4f(0.0F, 0.0F, 0.0F, 1.0F), Vector4f());
    Vector4f v;
    EXPECT_EQ(Vector4f(1.0F, 2.0F, 3.0F, 4.0F), v.set(1.0F, 2.0F, 3.0F, 4.0F));
    EXPECT_EQ(Vector4f(1.0F, 2.0F, 3.0F, 4.0F), Vector4f().set(v));
}

TEST(Vector4f, DivMultipliesByTheReciprocal)
{
    Vector4f    v(1.0F, 2.0F, 3.0F, 4.0F);
    const float inverse = 1.0F / 3.0F;
    EXPECT_EQ(Vector4f(1.0F * inverse, 2.0F * inverse, 3.0F * inverse, 4.0F * inverse),
              v.div(3.0F));
    Vector4f dest;
    EXPECT_EQ(Vector4f(0.5F, 1.0F, 1.5F, 2.0F), Vector4f(1.0F, 2.0F, 3.0F, 4.0F).div(2.0F, dest));
}

TEST(Vector4f, ThroughMatricesByTheirProperties)
{
    Matrix4f translation;
    translation.translation(1.0F, 2.0F, 3.0F);
    Vector4f point(1.0F, 1.0F, 1.0F, 1.0F);
    EXPECT_EQ(Vector4f(2.0F, 3.0F, 4.0F, 1.0F), point.mul(translation));
    Vector4f direction(1.0F, 1.0F, 1.0F, 0.0F);
    EXPECT_EQ(Vector4f(1.0F, 1.0F, 1.0F, 0.0F), direction.mul(translation));

    Matrix4f affine;
    affine.translate(1.0F, 2.0F, 3.0F).scale(2.0F, 3.0F, 4.0F);
    Vector4f a(1.0F, 1.0F, 1.0F, 1.0F);
    EXPECT_EQ(Vector4f(3.0F, 5.0F, 7.0F, 1.0F), a.mul(affine));

    Matrix4f projection;
    projection.setPerspective(1.5F, 1.0F, 1.0F, 10.0F);
    Vector4f onNear(0.0F, 0.0F, -1.0F, 1.0F);
    projection.transform(onNear);
    EXPECT_EQ(1.0F, onNear.w);
    EXPECT_FLOAT_EQ(-1.0F, onNear.z / onNear.w);
}

}  // namespace
}  // namespace QtRocket
