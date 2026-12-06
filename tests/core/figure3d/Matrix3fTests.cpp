#include "QtRocket/figure3d/Matrix3f.h"

#include <array>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Matrix4f.h"

namespace QtRocket
{
namespace
{

TEST(Matrix3f, DefaultsToTheIdentity)
{
    const Matrix3f m;
    EXPECT_EQ((std::array<float, 9>{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F}),
              m.data());
}

TEST(Matrix3f, ColumnMajor)
{
    Matrix3f m;
    m.set(std::array<float, 9>{1.0F, 2.0F, 3.0F, 4.0F, 5.0F, 6.0F, 7.0F, 8.0F, 9.0F});
    EXPECT_EQ(1.0F, m.m00());
    EXPECT_EQ(2.0F, m.m01());
    EXPECT_EQ(3.0F, m.m02());
    EXPECT_EQ(4.0F, m.m10());
    EXPECT_EQ(5.0F, m.m11());
    EXPECT_EQ(6.0F, m.m12());
    EXPECT_EQ(7.0F, m.m20());
    EXPECT_EQ(8.0F, m.m21());
    EXPECT_EQ(9.0F, m.m22());
}

TEST(Matrix3f, SetTakesTheUpperLeftOfAMatrix4f)
{
    Matrix4f m4;
    m4.set(std::array<float, 16>{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    Matrix3f m;
    m.set(m4);
    EXPECT_EQ((std::array<float, 9>{1, 2, 3, 5, 6, 7, 9, 10, 11}), m.data());
}

}  // namespace
}  // namespace QtRocket
