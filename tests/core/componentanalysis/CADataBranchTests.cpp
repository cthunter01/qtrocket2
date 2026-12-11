#include "QtRocket/componentanalysis/CADataBranch.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/simulation/DataBranch.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"

namespace
{

using QtRocket::BugError;
using QtRocket::CADataBranch;
using QtRocket::CADataType;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::Uuid;

constexpr double kEpsilon = 1e-9;
constexpr double kNaN     = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] const CADataType& cpX()
{
    return CADataType::get(CADataTypeId::CP_X);
}

[[nodiscard]] const CADataType& totalCd()
{
    return CADataType::get(CADataTypeId::TOTAL_CD);
}

[[nodiscard]] const CADomainDataType& mach()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

// The id of the component Java's tests mock (a RocketComponent compared by its class and id;
// the columns are keyed by the id here) and of another one.
constexpr Uuid kComponent{0x0123456789abcdefULL, 0x0fedcba987654321ULL};
constexpr Uuid kOtherComponent{0x1111111111111111ULL, 0x2222222222222222ULL};

/// CADataBranchTest's fixture's branch: new CADataBranch("test-branch", CADataType.CP_X).
[[nodiscard]] CADataBranch testBranch()
{
    return CADataBranch{"test-branch", {cpX()}};
}

// Port of CADataBranchTest.setValueTracksPerComponentSeriesAndMinMax.
TEST(CADataBranch, SetValueTracksPerComponentSeriesAndMinMax)
{
    CADataBranch branch = testBranch();
    branch.addPoint();
    branch.setValue(cpX(), kComponent, 5.0);

    EXPECT_NEAR(5.0, branch.getLast(cpX(), kComponent), kEpsilon);
    EXPECT_NEAR(5.0, branch.getMinimum(cpX(), kComponent), kEpsilon);
    EXPECT_NEAR(5.0, branch.getMaximum(cpX(), kComponent), kEpsilon);

    branch.addPoint();
    branch.setValue(cpX(), kComponent, 3.0);

    EXPECT_NEAR(3.0, branch.getLast(cpX(), kComponent), kEpsilon);
    EXPECT_NEAR(3.0, branch.getMinimum(cpX(), kComponent), kEpsilon);
    EXPECT_NEAR(5.0, branch.getMaximum(cpX(), kComponent), kEpsilon);

    EXPECT_NEAR(5.0, branch.getByIndex(cpX(), kComponent, 0).value_or(kNaN), kEpsilon);
    EXPECT_NEAR(3.0, branch.getByIndex(cpX(), kComponent, 1).value_or(kNaN), kEpsilon);
}

// Port of CADataBranchTest.getReturnsDefensiveCopyOfComponentData: Java's view throws
// UnsupportedOperationException on a write; here it is a const reference, which cannot be
// written, and getClone() is the copy.
TEST(CADataBranch, GetReturnsDefensiveCopyOfComponentData)
{
    CADataBranch branch = testBranch();
    branch.addPoint();
    branch.setValue(cpX(), kComponent, 7.5);

    static_assert(
        std::is_same_v<decltype(branch.get(cpX(), kComponent)), const std::vector<double>&>);
    std::vector<double> copy = branch.getClone(cpX(), kComponent).value_or(std::vector<double>{});
    ASSERT_EQ(copy.size(), 1U);
    copy.back() = 99.0;

    EXPECT_NEAR(7.5, branch.getLast(cpX(), kComponent), kEpsilon);
}

// Port of CADataBranchTest.domainValuesAreStoredThroughSetDomainValue.
TEST(CADataBranch, DomainValuesAreStoredThroughSetDomainValue)
{
    CADataBranch branch = testBranch();
    branch.addType(mach());
    branch.addPoint();
    branch.setDomainValue(mach(), 0.85);

    EXPECT_NEAR(0.85, branch.getLast(mach()), kEpsilon);
    EXPECT_NEAR(0.85, branch.getByIndex(mach(), 0).value_or(kNaN), kEpsilon);
}

// Port of CADataBranchTest.setValueRejectsDomainTypes (BugError for IllegalArgumentException).
TEST(CADataBranch, SetValueRejectsDomainTypes)
{
    CADataBranch branch = testBranch();
    branch.addType(mach());

    EXPECT_THROW(branch.setValue(mach(), kComponent, 1.0), BugError);
}

// Port of CADataBranchTest.getByIndexValidatesBounds (BugError for IllegalArgumentException; an
// index is unsigned here, so Java's -1 is the largest one).
TEST(CADataBranch, GetByIndexValidatesBounds)
{
    CADataBranch branch = testBranch();
    EXPECT_THROW(static_cast<void>(branch.getByIndex(cpX(), kComponent, 0)), BugError);

    branch.addPoint();
    EXPECT_THROW(static_cast<void>(
                     branch.getByIndex(cpX(), kComponent, std::numeric_limits<std::size_t>::max())),
                 BugError);
}

