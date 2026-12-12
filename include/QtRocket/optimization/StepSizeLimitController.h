#pragma once

#include "QtRocket/optimization/OptimizationController.h"
#include "QtRocket/optimization/OptimizationStepData.h"

namespace QtRocket
{

/// The controller of OpenRocket's optimization dialog, without the dialog: it ends the
/// optimization once a step's size is below a limit (OptimizationWorker.stepTaken() with its
/// STEP_SIZE_LIMIT, 0.005, the default here). So a multidirectional search ends at its seventh
/// halving of the step and a golden section search after 11 steps. A NaN step size never ends it
/// (Java's `stepSize < STEP_SIZE_LIMIT` is false for NaN). The GUI's driver, which also publishes
/// the steps, applies the same rule through continuesAfter().
class StepSizeLimitController : public OptimizationController
{
public:
    /// OpenRocket's OptimizationWorker.STEP_SIZE_LIMIT.
    static constexpr double kDefaultLimit = 0.005;

    /// A controller that ends the optimization once a step size is below @p limit.
    explicit StepSizeLimitController(double limit = kDefaultLimit) noexcept : m_limit(limit) { }

    /// Whether an optimization goes on after a step of @p stepSize under @p limit: false when
    /// @p stepSize is below @p limit (OptimizationWorker.java:210-215).
    [[nodiscard]] static constexpr bool continuesAfter(double stepSize,
                                                       double limit = kDefaultLimit) noexcept
    {
        return !(stepSize < limit);
    }

    /// The limit.
    [[nodiscard]] double limit() const noexcept { return m_limit; }

    /// continuesAfter(step.stepSize, limit()).
    [[nodiscard]] bool stepTaken(const OptimizationStepData& step) override
    {
        return continuesAfter(step.stepSize, m_limit);
    }

private:
    double m_limit;
};

}  // namespace QtRocket
