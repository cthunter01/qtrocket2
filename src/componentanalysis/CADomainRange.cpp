#include "QtRocket/componentanalysis/CADomainRange.h"

#include <cmath>
#include <limits>

#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

CADomainRange::CADomainRange(const CADomainDataType& type) noexcept
  : m_type(&type), m_min(type.getMin()), m_max(type.getMax()), m_delta(type.getDelta())
{
}

void CADomainRange::setMin(double min) noexcept
{
    if (!std::isnan(min))
    {
        // OpenRocket bug 130: bounded by the type's constant default minimum, not by a minimum a
        // user set before.
        m_min = MathUtil::clamp(min, m_type->getMin(), m_max);
    }
}

void CADomainRange::setMax(double max) noexcept
{
    if (!std::isnan(max))
    {
        // OpenRocket bug 130: bounded by the type's constant default maximum, not by a maximum a
        // user set before.
        m_max = MathUtil::clamp(max, m_min, m_type->getMax());
    }
}

void CADomainRange::setDelta(double delta) noexcept
{
    if (!std::isnan(delta))
    {
        m_delta =
            MathUtil::clamp(delta, m_type->getMinDelta(), std::numeric_limits<double>::infinity());
    }
}

void CADomainRange::reset() noexcept
{
    m_min   = m_type->getMin();
    m_max   = m_type->getMax();
    m_delta = m_type->getDelta();
}

}  // namespace QtRocket
