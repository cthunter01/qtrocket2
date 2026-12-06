#include "QtRocket/figure3d/Light.h"

#include <cmath>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/LightType.h"
#include "QtRocket/figure3d/Vector3f.h"

// Light: a directional or point light of the 3D view (OpenRocket's scene/graph/Light). The probe
// tools/openrocket-probes/figure3d-light pins its values against Java's
// (figure3d_light_probe_tests.cpp); these tests state the rules.

namespace QtRocket
{
namespace
{

[[nodiscard]] Vector3f normalized(float x, float y, float z)
{
    Vector3f v{x, y, z};
    v.normalize();
    return v;
}

// directional(): the direction normalized, white, at the origin.
TEST(Light, DirectionalIsNormalizedAndWhite)
{
    const Light light = Light::directional(-0.5F, -1.0F, -0.5F);
    EXPECT_EQ(LightType::DIRECTIONAL, light.getType());
    EXPECT_EQ(normalized(-0.5F, -1.0F, -0.5F), light.getDirection());
    EXPECT_EQ((Vector3f{0.0F, 0.0F, 0.0F}), light.getPosition());
    EXPECT_EQ((Vector3f{1.0F, 1.0F, 1.0F}), light.getColor());
}

// directional() of a zero vector: NaN, as Java's normalize() gives.
TEST(Light, DirectionalOfAZeroVectorIsNaN)
{
    const Light light = Light::directional(0.0F, 0.0F, 0.0F);
    EXPECT_TRUE(std::isnan(light.getDirection().x));
    EXPECT_TRUE(std::isnan(light.getDirection().y));
    EXPECT_TRUE(std::isnan(light.getDirection().z));
}

// point(): the position and colour as they are, no direction.
TEST(Light, PointKeepsItsPositionAndColor)
{
    const Light light = Light::point(Vector3f{1.0F, -2.0F, 3.5F}, Vector3f{0.5F, 0.25F, 2.0F});
    EXPECT_EQ(LightType::POINT, light.getType());
    EXPECT_EQ((Vector3f{1.0F, -2.0F, 3.5F}), light.getPosition());
    EXPECT_EQ((Vector3f{0.0F, 0.0F, 0.0F}), light.getDirection());
    EXPECT_EQ((Vector3f{0.5F, 0.25F, 2.0F}), light.getColor());
}

// setDirection() normalizes, whatever the type; setPosition() and setColor() store as they are.
TEST(Light, SettersAsJava)
{
    Light light = Light::directional(0.0F, -1.0F, 0.0F);
    light.setDirection(3.0F, 4.0F, 0.0F);
    EXPECT_EQ(normalized(3.0F, 4.0F, 0.0F), light.getDirection());
    light.setPosition(4.0F, 5.0F, -6.0F);
    EXPECT_EQ((Vector3f{4.0F, 5.0F, -6.0F}), light.getPosition());
    light.setColor(0.1F, 0.2F, 3.0F);
    EXPECT_EQ((Vector3f{0.1F, 0.2F, 3.0F}), light.getColor());

    Light point = Light::point(Vector3f{1.0F, 2.0F, 3.0F}, Vector3f{1.0F});
    point.setDirection(0.0F, 0.0F, 2.0F);
    EXPECT_EQ((Vector3f{0.0F, 0.0F, 1.0F}), point.getDirection());
}

// The shader's values of the types (fragment.glsl: LIGHT_DIRECTIONAL 0, LIGHT_POINT 1).
TEST(Light, TypeShaderValues)
{
    EXPECT_EQ(0, lightTypeShaderValue(LightType::DIRECTIONAL));
    EXPECT_EQ(1, lightTypeShaderValue(LightType::POINT));
}

// A value: a copy equals its original; another type, colour, position or direction does not.
TEST(Light, EqualityComparesTheValues)
{
    const Light light = Light::directional(1.0F, 0.0F, 0.0F);
    const Light copy  = light;
    EXPECT_EQ(light, copy);
    EXPECT_NE(light, Light::directional(0.0F, 1.0F, 0.0F));
    Light coloured = light;
    coloured.setColor(0.5F, 0.5F, 0.5F);
    EXPECT_NE(light, coloured);
    EXPECT_NE(Light::point(Vector3f{}, Vector3f{1.0F}), Light::directional(0.0F, 0.0F, 0.0F));
}

}  // namespace
}  // namespace QtRocket
