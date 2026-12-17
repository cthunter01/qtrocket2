#include "QtRocket/simulation/montecarlo/MetricStatistics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

MetricStatistics::MetricStatistics(std::span<const double> values)
{
    if (values.empty())
    {
        bug("At least one finite value is required");
    }
    m_sortedValues.reserve(values.size());
    for (const double value : values)
    {
        if (std::isfinite(value))
        {
            m_sortedValues.push_back(value);
        }
    }
    if (m_sortedValues.empty())
    {
        bug("At least one finite value is required");
    }
    QTROCKET_ASSERT(m_sortedValues.size() <=
                    static_cast<std::size_t>(std::numeric_limits<int>::max()));
    // Java's finiteValues.sort(Comparator.naturalOrder()): Double.compareTo, -0.0 before 0.0.
    std::ranges::sort(m_sortedValues,
                      [](double a, double b) { return MathUtil::javaDoubleCompare(a, b) < 0; });

    // The sums run over the sorted values, as Java's do.
    const auto count = static_cast<double>(m_sortedValues.size());
    double     total = 0.0;
    for (const double value : m_sortedValues)
    {
        total += value;
    }
    m_mean = total / count;

    double squaredDeviations = 0.0;
    for (const double value : m_sortedValues)
    {
        const double deviation = value - m_mean;
        squaredDeviations += deviation * deviation;
    }
    m_standardDeviation =
        m_sortedValues.size() > 1 ? std::sqrt(squaredDeviations / (count - 1.0)) : 0.0;
}

MetricStatistics MetricStatistics::from(std::span<const double> values)
{
    return MetricStatistics(values);
}

int MetricStatistics::getSampleCount() const noexcept
{
    return static_cast<int>(m_sortedValues.size());
}

double MetricStatistics::getMedian() const noexcept
{
    const std::size_t size        = m_sortedValues.size();
    const std::size_t upperMiddle = size / 2;
    if (size % 2 != 0)
    {
        return m_sortedValues[upperMiddle];
    }
    const double lowerValue = m_sortedValues[upperMiddle - 1];
    const double upperValue = m_sortedValues[upperMiddle];
    return lowerValue + ((upperValue - lowerValue) / 2.0);
}

double MetricStatistics::getQuantile(double probability) const
{
    // Not "probability <= 0": a NaN is refused too, as in Java.
    if (!(probability > 0) || probability > 1)
    {
        bug("Probability must be in the range (0, 1]");
    }
    const int rank =
        MathUtil::javaIntCast(std::ceil(probability * static_cast<double>(m_sortedValues.size())));
    return m_sortedValues.at(static_cast<std::size_t>(std::max(0, rank - 1)));
}

}  // namespace QtRocket
