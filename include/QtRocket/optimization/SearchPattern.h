#pragma once

#include <cstddef>
#include <vector>

#include "QtRocket/optimization/OptimizationPoint.h"

/// The search patterns of OpenRocket's optimization/general/multidim/SearchPattern: the directions
/// a multidirectional search sets its first simplex up with.
namespace QtRocket::SearchPattern
{

/// The square pattern of @p dimensionality dimensions: the unit vector along each axis, in axis
/// order (MultidirectionalSearchOptimizer's pattern).
[[nodiscard]] std::vector<OptimizationPoint> square(std::size_t dimensionality);

/// A regular simplex pattern of @p dimensionality dimensions: @p dimensionality points of length
/// 1 with non-negative coordinates whose pairwise dot products are 0.5 (Java's construction, step
/// for step: an origin-centred regular simplex, shifted to have a corner at the origin and scaled
/// to unit length). OpenRocket uses it nowhere but in its test (TestSearchPattern).
/// @throws BugError when @p dimensionality is 0 (Java: IllegalArgumentException "Illegal
///         dimensionality")
[[nodiscard]] std::vector<OptimizationPoint> regularSimplex(std::size_t dimensionality);

}  // namespace QtRocket::SearchPattern
