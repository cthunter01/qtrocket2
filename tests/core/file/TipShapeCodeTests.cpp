// QtRocket's own tests of TipShapeCode (OpenRocket has no JUnit test of file/TipShapeCode): written
// from TipShapeCode.java, both conversions, every code and the fallback for any other code.

#include "QtRocket/file/TipShapeCode.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/rocket/FinSet.h"

namespace
{

using QtRocket::FinCrossSection;
using QtRocket::TipShapeCode;

TEST(TipShapeCode, EachRockSimCodeGivesItsCrossSection)
{
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(0), FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(1), FinCrossSection::ROUNDED);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(2), FinCrossSection::AIRFOIL);
}

TEST(TipShapeCode, AnyOtherCodeGivesSquare)
{
    // "default -> FinSet.CrossSection.SQUARE;"
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(3), FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(-1), FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(100), FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(std::numeric_limits<int>::max()),
              FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(std::numeric_limits<int>::min()),
              FinCrossSection::SQUARE);
}

TEST(TipShapeCode, EachCrossSectionGivesItsRockSimCode)
{
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(FinCrossSection::SQUARE), 0);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(FinCrossSection::ROUNDED), 1);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(FinCrossSection::AIRFOIL), 2);
}

TEST(TipShapeCode, ACrossSectionTheExportWritesImportsAsItself)
{
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(
                  TipShapeCode::convertTipShapeCode(FinCrossSection::SQUARE)),
              FinCrossSection::SQUARE);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(
                  TipShapeCode::convertTipShapeCode(FinCrossSection::ROUNDED)),
              FinCrossSection::ROUNDED);
    EXPECT_EQ(TipShapeCode::convertTipShapeCode(
                  TipShapeCode::convertTipShapeCode(FinCrossSection::AIRFOIL)),
              FinCrossSection::AIRFOIL);
}

}  // namespace
