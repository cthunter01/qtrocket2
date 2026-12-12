#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationPoint.h"

namespace QtRocket
{

/// The function values of one optimization run (OpenRocket's
/// optimization/general/ParallelExecutorCache with its interfaces FunctionCache and
/// ParallelFunctionCache), with Java's semantics and without threads: the cache never evaluates
/// anything itself. An optimizer queues the points it may need (compute()), waits for those it
/// needs now (waitFor()), and whoever drives the optimizer evaluates the points the cache reports
/// as needed (neededPoints()) and supplies their values (setValue()).
///
/// Java's structure, kept exactly:
/// - the values (Java's functionCache, a HashMap<Point, Double>) and the queue (its futureMap of
///   the points submitted to the executor, in submission order) are looked up as Java's HashMap
///   does: an entry matches a point when it has the same OptimizationPoint::hashCode() and the
///   point equals() it (the looked-up point's equals(), with the entry's coordinates as the
///   reference), the first such entry in insertion order (Java's bucket order; a HashMap bin of 8
///   colliding entries turns into a tree whose order may differ, which matters only when two
///   stored points both equal a third);
/// - a point with a coordinate outside [0, 1] or NaN (isOutsideRange()) is never queued nor
///   evaluated; its value reads Double.MAX_VALUE;
/// - compute() queues a point unless it is outside, has a value or is queued already;
/// - a value is stored under the point the optimizer waited for (Java's waitFor() puts the
///   future's result under its argument), and a queued entry stays in the queue once evaluated
///   (Java never removes a waited future from its futureMap), so a later point that equals it
///   reads its value without another evaluation;
/// - abort() of a point with a value is true; of a queued point not evaluated, it drops the point
///   from the queue (Java cancels the future) and is false.
///
/// Lazy evaluation (fixes OpenRocket's timing-dependent evaluation count and its leaked executor
/// thread by design; unnumbered, see FunctionOptimizer): OpenRocket's dialog evaluates on one
/// executor thread that works through the queue as fast as it can, so whether it reaches a point
/// the optimizer then aborts (the golden section search's other guess) or the points queued after
/// the last step (the multidirectional search's halved simplex) depends on timing, and the thread
/// is never shut down. Here a point is evaluated only when the optimizer waits for it: waitFor()
/// of points without a value makes the queued entries they match NEEDED, in queue order (the order
/// Java's single thread evaluates them in), and the optimizer goes on once each has its value.
/// The points evaluated are exactly those Java's optimizer waits for, in Java's order; points
/// queued and never waited for stay in the queue unevaluated (queuedPoints()).
///
/// Not ported: Java's executor and threads, setFunction()/getFunction() (the cache holds no
/// function), clearCache() and abortAll() and abort(Collection) (no optimizer calls them; one
/// cache serves one run, as OpenRocket's OptimizationWorker makes a new one per run).
///
/// Not thread-safe: the thread that drives the optimizer.
class OptimizationCache
{
public:
    /// Java's isOutsideRange(): whether a coordinate of @p point is outside [0, 1] or NaN.
    [[nodiscard]] static bool isOutsideRange(const OptimizationPoint& point) noexcept;

    /// Queues @p point to be evaluated (Java's compute(Point)), unless it is outside the range,
    /// has a value or is queued already.
    void compute(const OptimizationPoint& point);

    /// compute() of each of @p points, in order (Java's compute(Collection)).
    void compute(std::span<const OptimizationPoint> points);

    /// Java's waitFor(Collection), lazily: whether every one of @p points can be read now. A point
    /// is readable when it is outside the range, has a value, or matches a queued entry that has
    /// been evaluated (its value is then stored under the point, in the order of @p points, as
    /// Java's sequential waits store them). When one is not, the queued entries that the points
    /// without a value match and that are not evaluated become needed (neededPoints(), in queue
    /// order; none stored after the first such point until the next call), and the call returns
    /// false: call it again with the same points once each needed point has its value.
    /// @throws BugError when a point before the first unevaluated one is in range, has no value
    ///         and matches no queued entry (Java: IllegalStateException "waitFor called for ...
    ///         but it is not being computed")
    [[nodiscard]] bool waitFor(std::span<const OptimizationPoint> points);

