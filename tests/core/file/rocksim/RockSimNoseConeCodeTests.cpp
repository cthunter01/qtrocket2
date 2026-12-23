// QtRocket's own tests of RockSimNoseConeCode (OpenRocket has no JUnit test of
// file/rocksim/RockSimNoseConeCode; NoseConeHandlerTest and TransitionHandlerTest only use
// PARABOLIC.asOpenRocket() as the default shape): written from RockSimNoseConeCode.java, every code
// fromCode() knows, its fallback for any other code, asOpenRocket() of every constant and toCode()
// of every transition shape.

#include "QtRocket/file/rocksim/RockSimNoseConeCode.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/rocket/TransitionShape.h"

namespace
{

using QtRocket::RockSimNoseConeCode;
using QtRocket::rockSimNoseConeCodeFromCode;
using QtRocket::rockSimNoseConeCodeToCode;
using QtRocket::TransitionShape;

TEST(RockSimNoseConeCode, ValuesAreJavasConstantsInJavasOrder)
{
    ASSERT_EQ(QtRocket::kAllRockSimNoseConeCodes.size(), 7U);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(0), RockSimNoseConeCode::CONICAL);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(1), RockSimNoseConeCode::OGIVE);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(2), RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(3), RockSimNoseConeCode::ELLIPTICAL);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(4), RockSimNoseConeCode::POWER_SERIES);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(5), RockSimNoseConeCode::PARABOLIC_SERIES);
    EXPECT_EQ(QtRocket::kAllRockSimNoseConeCodes.at(6), RockSimNoseConeCode::HAACK);
}

TEST(RockSimNoseConeCode, FromCodeGivesTheConstantOfEachRockSimCode)
{
    EXPECT_EQ(rockSimNoseConeCodeFromCode(0), RockSimNoseConeCode::CONICAL);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(1), RockSimNoseConeCode::OGIVE);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(2), RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(3), RockSimNoseConeCode::ELLIPTICAL);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(4), RockSimNoseConeCode::POWER_SERIES);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(5), RockSimNoseConeCode::PARABOLIC_SERIES);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(6), RockSimNoseConeCode::HAACK);
}

TEST(RockSimNoseConeCode, FromCodeGivesParabolicForAnyOtherCode)
{
    // "return PARABOLIC; // Default"
    EXPECT_EQ(rockSimNoseConeCodeFromCode(7), RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(9), RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(-1), RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(std::numeric_limits<int>::max()),
              RockSimNoseConeCode::PARABOLIC);
    EXPECT_EQ(rockSimNoseConeCodeFromCode(std::numeric_limits<int>::min()),
              RockSimNoseConeCode::PARABOLIC);
}

TEST(RockSimNoseConeCode, AsOpenRocketIsTheShapeOfTheConstant)
{
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::CONICAL), TransitionShape::CONICAL);
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::OGIVE), TransitionShape::OGIVE);
    // "RockSim' PARABOLIC most closely resembles an ELLIPSOID in OpenRocket"
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::PARABOLIC), TransitionShape::ELLIPSOID);
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::ELLIPTICAL), TransitionShape::ELLIPSOID);
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::POWER_SERIES), TransitionShape::POWER);
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::PARABOLIC_SERIES), TransitionShape::PARABOLIC);
    EXPECT_EQ(asOpenRocket(RockSimNoseConeCode::HAACK), TransitionShape::HAACK);
}

TEST(RockSimNoseConeCode, AnUnknownCodeImportsAsAnEllipsoid)
{
    // NoseConeHandler and TransitionHandler: setShapeType(fromCode(...).asOpenRocket()), so
    // OpenRocket imports a nose cone of <ShapeCode>9</ShapeCode> as an ellipsoid.
    EXPECT_EQ(asOpenRocket(rockSimNoseConeCodeFromCode(9)), TransitionShape::ELLIPSOID);
}

TEST(RockSimNoseConeCode, ToCodeGivesTheRockSimCodeOfEachShape)
{
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::CONICAL), 0);
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::OGIVE), 1);
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::POWER), 4);
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::PARABOLIC), 5);
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::HAACK), 6);
}

TEST(RockSimNoseConeCode, ToCodeGivesAnEllipsoidRockSimsEllipticalCode)
{
    // The first constant of the shape ELLIPSOID is PARABOLIC, code 2, which toCode() turns into 3.
    EXPECT_EQ(rockSimNoseConeCodeToCode(TransitionShape::ELLIPSOID), 3);
}

TEST(RockSimNoseConeCode, AShapeTheExportWritesImportsAsItself)
{
    EXPECT_EQ(asOpenRocket(
                  rockSimNoseConeCodeFromCode(rockSimNoseConeCodeToCode(TransitionShape::CONICAL))),
              TransitionShape::CONICAL);
    EXPECT_EQ(asOpenRocket(
                  rockSimNoseConeCodeFromCode(rockSimNoseConeCodeToCode(TransitionShape::OGIVE))),
              TransitionShape::OGIVE);
    EXPECT_EQ(asOpenRocket(rockSimNoseConeCodeFromCode(
                  rockSimNoseConeCodeToCode(TransitionShape::ELLIPSOID))),
              TransitionShape::ELLIPSOID);
    EXPECT_EQ(asOpenRocket(
                  rockSimNoseConeCodeFromCode(rockSimNoseConeCodeToCode(TransitionShape::POWER))),
              TransitionShape::POWER);
    EXPECT_EQ(asOpenRocket(rockSimNoseConeCodeFromCode(
                  rockSimNoseConeCodeToCode(TransitionShape::PARABOLIC))),
              TransitionShape::PARABOLIC);
    EXPECT_EQ(asOpenRocket(
                  rockSimNoseConeCodeFromCode(rockSimNoseConeCodeToCode(TransitionShape::HAACK))),
              TransitionShape::HAACK);
}

}  // namespace
