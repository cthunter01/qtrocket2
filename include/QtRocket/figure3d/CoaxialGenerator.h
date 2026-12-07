#pragma once

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"

namespace QtRocket
{

class RocketComponent;

/// OpenRocket's figure3d/geometry/components/CoaxialGenerator: the mesh of a Coaxial component (a
/// body tube, an inner tube, a tube coupler, an engine block, a centering ring, a bulkhead, a
/// launch lug, a tube fin set's tube): TubeGenerator's cylinder of its outer radius, of the wall
/// outer radius - inner radius, its length, both ends capped, with the COMPLEX segment count of
/// the quality around (24, 32, 48: not the SEGMENT count its name in RenderingConstants suggests,
/// CoaxialGenerator.java:24-28), filled only for a filled SymmetricComponent (a body tube).
///
/// Deviations from the Java: create() takes the component as a RocketComponent that must be a
/// Coaxial (Java's <T extends RocketComponent & Coaxial>; anything else throws BugError) and the
/// quality where Java takes the RenderingConfiguration, of which it reads the quality alone.
class CoaxialGenerator
{
public:
    CoaxialGenerator() = delete;

    /// create(T, RenderingConfiguration): the mesh of @p component at @p quality.
    /// @throws BugError when @p component is not a Coaxial.
    [[nodiscard]] static Mesh create(const RocketComponent& component, RenderQuality quality);
};

}  // namespace QtRocket
