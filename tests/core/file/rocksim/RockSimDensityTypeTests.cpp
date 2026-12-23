// QtRocket's own tests of RockSimDensityType (OpenRocket has no JUnit test of
// file/rocksim/RockSimDensityType): written from RockSimDensityType.java, every code fromCode()
// knows, its fallback for any other code, asOpenRocket() of every constant and toCode() of every
// material type.

#include "QtRocket/file/rocksim/RockSimDensityType.h"

#include <limits>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"
#include "QtRocket/material/Material.h"

namespace
{

using QtRocket::Material;
using QtRocket::RockSimCommonConstants;
using QtRocket::RockSimDensityType;
using QtRocket::rockSimDensityTypeFromCode;
using QtRocket::rockSimDensityTypeToCode;

TEST(RockSimDensityType, ValuesAreJavasConstantsInJavasOrder)
{
    ASSERT_EQ(QtRocket::kAllRockSimDensityTypes.size(), 3U);
    EXPECT_EQ(QtRocket::kAllRockSimDensityTypes.at(0), RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(QtRocket::kAllRockSimDensityTypes.at(1), RockSimDensityType::ROCKSIM_SURFACE);
    EXPECT_EQ(QtRocket::kAllRockSimDensityTypes.at(2), RockSimDensityType::ROCKSIM_LINE);
}

TEST(RockSimDensityType, FromCodeGivesTheConstantOfEachRockSimCode)
{
    EXPECT_EQ(rockSimDensityTypeFromCode(0), RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(1), RockSimDensityType::ROCKSIM_SURFACE);
    EXPECT_EQ(rockSimDensityTypeFromCode(2), RockSimDensityType::ROCKSIM_LINE);
}

TEST(RockSimDensityType, FromCodeGivesBulkForAnyOtherCode)
{
    // "return ROCKSIM_BULK; // Default"
    EXPECT_EQ(rockSimDensityTypeFromCode(3), RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(-1), RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(100), RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(std::numeric_limits<int>::max()),
              RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(std::numeric_limits<int>::min()),
              RockSimDensityType::ROCKSIM_BULK);
}

TEST(RockSimDensityType, AsOpenRocketIsTheConversionOfTheConstant)
{
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_BULK), 1.0);
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_SURFACE), 0.1);
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_LINE), 1.0);
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_BULK),
              RockSimCommonConstants::kRockSimToOpenRocketBulkDensity);
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_SURFACE),
              RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity);
    EXPECT_EQ(asOpenRocket(RockSimDensityType::ROCKSIM_LINE),
              RockSimCommonConstants::kRockSimToOpenRocketLineDensity);
}

TEST(RockSimDensityType, AnUnknownCodeConvertsAsABulkDensity)
{
    // BaseHandler: densityType = fromCode(...), then density / densityType.asOpenRocket().
    EXPECT_EQ(asOpenRocket(rockSimDensityTypeFromCode(7)), 1.0);
}

TEST(RockSimDensityType, ToCodeGivesTheRockSimCodeOfEachMaterialType)
{
    EXPECT_EQ(rockSimDensityTypeToCode(Material::Type::BULK), 0);
    EXPECT_EQ(rockSimDensityTypeToCode(Material::Type::SURFACE), 1);
    EXPECT_EQ(rockSimDensityTypeToCode(Material::Type::LINE), 2);
}

TEST(RockSimDensityType, ToCodeGivesBulkForACustomMaterial)
{
    // "return ROCKSIM_BULK.ordinal;" after the three types RockSim has.
    EXPECT_EQ(rockSimDensityTypeToCode(Material::Type::CUSTOM), 0);
}

TEST(RockSimDensityType, ACodeTheExportWritesImportsAsTheSameType)
{
    EXPECT_EQ(rockSimDensityTypeFromCode(rockSimDensityTypeToCode(Material::Type::BULK)),
              RockSimDensityType::ROCKSIM_BULK);
    EXPECT_EQ(rockSimDensityTypeFromCode(rockSimDensityTypeToCode(Material::Type::SURFACE)),
              RockSimDensityType::ROCKSIM_SURFACE);
    EXPECT_EQ(rockSimDensityTypeFromCode(rockSimDensityTypeToCode(Material::Type::LINE)),
              RockSimDensityType::ROCKSIM_LINE);
    EXPECT_EQ(rockSimDensityTypeFromCode(rockSimDensityTypeToCode(Material::Type::CUSTOM)),
              RockSimDensityType::ROCKSIM_BULK);
}

}  // namespace
