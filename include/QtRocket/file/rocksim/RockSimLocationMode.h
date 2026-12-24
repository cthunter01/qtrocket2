#pragma once

#include <array>

#include "QtRocket/rocket/position/AxialMethod.h"

namespace QtRocket
{

/// Where a RockSim part is placed along its owner, the element <LocationMode> (OpenRocket's
/// file/rocksim/RockSimLocationMode). The RockSim code of each constant is in its comment; Java
/// keeps it in a private field that only fromCode() reads (toCode() writes the numbers), as
/// rockSimLocationModeFromCode() and rockSimLocationModeToCode() do here.
///
/// RockSim measures a part's <Xb> from the front of its owner, from the tip of the nose or from
/// the back of its owner; the import makes these QtRocket's axial methods TOP, ABSOLUTE and
/// BOTTOM (asOpenRocket()), and the export writes 0 for the methods RockSim lacks, AFTER and
/// MIDDLE.
enum class RockSimLocationMode
{
    FRONT_OF_OWNING_PART,  ///< code 0: AxialMethod::TOP
    FROM_TIP_OF_NOSE,      ///< code 1: AxialMethod::ABSOLUTE
    BACK_OF_OWNING_PART,   ///< code 2: AxialMethod::BOTTOM
};

/// Every location mode, in declaration order (RockSimLocationMode.values()).
inline constexpr std::array<RockSimLocationMode, 3> kAllRockSimLocationModes{
    RockSimLocationMode::FRONT_OF_OWNING_PART, RockSimLocationMode::FROM_TIP_OF_NOSE,
    RockSimLocationMode::BACK_OF_OWNING_PART};

/// QtRocket's axial method of the RockSim location mode @p mode (asOpenRocket()).
[[nodiscard]] AxialMethod asOpenRocket(RockSimLocationMode mode) noexcept;

/// The location mode of the RockSim code @p code (RockSimLocationMode.fromCode()): 0
/// FRONT_OF_OWNING_PART, 1 FROM_TIP_OF_NOSE, 2 BACK_OF_OWNING_PART, and FRONT_OF_OWNING_PART
/// (AxialMethod::TOP) for any other code.
[[nodiscard]] RockSimLocationMode rockSimLocationModeFromCode(int code) noexcept;

/// The RockSim code of the axial method @p method (RockSimLocationMode.toCode()): TOP 0,
/// ABSOLUTE 1, BOTTOM 2, and 0 for AFTER and MIDDLE.
[[nodiscard]] int rockSimLocationModeToCode(AxialMethod method) noexcept;

}  // namespace QtRocket
