#include "QtRocket/simulation/DataBranch.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/DataType.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Monitorable.h"

namespace
{

using QtRocket::BugError;
using QtRocket::FlightDataType;
using QtRocket::ModId;
using QtRocket::UnitGroupId;
using Branch = QtRocket::DataBranch<FlightDataType>;
using Id     = QtRocket::FlightDataTypeId;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] const FlightDataType& type(Id id)
{
    return FlightDataType::builtin(id);
}

[[nodiscard]] const FlightDataType& timeType()
{
    return type(Id::TYPE_TIME);
}

[[nodiscard]] const FlightDataType& altitudeType()
{
    return type(Id::TYPE_ALTITUDE);
}

[[nodiscard]] const FlightDataType& velocityType()
{
    return type(Id::TYPE_VELOCITY_TOTAL);
}

/// Runs @p body and returns the message of the BugError it throws, or "" when nothing is thrown.
std::string bugMessage(const std::function<void()>& body)
{
    try
    {
        body();
    }
    catch (const BugError& error)
    {
        return error.what();
    }
    return "";
}

/// Runs @p body and returns the BugError it throws, or a marker error when nothing is thrown.
BugError catchBug(const std::function<void()>& body)
{
    try
    {
        body();
    }
    catch (const BugError& error)
    {
        return error;
    }
    return BugError{"nothing was thrown"};
}

/// Whether @p error was raised on the line after @p before, in this file.
void expectRaisedAfter(const BugError& error, const std::source_location& before)
{
    EXPECT_EQ(error.where().line(), before.line() + 1) << error.what();
    EXPECT_EQ(std::string_view(error.where().file_name()), std::string_view(before.file_name()));
}

/// Whether @p values are @p expected, NaN matching NaN.
void expectValues(const std::vector<double>& values, const std::vector<double>& expected)
{
    ASSERT_EQ(values.size(), expected.size());
    for (std::size_t i = 0; i < values.size(); i++)
    {
        if (std::isnan(expected[i]))
        {
            EXPECT_TRUE(std::isnan(values[i])) << "row " << i << ": " << values[i];
        }
        else
        {
            EXPECT_EQ(values[i], expected[i]) << "row " << i;
        }
    }
}

/// Whether @p column holds @p expected, NaN matching NaN (a column get() found).
void expectColumn(const std::optional<std::vector<double>>& column,
                  const std::vector<double>&                expected)
{
    EXPECT_TRUE(column.has_value());
    expectValues(column.value_or(std::vector<double>{}), expected);
}

/// A branch with time and altitude and three rows: t = 0, 1, 2 and h = 0, 10, 5.
Branch threeRows()
{
    Branch                      branch("three", {timeType(), altitudeType()});
    const std::array<double, 3> times{0.0, 1.0, 2.0};
    const std::array<double, 3> heights{0.0, 10.0, 5.0};
    for (std::size_t i = 0; i < times.size(); i++)
    {
        branch.addPoint();
        branch.setValue(timeType(), times.at(i));
        branch.setValue(altitudeType(), heights.at(i));
    }
    return branch;
}

static_assert(QtRocket::Monitorable<Branch>);
static_assert(std::is_same_v<decltype(std::declval<const Branch&>().getView(timeType())),
                             const std::vector<double>*>);

// ---- DataBranchViewTest.java (there on a FlightDataBranch, here on the DataBranch it extends) --

// DataBranchViewTest.valuesViewReflectsBranchMutations
TEST(DataBranch, ValuesViewReflectsBranchMutations)
{
    Branch branch("test", {timeType()});

    branch.addPoint();
    branch.setValue(timeType(), 0.1);

    const std::vector<double>* view = branch.getView(timeType());
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->size(), 1U);
    EXPECT_EQ(view->at(0), 0.1);

    branch.addPoint();
    branch.setValue(timeType(), 0.2);

    EXPECT_EQ(view->size(), 2U) << "View should reflect newly appended samples";
    EXPECT_EQ(view->at(1), 0.2);
}

// DataBranchViewTest.valuesViewIsUnmodifiable
TEST(DataBranch, ValuesViewIsUnmodifiable)
{
    // Java checks that add() throws UnsupportedOperationException; here the view is a pointer to
    // const, so a change does not compile (see the static_assert above).
    Branch branch("test", {timeType()});
    branch.addPoint();
    branch.setValue(timeType(), 1.0);
    const std::vector<double>* view = branch.getView(timeType());
    ASSERT_NE(view, nullptr);
    static_assert(std::is_const_v<std::remove_pointer_t<decltype(view)>>);
    EXPECT_EQ(*view, std::vector<double>{1.0});
}

// DataBranchViewTest.valuesViewForMissingTypeIsEmptyAndUnmodifiable (which, despite its name,
// expects null)
TEST(DataBranch, ValuesViewForMissingTypeIsNull)
{
    const Branch branch("test", {timeType()});
    EXPECT_EQ(branch.getView(velocityType()), nullptr);
}

