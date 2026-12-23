#include "QtRocket/file/rocksim/RockSimFinishCode.h"

#include <array>

#include "QtRocket/rocket/Finish.h"

namespace QtRocket
{

namespace
{

/// A constant with what Java's constructor gives it: the RockSim code and QtRocket's finish.
struct FinishCodeEntry
{
    RockSimFinishCode constant;
    int               code;
    Finish            finish;
};

/// RockSimFinishCode's constants in Java's order, with their constructor arguments.
constexpr std::array<FinishCodeEntry, 4> kEntries{{
    {.constant = RockSimFinishCode::POLISHED, .code = 0, .finish = Finish::POLISHED},
    {.constant = RockSimFinishCode::GLOSS, .code = 1, .finish = Finish::SMOOTH},
    {.constant = RockSimFinishCode::MATT, .code = 2, .finish = Finish::NORMAL},
    {.constant = RockSimFinishCode::UNFINISHED, .code = 3, .finish = Finish::UNFINISHED},
}};

[[nodiscard]] const FinishCodeEntry& entryOf(RockSimFinishCode constant) noexcept
{
    for (const FinishCodeEntry& entry : kEntries)
    {
        if (entry.constant == constant)
        {
            return entry;
        }
    }
    return kEntries[2];
}

}  // namespace

Finish asOpenRocket(RockSimFinishCode code) noexcept
{
    return entryOf(code).finish;
}

RockSimFinishCode rockSimFinishCodeFromCode(int code) noexcept
{
    for (const FinishCodeEntry& entry : kEntries)
    {
        if (entry.code == code)
        {
            return entry.constant;
        }
    }
    return RockSimFinishCode::MATT;  // Default
}

int rockSimFinishCodeToCode(Finish finish) noexcept
{
    if (finish == Finish::UNFINISHED)
    {
        return entryOf(RockSimFinishCode::UNFINISHED).code;
    }
    if (finish == Finish::POLISHED)
    {
        return entryOf(RockSimFinishCode::POLISHED).code;
    }
    if (finish == Finish::SMOOTH)
    {
        return entryOf(RockSimFinishCode::GLOSS).code;
    }
    return entryOf(RockSimFinishCode::MATT).code;
}

}  // namespace QtRocket
