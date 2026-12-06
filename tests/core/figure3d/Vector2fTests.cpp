#include "QtRocket/figure3d/Vector2f.h"

#include <gtest/gtest.h>

namespace QtRocket
{
namespace
{

TEST(Vector2f, HoldsTwoFloats)
{
    EXPECT_EQ(Vector2f(0.0F, 0.0F), Vector2f());
    Vector2f v(0.25F, 0.75F);
    EXPECT_EQ(0.25F, v.x);
    EXPECT_EQ(0.75F, v.y);
    EXPECT_EQ(Vector2f(1.0F, -1.0F), v.set(1.0F, -1.0F));
    EXPECT_EQ(Vector2f(1.0F, -1.0F), Vector2f().set(v));
    static_assert(sizeof(Vector2f) == 2 * sizeof(float));
}

}  // namespace
}  // namespace QtRocket
