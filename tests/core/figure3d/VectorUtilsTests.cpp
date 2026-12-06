#include "QtRocket/figure3d/VectorUtils.h"

#include <gtest/gtest.h>

#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/util/Coordinate.h"

namespace QtRocket
{
namespace
{

TEST(VectorUtils, CoordinateToVector3f)
{
    // Each double narrowed as Java's (float) cast: rounded to the nearest float.
    const Coordinate c{0.1, -2.2, 3.3, 0.5};
    EXPECT_EQ(Vector3f(0.1F, -2.2F, 3.3F), VectorUtils::coordinateToVector3f(c));
}

TEST(VectorUtils, CoordinateToVector4fTakesTheWeight)
{
    const Coordinate c{0.1, -2.2, 3.3, 0.5};
    EXPECT_EQ(Vector4f(0.1F, -2.2F, 3.3F, 0.5F), VectorUtils::coordinateToVector4f(c));
    EXPECT_EQ(Vector4f(1.0F, 0.0F, 0.0F, 0.0F), VectorUtils::coordinateToVector4f(Coordinate{1.0}));
}

}  // namespace
}  // namespace QtRocket
