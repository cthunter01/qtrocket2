#include "QtRocket/componentanalysis/CADomainRange.h"

#include <limits>
#include <numbers>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"

namespace
{

using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::CADomainRange;

constexpr double kEpsilon = 1e-9;

[[nodiscard]] const CADomainDataType& mach()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

// Port of CADomainDataTypeTest.domainTypeRangeCanBeAdjustedAndRestored (changed: OpenRocket bug
// 130). Java sets and restores the min, max and delta of the static CADomainDataType.MACH, which
// is the bug; here the user's range is a CADomainRange, and restoring it is reset().
TEST(CADomainRange, DomainTypeRangeCanBeAdjustedAndRestored)
{
    CADomainRange domain(mach());

    const double originalMin   = domain.getMin();
    const double originalMax   = domain.getMax();
    const double originalDelta = domain.getDelta();

    domain.setMin(0.1);
    domain.setMax(2.5);
    domain.setDelta(0.05);

    EXPECT_NEAR(0.1, domain.getMin(), kEpsilon);
    EXPECT_NEAR(2.5, domain.getMax(), kEpsilon);
    EXPECT_NEAR(0.05, domain.getDelta(), kEpsilon);

    domain.reset();

    EXPECT_EQ(domain.getMin(), originalMin);
    EXPECT_EQ(domain.getMax(), originalMax);
    EXPECT_EQ(domain.getDelta(), originalDelta);
}

// OpenRocket bug 130: Java's range is the static domain type's, so what a user sets changes the
// defaults for every later range of the session. Here they stay constant.
TEST(CADomainRange, ARangeNeverChangesTheDomainTypesDefaults)
{
    CADomainRange domain(mach());
    domain.setMin(0.1);
    domain.setMax(2.5);
    domain.setDelta(0.05);

    EXPECT_EQ(mach().getMin(), 0.0);
    EXPECT_EQ(mach().getMax(), 5.0);
    EXPECT_EQ(mach().getDelta(), 0.025);
    EXPECT_EQ(mach().getMinDelta(), 0.001);

    const CADomainRange fresh(mach());
    EXPECT_EQ(fresh.getMin(), 0.0);
    EXPECT_EQ(fresh.getMax(), 5.0);
    EXPECT_EQ(fresh.getDelta(), 0.025);
}

// OpenRocket bug 130: in Java a maximum lowered to 1.0 bounds the next Maximum spinner at 1.0
// (ComponentAnalysisPlotExportPanel.java:255-257 reads the static the spinner wrote), so it can
// never be raised again; here the bound is the constant default.
TEST(CADomainRange, ANarrowedRangeCanBeWidenedAgain)
{
    CADomainRange domain(mach());
    domain.setMax(1.0);
    domain.setMin(0.5);
    EXPECT_EQ(domain.getMax(), 1.0);
    EXPECT_EQ(domain.getMin(), 0.5);

    domain.setMax(4.0);
    domain.setMin(0.0);
    EXPECT_EQ(domain.getMax(), 4.0);
    EXPECT_EQ(domain.getMin(), 0.0);

    // A range made again (as the tab makes its models again) starts from the defaults.
    EXPECT_EQ(CADomainRange(mach()).getMax(), 5.0);
}

TEST(CADomainRange, TheBoundsAreTheDefaultsAndEachOther)
{
    // As Java's models: Min within [default min, Max], Max within [Min, default max], the step at
    // least the smallest step.
    CADomainRange domain(mach());
    domain.setMin(-1.0);
    EXPECT_EQ(domain.getMin(), 0.0);
    domain.setMax(9.0);
    EXPECT_EQ(domain.getMax(), 5.0);
    domain.setMax(2.0);
    domain.setMin(3.0);
    EXPECT_EQ(domain.getMin(), 2.0);
    domain.setMax(1.0);
    EXPECT_EQ(domain.getMax(), 2.0);
    domain.setDelta(0.0001);
    EXPECT_EQ(domain.getDelta(), 0.001);
    domain.setDelta(100.0);
    EXPECT_EQ(domain.getDelta(), 100.0);

    CADomainRange roll(CADomainDataType::get(CADataTypeId::ROLL_RATE));
    roll.setMin(-1000.0);
    EXPECT_EQ(roll.getMin(), -40 * std::numbers::pi);
    roll.setDelta(0.01);
    EXPECT_EQ(roll.getDelta(), std::numbers::pi / 10);
}

TEST(CADomainRange, ANaNLeavesTheRangeAsItIs)
{
    CADomainRange    domain(mach());
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    domain.setMin(kNaN);
    domain.setMax(kNaN);
    domain.setDelta(kNaN);
    EXPECT_TRUE(domain == CADomainRange(mach()));
}

TEST(CADomainRange, IsAValue)
{
    CADomainRange       domain(mach());
    const CADomainRange copy = domain;
    domain.setMax(3.0);
    EXPECT_EQ(copy.getMax(), 5.0);
    EXPECT_FALSE(domain == copy);
    EXPECT_EQ(&copy.getType(), &mach());
    EXPECT_FALSE(CADomainRange(mach()) ==
                 CADomainRange(CADomainDataType::get(CADataTypeId::WIND_DIRECTION)));
}

}  // namespace
