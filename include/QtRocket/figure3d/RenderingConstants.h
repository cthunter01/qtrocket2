#pragma once

#include "QtRocket/figure3d/RenderQuality.h"

/// OpenRocket's figure3d/constants/RenderingConstants: the meshes' segment counts per
/// RenderQuality, the world scale and the light limit. The surface ids are SurfaceId; the particle
/// limits (DEFAULT_MAX_PARTICLES, FLAME_MAX_QUADS, SMOKE_MAX_QUADS) are not ported, as the
/// particles, flames and smoke are not.
///
/// Each count also has a function of the quality, the switch every generator of OpenRocket writes
/// for itself.
///
/// Trap: the SEGMENT counts are labelled "Basic shapes (tubes, cones)" and the COMPLEX ones
/// "Complex components (transitions, nose cones)", but CoaxialGenerator (body tubes, inner tubes,
/// couplers, rings, bulkheads, launch lugs, tube fins; CoaxialGenerator.java:24-28) and
/// MotorGenerator take the COMPLEX counts, as TransitionGenerator does; MassObjectGenerator takes
/// COMPLEX around (its slices) and SEGMENT along (its stacks). Of the rest, the rail buttons and
/// the CG and CP carets take the SEGMENT count of the quality; the origin axes always take MEDIUM
/// (AxesGenerator.java:27, 30); the light visualizers always take HIGH for their point and sun
/// spheres and outlines and LOW for the glyph core, the rays and the spokes, whatever the quality
/// (LightVisualizer.java:58-127).
namespace QtRocket::RenderingConstants
{

/// LOW_SEGMENT_COUNT
inline constexpr int kLowSegmentCount = 18;
/// MEDIUM_SEGMENT_COUNT
inline constexpr int kMediumSegmentCount = 24;
/// HIGH_SEGMENT_COUNT
inline constexpr int kHighSegmentCount = 32;

/// LOW_COMPLEX_SEGMENT_COUNT
inline constexpr int kLowComplexSegmentCount = 24;
/// MEDIUM_COMPLEX_SEGMENT_COUNT
inline constexpr int kMediumComplexSegmentCount = 32;
/// HIGH_COMPLEX_SEGMENT_COUNT
inline constexpr int kHighComplexSegmentCount = 48;

/// LOW_FIN_ROOT_SEGMENTS: segments across a fin's curved root.
inline constexpr int kLowFinRootSegments = 3;
/// MEDIUM_FIN_ROOT_SEGMENTS
inline constexpr int kMediumFinRootSegments = 5;
/// HIGH_FIN_ROOT_SEGMENTS
inline constexpr int kHighFinRootSegments = 7;

/// LOW_FIN_ROOT_X_SEGMENTS: segments along a fin's root.
inline constexpr int kLowFinRootXSegments = 4;
/// MEDIUM_FIN_ROOT_X_SEGMENTS
inline constexpr int kMediumFinRootXSegments = 6;
/// HIGH_FIN_ROOT_X_SEGMENTS
inline constexpr int kHighFinRootXSegments = 8;

/// LOW_FIN_FILLET_SEGMENTS: segments of a fillet's arc (FinSetGenerator builds no fillet at LOW).
inline constexpr int kLowFinFilletSegments = 6;
/// MEDIUM_FIN_FILLET_SEGMENTS
inline constexpr int kMediumFinFilletSegments = 8;
/// HIGH_FIN_FILLET_SEGMENTS
inline constexpr int kHighFinFilletSegments = 10;

/// LOW_FIN_FILLET_X_SEGMENTS: segments along a fillet.
inline constexpr int kLowFinFilletXSegments = 4;
/// MEDIUM_FIN_FILLET_X_SEGMENTS
inline constexpr int kMediumFinFilletXSegments = 6;
/// HIGH_FIN_FILLET_X_SEGMENTS
inline constexpr int kHighFinFilletXSegments = 8;

/// WORLD_SCALE: world units per metre. The mesh builder scales every model matrix by it (and
/// negates z), the carets' positions are multiplied by it, and the camera's distances are in its
/// units.
inline constexpr float kWorldScale = 20.0F;

/// MAX_LIGHTS: the most lights the scene and the shaders take.
inline constexpr int kMaxLights = 10;

/// The SEGMENT count of @p quality: 18, 24 or 32.
[[nodiscard]] constexpr int segmentCount(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowSegmentCount;
        case RenderQuality::MEDIUM:
            return kMediumSegmentCount;
        case RenderQuality::HIGH:
            return kHighSegmentCount;
    }
    return kHighSegmentCount;
}

/// The COMPLEX count of @p quality: 24, 32 or 48 (transitions, nose cones and every coaxial
/// component).
[[nodiscard]] constexpr int complexSegmentCount(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowComplexSegmentCount;
        case RenderQuality::MEDIUM:
            return kMediumComplexSegmentCount;
        case RenderQuality::HIGH:
            return kHighComplexSegmentCount;
    }
    return kHighComplexSegmentCount;
}

/// The fin root's segments across of @p quality: 3, 5 or 7.
[[nodiscard]] constexpr int finRootSegments(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowFinRootSegments;
        case RenderQuality::MEDIUM:
            return kMediumFinRootSegments;
        case RenderQuality::HIGH:
            return kHighFinRootSegments;
    }
    return kHighFinRootSegments;
}

/// The fin root's segments along of @p quality: 4, 6 or 8.
[[nodiscard]] constexpr int finRootXSegments(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowFinRootXSegments;
        case RenderQuality::MEDIUM:
            return kMediumFinRootXSegments;
        case RenderQuality::HIGH:
            return kHighFinRootXSegments;
    }
    return kHighFinRootXSegments;
}

/// The fillet arc's segments of @p quality: 6, 8 or 10.
[[nodiscard]] constexpr int finFilletSegments(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowFinFilletSegments;
        case RenderQuality::MEDIUM:
            return kMediumFinFilletSegments;
        case RenderQuality::HIGH:
            return kHighFinFilletSegments;
    }
    return kHighFinFilletSegments;
}

/// The fillet's segments along of @p quality: 4, 6 or 8.
[[nodiscard]] constexpr int finFilletXSegments(RenderQuality quality) noexcept
{
    switch (quality)
    {
        case RenderQuality::LOW:
            return kLowFinFilletXSegments;
        case RenderQuality::MEDIUM:
            return kMediumFinFilletXSegments;
        case RenderQuality::HIGH:
            return kHighFinFilletXSegments;
    }
    return kHighFinFilletXSegments;
}

}  // namespace QtRocket::RenderingConstants
