#include "QtRocket/componentanalysis/CADomainDataType.h"

#include <bit>
#include <cstdint>
#include <set>
#include <span>
#include <string>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADataTypeGroup.h"
#include "QtRocket/util/BugError.h"

namespace
{

using QtRocket::CADataTypeGroup;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;

// Port of CADomainDataTypeTest.domainTypesExposeMinimumStepSizeAndAreUnique.
TEST(CADomainDataType, DomainTypesExposeMinimumStepSizeAndAreUnique)
{
    // Java's HashSet compares the types by equals() and hashCode(), their names.
    std::set<std::string> uniqueTypes;
    for (const CADomainDataType* const type : CADomainDataType::allDomainTypes())
    {
        EXPECT_FALSE(type->getName().empty());
        EXPECT_GT(type->getMinDelta(), 0.0);
        uniqueTypes.insert(type->getName());
    }

    EXPECT_EQ(uniqueTypes.size(), CADomainDataType::allDomainTypes().size());
}

// Port of CADomainDataTypeTest.dataTypeGroupsAreOrderedByPriority.
TEST(CADomainDataType, DataTypeGroupsAreOrderedByPriority)
{
    EXPECT_LT(compareTo(CADataTypeGroup::STABILITY, CADataTypeGroup::DRAG), 0);
    EXPECT_LT(compareTo(CADataTypeGroup::DRAG, CADataTypeGroup::ROLL), 0);
    EXPECT_EQ(priority(CADataTypeGroup::DRAG), 20);
}

// CADomainDataTypeTest.domainTypeRangeCanBeAdjustedAndRestored is ported in
// CADomainRangeTests.cpp: a user's range is a CADomainRange here (OpenRocket bug 130).

/// Whether the default range of @p id has the bits @p min, @p max, @p delta and @p minDelta.
[[nodiscard]] testing::AssertionResult hasTheRange(CADataTypeId id, std::uint64_t min,
                                                   std::uint64_t max, std::uint64_t delta,
                                                   std::uint64_t minDelta)
{
    const CADomainDataType& type = CADomainDataType::get(id);
    const auto              bits = [](double value) { return std::bit_cast<std::uint64_t>(value); };
    if (bits(type.getMin()) == min && bits(type.getMax()) == max &&
        bits(type.getDelta()) == delta && bits(type.getMinDelta()) == minDelta)
    {
        return testing::AssertionSuccess();
    }
    return testing::AssertionFailure()
           << type.getName() << ": " << type.getMin() << " " << type.getMax() << " "
           << type.getDelta() << " " << type.getMinDelta();
}

TEST(CADomainDataType, TheDefaultRangesAreOpenRockets)
{
    // ComponentAnalysisTypesProbe's DOMAIN lines
    // (tools/openrocket-probes/component-analysis-types): min, max, delta and minDelta as bits.
    EXPECT_TRUE(hasTheRange(CADataTypeId::WIND_DIRECTION, 0x0000000000000000ULL,
                            0x401921fb54442d18ULL,    // 2 pi
                            0x3fbacee9f37bebd5ULL,    // pi/30
                            0x3f5c987103b761f5ULL));  // pi/1800
    EXPECT_TRUE(hasTheRange(CADataTypeId::MACH, 0x0000000000000000ULL,
                            0x4014000000000000ULL,    // 5
                            0x3f9999999999999aULL,    // 0.025
                            0x3f50624dd2f1a9fcULL));  // 0.001
    EXPECT_TRUE(hasTheRange(CADataTypeId::AOA, 0x0000000000000000ULL,
                            0x400921fb54442d18ULL,  // pi
                            0x3fbacee9f37bebd5ULL, 0x3f5c987103b761f5ULL));
    EXPECT_TRUE(hasTheRange(CADataTypeId::ROLL_RATE,
                            0xc05f6a7a2955385eULL,    // -40 pi
                            0x405f6a7a2955385eULL,    // 40 pi
                            0x400921fb54442d18ULL,    // pi
                            0x3fd41b2f769cf0e0ULL));  // pi/10
}

/// Whether every one of @p types is in the group DOMAIN_PARAMETER and a domain type.
[[nodiscard]] testing::AssertionResult allAreDomainParameters(
    std::span<const CADomainDataType* const> types)
{
    for (const CADomainDataType* const type : types)
    {
        if (type->getGroup() != CADataTypeGroup::DOMAIN_PARAMETER || !type->isDomainType())
        {
            return testing::AssertionFailure() << type->getName() << " is no domain parameter";
        }
    }
    return testing::AssertionSuccess();
}

TEST(CADomainDataType, AllDomainTypesIsJavasOrder)
{
    const std::span<const CADomainDataType* const> all = CADomainDataType::allDomainTypes();
    ASSERT_EQ(all.size(), 4U);
    EXPECT_EQ(all[0], &CADomainDataType::get(CADataTypeId::WIND_DIRECTION));
    EXPECT_EQ(all[1], &CADomainDataType::get(CADataTypeId::MACH));
    EXPECT_EQ(all[2], &CADomainDataType::get(CADataTypeId::AOA));
    EXPECT_EQ(all[3], &CADomainDataType::get(CADataTypeId::ROLL_RATE));
    EXPECT_TRUE(allAreDomainParameters(all));
}

TEST(CADomainDataType, OnlyTheFourDomainTypesAreDomainTypes)
{
    EXPECT_THROW(static_cast<void>(CADomainDataType::get(CADataTypeId::TOTAL_CD)),
                 QtRocket::BugError);
    EXPECT_EQ(&CADomainDataType::get(CADataTypeId::AOA),
              QtRocket::CADataType::get(CADataTypeId::AOA).asDomainType());
}

}  // namespace
