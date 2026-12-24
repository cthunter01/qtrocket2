#include "QtRocket/file/rocksim/RockSimDensityType.h"

#include <array>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/material/Material.h"

namespace QtRocket
{

namespace
{

/// A constant with what Java's constructor gives it: the RockSim code and the conversion.
struct DensityTypeEntry
{
    RockSimDensityType type;
    int                code;
    double             conversion;
};

/// RockSimDensityType's constants in Java's order, with their constructor arguments.
constexpr std::array<DensityTypeEntry, 3> kEntries{{
    {.type       = RockSimDensityType::ROCKSIM_BULK,
     .code       = 0,
     .conversion = RockSimCommonConstants::kRockSimToOpenRocketBulkDensity},
    {.type       = RockSimDensityType::ROCKSIM_SURFACE,
     .code       = 1,
     .conversion = RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity},
    {.type       = RockSimDensityType::ROCKSIM_LINE,
     .code       = 2,
     .conversion = RockSimCommonConstants::kRockSimToOpenRocketLineDensity},
}};

[[nodiscard]] const DensityTypeEntry& entryOf(RockSimDensityType type) noexcept
{
    for (const DensityTypeEntry& entry : kEntries)
    {
        if (entry.type == type)
        {
            return entry;
        }
    }
    return kEntries[0];
}

}  // namespace

double asOpenRocket(RockSimDensityType type) noexcept
{
    return entryOf(type).conversion;
}

RockSimDensityType rockSimDensityTypeFromCode(int code) noexcept
{
    for (const DensityTypeEntry& entry : kEntries)
    {
        if (entry.code == code)
        {
            return entry.type;
        }
    }
    return RockSimDensityType::ROCKSIM_BULK;  // Default
}

int rockSimDensityTypeToCode(Material::Type type) noexcept
{
    if (type == Material::Type::BULK)
    {
        return entryOf(RockSimDensityType::ROCKSIM_BULK).code;
    }
    if (type == Material::Type::LINE)
    {
        return entryOf(RockSimDensityType::ROCKSIM_LINE).code;
    }
    if (type == Material::Type::SURFACE)
    {
        return entryOf(RockSimDensityType::ROCKSIM_SURFACE).code;
    }
    return entryOf(RockSimDensityType::ROCKSIM_BULK).code;
}

}  // namespace QtRocket
