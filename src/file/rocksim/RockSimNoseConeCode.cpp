#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"

#include <array>

#include "QtRocket/rocket/TransitionShape.h"

namespace QtRocket
{

namespace
{

/// A constant with what Java's constructor gives it: the RockSim code and QtRocket's shape (the
/// alternate shape names are not ported: RockSimNoseConeCode.h).
struct NoseConeCodeEntry
{
    RockSimNoseConeCode constant;
    int                 code;
    TransitionShape     shape;
};

/// RockSimNoseConeCode's constants in Java's order, with their constructor arguments.
constexpr std::array<NoseConeCodeEntry, 7> kEntries{{
    {.constant = RockSimNoseConeCode::CONICAL, .code = 0, .shape = TransitionShape::CONICAL},
    {.constant = RockSimNoseConeCode::OGIVE, .code = 1, .shape = TransitionShape::OGIVE},
    {.constant = RockSimNoseConeCode::PARABOLIC, .code = 2, .shape = TransitionShape::ELLIPSOID},
    {.constant = RockSimNoseConeCode::ELLIPTICAL, .code = 3, .shape = TransitionShape::ELLIPSOID},
    {.constant = RockSimNoseConeCode::POWER_SERIES, .code = 4, .shape = TransitionShape::POWER},
    {.constant = RockSimNoseConeCode::PARABOLIC_SERIES,
     .code     = 5,
     .shape    = TransitionShape::PARABOLIC},
    {.constant = RockSimNoseConeCode::HAACK, .code = 6, .shape = TransitionShape::HAACK},
}};

/// ELLIPTICAL's RockSim code, the default of toCode().
constexpr int kEllipticalCode = 3;

}  // namespace

TransitionShape asOpenRocket(RockSimNoseConeCode code) noexcept
{
    for (const NoseConeCodeEntry& entry : kEntries)
    {
        if (entry.constant == code)
        {
            return entry.shape;
        }
    }
    return TransitionShape::ELLIPSOID;
}

RockSimNoseConeCode rockSimNoseConeCodeFromCode(int code) noexcept
{
    for (const NoseConeCodeEntry& entry : kEntries)
    {
        if (entry.code == code)
        {
            return entry.constant;
        }
    }
    return RockSimNoseConeCode::PARABOLIC;  // Default
}

int rockSimNoseConeCodeToCode(TransitionShape shape) noexcept
{
    for (const NoseConeCodeEntry& entry : kEntries)
    {
        if (entry.shape == shape)
        {
            if (entry.code == 2)
            {
                return kEllipticalCode;
            }
            return entry.code;
        }
    }
    return kEllipticalCode;  // Default
}

}  // namespace QtRocket
