#pragma once

#include <optional>

namespace QtRocket
{

class BoxAndWhiskerStatistics;
class HistogramBins;

/// The range a JFreeChart 1.5.6 NumberAxis chooses for its data (autoAdjustRange(), the
/// automatic range of OpenRocket's Monte Carlo metric charts and of its other JFreeChart charts),
/// and the data ranges JFreeChart gives the axes of OpenRocket's metric histogram and box plot.
/// Qt-free: the GUI's charts (Milestone 7) take these as their home ranges with no margins of
/// their own, as Milestone 4's simulation plots do; rocketplot's own automatic range (3 %
/// margins, its own zero rule) differs. JFreeChart leaves the markers (the metric charts' nominal,
/// mean and 5 % to 95 % band) out of the data range.
///
/// autoAdjustRange() (ported from the bytecode of jfreechart-1.5.6.jar, whose Maven artifact
/// carries no sources, and checked against JFreeChart itself: the table m7-chart-pins.json of
/// tools/openrocket-plots, which NumberAxisAutoRangeTests compares with exactly):
/// 1. The data range, or [0, 1] without data (ValueAxis' default auto range). A POSITIVE range
///    type raises both ends to at least 0 and a NEGATIVE one lowers them to at most 0 (Java's
///    Math.max and Math.min); with "includes zero" the range is widened to hold 0.
/// 2. Its length is the range r of what follows.
/// 3. A fixed auto range f above 0 makes the range [upper - f, upper], and nothing else applies.
/// 4. Otherwise, a range shorter than the minimum size m is widened by (m - r) / 2 on each side;
///    when that leaves both ends equal (the width lost in their last place), each moves by a
///    tenth of the end's magnitude; then a POSITIVE range whose lower end went below 0, or a
///    NEGATIVE one whose upper end went above 0, is shifted to start or end at 0.
/// 5. The margins, each a fraction of r (the length before step 4): with "sticky zero", an upper
///    end at or below 0 becomes min(0, upper + upperMargin * r) and a lower end at or above 0
///    becomes max(0, lower - lowerMargin * r), so that a margin never crosses 0; without it, or on
///    the other side, upper + upperMargin * r and lower - lowerMargin * r.
/// The NaN comparisons are Java's (a NaN range is not shorter than the minimum size, an end that
/// is NaN takes the plain margin). Only + - * / and comparisons are involved, so the ranges are
/// JFreeChart's to the last bit on every platform.
///
/// Errors (BugError, where Java throws IllegalArgumentException): a minimum size that is not
/// above 0 (setAutoRangeMinimumSize()), and a result whose length is not above 0 (setRange(): "A
/// positive range length is required"), which only a fixed auto range lost in the last place of
/// the upper end gives ([1e300, 1e300] with a fixed range of 5). A NaN length passes, as in Java.
class NumberAxisAutoRange
{
public:
    /// A range [lower, upper] (JFreeChart's Range).
    struct Range
    {
        double lower{0.0};
        double upper{0.0};

        friend bool operator==(const Range&, const Range&) = default;
    };

    /// The values an axis may take (JFreeChart's RangeType).
    enum class RangeType
    {
        FULL,
        POSITIVE,
        NEGATIVE
    };

    /// The settings of a NumberAxis that autoAdjustRange() reads, at NumberAxis' defaults (zero
    /// included and sticky, FULL, no fixed auto range, a minimum size of 1e-8, margins of 5 %).
    struct Settings
    {
        bool      includesZero{true};
        bool      stickyZero{true};
        RangeType rangeType{RangeType::FULL};
        double    fixedAutoRange{0.0};
        double    minimumSize{1.0e-8};
        double    lowerMargin{0.05};
        double    upperMargin{0.05};
    };

    /// NumberAxis.autoAdjustRange() of an axis with @p settings whose plot's data range is
    /// @p dataRange (nullopt: the plot has no data); see the class comment.
    /// @throws BugError where Java throws (see the class comment)
    [[nodiscard]] static Range autoRange(const std::optional<Range>& dataRange,
                                         const Settings&             settings);
    /// The same with NumberAxis' default settings.
    [[nodiscard]] static Range autoRange(const std::optional<Range>& dataRange);

    //// OpenRocket's Monte Carlo metric charts (MonteCarloMetricsPanel)

    /// The x axis of ChartFactory.createHistogram(): zero not included.
    [[nodiscard]] static Settings histogramDomainAxis() noexcept;
    /// Its y axis, the run counts: NumberAxis' defaults (zero included).
    [[nodiscard]] static Settings histogramCountAxis() noexcept;
    /// The value axis of ChartFactory.createBoxAndWhiskerChart(): zero not included.
    [[nodiscard]] static Settings boxValueAxis() noexcept;

    /// The data range of the histogram's x axis (XYBarRenderer's findDomainBounds() with the
    /// intervals): Java's Math.min of every bin's middle and start and Math.max of every bin's
    /// middle and end, the NaNs skipped; nullopt when nothing is left (Java's null).
    [[nodiscard]] static std::optional<Range> histogramDomainBounds(const HistogramBins& bins);
    /// The data range of its y axis (XYBarRenderer's findRangeBounds() without the intervals):
    /// the smallest and the largest count of the bins whose middle lies in @p domainRange, the x
    /// axis' range (Range.contains()); nullopt when no middle does.
    [[nodiscard]] static std::optional<Range> histogramCountBounds(const HistogramBins& bins,
                                                                   const Range& domainRange);
    /// The data range of the box plot's value axis (BoxAndWhiskerRenderer's findRangeBounds(),
    /// DatasetUtils' case of a BoxAndWhiskerCategoryDataset): the regular extremes, where the
    /// whiskers end, not the outliers (Java's Math.min from +infinity and Math.max from
    /// -infinity); nullopt when the smallest stays +infinity (no regular value).
    [[nodiscard]] static std::optional<Range> boxValueBounds(
        const BoxAndWhiskerStatistics& statistics);

    /// The ranges of the histogram's axes and of the box plot's value axis as JFreeChart shows
    /// them first: autoRange() of the bounds above with the settings above, the y axis over the
    /// x axis' range.
    [[nodiscard]] static Range histogramDomainRange(const HistogramBins& bins);
    [[nodiscard]] static Range histogramCountRange(const HistogramBins& bins);
    [[nodiscard]] static Range boxValueRange(const BoxAndWhiskerStatistics& statistics);
};

}  // namespace QtRocket
