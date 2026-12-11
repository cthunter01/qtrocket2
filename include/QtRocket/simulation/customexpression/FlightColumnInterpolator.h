#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace QtRocket
{

/// What an index or a range expression of OpenRocket builds at every evaluation from a flight
/// data branch: new LinearInterpolator(time, data) over the branch's time column and another
/// column (IndexExpression.java:47, RangeExpression.java:90), and its getValue(). The points are
/// those of a TreeMap keyed by Double.compareTo: one point per distinct time (-0.0 and 0.0 are
/// two, every NaN is one), the value of the last row of that time. getValue(x) gives a point's
/// value at its time, the first point's value before it, the last point's after it and for NaN,
/// and in between (x - x1) / (x2 - x1) * (y2 - y1) + y1 of the points around x, as Java computes
/// it.
///
/// An addition, so that a range of a long flight costs no copy and no tree per evaluation (Java
/// copies both columns and builds a TreeMap every time; QtRocket's util/LinearInterpolator does
/// the same with a std::map): the columns are only viewed when the times are in Java's order
/// (Double.compareTo, never decreasing), as a flight's are; any other times are sorted into
/// points of its own. The columns must not change while the interpolator lives.
///
/// Where Java's TreeMap throws, valueAt() gives nothing (std::nullopt), so that the expression
/// gives NaN (OpenRocket bug 152): no points (IllegalStateException), and x = -0.0 when the
/// first point is at 0.0 (TreeMap.subMap(0.0, -0.0), an IllegalArgumentException).
class FlightColumnInterpolator
{
public:
    /// The points (@p time[i], @p data[i]); the two columns must be of one length (a branch's
    /// columns are), else a BugError (Java: IllegalArgumentException).
    FlightColumnInterpolator(std::span<const double> time, std::span<const double> data);

    // Not copyable and not movable: it may view points of its own.
    FlightColumnInterpolator(const FlightColumnInterpolator&)            = delete;
    FlightColumnInterpolator& operator=(const FlightColumnInterpolator&) = delete;
    FlightColumnInterpolator(FlightColumnInterpolator&&)                 = delete;
    FlightColumnInterpolator& operator=(FlightColumnInterpolator&&)      = delete;
    ~FlightColumnInterpolator()                                          = default;

    /// getValue(@p x), or nothing where Java throws (see the class comment).
    [[nodiscard]] std::optional<double> valueAt(double x) const;

private:
    /// Java's Double.compare().
    [[nodiscard]] static int javaCompare(double a, double b) noexcept;

    /// The index of the last point whose time equals the time at @p index (the value Java's
    /// TreeMap keeps for that time).
    [[nodiscard]] std::size_t lastOfTime(std::size_t index) const;

    std::span<const double> m_times;
    std::span<const double> m_values;
    /// The points sorted by time, when the columns are not in order.
    std::vector<double> m_ownTimes;
    std::vector<double> m_ownValues;
};

}  // namespace QtRocket
