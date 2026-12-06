#include "QtRocket/figure3d/Material3D.h"

#include <cmath>
#include <limits>
#include <optional>

#include <gtest/gtest.h>

#include "QtRocket/figure3d/ColorSpace.h"
#include "QtRocket/figure3d/TextureSource.h"
#include "QtRocket/figure3d/TextureTransform.h"
#include "QtRocket/figure3d/Vector3f.h"
#include "QtRocket/rocket/Decal.h"

// Material3D (OpenRocket's figure3d/materials/Appearance3D, which no JUnit test covers on its
// own). Its defaults and clamps are compared with OpenRocket's in
// figure3d_material_model_probe_tests.cpp ("== material"); these pin them by hand.

namespace QtRocket
{
namespace
{

// Java's new Appearance3D(): white, lit, SOLID, shine 0.5, roughness 0, opaque, no texture, Java's
// STRETCH (CLAMP here), the default transform.
TEST(Material3D, Defaults)
{
    const Material3D material;
    EXPECT_EQ(Vector3f(1.0F, 1.0F, 1.0F), material.getColor());
    EXPECT_FALSE(material.isUnlit());
    EXPECT_EQ(Material3D::RenderStyle::SOLID, material.getStyle());
    EXPECT_EQ(0.5F, material.getShine());
    EXPECT_EQ(0.0F, material.getRoughnessAmount());
    EXPECT_EQ(1.0F, material.getOpacity());
    EXPECT_FALSE(material.isOpacityAffectsTexture());
    EXPECT_FALSE(material.getTextureSource().has_value());
    EXPECT_EQ(Decal::EdgeMode::CLAMP, material.getEdgeMode());
    EXPECT_EQ(TextureTransform(), material.getTextureTransform());
    EXPECT_EQ(Material3D(), Material3D(Vector3f(1.0F, 1.0F, 1.0F)));
}

// The colour is given in sRGB and kept linear.
TEST(Material3D, TheColourIsKeptLinear)
{
    Material3D material(Vector3f(1.0F, 0.3F, 0.3F));
    EXPECT_EQ(ColorSpace::srgbToLinear(Vector3f(1.0F, 0.3F, 0.3F)), material.getColor());
    material.setColor(Vector3f(0.0F, 0.5F, 1.0F));
    EXPECT_EQ(ColorSpace::srgbToLinear(Vector3f(0.0F, 0.5F, 1.0F)), material.getColor());
}

// Shine, roughness and opacity are clamped to [0, 1] as MathUtil.clamp(float): a NaN and -0
// stay, the infinities clamp.
TEST(Material3D, ShineRoughnessAndOpacityAreClamped)
{
    Material3D material;
    material.setShine(1.5F);
    material.setRoughnessAmount(-1.0F);
    material.setOpacity(std::numeric_limits<float>::infinity());
    EXPECT_EQ(1.0F, material.getShine());
    EXPECT_EQ(0.0F, material.getRoughnessAmount());
    EXPECT_EQ(1.0F, material.getOpacity());
    material.setShine(std::numeric_limits<float>::quiet_NaN());
    material.setOpacity(-0.0F);
    EXPECT_TRUE(std::isnan(material.getShine()));
    EXPECT_TRUE(std::signbit(material.getOpacity()));
}

// clearTexture() forgets the image only (Java also keeps the mode and transform).
TEST(Material3D, ClearTextureForgetsTheImage)
{
    Material3D material;
    material.setTextureSource(TextureSource{.kind = TextureSource::Kind::BUILT_IN,
                                            .name = "/datafiles/textures/wood.jpg"});
    material.setEdgeMode(Decal::EdgeMode::STICKER);
    material.setRenderStyle(Material3D::RenderStyle::TEXTURED);
    material.getTextureTransform().setRotation(1.0F);
    material.clearTexture();
    EXPECT_FALSE(material.getTextureSource().has_value());
    EXPECT_EQ(Decal::EdgeMode::STICKER, material.getEdgeMode());
    EXPECT_EQ(Material3D::RenderStyle::TEXTURED, material.getStyle());
    EXPECT_EQ(1.0F, material.getTextureTransform().getRotation());
}

}  // namespace
}  // namespace QtRocket
