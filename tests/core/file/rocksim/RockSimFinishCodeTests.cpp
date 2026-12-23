// QtRocket's own tests of RockSimFinishCode (OpenRocket has no JUnit test of
// file/rocksim/RockSimFinishCode): written from RockSimFinishCode.java, every code fromCode()
// knows, its fallback for any other code, asOpenRocket() of every constant and toCode() of every
// one of QtRocket's nine finishes.

#include "QtRocket/file/rocksim/RockSimFinishCode.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/rocket/Finish.h"

namespace
{

using QtRocket::Finish;
using QtRocket::RockSimFinishCode;
using QtRocket::rockSimFinishCodeFromCode;
using QtRocket::rockSimFinishCodeToCode;

TEST(RockSimFinishCode, ValuesAreJavasConstantsInJavasOrder)
{
    ASSERT_EQ(QtRocket::kAllRockSimFinishCodes.size(), 4U);
    EXPECT_EQ(QtRocket::kAllRockSimFinishCodes.at(0), RockSimFinishCode::POLISHED);
    EXPECT_EQ(QtRocket::kAllRockSimFinishCodes.at(1), RockSimFinishCode::GLOSS);
    EXPECT_EQ(QtRocket::kAllRockSimFinishCodes.at(2), RockSimFinishCode::MATT);
    EXPECT_EQ(QtRocket::kAllRockSimFinishCodes.at(3), RockSimFinishCode::UNFINISHED);
}

TEST(RockSimFinishCode, FromCodeGivesTheConstantOfEachRockSimCode)
{
    EXPECT_EQ(rockSimFinishCodeFromCode(0), RockSimFinishCode::POLISHED);
    EXPECT_EQ(rockSimFinishCodeFromCode(1), RockSimFinishCode::GLOSS);
    EXPECT_EQ(rockSimFinishCodeFromCode(2), RockSimFinishCode::MATT);
    EXPECT_EQ(rockSimFinishCodeFromCode(3), RockSimFinishCode::UNFINISHED);
}

TEST(RockSimFinishCode, FromCodeGivesMattForAnyOtherCode)
{
    // "@return an instance of this enum; Defaults to MATT"
    EXPECT_EQ(rockSimFinishCodeFromCode(4), RockSimFinishCode::MATT);
    EXPECT_EQ(rockSimFinishCodeFromCode(-1), RockSimFinishCode::MATT);
    EXPECT_EQ(rockSimFinishCodeFromCode(100), RockSimFinishCode::MATT);
    EXPECT_EQ(rockSimFinishCodeFromCode(std::numeric_limits<int>::max()), RockSimFinishCode::MATT);
    EXPECT_EQ(rockSimFinishCodeFromCode(std::numeric_limits<int>::min()), RockSimFinishCode::MATT);
}

TEST(RockSimFinishCode, AsOpenRocketIsTheFinishOfTheConstant)
{
    EXPECT_EQ(asOpenRocket(RockSimFinishCode::POLISHED), Finish::POLISHED);
    EXPECT_EQ(asOpenRocket(RockSimFinishCode::GLOSS), Finish::SMOOTH);
    EXPECT_EQ(asOpenRocket(RockSimFinishCode::MATT), Finish::NORMAL);
    EXPECT_EQ(asOpenRocket(RockSimFinishCode::UNFINISHED), Finish::UNFINISHED);
}

TEST(RockSimFinishCode, AnUnknownCodeImportsAsRegularPaint)
{
    // A handler's setFinish(RockSimFinishCode.fromCode(Integer.parseInt(content)).asOpenRocket()).
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(9)), Finish::NORMAL);
}

TEST(RockSimFinishCode, ToCodeGivesTheRockSimCodeOfTheFourFinishesRockSimHas)
{
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::UNFINISHED), 3);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::POLISHED), 0);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::SMOOTH), 1);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::NORMAL), 2);
}

TEST(RockSimFinishCode, ToCodeGivesMattForTheFinishesRockSimLacks)
{
    // "return MATT.ordinal;" for every other finish.
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::ROUGH), 2);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::ROUGHUNFINISHED), 2);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::OPTIMUM), 2);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::FINISHPOLISHED), 2);
    EXPECT_EQ(rockSimFinishCodeToCode(Finish::MIRROR), 2);
}

TEST(RockSimFinishCode, AFinishTheExportWritesImportsAsItselfOrAsRegularPaint)
{
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(rockSimFinishCodeToCode(Finish::POLISHED))),
              Finish::POLISHED);
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(rockSimFinishCodeToCode(Finish::SMOOTH))),
              Finish::SMOOTH);
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(rockSimFinishCodeToCode(Finish::NORMAL))),
              Finish::NORMAL);
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(rockSimFinishCodeToCode(Finish::UNFINISHED))),
              Finish::UNFINISHED);
    EXPECT_EQ(asOpenRocket(rockSimFinishCodeFromCode(rockSimFinishCodeToCode(Finish::MIRROR))),
              Finish::NORMAL);
}

}  // namespace
