#pragma once

#include <optional>

#include "QtRocket/rocket/ComponentKind.h"

namespace QtRocket
{

/// The size of a component icon in pixels.
struct PartsDetailIconSize
{
    int width{0};
    int height{0};

    [[nodiscard]] constexpr bool operator==(const PartsDetailIconSize&) const noexcept = default;
};

/// The pixel size of the large icon of a component of the kind @p kind, as OpenRocket's
/// ComponentIcons.getLargeIcon() maps the component classes to the files of
/// pix/componenticons/ (ComponentIcons.java: reloadIcons(), 128-192, and load(), 194-204, give
/// each class its own "<name>-large.png"; the GUI's gui/resources/icons/components/ holds the
/// same files): 50 by 40, but 50 by 30 for a centering ring, an engine block and a mass
/// component (whatever its mass component type: the large icons go by class). Nothing for the
/// rocket, which has no icon.
///
/// The parts detail (PartsDetail) prints an icon at PartsDetail::kIconScale of this size; the
/// core reads no image, so the table is kept by hand and a test of the GUI holds it against the
/// resource icons.
[[nodiscard]] constexpr std::optional<PartsDetailIconSize> partsDetailIconSize(
    ComponentKind kind) noexcept
{
    switch (kind)
    {
        case ComponentKind::ROCKET:
            return std::nullopt;
        case ComponentKind::CENTERING_RING:
        case ComponentKind::ENGINE_BLOCK:
        case ComponentKind::MASS_COMPONENT:
            return PartsDetailIconSize{.width = 50, .height = 30};
        case ComponentKind::AXIAL_STAGE:
        case ComponentKind::PARALLEL_STAGE:
        case ComponentKind::POD_SET:
        case ComponentKind::BODY_TUBE:
        case ComponentKind::TRANSITION:
        case ComponentKind::NOSE_CONE:
        case ComponentKind::TRAPEZOID_FIN_SET:
        case ComponentKind::ELLIPTICAL_FIN_SET:
        case ComponentKind::FREEFORM_FIN_SET:
        case ComponentKind::TUBE_FIN_SET:
        case ComponentKind::LAUNCH_LUG:
        case ComponentKind::RAIL_BUTTON:
        case ComponentKind::INNER_TUBE:
        case ComponentKind::TUBE_COUPLER:
        case ComponentKind::BULKHEAD:
        case ComponentKind::SHOCK_CORD:
        case ComponentKind::PARACHUTE:
        case ComponentKind::STREAMER:
            return PartsDetailIconSize{.width = 50, .height = 40};
    }
    return std::nullopt;
}

}  // namespace QtRocket