// ---- construction ----

TEST(DataBranch, ConstructorWithTypes)
{
    const Branch branch("Main", {altitudeType(), timeType()});
    EXPECT_EQ(branch.getName(), "Main");
    EXPECT_EQ(branch.getLength(), 0U);
    EXPECT_TRUE(branch.hasType(timeType()));
    EXPECT_TRUE(branch.hasType(altitudeType()));
    EXPECT_FALSE(branch.hasType(velocityType()));
    // Sorted by FlightDataType::compareTo, not in the given order.
    EXPECT_EQ(branch.getTypes(),
              (std::vector<const FlightDataType*>{&timeType(), &altitudeType()}));
    EXPECT_TRUE(branch.isMutable());
    EXPECT_EQ(branch.modId(), ModId::invalid());
    // A column without rows.
    ASSERT_TRUE(branch.get(timeType()).has_value());
    expectColumn(branch.get(timeType()), {});
    EXPECT_TRUE(std::isnan(branch.getLast(timeType())));
    EXPECT_TRUE(std::isnan(branch.getMinimum(timeType())));
    EXPECT_TRUE(std::isnan(branch.getMaximum(timeType())));
}

TEST(DataBranch, ConstructorWithASpanOfTypes)
{
    const std::array<const FlightDataType*, 3> types{&velocityType(), &timeType(), &altitudeType()};
    const Branch                               branch("span", types);
    EXPECT_EQ(branch.getTypes(),
              (std::vector<const FlightDataType*>{&timeType(), &altitudeType(), &velocityType()}));
    // getTypes() feeds another branch, as FlightDataBranch.clone() does.
    const Branch again("again", std::span<const FlightDataType* const>(branch.getTypes()));
    EXPECT_EQ(again.getTypes(), branch.getTypes());
}

TEST(DataBranch, ConstructorRejectsNoTypesAndDuplicates)
{
    // Java: IllegalArgumentException.
    EXPECT_NE(bugMessage([] {
                  const Branch b("x", std::span<const FlightDataType* const>{});
              }).find("Must specify at least one data type."),
              std::string::npos);
    EXPECT_NE(bugMessage([] {
                  const Branch b("x", {timeType(), altitudeType(), timeType()});
              }).find("Value type Time already exists."),
              std::string::npos);
    const std::array<const FlightDataType*, 1> withNull{nullptr};
    EXPECT_THROW(Branch("x", withNull), BugError);
    // A type equal to one already there (same name ignoring case) is a duplicate too.
    const FlightDataType& sameName =
        FlightDataType::getType("TIME", "qtrBranchTimeUpper", UnitGroupId::LONG_TIME);
    EXPECT_THROW(Branch("x", {timeType(), sameName}), BugError);
}

TEST(DataBranch, BranchWithoutTypes)
{
    Branch branch("Empty");
    EXPECT_EQ(branch.getLength(), 0U);
    EXPECT_FALSE(branch.hasType(timeType()));
    EXPECT_FALSE(branch.get(timeType()).has_value());
    // Java: IllegalStateException.
    EXPECT_NE(bugMessage([&branch] {
                  static_cast<void>(branch.getTypes());
              }).find("No data types have been added to branch Empty"),
              std::string::npos);
    // addPoint() without columns adds nothing but is a change.
    branch.addPoint();
    EXPECT_EQ(branch.getLength(), 0U);
    EXPECT_NE(branch.modId(), ModId::invalid());
    // setValue() adds the type.
    branch.setValue(timeType(), 3.0);
    EXPECT_EQ(branch.getTypes(), std::vector<const FlightDataType*>{&timeType()});
    EXPECT_EQ(branch.getLength(), 0U);
}

// ---- two-phase rows ----

TEST(DataBranch, AddPointOpensARowOfNaN)
{
    Branch branch("rows", {timeType(), altitudeType()});
    branch.addPoint();
    EXPECT_EQ(branch.getLength(), 1U);
    EXPECT_TRUE(std::isnan(branch.getLast(timeType())));
    EXPECT_TRUE(std::isnan(branch.getLast(altitudeType())));
    branch.setValue(timeType(), 0.5);
    EXPECT_EQ(branch.getLast(timeType()), 0.5);
    EXPECT_TRUE(std::isnan(branch.getLast(altitudeType())));  // a value not set stays NaN

    branch.addPoint();
    branch.setValue(altitudeType(), 12.0);
    EXPECT_EQ(branch.getLength(), 2U);
    expectColumn(branch.get(timeType()), {0.5, kNaN});
    expectColumn(branch.get(altitudeType()), {kNaN, 12.0});
}

