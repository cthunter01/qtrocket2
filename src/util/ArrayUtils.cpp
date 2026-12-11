#include "QtRocket/util/ArrayUtils.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include "QtRocket/util/MathUtil.h"

// Port of OpenRocket's info.openrocket.core.util.ArrayUtils (ArrayUtils.java:13-171), statement
// by statement: the order of every operation is Java's, so the results are bit-identical.

namespace QtRocket::ArrayUtils
{

std::size_t rangeSize(double start, double stop, double step) noexcept
{
    if (!(step > 0) || std::isnan(start) || std::isnan(stop))
    {
        return 0;
    }

    const double count = std::floor((stop - start) / step) + 1;
    if (!(count > 0))
    {
        return 0;
    }

    // Java's "int size = (int) count" saturates at 2^31 - 1 (an infinite count included) and
    // then asks the JVM for that many doubles; a cast of such a double is undefined in C++. The
    // count is compared as a double first, so only an integer in 1 .. kMaxRangeSize is cast:
    // above the bound QtRocket gives no samples (a deviation, see kMaxRangeSize).
    if (count > static_cast<double>(kMaxRangeSize))
    {
        return 0;
    }
    return static_cast<std::size_t>(count);
}

std::vector<double> range(double start, double stop, double step)
{
    const std::size_t size = rangeSize(start, stop, step);

    std::vector<double> output;
    output.reserve(size);
    double x = start;
    while (output.size() < size)
    {
        output.push_back(x);
        x = x + step;
    }
    return output;
}

double mean(std::span<const double> values) noexcept
{
    double      subtotal = 0;
    std::size_t count    = 0;
    for (const double value : values)
    {
        if (!std::isnan(value))
        {
            subtotal += value;
            count++;
        }
    }
    if (count == 0)
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return subtotal / static_cast<double>(count);
}

double max(std::span<const double> values) noexcept
{
    if (values.empty())
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    double m = values.front();
    for (const double value : values.subspan(1))
    {
        m = MathUtil::javaMax(m, value);
    }
    return m;
}

double min(std::span<const double> values) noexcept
{
    if (values.empty())
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    double m = values.front();
    for (const double value : values.subspan(1))
    {
        m = MathUtil::javaMin(m, value);
    }
    return m;
}

double variance(std::span<const double> values) noexcept
{
    const double mu    = mean(values);
    double       sumsq = 0.0;
    std::size_t  count = 0;
    for (const double value : values)
    {
        if (!std::isnan(value))
        {
            const double temp = (mu - value);
            sumsq += temp * temp;
            count++;
        }
    }
    if (count == 0)
    {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return sumsq / static_cast<double>(count);
}

double stdev(std::span<const double> values) noexcept
{
    return std::sqrt(variance(values));
}

double rms(std::span<const double> values) noexcept
{
    const double m = mean(values);
    const double s = stdev(values);
    return std::sqrt((m * m) + (s * s));
}

double trapz(std::span<const double> y, double dt) noexcept
{
    if (y.size() <= 1 || dt <= 0)
    {
        return 0;
    }

    double sum = 0.0;
    for (std::size_t i = 1; i < y.size(); i++)
    {
        const double temp = y[i] + y[i - 1];
        if (!std::isnan(temp))
        {
            sum += temp;
        }
    }
    return sum * 0.5 * dt;
}

double tnear(std::span<const double> samples, double target, double start, double step) noexcept
{
    double      minDistance = std::numeric_limits<double>::infinity();
    std::size_t minIdx      = 0;

    for (std::size_t i = 0; i < samples.size(); i++)
    {
        const double x = std::abs(samples[i] - target);
        if (x < minDistance)
        {
            minDistance = x;
            minIdx      = i;
        }
    }

    return start + (static_cast<double>(minIdx) * step);
}

}  // namespace QtRocket::ArrayUtils
