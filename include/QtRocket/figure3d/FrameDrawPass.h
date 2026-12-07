#pragma once

#include <cstdint>
#include <string_view>

namespace QtRocket
{

/// What the main shader writes for one geometry draw of the 3D view's frame (FramePlan::Draw): the
/// pin families' names of OpenRocket's TransparencyOutputMode (rendering/passes/
/// TransparencyOutputMode.java, which GeometryPass sets per draw). The core's name for it: the
/// GUI's TransparencyOutputMode (gui/figure3d, the shader's values) stays in the GUI, and Milestone
/// 6 run 3's renderer maps one to the other:
/// - OPAQUE -> SCENE_COLOR (GeometryPass.renderObject() in the scene colour);
/// - OPAQUE_TEXELS -> OPAQUE_TEXTURE_FRAGMENTS (the fully opaque texels of a translucent object,
///   with depth writes: GeometryPass.java:79-91, 152-160);
/// - TRANSPARENT -> ACCUMULATION, then REVEALAGE (the two geometry passes of the weighted blended
///   transparency, WeightedBlendedTransparency.render(): each TRANSPARENT draw runs once in each,
///   in the same order).
enum class FrameDrawPass : std::uint8_t
{
    OPAQUE,
    OPAQUE_TEXELS,
    TRANSPARENT,
};

/// The pins' name of @p pass: "OPAQUE", "OPAQUE_TEXELS" or "TRANSPARENT" (figure3d-materials'
/// "draws", README.md "figure3d-materials").
[[nodiscard]] constexpr std::string_view frameDrawPassName(FrameDrawPass pass) noexcept
{
    switch (pass)
    {
        case FrameDrawPass::OPAQUE:
            return "OPAQUE";
        case FrameDrawPass::OPAQUE_TEXELS:
            return "OPAQUE_TEXELS";
        case FrameDrawPass::TRANSPARENT:
            return "TRANSPARENT";
    }
    return "?";
}

}  // namespace QtRocket