TEST(DataBranch, SetValueWritesTheLastRowOnly)
{
    Branch branch = threeRows();
    branch.setValue(altitudeType(), 7.0);
    expectColumn(branch.get(altitudeType()), {0.0, 10.0, 7.0});
    expectColumn(branch.get(timeType()), {0.0, 1.0, 2.0});
    EXPECT_EQ(branch.getLast(altitudeType()), 7.0);
}

TEST(DataBranch, SetValueOfANewTypeAddsAColumnOfNaN)
{
    // Java: "New variable types can be added to the FlightDataBranch transparently".
    Branch branch = threeRows();
    branch.setValue(velocityType(), 4.0);
    EXPECT_EQ(branch.getLength(), 3U);
    expectColumn(branch.get(velocityType()), {kNaN, kNaN, 4.0});
    EXPECT_EQ(branch.getMinimum(velocityType()), 4.0);
    EXPECT_EQ(branch.getMaximum(velocityType()), 4.0);
    EXPECT_EQ(branch.getTypes(),
              (std::vector<const FlightDataType*>{&timeType(), &altitudeType(), &velocityType()}));
    branch.addPoint();
    expectColumn(branch.get(velocityType()), {kNaN, kNaN, 4.0, kNaN});
}

TEST(DataBranch, SetValueBeforeTheFirstRowOnlyUpdatesMinAndMax)
{
    Branch branch("early", {timeType()});
    branch.setValue(timeType(), 5.0);
    EXPECT_EQ(branch.getLength(), 0U);
    expectColumn(branch.get(timeType()), {});
    EXPECT_TRUE(std::isnan(branch.getLast(timeType())));
    EXPECT_EQ(branch.getMinimum(timeType()), 5.0);
    EXPECT_EQ(branch.getMaximum(timeType()), 5.0);
}

TEST(DataBranch, AddTypeAddsAColumnOfNaN)
{
    Branch      branch = threeRows();
    const ModId before = branch.modId();
    branch.addType(velocityType());
    EXPECT_GT(branch.modId(), before);
    expectColumn(branch.get(velocityType()), {kNaN, kNaN, kNaN});
    EXPECT_TRUE(std::isnan(branch.getMinimum(velocityType())));
    EXPECT_TRUE(std::isnan(branch.getMaximum(velocityType())));
    EXPECT_NE(bugMessage([&branch] {
                  branch.addType(timeType());
              }).find("Value type Time already exists."),
              std::string::npos);
}

// ---- reading ----

TEST(DataBranch, GetReturnsAnIndependentCopy)
{
    Branch branch = threeRows();
    ASSERT_TRUE(branch.get(altitudeType()).has_value());
    std::vector<double> copy = branch.get(altitudeType()).value_or(std::vector<double>{});
    expectValues(copy, {0.0, 10.0, 5.0});
    branch.addPoint();
    branch.setValue(altitudeType(), 1.0);
    expectValues(copy, {0.0, 10.0, 5.0});
    copy.at(0) = 99.0;
    EXPECT_EQ(branch.getByIndex(altitudeType(), 0), 0.0);
    EXPECT_FALSE(branch.get(velocityType()).has_value());
}

TEST(DataBranch, ViewStaysValidWhenColumnsAreAdded)
{
    Branch                     branch = threeRows();
    const std::vector<double>* view   = branch.getView(altitudeType());
    ASSERT_NE(view, nullptr);
    // New columns, through setValue() and addType(), do not move the existing ones.
    for (const FlightDataType* t : FlightDataType::allTypes())
    {
        branch.setValue(*t, 1.0);
    }
    EXPECT_EQ(branch.getView(altitudeType()), view);
    expectValues(*view, {0.0, 10.0, 1.0});
    branch.addPoint();
    EXPECT_EQ(view->size(), 4U);
}

TEST(DataBranch, GetByIndex)
{
    const Branch branch = threeRows();
    EXPECT_EQ(branch.getByIndex(timeType(), 0), 0.0);
    EXPECT_EQ(branch.getByIndex(timeType(), 2), 2.0);
    EXPECT_EQ(branch.getByIndex(altitudeType(), 1), 10.0);
    // A type the branch lacks: null in Java.
    EXPECT_EQ(branch.getByIndex(velocityType(), 1), std::nullopt);
    // Java: IllegalArgumentException("Index out of bounds"), checked before the type.
    EXPECT_NE(bugMessage([&branch] {
                  static_cast<void>(branch.getByIndex(timeType(), 3));
              }).find("out of bounds"),
              std::string::npos);
    EXPECT_THROW(static_cast<void>(branch.getByIndex(velocityType(), 3)), BugError);
    const Branch empty("empty", {timeType()});
    EXPECT_THROW(static_cast<void>(empty.getByIndex(timeType(), 0)), BugError);
}

