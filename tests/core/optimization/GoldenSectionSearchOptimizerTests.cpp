#include "QtRocket/optimization/GoldenSectionSearchOptimizer.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationEvaluation.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "optimization/OptimizerPathTranscript.h"

// The golden section search against what the probe optimizer-paths (tools/openrocket-probes)
// printed of OpenRocket's GoldenSectionSearchOptimizer, arranged as OpenRocket's optimization
// dialog arranges it (one evaluation thread, a controller that stops below a step size of 0.005):
// every step, the lazy evaluation list (the points the optimizer waited for, in order) and the
// result, bit for bit. Each case below is the probe's transcript of that case, copied from its
// expected.txt without the header line. The functions are made of + - * / only (the quadratic is
// Point.sub().length2()), which round alike on every platform.

namespace
{

using QtRocket::FunctionOptimizer;
using QtRocket::GoldenSectionSearchOptimizer;
using QtRocket::OptimizationPoint;
using QtRocket::Test::CallableOptimizationFunction;
using QtRocket::Test::OptimizerPathRecord;
using QtRocket::Test::parseOptimizerPath;
using QtRocket::Test::RecordingOptimizationController;
using QtRocket::Test::recordOf;
using QtRocket::Test::runOptimizerPath;
using QtRocket::Test::sameOptimizationPoint;
using QtRocket::Test::sameOptimizerPath;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// GOLDEN quadratic (0.3) initial=(0.5)
constexpr std::string_view kQuadratic03 =
    R"(STEP 1 (0.0) NaN -> (0.3819660112501051) 0.006718427000252357 step=0.3819660112501051
STEP 2 (0.3819660112501051) 0.006718427000252357 -> (0.2360679774997897) 0.004087303500967396 step=0.2360679774997897
STEP 3 (0.2360679774997897) 0.004087303500967396 -> (0.2360679774997897) 0.004087303500967396 step=0.14589803375031546
STEP 4 (0.2360679774997897) 0.004087303500967396 -> (0.29179606750063086) 6.730450845420496E-5 step=0.09016994374947424
STEP 5 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.05572809000084117
STEP 6 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.03444185374863301
STEP 7 (0.29179606750063086) 6.730450845420496E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.021286236252208213
STEP 8 (0.3049516849970557) 2.451918431006678E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.013155617496424854
STEP 9 (0.3049516849970557) 2.451918431006678E-5 -> (0.2999266862564142) 5.37490499855971E-9 step=0.008130618755783359
STEP 10 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.005024998740641495
STEP 11 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.0031056200151418634
EVAL 1 (0.0) = 0.09
EVAL 2 (1.0) = 0.48999999999999994
EVAL 3 (0.3819660112501051) = 0.006718427000252357
EVAL 4 (0.6180339887498949) = 0.10114561800016829
EVAL 5 (0.2360679774997897) = 0.004087303500967396
EVAL 6 (0.1458980337503154) = 0.023747416002018927
EVAL 7 (0.29179606750063086) = 6.730450845420496E-5
EVAL 8 (0.32623792124926393) = 6.884285114825762E-4
EVAL 9 (0.2705098312484227) = 8.696700529965053E-4
EVAL 10 (0.3049516849970557) = 2.451918431006678E-5
EVAL 11 (0.3130823037528391) = 1.7114667148154764E-4
EVAL 12 (0.2999266862564142) = 5.37490499855971E-9
EVAL 13 (0.29682106624127236) = 1.0105619842378185E-5
EVAL 14 (0.30184606498191385) = 3.4079559174486355E-6
RESULT (0.2999266862564142) = 5.37490499855971E-9 steps=11 evaluations=14)";

// GOLDEN quadratic (0.3) initial=(0.9)
constexpr std::string_view kQuadratic03FromInitial09 =
    R"(STEP 1 (0.0) NaN -> (0.3819660112501051) 0.006718427000252357 step=0.3819660112501051
