#pragma once

#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/TubeGenerator.h"

namespace QtRocket
{

class Transition;

/// OpenRocket's figure3d/geometry/components/TransitionGenerator: the mesh of a transition or a
/// nose cone (a NoseCone is a Transition), made by TubeGenerator from its profile, its thickness,
/// whether it is filled and its two shoulders, with the COMPLEX segment count of the quality
/// around (RenderingConstants::complexSegmentCount(): 24, 32, 48).
///
/// The profile: a straight cone (CONICAL, OGIVE of parameter 0, POWER of parameter 1, PARABOLIC of
/// parameter 0) is two points, (0, fore radius) and (1, aft radius); any other shape 31 points
/// (CURVED_PROFILE_RESOLUTION 30), at t = i / 30 biased towards the tip: t^2 when the fore radius
/// is below the aft radius, else 1 - (1 - t)^2, each with the radius getRadius(position * length).
/// The count does not depend on the quality.
///
/// A port line by line, Java's float or double choice per expression; (float) Math.pow(t, 2.0) of
/// a float t is the square in double (exact: a float's square has at most 48 significant bits),
/// rounded to float.
///
/// Deviation from the Java: create() takes the quality where Java takes the RenderingConfiguration,
/// of which it reads the quality alone (the generators of Milestone 6 all do).
class TransitionGenerator
{
public:
    TransitionGenerator() = delete;

    /// CURVED_PROFILE_RESOLUTION: the sections of a curved profile (31 points).
    static constexpr int kCurvedProfileResolution = 30;

    /// create(Transition, RenderingConfiguration): the mesh of @p transition at @p quality.
    [[nodiscard]] static Mesh create(const Transition& transition, RenderQuality quality);

    /// The profile create() hands TubeGenerator (two points, or 31 for a curved shape).
    [[nodiscard]] static std::vector<TubeGenerator::RadiusPoint> profileOf(
        const Transition& transition);

    /// isConical(): whether the shape is a straight cone (CONICAL, OGIVE of parameter 0, POWER of
    /// parameter 1, PARABOLIC of parameter 0).
    [[nodiscard]] static bool isConical(const Transition& transition) noexcept;
};

}  // namespace QtRocket
