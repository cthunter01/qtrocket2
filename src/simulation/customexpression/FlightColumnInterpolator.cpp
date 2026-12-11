#include "QtRocket/simulation/customexpression/FlightColumnInterpolator.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "QtRocket/util/BugError.h"

namespace QtRocket
{

FlightColumnInterpolator::FlightColumnInterpolator(std::span<const double> time,
                                                   std::span<const double> data)
{
    if (time.size() != data.size())
    {
        // Java: LinearInterpolator.addPoints()'s IllegalArgumentException.
        bug("Array lengths do not match");
    }
    bool inOrder = true;
    for (std::size_t i = 1; i < time.size() && inOrder; ++i)
    {
        inOrder = javaCompare(time[i - 1], time[i]) <= 0;
    }
    if (inOrder)
    {
        m_times  = time;
        m_values = data;
        return;
    }
    // The TreeMap of the points: sorted by time, the rows of one time in their order (a stable
    // sort), each time's value that of its last row (TreeMap.put() replaces the value).
    std::vector<std::size_t> rows(time.size());
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        rows[row] = row;
    }
    std::ranges::stable_sort(
        rows, [time](std::size_t a, std::size_t b) { return javaCompare(time[a], time[b]) < 0; });
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const std::size_t row = rows[i];
        if (i + 1 < rows.size() && javaCompare(time[rows[i + 1]], time[row]) == 0)
        {
            continue;
        }
        m_ownTimes.push_back(time[row]);
        m_ownValues.push_back(data[row]);
    }
    m_times  = m_ownTimes;
    m_values = m_ownValues;
}

int FlightColumnInterpolator::javaCompare(double a, double b) noexcept
{
    if (a < b)
    {
        return -1;
    }
    if (a > b)
    {
        return 1;
    }
    // Double.doubleToLongBits(): every NaN is the canonical one; -0.0 orders before 0.0.
    const auto bits = [](double d) {
        return std::isnan(d) ? std::int64_t{0x7FF8000000000000} : std::bit_cast<std::int64_t>(d);
    };
    const std::int64_t x = bits(a);
    const std::int64_t y = bits(b);
    if (x == y)
    {
        return 0;
    }
    return x < y ? -1 : 1;
}

std::size_t FlightColumnInterpolator::lastOfTime(std::size_t index) const
{
    while (index + 1 < m_times.size() && javaCompare(m_times[index + 1], m_times[index]) == 0)
    {
        ++index;
    }
    return index;
}

std::optional<double> FlightColumnInterpolator::valueAt(double x) const
{
    // The first point at or after x (TreeMap.ceilingKey()).
    const auto ceiling = std::ranges::partition_point(
        m_times, [x](double time) { return javaCompare(time, x) < 0; });
    const std::size_t above = static_cast<std::size_t>(ceiling - m_times.begin());

    // sortMap.get(x): x is a point's time.
    if (above < m_times.size() && javaCompare(m_times[above], x) == 0)
    {
        return m_values[lastOfTime(above)];
    }
    if (m_times.empty())
    {
        // "No points added yet to the interpolator." (IllegalStateException)
        return std::nullopt;
    }
    const double firstKey = m_times.front();
    if (x < firstKey)
    {
        return m_values[lastOfTime(0)];
    }
    if (javaCompare(firstKey, x) > 0 || above == 0)
    {
        // sortMap.subMap(firstKey, x) with x before firstKey in the map's order: x = -0.0 and
        // the first point at 0.0 (IllegalArgumentException "fromKey > toKey").
        return std::nullopt;
    }
    // The last point before x (subMap(firstKey, x).lastKey()); no other point has its time.
    const double x1 = m_times[above - 1];
    const double y1 = m_values[above - 1];
    if (above == m_times.size())
    {
        return y1;
    }
    const double x2 = m_times[above];
    const double y2 = m_values[lastOfTime(above)];
    return ((x - x1) / (x2 - x1) * (y2 - y1)) + y1;
}

}  // namespace QtRocket
