#include "QtRocket/plot/HistogramBins.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <span>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

// Ports of JFreeChart 1.5.6's HistogramDataset.addSeries() and its getMinimum() and getMaximum()
// (from the bytecode of jfreechart-1.5.6.jar: the artifact carries no sources), and of OpenRocket's
// MonteCarloMetricsPanel.binsForSampleCount() and createHistogramDataset() (swing
// gui/simulation/MonteCarloMetricsPanel.java:386-403).

namespace QtRocket
{

namespace
{

/// The fewest and the most bins of a metric's histogram.
constexpr int kMinimumBins = 5;
constexpr int kMaximumBins = 50;
/// The smallest padding of a zero spread, and its share of the value.
constexpr double kMinimumPadding  = 1.0e-9;
constexpr double kRelativePadding = 0.01;

void checkBinCount(int binCount)
{
    if (binCount < 1)
    {
        bug(std::format("The 'bins' value must be at least 1 (it is {})", binCount));
    }
}

/// HistogramDataset.getMinimum(): the smallest value by '<', from Double.MAX_VALUE (so the NaNs
/// are skipped).
[[nodiscard]] double smallestOf(std::span<const double> values)
{
    double minimum = std::numeric_limits<double>::max();
    for (const double value : values)
    {
        // NOLINTNEXTLINE(readability-use-std-min-max): Java's '<', NaN never taken, kept explicit
        if (value < minimum)
        {
            minimum = value;
        }
    }
    return minimum;
}

/// HistogramDataset.getMaximum(): the largest value by '>', from -Double.MAX_VALUE.
[[nodiscard]] double largestOf(std::span<const double> values)
{
    double maximum = -std::numeric_limits<double>::max();
    for (const double value : values)
    {
        // NOLINTNEXTLINE(readability-use-std-min-max): Java's '>', NaN never taken, kept explicit
        if (value > maximum)
        {
            maximum = value;
        }
    }
    return maximum;
}

void checkValues(std::span<const double> values)
{
    if (values.empty())
    {
        bug("Null or zero length 'values' argument");
    }
}

/// HistogramBin's constructor: a bin whose start lies above its end is refused (Java's dcmpl, so a
/// NaN boundary passes).
[[nodiscard]] HistogramBins::Bin checkedBin(double start, double end)
{
    if (start > end)
    {
        bug(std::format("HistogramBin(): startBoundary > endBoundary ({} > {})", start, end));
    }
    return HistogramBins::Bin{.start = start, .end = end, .count = 0};
}

}  // namespace

HistogramBins::HistogramBins(std::span<const double> values, int binCount, double minimum,
                             double maximum)
  : m_minimum(minimum), m_maximum(maximum), m_valueCount(values.size())
{
    checkBinCount(binCount);
    const auto bins  = static_cast<double>(binCount);
    const auto count = static_cast<std::size_t>(binCount);
    m_binWidth       = (maximum - minimum) / bins;
    m_bins.reserve(count);
    double lower = minimum;
    for (std::size_t i = 0; i < count; ++i)
    {
        if (i == count - 1)
        {
            m_bins.push_back(checkedBin(lower, maximum));
        }
        else
        {
            const double upper = minimum + (static_cast<double>(i + 1) * m_binWidth);
            m_bins.push_back(checkedBin(lower, upper));
            lower = upper;
        }
    }

    for (const double value : values)
    {
        int binIndex = binCount - 1;
        if (value < maximum)
        {
            double fraction = (value - minimum) / (maximum - minimum);
            // NOLINTNEXTLINE(readability-use-std-min-max): Java's test, a NaN fraction kept
            if (fraction < 0.0)
            {
                fraction = 0.0;
            }
            binIndex = MathUtil::javaIntCast(fraction * bins);
            // A value just below the maximum can come to the bin count.
            if (binIndex >= binCount)
            {
                binIndex = binCount - 1;
            }
        }
        ++m_bins[static_cast<std::size_t>(binIndex)].count;
    }
}

HistogramBins HistogramBins::overValues(std::span<const double> values, int binCount)
{
    checkBinCount(binCount);
    checkValues(values);
    return {values, binCount, smallestOf(values), largestOf(values)};
}

HistogramBins HistogramBins::forMetric(std::span<const double> values)
{
    checkValues(values);
    // Java: DoubleStream.min() and max(), by Math.min and Math.max: a NaN makes them NaN.
    double minimum = values.front();
    double maximum = values.front();
    for (const double value : values.subspan(1))
    {
        minimum = MathUtil::javaMin(minimum, value);
        maximum = MathUtil::javaMax(maximum, value);
    }
    const int bins = binsForSampleCount(static_cast<int>(
        std::min(values.size(), static_cast<std::size_t>(std::numeric_limits<int>::max()))));
    if (minimum == maximum)
    {
        const double padding =
            MathUtil::javaMax(kMinimumPadding, std::abs(minimum) * kRelativePadding);
        return {values, bins, minimum - padding, maximum + padding};
    }
    return overValues(values, bins);
}

int HistogramBins::binsForSampleCount(int sampleCount)
{
    // sqrt is correctly rounded and ceil exact, so this is Java's value on every platform.
    const double root = std::ceil(std::sqrt(static_cast<double>(std::max(1, sampleCount))));
    return std::max(kMinimumBins, std::min(kMaximumBins, MathUtil::javaIntCast(root)));
}

}  // namespace QtRocket