TEST(DataBranch, GetLast)
{
    Branch branch = threeRows();
    EXPECT_EQ(branch.getLast(timeType()), 2.0);
    EXPECT_EQ(branch.getLast(altitudeType()), 5.0);
    EXPECT_TRUE(std::isnan(branch.getLast(velocityType())));
    branch.addPoint();
    EXPECT_TRUE(std::isnan(branch.getLast(timeType())));
}

// ---- minimum and maximum ----

TEST(DataBranch, MinimumAndMaximum)
{
    const Branch branch = threeRows();
    EXPECT_EQ(branch.getMinimum(altitudeType()), 0.0);
    EXPECT_EQ(branch.getMaximum(altitudeType()), 10.0);
    EXPECT_EQ(branch.getMinimum(timeType()), 0.0);
    EXPECT_EQ(branch.getMaximum(timeType()), 2.0);
    EXPECT_TRUE(std::isnan(branch.getMinimum(velocityType())));
    EXPECT_TRUE(std::isnan(branch.getMaximum(velocityType())));
}

TEST(DataBranch, MinimumAndMaximumCountEveryValueSet)
{
    // As in Java, an overwritten value still counts.
    Branch branch("overwrite", {altitudeType()});
    branch.addPoint();
    branch.setValue(altitudeType(), 5.0);
    branch.setValue(altitudeType(), -3.0);
    branch.setValue(altitudeType(), 1.0);
    EXPECT_EQ(branch.getLast(altitudeType()), 1.0);
    EXPECT_EQ(branch.getMinimum(altitudeType()), -3.0);
    EXPECT_EQ(branch.getMaximum(altitudeType()), 5.0);
}

TEST(DataBranch, MinimumAndMaximumWithNaN)
{
    Branch branch("nan", {altitudeType()});
    branch.addPoint();
    // A NaN first value makes both NaN ...
    branch.setValue(altitudeType(), kNaN);
    EXPECT_TRUE(std::isnan(branch.getMinimum(altitudeType())));
    EXPECT_TRUE(std::isnan(branch.getMaximum(altitudeType())));
    // ... which the next number replaces ...
    branch.addPoint();
    branch.setValue(altitudeType(), 2.0);
    EXPECT_EQ(branch.getMinimum(altitudeType()), 2.0);
    EXPECT_EQ(branch.getMaximum(altitudeType()), 2.0);
    // ... and a later NaN leaves them alone.
    branch.addPoint();
    branch.setValue(altitudeType(), kNaN);
    EXPECT_EQ(branch.getMinimum(altitudeType()), 2.0);
    EXPECT_EQ(branch.getMaximum(altitudeType()), 2.0);
    // Infinities are ordinary values.
    branch.setValue(altitudeType(), -std::numeric_limits<double>::infinity());
    branch.setValue(altitudeType(), std::numeric_limits<double>::infinity());
    EXPECT_EQ(branch.getMinimum(altitudeType()), -std::numeric_limits<double>::infinity());
    EXPECT_EQ(branch.getMaximum(altitudeType()), std::numeric_limits<double>::infinity());
}

// ---- types ----

TEST(DataBranch, GetTypesIsAStableSort)
{
    // TYPE_THRUST_FORCE and TYPE_THRUST_CORRECTION compare equal: they keep the order they were
    // added in, whichever it is.
    const FlightDataType& force      = type(Id::TYPE_THRUST_FORCE);
    const FlightDataType& correction = type(Id::TYPE_THRUST_CORRECTION);
    const FlightDataType& drag       = type(Id::TYPE_DRAG_FORCE);
    const Branch          first("a", {drag, correction, timeType(), force});
    EXPECT_EQ(first.getTypes(),
              (std::vector<const FlightDataType*>{&timeType(), &correction, &force, &drag}));
    const Branch second("b", {force, drag, correction});
    EXPECT_EQ(second.getTypes(), (std::vector<const FlightDataType*>{&force, &correction, &drag}));
    // Custom types (all CUSTOM with the default priority) keep their order after the built-ins.
    const FlightDataType& customB =
        FlightDataType::getType("QtRocket branch B", "qtrBranchB", UnitGroupId::NONE);
    const FlightDataType& customA =
        FlightDataType::getType("QtRocket branch A", "qtrBranchA", UnitGroupId::NONE);
    const Branch customs("c", {customB, timeType(), customA});
    EXPECT_EQ(customs.getTypes(),
              (std::vector<const FlightDataType*>{&timeType(), &customB, &customA}));
}

