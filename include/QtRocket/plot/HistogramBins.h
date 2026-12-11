#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace QtRocket
{

/// The bins of a histogram as JFreeChart 1.5.6's HistogramDataset makes them (addSeries(), the
/// chart library OpenRocket's Monte Carlo metric histogram draws with), and OpenRocket's choice of
/// their number and range for a metric (MonteCarloMetricsPanel.binsForSampleCount() and
/// createHistogramDataset()). Qt-free, so that the GUI's metric chart (Milestone 7) and the Monte
/// Carlo report (Milestone 8) share them; the GUI draws the bins as they are (rocketplot's
/// addBars()), not with rocketplot's own histogram, which decides a value's bin by the edges and
/// can differ from JFreeChart's at an edge.
///
/// JFreeChart's rules (ported from the bytecode of jfreechart-1.5.6.jar, whose Maven artifact
/// carries no sources, and checked against JFreeChart itself: the table m7-chart-pins.json of
/// tools/openrocket-plots, which HistogramBinsTests compares with exactly):
/// - The bin width is (maximum - minimum) / bins. Bin i starts where bin i - 1 ends (bin 0 at the
///   minimum) and ends at minimum + (i + 1) * width, the last bin at the maximum itself.
/// - A value at or above the maximum, and a NaN, counts in the last bin; any other value in bin
///   (int) ((value - minimum) / (maximum - minimum) * bins), its fraction first raised to 0 when
///   negative (a value below a given minimum counts in bin 0) and the index lowered to the last
///   bin when it reaches the bin count (Java's (int): NaN gives 0, beyond the int range saturates).
/// - Over the values' own range (overValues()), the minimum and maximum skip the NaNs. When every
///   value is a NaN they stay at Java's starting values, Double.MAX_VALUE and -Double.MAX_VALUE,
///   so the first bin starts above its end and is refused, as in Java (below).
/// - A bin's x value, where its tool tip and readout stand, is (start + end) / 2.
/// Only + - * / and comparisons are involved, so the bins are JFreeChart's to the last bit on
/// every platform.
///
/// OpenRocket's metric histogram (forMetric()): binsForSampleCount() bins, over the values' own
/// range, except that a zero spread (the smallest and largest value equal, by Java's Math.min and
/// Math.max, which a NaN makes NaN and so never equal) is padded by max(1e-9, |minimum| * 0.01) on
/// both sides.
///
/// Errors: a bin count below 1, no values over the values' own range, and a bin that starts above
/// its end (a given minimum above the given maximum, or values that are all NaN; a NaN boundary is
/// no error) are programming errors (BugError; Java: IllegalArgumentException "The 'bins' value
/// must be at least 1.", "Null or zero length 'values' argument." and HistogramBin's
/// "HistogramBin(): startBoundary > endBoundary.", and createHistogramDataset() a
/// NoSuchElementException); over a given range, no values give empty bins, as in Java. OpenRocket's
/// metric histogram never meets the bin error: MonteCarloResult.getMetricValues() keeps only finite
/// values.
class HistogramBins
{
public:
    /// A bin: [start, end] and the number of values in it.
    struct Bin
    {
        double start{0.0};
        double end{0.0};
        int    count{0};

        /// The bin's middle (HistogramDataset.getXValue()).
        [[nodiscard]] double middle() const noexcept { return (start + end) / 2.0; }

        friend bool operator==(const Bin&, const Bin&) = default;
    };

    /// HistogramDataset.addSeries(key, values, bins, minimum, maximum): @p binCount bins over
    /// [@p minimum, @p maximum] holding @p values (see the class comment).
    /// @throws BugError when @p binCount is below 1 or a bin starts above its end (@p minimum
    ///         above @p maximum)
    HistogramBins(std::span<const double> values, int binCount, double minimum, double maximum);

    /// HistogramDataset.addSeries(key, values, bins): over the values' own range, the NaNs
    /// skipped.
    /// @throws BugError when @p binCount is below 1, @p values is empty or every value is a NaN
    [[nodiscard]] static HistogramBins overValues(std::span<const double> values, int binCount);

    /// OpenRocket's histogram of a Monte Carlo metric (MonteCarloMetricsPanel's
    /// createHistogramDataset()) of @p values, already in the unit shown: binsForSampleCount()
    /// bins over the values' range, a zero spread padded (see the class comment).
    /// @throws BugError when @p values is empty or every value is a NaN
    [[nodiscard]] static HistogramBins forMetric(std::span<const double> values);

    /// MonteCarloMetricsPanel.binsForSampleCount(): ceil(sqrt(max(1, n))) within [5, 50].
    [[nodiscard]] static int binsForSampleCount(int sampleCount);

    /// The bins, from the minimum up.
    [[nodiscard]] const std::vector<Bin>& bins() const noexcept { return m_bins; }
    /// The width of every bin but maybe the last, (maximum - minimum) / bins (Java's "bin width").
    [[nodiscard]] double binWidth() const noexcept { return m_binWidth; }
    /// The range the bins cover.
    [[nodiscard]] double minimum() const noexcept { return m_minimum; }
    [[nodiscard]] double maximum() const noexcept { return m_maximum; }
    /// The number of values counted.
    [[nodiscard]] std::size_t valueCount() const noexcept { return m_valueCount; }

private:
    std::vector<Bin> m_bins;
    double           m_binWidth{0.0};
    double           m_minimum{0.0};
    double           m_maximum{0.0};
    std::size_t      m_valueCount{0};
};

}  // namespace QtRocket
