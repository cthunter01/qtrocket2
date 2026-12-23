#include "QtRocket/file/TipShapeCode.h"

#include "QtRocket/rocket/FinSet.h"

namespace QtRocket
{

FinCrossSection TipShapeCode::convertTipShapeCode(int tipShape) noexcept
{
    switch (tipShape)
    {
        case 0:
            return FinCrossSection::SQUARE;
        case 1:
            return FinCrossSection::ROUNDED;
        case 2:
            return FinCrossSection::AIRFOIL;
        default:
            return FinCrossSection::SQUARE;
    }
}

int TipShapeCode::convertTipShapeCode(FinCrossSection crossSection) noexcept
{
    if (crossSection == FinCrossSection::ROUNDED)
    {
        return 1;
    }
    if (crossSection == FinCrossSection::AIRFOIL)
    {
        return 2;
    }
    return 0;
}

}  // namespace QtRocket
