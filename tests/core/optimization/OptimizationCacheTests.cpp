#include "QtRocket/optimization/OptimizationCache.h"

#include <array>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/BugError.h"
#include "optimization/OptimizerPathTranscript.h"

// OpenRocket's ParallelExecutorCache, without its threads: Java's lookups (the same hash and a
// tolerant equals()), the points outside the unit cube, abort(), and the lazy evaluation (only what
// the optimizer waits for, in queue order). The first test does what the probe optimizer-paths
// (tools/openrocket-probes) did with Java's cache (its CACHE lines).

namespace
{

using QtRocket::OptimizationCache;
using QtRocket::OptimizationEvaluation;
using QtRocket::OptimizationPoint;
using QtRocket::Test::sameOptimizationPoint;
using QtRocket::Test::sameOptimizerDouble;
using testing::HasSubstr;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kMax = std::numeric_limits<double>::max();

/// The probe's function: 10 x.
[[nodiscard]] double tenTimes(const OptimizationPoint& point)
{
    return 10.0 * point.get(0);
}

/// Supplies the probe's function's value for every needed point, in order.
void supplyNeeded(OptimizationCache& cache)
{
    for (const OptimizationPoint& point : cache.neededPoints())
    {
        cache.setValue(point, tenTimes(point));
    }
}

/// The message of the BugError @p action throws, or "" when it throws none.
[[nodiscard]] std::string bugMessageOf(const std::function<void()>& action)
{
    try
    {
        action();
    }
    catch (const QtRocket::BugError& error)
    {
        return error.what();
    }
    return {};
}

/// Whether the evaluations are exactly at @p points, in that order.
[[nodiscard]] testing::AssertionResult evaluatedAt(
    const std::vector<OptimizationEvaluation>& evaluations,
    const std::vector<OptimizationPoint>&      points)
{
    if (evaluations.size() != points.size())
    {
        return testing::AssertionFailure()
               << evaluations.size() << " evaluations, expected " << points.size();
    }
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        testing::AssertionResult same = sameOptimizationPoint(points[i], evaluations[i].point);
        if (!same)
        {
            return same << " (evaluation " << i + 1 << ")";
        }
    }
    return testing::AssertionSuccess();
}

}  // namespace

// The probe's CACHE lines: (0.1 - 1e-12) equals (0.1) but hashes differently, so it is queued and
// evaluated on its own; (0.3 + 1e-10) equals (0.3) with the same hash, so it waits for (0.3)'s
// evaluation, under its own key; the points outside the unit cube (NaN included) are never
// evaluated and read Double.MAX_VALUE; (-0.0) and (1.0) are inside.
TEST(OptimizationCache, MatchesJavasCache)
{
    const OptimizationPoint a{0.1};
    const OptimizationPoint a2{0.1 - 1.0E-12};
    const OptimizationPoint b{0.3};
    const OptimizationPoint b2{0.3 + 1.0E-10};
    OptimizationCache       cache;
    cache.compute(a);
    cache.compute(a2);
    cache.compute(b);
    cache.compute(b2);
    EXPECT_FALSE(cache.waitFor(std::array{a, a2, b2}));
    const std::vector<OptimizationPoint> needed = cache.neededPoints();
    ASSERT_EQ(needed.size(), 3U);
    EXPECT_TRUE(sameOptimizationPoint(a, needed[0]));
    EXPECT_TRUE(sameOptimizationPoint(a2, needed[1]));
    EXPECT_TRUE(sameOptimizationPoint(b, needed[2]));
    supplyNeeded(cache);
    EXPECT_TRUE(cache.waitFor(std::array{a, a2, b2}));

    cache.compute(b);
    cache.compute(std::array{OptimizationPoint{1.5}, OptimizationPoint{-0.25},
                             OptimizationPoint{kNaN}, OptimizationPoint{0.5, 1.0000001},
                             OptimizationPoint{-0.0}, OptimizationPoint{1.0},
                             OptimizationPoint{1.0000000000000002}});
    EXPECT_FALSE(cache.waitFor(
        std::array{OptimizationPoint{1.5}, OptimizationPoint{-0.0}, OptimizationPoint{1.0}}));
    supplyNeeded(cache);
    EXPECT_TRUE(cache.waitFor(
        std::array{OptimizationPoint{1.5}, OptimizationPoint{-0.0}, OptimizationPoint{1.0}}));

    EXPECT_EQ(cache.getValue(a), 1.0);
    EXPECT_EQ(cache.getValue(a2), 0.99999999999);
    EXPECT_EQ(cache.getValue(b), 3.0);
    EXPECT_EQ(cache.getValue(b2), 3.0);
    EXPECT_EQ(cache.getValue(OptimizationPoint{1.5}), kMax);
    EXPECT_EQ(cache.getValue(OptimizationPoint{kNaN}), kMax);
    EXPECT_EQ(cache.getValue(OptimizationPoint{1.0000000000000002}), kMax);
    EXPECT_TRUE(cache.abort(b));
    EXPECT_FALSE(cache.abort(OptimizationPoint{-0.25}));

    EXPECT_TRUE(
        evaluatedAt(cache.evaluations(),
                    {OptimizationPoint{0.1}, OptimizationPoint{0.099999999999},
                     OptimizationPoint{0.3}, OptimizationPoint{-0.0}, OptimizationPoint{1.0}}));
    EXPECT_TRUE(sameOptimizerDouble(cache.evaluations()[3].value, -0.0));
    EXPECT_TRUE(cache.queuedPoints().empty());
}

