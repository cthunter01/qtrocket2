#include "QtRocket/plot/CAPlotConfiguration.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "QtRocket/componentanalysis/CADataBranch.h"
#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/plot/PlotAxisBounds.h"
#include "QtRocket/plot/PlotConfiguration.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{

template class PlotConfiguration<CADataType, CADataBranch>;

namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] const CADomainDataType& machType()
{
    return CADomainDataType::get(CADataTypeId::MACH);
}

/// The running extreme @p extreme of a column (its minimum when @p minimum, else its maximum),
/// or, when it is infinite, the smallest (largest) finite value of the column's @p values, NaN
/// when it has none (OpenRocket bug 171, see the class comment). A NaN @p extreme stays NaN.
[[nodiscard]] double drawableExtreme(double extreme, const std::vector<double>& values,
                                     bool minimum)
{
    if (!std::isinf(extreme))
    {
        return extreme;
    }
    double result = kNaN;
    for (const double value : values)
    {
        if (!std::isfinite(value))
        {
            continue;
        }
        if (std::isnan(result))
        {
            result = value;
        }
        else
        {
            result = minimum ? MathUtil::javaMin(result, value) : MathUtil::javaMax(result, value);
        }
    }
    return result;
}

/// The smaller of @p current and @p value as Java's Math.min, a NaN of either ignored (bug 46).
[[nodiscard]] double nanIgnoringMinimum(double current, double value) noexcept
{
    if (std::isnan(value))
    {
        return current;
    }
    if (std::isnan(current))
    {
        return value;
    }
    return MathUtil::javaMin(current, value);
}

/// The larger of @p current and @p value as Java's Math.max, a NaN of either ignored (bug 46).
[[nodiscard]] double nanIgnoringMaximum(double current, double value) noexcept
{
    if (std::isnan(value))
    {
        return current;
    }
    if (std::isnan(current))
    {
        return value;
    }
    return MathUtil::javaMax(current, value);
}

}  // namespace

CAPlotConfiguration::CAPlotConfiguration(std::string name, const CADomainDataType& domainType)
  : Base(std::move(name), domainType)
{
}

CAPlotConfiguration::CAPlotConfiguration(std::string name)
  : CAPlotConfiguration(std::move(name), machType())
{
}

CAPlotConfiguration::CAPlotConfiguration(std::string name, std::string nameKey,
                                         const CADomainDataType& domainType)
  : Base(std::move(name), std::move(nameKey), domainType)
{
}

std::vector<CAPlotConfiguration> CAPlotConfiguration::defaultConfigurations()
{
    std::vector<CAPlotConfiguration> configs;

    //// Total CD vs Mach
    CAPlotConfiguration totalCD(std::string(kTotalCDName), std::string(kTotalCDNameKey),
                                machType());
    totalCD.addPlotDataType(CADataType::get(CADataTypeId::TOTAL_CD), 0);
    configs.push_back(std::move(totalCD));

    return configs;
}

CAPlotConfiguration CAPlotConfiguration::customConfiguration()
{
    return {std::string(kCustomName), std::string(kCustomNameKey), machType()};
}

void CAPlotConfiguration::addPlotDataType(const CADataType& type)
{
    Base::addPlotDataType(type);
    m_components.emplace_back(std::nullopt);
}

void CAPlotConfiguration::addPlotDataType(const CADataType& type, int axis)
{
    Base::addPlotDataType(type, axis);
    m_components.emplace_back(std::nullopt);
}

void CAPlotConfiguration::removePlotDataType(std::size_t index)
{
    Base::removePlotDataType(index);
    checkComponentsRow(index);
    m_components.erase(m_components.begin() + static_cast<std::ptrdiff_t>(index));
}

const CAPlotConfiguration::Components& CAPlotConfiguration::getComponents(std::size_t index) const
{
    checkComponentsRow(index);
    return m_components[index];
}

void CAPlotConfiguration::setPlotDataComponents(std::size_t index, Components components)
{
    checkComponentsRow(index);
    m_components[index] = std::move(components);
}

