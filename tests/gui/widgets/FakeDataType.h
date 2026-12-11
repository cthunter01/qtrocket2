#pragma once

// A kind of data type of the tests' own, neither the flight data types nor Milestone 7's
// component analysis types, so that the tests of the widgets that are generic over the kind of
// data type (DataTypeComboBox, PlotTypeSelector, GenericPlotPanel) show that nothing of
// FlightDataType is left in them. FakeDataTypeAdapter tells the widgets about it.

#include <cstddef>
#include <string>
#include <vector>

#include "QtRocket/simulation/DataType.h"

namespace QtRocket
{
class UnitGroup;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// A data type of the tests' own kind: a name (which may hold HTML tags, as OpenRocket's
/// component analysis types' do), a unit group, a group (an index into FakeDataTypeAdapter's
/// groups), a priority within the group and a hash code given outright, so that a test knows the
/// order of a combo box's model (Java's HashSet: the order of the hash codes' buckets).
/// equals() compares the names ignoring ASCII case; compareTo() the groups, then the priorities.
/// The types of fakeDataTypes() live for the whole process.
class FakeDataType final : public QtRocket::DataType
{
public:
    FakeDataType(std::string name, const UnitGroup& unitGroup, std::size_t group, int priority,
                 int hashCode);
    ~FakeDataType() override;
    FakeDataType(const FakeDataType&)            = delete;
    FakeDataType& operator=(const FakeDataType&) = delete;
    FakeDataType(FakeDataType&&)                 = delete;
    FakeDataType& operator=(FakeDataType&&)      = delete;

    [[nodiscard]] const std::string& getName() const override { return m_name; }
    /// The name as the symbol.
    [[nodiscard]] const std::string& getSymbol() const override { return m_name; }
    [[nodiscard]] const UnitGroup&   getUnitGroup() const override { return *m_unitGroup; }

    [[nodiscard]] std::size_t group() const noexcept { return m_group; }
    [[nodiscard]] bool        equals(const FakeDataType& other) const;
    [[nodiscard]] int         hashCode() const noexcept { return m_hashCode; }
    [[nodiscard]] int         compareTo(const FakeDataType& other) const noexcept;

private:
    std::string      m_name;
    const UnitGroup* m_unitGroup;
    std::size_t      m_group;
    int              m_priority;
    int              m_hashCode;
};

/// The groups of the fake kind: their titles (FakeDataTypeAdapter::groupTitles()) are "Lengths",
/// "Speeds" and "Unused" (which no type of fakeDataTypes() is in).
inline constexpr std::size_t kFakeLengths = 0;
inline constexpr std::size_t kFakeSpeeds  = 1;
inline constexpr std::size_t kFakeUnused  = 2;

/// The fake types, in this order (hash codes 3, 1, 2, 0: a combo box's model lists them in the
/// reverse order; the texts FakeDataTypeAdapter shows in brackets):
/// - "Span" [Span], lengths, priority 1;
/// - "Chord" [Chord], lengths, priority 0;
/// - "<html>Sweep<sup>2</sup></html>" [Sweep2], speeds (in velocity units), priority 1;
/// - "Speed" [Speed], speeds, priority 0.
[[nodiscard]] std::vector<const FakeDataType*> fakeDataTypes();
/// The same as the DataTypes the generic widgets take.
[[nodiscard]] std::vector<const QtRocket::DataType*> fakeTypes();
/// The fake type named @p name (fakeDataTypes()).
[[nodiscard]] const FakeDataType& fakeType(const std::string& name);
/// A type equal to "Span" (its name in capitals, "SPAN"), another object, in the lengths group
/// with priority 2 and hash code 3.
[[nodiscard]] const FakeDataType& fakeSpanInCapitals();

}  // namespace QtRocket::Gui::Test
