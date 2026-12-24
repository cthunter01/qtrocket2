#pragma once

#include "QtRocket/rocket/FinSet.h"

namespace QtRocket
{

/// The RockSim code of a fin's tip shape, the element <TipShapeCode> of a RockSim fin set
/// (OpenRocket's file/TipShapeCode): 0 square, 1 rounded, 2 airfoil, QtRocket's FinCrossSection.
///
/// Java's import (FinSetHandler.java:439-456) has a copy of both conversions of its own, the same
/// code line for line, and its export (FinSetDTO.java:72) calls this class; here the import's fin
/// set handler calls this class too.
class TipShapeCode final
{
public:
    TipShapeCode() = delete;

    /// The cross-section of the RockSim tip shape @p tipShape (convertTipShapeCode(int)): 0
    /// SQUARE, 1 ROUNDED, 2 AIRFOIL, and SQUARE for any other code.
    [[nodiscard]] static FinCrossSection convertTipShapeCode(int tipShape) noexcept;

    /// The RockSim tip shape of the cross-section @p crossSection
    /// (convertTipShapeCode(CrossSection)): ROUNDED 1, AIRFOIL 2, SQUARE 0.
    [[nodiscard]] static int convertTipShapeCode(FinCrossSection crossSection) noexcept;
};

}  // namespace QtRocket
