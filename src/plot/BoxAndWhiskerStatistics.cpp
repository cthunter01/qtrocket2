#include "QtRocket/plot/BoxAndWhiskerStatistics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include "QtRocket/util/MathUtil.h"

// A port of JFreeChart 1.5.6's BoxAndWhiskerCalculator.calculateBoxAndWhiskerStatistics(list),
// calculateQ1() and calculateQ3(), and of Statistics.calculateMean(collection, false) and
// calculateMedian() (from the bytecode of jfreechart-1.5.6.jar: the artifact carries no sources).

namespace QtRocket
{

namespace
{

constexpr double kNaN      = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// The outlier thresholds and the far-out fences are this many interquartile ranges beyond the
/// quartiles.
constexpr double kOutlierRanges = 1.5;
constexpr double kFaroutRanges  = 2.0;

/// The values of @p values without the NaNs, sorted by Double.compareTo (Collections.sort).
[[nodiscard]] std::vector<double> sortedWithoutNaN(std::span<const double> values)
{
    std::vector<double> sorted;
    sorted.reserve(values.size());
    for (const double value : values)
    {
        if (!std::isnan(value))
        {
            sorted.push_back(value);
        }
    }
    std::ranges::stable_sort(
        sorted, [](double a, double b) { return MathUtil::javaDoubleCompare(a, b) < 0; });
    return sorted;
}

}  // namespace

BoxAndWhiskerStatistics::BoxAndWhiskerStatistics(std::span<const double> values)
{
    const std::vector<double> sorted = sortedWithoutNaN(values);
    m_valueCount                     = sorted.size();

    // Statistics.calculateMean(): the sum in the list's (sorted) order over the count.
    double total = 0.0;
    for (const double value : sorted)
    {
        total += value;
    }
    m_mean   = sorted.empty() ? kNaN : total / static_cast<double>(sorted.size());
    m_median = calculateMedian(sorted);
    m_q1     = calculateQ1(sorted);
    m_q3     = calculateQ3(sorted);

    const double interQuartileRange    = m_q3 - m_q1;
    const double upperOutlierThreshold = m_q3 + (interQuartileRange * kOutlierRanges);
    const double lowerOutlierThreshold = m_q1 - (interQuartileRange * kOutlierRanges);
    const double upperFaroutThreshold  = m_q3 + (interQuartileRange * kFaroutRanges);
    const double lowerFaroutThreshold  = m_q1 - (interQuartileRange * kFaroutRanges);

    double minRegularValue = kInfinity;
    double maxRegularValue = -kInfinity;
    double minOutlier      = kInfinity;
    double maxOutlier      = -kInfinity;
    for (const double value : sorted)
    {
        if (value > upperOutlierThreshold)
        {
            m_outliers.push_back(value);
            if (value > maxOutlier && value <= upperFaroutThreshold)
            {
                maxOutlier = value;
            }
        }
        else if (value < lowerOutlierThreshold)
        {
            m_outliers.push_back(value);
            if (value < minOutlier && value >= lowerFaroutThreshold)
            {
                minOutlier = value;
            }
        }
        else
        {
            minRegularValue = MathUtil::javaMin(minRegularValue, value);
            maxRegularValue = MathUtil::javaMax(maxRegularValue, value);
        }
        minOutlier = MathUtil::javaMin(minOutlier, minRegularValue);
        maxOutlier = MathUtil::javaMax(maxOutlier, maxRegularValue);
    }
    m_minRegularValue = minRegularValue;
    m_maxRegularValue = maxRegularValue;
    m_minOutlier      = minOutlier;
    m_maxOutlier      = maxOutlier;
}

double BoxAndWhiskerStatistics::calculateQ1(std::span<const double> sorted)
{
    // Java's branches for a single value (the median of [0, 0]) give what the odd count's gives.
    const std::size_t count = sorted.size();
    if (count == 0)
    {
        return kNaN;
    }
    return calculateMedian(sorted.first(count % 2 == 1 ? (count / 2) + 1 : count / 2));
}

double BoxAndWhiskerStatistics::calculateQ3(std::span<const double> sorted)
{
    // A single value is [0, 0], which is [n / 2, n - 1] too.
    const std::size_t count = sorted.size();
    if (count == 0)
    {
        return kNaN;
    }
    return calculateMedian(sorted.subspan(count / 2));
}

double BoxAndWhiskerStatistics::calculateMedian(std::span<const double> sorted)
{
    const std::size_t count = sorted.size();
    if (count == 0)
    {
        return kNaN;
    }
    if (count % 2 == 1)
    {
        return sorted[(count - 1) / 2];
    }
    return (sorted[(count / 2) - 1] + sorted[count / 2]) / 2.0;
}

}  // namespace QtRocket
