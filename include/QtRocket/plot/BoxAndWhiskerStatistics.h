#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace QtRocket
{

/// The statistics of a box-and-whisker plot as JFreeChart 1.5.6 computes them
/// (BoxAndWhiskerCalculator.calculateBoxAndWhiskerStatistics(values), the BoxAndWhiskerItem
/// OpenRocket's Monte Carlo metric box plot draws and describes in its tool tip). Qt-free, so that
/// the GUI's box plot (Milestone 7, rocketplot's BoxSeries filled from these by hand: its own
/// BoxStatistics::fromValues() takes R-7 quantiles, which differ on even counts) and the Monte
/// Carlo report (Milestone 8) share them.
///
/// JFreeChart's rules (ported from the bytecode of jfreechart-1.5.6.jar, whose Maven artifact
/// carries no sources, and checked against JFreeChart itself: the table m7-chart-pins.json of
/// tools/openrocket-plots, which BoxAndWhiskerStatisticsTests compares with exactly):
/// - The NaNs are dropped and the rest sorted by Double.compareTo (-0.0 before 0.0).
/// - The mean is their sum, in sorted order, divided by their count (NaN without values).
/// - The median is the middle value, or the mean of the two middle values (NaN without values).
/// - The quartiles are Tukey's hinges: q1 the median of the lower half and q3 that of the upper
///   half, the middle value in both halves for an odd count ({1, 2, 3, 4}: 1.5 and 3.5; {1, 2,
///   3}: 1.5 and 2.5); a single value is all of them (NaN without values).
/// - With the interquartile range iqr = q3 - q1, a value above q3 + 1.5 iqr or below
///   q1 - 1.5 iqr is an outlier (getOutliers(), in sorted order); the others are regular, and the
///   smallest and largest regular values are where the whiskers end (getMinRegularValue(),
///   getMaxRegularValue(); +infinity and -infinity without a regular value).
/// - getMinOutlier() and getMaxOutlier() are the outlier nearest to the far-out fences
///   (q1 - 2 iqr, q3 + 2 iqr) that is still within them, or the regular extreme when that is
///   farther out (Java's Math.min and Math.max of the two).
/// Only + - * / and comparisons are involved, so the statistics are JFreeChart's to the last bit
/// on every platform.
///
/// OpenRocket's box plot draws neither the mean (setMeanVisible(false)) nor the outliers (the
/// horizontal renderer draws none), and its value axis spans the regular extremes
/// (NumberAxisAutoRange::boxValueBounds()), not the outliers.
class BoxAndWhiskerStatistics
{
public:
    /// The statistics of @p values (see the class comment); any number of values, none
    /// included.
    explicit BoxAndWhiskerStatistics(std::span<const double> values);

    [[nodiscard]] double getMean() const noexcept { return m_mean; }
    [[nodiscard]] double getMedian() const noexcept { return m_median; }
    [[nodiscard]] double getQ1() const noexcept { return m_q1; }
    [[nodiscard]] double getQ3() const noexcept { return m_q3; }
    [[nodiscard]] double getMinRegularValue() const noexcept { return m_minRegularValue; }
    [[nodiscard]] double getMaxRegularValue() const noexcept { return m_maxRegularValue; }
    [[nodiscard]] double getMinOutlier() const noexcept { return m_minOutlier; }
    [[nodiscard]] double getMaxOutlier() const noexcept { return m_maxOutlier; }
    /// The values beyond the outlier thresholds, in sorted order.
    [[nodiscard]] const std::vector<double>& getOutliers() const noexcept { return m_outliers; }
    /// The number of values the statistics are made of (the NaNs dropped).
    [[nodiscard]] std::size_t getValueCount() const noexcept { return m_valueCount; }

    /// JFreeChart's calculateQ1() of @p sorted, values sorted as the class comment says: the
    /// median of [0, n / 2] for an odd count above 1, of [0, n / 2 - 1] for an even one, the value
    /// itself for one, NaN for none.
    [[nodiscard]] static double calculateQ1(std::span<const double> sorted);
    /// calculateQ3(): the median of [n / 2, n - 1] (the value itself for one, NaN for none).
    [[nodiscard]] static double calculateQ3(std::span<const double> sorted);
    /// Statistics.calculateMedian() of @p sorted: the middle value or the mean of the two middle
    /// values, NaN for none.
    [[nodiscard]] static double calculateMedian(std::span<const double> sorted);

private:
    double              m_mean{0.0};
    double              m_median{0.0};
    double              m_q1{0.0};
    double              m_q3{0.0};
    double              m_minRegularValue{0.0};
    double              m_maxRegularValue{0.0};
    double              m_minOutlier{0.0};
    double              m_maxOutlier{0.0};
    std::vector<double> m_outliers;
    std::size_t         m_valueCount{0};
};

}  // namespace QtRocket