TEST(DataBranch, AnEqualTypeFindsTheSameColumn)
{
    // Java's map compares keys with equals(): a type with the same name ignoring case, such as
    // the replacement getType() makes when a custom expression's units change, finds the
    // column of the original.
    const FlightDataType& original =
        FlightDataType::getType("QtRocket branch expr", "qtrBranchExpr", UnitGroupId::LENGTH);
    const FlightDataType& replacement =
        FlightDataType::getType("QtRocket branch expr", "qtrBranchExpr", UnitGroupId::VELOCITY);
    ASSERT_NE(&original, &replacement);

    Branch branch("equal", {timeType(), original});
    branch.addPoint();
    branch.setValue(replacement, 3.0);
    EXPECT_TRUE(branch.hasType(replacement));
    EXPECT_EQ(branch.getLast(original), 3.0);
    EXPECT_EQ(branch.getView(replacement), branch.getView(original));
    EXPECT_EQ(branch.getMaximum(replacement), 3.0);
    EXPECT_EQ(branch.getByIndex(replacement, 0), 3.0);
    // The key stays the first object.
    EXPECT_EQ(branch.getTypes(), (std::vector<const FlightDataType*>{&timeType(), &original}));
    // Case does not matter either.
    const FlightDataType& shouting =
        FlightDataType::getType("QTROCKET BRANCH EXPR", "qtrBranchExprUpper", UnitGroupId::NONE);
    EXPECT_EQ(branch.getLast(shouting), 3.0);
    EXPECT_THROW(branch.addType(shouting), BugError);
}

TEST(DataBranch, AnEqualNonAsciiTypeFindsTheSameColumn)
{
    // Java lower-cases the names in hashCode() and compares them ignoring case in equals(), so
    // names differing in the case of a Greek letter share a column (Java: one hash, 29506).
    const FlightDataType& upper =
        FlightDataType::getType("\xCE\x94v", "qtrBranchDeltaUpper", UnitGroupId::VELOCITY);
    const FlightDataType& lower =
        FlightDataType::getType("\xCE\xB4v", "qtrBranchDeltaLower", UnitGroupId::VELOCITY);
    ASSERT_NE(&upper, &lower);
    ASSERT_TRUE(upper.equals(lower));

    Branch branch("delta", {timeType(), upper});
    branch.addPoint();
    branch.setValue(lower, 7.0);
    EXPECT_EQ(branch.getLast(upper), 7.0);
    EXPECT_EQ(branch.getTypes(), (std::vector<const FlightDataType*>{&timeType(), &upper}));
    EXPECT_THROW(Branch("both", {upper, lower}), BugError);

    const FlightDataType& theta =
        FlightDataType::getType("\xCE\x98-x", "qtrBranchThetaUpper", UnitGroupId::NONE);
    const FlightDataType& thetaLower =
        FlightDataType::getType("\xCE\xB8-X", "qtrBranchThetaLower", UnitGroupId::NONE);
    Branch thetas("theta", {theta});
    thetas.addPoint();
    thetas.setValue(thetaLower, 1.0);
    EXPECT_EQ(thetas.getTypes().size(), 1U);
    EXPECT_EQ(thetas.getLast(theta), 1.0);
}

// ---- immutability ----

TEST(DataBranch, ImmutableBranchRefusesChanges)
{
    Branch branch = threeRows();
    EXPECT_TRUE(branch.isMutable());
    const auto line = std::source_location::current().line() + 1;
    branch.immute();
    branch.immute();  // repeated calls do nothing
    EXPECT_FALSE(branch.isMutable());

    const std::string where = "DataBranchTests.cpp:" + std::to_string(line);
    EXPECT_NE(bugMessage([&branch] { branch.addPoint(); }).find(where), std::string::npos);
    EXPECT_NE(bugMessage([&branch] { branch.setValue(timeType(), 1.0); }).find(where),
              std::string::npos);
    EXPECT_NE(bugMessage([&branch] {
                  branch.setValue(velocityType(), 1.0);
              }).find("Object has been made immutable at " + where),
              std::string::npos);
    EXPECT_THROW(branch.addType(velocityType()), BugError);

    // Nothing changed, and reading still works.
    EXPECT_EQ(branch.getLength(), 3U);
    EXPECT_FALSE(branch.hasType(velocityType()));
    EXPECT_EQ(branch.getLast(timeType()), 2.0);
    EXPECT_EQ(branch.getMaximum(altitudeType()), 10.0);
    expectColumn(branch.get(altitudeType()), {0.0, 10.0, 5.0});
}

TEST(DataBranch, RefusalsAreRaisedAtTheCaller)
{
    Branch branch = threeRows();
    branch.immute();
    std::source_location before;
    expectRaisedAfter(catchBug([&branch, &before] {
                          before = std::source_location::current();
                          branch.addPoint();
                      }),
                      before);
    expectRaisedAfter(catchBug([&branch, &before] {
                          before = std::source_location::current();
                          branch.setValue(timeType(), 1.0);
                      }),
                      before);
    expectRaisedAfter(catchBug([&branch, &before] {
                          before = std::source_location::current();
                          branch.addType(velocityType());
                      }),
                      before);
}

