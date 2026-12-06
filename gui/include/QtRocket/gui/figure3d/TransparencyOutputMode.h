#pragma once

namespace QtRocket::Gui
{

/// What the main fragment shader writes for a geometry draw (OpenRocket's TransparencyOutputMode,
/// rendering/passes/TransparencyOutputMode.java): the uniform transparencyOutputMode of
/// MainShaderUniforms, whose values are fragment.glsl's OUTPUT_<mode> constants
/// (transparencyOutputModeShaderValue()). The geometry pass and the weighted blended
/// transparency (Milestone 6 run 3) choose it per draw.
enum class TransparencyOutputMode
{
    /// The colour of an opaque object (OUTPUT_SCENE_COLOR, 0).
    SCENE_COLOR,
    /// The weighted colour of a translucent one into the accumulation target (OUTPUT_ACCUMULATION,
    /// 1).
    ACCUMULATION,
    /// Its coverage into the revealage target (OUTPUT_REVEALAGE, 2).
    REVEALAGE,
    /// The opaque texels of a translucent object's texture, with depth writes
    /// (OUTPUT_OPAQUE_TEXTURE_FRAGMENTS, 3).
    OPAQUE_TEXTURE_FRAGMENTS,
};

/// The value of @p mode in the shader (TransparencyOutputMode.getShaderValue()).
[[nodiscard]] constexpr int transparencyOutputModeShaderValue(TransparencyOutputMode mode) noexcept
{
    switch (mode)
    {
        case TransparencyOutputMode::SCENE_COLOR:
            return 0;
        case TransparencyOutputMode::ACCUMULATION:
            return 1;
        case TransparencyOutputMode::REVEALAGE:
            return 2;
        case TransparencyOutputMode::OPAQUE_TEXTURE_FRAGMENTS:
            return 3;
    }
    return 0;
}

}  // namespace QtRocket::Gui