// Java: IllegalStateException with these messages.
TEST(OptimizationCache, RefusesAPointNeverQueued)
{
    OptimizationCache       cache;
    const OptimizationPoint point{0.7};
    EXPECT_THAT(bugMessageOf([&cache, &point] { static_cast<void>(cache.getValue(point)); }),
                HasSubstr("Point[0.7] is not in function cache."));
    EXPECT_THAT(
        bugMessageOf([&cache, &point] { static_cast<void>(cache.waitFor(std::array{point})); }),
        HasSubstr("waitFor called for Point[0.7] but it is not being computed"));
    EXPECT_THAT(bugMessageOf([&cache, &point] { static_cast<void>(cache.abort(point)); }),
                HasSubstr("abort called for Point[0.7] but it is not being computed"));
    EXPECT_EQ(cache.findValue(point), std::nullopt);
}

TEST(OptimizationCache, KnowsTheUnitCube)
{
    EXPECT_FALSE(OptimizationCache::isOutsideRange(OptimizationPoint{0.0, 1.0}));
    EXPECT_FALSE(OptimizationCache::isOutsideRange(OptimizationPoint{-0.0}));
    EXPECT_TRUE(OptimizationCache::isOutsideRange(OptimizationPoint{0.5, 1.0000000000000002}));
    EXPECT_TRUE(OptimizationCache::isOutsideRange(OptimizationPoint{-1.0E-300}));
    EXPECT_TRUE(OptimizationCache::isOutsideRange(OptimizationPoint{0.5, kNaN}));
}

// Lazy evaluation: a queued point is evaluated only when waited for; one aborted before is never
// needed, and one never waited for stays queued.
TEST(OptimizationCache, NeedsOnlyWhatIsWaitedFor)
{
    OptimizationCache cache;
    cache.compute(std::array{OptimizationPoint{0.2}, OptimizationPoint{0.4}, OptimizationPoint{0.6},
                             OptimizationPoint{0.8}});
    EXPECT_FALSE(cache.abort(OptimizationPoint{0.4}));
    EXPECT_FALSE(cache.waitFor(std::array{OptimizationPoint{0.6}, OptimizationPoint{0.2}}));
    EXPECT_TRUE(cache.isWaiting());

    // In queue order: (0.2) before (0.6).
    const std::vector<OptimizationPoint> needed = cache.neededPoints();
    ASSERT_EQ(needed.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.2}, needed[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.6}, needed[1]));

    // Values may come in any order.
    cache.setValue(OptimizationPoint{0.6}, 6.0);
    EXPECT_FALSE(cache.waitFor(std::array{OptimizationPoint{0.6}, OptimizationPoint{0.2}}));
    cache.setValue(OptimizationPoint{0.2}, 2.0);
    EXPECT_TRUE(cache.waitFor(std::array{OptimizationPoint{0.6}, OptimizationPoint{0.2}}));
    EXPECT_FALSE(cache.isWaiting());

    EXPECT_EQ(cache.getValue(OptimizationPoint{0.2}), 2.0);
    EXPECT_EQ(cache.getValue(OptimizationPoint{0.6}), 6.0);
    EXPECT_TRUE(evaluatedAt(cache.evaluations(), {OptimizationPoint{0.6}, OptimizationPoint{0.2}}));
    const std::vector<OptimizationPoint> queued = cache.queuedPoints();
    ASSERT_EQ(queued.size(), 1U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.8}, queued[0]));
    EXPECT_EQ(cache.findValue(OptimizationPoint{0.8}), std::nullopt);
}

