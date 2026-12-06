#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "QtRocket/rocket/Decal.h"

namespace QtRocket
{

/// How a decal's texture is wrapped outside the image (S and T alike): the GL wrap mode the
/// renderer sets for a bound texture (GL_REPEAT, GL_MIRRORED_REPEAT, GL_CLAMP_TO_EDGE,
/// GL_CLAMP_TO_BORDER). The core names it; the GUI maps it to GL's constants.
enum class TextureWrap : std::uint8_t
{
    REPEAT,
    MIRRORED_REPEAT,
    CLAMP_TO_EDGE,
    /// With the border colour kStickerBorderColor.
    CLAMP_TO_BORDER,
};

/// The wrap of a decal's edge mode, as the Appearance tab names it: "Repeat" REPEAT, "Repeat &
/// Mirror" MIRRORED_REPEAT, "Clamp Edge Pixels" CLAMP_TO_EDGE, "Sticker" CLAMP_TO_BORDER.
///
/// OpenRocket bug 115, fixed here: OpenRocket's Appearance3D keeps two texture modes, REPEAT for
/// a decal whose edge mode is REPEAT and STRETCH for any other (AppearanceFactory.java:231-235),
/// and its binder wraps STRETCH as GL_CLAMP_TO_EDGE (DefaultMaterialBinder.java:117-119), so
/// "Repeat & Mirror" and "Sticker" are drawn as "Clamp Edge Pixels". OpenRocket's earlier renderer
/// (removed in its commit 710b8c896) wrapped them as GL_MIRRORED_REPEAT and GL_CLAMP_TO_BORDER, as
/// QtRocket does.
[[nodiscard]] constexpr TextureWrap textureWrapOf(Decal::EdgeMode mode) noexcept
{
    switch (mode)
    {
        case Decal::EdgeMode::REPEAT:
            return TextureWrap::REPEAT;
        case Decal::EdgeMode::MIRROR:
            return TextureWrap::MIRRORED_REPEAT;
        case Decal::EdgeMode::CLAMP:
            return TextureWrap::CLAMP_TO_EDGE;
        case Decal::EdgeMode::STICKER:
            return TextureWrap::CLAMP_TO_BORDER;
    }
    return TextureWrap::CLAMP_TO_EDGE;
}

/// The border colour (r, g, b, a) of CLAMP_TO_BORDER (a "Sticker"): transparent, so the paint shows
/// outside the image (the shader mixes paint and texture by the texture's alpha, fragment.glsl).
/// OpenRocket's earlier renderer gave the border the paint's colour, which its fixed-function
/// blending needed; the shader's alpha mix makes a transparent border the same picture (bug 115).
inline constexpr std::array<float, 4> kStickerBorderColor{0.0F, 0.0F, 0.0F, 0.0F};

/// The constant's name, e.g. "MIRRORED_REPEAT" (GL's name without "GL_").
[[nodiscard]] std::string_view textureWrapName(TextureWrap wrap) noexcept;

}  // namespace QtRocket
