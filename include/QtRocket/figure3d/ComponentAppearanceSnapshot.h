#pragma once

#include <optional>

#include "QtRocket/figure3d/CapturedAppearance.h"
#include "QtRocket/rocket/Finish.h"

namespace QtRocket
{

/// One material role of a component as the 3D view captures it when it builds its scene
/// (OpenRocket's AppearanceFactory.ComponentAppearanceSnapshot, "immutable component appearance
/// state captured on the model-owning thread"): the appearance the role is drawn with, the
/// component's surface finish (an external component's only; the roughness comes from it) and
/// whether its texture's scale grows from the top (false for a FinSet's). Material3DFactory
/// captures it (captureComponentAppearance()) and makes the Material3D of it (createFrom()).
struct ComponentAppearanceSnapshot
{
    /// The role's appearance: the component's own, or its class default when it has none.
    CapturedAppearance appearance{};
    /// The finish of an external component (ExternalComponent::getFinish()), else nullopt.
    std::optional<Finish> finish;
    /// False for a FinSet (the trapezoidal, elliptical and freeform fin sets), else true.
    bool scaleTextureFromTop{true};

    [[nodiscard]] friend bool operator==(const ComponentAppearanceSnapshot& a,
                                         const ComponentAppearanceSnapshot& b) = default;
};

}  // namespace QtRocket
