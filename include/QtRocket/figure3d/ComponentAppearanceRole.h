#pragma once

#include <cstdint>

#include "QtRocket/figure3d/SurfaceId.h"

namespace QtRocket
{

/// The material role of one part of a component's mesh, when its inside and outside are styled
/// apart (OpenRocket's AppearanceFactory.ComponentAppearanceRole, same ordinals): a scene object
/// draws one role of one component (ComponentAppearancesSnapshot::forRole()).
enum class ComponentAppearanceRole : std::uint8_t
{
    /// A tube's outside or a fin's left side.
    PRIMARY = 0,
    /// A tube's inside or a fin's right side (and the edges when they take the inside's look).
    SECONDARY = 1,
};

/// Whether a triangle of @p surfaceId belongs to the SECONDARY role of a component whose inside and
/// outside are separate (RocketMeshBuilder.usesSecondaryAppearance(), RocketMeshBuilder.java:
/// 225-233): the inside and a fin's right side always, and the fore and aft caps and a fin's edges
/// when @p edgesSameAsInside. The mesh partition (Milestone 6 run 2) splits a component's mesh by
/// it; a component that does not separate them draws everything as PRIMARY.
[[nodiscard]] constexpr bool usesSecondaryAppearance(SurfaceId surfaceId,
                                                     bool      edgesSameAsInside) noexcept
{
    if (surfaceId == SurfaceId::INSIDE || surfaceId == SurfaceId::RIGHT)
    {
        return true;
    }
    return edgesSameAsInside && (surfaceId == SurfaceId::FORE || surfaceId == SurfaceId::AFT ||
                                 surfaceId == SurfaceId::EDGE);
}

}  // namespace QtRocket