TEST(DataBranch, AssigningToAnImmutableBranchIsRefused)
{
    Branch     frozen = threeRows();
    const auto line   = std::source_location::current().line() + 1;
    frozen.immute();
    const Branch other("other", {velocityType()});

    const std::string where = "DataBranchTests.cpp:" + std::to_string(line);
    EXPECT_NE(bugMessage([&frozen, &other] { frozen = other; }).find(where), std::string::npos);
    EXPECT_NE(bugMessage([&frozen] { frozen = Branch("moved", {velocityType()}); }).find(where),
              std::string::npos);
    // Nothing changed.
    EXPECT_EQ(frozen.getName(), "three");
    EXPECT_EQ(frozen.getLength(), 3U);
    EXPECT_FALSE(frozen.hasType(velocityType()));
    EXPECT_FALSE(frozen.isMutable());

    // Assigning an immutable branch to a mutable one copies its immutability, as a copy does.
    Branch target("target", {timeType()});
    target = frozen;
    EXPECT_FALSE(target.isMutable());
    EXPECT_EQ(target.modId(), frozen.modId());
    EXPECT_EQ(target.getLength(), 3U);
    EXPECT_THROW(target = other, BugError);

    // Assigning a branch to itself changes nothing.
    Branch      self   = threeRows();
    const ModId selfId = self.modId();
    // A self-assignment on purpose, through a reference.
    const Branch& alias = self;
    self                = alias;
    EXPECT_EQ(self.modId(), selfId);
    EXPECT_EQ(self.getLength(), 3U);
}

// ---- modification ids ----

TEST(DataBranch, EveryChangeDrawsAModId)
{
    Branch branch("mod", {timeType()});
    EXPECT_EQ(branch.modId(), ModId::invalid());
    branch.addPoint();
    const ModId afterPoint = branch.modId();
    EXPECT_GT(afterPoint, ModId::zero());
    branch.setValue(timeType(), 1.0);
    const ModId afterValue = branch.modId();
    EXPECT_GT(afterValue, afterPoint);
    branch.addType(altitudeType());
    EXPECT_GT(branch.modId(), afterValue);
    // Reading changes nothing.
    const ModId current = branch.modId();
    static_cast<void>(branch.get(timeType()));
    static_cast<void>(branch.getLast(timeType()));
    static_cast<void>(branch.getTypes());
    EXPECT_EQ(branch.modId(), current);
    // immute() is not a change of the data.
    branch.immute();
    EXPECT_EQ(branch.modId(), current);
}

// ---- copies ----

TEST(DataBranch, CopiesAreIndependent)
{
    Branch original = threeRows();
    Branch copy     = original;
    EXPECT_EQ(copy.getName(), "three");
    EXPECT_EQ(copy.modId(), original.modId());
    EXPECT_EQ(copy.getTypes(), original.getTypes());

    copy.addPoint();
    copy.setValue(altitudeType(), 100.0);
    copy.setValue(velocityType(), 2.0);
    EXPECT_EQ(original.getLength(), 3U);
    EXPECT_EQ(original.getMaximum(altitudeType()), 10.0);
    EXPECT_FALSE(original.hasType(velocityType()));
    EXPECT_EQ(copy.getLength(), 4U);
    EXPECT_EQ(copy.getMaximum(altitudeType()), 100.0);

    original.setValue(timeType(), -1.0);
    EXPECT_EQ(copy.getByIndex(timeType(), 2), 2.0);
    EXPECT_EQ(copy.getMinimum(timeType()), 0.0);
    // Each has its own storage.
    EXPECT_NE(copy.getView(timeType()), original.getView(timeType()));

    // Assignment replaces the whole branch.
    copy = original;
    EXPECT_EQ(copy.getLength(), 3U);
    EXPECT_FALSE(copy.hasType(velocityType()));
    EXPECT_EQ(copy.getLast(timeType()), -1.0);
}

TEST(DataBranch, CopyKeepsImmutabilityAndCloneDoesNot)
{
    Branch original = threeRows();
    original.immute();

    const Branch copy = original;
    EXPECT_FALSE(copy.isMutable());

    // clone(): FlightDataBranch.clone() gives a mutable branch with the same data and ModId.
    Branch clone = original.clone();
    EXPECT_TRUE(clone.isMutable());
    EXPECT_EQ(clone.modId(), original.modId());
    EXPECT_EQ(clone.getName(), original.getName());
    EXPECT_EQ(clone.getTypes(), original.getTypes());
    expectColumn(clone.get(altitudeType()), {0.0, 10.0, 5.0});
    EXPECT_EQ(clone.getMinimum(altitudeType()), 0.0);
    EXPECT_EQ(clone.getMaximum(altitudeType()), 10.0);
    clone.addPoint();
    clone.setValue(altitudeType(), 20.0);
    EXPECT_EQ(clone.getMaximum(altitudeType()), 20.0);
    EXPECT_EQ(original.getMaximum(altitudeType()), 10.0);
    EXPECT_EQ(original.getLength(), 3U);
    EXPECT_FALSE(original.isMutable());
}

