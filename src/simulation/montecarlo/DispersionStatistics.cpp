#include "QtRocket/simulation/montecarlo/DispersionStatistics.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <span>

#include "QtRocket/simulation/montecarlo/LandingPoint.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket
{

namespace
{

/// Java's normalizeBearing(): @p bearing reduced to [0, 2 pi) as ((b % 2 pi) + 2 pi) % 2 pi.
/// Java's floating-point % is C's fmod (the remainder of the truncated quotient, exact).
[[nodiscard]] double normalizeBearing(double bearing) noexcept
{
    const double twoPi = 2 * std::numbers::pi;
    return std::fmod(std::fmod(bearing, twoPi) + twoPi, twoPi);
}

/// Java's nearest-rank index of @p probability among @p count sorted values:
/// Math.max(0, (int) Math.ceil(probability * count) - 1), for a probability already in (0, 1].
[[nodiscard]] std::size_t nearestRankIndex(double probability, int count) noexcept
{
    const int rank = MathUtil::javaIntCast(std::ceil(probability * count));
    return static_cast<std::size_t>(std::max(0, rank - 1));
}

}  // namespace

DispersionStatistics::DispersionStatistics(std::span<const LandingPoint> points)
{
    if (points.empty())
    {
        bug("At least one landing point is required");
    }
    QTROCKET_ASSERT(points.size() <= static_cast<std::size_t>(std::numeric_limits<int>::max()));

    m_sampleCount     = static_cast<int>(points.size());
    double eastTotal  = 0.0;
    double northTotal = 0.0;
    for (const LandingPoint& point : points)
    {
        eastTotal += point.east();
        northTotal += point.north();
    }
    m_meanEast  = eastTotal / m_sampleCount;
    m_meanNorth = northTotal / m_sampleCount;

    double eastEast   = 0.0;
    double northNorth = 0.0;
    double eastNorth  = 0.0;
    m_distancesFromMean.reserve(points.size());
    for (const LandingPoint& point : points)
    {
        const double eastDelta  = point.east() - m_meanEast;
        const double northDelta = point.north() - m_meanNorth;
        eastEast += eastDelta * eastDelta;
        northNorth += northDelta * northDelta;
        eastNorth += eastDelta * northDelta;
        m_distancesFromMean.push_back(std::hypot(eastDelta, northDelta));
    }

    const double denominator = m_sampleCount > 1 ? m_sampleCount - 1.0 : 1.0;
    m_covarianceEastEast     = eastEast / denominator;
    m_covarianceNorthNorth   = northNorth / denominator;
    m_covarianceEastNorth    = eastNorth / denominator;

    const double trace = m_covarianceEastEast + m_covarianceNorthNorth;
    const double discriminant =
        std::hypot(m_covarianceEastEast - m_covarianceNorthNorth, 2 * m_covarianceEastNorth);
    m_majorVariance = MathUtil::javaMax(0.0, (trace + discriminant) / 2);
    m_minorVariance = MathUtil::javaMax(0.0, (trace - discriminant) / 2);
    m_majorAxisAngle =
        0.5 * std::atan2(2 * m_covarianceEastNorth, m_covarianceEastEast - m_covarianceNorthNorth);
    // Java's radii.sort(Comparator.naturalOrder()): Double.compareTo, -0.0 before 0.0 and NaN
    // last (a total order, which std::ranges::sort needs).
    std::ranges::sort(m_distancesFromMean,
                      [](double a, double b) { return MathUtil::javaDoubleCompare(a, b) < 0; });
}

DispersionStatistics DispersionStatistics::from(std::span<const LandingPoint> points)
{
    return DispersionStatistics(points);
}

double DispersionStatistics::getMeanRangeFromPad() const noexcept
{
    return std::hypot(m_meanEast, m_meanNorth);
}

double DispersionStatistics::getMeanBearing() const noexcept
{
    return normalizeBearing(std::atan2(m_meanEast, m_meanNorth));
}

double DispersionStatistics::getContainmentRadius(double probability) const
{
    // Not "probability <= 0": a NaN is refused too, as in Java.
    if (!(probability > 0) || probability > 1)
    {
        bug("Probability must be in the range (0, 1]");
    }
    return m_distancesFromMean.at(nearestRankIndex(probability, m_sampleCount));
}

DispersionStatistics::DispersionEllipse DispersionStatistics::getEllipse(double sigma) const
{
    if (!std::isfinite(sigma) || sigma < 0)
    {
        bug("Sigma must be finite and non-negative");
    }
    return {.centerEast  = m_meanEast,
            .centerNorth = m_meanNorth,
            .semiMajor   = sigma * std::sqrt(m_majorVariance),
            .semiMinor   = sigma * std::sqrt(m_minorVariance),
            .angle       = m_majorAxisAngle};
}

double DispersionStatistics::getMajorAxisBearing() const noexcept
{
    const double eastComponent  = std::cos(m_majorAxisAngle);
    const double northComponent = std::sin(m_majorAxisAngle);
    return normalizeBearing(std::atan2(eastComponent, northComponent));
}

}  // namespace QtRocket
