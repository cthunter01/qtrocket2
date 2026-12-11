#include "QtRocket/plot/NumberAxisAutoRange.h"

#include <cmath>
#include <format>
#include <limits>
#include <optional>

#include "QtRocket/plot/BoxAndWhiskerStatistics.h"
#include "QtRocket/plot/HistogramBins.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

// Ports of JFreeChart 1.5.6's NumberAxis.autoAdjustRange(), of the data ranges
// DatasetUtils.iterateToFindDomainBounds() and iterateToFindRangeBounds() give the axes of an
// XYBarRenderer over a HistogramDataset, and of the BoxAndWhiskerCategoryDataset case of
// DatasetUtils.iterateToFindRangeBounds() (from the bytecode of jfreechart-1.5.6.jar: the artifact
// carries no sources). ChartFactory.createHistogram() and createBoxAndWhiskerChart() turn the
// zero off on the histogram's x axis and on the box plot's value axis.

namespace QtRocket
{

namespace
{

constexpr double kInfinity = std::numeric_limits<double>::infinity();

/// ValueAxis.DEFAULT_RANGE, the range of an axis whose plot has no data.
constexpr NumberAxisAutoRange::Range kDefaultAutoRange{.lower = 0.0, .upper = 1.0};

using RangeType = NumberAxisAutoRange::RangeType;

/// Step 4 of the class comment: a range shorter than the minimum size widened to it (a NaN range
/// is not shorter).
void widenToTheMinimumSize(double& lower, double& upper, double range,
                           const NumberAxisAutoRange::Settings& settings)
{
    const double minRange = settings.minimumSize;
    if (range < minRange)
    {
        const double expand = (minRange - range) / 2.0;
        upper               = upper + expand;
        lower               = lower - expand;
        if (lower == upper)
        {
            const double adjust = std::abs(lower) / 10.0;
            lower               = lower - adjust;
            upper               = upper + adjust;
        }
        if (settings.rangeType == RangeType::POSITIVE && lower < 0.0)
        {
            upper = upper - lower;
            lower = 0.0;
        }
        else if (settings.rangeType == RangeType::NEGATIVE && upper > 0.0)
        {
            lower = lower - upper;
            upper = 0.0;
        }
    }
}

/// Step 5 of the class comment: the margins, each a share of @p range.
void addTheMargins(double& lower, double& upper, double range,
                   const NumberAxisAutoRange::Settings& settings)
{
    if (settings.stickyZero)
    {
        if (upper <= 0.0)
        {
            upper = MathUtil::javaMin(0.0, upper + (settings.upperMargin * range));
        }
        else
        {
            upper = upper + (settings.upperMargin * range);
        }
        if (lower >= 0.0)
        {
            lower = MathUtil::javaMax(0.0, lower - (settings.lowerMargin * range));
        }
        else
        {
            lower = lower - (settings.lowerMargin * range);
        }
    }
    else
    {
        upper = upper + (settings.upperMargin * range);
        lower = lower - (settings.lowerMargin * range);
    }
}

}  // namespace

NumberAxisAutoRange::Range NumberAxisAutoRange::autoRange(const std::optional<Range>& dataRange,
                                                          const Settings&             settings)
{
    if (settings.minimumSize <= 0.0)
    {
        bug(std::format("NumberAxis.setAutoRangeMinimumSize(double): must be > zero ({})",
                        settings.minimumSize));
    }
    const Range data  = dataRange.value_or(kDefaultAutoRange);
    double      upper = data.upper;
    double      lower = data.lower;
    if (settings.rangeType == RangeType::POSITIVE)
    {
        lower = MathUtil::javaMax(0.0, lower);
        upper = MathUtil::javaMax(0.0, upper);
    }
    else if (settings.rangeType == RangeType::NEGATIVE)
    {
        lower = MathUtil::javaMin(0.0, lower);
        upper = MathUtil::javaMin(0.0, upper);
    }

    if (settings.includesZero)
    {
        lower = MathUtil::javaMin(lower, 0.0);
        upper = MathUtil::javaMax(upper, 0.0);
    }
    const double range = upper - lower;

    // Steps 3 to 5 of the class comment.
    if (settings.fixedAutoRange > 0.0)
    {
        lower = upper - settings.fixedAutoRange;
    }
    else
    {
        widenToTheMinimumSize(lower, upper, range, settings);
        addTheMargins(lower, upper, range, settings);
    }

    // Range's constructor and ValueAxis.setRange().
    if (lower > upper || upper - lower <= 0.0)
    {
        bug(std::format("A positive range length is required: [{}, {}]", lower, upper));
    }
    return Range{.lower = lower, .upper = upper};
}

NumberAxisAutoRange::Range NumberAxisAutoRange::autoRange(const std::optional<Range>& dataRange)
{
    return autoRange(dataRange, Settings{});
}

NumberAxisAutoRange::Settings NumberAxisAutoRange::histogramDomainAxis() noexcept
{
    return Settings{.includesZero = false};
}

NumberAxisAutoRange::Settings NumberAxisAutoRange::histogramCountAxis() noexcept
{
    return Settings{};
}

NumberAxisAutoRange::Settings NumberAxisAutoRange::boxValueAxis() noexcept
{
    return Settings{.includesZero = false};
}

std::optional<NumberAxisAutoRange::Range> NumberAxisAutoRange::histogramDomainBounds(
    const HistogramBins& bins)
{
    double minimum = kInfinity;
    double maximum = -kInfinity;
    for (const HistogramBins::Bin& bin : bins.bins())
    {
        const double value = bin.middle();
        if (!std::isnan(value))
        {
            minimum = MathUtil::javaMin(minimum, value);
            maximum = MathUtil::javaMax(maximum, value);
        }
        if (!std::isnan(bin.start))
        {
            minimum = MathUtil::javaMin(minimum, bin.start);
        }
        if (!std::isnan(bin.end))
        {
            maximum = MathUtil::javaMax(maximum, bin.end);
        }
    }
    if (minimum == kInfinity)
    {
        return std::nullopt;
    }
    return Range{.lower = minimum, .upper = maximum};
}

std::optional<NumberAxisAutoRange::Range> NumberAxisAutoRange::histogramCountBounds(
    const HistogramBins& bins, const Range& domainRange)
{
    double minimum = kInfinity;
    double maximum = -kInfinity;
    for (const HistogramBins::Bin& bin : bins.bins())
    {
        // Range.contains() of the bin's x value.
        const double x = bin.middle();
        if (x >= domainRange.lower && x <= domainRange.upper)
        {
            const auto count = static_cast<double>(bin.count);
            minimum          = MathUtil::javaMin(minimum, count);
            maximum          = MathUtil::javaMax(maximum, count);
        }
    }
    if (minimum == kInfinity)
    {
        return std::nullopt;
    }
    return Range{.lower = minimum, .upper = maximum};
}

std::optional<NumberAxisAutoRange::Range> NumberAxisAutoRange::boxValueBounds(
    const BoxAndWhiskerStatistics& statistics)
{
    const double minimum = MathUtil::javaMin(kInfinity, statistics.getMinRegularValue());
    const double maximum = MathUtil::javaMax(-kInfinity, statistics.getMaxRegularValue());
    if (minimum == kInfinity)
    {
        return std::nullopt;
    }
    return Range{.lower = minimum, .upper = maximum};
}

NumberAxisAutoRange::Range NumberAxisAutoRange::histogramDomainRange(const HistogramBins& bins)
{
    return autoRange(histogramDomainBounds(bins), histogramDomainAxis());
}

NumberAxisAutoRange::Range NumberAxisAutoRange::histogramCountRange(const HistogramBins& bins)
{
    return autoRange(histogramCountBounds(bins, histogramDomainRange(bins)), histogramCountAxis());
}

NumberAxisAutoRange::Range NumberAxisAutoRange::boxValueRange(
    const BoxAndWhiskerStatistics& statistics)
{
    return autoRange(boxValueBounds(statistics), boxValueAxis());
}

}  // namespace QtRocket
