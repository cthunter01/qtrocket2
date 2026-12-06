#include "QtRocket/figure3d/TextureWrap.h"

#include <gtest/gtest.h>

#include "QtRocket/rocket/Decal.h"

// TextureWrap: the wrap of each decal edge mode, QtRocket's fix of OpenRocket bug 115 (Java wraps
// MIRROR and STICKER as GL_CLAMP_TO_EDGE).

namespace QtRocket
{
namespace
{

// Each edge mode as the Appearance tab names it.
TEST(TextureWrap, EachEdgeModeHasItsWrap)
{
    static_assert(textureWrapOf(Decal::EdgeMode::REPEAT) == TextureWrap::REPEAT);
    EXPECT_EQ(TextureWrap::REPEAT, textureWrapOf(Decal::EdgeMode::REPEAT));
    EXPECT_EQ(TextureWrap::MIRRORED_REPEAT, textureWrapOf(Decal::EdgeMode::MIRROR));
    EXPECT_EQ(TextureWrap::CLAMP_TO_EDGE, textureWrapOf(Decal::EdgeMode::CLAMP));
    EXPECT_EQ(TextureWrap::CLAMP_TO_BORDER, textureWrapOf(Decal::EdgeMode::STICKER));
}

// A sticker's border is transparent.
TEST(TextureWrap, TheStickersBorderIsTransparent)
{
    EXPECT_EQ(0.0F, kStickerBorderColor.at(0));
    EXPECT_EQ(0.0F, kStickerBorderColor.at(3));
}

TEST(TextureWrap, Names)
{
    EXPECT_EQ("REPEAT", textureWrapName(TextureWrap::REPEAT));
    EXPECT_EQ("MIRRORED_REPEAT", textureWrapName(TextureWrap::MIRRORED_REPEAT));
    EXPECT_EQ("CLAMP_TO_EDGE", textureWrapName(TextureWrap::CLAMP_TO_EDGE));
    EXPECT_EQ("CLAMP_TO_BORDER", textureWrapName(TextureWrap::CLAMP_TO_BORDER));
}

}  // namespace
}  // namespace QtRocket