STEP 2 (0.3819660112501051) 0.006718427000252357 -> (0.2360679774997897) 0.004087303500967396 step=0.2360679774997897
STEP 3 (0.2360679774997897) 0.004087303500967396 -> (0.2360679774997897) 0.004087303500967396 step=0.14589803375031546
STEP 4 (0.2360679774997897) 0.004087303500967396 -> (0.29179606750063086) 6.730450845420496E-5 step=0.09016994374947424
STEP 5 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.05572809000084117
STEP 6 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.03444185374863301
STEP 7 (0.29179606750063086) 6.730450845420496E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.021286236252208213
STEP 8 (0.3049516849970557) 2.451918431006678E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.013155617496424854
STEP 9 (0.3049516849970557) 2.451918431006678E-5 -> (0.2999266862564142) 5.37490499855971E-9 step=0.008130618755783359
STEP 10 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.005024998740641495
STEP 11 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.0031056200151418634
EVAL 1 (0.0) = 0.09
EVAL 2 (1.0) = 0.48999999999999994
EVAL 3 (0.3819660112501051) = 0.006718427000252357
EVAL 4 (0.6180339887498949) = 0.10114561800016829
EVAL 5 (0.2360679774997897) = 0.004087303500967396
EVAL 6 (0.1458980337503154) = 0.023747416002018927
EVAL 7 (0.29179606750063086) = 6.730450845420496E-5
EVAL 8 (0.32623792124926393) = 6.884285114825762E-4
EVAL 9 (0.2705098312484227) = 8.696700529965053E-4
EVAL 10 (0.3049516849970557) = 2.451918431006678E-5
EVAL 11 (0.3130823037528391) = 1.7114667148154764E-4
EVAL 12 (0.2999266862564142) = 5.37490499855971E-9
EVAL 13 (0.29682106624127236) = 1.0105619842378185E-5
EVAL 14 (0.30184606498191385) = 3.4079559174486355E-6
RESULT (0.2999266862564142) = 5.37490499855971E-9 steps=11 evaluations=14)";

// GOLDEN quadratic (0.85) initial=(0.5)
constexpr std::string_view kQuadratic085 =
    R"(STEP 1 (0.0) NaN -> (1.0) 0.022500000000000006 step=0.3819660112501052
STEP 2 (1.0) 0.022500000000000006 -> (0.7639320225002103) 0.0074076967509043015 step=0.2360679774997897
STEP 3 (0.7639320225002103) 0.0074076967509043015 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.1458980337503154
STEP 4 (0.8541019662496846) 1.6826127113551697E-5 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.09016994374947429
STEP 5 (0.8541019662496846) 1.6826127113551697E-5 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.055728090000841224
STEP 6 (0.8541019662496846) 1.6826127113551697E-5 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.03444185374863307
STEP 7 (0.8541019662496846) 1.6826127113551697E-5 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.021286236252208268
STEP 8 (0.8541019662496846) 1.6826127113551697E-5 -> (0.8541019662496846) 1.6826127113551697E-5 step=0.01315561749642491
STEP 9 (0.8541019662496846) 1.6826127113551697E-5 -> (0.849076967509043) 8.519889793621589E-7 step=0.008130618755783359
STEP 10 (0.849076967509043) 8.519889793621589E-7 -> (0.849076967509043) 8.519889793621589E-7 step=0.005024998740641551
STEP 11 (0.849076967509043) 8.519889793621589E-7 -> (0.849076967509043) 8.519889793621589E-7 step=0.003105620015141808
EVAL 1 (0.0) = 0.7224999999999999
EVAL 2 (1.0) = 0.022500000000000006
EVAL 3 (0.3819660112501051) = 0.21905581462513674
EVAL 4 (0.6180339887498949) = 0.05380823037528387
EVAL 5 (0.7639320225002103) = 0.0074076967509043015
EVAL 6 (0.8541019662496846) = 1.6826127113551697E-5
EVAL 7 (0.9098300562505257) = 0.003579635630941073
EVAL 8 (0.8196601125010515) = 9.205087734488483E-4
EVAL 9 (0.8753882025018928) = 6.445608262771146E-4
EVAL 10 (0.8409463487532597) = 8.196860089760202E-5
EVAL 11 (0.862232585005468) = 1.49636135916E-4
EVAL 12 (0.849076967509043) = 8.519889793621589E-7
EVAL 13 (0.8459713474939012) = 1.6230041014895658E-5
EVAL 14 (0.8509963462345428) = 9.92705819087638E-7
RESULT (0.849076967509043) = 8.519889793621589E-7 steps=11 evaluations=14)";

