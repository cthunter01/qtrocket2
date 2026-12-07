#include "QtRocket/figure3d/CoaxialGenerator.h"

#include "QtRocket/figure3d/Mesh.h"
#include "QtRocket/figure3d/RenderQuality.h"
#include "QtRocket/figure3d/RenderingConstants.h"
#include "QtRocket/figure3d/TubeGenerator.h"
#include "QtRocket/rocket/Coaxial.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/SymmetricComponent.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket
{

Mesh CoaxialGenerator::create(const RocketComponent& component, RenderQuality quality)
{
    const auto* const coaxial = dynamic_cast<const Coaxial*>(&component);
    if (coaxial == nullptr)
    {
        bug("CoaxialGenerator: not a Coaxial component");
    }

    bool isFilled = false;
    if (const auto* const symmetric = dynamic_cast<const SymmetricComponent*>(&component))
    {
        isFilled = symmetric->isFilled();
    }

    const int segments = RenderingConstants::complexSegmentCount(quality);

    const double wallThickness = coaxial->getOuterRadius() - coaxial->getInnerRadius();
    return TubeGenerator::create(static_cast<float>(coaxial->getOuterRadius()),
                                 static_cast<float>(wallThickness),
                                 static_cast<float>(component.getLength()), segments, isFilled);
}

}  // namespace QtRocket