TEST(DataBranch, MoveKeepsTheData)
{
    Branch original = threeRows();
    Branch moved    = std::move(original);
    EXPECT_EQ(moved.getLength(), 3U);
    EXPECT_EQ(moved.getLast(altitudeType()), 5.0);
    moved.addPoint();
    EXPECT_EQ(moved.getLength(), 4U);
}

// ---- subclasses ----

/// A branch with state of its own, as FlightDataBranch has its events.
class EventBranch final : public Branch
{
public:
    using Branch::Branch;

    /// As FlightDataBranch.addEvent(): refused when immutable, and a change of the branch.
    void addEvent(double time, std::source_location where = std::source_location::current())
    {
        checkMutable(where);
        m_events.push_back(time);
        markModified();
    }

    [[nodiscard]] const std::vector<double>& getEvents() const noexcept { return m_events; }

    /// As FlightDataBranch.clone(): the columns through DataBranch::clone(), and the events.
    [[nodiscard]] EventBranch cloneWithEvents() const { return {Branch::clone(), m_events}; }

private:
    EventBranch(Branch columns, std::vector<double> events)
      : Branch(std::move(columns)), m_events(std::move(events))
    {
    }

    std::vector<double> m_events;
};

TEST(DataBranch, SubclassesCheckMutabilityAndDrawModIds)
{
    EventBranch branch("events", {timeType()});
    branch.addPoint();
    const ModId before = branch.modId();
    branch.addEvent(1.5);
    EXPECT_GT(branch.modId(), before);
    EXPECT_EQ(branch.getEvents(), std::vector<double>{1.5});

    const auto line = std::source_location::current().line() + 1;
    branch.immute();
    std::source_location calledAt;
    const BugError       error = catchBug([&branch, &calledAt] {
        calledAt = std::source_location::current();
        branch.addEvent(2.0);
    });
    const std::string    where = "DataBranchTests.cpp:" + std::to_string(line);
    EXPECT_NE(std::string(error.what()).find("Object has been made immutable at " + where),
              std::string::npos)
        << error.what();
    expectRaisedAfter(error, calledAt);
    EXPECT_EQ(branch.getEvents(), std::vector<double>{1.5});
}

TEST(DataBranch, SubclassesCloneThroughTheBase)
{
    EventBranch branch("events", {timeType()});
    branch.addPoint();
    branch.addEvent(1.5);
    branch.immute();

    // A clone is mutable and keeps the ModId, the columns and the events.
    EventBranch clone = branch.cloneWithEvents();
    EXPECT_TRUE(clone.isMutable());
    EXPECT_EQ(clone.modId(), branch.modId());
    EXPECT_EQ(clone.getEvents(), branch.getEvents());
    EXPECT_EQ(clone.getLength(), 1U);
    clone.addEvent(3.0);
    EXPECT_GT(clone.modId(), branch.modId());
    EXPECT_EQ(branch.getEvents().size(), 1U);
}

TEST(DataBranch, ASubclassIsDestroyedThroughTheBase)
{
    // Java's DataBranch is abstract; here the destructor is virtual, so a branch held as a
    // DataBranch frees its subclass's state too (AddressSanitizer reports a mismatched delete
    // otherwise).
    static_assert(std::has_virtual_destructor_v<Branch>);
    const std::array<const FlightDataType*, 1> types{&timeType()};
    auto                                       events =
        std::make_unique<EventBranch>("events", std::span<const FlightDataType* const>(types));
    events->addEvent(1.0);
    events->addEvent(2.0);
    std::unique_ptr<Branch> branch = std::move(events);
    branch->addPoint();
    EXPECT_EQ(branch->getLength(), 1U);
    branch.reset();
    EXPECT_EQ(branch, nullptr);
}

// ---- another data type ----

/// A minimal data type of its own, a DataType other than FlightDataType, as the component
/// analysis' CADataType is (componentanalysis/CADataType.h).
class TestType final : public QtRocket::DataType
{
public:
    TestType(std::string name, int priority) : m_name(std::move(name)), m_priority(priority) { }

    [[nodiscard]] const std::string&         getName() const override { return m_name; }
    [[nodiscard]] const std::string&         getSymbol() const override { return m_name; }
    [[nodiscard]] const QtRocket::UnitGroup& getUnitGroup() const override
    {
        return QtRocket::unitGroup(UnitGroupId::NONE);
    }
    [[nodiscard]] bool equals(const TestType& other) const { return m_name == other.m_name; }
    [[nodiscard]] int  hashCode() const { return static_cast<int>(m_name.size()); }
    [[nodiscard]] int  compareTo(const TestType& other) const
    {
        return m_priority - other.m_priority;
    }

private:
    std::string m_name;
    int         m_priority;
};

