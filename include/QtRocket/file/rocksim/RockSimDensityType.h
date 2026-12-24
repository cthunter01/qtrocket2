#pragma once

#include <array>

#include "QtRocket/material/Material.h"

namespace QtRocket
{

/// How a RockSim part gives its material's density, the element <DensityType> (OpenRocket's
/// file/rocksim/RockSimDensityType; Java's comment calls it "the nose cone shape", a copy of
/// RockSimNoseConeCode's). The RockSim code of each constant is in its comment; Java keeps it in a
/// private field that only fromCode() and toCode() read, as rockSimDensityTypeFromCode() and
/// rockSimDensityTypeToCode() do here.
///
/// A handler divides the density it reads by asOpenRocket() to get QtRocket's (BaseHandler's
/// computeDensity()): a surface density of RockSim's grams per square centimetre is ten times the
/// kilograms per square metre.
enum class RockSimDensityType
{
    ROCKSIM_BULK,     ///< code 0: kilograms per cubic metre, a bulk material
    ROCKSIM_SURFACE,  ///< code 1: grams per square centimetre, a surface material
    ROCKSIM_LINE,     ///< code 2: kilograms per metre, a line material
};

/// Every density type, in declaration order (RockSimDensityType.values()).
inline constexpr std::array<RockSimDensityType, 3> kAllRockSimDensityTypes{
    RockSimDensityType::ROCKSIM_BULK, RockSimDensityType::ROCKSIM_SURFACE,
    RockSimDensityType::ROCKSIM_LINE};

/// The numerical conversion ratio of a RockSim density to QtRocket's (asOpenRocket()):
/// RockSimCommonConstants' kRockSimToOpenRocketBulkDensity (1), kRockSimToOpenRocketSurfaceDensity
/// (0.1) and kRockSimToOpenRocketLineDensity (1).
[[nodiscard]] double asOpenRocket(RockSimDensityType type) noexcept;

/// The density type of the RockSim code @p code (RockSimDensityType.fromCode()): 0 bulk, 1
/// surface, 2 line, and ROCKSIM_BULK for any other code.
[[nodiscard]] RockSimDensityType rockSimDensityTypeFromCode(int code) noexcept;

/// The RockSim code of a material of the type @p type (RockSimDensityType.toCode()): BULK 0,
/// SURFACE 1, LINE 2, and 0 (bulk) for CUSTOM.
[[nodiscard]] int rockSimDensityTypeToCode(Material::Type type) noexcept;

}  // namespace QtRocket
