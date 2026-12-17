#pragma once

#include <span>
#include <vector>

namespace QtRocket
{

/// Descriptive statistics of one scalar output of a landing-dispersion (Monte Carlo) analysis
/// (OpenRocket's simulation/montecarlo/MetricStatistics): of the values of one metric of one
/// flight branch (what MonteCarloResult::getMetricValues() gives), the count, the extremes, the
/// mean, the median, the sample standard deviation and empirical nearest-rank quantiles. What the
/// metrics panel's table and chart markers, and the Monte Carlo report, show.
///
/// The computation is Java's, operation for operation, in double precision:
/// - only the finite values count (a NaN or an infinity is left out);
/// - they are sorted ascending in Java's Double.compareTo order (-0.0 before 0.0), and the mean
///   and the standard deviation sum them in that sorted order (not in the order given);
/// - the mean is the sum divided by the count; the standard deviation the square root of the
///   squared deviations from the mean summed, divided by the count less one, and 0 for a single
///   value;
/// - the median is the middle value of an odd count, and lower + (upper - lower) / 2 of the two
///   middle values of an even count;
/// - the quantile of a probability p is the value of rank ceil(p n) (nearest rank, the smallest
///   value for a tiny p), as DispersionStatistics' containment radius.
/// Every result comes from + - * / and sqrt alone and equals Java's bit for bit.
///
/// An immutable value. Deviations from OpenRocket:
/// - Java's IllegalArgumentExceptions (no finite value, a probability outside (0, 1]) are
///   programming errors here (BugError, with Java's messages): every caller checks first, as
///   Java's do (the metrics panel and the report take MonteCarloResult::getMetricValues(), which
///   holds finite values only, and skip an empty list), and the probabilities are the callers'
///   constants.
/// - The values are a span (Java: a List<Double>).
class MetricStatistics
{
public:
    /// The statistics of the finite values among @p values (Java: from()).
    /// @throws BugError "At least one finite value is required" when @p values holds no finite
    ///         value (an empty span included)
    [[nodiscard]] static MetricStatistics from(std::span<const double> values);

    /// How many finite values there are.
    [[nodiscard]] int getSampleCount() const noexcept;

    /// The smallest finite value (-0.0 rather than 0.0 when both are there).
    [[nodiscard]] double getMinimum() const noexcept { return m_sortedValues.front(); }

    /// The largest finite value.
    [[nodiscard]] double getMaximum() const noexcept { return m_sortedValues.back(); }

    /// The mean of the finite values.
    [[nodiscard]] double getMean() const noexcept { return m_mean; }

    /// The median of the finite values (see the class comment).
    [[nodiscard]] double getMedian() const noexcept;

    /// The sample standard deviation of the finite values (n - 1); 0 for a single value.
    [[nodiscard]] double getStandardDeviation() const noexcept { return m_standardDeviation; }

    /// The empirical nearest-rank quantile of @p probability, in (0, 1]: the finite value of rank
    /// max(1, ceil(probability * count)).
    /// @throws BugError "Probability must be in the range (0, 1]" when @p probability is not
    ///         above 0 (NaN included) or above 1
    [[nodiscard]] double getQuantile(double probability) const;

private:
    explicit MetricStatistics(std::span<const double> values);

    std::vector<double> m_sortedValues;
    double              m_mean{0.0};
    double              m_standardDeviation{0.0};
};

}  // namespace QtRocket
