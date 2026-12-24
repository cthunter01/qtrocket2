#pragma once

#include <array>

#include "QtRocket/rocket/Finish.h"

namespace QtRocket
{

/// The surface finish of a RockSim part, the element <FinishCode> (OpenRocket's
/// file/rocksim/RockSimFinishCode). The RockSim code of each constant is in its comment; Java keeps
/// it in a private field that only fromCode() and toCode() read, as rockSimFinishCodeFromCode() and
/// rockSimFinishCodeToCode() do here.
///
/// RockSim has four finishes, QtRocket nine: the import maps each code to one finish
/// (asOpenRocket()), and the export maps the five finishes RockSim lacks to MATT, as Java does.
enum class RockSimFinishCode
{
    POLISHED,    ///< code 0: Finish::POLISHED
    GLOSS,       ///< code 1: Finish::SMOOTH
    MATT,        ///< code 2: Finish::NORMAL
    UNFINISHED,  ///< code 3: Finish::UNFINISHED
};

/// Every finish code, in declaration order (RockSimFinishCode.values()).
inline constexpr std::array<RockSimFinishCode, 4> kAllRockSimFinishCodes{
    RockSimFinishCode::POLISHED, RockSimFinishCode::GLOSS, RockSimFinishCode::MATT,
    RockSimFinishCode::UNFINISHED};

/// QtRocket's finish of the RockSim finish @p code (asOpenRocket()).
[[nodiscard]] Finish asOpenRocket(RockSimFinishCode code) noexcept;

/// The finish code of the RockSim code @p code (RockSimFinishCode.fromCode()): 0 POLISHED,
/// 1 GLOSS, 2 MATT, 3 UNFINISHED, and MATT (Finish::NORMAL) for any other code.
[[nodiscard]] RockSimFinishCode rockSimFinishCodeFromCode(int code) noexcept;

/// The RockSim code of the finish @p finish (RockSimFinishCode.toCode()): UNFINISHED 3,
/// POLISHED 0, SMOOTH 1, and 2 (MATT) for the other six finishes, NORMAL among them.
[[nodiscard]] int rockSimFinishCodeToCode(Finish finish) noexcept;

}  // namespace QtRocket