// Port of CADataBranchTest.typeAddedAfterFirstPointKeepsSeriesLengthsAligned.
TEST(CADataBranch, TypeAddedAfterFirstPointKeepsSeriesLengthsAligned)
{
    // This is how CAParameterSweep builds a branch: only the domain type is known up front, the
    // component types are registered on the first setValue call
    CADataBranch sweep("sweep", {mach()});

    sweep.addPoint();
    sweep.setDomainValue(mach(), 0.5);
    sweep.setValue(cpX(), kComponent, 1.0);

    sweep.addPoint();
    sweep.setDomainValue(mach(), 0.6);
    sweep.setValue(cpX(), kComponent, 2.0);

    EXPECT_EQ(2U, sweep.getLength());
    ASSERT_NE(sweep.getView(mach()), nullptr);
    ASSERT_NE(sweep.getView(cpX()), nullptr);
    EXPECT_EQ(sweep.getLength(), sweep.getView(mach())->size());
    EXPECT_EQ(sweep.getLength(), sweep.getView(cpX())->size());
    EXPECT_EQ(sweep.getLength(), sweep.get(cpX(), kComponent).size());
}

// Port of CADataBranchTest.getTypesHandlesDomainAndComponentTypesTogether.
TEST(CADataBranch, GetTypesHandlesDomainAndComponentTypesTogether)
{
    CADataBranch sweep("sweep", {mach()});
    sweep.addPoint();
    sweep.setValue(cpX(), kComponent, 1.0);

    EXPECT_EQ(2U, sweep.getTypes().size());
}

// Port of CADataBranchTest.missingComponentDataReturnsNaN.
TEST(CADataBranch, MissingComponentDataReturnsNaN)
{
    CADataBranch branch = testBranch();
    EXPECT_TRUE(std::isnan(branch.getMinimum(cpX(), kComponent)));
    EXPECT_TRUE(std::isnan(branch.getMaximum(cpX(), kComponent)));
    EXPECT_TRUE(std::isnan(branch.getLast(cpX(), kComponent)));
}

// Port of CADataBranchViewTest.valuesViewReflectsComponentDataMutations.
TEST(CADataBranch, ValuesViewReflectsComponentDataMutations)
{
    CADataBranch branch("test", {mach(), totalCd()});

    branch.addPoint();
    branch.setDomainValue(mach(), 0.1);
    branch.setValue(totalCd(), kComponent, 0.4);

    const std::vector<double>* const domainView    = branch.getView(mach());
    const std::vector<double>&       componentView = branch.get(totalCd(), kComponent);
    ASSERT_NE(domainView, nullptr);

    EXPECT_EQ(0.1, domainView->at(0));
    EXPECT_EQ(0.4, componentView.at(0));

    branch.addPoint();
    branch.setDomainValue(mach(), 0.2);
    branch.setValue(totalCd(), kComponent, 0.6);

    EXPECT_EQ(2U, domainView->size()) << "Domain view should grow with new samples";
    EXPECT_EQ(2U, componentView.size()) << "Component view should grow with new samples";
    EXPECT_EQ(0.2, domainView->at(1));
    EXPECT_EQ(0.6, componentView.at(1));
}

// CADataBranchViewTest.componentValuesViewIsUnmodifiable is not ported: Java's view throws on
// add(); here get() gives a const reference, which the compiler refuses to change (the
// static_assert of GetReturnsDefensiveCopyOfComponentData).

// Port of CADataBranchViewTest.componentValuesViewForMissingComponentIsEmptyAndUnmodifiable (the
// empty part; unmodifiable is the const reference).
TEST(CADataBranch, ComponentValuesViewForMissingComponentIsEmpty)
{
    const CADataBranch branch("test", {mach(), totalCd()});

    const std::vector<double>& emptyView = branch.get(totalCd(), kOtherComponent);

    EXPECT_TRUE(emptyView.empty());
}

// OpenRocket bug 132 (its core part): a component the branch has no column for, removed from the
// design or made inactive after it was chosen, gives an empty column, no copy and NaN, where
// Java's plot reads the empty list by index (IndexOutOfBoundsException, CAPlot.java:226-233) and
// its export dereferences the missing copy (NullPointerException, CSVExport.java:229-233).
TEST(CADataBranch, AComponentWithoutAColumnGivesNothingAndNeverCrashes)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    branch.setDomainValue(mach(), 0.3);
    branch.setValue(totalCd(), kComponent, 0.5);

    EXPECT_TRUE(branch.get(totalCd(), kOtherComponent).empty());
    EXPECT_FALSE(branch.getClone(totalCd(), kOtherComponent).has_value());
    EXPECT_FALSE(branch.getByIndex(totalCd(), kOtherComponent, 0).has_value());
    EXPECT_TRUE(std::isnan(branch.getLast(totalCd(), kOtherComponent)));
    EXPECT_TRUE(std::isnan(branch.getMinimum(totalCd(), kOtherComponent)));
    EXPECT_TRUE(std::isnan(branch.getMaximum(totalCd(), kOtherComponent)));
    // A type the branch does not have at all.
    EXPECT_TRUE(branch.get(cpX(), kComponent).empty());
    EXPECT_FALSE(branch.getClone(cpX(), kComponent).has_value());
}

