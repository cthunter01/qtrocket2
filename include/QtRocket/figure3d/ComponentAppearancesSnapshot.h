#pragma once

#include "QtRocket/figure3d/ComponentAppearanceRole.h"
#include "QtRocket/figure3d/ComponentAppearanceSnapshot.h"

namespace QtRocket
{

/// Both material roles of a component as the 3D view captures them (OpenRocket's
/// AppearanceFactory.ComponentAppearancesSnapshot): the outside (PRIMARY) and inside (SECONDARY)
/// appearances and the component's two flags of InsideColorComponentHandler, whether its inside
/// and outside are styled apart and whether its edges take the inside's look. A component that is
/// no InsideColorComponent has its one appearance as both and neither flag
/// (Material3DFactory::captureComponentAppearances()).
struct ComponentAppearancesSnapshot
{
    ComponentAppearanceSnapshot primary{};
    ComponentAppearanceSnapshot secondary{};
    bool                        separateInsideOutside{false};
    bool                        edgesSameAsInside{false};

    /// forRole(): the SECONDARY role's appearance only while the inside and outside are separate,
    /// the PRIMARY one otherwise.
    [[nodiscard]] const ComponentAppearanceSnapshot& forRole(
        ComponentAppearanceRole role) const noexcept
    {
        return role == ComponentAppearanceRole::SECONDARY && separateInsideOutside ? secondary
                                                                                   : primary;
    }

    [[nodiscard]] friend bool operator==(const ComponentAppearancesSnapshot& a,
                                         const ComponentAppearancesSnapshot& b) = default;
};

}  // namespace QtRocket