std::vector<std::string> CAPlotConfiguration::getComponentNames(std::size_t            index,
                                                                const RocketComponent& root) const
{
    const Components&        components = getComponents(index);
    std::vector<std::string> names;
    if (!components.has_value())
    {
        return names;
    }
    names.reserve(components->size());
    for (const Uuid& id : *components)
    {
        const RocketComponent* component = root.findComponent(id);
        names.push_back(component != nullptr ? component->getName() : std::string{});
    }
    return names;
}

std::unique_ptr<CAPlotConfiguration::Base> CAPlotConfiguration::cloneConfiguration() const
{
    return std::make_unique<CAPlotConfiguration>(*this);
}

std::vector<Uuid> CAPlotConfiguration::retainValidComponentsOrRocket(
    std::span<const Uuid>                   selectedComponents,
    std::span<const RocketComponent* const> componentsForType)
{
    for (const RocketComponent* component : componentsForType)
    {
        QTROCKET_ASSERT(component != nullptr);
    }
    std::vector<Uuid> retained;
    for (const Uuid& id : selectedComponents)
    {
        if (std::ranges::any_of(componentsForType, [&id](const RocketComponent* component) {
                return component->getId() == id;
            }))
        {
            retained.push_back(id);
        }
    }

    if (!retained.empty())
    {
        return retained;
    }

    for (const RocketComponent* component : componentsForType)
    {
        if (component->kind() == ComponentKind::ROCKET)
        {
            return {component->getId()};
        }
    }

    // Defensive fallback for custom data types which do not provide a rocket total.
    if (componentsForType.empty())
    {
        bug("No components for the type");
    }
    return {componentsForType.front()->getId()};
}

void CAPlotConfiguration::calculateAxisBounds(std::span<const CADataBranch* const> data)
{
    for (const CADataBranch* branch : data)
    {
        QTROCKET_ASSERT(branch != nullptr);
    }
    for (std::size_t i = 0; i < getDataCount(); ++i)
    {
        const CADataType& type  = getType(i);
        const Unit&       unit  = getUnit(i);
        const int         index = getAxis(i);
        if (index < 0)
        {
            bug("fitAxes called with auto-selected axis");
        }
        if (data.empty())
        {
            bug("fitAxes called without data");
        }
        PlotAxisBounds& axis = axisBounds(index);

        // Bug 131: no start value (Java: Double.MAX_VALUE and Double.MIN_VALUE).
        double min = kNaN;
        double max = kNaN;
        if (const Components& components = m_components[i]; components.has_value())
        {
            const CADataBranch& first = *data.front();
            for (const Uuid& component : *components)
            {
                const std::vector<double>& values = first.get(type, component);
                min                               = nanIgnoringMinimum(
                    min,
                    unit.toUnit(drawableExtreme(first.getMinimum(type, component), values, true)));
                max = nanIgnoringMaximum(
                    max,
                    unit.toUnit(drawableExtreme(first.getMaximum(type, component), values, false)));
            }
        }

        for (std::size_t j = 1; j < data.size(); ++j)
        {
            // Ignore empty data
            const CADataBranch& branch = *data[j];
            if (branch.getLength() == 0)
            {
                continue;
            }
            const std::vector<double>* values = branch.getView(type);
            const std::vector<double>  none;
            const std::vector<double>& column = values != nullptr ? *values : none;
            min                               = nanIgnoringMinimum(
                min, unit.toUnit(drawableExtreme(branch.getMinimum(type), column, true)));
            max = nanIgnoringMaximum(
                max, unit.toUnit(drawableExtreme(branch.getMaximum(type), column, false)));
        }

        axis.addBound(min);
        axis.addBound(max);
    }
}

void CAPlotConfiguration::checkComponentsRow(std::size_t index) const
{
    if (index >= m_components.size())
    {
        bug(std::format("No row {} (the configuration has {})", index, m_components.size()));
    }
}

}  // namespace QtRocket
