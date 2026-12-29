#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace QtRocket::Gui
{

/// The ticks of a chart's value axis as JFreeChart 1.5.6 chooses them for an axis it scales itself
/// (NumberAxis with NumberTickUnitSource, its standard tick units): the unit between two ticks, and
/// each tick with its label. The axes of the Monte Carlo report's charts have them
/// (MonteCarloReportCharts.java), which QtRocket paints from the core's model. Qt-free: what a
/// text measures comes from the caller, in the unit the axis' length is in (the charts' raster
/// pixels), so that the ticks depend on numbers alone.
///
/// A unit is 1, 2 or 5 times a power of ten: the smallest whose labels do not meet. The choice is
/// NumberAxis' (selectHorizontalAutoTickUnit(), selectVerticalAutoTickUnit()), made once from its
/// first unit, 1:
/// - a first guess: at the bottom 1, or the unit next above a tenth of the range when the range
///   holds fewer than 3 or more than 40 whole ones; at the left always 1;
/// - from it the unit next above the size of a label, as a length of the range. At the bottom a
///   label is kLabelWidthMargin plus the wider of the texts of the range's two ends, at the left
///   kLabelHeightMargin plus the line height;
/// - at the bottom the ends are written again in that unit, which may need more decimals: when the
///   label is now wider than the unit (at the left: when it still is), the next larger unit.
///
/// The probe number-axis-ticks (tools/openrocket-print/probes) prints JFreeChart's own choice and
/// checks it against this rule; NumberAxisTicksTests compares with it. One difference: JFreeChart
/// takes a unit's length in pixels as the difference of two positions on the page, which loses
/// its digits for a range 1e-8 wide (a metric that is the same in every run) at values beyond about
/// 1e5; here it is computed from the unit and the range. Every tick has the same text then.
class NumberAxisTicks
{
public:
    /// A tick unit of NumberTickUnitSource: 1, 2 or 5 times a power of ten, and how the values of
    /// the ticks are written in it.
    class Unit
    {
    public:
        /// The smallest unit that is not below @p size (getCeilingTickUnit(double)). As in Java,
        /// a size that lies above a power of ten by less than the logarithm can tell gives that
        /// power.
        /// @throws BugError when @p size is not a finite number above 0
        [[nodiscard]] static Unit ceiling(double size);

        /// The next larger unit (getLargerTickUnit()): 2 after 1, 5 after 2, 10 after 5. The
        /// largest, 5e300, is its own.
        [[nodiscard]] Unit larger() const noexcept;

        /// The unit's size, the distance between two ticks.
        [[nodiscard]] double size() const;

        /// @p value as a tick's label (TickUnit.valueToString()): with as many decimals as the
        /// unit's power of ten asks for from 1e-4 to 1e-1 ("0.0000" to "0.0"), whole and grouped
        /// from 1 to 1e6 ("#,##0"), and with an exponent below and above ("#.######E0"). A value
        /// that is 0 but for rounding may be "-0.0", as in Java.
        [[nodiscard]] std::string text(double value) const;

        [[nodiscard]] bool operator==(const Unit&) const noexcept = default;

    private:
        Unit(int factor, int power) noexcept : m_factor(factor), m_power(power) { }

        /// The next smaller unit; whether there is one (1e-300 is the last).
        bool stepDown() noexcept;

        int m_factor;
        int m_power;
    };

    /// A tick: where on the axis, and its text.
    struct Tick
    {
        double      value{0.0};
        std::string label;
    };

    /// The width of a tick's label.
    using TextWidth = std::function<double(std::string_view)>;

    /// The most ticks an axis has (ValueAxis.MAXIMUM_TICK_COUNT); with more it has none.
    static constexpr int kMaximumCount = 500;
    /// What a label at the bottom has beside it, left and right together
    /// (Axis.DEFAULT_TICK_LABEL_INSETS).
    static constexpr double kLabelWidthMargin = 8.0;
    /// What a label at the left has above and below it together.
    static constexpr double kLabelHeightMargin = 4.0;

    /// The ticks of the axis at the bottom of a chart that shows @p lower to @p upper over
    /// @p length, its labels as wide as @p textWidth says. None for a range that is not finite or
    /// not longer than 0.
    /// @throws BugError when @p textWidth gives a width that is not finite or below 0
    [[nodiscard]] static NumberAxisTicks horizontal(double lower, double upper, double length,
                                                    const TextWidth& textWidth);

    /// The ticks of the axis at the left of a chart that shows @p lower to @p upper over
    /// @p length, its labels @p lineHeight high. None for a range that is not finite or not longer
    /// than 0.
    /// @throws BugError when @p lineHeight is not finite or below 0
    [[nodiscard]] static NumberAxisTicks vertical(double lower, double upper, double length,
                                                  double lineHeight);

    /// The size of the unit chosen, also when it gives more than kMaximumCount ticks and so none; 0
    /// for a range without one (see horizontal()).
    [[nodiscard]] double unitSize() const noexcept { return m_unitSize; }

    /// The multiples of the unit in the range, in ascending order.
    [[nodiscard]] std::span<const Tick> ticks() const noexcept { return m_ticks; }

private:
    NumberAxisTicks() = default;
    NumberAxisTicks(double lower, double upper, const Unit& unit);

    double            m_unitSize{0.0};
    std::vector<Tick> m_ticks;
};

}  // namespace QtRocket::Gui
