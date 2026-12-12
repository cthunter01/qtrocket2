#pragma once

#include <limits>
#include <optional>
#include <vector>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationPoint.h"

namespace QtRocket
{

class OptimizationController;

/// The parallel multidirectional search of Dennis and Torczon as OpenRocket customizes it
/// (optimization/general/multidim/MultidirectionalSearchOptimizer), as a resumable state machine
/// (FunctionOptimizer). OpenRocket's optimization dialog uses it for two or more modifiers.
///
/// With Java's settings (useExpansion and useCoordinateSearch both false, so neither the
/// expansion nor the coordinate search is ever made), the run is:
/// - start: the step is 0.5 and the simplex is the initial point followed by the initial point
///   plus the step along each axis (SearchPattern::square()), not yet computed;
/// - each step: if the simplex is not computed, its points are queued and waited for, and the
///   simplex is sorted by value (a stable sort with Java's Double.compare(): -0.0 before 0.0, NaN
///   after everything; Double.MAX_VALUE for a point outside the unit cube). The current point is
///   the first; the reflections of the other points through it (2 * current - point) are queued
///   and waited for. If any reflection's value is below the current value (strictly), the simplex
///   becomes the current point followed by the reflections, sorted; else every other point moves
///   halfway towards the current point ((point + current) * 0.5), the moved points are queued
///   (not waited for: the next step waits for them), the step is halved and the simplex is not
///   computed. Then the controller hears the step: from the current point and value to the new
///   first point of the simplex and its value, with the step size.
/// With OpenRocket's dialog's controller (which stops below a step size of 0.005,
/// StepSizeLimitController) a run ends at its seventh halving (0.5 / 2^7 < 0.005); a step that
/// accepts a reflection keeps the step size. The points queued by the last halving are never
/// evaluated (FunctionOptimizer: lazy evaluation).
///
/// Kept from OpenRocket: the search cannot slide along a bound of the unit cube, so an optimum
/// in a corner can be out of reach (a quadratic with its minimum at (1, 0) ends at (1, 0.5): every
/// reflection then leaves the cube).
///
/// Not ported: the expansion and coordinate search code that Java's constant settings switch off,
/// and Java's statistics (Statistics: a log text).
class MultidirectionalSearchOptimizer final : public FunctionOptimizer
{
public:
    MultidirectionalSearchOptimizer() = default;

    /// The first point of the simplex (Java's getOptimumPoint()): before the first sort, the
    /// initial point; none before start().
    [[nodiscard]] std::optional<OptimizationPoint> optimumPoint() const override;

    /// The current step size (0.5 at the start, halved at each step that accepts no reflection).
    [[nodiscard]] double step() const noexcept { return m_step; }

private:
    /// Where resume() goes on.
    enum class Phase
    {
        STEP_START,       ///< a new step: compute the simplex if needed
        WAIT_SIMPLEX,     ///< waits for the simplex's values
        REFLECT,          ///< the simplex is computed: queue the reflections
        WAIT_REFLECTION,  ///< waits for the reflections' values
    };

    void   begin(const OptimizationPoint& initial) override;
    Status resume(OptimizationController& controller) override;
    void   stopped() override { }

    void               sortSimplex();
    void               createReflection();
    [[nodiscard]] bool acceptsReflection(double currentValue) const;
    void               halveStep();

    std::vector<OptimizationPoint> m_simplex;
    std::vector<OptimizationPoint> m_reflection;
    /// The current point of the step (the first of the sorted simplex; set at each step).
    OptimizationPoint m_current{0.0};
    double            m_currentValue    = std::numeric_limits<double>::quiet_NaN();
    double            m_step            = 0.5;
    bool              m_simplexComputed = false;
    Phase             m_phase           = Phase::STEP_START;
};

}  // namespace QtRocket