// GOLDEN constant initial=(0.5)
constexpr std::string_view kConstant = R"(STEP 1 (0.0) NaN -> (0.0) 1.0 step=0.3819660112501051
STEP 2 (0.0) 1.0 -> (0.0) 1.0 step=0.2360679774997897
STEP 3 (0.0) 1.0 -> (0.0) 1.0 step=0.1458980337503154
STEP 4 (0.0) 1.0 -> (0.0) 1.0 step=0.09016994374947422
STEP 5 (0.0) 1.0 -> (0.0) 1.0 step=0.05572809000084119
STEP 6 (0.0) 1.0 -> (0.0) 1.0 step=0.03444185374863301
STEP 7 (0.0) 1.0 -> (0.0) 1.0 step=0.021286236252208175
STEP 8 (0.0) 1.0 -> (0.0) 1.0 step=0.013155617496424831
STEP 9 (0.0) 1.0 -> (0.0) 1.0 step=0.008130618755783343
STEP 10 (0.0) 1.0 -> (0.0) 1.0 step=0.005024998740641487
STEP 11 (0.0) 1.0 -> (0.0) 1.0 step=0.003105620015141856
EVAL 1 (0.0) = 1.0
EVAL 2 (1.0) = 1.0
EVAL 3 (0.3819660112501051) = 1.0
EVAL 4 (0.6180339887498949) = 1.0
EVAL 5 (0.2360679774997897) = 1.0
EVAL 6 (0.1458980337503154) = 1.0
EVAL 7 (0.09016994374947422) = 1.0
EVAL 8 (0.05572809000084119) = 1.0
EVAL 9 (0.03444185374863301) = 1.0
EVAL 10 (0.021286236252208175) = 1.0
EVAL 11 (0.013155617496424831) = 1.0
EVAL 12 (0.008130618755783343) = 1.0
EVAL 13 (0.005024998740641487) = 1.0
EVAL 14 (0.003105620015141856) = 1.0
RESULT (0.0) = 1.0 steps=11 evaluations=14)";

// GOLDEN NaN above 0.7, quadratic (0.3) initial=(0.5)
constexpr std::string_view kNaNAbove07 =
    R"(STEP 1 (0.0) NaN -> (0.3819660112501051) 0.006718427000252357 step=0.3819660112501051
