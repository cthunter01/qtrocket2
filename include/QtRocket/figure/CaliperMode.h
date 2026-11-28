#pragma once

#include <string_view>

namespace QtRocket
{

/// The orientation of the design view's calipers and of their snap targets (OpenRocket's
/// CaliperManager.CaliperMode). VERTICAL calipers are vertical lines that measure a horizontal
/// distance (along the figure's x, or z in the back view), HORIZONTAL ones are horizontal lines
/// that measure a vertical distance (the figure's y). BOTH is only a target's orientation: a
/// target that either kind of caliper can snap to (CaliperSnapTarget::isCompatibleWith()).
enum class CaliperMode
{
    VERTICAL,
    HORIZONTAL,
    BOTH,  ///< Vertical and horizontal
};

/// The constant's name: "VERTICAL", "HORIZONTAL" or "BOTH" (Java's name()).
[[nodiscard]] constexpr std::string_view caliperModeName(CaliperMode mode) noexcept
{
    switch (mode)
    {
        case CaliperMode::VERTICAL:
            return "VERTICAL";
        case CaliperMode::HORIZONTAL:
            return "HORIZONTAL";
        case CaliperMode::BOTH:
            return "BOTH";
    }
    return "VERTICAL";
}

}  // namespace QtRocket