TEST(CADataBranch, AComponentSetLaterHasNaNInTheEarlierRows)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    branch.setValue(totalCd(), kComponent, 0.5);
    branch.addPoint();
    branch.setValue(totalCd(), kComponent, 0.6);
    branch.setValue(totalCd(), kOtherComponent, 0.7);
    branch.addPoint();

    const std::vector<double>& other = branch.get(totalCd(), kOtherComponent);
    ASSERT_EQ(other.size(), 3U);
    EXPECT_TRUE(std::isnan(other.at(0)));
    EXPECT_EQ(other.at(1), 0.7);
    EXPECT_TRUE(std::isnan(other.at(2)));
    EXPECT_EQ(branch.get(totalCd(), kComponent).size(), 3U);
    // The base class' column of the type: NaN in every row, as in Java.
    const std::optional<std::vector<double>> base = branch.get(totalCd());
    ASSERT_TRUE(base.has_value());
    EXPECT_EQ(base.value_or(std::vector<double>{}).size(), 3U);
    EXPECT_TRUE(std::isnan(base.value_or(std::vector<double>{1.0}).front()));
}

TEST(CADataBranch, ADomainTypeIsReadThroughTheBaseClass)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    branch.setDomainValue(mach(), 0.25);
    branch.addPoint();
    branch.setDomainValue(mach(), 0.75);

    // The component is not looked at for a domain type.
    EXPECT_EQ(branch.get(mach(), kOtherComponent), (std::vector<double>{0.25, 0.75}));
    EXPECT_EQ(branch.getClone(mach(), kComponent), (std::vector<double>{0.25, 0.75}));
    EXPECT_EQ(branch.getByIndex(mach(), kComponent, 1), 0.75);
    EXPECT_EQ(branch.getLast(mach(), kComponent), 0.75);
    EXPECT_EQ(branch.getMinimum(mach(), kComponent), 0.25);
    EXPECT_EQ(branch.getMaximum(mach(), kComponent), 0.75);
    // A domain type the branch lacks: an empty column where Java's view is null.
    EXPECT_TRUE(branch.get(CADomainDataType::get(CADataTypeId::AOA), kComponent).empty());
}

TEST(CADataBranch, AddPointThroughTheBaseClassKeepsTheComponentColumnsInStep)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    branch.setValue(totalCd(), kComponent, 0.5);

    QtRocket::DataBranch<CADataType>& base = branch;
    base.addPoint();
    base.addType(cpX());

    EXPECT_EQ(branch.get(totalCd(), kComponent).size(), 2U);
    branch.setValue(cpX(), kComponent, 1.5);
    EXPECT_EQ(branch.get(cpX(), kComponent).size(), 2U);
    EXPECT_EQ(branch.getLast(cpX(), kComponent), 1.5);
}

TEST(CADataBranch, ImmuteRefusesEveryChange)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    const QtRocket::ModId before = branch.modId();
    branch.immute();

    EXPECT_THROW(branch.addPoint(), BugError);
    EXPECT_THROW(branch.addType(cpX()), BugError);
    EXPECT_THROW(branch.setValue(cpX(), kComponent, 1.0), BugError);
    EXPECT_THROW(branch.setDomainValue(mach(), 1.0), BugError);
    EXPECT_EQ(branch.modId(), before);
    EXPECT_TRUE(branch.get(cpX(), kComponent).empty());
}

TEST(CADataBranch, EveryChangeDrawsANewModId)
{
    CADataBranch          branch("sweep", {mach()});
    const QtRocket::ModId afterTypes = branch.modId();
    branch.addPoint();
    const QtRocket::ModId afterPoint = branch.modId();
    branch.setValue(cpX(), kComponent, 1.0);
    const QtRocket::ModId afterValue = branch.modId();
    branch.setDomainValue(mach(), 1.0);

    EXPECT_NE(afterTypes, afterPoint);
    EXPECT_NE(afterPoint, afterValue);
    EXPECT_NE(afterValue, branch.modId());
}

TEST(CADataBranch, ACopyKeepsTheComponentColumns)
{
    CADataBranch branch("sweep", {mach()});
    branch.addPoint();
    branch.setValue(totalCd(), kComponent, 0.5);

    const CADataBranch copy = branch;
    branch.addPoint();
    branch.setValue(totalCd(), kComponent, 0.1);

    EXPECT_EQ(copy.get(totalCd(), kComponent), (std::vector<double>{0.5}));
    EXPECT_EQ(copy.getMinimum(totalCd(), kComponent), 0.5);
    EXPECT_EQ(branch.getMinimum(totalCd(), kComponent), 0.1);
}

}  // namespace