TEST(DataBranch, WorksWithAnyDataType)
{
    const TestType                 first("first", 2);
    const TestType                 second("second", 1);
    const TestType                 sameAsFirst("first", 5);
    QtRocket::DataBranch<TestType> branch("custom", {first, second});
    branch.addPoint();
    branch.setValue(first, 1.5);
    branch.setValue(sameAsFirst, 2.5);  // equal to first: the same column
    EXPECT_EQ(branch.getLast(first), 2.5);
    EXPECT_EQ(branch.getMinimum(first), 1.5);
    EXPECT_EQ(branch.getTypes(), (std::vector<const TestType*>{&second, &first}));
}

/// @p count types named "type 0", "type 1", ..., all of one priority.
[[nodiscard]] std::vector<TestType> numberedTypes(std::size_t count)
{
    std::vector<TestType> types;
    types.reserve(count);
    for (std::size_t i = 0; i < count; i++)
    {
        types.emplace_back(std::format("type {}", i), 0);
    }
    return types;
}

/// The addresses of @p types, in order.
[[nodiscard]] std::vector<const TestType*> addressesOf(const std::vector<TestType>& types)
{
    std::vector<const TestType*> addresses;
    addresses.reserve(types.size());
    for (const TestType& type : types)
    {
        addresses.push_back(&type);
    }
    return addresses;
}

// A column is found by a type that is another object but equal to the column's type, however
// many columns the branch has and however many of their types share a hash code (TestType's is
// the length of the name, so every ten or hundred types here have the same one).
TEST(DataBranch, AnEqualTypeIsFoundAmongManyColumns)
{
    const std::vector<TestType>        types     = numberedTypes(2000);
    const std::vector<const TestType*> addresses = addressesOf(types);
    QtRocket::DataBranch<TestType>     branch("many", std::span<const TestType* const>(addresses));
    branch.addPoint();
    branch.setValue(TestType("type 1999", 7), 4.5);
    branch.setValue(TestType("type 0", 7), 1.5);
    branch.setValue(TestType("type 1000", 7), 2.5);
    EXPECT_EQ(branch.getLast(types.at(1999)), 4.5);
    EXPECT_EQ(branch.getLast(types.at(0)), 1.5);
    EXPECT_EQ(branch.getLast(types.at(1000)), 2.5);
    EXPECT_TRUE(std::isnan(branch.getLast(types.at(1001))));
    EXPECT_TRUE(branch.hasType(TestType("type 1234", 7)));
    EXPECT_FALSE(branch.hasType(TestType("type 2000", 7)));
    EXPECT_FALSE(branch.hasType(TestType("Type 5", 7)));
    // A type equal to a column's is refused as a new column, the last one too.
    EXPECT_EQ(bugMessage([&branch] { branch.addType(TestType("type 1999", 7)); }),
              bugMessage([&branch] { branch.addType(TestType("type 1999", 8)); }));
    EXPECT_NE(bugMessage([&branch] { branch.addType(TestType("type 1999", 7)); }), "");
    // A copy and a moved branch find it too.
    const QtRocket::DataBranch<TestType> copy(branch);
    EXPECT_EQ(copy.getLast(TestType("type 1000", 9)), 2.5);
    QtRocket::DataBranch<TestType> target("target");
    target = std::move(branch);
    EXPECT_EQ(target.getLast(TestType("type 1999", 9)), 4.5);
    EXPECT_FALSE(target.hasType(TestType("type 2000", 9)));
}

// An optional measurement: the seconds it takes to make a branch with a growing number of
// columns whose types have hash codes of their own, which doubles with the number when a
// column is found in constant time (Java keeps its columns in a LinkedHashMap).
TEST(DataBranch, DISABLED_PrintsTheTimeOfMakingABranchOfManyColumns)
{
    for (const std::size_t count : {std::size_t{25000}, std::size_t{50000}, std::size_t{100000}})
    {
        std::vector<const FlightDataType*> types;
        types.reserve(count);
        for (std::size_t i = 0; i < count; i++)
        {
            types.push_back(&FlightDataType::getType(std::format("qtrMany {} {}", count, i),
                                                     std::format("qtrMany{}x{}", count, i),
                                                     UnitGroupId::NONE));
        }
        const auto   start = std::chrono::steady_clock::now();
        const Branch branch("many", std::span<const FlightDataType* const>(types));
        const std::chrono::duration<double> taken = std::chrono::steady_clock::now() - start;
        RecordProperty(std::format("seconds_for_{}_columns", count),
                       std::format("{}", taken.count()));
        EXPECT_EQ(branch.getTypes().size(), count);
    }
}

}  // namespace
