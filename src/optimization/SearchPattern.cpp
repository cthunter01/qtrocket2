#include "QtRocket/optimization/SearchPattern.h"

#include <cstddef>
#include <utility>
#include <vector>

#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::SearchPattern
{

std::vector<OptimizationPoint> square(std::size_t dimensionality)
{
    std::vector<OptimizationPoint> pattern;
    pattern.reserve(dimensionality);
    for (std::size_t i = 0; i < dimensionality; ++i)
    {
        std::vector<double> coordinates(dimensionality, 0.0);
        coordinates[i] = 1.0;
        pattern.emplace_back(std::move(coordinates));
    }
    return pattern;
}

std::vector<OptimizationPoint> regularSimplex(std::size_t dimensionality)
{
    // SearchPattern.java:69-93.
    if (dimensionality == 0)
    {
        bug("Illegal dimensionality 0");
    }

    std::vector<OptimizationPoint> pattern;
    pattern.reserve(dimensionality);

    std::vector<double> coordinates(dimensionality, 0.0);
    const double        dot = -1.0 / static_cast<double>(dimensionality);

    // First construct an origin-centered regular simplex.
    for (std::size_t i = 0; i < dimensionality; ++i)
    {
        // Compute the next point coordinate
        double value = 1;
        for (std::size_t j = 0; j < i; ++j)
        {
            value -= MathUtil::pow2(coordinates[j]);
        }
        value = MathUtil::safeSqrt(value);

        coordinates[i] = value;
        pattern.emplace_back(coordinates);

        // Compute the i-coordinate for all next points
        value = dot;
        for (std::size_t j = 0; j < i; ++j)
        {
            value -= MathUtil::pow2(coordinates[j]);
        }
        value = value / coordinates[i];

        coordinates[i] = value;
    }

    // Minimum point
    const OptimizationPoint& last = pattern[dimensionality - 1];
    const OptimizationPoint  min  = last.set(dimensionality - 1, -last.get(dimensionality - 1));

    // Shift simplex to have a corner at the origin and scale to unit length.
    if (dimensionality > 1)
    {
        const double scale = 1.0 / pattern[1].sub(pattern[0]).length();
        for (OptimizationPoint& point : pattern)
        {
            point = point.sub(min).mul(scale);
        }
    }

    return pattern;
}

}  // namespace QtRocket::SearchPattern
