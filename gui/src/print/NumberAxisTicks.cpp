#include "QtRocket/gui/print/NumberAxisTicks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>

#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The largest power of ten of a unit (NumberTickUnitSource.next()), and the smallest is its
/// negative (previous()).
constexpr int kLargestPower = 300;

/// 10^@p power, correctly rounded, as Java's Math.pow(10.0, power) gives it for every power of a
/// unit (another platform's pow() may be off in the last bit).
[[nodiscard]] double powerOfTen(int power)
{
    return Strings::javaParseDouble(std::format("1e{}", power)).value_or(0.0);
}

/// NumberTickUnitSource.getTickLabelFormat(): the pattern of a unit with the power of ten
/// @p power.
[[nodiscard]] std::string_view labelPattern(int power) noexcept
{
    constexpr int kLargestGroupedPower = 6;
    switch (power)
    {
        case -4:
            return "0.0000";
        case -3:
            return "0.000";
        case -2:
            return "0.00";
        case -1:
            return "0.0";
        default:
            return power >= 0 && power <= kLargestGroupedPower ? "#,##0" : "#.######E0";
    }
}

/// A range to put ticks on, over a length on the page.
struct AxisRange
{
    double lower;
    double upper;
    double length;

    [[nodiscard]] double extent() const noexcept { return upper - lower; }

    /// Whether the range is finite and longer than 0 (a twentieth of it, too: the smallest size a
    /// unit is asked for).
    [[nodiscard]] bool isDrawable() const noexcept
    {
        constexpr double kSmallestShare = 20.0;
        return std::isfinite(extent()) && extent() / kSmallestShare > 0;
    }

    /// @p size, a distance on the axis, on the page (ValueAxis.lengthToJava2D()).
    [[nodiscard]] double onPage(double size) const noexcept
    {
        return std::abs(size * length / extent());
    }
};

/// Whether a unit can be asked for by @p size: an axis without a length gives no such guess.
[[nodiscard]] bool isUnitSize(double size) noexcept
{
    return std::isfinite(size) && size > 0;
}

/// estimateMaximumTickLabelWidth(): what the labels of @p range's ends need in @p unit.
[[nodiscard]] double labelWidth(const AxisRange& range, const NumberAxisTicks::Unit& unit,
                                const NumberAxisTicks::TextWidth& textWidth)
{
    const double lower = textWidth(unit.text(range.lower));
    const double upper = textWidth(unit.text(range.upper));
    QTROCKET_ASSERT(std::isfinite(lower) && lower >= 0 && std::isfinite(upper) && upper >= 0);
    return NumberAxisTicks::kLabelWidthMargin + std::max(lower, upper);
}

/// selectHorizontalAutoTickUnit().
[[nodiscard]] NumberAxisTicks::Unit horizontalUnit(const AxisRange&                  range,
                                                   const NumberAxisTicks::TextWidth& textWidth)
{
    constexpr double kFewestUnits = 3.0;
    constexpr double kMostUnits   = 40.0;
    constexpr double kShare       = 10.0;
    // The unit is 1 at first. Java cuts the count to an int before it compares.
    const double                units = std::trunc(range.extent());
    const NumberAxisTicks::Unit first = NumberAxisTicks::Unit::ceiling(
        units < kFewestUnits || units > kMostUnits ? range.extent() / kShare : 1.0);

    const double guess =
        labelWidth(range, first, textWidth) / range.onPage(first.size()) * first.size();
    if (!isUnitSize(guess))
    {
        return first;
    }
    const NumberAxisTicks::Unit second = NumberAxisTicks::Unit::ceiling(guess);
    return labelWidth(range, second, textWidth) > range.onPage(second.size()) ? second.larger()
                                                                              : second;
}

/// selectVerticalAutoTickUnit().
[[nodiscard]] NumberAxisTicks::Unit verticalUnit(const AxisRange& range, double lineHeight)
{
    constexpr double kShare = 20.0;
    QTROCKET_ASSERT(std::isfinite(lineHeight) && lineHeight >= 0);
    const double label = NumberAxisTicks::kLabelHeightMargin + lineHeight;
    // The unit is 1 at first.
    const double                guess = label / range.onPage(1.0);
    const NumberAxisTicks::Unit unit =
        NumberAxisTicks::Unit::ceiling(isUnitSize(guess) ? guess : range.extent() / kShare);
    return label > range.onPage(unit.size()) ? unit.larger() : unit;
}

}  // namespace

NumberAxisTicks::Unit NumberAxisTicks::Unit::ceiling(double size)
{
    QTROCKET_ASSERT(isUnitSize(size));
    // The power of ten at or above the size, then down until the unit is too small.
    Unit unit(1, static_cast<int>(std::ceil(std::log10(size))));
    while (unit.stepDown())
    {
        if (unit.size() < size)
        {
            return unit.larger();
        }
    }
    return unit;
}

NumberAxisTicks::Unit NumberAxisTicks::Unit::larger() const noexcept
{
    switch (m_factor)
    {
        case 1:
            return {2, m_power};
        case 2:
            return {5, m_power};
        default:
            return m_power == kLargestPower ? *this : Unit(1, m_power + 1);
    }
}

bool NumberAxisTicks::Unit::stepDown() noexcept
{
    switch (m_factor)
    {
        case 1:
            if (m_power == -kLargestPower)
            {
                return false;
            }
            --m_power;
            m_factor = 5;
            return true;
        case 2:
            m_factor = 1;
            return true;
        default:
            m_factor = 2;
            return true;
    }
}

double NumberAxisTicks::Unit::size() const
{
    return m_factor * powerOfTen(m_power);
}

std::string NumberAxisTicks::Unit::text(double value) const
{
    return DecimalFormat(labelPattern(m_power)).format(value);
}

NumberAxisTicks::NumberAxisTicks(double lower, double upper, const Unit& unit)
  : m_unitSize(unit.size())
{
    // calculateVisibleTickCount() and calculateLowestVisibleTickValue().
    const double first = std::ceil(lower / m_unitSize);
    const double count = std::floor(upper / m_unitSize) - first + 1.0;
    const bool   shown = count >= 1.0 && count <= kMaximumCount;
    if (!shown)
    {
        return;
    }
    const double lowest = first * m_unitSize;
    m_ticks.reserve(static_cast<std::size_t>(count));
    for (int tick = 0; tick < static_cast<int>(count); ++tick)
    {
        // In two steps, which Clang does not fuse into one on Apple's processors: whether a value
        // is 0 or the rounding below it ("-0.0") depends on the last bit.
        const double offset = tick * m_unitSize;
        const double value  = lowest + offset;
        m_ticks.push_back({.value = value, .label = unit.text(value)});
    }
}

NumberAxisTicks NumberAxisTicks::horizontal(double lower, double upper, double length,
                                            const TextWidth& textWidth)
{
    const AxisRange range{.lower = lower, .upper = upper, .length = length};
    return range.isDrawable() ? NumberAxisTicks(lower, upper, horizontalUnit(range, textWidth))
                              : NumberAxisTicks();
}

NumberAxisTicks NumberAxisTicks::vertical(double lower, double upper, double length,
                                          double lineHeight)
{
    const AxisRange range{.lower = lower, .upper = upper, .length = length};
    return range.isDrawable() ? NumberAxisTicks(lower, upper, verticalUnit(range, lineHeight))
                              : NumberAxisTicks();
}

}  // namespace QtRocket::Gui
