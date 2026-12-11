#include "QtRocket/gui/widgets/FlightDataTypeAdapter.h"

#include <cstddef>
#include <vector>

#include <QString>

#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/simulation/DataType.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightDataTypeGroup.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

const FlightDataTypeAdapter& FlightDataTypeAdapter::instance() noexcept
{
    static const FlightDataTypeAdapter kAdapter{};
    return kAdapter;
}

std::vector<QString> FlightDataTypeAdapter::groupTitles() const
{
    std::vector<QString> titles;
    titles.reserve(kAllFlightDataTypeGroups.size());
    for (const FlightDataTypeGroup group : kAllFlightDataTypeGroups)
    {
        titles.push_back(enumText(group));
    }
    return titles;
}

std::size_t FlightDataTypeAdapter::groupOf(const DataType& type) const
{
    return groupIndex(typed<FlightDataType>(type).getGroup());
}

QString FlightDataTypeAdapter::text(const DataType& type) const
{
    return flightDataTypeText(typed<FlightDataType>(type));
}

bool FlightDataTypeAdapter::equals(const DataType& left, const DataType& right) const
{
    return typed<FlightDataType>(left).equals(typed<FlightDataType>(right));
}

int FlightDataTypeAdapter::hashCode(const DataType& type) const
{
    return typed<FlightDataType>(type).hashCode();
}

int FlightDataTypeAdapter::compare(const DataType& left, const DataType& right) const
{
    return typed<FlightDataType>(left).compareTo(typed<FlightDataType>(right));
}

std::size_t FlightDataTypeAdapter::groupIndex(FlightDataTypeGroup group)
{
    for (std::size_t index = 0; index < kAllFlightDataTypeGroups.size(); ++index)
    {
        if (kAllFlightDataTypeGroups.at(index) == group)
        {
            return index;
        }
    }
    QTROCKET_UNREACHABLE();
}

std::vector<const DataType*> FlightDataTypeAdapter::dataTypes(
    const std::vector<const FlightDataType*>& types)
{
    return {types.begin(), types.end()};
}

std::vector<const FlightDataType*> FlightDataTypeAdapter::flightDataTypes(
    const std::vector<const DataType*>& types)
{
    std::vector<const FlightDataType*> result;
    result.reserve(types.size());
    for (const DataType* const type : types)
    {
        result.push_back(flightDataType(type));
    }
    return result;
}

const FlightDataType* FlightDataTypeAdapter::flightDataType(const DataType* type)
{
    return type == nullptr ? nullptr : &typed<FlightDataType>(*type);
}

}  // namespace QtRocket::Gui
