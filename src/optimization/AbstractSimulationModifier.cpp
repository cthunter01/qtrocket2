#include "QtRocket/optimization/AbstractSimulationModifier.h"

#include <expected>
#include <utility>

#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

AbstractSimulationModifier::AbstractSimulationModifier(Texts            texts,
                                                       RelatedComponent relatedComponent,
                                                       UnitGroupId      unitGroup)
  : m_texts(std::move(texts)), m_relatedComponent(relatedComponent), m_unitGroup(unitGroup)
{
}

Result<double> AbstractSimulationModifier::getCurrentScaledValue(const Simulation& simulation) const
{
    const Result<double> value = getCurrentSIValue(simulation);
    if (!value.has_value())
    {
        return std::unexpected(value.error());
    }
    return toScaledValue(*value);
}

Result<void> AbstractSimulationModifier::initialize(Simulation& /*simulation*/) const
{
    // Default is no-op.
    return {};
}

double AbstractSimulationModifier::toScaledValue(double value) const
{
    if (MathUtil::equals(m_minValue, m_maxValue))
    {
        if (value > m_maxValue)
        {
            return 1.0;
        }
        if (value < m_minValue)
        {
            return 0.0;
        }
        return 0.5;
    }
    return MathUtil::map(value, m_minValue, m_maxValue, 0.0, 1.0);
}

double AbstractSimulationModifier::toBaseValue(double value) const
{
    return MathUtil::map(value, 0.0, 1.0, m_minValue, m_maxValue);
}

void AbstractSimulationModifier::setMinValue(double value)
{
    if (MathUtil::equals(m_minValue, value))
    {
        return;
    }
    m_minValue = value;
    // NOLINTNEXTLINE(readability-use-std-min-max): Java's if, kept for its NaN and signed zeros
    if (m_maxValue < m_minValue)
    {
        m_maxValue = m_minValue;
    }
    fireChangeEvent();
}

void AbstractSimulationModifier::setMaxValue(double value)
{
    if (MathUtil::equals(m_maxValue, value))
    {
        return;
    }
    m_maxValue = value;
    // NOLINTNEXTLINE(readability-use-std-min-max): Java's if, kept for its NaN and signed zeros
    if (m_minValue > m_maxValue)
    {
        m_minValue = m_maxValue;
    }
    fireChangeEvent();
}

bool AbstractSimulationModifier::equals(const SimulationModifier& other) const
{
    if (this == &other)
    {
        return true;
    }
    // Java: getClass() != obj.getClass().
    const auto* const that = dynamic_cast<const AbstractSimulationModifier*>(&other);
    if (that == nullptr || typeid(*this) != typeid(other))
    {
        return false;
    }
    return m_texts.description == that->m_texts.description && m_texts.name == that->m_texts.name &&
           m_relatedComponent == that->m_relatedComponent && m_unitGroup == that->m_unitGroup;
}

}  // namespace QtRocket
