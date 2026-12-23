#include "QtRocket/file/rocksim/RockSimLocationMode.h"

#include <array>

#include "QtRocket/rocket/position/AxialMethod.h"

namespace QtRocket
{

namespace
{

/// A constant with what Java's constructor gives it: the RockSim code and QtRocket's axial method.
struct LocationModeEntry
{
    RockSimLocationMode mode;
    int                 code;
    AxialMethod         method;
};

/// RockSimLocationMode's constants in Java's order, with their constructor arguments.
constexpr std::array<LocationModeEntry, 3> kEntries{{
    {.mode = RockSimLocationMode::FRONT_OF_OWNING_PART, .code = 0, .method = AxialMethod::TOP},
    {.mode = RockSimLocationMode::FROM_TIP_OF_NOSE, .code = 1, .method = AxialMethod::ABSOLUTE},
    {.mode = RockSimLocationMode::BACK_OF_OWNING_PART, .code = 2, .method = AxialMethod::BOTTOM},
}};

}  // namespace

AxialMethod asOpenRocket(RockSimLocationMode mode) noexcept
{
    for (const LocationModeEntry& entry : kEntries)
    {
        if (entry.mode == mode)
        {
            return entry.method;
        }
    }
    return AxialMethod::TOP;
}

RockSimLocationMode rockSimLocationModeFromCode(int code) noexcept
{
    for (const LocationModeEntry& entry : kEntries)
    {
        if (entry.code == code)
        {
            return entry.mode;
        }
    }
    return RockSimLocationMode::FRONT_OF_OWNING_PART;
}

int rockSimLocationModeToCode(AxialMethod method) noexcept
{
    if (method == AxialMethod::TOP)
    {
        return 0;
    }
    if (method == AxialMethod::ABSOLUTE)
    {
        return 1;
    }
    if (method == AxialMethod::BOTTOM)
    {
        return 2;
    }
    return 0;
}

}  // namespace QtRocket
