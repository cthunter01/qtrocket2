#include "QtRocket/figure3d/TransitionGenerator.h"

#include <optional>
#include <vector>

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"

namespace QtRocket
{

namespace
{

/// (float) Math.pow(value, RESOLUTION_BIAS_POWER) with RESOLUTION_BIAS_POWER 2.0 of a float: the
/// square of the widened float is exact in double (24 + 24 significant bits), which is what pow
/// returns for an exponent of 2, rounded to float.
[[nodiscard]] float biasedSquare(float value) noexcept
{
    const auto wide = static_cast<double>(value);
    return static_cast<float>(wide * wide);
}

}  // namespace

bool TransitionGenerator::isConical(const Transition& transition) noexcept
{
    switch (transition.getShapeType())
    {
        case TransitionShape::CONICAL:
            return true;
        case TransitionShape::OGIVE:
        case TransitionShape::PARABOLIC:
            return transition.getShapeParameter() == 0.0;
        case TransitionShape::POWER:
            return transition.getShapeParameter() == 1.0;
        case TransitionShape::ELLIPSOID:
        case TransitionShape::HAACK:
            return false;
    }
    return false;
}

std::vector<TubeGenerator::RadiusPoint> TransitionGenerator::profileOf(const Transition& transition)
{
    std::vector<TubeGenerator::RadiusPoint> profile;
    const double                            length = transition.getLength();
    if (isConical(transition))
    {
        profile.push_back(
            {.position = 0.0F, .radius = static_cast<float>(transition.getForeRadius())});
        profile.push_back(
            {.position = 1.0F, .radius = static_cast<float>(transition.getAftRadius())});
        return profile;
    }
    const bool tipIsFore = transition.getForeRadius() < transition.getAftRadius();
    profile.reserve(kCurvedProfileResolution + 1);
    for (int i = 0; i <= kCurvedProfileResolution; i++)
    {
        const float linearPosition =
            static_cast<float>(i) / static_cast<float>(kCurvedProfileResolution);
        const float biasedPosition =
            tipIsFore ? biasedSquare(linearPosition) : 1.0F - biasedSquare(1.0F - linearPosition);

        const double absolutePosition = static_cast<double>(biasedPosition) * length;
        const auto   radius           = static_cast<float>(transition.getRadius(absolutePosition));
        profile.push_back({.position = biasedPosition, .radius = radius});
    }
    return profile;
}

Mesh TransitionGenerator::create(const Transition& transition, RenderQuality quality)
{
    // Java reads the length first, then the segments, the profile and the shoulders.
    const double length   = transition.getLength();
    const int    segments = RenderingConstants::complexSegmentCount(quality);

    const std::vector<TubeGenerator::RadiusPoint> profile = profileOf(transition);

    const TubeGenerator::Shoulder foreShoulder{.length    = transition.getForeShoulderLength(),
                                               .radius    = transition.getForeShoulderRadius(),
                                               .thickness = transition.getForeShoulderThickness(),
                                               .isCapped  = transition.isForeShoulderCapped()};
    const TubeGenerator::Shoulder aftShoulder{.length    = transition.getAftShoulderLength(),
                                              .radius    = transition.getAftShoulderRadius(),
                                              .thickness = transition.getAftShoulderThickness(),
                                              .isCapped  = transition.isAftShoulderCapped()};

    // The whole mesh, shoulders included, is TubeGenerator's.
    return TubeGenerator::create(profile, static_cast<float>(transition.getThickness()),
                                 static_cast<float>(length), segments, transition.isFilled(),
                                 foreShoulder, aftShoulder);
}

}  // namespace QtRocket
