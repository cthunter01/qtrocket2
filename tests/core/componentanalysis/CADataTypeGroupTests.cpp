#include "QtRocket/componentanalysis/CADataTypeGroup.h"

#include <gtest/gtest.h>

namespace
{

using QtRocket::CADataTypeGroup;

// The names and priorities are what OpenRocket's ComponentAnalysisTypesProbe printed
// (tools/openrocket-probes/component-analysis-types, its GROUP lines).

TEST(CADataTypeGroup, NamesKeysAndPrioritiesAreOpenRockets)
{
    EXPECT_EQ(displayName(CADataTypeGroup::DOMAIN_PARAMETER), "Domain Parameter");
    EXPECT_EQ(displayName(CADataTypeGroup::STABILITY), "Stability");
    EXPECT_EQ(displayName(CADataTypeGroup::DRAG), "Drag Characteristics");
    EXPECT_EQ(displayName(CADataTypeGroup::ROLL), "Roll Dynamics");
    EXPECT_EQ(displayKey(CADataTypeGroup::DOMAIN_PARAMETER), "CADataTypeGroup.DOMAIN");
    EXPECT_EQ(displayKey(CADataTypeGroup::STABILITY), "CADataTypeGroup.STABILITY");
    EXPECT_EQ(displayKey(CADataTypeGroup::DRAG), "CADataTypeGroup.DRAG");
    EXPECT_EQ(displayKey(CADataTypeGroup::ROLL), "CADataTypeGroup.ROLL");
    EXPECT_EQ(priority(CADataTypeGroup::DOMAIN_PARAMETER), 0);
    EXPECT_EQ(priority(CADataTypeGroup::STABILITY), 10);
    EXPECT_EQ(priority(CADataTypeGroup::DRAG), 20);
    EXPECT_EQ(priority(CADataTypeGroup::ROLL), 30);
}

TEST(CADataTypeGroup, CompareToIsTheDifferenceOfThePriorities)
{
    EXPECT_EQ(compareTo(CADataTypeGroup::STABILITY, CADataTypeGroup::ROLL), -20);
    EXPECT_EQ(compareTo(CADataTypeGroup::ROLL, CADataTypeGroup::DOMAIN_PARAMETER), 30);
    EXPECT_EQ(compareTo(CADataTypeGroup::DRAG, CADataTypeGroup::DRAG), 0);
}

TEST(CADataTypeGroup, AllGroupsAreInPriorityOrder)
{
    ASSERT_EQ(QtRocket::kAllCADataTypeGroups.size(), 4U);
    EXPECT_EQ(QtRocket::kAllCADataTypeGroups.at(0), CADataTypeGroup::DOMAIN_PARAMETER);
    EXPECT_EQ(QtRocket::kAllCADataTypeGroups.at(1), CADataTypeGroup::STABILITY);
    EXPECT_EQ(QtRocket::kAllCADataTypeGroups.at(2), CADataTypeGroup::DRAG);
    EXPECT_EQ(QtRocket::kAllCADataTypeGroups.at(3), CADataTypeGroup::ROLL);
}

}  // namespace
