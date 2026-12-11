// The flight data types as the widgets generic over the kind of data type see them
// (FlightDataTypeAdapter: OpenRocket's GroupableAndSearchableComboBox<FlightDataTypeGroup,
// FlightDataType> and PlotTypeSelector over FlightDataTypes): the groups by priority, the names in
// the user's language, FlightDataType's equality, hash codes and order, and the conversions of the
// plot tab's vectors.

#include "QtRocket/gui/widgets/FlightDataTypeAdapter.h"

#include <cstddef>
#include <tuple>
#include <vector>

#include <QString>

#include <gtest/gtest.h>

#include "FakeDataType.h"
#include "GuiTestSupport.h"
#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using FlightDataTypeAdapterTest = Gui::Test::GuiTest;
using Id                        = FlightDataTypeId;

[[nodiscard]] const FlightDataType& flight(Id id)
{
    return FlightDataType::builtin(id);
}

/// The names of kAllFlightDataTypeGroups, in their order.
[[nodiscard]] std::vector<QString> flightGroupTitles()
{
    std::vector<QString> titles;
    titles.reserve(kAllFlightDataTypeGroups.size());
    for (const FlightDataTypeGroup group : kAllFlightDataTypeGroups)
    {
        titles.push_back(enumText(group));
    }
    return titles;
}

/// Whether FlightDataTypeAdapter::groupIndex() of each group is its place in
/// kAllFlightDataTypeGroups.
[[nodiscard]] bool eachGroupIndexIsItsPlace()
{
    for (std::size_t index = 0; index < kAllFlightDataTypeGroups.size(); ++index)
    {
        if (FlightDataTypeAdapter::groupIndex(kAllFlightDataTypeGroups.at(index)) != index)
        {
            return false;
        }
    }
    return true;
}

TEST_F(FlightDataTypeAdapterTest, TheGroupsAreTheFlightDataTypeGroupsByPriority)
{
    const FlightDataTypeAdapter& adapter = FlightDataTypeAdapter::instance();
    EXPECT_EQ(&adapter, &FlightDataTypeAdapter::instance());
    const std::vector<QString> titles = adapter.groupTitles();
    EXPECT_EQ(titles, flightGroupTitles());
    EXPECT_TRUE(eachGroupIndexIsItsPlace());
    ASSERT_EQ(titles.size(), kAllFlightDataTypeGroups.size());
    EXPECT_EQ(titles.front(), QStringLiteral("Time"));
    EXPECT_EQ(titles.back(), QStringLiteral("Custom"));
    EXPECT_EQ(adapter.groupOf(flight(Id::TYPE_ALTITUDE)),
              FlightDataTypeAdapter::groupIndex(FlightDataTypeGroup::POSITION_AND_MOTION));
}

TEST_F(FlightDataTypeAdapterTest, TheTypesAreFlightDataTypes)
{
    const FlightDataTypeAdapter& adapter  = FlightDataTypeAdapter::instance();
    const FlightDataType&        altitude = flight(Id::TYPE_ALTITUDE);
    const FlightDataType&        time     = flight(Id::TYPE_TIME);
    EXPECT_EQ(adapter.text(altitude), flightDataTypeText(altitude));
    EXPECT_EQ(adapter.text(altitude), QStringLiteral("Altitude"));
    EXPECT_EQ(adapter.sortKey(altitude), "Altitude");
    EXPECT_TRUE(adapter.equals(altitude, altitude));
    EXPECT_FALSE(adapter.equals(altitude, time));
    EXPECT_EQ(adapter.hashCode(altitude), altitude.hashCode());
    EXPECT_EQ(adapter.compare(time, altitude), time.compareTo(altitude));
    EXPECT_LT(adapter.compare(time, altitude), 0);
    EXPECT_EQ(adapter.compare(altitude, altitude), 0);
}

TEST_F(FlightDataTypeAdapterTest, ATypeOfAnotherKindIsRefused)
{
    const FlightDataTypeAdapter& adapter = FlightDataTypeAdapter::instance();
    const DataType&              fake    = Gui::Test::fakeType("Span");
    EXPECT_THROW(std::ignore = adapter.text(fake), BugError);
    EXPECT_THROW(std::ignore = adapter.groupOf(fake), BugError);
    EXPECT_THROW(std::ignore = adapter.equals(flight(Id::TYPE_ALTITUDE), fake), BugError);
    EXPECT_THROW(std::ignore = FlightDataTypeAdapter::flightDataType(&fake), BugError);
    EXPECT_THROW(std::ignore = FlightDataTypeAdapter::flightDataTypes(Gui::Test::fakeTypes()),
                 BugError);
}

TEST_F(FlightDataTypeAdapterTest, TheVectorsConvertBothWays)
{
    const std::vector<const FlightDataType*> types{&flight(Id::TYPE_TIME), nullptr,
                                                   &flight(Id::TYPE_ALTITUDE)};
    const std::vector<const DataType*>       erased = FlightDataTypeAdapter::dataTypes(types);
    ASSERT_EQ(erased.size(), 3U);
    EXPECT_EQ(erased.at(0), &flight(Id::TYPE_TIME));
    EXPECT_EQ(erased.at(1), nullptr);
    EXPECT_EQ(FlightDataTypeAdapter::flightDataTypes(erased), types);
    EXPECT_EQ(FlightDataTypeAdapter::flightDataType(nullptr), nullptr);
}

}  // namespace

}  // namespace QtRocket::Gui
