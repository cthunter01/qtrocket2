#include "QtRocket/componentanalysis/CADataBranch.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <initializer_list>
#include <limits>
#include <optional>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/simulation/DataBranch.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

namespace
{

/// What get() gives for a column the branch does not have (Java: Collections.emptyList()).
[[nodiscard]] const std::vector<double>& emptyColumn()
{
    static const std::vector<double> kEmptyColumn;
    return kEmptyColumn;
}

}  // namespace

CADataBranch::CADataBranch(std::string name) : DataBranch<CADataType>(std::move(name)) { }

CADataBranch::CADataBranch(std::string                                                     name,
                           std::initializer_list<std::reference_wrapper<const CADataType>> types)
  : DataBranch<CADataType>(std::move(name))
{
    for (const CADataType& type : types)
    {
        CADataBranch::addType(type);
    }
}

void CADataBranch::addType(const CADataType& type, std::source_location where)
{
    // The base class pads its new column with NaN to the current length (which Java's override
    // does by hand: a type added after the first point would otherwise stay shorter).
    DataBranch<CADataType>::addType(type, where);

    if (!type.isDomainType())
    {
        // Component data lives in the component columns; the base class' column only exists so
        // that getTypes() reports the type.
        m_componentColumns.insert_or_assign(type.getId(), TypeColumns{});
    }
}

void CADataBranch::addPoint(std::source_location where)
{
    DataBranch<CADataType>::addPoint(where);

    for (auto& [typeId, columns] : m_componentColumns)
    {
        for (auto& [componentId, column] : columns)
        {
            column.values.push_back(std::numeric_limits<double>::quiet_NaN());
        }
    }
}

void CADataBranch::setValue(const CADataType& type, const Uuid& componentId, double value,
                            std::source_location where)
{
    checkMutable(where);

    if (type.isDomainType())
    {
        bug("Use setDomainValue for CADomainDataType", where);
    }

    // Ensure the type exists
    auto typeColumns = m_componentColumns.find(type.getId());
    if (typeColumns == m_componentColumns.end())
    {
        addType(type, where);
        typeColumns = m_componentColumns.find(type.getId());
    }

    const auto [entry, added] = typeColumns->second.try_emplace(componentId);
    ComponentColumn& column   = entry->second;
    if (added)
    {
        column.values.assign(getLength(), std::numeric_limits<double>::quiet_NaN());
    }

    if (!column.values.empty())
    {
        column.values.back() = value;
    }

    // Update min and max values
    if (std::isnan(column.minimum) || value < column.minimum)
    {
        column.minimum = value;
    }
    if (std::isnan(column.maximum) || value > column.maximum)
    {
        column.maximum = value;
    }

    markModified();
}

void CADataBranch::setDomainValue(const CADomainDataType& domainType, double value,
                                  std::source_location where)
{
    checkMutable(where);

    // Use the existing DataBranch functionality for domain values
    DataBranch<CADataType>::setValue(domainType, value, where);

    markModified();
}

std::optional<std::vector<double>> CADataBranch::getClone(const CADataType& type,
                                                          const Uuid&       componentId) const
{
    if (type.isDomainType())
    {
        return DataBranch<CADataType>::get(type);
    }
    const ComponentColumn* const column = findColumn(type, componentId);
    if (column == nullptr)
    {
        return std::nullopt;
    }
    return column->values;
}

const std::vector<double>& CADataBranch::get(const CADataType& type, const Uuid& componentId) const
{
    if (type.isDomainType())
    {
        const std::vector<double>* const view = getView(type);
        return view != nullptr ? *view : emptyColumn();
    }
    const ComponentColumn* const column = findColumn(type, componentId);
    return column != nullptr ? column->values : emptyColumn();
}

std::optional<double> CADataBranch::getByIndex(const CADataType& type, const Uuid& componentId,
                                               std::size_t index) const
{
    if (index >= getLength())
    {
        bug(std::format("Index {} out of bounds (length {})", index, getLength()));
    }

    if (type.isDomainType())
    {
        return DataBranch<CADataType>::getByIndex(type, index);
    }

    const ComponentColumn* const column = findColumn(type, componentId);
    if (column == nullptr)
    {
        return std::nullopt;
    }
    return column->values.at(index);
}

double CADataBranch::getLast(const CADataType& type, const Uuid& componentId) const
{
    if (type.isDomainType())
    {
        return DataBranch<CADataType>::getLast(type);
    }

    const ComponentColumn* const column = findColumn(type, componentId);
    if (column == nullptr || column->values.empty())
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return column->values.back();
}

double CADataBranch::getMinimum(const CADataType& type, const Uuid& componentId) const
{
    if (type.isDomainType())
    {
        return DataBranch<CADataType>::getMinimum(type);
    }

    const ComponentColumn* const column = findColumn(type, componentId);
    return column != nullptr ? column->minimum : std::numeric_limits<double>::quiet_NaN();
}

double CADataBranch::getMaximum(const CADataType& type, const Uuid& componentId) const
{
    if (type.isDomainType())
    {
        return DataBranch<CADataType>::getMaximum(type);
    }

    const ComponentColumn* const column = findColumn(type, componentId);
    return column != nullptr ? column->maximum : std::numeric_limits<double>::quiet_NaN();
}

const CADataBranch::ComponentColumn* CADataBranch::findColumn(const CADataType& type,
                                                              const Uuid&       componentId) const
{
    const auto typeColumns = m_componentColumns.find(type.getId());
    if (typeColumns == m_componentColumns.end())
    {
        return nullptr;
    }
    const auto column = typeColumns->second.find(componentId);
    return column != typeColumns->second.end() ? &column->second : nullptr;
}

}  // namespace QtRocket
