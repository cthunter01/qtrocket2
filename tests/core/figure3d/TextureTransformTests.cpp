#include "QtRocket/figure3d/TextureTransform.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix4f.h"

// TextureTransform (OpenRocket's figure3d/materials/TextureTransform, which no JUnit test
// covers). The pin of the M6 rendering scout (rendering.txt section 2, from its
// Material3DProbe): a decal with offset (0.1, 0.2), centre (0.5, 0.5), scale (2, 3) and rotation
// 0.3 gives the rows [m00 m10 m30 | m01 m11 m31] = [1.910673 -0.886561 0.132224 | 0.591040
// 2.866009 -3.214784], and a fin set's (not scaled from the top) [-1.910673 0.886561 1.156337 |
// -0.591041 -2.866009 0.242266], six decimals. Every value of fourteen transforms is compared to
// the bit (or 1e-6 through sin and cos) in figure3d_material_model_probe_tests.cpp.

namespace QtRocket
{
namespace
{

constexpr float kSixDecimals = 5.0e-7F;

[[nodiscard]] TextureTransform scoutTransform()
{
    TextureTransform transform;
    transform.setOffset(0.1F, 0.2F);
    transform.setCenter(0.5F, 0.5F);
    transform.setScale(2.0F, 3.0F);
    transform.setRotation(0.3F);
    return transform;
}

// The scout's pin of a decal.
TEST(TextureTransform, ScoutsDecalTransform)
{
    const Matrix4f m = scoutTransform().transformMatrix();
    EXPECT_NEAR(1.910673F, m.m00(), kSixDecimals);
    EXPECT_NEAR(-0.886561F, m.m10(), kSixDecimals);
    EXPECT_NEAR(0.132224F, m.m30(), kSixDecimals);
    EXPECT_NEAR(0.591040F, m.m01(), kSixDecimals);
    EXPECT_NEAR(2.866009F, m.m11(), kSixDecimals);
    EXPECT_NEAR(-3.214784F, m.m31(), kSixDecimals);
}

// The scout's pin of a fin set's: a half turn about (0.5, 0.5) after the transform.
TEST(TextureTransform, ScoutsFinSetTransform)
{
    TextureTransform transform = scoutTransform();
    transform.setScaleFromTop(false);
    const Matrix4f m = transform.transformMatrix();
    EXPECT_NEAR(-1.910673F, m.m00(), kSixDecimals);
    EXPECT_NEAR(0.886561F, m.m10(), kSixDecimals);
    EXPECT_NEAR(1.156337F, m.m30(), kSixDecimals);
    EXPECT_NEAR(-0.591041F, m.m01(), kSixDecimals);
    EXPECT_NEAR(-2.866009F, m.m11(), kSixDecimals);
    EXPECT_NEAR(0.242266F, m.m31(), kSixDecimals);
}

// The defaults: no offset, centre (0, 0), scale 1, no rotation, from the top; the matrix of the
// defaults is the identity (the two flips cancel), affine and orthonormal as JOML's.
TEST(TextureTransform, Defaults)
{
    const TextureTransform transform;
    EXPECT_EQ(0.0F, transform.getOffset().x);
    EXPECT_EQ(0.0F, transform.getCenter().y);
    EXPECT_EQ(1.0F, transform.getScale().x);
    EXPECT_EQ(1.0F, transform.getScale().y);
    EXPECT_EQ(0.0F, transform.getRotation());
    EXPECT_TRUE(transform.isScaleFromTop());
    const Matrix4f m = transform.transformMatrix();
    EXPECT_EQ(1.0F, m.m00());
    EXPECT_EQ(1.0F, m.m11());
    EXPECT_EQ(0.0F, m.m30());
    EXPECT_EQ(Matrix4f::kPropertyAffine | Matrix4f::kPropertyOrthonormal, m.properties());
}

// getTransformMatrix() writes into its destination whatever it held and keeps no state.
TEST(TextureTransform, TheDestinationIsOverwritten)
{
    const TextureTransform transform = scoutTransform();
    Matrix4f               dest;
    dest.scaling(5.0F, 6.0F, 7.0F);
    EXPECT_EQ(&dest, &transform.getTransformMatrix(dest));
    EXPECT_EQ(transform.transformMatrix(), dest);
}

}  // namespace
}  // namespace QtRocket