    /// Java's abort(Point): false for a point outside the range; true for a point with a value;
    /// else the point's queued entry is dropped from the queue, and the result is true when it had
    /// been evaluated (its value is then stored under @p point) and false when not.
    /// @throws BugError when the point is in range, has no value and is not queued (Java:
    ///         IllegalStateException "abort called for ... but it is not being computed"), or
    ///         when its queued entry is needed
    bool abort(const OptimizationPoint& point);

    /// The value at @p point (Java's getValue()): Double.MAX_VALUE when it is outside the range.
    /// @throws BugError when it has no value (Java: IllegalStateException "... is not in function
    ///         cache.")
    [[nodiscard]] double getValue(const OptimizationPoint& point) const;

    /// getValue() without the BugError: no value when the point is in range and has none.
    [[nodiscard]] std::optional<double> findValue(const OptimizationPoint& point) const;

    /// The queued points whose values the optimizer waits for (see waitFor()), in queue order:
    /// what the driver evaluates next. Empty when the optimizer waits for nothing.
    [[nodiscard]] std::vector<OptimizationPoint> neededPoints() const;

    /// Whether the optimizer waits for a value: neededPoints() is not empty.
    [[nodiscard]] bool isWaiting() const noexcept { return !m_needed.empty(); }

    /// Supplies @p value for the needed point with exactly @p point's coordinates (a point of
    /// neededPoints()): its queued entry is evaluated, it is no longer needed, and the evaluation
    /// is recorded (evaluations()). The value is stored under the points waited for at the next
    /// waitFor().
    /// @throws BugError when no needed point has these coordinates
    void setValue(const OptimizationPoint& point, double value);

    /// Ends the current wait (the optimizer stopped or failed while it waited: Java's interrupted
    /// or failed waitFor()): the values of the points the wait covers are stored in their order up
    /// to the first one without a value, as Java's sequential waits had stored them, and nothing
    /// is needed any more.
    void stopWaiting();

    /// Every value supplied (setValue()), in the order supplied.
    [[nodiscard]] const std::vector<OptimizationEvaluation>& evaluations() const noexcept
    {
        return m_evaluations;
    }

    /// The queued points that have not been evaluated, in queue order: needed ones and those the
    /// optimizer queued without waiting for them (yet).
    [[nodiscard]] std::vector<OptimizationPoint> queuedPoints() const;

private:
    /// A point submitted for evaluation (Java: an entry of futureMap).
    struct QueuedEntry
    {
        std::uint64_t         id = 0;
        OptimizationPoint     point;
        std::int32_t          hash = 0;
        std::optional<double> value;  ///< set once evaluated
    };

    /// A value (Java: an entry of functionCache).
    struct ValueEntry
    {
        OptimizationPoint point;
        double            value = 0.0;
    };

    [[nodiscard]] const ValueEntry*  findValueEntry(const OptimizationPoint& point,
                                                    std::int32_t             hash) const;
    [[nodiscard]] const QueuedEntry* findQueued(const OptimizationPoint& point,
                                                std::int32_t             hash) const;
    [[nodiscard]] std::size_t queuedIndex(const OptimizationPoint& point, std::int32_t hash) const;
    void               storeValue(const OptimizationPoint& point, std::int32_t hash, double value);
    [[nodiscard]] bool isNeeded(std::uint64_t id) const noexcept;

    std::vector<ValueEntry>                                    m_values;
    std::unordered_map<std::int32_t, std::vector<std::size_t>> m_valuesByHash;
    std::vector<QueuedEntry>                                   m_queue;
    std::uint64_t                                              m_nextId = 0;
    std::vector<std::uint64_t>                                 m_needed;
    std::vector<OptimizationPoint>                             m_waitedFor;
    std::vector<OptimizationEvaluation>                        m_evaluations;
};

}  // namespace QtRocket