STEP 2 (0.3819660112501051) 0.006718427000252357 -> (0.2360679774997897) 0.004087303500967396 step=0.2360679774997897
STEP 3 (0.2360679774997897) 0.004087303500967396 -> (0.2360679774997897) 0.004087303500967396 step=0.14589803375031546
STEP 4 (0.2360679774997897) 0.004087303500967396 -> (0.29179606750063086) 6.730450845420496E-5 step=0.09016994374947424
STEP 5 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.05572809000084117
STEP 6 (0.29179606750063086) 6.730450845420496E-5 -> (0.29179606750063086) 6.730450845420496E-5 step=0.03444185374863301
STEP 7 (0.29179606750063086) 6.730450845420496E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.021286236252208213
STEP 8 (0.3049516849970557) 2.451918431006678E-5 -> (0.3049516849970557) 2.451918431006678E-5 step=0.013155617496424854
STEP 9 (0.3049516849970557) 2.451918431006678E-5 -> (0.2999266862564142) 5.37490499855971E-9 step=0.008130618755783359
STEP 10 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.005024998740641495
STEP 11 (0.2999266862564142) 5.37490499855971E-9 -> (0.2999266862564142) 5.37490499855971E-9 step=0.0031056200151418634
EVAL 1 (0.0) = 0.09
EVAL 2 (1.0) = NaN
EVAL 3 (0.3819660112501051) = 0.006718427000252357
EVAL 4 (0.6180339887498949) = 0.10114561800016829
EVAL 5 (0.2360679774997897) = 0.004087303500967396
EVAL 6 (0.1458980337503154) = 0.023747416002018927
EVAL 7 (0.29179606750063086) = 6.730450845420496E-5
EVAL 8 (0.32623792124926393) = 6.884285114825762E-4
EVAL 9 (0.2705098312484227) = 8.696700529965053E-4
EVAL 10 (0.3049516849970557) = 2.451918431006678E-5
EVAL 11 (0.3130823037528391) = 1.7114667148154764E-4
EVAL 12 (0.2999266862564142) = 5.37490499855971E-9
EVAL 13 (0.29682106624127236) = 1.0105619842378185E-5
EVAL 14 (0.30184606498191385) = 3.4079559174486355E-6
RESULT (0.2999266862564142) = 5.37490499855971E-9 steps=11 evaluations=14)";

// GOLDEN NaN initial=(0.5)
constexpr std::string_view kNaNEverywhere = R"(EVAL 1 (0.0) = NaN
EVAL 2 (1.0) = NaN
EVAL 3 (0.3819660112501051) = NaN
EVAL 4 (0.6180339887498949) = NaN
THROWS OptimizationException: Unable to compute initial function values optimum=(0.0) steps=0 evaluations=4)";

// GOLDEN quadratic (0.3) interrupted at evaluation 1 initial=(0.5)
constexpr std::string_view kInterruptedAtEvaluation1 =
    R"(THROWS IllegalStateException: Point[0.0] is not in function cache. optimum=(0.0) steps=0 evaluations=0)";

// GOLDEN quadratic (0.3) interrupted at evaluation 3 initial=(0.5)
constexpr std::string_view kInterruptedAtEvaluation3 = R"(EVAL 1 (0.0) = 0.09
EVAL 2 (1.0) = 0.48999999999999994
RESULT (0.0) = 0.09 steps=0 evaluations=2)";

// GOLDEN quadratic (0.3) failing at evaluation 2 initial=(0.5)
constexpr std::string_view kFailingAtEvaluation2 = R"(EVAL 1 (0.0) = 0.09
THROWS OptimizationException: probe failure at evaluation 2 optimum=(0.0) steps=0 evaluations=1)";

[[nodiscard]] CallableOptimizationFunction quadraticAt(double optimum)
{
    return CallableOptimizationFunction::quadratic(OptimizationPoint{optimum});
}

/// The probe's "NaN above 0.7, quadratic (0.3)".
[[nodiscard]] CallableOptimizationFunction nanAbove07()
{
    return CallableOptimizationFunction::ofValues([](const OptimizationPoint& point) {
        return point.get(0) > 0.7 ? kNaN : point.sub(OptimizationPoint{0.3}).length2();
    });
}

/// Whether @p optimizer evaluated its function at (@p x).
[[nodiscard]] bool evaluatedAt(const FunctionOptimizer& optimizer, double x)
{
    return std::ranges::any_of(optimizer.cache().evaluations(),
                               [x](const QtRocket::OptimizationEvaluation& evaluation) {
                                   return evaluation.point.get(0) == x;
                               });
}

