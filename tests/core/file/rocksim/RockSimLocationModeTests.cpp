// QtRocket's own tests of RockSimLocationMode (OpenRocket has no JUnit test of
// file/rocksim/RockSimLocationMode): written from RockSimLocationMode.java, every code fromCode()
// knows, its fallback for any other code, asOpenRocket() of every constant and toCode() of every
// axial method.

#include "QtRocket/file/rocksim/RockSimLocationMode.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/rocket/position/AxialMethod.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::RockSimLocationMode;
using QtRocket::rockSimLocationModeFromCode;
using QtRocket::rockSimLocationModeToCode;

TEST(RockSimLocationMode, ValuesAreJavasConstantsInJavasOrder)
{
    ASSERT_EQ(QtRocket::kAllRockSimLocationModes.size(), 3U);
    EXPECT_EQ(QtRocket::kAllRockSimLocationModes.at(0), RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(QtRocket::kAllRockSimLocationModes.at(1), RockSimLocationMode::FROM_TIP_OF_NOSE);
    EXPECT_EQ(QtRocket::kAllRockSimLocationModes.at(2), RockSimLocationMode::BACK_OF_OWNING_PART);
}

TEST(RockSimLocationMode, FromCodeGivesTheConstantOfEachRockSimCode)
{
    EXPECT_EQ(rockSimLocationModeFromCode(0), RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(rockSimLocationModeFromCode(1), RockSimLocationMode::FROM_TIP_OF_NOSE);
    EXPECT_EQ(rockSimLocationModeFromCode(2), RockSimLocationMode::BACK_OF_OWNING_PART);
}

TEST(RockSimLocationMode, FromCodeGivesTheFrontOfTheOwningPartForAnyOtherCode)
{
    EXPECT_EQ(rockSimLocationModeFromCode(3), RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(rockSimLocationModeFromCode(-1), RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(rockSimLocationModeFromCode(100), RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(rockSimLocationModeFromCode(std::numeric_limits<int>::max()),
              RockSimLocationMode::FRONT_OF_OWNING_PART);
    EXPECT_EQ(rockSimLocationModeFromCode(std::numeric_limits<int>::min()),
              RockSimLocationMode::FRONT_OF_OWNING_PART);
}

TEST(RockSimLocationMode, AsOpenRocketIsTheAxialMethodOfTheConstant)
{
    EXPECT_EQ(asOpenRocket(RockSimLocationMode::FRONT_OF_OWNING_PART), AxialMethod::TOP);
    EXPECT_EQ(asOpenRocket(RockSimLocationMode::FROM_TIP_OF_NOSE), AxialMethod::ABSOLUTE);
    EXPECT_EQ(asOpenRocket(RockSimLocationMode::BACK_OF_OWNING_PART), AxialMethod::BOTTOM);
}

TEST(RockSimLocationMode, AnUnknownCodeImportsAsTop)
{
    // PositionDependentHandler: axialMethod = RockSimLocationMode.fromCode(...).asOpenRocket().
    EXPECT_EQ(asOpenRocket(rockSimLocationModeFromCode(5)), AxialMethod::TOP);
}

TEST(RockSimLocationMode, ToCodeGivesTheRockSimCodeOfTheThreeMethodsRockSimHas)
{
    EXPECT_EQ(rockSimLocationModeToCode(AxialMethod::TOP), 0);
    EXPECT_EQ(rockSimLocationModeToCode(AxialMethod::ABSOLUTE), 1);
    EXPECT_EQ(rockSimLocationModeToCode(AxialMethod::BOTTOM), 2);
}

TEST(RockSimLocationMode, ToCodeGivesZeroForTheMethodsRockSimLacks)
{
    EXPECT_EQ(rockSimLocationModeToCode(AxialMethod::AFTER), 0);
    EXPECT_EQ(rockSimLocationModeToCode(AxialMethod::MIDDLE), 0);
}

TEST(RockSimLocationMode, AMethodTheExportWritesImportsAsItselfOrAsTop)
{
    EXPECT_EQ(
        asOpenRocket(rockSimLocationModeFromCode(rockSimLocationModeToCode(AxialMethod::TOP))),
        AxialMethod::TOP);
    EXPECT_EQ(
        asOpenRocket(rockSimLocationModeFromCode(rockSimLocationModeToCode(AxialMethod::ABSOLUTE))),
        AxialMethod::ABSOLUTE);
    EXPECT_EQ(
        asOpenRocket(rockSimLocationModeFromCode(rockSimLocationModeToCode(AxialMethod::BOTTOM))),
        AxialMethod::BOTTOM);
    EXPECT_EQ(
        asOpenRocket(rockSimLocationModeFromCode(rockSimLocationModeToCode(AxialMethod::MIDDLE))),
        AxialMethod::TOP);
    EXPECT_EQ(
        asOpenRocket(rockSimLocationModeFromCode(rockSimLocationModeToCode(AxialMethod::AFTER))),
        AxialMethod::TOP);
}

}  // namespace