TEST(OptimizationCache, RefusesAValueNotNeeded)
{
    OptimizationCache cache;
    cache.compute(std::array{OptimizationPoint{0.2}, OptimizationPoint{0.4}});
    EXPECT_THROW(cache.setValue(OptimizationPoint{0.2}, 2.0), QtRocket::BugError);
    EXPECT_FALSE(cache.waitFor(std::array{OptimizationPoint{0.2}}));
    EXPECT_THROW(cache.setValue(OptimizationPoint{0.4}, 4.0), QtRocket::BugError);
    // Only the exact coordinates of a needed point.
    EXPECT_THROW(cache.setValue(OptimizationPoint{0.2 + 1.0E-12}, 2.0), QtRocket::BugError);
    cache.setValue(OptimizationPoint{0.2}, 2.0);
    EXPECT_THROW(cache.setValue(OptimizationPoint{0.2}, 2.0), QtRocket::BugError);
}

// Java aborts only points no one waits for; a needed point cannot be aborted.
TEST(OptimizationCache, RefusesToAbortANeededPoint)
{
    OptimizationCache cache;
    cache.compute(OptimizationPoint{0.2});
    EXPECT_FALSE(cache.waitFor(std::array{OptimizationPoint{0.2}}));
    EXPECT_THROW(static_cast<void>(cache.abort(OptimizationPoint{0.2})), QtRocket::BugError);
}

// An interrupted wait: Java's sequential waits had stored the values of the points before the
// first one not evaluated, and nothing after it.
TEST(OptimizationCache, StopWaitingStoresTheValuesBeforeTheFirstMissingOne)
{
    OptimizationCache cache;
    const std::array points{OptimizationPoint{0.2}, OptimizationPoint{0.4}, OptimizationPoint{0.6}};
    cache.compute(points);
    EXPECT_FALSE(cache.waitFor(points));
    cache.setValue(OptimizationPoint{0.2}, 2.0);
    cache.setValue(OptimizationPoint{0.6}, 6.0);
    cache.stopWaiting();

    EXPECT_FALSE(cache.isWaiting());
    EXPECT_EQ(cache.findValue(OptimizationPoint{0.2}), 2.0);
    EXPECT_EQ(cache.findValue(OptimizationPoint{0.4}), std::nullopt);
    EXPECT_EQ(cache.findValue(OptimizationPoint{0.6}), std::nullopt);
    EXPECT_EQ(cache.evaluations().size(), 2U);
}

// A queued point stays in Java's futureMap once evaluated: a later point that equals it reads its
// value without another evaluation, and an abort of such a point stores the value.
TEST(OptimizationCache, KeepsEvaluatedPointsQueuedAsJava)
{
    OptimizationCache       cache;
    const OptimizationPoint point{0.3};
    cache.compute(point);
    EXPECT_FALSE(cache.waitFor(std::array{point}));
    cache.setValue(point, 3.0);
    // Not waited for again: the value is with the queued entry only, and is stored by the abort.
    EXPECT_TRUE(cache.abort(OptimizationPoint{0.3 + 1.0E-10}));
    EXPECT_EQ(cache.findValue(OptimizationPoint{0.3 + 1.0E-10}), 3.0);
    EXPECT_EQ(cache.evaluations().size(), 1U);
}