/// Starts a golden section search of the quadratic with its minimum at 0.3 and supplies the values
/// of the first @p supplied needed points (the probe's function throws at the next call).
void startQuadratic03(GoldenSectionSearchOptimizer&    optimizer,
                      RecordingOptimizationController& controller, int supplied)
{
    optimizer.start(OptimizationPoint{0.5});
    while (supplied > 0 && optimizer.advance(controller) == FunctionOptimizer::Status::WAITING)
    {
        for (const OptimizationPoint& point : optimizer.neededPoints())
        {
            if (supplied == 0)
            {
                return;
            }
            optimizer.supplyValue(point, point.sub(OptimizationPoint{0.3}).length2());
            --supplied;
        }
    }
    if (supplied == 0)
    {
        static_cast<void>(optimizer.advance(controller));
    }
}

}  // namespace

TEST(GoldenSectionSearchOptimizer, AlphaIsJavas)
{
    EXPECT_EQ(GoldenSectionSearchOptimizer::kAlpha, 0.6180339887498949);
}

TEST(GoldenSectionSearchOptimizer, FollowsOpenRocketsPathOnAQuadratic)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function = quadraticAt(0.3);
    const OptimizerPathRecord    actual =
        runOptimizerPath(optimizer, OptimizationPoint{0.5}, function);

    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kQuadratic03), actual));
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::FINISHED);
    EXPECT_EQ(optimizer.stepCount(), 11);
    EXPECT_EQ(optimizer.cache().evaluations().size(), 14U);
    EXPECT_EQ(function.calls(), 14U);
}

// OpenRocket's dialog counts 15 or 16 evaluations for this search, as its executor thread goes:
// the 16th is the guess (0.7639320225002103) of the first step, aborted, which the thread may or
// may not have reached, and the 15th the guess kept after the last step, which it evaluates after
// the end. QtRocket evaluates only what the search waits for, and nothing stays queued.
TEST(GoldenSectionSearchOptimizer, EvaluatesNeitherTheAbortedGuessesNorTheLastOne)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function = quadraticAt(0.3);
    const OptimizerPathRecord    actual =
        runOptimizerPath(optimizer, OptimizationPoint{0.5}, function);

    EXPECT_EQ(actual.evaluations.size(), 14U);
    EXPECT_FALSE(evaluatedAt(optimizer, 0.7639320225002103));
    EXPECT_FALSE(evaluatedAt(optimizer, 0.298740444966772));
    EXPECT_TRUE(optimizer.cache().queuedPoints().empty());
}

TEST(GoldenSectionSearchOptimizer, IgnoresTheInitialPoint)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function = quadraticAt(0.3);
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kQuadratic03FromInitial09),
                                  runOptimizerPath(optimizer, OptimizationPoint{0.9}, function)));
}

TEST(GoldenSectionSearchOptimizer, KeepsTheBDRegion)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function = quadraticAt(0.85);
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kQuadratic085),
                                  runOptimizerPath(optimizer, OptimizationPoint{0.5}, function)));
}

// Every value equals the minimum: the current point is a, the first of a, b, c and d, and the
// search keeps the A-C region.
TEST(GoldenSectionSearchOptimizer, TiesGoToTheFirstPoint)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function =
        CallableOptimizationFunction::ofValues([](const OptimizationPoint&) { return 1.0; });
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kConstant),
                                  runOptimizerPath(optimizer, OptimizationPoint{0.5}, function)));
}

// A NaN at d: the guess of the A-C region is queued first, and MathUtil.min skips the NaN.
TEST(GoldenSectionSearchOptimizer, SkipsNaNValues)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function = nanAbove07();
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kNaNAbove07),
                                  runOptimizerPath(optimizer, OptimizationPoint{0.5}, function)));
}

TEST(GoldenSectionSearchOptimizer, FailsWhenEveryValueIsNaN)
{
    GoldenSectionSearchOptimizer optimizer;
    CallableOptimizationFunction function =
        CallableOptimizationFunction::ofValues([](const OptimizationPoint&) { return kNaN; });
    const OptimizerPathRecord actual =
        runOptimizerPath(optimizer, OptimizationPoint{0.5}, function);
    const OptimizerPathRecord expected = parseOptimizerPath(kNaNEverywhere);

    EXPECT_TRUE(sameOptimizerPath(expected, actual));
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::FAILED);
    EXPECT_EQ(expected.thrown, "OptimizationException: Unable to compute initial function values");
    EXPECT_EQ(actual.thrown, "Unable to compute initial function values");
}

