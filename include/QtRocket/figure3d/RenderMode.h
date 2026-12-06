#pragma once

#include <cstdint>

namespace QtRocket
{

/// How the 3D view draws the rocket (OpenRocket's DisplaySettings.RenderMode, same ordinals). The
/// design view's three 3D entries pick one each (RocketFigure3d.java:583-607): "3D Finished" is
/// FINISHED, "3D Unfinished" UNFINISHED and "3D Figure" XRAY.
enum class RenderMode : std::uint8_t
{
    /// The design's appearances: paints, textures and decals (DisplaySettings.DEFAULT_RENDER_MODE).
    FINISHED = 0,
    /// The components' class default appearances instead of the design's, body tubes see-through.
    UNFINISHED = 1,
    /// See-through body tubes and transitions (not nose cones) with back faces drawn, to examine
    /// what is inside.
    XRAY = 2,
};

}  // namespace QtRocket
