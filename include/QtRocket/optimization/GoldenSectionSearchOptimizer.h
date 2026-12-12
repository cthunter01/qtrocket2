#pragma once

#include <limits>
#include <optional>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationPoint.h"

namespace QtRocket
{

class OptimizationController;

/// A one-dimensional golden section search (OpenRocket's
/// optimization/general/onedim/GoldenSectionSearchOptimizer; see Bazaraa, Sherali and Shetty,
/// Nonlinear Programming, 2nd edition, p. 270) as a resumable state machine (FunctionOptimizer).
/// OpenRocket's optimization dialog uses it for a single modifier.
///
/// The run, as Java's:
/// - start: a = 0, d = 1, b = a + (1 - kAlpha) (d - a), c = a + kAlpha (d - a); a, d, b and c are
///   queued in that order, and a and d waited for. The initial point is ignored (only its
///   dimension, 1, is checked): the search always starts at the ends of the range, whatever the
///   design's current value (kept from OpenRocket).
/// - each step: with fa and fd the values at a and d, the two guesses for the next step are
///   guessAC = a + (1 - kAlpha) (c - a) and guessBD = b + kAlpha (d - b), queued AC first when fd
///   is NaN or fa < fd, else BD first; b and c are waited for. min = MathUtil::min(fa, fb, fc, fd)
///   (NaNs skipped; NaN when all four are NaN, which fails the run: "Unable to compute initial
///   function values"). The current point becomes the first of a, b, c and d whose value equals
///   min (in that order). When min is fa or fb, the A-C region is kept (d = c, c = b, b =
///   guessAC; guessBD aborted), else the B-D region (a = b, b = c, c = guessBD; guessAC aborted).
///   The controller hears the step: from the previous current point and value (the first step
///   from (0) with the value NaN) to the current point and min, with the step size c - a.
/// - the end: the outstanding guess is aborted (never evaluated: FunctionOptimizer's lazy
///   evaluation; Java's executor evaluated it or not as its thread went).
/// With OpenRocket's dialog's controller (StepSizeLimitController) a run takes 11 steps (the step
/// size of step k is c - a = kAlpha^(k + 1): step 10's 0.618^11 = 0.005025 goes on, step 11's
/// 0.618^12 = 0.0031 < 0.005 ends it) and evaluates 14 points: a, d, b, c and one guess per step
/// but the last.
///
/// Kept from OpenRocket: a guess that equals another point within OptimizationPoint's tolerance
/// shares its queued entry, so aborting it drops the other's (Java then throws an
/// IllegalStateException at the next wait, here a BugError); it can only happen once the interval
/// is about 1e-8 wide, far below where OpenRocket's controller stops.
///
/// Not ported: Java's statistics (Statistics: the guess hit rate, a log text).
class GoldenSectionSearchOptimizer final : public FunctionOptimizer
{
public:
    /// Java's ALPHA: (2.23606797749979 - 1) / 2, the golden ratio's conjugate (sqrt(5) - 1) / 2.
    static constexpr double kAlpha = (2.23606797749979 - 1) / 2.0;

    GoldenSectionSearchOptimizer() = default;

    /// The current point (Java's getOptimumPoint()): (0) from start() until the first step; none
    /// before start().
    [[nodiscard]] std::optional<OptimizationPoint> optimumPoint() const override;

private:
    /// Where resume() goes on.
    enum class Phase
    {
        WAIT_AD,     ///< waits for the values at a and d
        STEP_START,  ///< a new step: queue the guesses
        WAIT_BC,     ///< waits for the values at b and c
    };

    void   begin(const OptimizationPoint& initial) override;
    Status resume(OptimizationController& controller) override;
    void   stopped() override;

    /// Reads the values at a and d and queues the step's two guesses (the start of Java's loop).
    void queueGuesses();

    /// Takes the step once b and c have their values: RUNNING to go on, FINISHED when the
    /// controller ended the search, FAILED when every value is NaN.
    [[nodiscard]] Status completeStep(OptimizationController& controller);

    /// Aborts the outstanding guesses (Java's code after its loop).
    void abortGuesses();

    /// Whether start() set the search up (optimumPoint() has a point).
    bool m_started = false;
    /// The section points a < b < c < d (each the single coordinate of a point).
    double m_a = 0.0;
    double m_b = 0.0;
    double m_c = 0.0;
    double m_d = 1.0;
    /// The values at a and d at the start of the step.
    double m_fa = std::numeric_limits<double>::quiet_NaN();
    double m_fd = std::numeric_limits<double>::quiet_NaN();
    /// The step's guesses, and whether each is outstanding (queued and not taken; Java: not null).
    double m_guessAC       = 0.0;
    double m_guessBD       = 0.0;
    bool   m_hasGuessAC    = false;
    bool   m_hasGuessBD    = false;
    double m_previous      = 0.0;
    double m_previousValue = std::numeric_limits<double>::quiet_NaN();
    double m_current       = 0.0;
    double m_currentValue  = std::numeric_limits<double>::quiet_NaN();
    Phase  m_phase         = Phase::WAIT_AD;
};

}  // namespace QtRocket