// OpenRocket bug 161: a stop before the first evaluation. Java's search then logs the value at its
// current point (0.0), never evaluated, and throws an IllegalStateException; QtRocket's just ends.
TEST(GoldenSectionSearchOptimizer, StopsBeforeAnyEvaluationWithoutReadingAValue)
{
    const OptimizerPathRecord expected = parseOptimizerPath(kInterruptedAtEvaluation1);
    ASSERT_EQ(expected.thrown, "IllegalStateException: Point[0.0] is not in function cache.");

    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    startQuadratic03(optimizer, controller, 0);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    EXPECT_NO_THROW(optimizer.stop());

    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::STOPPED);
    EXPECT_TRUE(sameOptimizerPath(expected, recordOf(controller, optimizer)));
    EXPECT_EQ(optimizer.optimumValue(), std::nullopt);
    EXPECT_TRUE(optimizer.neededPoints().empty());
}

// A stop while the search waits for b and c, a and d evaluated: as Java, the search ends at (0.0)
// with its value.
TEST(GoldenSectionSearchOptimizer, StopsWhileWaitingForBAndC)
{
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    startQuadratic03(optimizer, controller, 2);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    ASSERT_EQ(optimizer.neededPoints().size(), 2U);
    optimizer.stop();

    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::STOPPED);
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kInterruptedAtEvaluation3),
                                  recordOf(controller, optimizer)));
    // The guesses of the step were aborted; b and c stay queued, never evaluated.
    EXPECT_EQ(optimizer.cache().queuedPoints().size(), 2U);
}

TEST(GoldenSectionSearchOptimizer, FailsWithTheFunctionsError)
{
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    startQuadratic03(optimizer, controller, 1);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    optimizer.fail(
        QtRocket::fail(QtRocket::ErrorCode::UNKNOWN, "probe failure at evaluation 2").error());

    const OptimizerPathRecord expected = parseOptimizerPath(kFailingAtEvaluation2);
    const OptimizerPathRecord actual   = recordOf(controller, optimizer);
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::FAILED);
    EXPECT_TRUE(sameOptimizerPath(expected, actual));
    EXPECT_EQ(expected.thrown, "OptimizationException: " + actual.thrown);
}

TEST(GoldenSectionSearchOptimizer, NeedsAAndDThenBAndC)
{
    GoldenSectionSearchOptimizer    optimizer;
    RecordingOptimizationController controller;
    optimizer.start(OptimizationPoint{0.5});
    ASSERT_EQ(optimizer.advance(controller), FunctionOptimizer::Status::WAITING);
    const std::vector<OptimizationPoint> first = optimizer.neededPoints();
    ASSERT_EQ(first.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.0}, first[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{1.0}, first[1]));
    optimizer.supplyValue(first[1], 0.49);
    optimizer.supplyValue(first[0], 0.09);

    ASSERT_EQ(optimizer.advance(controller), FunctionOptimizer::Status::WAITING);
    const std::vector<OptimizationPoint> second = optimizer.neededPoints();
    ASSERT_EQ(second.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.3819660112501051}, second[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.6180339887498949}, second[1]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.0},
                                      optimizer.optimumPoint().value_or(OptimizationPoint{kNaN})));
    EXPECT_EQ(optimizer.optimumValue(), 0.09);
}

TEST(GoldenSectionSearchOptimizer, OptimizesOneDimensionOnly)
{
    GoldenSectionSearchOptimizer optimizer;
    EXPECT_THROW(optimizer.start(OptimizationPoint{0.5, 0.5}), QtRocket::BugError);
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::NOT_STARTED);
    EXPECT_EQ(optimizer.optimumPoint(), std::nullopt);
}
