#pragma once

#include <cstddef>
#include <span>
#include <vector>

/// The statistics and ranges of OpenRocket's info.openrocket.core.util.ArrayUtils (its functions
/// at ArrayUtils.java:13-171) that the custom expressions compute with: the samples of a range
/// expression (range()) and the values of the functions mean, min, max, var, stdev, rms, trapz
/// and tnear. Every function computes as Java does, in Java's order, so that a result is
/// bit-identical to OpenRocket's (no fused multiply-adds: QtRocket_configure_target() passes
/// -ffp-contract=off, and MSVC's /fp:precise does not contract): range() adds the step to the
/// previous sample (x = x + step), so the samples carry the rounding of every addition before
/// them; every sum runs from the first value to the last; mean() and variance() skip NaN values,
/// while max() and min() give NaN as soon as one value is NaN (Java's Math.max and Math.min,
/// through MathUtil::javaMax and javaMin, with their signed zeros). The probe array-utils
/// (tools/openrocket-probes) records what Java gives, and ArrayUtilsTests pins it.
///
/// Not ported: Java's copyOf() and copyOfRange() (for object, double and byte arrays), which
/// std::vector and std::span do, and which the custom expressions do not need.
///
/// Deviation: range() gives at most kMaxRangeSize samples (see there).
namespace QtRocket::ArrayUtils
{

/// The most samples range() gives: 2^24 = 16,777,216 (128 MiB of doubles). Java's range() makes
/// an array of (int) floor((stop - start) / step) + 1 samples: up to 2^31 - 1, as Java's (int)
/// saturates, which the JVM refuses beyond its heap or array limit with an OutOfMemoryError (at
/// -Xmx2g, 10^9 samples give "Java heap space", an infinite count "Requested array size exceeds
/// VM limit"). In C++ that cast is undefined behaviour, and such an allocation would fail on a
/// simulation's worker or take all of the memory, so QtRocket gives no samples where the count
/// is above this bound (a range expression then has no value, as one that runs backwards).
/// The bound is far above what a range of a flight asks for at OpenRocket's time steps: at the
/// shortest step QtRocket accepts, 0.1 ms, it spans 28 minutes, at the default 0.05 s 9.7 days.
inline constexpr std::size_t kMaxRangeSize = std::size_t{1} << 24U;

/// The number of samples range(@p start, @p stop, @p step) gives, computed without making them:
/// floor((stop - start) / step) + 1 where that is above zero and at most kMaxRangeSize, else 0
/// (also when @p step is not above zero or a bound is NaN).
[[nodiscard]] std::size_t rangeSize(double start, double stop, double step) noexcept;

/// range(start, stop, step): the samples start, start + step, (start + step) + step, ... at or
/// below @p stop as Java counts them (floor((stop - start) / step) + 1 samples), each the
/// previous one plus @p step (Java's "x = x + step": 0 to 1 by 0.1 ends in 0.9999999999999999,
/// 0 to 0.3 by 0.1 has 3 samples, as (0.3 - 0) / 0.1 is 2.9999999999999996). Empty when @p step
/// is not above zero, a bound is NaN, @p stop lies before @p start, or (QtRocket only) there
/// would be more than kMaxRangeSize samples.
[[nodiscard]] std::vector<double> range(double start, double stop, double step);

/// mean(vals): the sum of the values that are not NaN, from the first to the last and starting
/// from +0.0 (so {-0.0} gives +0.0), divided by their count; NaN when every value is NaN or
/// there is none.
[[nodiscard]] double mean(std::span<const double> values) noexcept;

/// max(vals): the values folded with Java's Math.max from the first (MathUtil::javaMax): NaN when
/// any value is NaN or there is none; +0.0 is above -0.0.
[[nodiscard]] double max(std::span<const double> values) noexcept;

/// min(vals): the values folded with Java's Math.min from the first (MathUtil::javaMin): NaN when
/// any value is NaN or there is none; -0.0 is below +0.0.
[[nodiscard]] double min(std::span<const double> values) noexcept;

/// variance(vals): the population variance of the values that are not NaN: the sum of
/// (mean - value)^2 over them, from the first to the last, divided by their count; NaN when
/// every value is NaN or there is none.
[[nodiscard]] double variance(std::span<const double> values) noexcept;

/// stdev(vals): the square root of variance().
[[nodiscard]] double stdev(std::span<const double> values) noexcept;

/// rms(vals): sqrt(m * m + s * s) of the mean m and the stdev s, which is the root mean square of
/// the values that are not NaN up to rounding (it overflows to infinity once m * m does).
[[nodiscard]] double rms(std::span<const double> values) noexcept;

/// trapz(y, dt): the integral of samples @p dt apart by the trapezoidal rule, (sum * 0.5) * dt,
/// where sum adds y[i] + y[i - 1] for i from 1 on, skipping a pair whose sum is NaN (a NaN
/// sample removes both intervals beside it). Zero when there are fewer than two samples or
/// @p dt <= 0; otherwise NaN when @p dt is NaN.
[[nodiscard]] double trapz(std::span<const double> y, double dt) noexcept;

/// tnear(range, near, start, step): start + i * step for the index i of the first of @p samples
/// nearest to @p target (the smallest |samples[i] - target|, ties to the first; a NaN distance
/// never counts), i = 0 when no distance is finite (no samples, every one NaN or infinitely far).
/// The result is NaN when @p start or @p step is, and when @p step is infinite and i is 0.
[[nodiscard]] double tnear(std::span<const double> samples, double target, double start,
                           double step) noexcept;

}  // namespace QtRocket::ArrayUtils
