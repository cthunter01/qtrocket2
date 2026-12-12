#include "QtRocket/optimization/MultidirectionalSearchOptimizer.h"

#include <cstddef>
#include <limits>
#include <optional>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/FunctionOptimizer.h"
#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/optimization/OptimizationStepData.h"
#include "QtRocket/util/Error.h"
#include "optimization/OptimizerPathTranscript.h"

// The multidirectional search against what the probe optimizer-paths (tools/openrocket-probes)
// printed of OpenRocket's MultidirectionalSearchOptimizer, arranged as OpenRocket's optimization
// dialog arranges it (one evaluation thread, a controller that stops below a step size of 0.005):
// every step, the lazy evaluation list (the points the optimizer waited for, in order) and the
// result, bit for bit. Each case below is the probe's transcript of that case, copied from its
// expected.txt without the header line. The functions are made of + - * / only (the quadratic is
// Point.sub().length2()), which round alike on every platform.

namespace
{

using QtRocket::FunctionOptimizer;
using QtRocket::MultidirectionalSearchOptimizer;
using QtRocket::OptimizationPoint;
using QtRocket::OptimizationStepData;
using QtRocket::Test::CallableOptimizationFunction;
using QtRocket::Test::OptimizerPathRecord;
using QtRocket::Test::parseOptimizerPath;
using QtRocket::Test::RecordingOptimizationController;
using QtRocket::Test::recordOf;
using QtRocket::Test::runOptimizerPath;
using QtRocket::Test::sameOptimizationPoint;
using QtRocket::Test::sameOptimizerPath;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// TestFunctionOptimizerLoop.PRECISION: the developer harness stops within this distance.
constexpr double kHarnessPrecision = 0.01;

// MDS quadratic (0.3) initial=(0.5)
constexpr std::string_view kQuadratic1D =
    R"(STEP 1 (0.5) 0.04000000000000001 -> (0.5) 0.04000000000000001 step=0.25
STEP 2 (0.5) 0.04000000000000001 -> (0.25) 0.0024999999999999988 step=0.25
STEP 3 (0.25) 0.0024999999999999988 -> (0.25) 0.0024999999999999988 step=0.125
STEP 4 (0.25) 0.0024999999999999988 -> (0.25) 0.0024999999999999988 step=0.0625
STEP 5 (0.3125) 1.5625000000000027E-4 -> (0.3125) 1.5625000000000027E-4 step=0.03125
STEP 6 (0.3125) 1.5625000000000027E-4 -> (0.3125) 1.5625000000000027E-4 step=0.015625
STEP 7 (0.296875) 9.76562499999993E-6 -> (0.296875) 9.76562499999993E-6 step=0.0078125
STEP 8 (0.296875) 9.76562499999993E-6 -> (0.296875) 9.76562499999993E-6 step=0.00390625
EVAL 1 (0.5) = 0.04000000000000001
EVAL 2 (1.0) = 0.48999999999999994
EVAL 3 (0.0) = 0.09
EVAL 4 (0.75) = 0.2025
EVAL 5 (0.25) = 0.0024999999999999988
EVAL 6 (0.375) = 0.0056250000000000015
EVAL 7 (0.125) = 0.030624999999999996
EVAL 8 (0.3125) = 1.5625000000000027E-4
EVAL 9 (0.28125) = 3.515624999999996E-4
EVAL 10 (0.34375) = 0.001914062500000001
EVAL 11 (0.296875) = 9.76562499999993E-6
EVAL 12 (0.3046875) = 2.1972656250000104E-5
EVAL 13 (0.2890625) = 1.1962890624999975E-4
RESULT (0.296875) = 9.76562499999993E-6 steps=8 evaluations=13)";

// MDS quadratic (0.2, 0.4) initial=(0.5, 0.5)
constexpr std::string_view kQuadratic2D =
    R"(STEP 1 (0.5, 0.5) 0.09999999999999999 -> (0.0, 0.5) 0.05 step=0.5
STEP 2 (0.0, 0.5) 0.05 -> (0.0, 0.5) 0.05 step=0.25
STEP 3 (0.25, 0.5) 0.012499999999999994 -> (0.25, 0.5) 0.012499999999999994 step=0.125
STEP 4 (0.25, 0.375) 0.0031249999999999997 -> (0.25, 0.375) 0.0031249999999999997 step=0.0625
STEP 5 (0.1875, 0.4375) 0.0015624999999999988 -> (0.1875, 0.4375) 0.0015624999999999988 step=0.03125
STEP 6 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.015625
STEP 7 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.0078125
STEP 8 (0.2109375, 0.4140625) 3.173828124999991E-4 -> (0.203125, 0.4140625) 2.075195312499993E-4 step=0.0078125
STEP 9 (0.203125, 0.4140625) 2.075195312499993E-4 -> (0.203125, 0.40625) 4.882812499999965E-5 step=0.0078125
STEP 10 (0.203125, 0.40625) 4.882812499999965E-5 -> (0.203125, 0.3984375) 1.220703125E-5 step=0.0078125
STEP 11 (0.203125, 0.3984375) 1.220703125E-5 -> (0.203125, 0.3984375) 1.220703125E-5 step=0.00390625
EVAL 1 (0.5, 0.5) = 0.09999999999999999
EVAL 2 (1.0, 0.5) = 0.6500000000000001
EVAL 3 (0.5, 1.0) = 0.44999999999999996
EVAL 4 (0.5, 0.0) = 0.25
EVAL 5 (0.0, 0.5) = 0.05
EVAL 6 (0.25, 0.5) = 0.012499999999999994
EVAL 7 (0.25, 0.25) = 0.025000000000000005
EVAL 8 (0.25, 0.75) = 0.12499999999999999
EVAL 9 (0.25, 0.375) = 0.0031249999999999997
EVAL 10 (0.125, 0.5) = 0.015624999999999997
EVAL 11 (0.375, 0.25) = 0.053125000000000006
EVAL 12 (0.25, 0.4375) = 0.0039062499999999974
EVAL 13 (0.1875, 0.4375) = 0.0015624999999999988
EVAL 14 (0.125, 0.4375) = 0.00703125
EVAL 15 (0.21875, 0.40625) = 3.906249999999993E-4
EVAL 16 (0.21875, 0.4375) = 0.001757812499999998
EVAL 17 (0.21875, 0.375) = 9.765625000000007E-4
EVAL 18 (0.203125, 0.421875) = 4.8828124999999897E-4
EVAL 19 (0.21875, 0.421875) = 8.300781249999986E-4
EVAL 20 (0.234375, 0.390625) = 0.0012695312499999998
EVAL 21 (0.21875, 0.390625) = 4.39453125E-4
EVAL 22 (0.2109375, 0.4140625) = 3.173828124999991E-4
EVAL 23 (0.21875, 0.4140625) = 5.493164062499989E-4
EVAL 24 (0.203125, 0.4140625) = 2.075195312499993E-4
EVAL 25 (0.1953125, 0.4140625) = 2.1972656249999946E-4
EVAL 26 (0.203125, 0.40625) = 4.882812499999965E-5
EVAL 27 (0.203125, 0.3984375) = 1.220703125E-5
EVAL 28 (0.2109375, 0.3984375) = 1.2207031249999982E-4
EVAL 29 (0.203125, 0.390625) = 9.765625000000034E-5
EVAL 30 (0.1953125, 0.3984375) = 2.4414062500000174E-5
RESULT (0.203125, 0.3984375) = 1.220703125E-5 steps=11 evaluations=30)";

// MDS quadratic (0.2, 0.3, 0.85) initial=(0.5, 0.5, 0.5)
constexpr std::string_view kQuadratic3D =
    R"(STEP 1 (0.5, 0.5, 1.0) 0.15250000000000002 -> (0.5, 0.5, 1.0) 0.15250000000000002 step=0.25
STEP 2 (0.5, 0.5, 0.75) 0.14 -> (0.25, 0.5, 0.75) 0.052500000000000005 step=0.25
STEP 3 (0.25, 0.5, 0.75) 0.052500000000000005 -> (0.25, 0.5, 0.75) 0.052500000000000005 step=0.125
STEP 4 (0.375, 0.375, 0.75) 0.04624999999999999 -> (0.375, 0.25, 0.875) 0.033749999999999995 step=0.125
STEP 5 (0.375, 0.25, 0.875) 0.033749999999999995 -> (0.25, 0.25, 1.0) 0.027500000000000004 step=0.125
STEP 6 (0.25, 0.25, 1.0) 0.027500000000000004 -> (0.25, 0.25, 1.0) 0.027500000000000004 step=0.0625
STEP 7 (0.3125, 0.25, 0.9375) 0.0228125 -> (0.3125, 0.3125, 0.875) 0.013437499999999998 step=0.0625
STEP 8 (0.3125, 0.3125, 0.875) 0.013437499999999998 -> (0.25, 0.375, 0.875) 0.00875 step=0.0625
STEP 9 (0.25, 0.375, 0.875) 0.00875 -> (0.1875, 0.375, 0.875) 0.006406250000000003 step=0.0625
STEP 10 (0.1875, 0.375, 0.875) 0.006406250000000003 -> (0.1875, 0.3125, 0.875) 9.375000000000017E-4 step=0.0625
STEP 11 (0.1875, 0.3125, 0.875) 9.375000000000017E-4 -> (0.1875, 0.3125, 0.875) 9.375000000000017E-4 step=0.03125
STEP 12 (0.1875, 0.3125, 0.875) 9.375000000000017E-4 -> (0.1875, 0.3125, 0.875) 9.375000000000017E-4 step=0.015625
STEP 13 (0.1875, 0.3125, 0.875) 9.375000000000017E-4 -> (0.203125, 0.296875, 0.875) 6.44531250000001E-4 step=0.015625
STEP 14 (0.203125, 0.296875, 0.875) 6.44531250000001E-4 -> (0.21875, 0.296875, 0.859375) 4.4921874999999997E-4 step=0.015625
STEP 15 (0.21875, 0.296875, 0.859375) 4.4921874999999997E-4 -> (0.21875, 0.296875, 0.84375) 4.0039062499999927E-4 step=0.015625
STEP 16 (0.21875, 0.296875, 0.84375) 4.0039062499999927E-4 -> (0.203125, 0.296875, 0.84375) 5.8593749999999584E-5 step=0.015625
STEP 17 (0.203125, 0.296875, 0.84375) 5.8593749999999584E-5 -> (0.203125, 0.296875, 0.84375) 5.8593749999999584E-5 step=0.0078125
STEP 18 (0.203125, 0.296875, 0.84375) 5.8593749999999584E-5 -> (0.1953125, 0.296875, 0.8515625) 3.4179687500000105E-5 step=0.0078125
STEP 19 (0.1953125, 0.296875, 0.8515625) 3.4179687500000105E-5 -> (0.1953125, 0.296875, 0.8515625) 3.4179687500000105E-5 step=0.00390625
EVAL 1 (0.5, 0.5, 0.5) = 0.2525
EVAL 2 (1.0, 0.5, 0.5) = 0.8025000000000001
EVAL 3 (0.5, 1.0, 0.5) = 0.7024999999999999
EVAL 4 (0.5, 0.5, 1.0) = 0.15250000000000002
EVAL 5 (0.5, 0.5, 0.75) = 0.14
EVAL 6 (0.5, 0.75, 0.75) = 0.3025
EVAL 7 (0.75, 0.5, 0.75) = 0.35250000000000004
EVAL 8 (0.5, 0.25, 0.75) = 0.1025
EVAL 9 (0.25, 0.5, 0.75) = 0.052500000000000005
EVAL 10 (0.0, 0.75, 0.75) = 0.2525
EVAL 11 (0.0, 0.5, 0.75) = 0.09000000000000001
EVAL 12 (0.0, 0.5, 1.0) = 0.10250000000000002
EVAL 13 (0.375, 0.375, 0.75) = 0.04624999999999999
EVAL 14 (0.375, 0.5, 0.75) = 0.080625
EVAL 15 (0.375, 0.5, 0.625) = 0.12125
EVAL 16 (0.375, 0.25, 0.75) = 0.04312499999999999
EVAL 17 (0.375, 0.25, 0.875) = 0.033749999999999995
EVAL 18 (0.375, 0.25, 1.0) = 0.055625
EVAL 19 (0.375, 0.125, 1.0) = 0.08374999999999999
EVAL 20 (0.25, 0.25, 1.0) = 0.027500000000000004
EVAL 21 (0.125, 0.25, 1.0) = 0.030625000000000006
EVAL 22 (0.125, 0.375, 1.0) = 0.03375000000000001
EVAL 23 (0.3125, 0.25, 0.9375) = 0.0228125
EVAL 24 (0.3125, 0.25, 1.0) = 0.03765625
EVAL 25 (0.3125, 0.1875, 1.0) = 0.0478125
EVAL 26 (0.3125, 0.25, 0.875) = 0.015781249999999997
EVAL 27 (0.3125, 0.3125, 0.875) = 0.013437499999999998
EVAL 28 (0.3125, 0.375, 0.875) = 0.01890625
EVAL 29 (0.3125, 0.375, 0.8125) = 0.019687499999999997
EVAL 30 (0.25, 0.375, 0.875) = 0.00875
EVAL 31 (0.1875, 0.4375, 0.875) = 0.019687500000000004
EVAL 32 (0.1875, 0.375, 0.875) = 0.006406250000000003
EVAL 33 (0.1875, 0.375, 0.9375) = 0.013437500000000005
EVAL 34 (0.125, 0.375, 0.875) = 0.011875000000000004
EVAL 35 (0.1875, 0.375, 0.8125) = 0.0071875
EVAL 36 (0.1875, 0.3125, 0.875) = 9.375000000000017E-4
EVAL 37 (0.1875, 0.25, 0.875) = 0.00328125
EVAL 38 (0.1875, 0.25, 0.9375) = 0.010312500000000002
EVAL 39 (0.25, 0.25, 0.875) = 0.005624999999999999
EVAL 40 (0.1875, 0.34375, 0.875) = 0.0026953125000000024
EVAL 41 (0.1875, 0.34375, 0.84375) = 0.002109375000000001
EVAL 42 (0.15625, 0.34375, 0.875) = 0.004453125000000003
EVAL 43 (0.1875, 0.28125, 0.90625) = 0.0036718750000000024
EVAL 44 (0.1875, 0.28125, 0.875) = 0.001132812500000001
EVAL 45 (0.21875, 0.28125, 0.875) = 0.0013281250000000003
EVAL 46 (0.1875, 0.328125, 0.859375) = 0.0010351562500000014
EVAL 47 (0.1875, 0.328125, 0.875) = 0.001572265625000002
EVAL 48 (0.171875, 0.328125, 0.875) = 0.0022070312500000024
EVAL 49 (0.1875, 0.296875, 0.890625) = 0.001816406250000002
EVAL 50 (0.1875, 0.296875, 0.875) = 7.910156250000014E-4
EVAL 51 (0.203125, 0.296875, 0.875) = 6.44531250000001E-4
EVAL 52 (0.21875, 0.296875, 0.875) = 9.863281250000007E-4
EVAL 53 (0.21875, 0.296875, 0.859375) = 4.4921874999999997E-4
EVAL 54 (0.234375, 0.296875, 0.84375) = 0.0012304687499999991
EVAL 55 (0.21875, 0.296875, 0.84375) = 4.0039062499999927E-4
EVAL 56 (0.21875, 0.3125, 0.84375) = 5.468749999999996E-4
EVAL 57 (0.21875, 0.296875, 0.828125) = 8.398437499999986E-4
EVAL 58 (0.21875, 0.28125, 0.84375) = 7.421874999999989E-4
EVAL 59 (0.203125, 0.296875, 0.84375) = 5.8593749999999584E-5
EVAL 60 (0.1875, 0.296875, 0.84375) = 2.050781249999999E-4
EVAL 61 (0.1875, 0.3125, 0.84375) = 3.5156250000000026E-4
EVAL 62 (0.1875, 0.296875, 0.859375) = 2.539062500000006E-4
EVAL 63 (0.2109375, 0.296875, 0.84375) = 1.684570312499994E-4
EVAL 64 (0.2109375, 0.2890625, 0.84375) = 2.783203124999992E-4
EVAL 65 (0.2109375, 0.296875, 0.8359375) = 3.2714843749999904E-4
EVAL 66 (0.1953125, 0.296875, 0.84375) = 7.080078124999976E-5
EVAL 67 (0.1953125, 0.3046875, 0.84375) = 8.300781249999994E-5
EVAL 68 (0.1953125, 0.296875, 0.8515625) = 3.4179687500000105E-5
EVAL 69 (0.1953125, 0.296875, 0.859375) = 1.1962890625000046E-4
EVAL 70 (0.1953125, 0.2890625, 0.859375) = 2.2949218750000026E-4
RESULT (0.1953125, 0.296875, 0.8515625) = 3.4179687500000105E-5 steps=19 evaluations=70)";

// MDS quadratic (1.0, 0.0) initial=(0.5, 0.5)
constexpr std::string_view kCorner = R"(STEP 1 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.25
STEP 2 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.125
STEP 3 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.0625
STEP 4 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.03125
STEP 5 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.015625
STEP 6 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.0078125
STEP 7 (1.0, 0.5) 0.25 -> (1.0, 0.5) 0.25 step=0.00390625
EVAL 1 (0.5, 0.5) = 0.5
EVAL 2 (1.0, 0.5) = 0.25
EVAL 3 (0.5, 1.0) = 1.25
EVAL 4 (0.75, 0.5) = 0.3125
EVAL 5 (0.75, 0.75) = 0.625
EVAL 6 (0.875, 0.5) = 0.265625
EVAL 7 (0.875, 0.625) = 0.40625
EVAL 8 (0.9375, 0.5) = 0.25390625
EVAL 9 (0.9375, 0.5625) = 0.3203125
EVAL 10 (0.96875, 0.5) = 0.2509765625
EVAL 11 (0.96875, 0.53125) = 0.283203125
EVAL 12 (0.984375, 0.5) = 0.250244140625
EVAL 13 (0.984375, 0.515625) = 0.26611328125
EVAL 14 (0.9921875, 0.5) = 0.25006103515625
EVAL 15 (0.9921875, 0.5078125) = 0.2579345703125
RESULT (1.0, 0.5) = 0.25 steps=7 evaluations=15)";

// MDS quadratic (0.2, 0.4) initial=(1.2, 0.5)
constexpr std::string_view kInitialOutside =
    R"(STEP 1 (1.2, 0.5) 1.7976931348623157E308 -> (0.7, 0.5) 0.25999999999999995 step=0.5
STEP 2 (0.7, 0.5) 0.25999999999999995 -> (0.19999999999999996, 0.5) 0.009999999999999995 step=0.5
STEP 3 (0.19999999999999996, 0.5) 0.009999999999999995 -> (0.19999999999999996, 0.5) 0.009999999999999995 step=0.25
STEP 4 (0.19999999999999996, 0.5) 0.009999999999999995 -> (0.19999999999999996, 0.5) 0.009999999999999995 step=0.125
STEP 5 (0.19999999999999996, 0.5) 0.009999999999999995 -> (0.19999999999999996, 0.375) 6.250000000000011E-4 step=0.125
STEP 6 (0.19999999999999996, 0.375) 6.250000000000011E-4 -> (0.19999999999999996, 0.375) 6.250000000000011E-4 step=0.0625
STEP 7 (0.19999999999999996, 0.375) 6.250000000000011E-4 -> (0.19999999999999996, 0.375) 6.250000000000011E-4 step=0.03125
STEP 8 (0.19999999999999996, 0.40625) 3.906249999999972E-5 -> (0.19999999999999996, 0.40625) 3.906249999999972E-5 step=0.015625
STEP 9 (0.19999999999999996, 0.40625) 3.906249999999972E-5 -> (0.19999999999999996, 0.40625) 3.906249999999972E-5 step=0.0078125
STEP 10 (0.19999999999999996, 0.3984375) 2.4414062500000695E-6 -> (0.19999999999999996, 0.3984375) 2.4414062500000695E-6 step=0.00390625
EVAL 1 (0.7, 0.5) = 0.25999999999999995
EVAL 2 (0.19999999999999996, 0.5) = 0.009999999999999995
EVAL 3 (0.19999999999999996, 1.0) = 0.36
EVAL 4 (0.19999999999999996, 0.0) = 0.16000000000000003
EVAL 5 (0.44999999999999996, 0.5) = 0.07249999999999997
EVAL 6 (0.19999999999999996, 0.75) = 0.12249999999999998
EVAL 7 (0.19999999999999996, 0.25) = 0.022500000000000006
EVAL 8 (0.32499999999999996, 0.5) = 0.02562499999999998
EVAL 9 (0.19999999999999996, 0.625) = 0.05062499999999999
EVAL 10 (0.07499999999999996, 0.5) = 0.02562500000000001
EVAL 11 (0.19999999999999996, 0.375) = 6.250000000000011E-4
EVAL 12 (0.32499999999999996, 0.25) = 0.03812499999999999
EVAL 13 (0.19999999999999996, 0.4375) = 0.0014062499999999984
EVAL 14 (0.13749999999999996, 0.4375) = 0.005312500000000006
EVAL 15 (0.19999999999999996, 0.3125) = 0.007656250000000004
EVAL 16 (0.26249999999999996, 0.3125) = 0.011562499999999996
EVAL 17 (0.19999999999999996, 0.40625) = 3.906249999999972E-5
EVAL 18 (0.16874999999999996, 0.40625) = 0.0010156250000000033
EVAL 19 (0.23124999999999996, 0.40625) = 0.0010156249999999963
EVAL 20 (0.19999999999999996, 0.390625) = 8.789062500000042E-5
EVAL 21 (0.18437499999999996, 0.40625) = 2.8320312500000144E-4
EVAL 22 (0.19999999999999996, 0.421875) = 4.78515624999999E-4
EVAL 23 (0.21562499999999996, 0.40625) = 2.83203124999998E-4
EVAL 24 (0.19999999999999996, 0.3984375) = 2.4414062500000695E-6
EVAL 25 (0.19218749999999996, 0.40625) = 1.0009765625000059E-4
EVAL 26 (0.20781249999999996, 0.390625) = 1.4892578124999954E-4
RESULT (0.19999999999999996, 0.3984375) = 2.4414062500000695E-6 steps=10 evaluations=26)";

// MDS quadratic (0.3) in x initial=(0.5, 0.5)
constexpr std::string_view kTiesInY =
    R"(STEP 1 (0.5, 0.5) 0.04000000000000001 -> (0.5, 0.5) 0.04000000000000001 step=0.25
STEP 2 (0.5, 0.5) 0.04000000000000001 -> (0.25, 0.5) 0.0024999999999999988 step=0.25
STEP 3 (0.25, 0.5) 0.0024999999999999988 -> (0.25, 0.5) 0.0024999999999999988 step=0.125
STEP 4 (0.25, 0.5) 0.0024999999999999988 -> (0.25, 0.5) 0.0024999999999999988 step=0.0625
STEP 5 (0.3125, 0.5) 1.5625000000000027E-4 -> (0.3125, 0.5) 1.5625000000000027E-4 step=0.03125
STEP 6 (0.3125, 0.5) 1.5625000000000027E-4 -> (0.3125, 0.5) 1.5625000000000027E-4 step=0.015625
STEP 7 (0.296875, 0.5) 9.76562499999993E-6 -> (0.296875, 0.5) 9.76562499999993E-6 step=0.0078125
STEP 8 (0.296875, 0.5) 9.76562499999993E-6 -> (0.296875, 0.5) 9.76562499999993E-6 step=0.00390625
EVAL 1 (0.5, 0.5) = 0.04000000000000001
EVAL 2 (1.0, 0.5) = 0.48999999999999994
EVAL 3 (0.5, 1.0) = 0.04000000000000001
EVAL 4 (0.5, 0.0) = 0.04000000000000001
EVAL 5 (0.0, 0.5) = 0.09
EVAL 6 (0.5, 0.75) = 0.04000000000000001
EVAL 7 (0.75, 0.5) = 0.2025
EVAL 8 (0.5, 0.25) = 0.04000000000000001
EVAL 9 (0.25, 0.5) = 0.0024999999999999988
EVAL 10 (0.0, 0.75) = 0.09
EVAL 11 (0.375, 0.5) = 0.0056250000000000015
EVAL 12 (0.375, 0.375) = 0.0056250000000000015
EVAL 13 (0.125, 0.5) = 0.030624999999999996
EVAL 14 (0.125, 0.625) = 0.030624999999999996
EVAL 15 (0.3125, 0.5) = 1.5625000000000027E-4
EVAL 16 (0.3125, 0.4375) = 1.5625000000000027E-4
EVAL 17 (0.3125, 0.5625) = 1.5625000000000027E-4
EVAL 18 (0.3125, 0.46875) = 1.5625000000000027E-4
EVAL 19 (0.28125, 0.5) = 3.515624999999996E-4
EVAL 20 (0.3125, 0.53125) = 1.5625000000000027E-4
EVAL 21 (0.34375, 0.5) = 0.001914062500000001
EVAL 22 (0.3125, 0.484375) = 1.5625000000000027E-4
EVAL 23 (0.296875, 0.5) = 9.76562499999993E-6
EVAL 24 (0.28125, 0.515625) = 3.515624999999996E-4
EVAL 25 (0.3046875, 0.5) = 2.1972656250000104E-5
EVAL 26 (0.3046875, 0.4921875) = 2.1972656250000104E-5
EVAL 27 (0.2890625, 0.5) = 1.1962890624999975E-4
EVAL 28 (0.2890625, 0.5078125) = 1.1962890624999975E-4
RESULT (0.296875, 0.5) = 9.76562499999993E-6 steps=8 evaluations=28)";

// MDS signed zeros initial=(0.5, 0.5)
constexpr std::string_view kSignedZeros = R"(STEP 1 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.25
STEP 2 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.125
STEP 3 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.0625
STEP 4 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.03125
STEP 5 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.015625
STEP 6 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.0078125
STEP 7 (0.5, 0.5) -0.0 -> (0.5, 0.5) -0.0 step=0.00390625
EVAL 1 (0.5, 0.5) = -0.0
EVAL 2 (1.0, 0.5) = 0.0
EVAL 3 (0.5, 1.0) = -0.0
EVAL 4 (0.5, 0.0) = -0.0
EVAL 5 (0.0, 0.5) = -0.0
EVAL 6 (0.5, 0.75) = -0.0
EVAL 7 (0.75, 0.5) = 0.0
EVAL 8 (0.5, 0.25) = -0.0
EVAL 9 (0.25, 0.5) = -0.0
EVAL 10 (0.5, 0.625) = -0.0
EVAL 11 (0.625, 0.5) = 0.0
EVAL 12 (0.5, 0.375) = -0.0
EVAL 13 (0.375, 0.5) = -0.0
EVAL 14 (0.5, 0.5625) = -0.0
EVAL 15 (0.5625, 0.5) = -0.0
EVAL 16 (0.5, 0.4375) = -0.0
EVAL 17 (0.4375, 0.5) = -0.0
EVAL 18 (0.5, 0.53125) = -0.0
EVAL 19 (0.53125, 0.5) = -0.0
EVAL 20 (0.5, 0.46875) = -0.0
EVAL 21 (0.46875, 0.5) = -0.0
EVAL 22 (0.5, 0.515625) = -0.0
EVAL 23 (0.515625, 0.5) = -0.0
EVAL 24 (0.5, 0.484375) = -0.0
EVAL 25 (0.484375, 0.5) = -0.0
EVAL 26 (0.5, 0.5078125) = -0.0
EVAL 27 (0.5078125, 0.5) = -0.0
EVAL 28 (0.5, 0.4921875) = -0.0
EVAL 29 (0.4921875, 0.5) = -0.0
RESULT (0.5, 0.5) = -0.0 steps=7 evaluations=29)";

// MDS NaN above x 0.75, quadratic (0.2, 0.4) initial=(0.5, 0.5)
constexpr std::string_view kNaNAboveX075 =
    R"(STEP 1 (0.5, 0.5) 0.09999999999999999 -> (0.0, 0.5) 0.05 step=0.5
STEP 2 (0.0, 0.5) 0.05 -> (0.0, 0.5) 0.05 step=0.25
STEP 3 (0.25, 0.5) 0.012499999999999994 -> (0.25, 0.5) 0.012499999999999994 step=0.125
STEP 4 (0.25, 0.375) 0.0031249999999999997 -> (0.25, 0.375) 0.0031249999999999997 step=0.0625
STEP 5 (0.1875, 0.4375) 0.0015624999999999988 -> (0.1875, 0.4375) 0.0015624999999999988 step=0.03125
STEP 6 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.015625
STEP 7 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.0078125
STEP 8 (0.2109375, 0.4140625) 3.173828124999991E-4 -> (0.203125, 0.4140625) 2.075195312499993E-4 step=0.0078125
STEP 9 (0.203125, 0.4140625) 2.075195312499993E-4 -> (0.203125, 0.40625) 4.882812499999965E-5 step=0.0078125
STEP 10 (0.203125, 0.40625) 4.882812499999965E-5 -> (0.203125, 0.3984375) 1.220703125E-5 step=0.0078125
STEP 11 (0.203125, 0.3984375) 1.220703125E-5 -> (0.203125, 0.3984375) 1.220703125E-5 step=0.00390625
EVAL 1 (0.5, 0.5) = 0.09999999999999999
EVAL 2 (1.0, 0.5) = NaN
EVAL 3 (0.5, 1.0) = 0.44999999999999996
EVAL 4 (0.5, 0.0) = 0.25
EVAL 5 (0.0, 0.5) = 0.05
EVAL 6 (0.25, 0.5) = 0.012499999999999994
EVAL 7 (0.25, 0.25) = 0.025000000000000005
EVAL 8 (0.25, 0.75) = 0.12499999999999999
EVAL 9 (0.25, 0.375) = 0.0031249999999999997
EVAL 10 (0.125, 0.5) = 0.015624999999999997
EVAL 11 (0.375, 0.25) = 0.053125000000000006
EVAL 12 (0.25, 0.4375) = 0.0039062499999999974
EVAL 13 (0.1875, 0.4375) = 0.0015624999999999988
EVAL 14 (0.125, 0.4375) = 0.00703125
EVAL 15 (0.21875, 0.40625) = 3.906249999999993E-4
EVAL 16 (0.21875, 0.4375) = 0.001757812499999998
EVAL 17 (0.21875, 0.375) = 9.765625000000007E-4
EVAL 18 (0.203125, 0.421875) = 4.8828124999999897E-4
EVAL 19 (0.21875, 0.421875) = 8.300781249999986E-4
EVAL 20 (0.234375, 0.390625) = 0.0012695312499999998
EVAL 21 (0.21875, 0.390625) = 4.39453125E-4
EVAL 22 (0.2109375, 0.4140625) = 3.173828124999991E-4
EVAL 23 (0.21875, 0.4140625) = 5.493164062499989E-4
EVAL 24 (0.203125, 0.4140625) = 2.075195312499993E-4
EVAL 25 (0.1953125, 0.4140625) = 2.1972656249999946E-4
EVAL 26 (0.203125, 0.40625) = 4.882812499999965E-5
EVAL 27 (0.203125, 0.3984375) = 1.220703125E-5
EVAL 28 (0.2109375, 0.3984375) = 1.2207031249999982E-4
EVAL 29 (0.203125, 0.390625) = 9.765625000000034E-5
EVAL 30 (0.1953125, 0.3984375) = 2.4414062500000174E-5
RESULT (0.203125, 0.3984375) = 1.220703125E-5 steps=11 evaluations=30)";

// MDS NaN initial=(0.5, 0.5)
constexpr std::string_view kNaNEverywhere = R"(STEP 1 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.25
STEP 2 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.125
STEP 3 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.0625
STEP 4 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.03125
STEP 5 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.015625
STEP 6 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.0078125
STEP 7 (0.5, 0.5) NaN -> (0.5, 0.5) NaN step=0.00390625
EVAL 1 (0.5, 0.5) = NaN
EVAL 2 (1.0, 0.5) = NaN
EVAL 3 (0.5, 1.0) = NaN
EVAL 4 (0.0, 0.5) = NaN
EVAL 5 (0.5, 0.0) = NaN
EVAL 6 (0.75, 0.5) = NaN
EVAL 7 (0.5, 0.75) = NaN
EVAL 8 (0.25, 0.5) = NaN
EVAL 9 (0.5, 0.25) = NaN
EVAL 10 (0.625, 0.5) = NaN
EVAL 11 (0.5, 0.625) = NaN
EVAL 12 (0.375, 0.5) = NaN
EVAL 13 (0.5, 0.375) = NaN
EVAL 14 (0.5625, 0.5) = NaN
EVAL 15 (0.5, 0.5625) = NaN
EVAL 16 (0.4375, 0.5) = NaN
EVAL 17 (0.5, 0.4375) = NaN
EVAL 18 (0.53125, 0.5) = NaN
EVAL 19 (0.5, 0.53125) = NaN
EVAL 20 (0.46875, 0.5) = NaN
EVAL 21 (0.5, 0.46875) = NaN
EVAL 22 (0.515625, 0.5) = NaN
EVAL 23 (0.5, 0.515625) = NaN
EVAL 24 (0.484375, 0.5) = NaN
EVAL 25 (0.5, 0.484375) = NaN
EVAL 26 (0.5078125, 0.5) = NaN
EVAL 27 (0.5, 0.5078125) = NaN
EVAL 28 (0.4921875, 0.5) = NaN
EVAL 29 (0.5, 0.4921875) = NaN
RESULT (0.5, 0.5) = NaN steps=7 evaluations=29)";

// MDS quadratic (0.2, 0.4) interrupted at evaluation 1 initial=(0.5, 0.5)
constexpr std::string_view kInterruptedAtEvaluation1 =
    R"(THROWS IllegalStateException: Point[0.5, 0.5] is not in function cache. optimum=(0.5, 0.5) steps=0 evaluations=0)";

// MDS quadratic (0.2, 0.4) interrupted at evaluation 5 initial=(0.5, 0.5)
constexpr std::string_view kInterruptedAtEvaluation5 = R"(EVAL 1 (0.5, 0.5) = 0.09999999999999999
EVAL 2 (1.0, 0.5) = 0.6500000000000001
EVAL 3 (0.5, 1.0) = 0.44999999999999996
EVAL 4 (0.5, 0.0) = 0.25
RESULT (0.5, 0.5) = 0.09999999999999999 steps=0 evaluations=4)";

// MDS quadratic (0.2, 0.4) failing at evaluation 4 initial=(0.5, 0.5)
constexpr std::string_view kFailingAtEvaluation4 = R"(EVAL 1 (0.5, 0.5) = 0.09999999999999999
EVAL 2 (1.0, 0.5) = 0.6500000000000001
EVAL 3 (0.5, 1.0) = 0.44999999999999996
THROWS OptimizationException: probe failure at evaluation 4 optimum=(0.5, 0.5) steps=0 evaluations=3)";

// MDS harness quadratic (0.2, 0.4) initial=(0.5, 0.5)
constexpr std::string_view kHarness =
    R"(STEP 1 (0.5, 0.5) 0.09999999999999999 -> (0.0, 0.5) 0.05 step=0.5
STEP 2 (0.0, 0.5) 0.05 -> (0.0, 0.5) 0.05 step=0.25
STEP 3 (0.25, 0.5) 0.012499999999999994 -> (0.25, 0.5) 0.012499999999999994 step=0.125
STEP 4 (0.25, 0.375) 0.0031249999999999997 -> (0.25, 0.375) 0.0031249999999999997 step=0.0625
STEP 5 (0.1875, 0.4375) 0.0015624999999999988 -> (0.1875, 0.4375) 0.0015624999999999988 step=0.03125
STEP 6 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.015625
STEP 7 (0.21875, 0.40625) 3.906249999999993E-4 -> (0.21875, 0.40625) 3.906249999999993E-4 step=0.0078125
STEP 8 (0.2109375, 0.4140625) 3.173828124999991E-4 -> (0.203125, 0.4140625) 2.075195312499993E-4 step=0.0078125
STEP 9 (0.203125, 0.4140625) 2.075195312499993E-4 -> (0.203125, 0.40625) 4.882812499999965E-5 step=0.0078125
EVAL 1 (0.5, 0.5) = 0.09999999999999999
EVAL 2 (1.0, 0.5) = 0.6500000000000001
EVAL 3 (0.5, 1.0) = 0.44999999999999996
EVAL 4 (0.5, 0.0) = 0.25
EVAL 5 (0.0, 0.5) = 0.05
EVAL 6 (0.25, 0.5) = 0.012499999999999994
EVAL 7 (0.25, 0.25) = 0.025000000000000005
EVAL 8 (0.25, 0.75) = 0.12499999999999999
EVAL 9 (0.25, 0.375) = 0.0031249999999999997
EVAL 10 (0.125, 0.5) = 0.015624999999999997
EVAL 11 (0.375, 0.25) = 0.053125000000000006
EVAL 12 (0.25, 0.4375) = 0.0039062499999999974
EVAL 13 (0.1875, 0.4375) = 0.0015624999999999988
EVAL 14 (0.125, 0.4375) = 0.00703125
EVAL 15 (0.21875, 0.40625) = 3.906249999999993E-4
EVAL 16 (0.21875, 0.4375) = 0.001757812499999998
EVAL 17 (0.21875, 0.375) = 9.765625000000007E-4
EVAL 18 (0.203125, 0.421875) = 4.8828124999999897E-4
EVAL 19 (0.21875, 0.421875) = 8.300781249999986E-4
EVAL 20 (0.234375, 0.390625) = 0.0012695312499999998
EVAL 21 (0.21875, 0.390625) = 4.39453125E-4
EVAL 22 (0.2109375, 0.4140625) = 3.173828124999991E-4
EVAL 23 (0.21875, 0.4140625) = 5.493164062499989E-4
EVAL 24 (0.203125, 0.4140625) = 2.075195312499993E-4
EVAL 25 (0.1953125, 0.4140625) = 2.1972656249999946E-4
EVAL 26 (0.203125, 0.40625) = 4.882812499999965E-5
RESULT (0.203125, 0.40625) = 4.882812499999965E-5 steps=9 evaluations=26)";

/// The optimum of the two-dimensional quadratic, (0.2, 0.4).
[[nodiscard]] OptimizationPoint optimum2D()
{
    return OptimizationPoint{0.2, 0.4};
}

/// The start of the two-dimensional searches, (0.5, 0.5).
[[nodiscard]] OptimizationPoint half2D()
{
    return OptimizationPoint{0.5, 0.5};
}

/// The probe's run of @p function from @p initial, compared with @p transcript.
[[nodiscard]] testing::AssertionResult followsTheTranscript(std::string_view             transcript,
                                                            const OptimizationPoint&     initial,
                                                            CallableOptimizationFunction function)
{
    MultidirectionalSearchOptimizer optimizer;
    const OptimizerPathRecord       actual = runOptimizerPath(optimizer, initial, function);
    if (optimizer.status() != FunctionOptimizer::Status::FINISHED)
    {
        return testing::AssertionFailure() << "the search did not finish";
    }
    return sameOptimizerPath(parseOptimizerPath(transcript), actual);
}

/// Starts a multidirectional search of the quadratic with its minimum at (0.2, 0.4) from
/// (0.5, 0.5) and supplies the values of the first @p supplied needed points (the probe's function
/// throws at the next call).
void startQuadratic0204(MultidirectionalSearchOptimizer& optimizer,
                        RecordingOptimizationController& controller, int supplied)
{
    optimizer.start(half2D());
    while (optimizer.advance(controller) == FunctionOptimizer::Status::WAITING)
    {
        for (const OptimizationPoint& point : optimizer.neededPoints())
        {
            if (supplied == 0)
            {
                return;
            }
            optimizer.supplyValue(point, point.sub(optimum2D()).length2());
            --supplied;
        }
    }
}

/// TestFunctionOptimizerLoop's controller: on until within kHarnessPrecision of the optimum.
[[nodiscard]] bool harnessGoesOn(const OptimizationStepData& step)
{
    return step.newPoint.sub(optimum2D()).length() >= kHarnessPrecision;
}

}  // namespace

TEST(MultidirectionalSearchOptimizer, FollowsOpenRocketsPathInOneDimension)
{
    EXPECT_TRUE(
        followsTheTranscript(kQuadratic1D, OptimizationPoint{0.5},
                             CallableOptimizationFunction::quadratic(OptimizationPoint{0.3})));
}

TEST(MultidirectionalSearchOptimizer, FollowsOpenRocketsPathInTwoDimensions)
{
    MultidirectionalSearchOptimizer optimizer;
    CallableOptimizationFunction    function = CallableOptimizationFunction::quadratic(optimum2D());
    const OptimizerPathRecord       actual   = runOptimizerPath(optimizer, half2D(), function);

    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kQuadratic2D), actual));
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::FINISHED);
    EXPECT_EQ(optimizer.stepCount(), 11);
    EXPECT_EQ(function.calls(), 30U);
    EXPECT_EQ(optimizer.step(), 0.00390625);
}

// The points the last halving queued: OpenRocket's executor thread evaluates them after the
// optimization ended (its "AFTER-END" evaluations, 32 in all for this search where the search
// waited for 30); QtRocket never does.
TEST(MultidirectionalSearchOptimizer, NeverEvaluatesThePointsQueuedByTheLastHalving)
{
    MultidirectionalSearchOptimizer optimizer;
    CallableOptimizationFunction    function = CallableOptimizationFunction::quadratic(optimum2D());
    static_cast<void>(runOptimizerPath(optimizer, half2D(), function));

    const std::vector<OptimizationPoint> queued = optimizer.cache().queuedPoints();
    ASSERT_EQ(queued.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.203125, 0.40234375}, queued[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.20703125, 0.3984375}, queued[1]));
}

TEST(MultidirectionalSearchOptimizer, FollowsOpenRocketsPathInThreeDimensions)
{
    EXPECT_TRUE(followsTheTranscript(
        kQuadratic3D, OptimizationPoint::filled(3, 0.5),
        CallableOptimizationFunction::quadratic(OptimizationPoint{0.2, 0.3, 0.85})));
}

// Kept from OpenRocket: every reflection from (1.0, 0.5) leaves the unit cube, so the search
// cannot reach the optimum in the corner (1.0, 0.0).
TEST(MultidirectionalSearchOptimizer, CannotSlideAlongABound)
{
    EXPECT_TRUE(followsTheTranscript(
        kCorner, half2D(), CallableOptimizationFunction::quadratic(OptimizationPoint{1.0, 0.0})));
}

// A modifier's current value outside its range: the initial point is outside the unit cube,
// never evaluated, and reads Double.MAX_VALUE.
TEST(MultidirectionalSearchOptimizer, StartsOutsideTheUnitCube)
{
    EXPECT_TRUE(followsTheTranscript(kInitialOutside, OptimizationPoint{1.2, 0.5},
                                     CallableOptimizationFunction::quadratic(optimum2D())));
}

// Equal values keep their order in the simplex (Java's stable sort).
TEST(MultidirectionalSearchOptimizer, KeepsTheOrderOfEqualValues)
{
    EXPECT_TRUE(followsTheTranscript(
        kTiesInY, half2D(),
        CallableOptimizationFunction::ofValues([](const OptimizationPoint& point) {
            const double d = point.get(0) - 0.3;
            return d * d;
        })));
}

// Java's Double.compare() sorts -0.0 before 0.0; a comparison with < would keep their order, and
// the evaluations would come in another order.
TEST(MultidirectionalSearchOptimizer, SortsMinusZeroBeforeZero)
{
    EXPECT_TRUE(followsTheTranscript(
        kSignedZeros, half2D(),
        CallableOptimizationFunction::ofValues(
            [](const OptimizationPoint& point) { return 0.0 * (point.get(0) - 0.6); })));
}

// Java's Double.compare() sorts NaN after everything, Double.MAX_VALUE included.
TEST(MultidirectionalSearchOptimizer, SortsNaNLast)
{
    EXPECT_TRUE(followsTheTranscript(
        kNaNAboveX075, half2D(),
        CallableOptimizationFunction::ofValues([](const OptimizationPoint& point) {
            return point.get(0) > 0.75 ? kNaN : point.sub(optimum2D()).length2();
        })));
}

// No reflection is ever below NaN: the search halves its step seven times and ends.
TEST(MultidirectionalSearchOptimizer, EndsAfterTheSeventhHalvingWhenEveryValueIsNaN)
{
    EXPECT_TRUE(followsTheTranscript(
        kNaNEverywhere, half2D(),
        CallableOptimizationFunction::ofValues([](const OptimizationPoint&) { return kNaN; })));
}

// OpenRocket bug 161: a stop before the first evaluation. Java's search then logs the value at the
// first point of its simplex, never evaluated, and throws an IllegalStateException; QtRocket's
// just ends.
TEST(MultidirectionalSearchOptimizer, StopsBeforeAnyEvaluationWithoutReadingAValue)
{
    const OptimizerPathRecord expected = parseOptimizerPath(kInterruptedAtEvaluation1);
    ASSERT_EQ(expected.thrown, "IllegalStateException: Point[0.5, 0.5] is not in function cache.");

    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    startQuadratic0204(optimizer, controller, 0);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    EXPECT_NO_THROW(optimizer.stop());

    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::STOPPED);
    EXPECT_TRUE(sameOptimizerPath(expected, recordOf(controller, optimizer)));
    EXPECT_EQ(optimizer.optimumValue(), std::nullopt);
}

// A stop while the search waits for its first reflections, one evaluated: as Java, it ends at the
// first point of the sorted simplex with its value, without a step.
TEST(MultidirectionalSearchOptimizer, StopsWhileWaitingForTheReflections)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    startQuadratic0204(optimizer, controller, 4);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    optimizer.stop();

    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::STOPPED);
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kInterruptedAtEvaluation5),
                                  recordOf(controller, optimizer)));
}

TEST(MultidirectionalSearchOptimizer, FailsWithTheFunctionsError)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    startQuadratic0204(optimizer, controller, 3);
    ASSERT_EQ(optimizer.status(), FunctionOptimizer::Status::WAITING);
    optimizer.fail(
        QtRocket::fail(QtRocket::ErrorCode::UNKNOWN, "probe failure at evaluation 4").error());

    const OptimizerPathRecord expected = parseOptimizerPath(kFailingAtEvaluation4);
    const OptimizerPathRecord actual   = recordOf(controller, optimizer);
    EXPECT_EQ(optimizer.status(), FunctionOptimizer::Status::FAILED);
    EXPECT_TRUE(sameOptimizerPath(expected, actual));
    EXPECT_EQ(expected.thrown, "OptimizationException: " + actual.thrown);
}

// The first wait is for the simplex (its first point and the points half a step along each axis),
// in that order; the second for the reflections through the best of them.
TEST(MultidirectionalSearchOptimizer, NeedsTheSimplexThenTheReflections)
{
    MultidirectionalSearchOptimizer optimizer;
    RecordingOptimizationController controller;
    startQuadratic0204(optimizer, controller, 0);
    const std::vector<OptimizationPoint> simplex = optimizer.neededPoints();
    ASSERT_EQ(simplex.size(), 3U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.5, 0.5}, simplex[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{1.0, 0.5}, simplex[1]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.5, 1.0}, simplex[2]));
    for (const OptimizationPoint& point : simplex)
    {
        optimizer.supplyValue(point, point.sub(optimum2D()).length2());
    }

    ASSERT_EQ(optimizer.advance(controller), FunctionOptimizer::Status::WAITING);
    const std::vector<OptimizationPoint> reflection = optimizer.neededPoints();
    ASSERT_EQ(reflection.size(), 2U);
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.5, 0.0}, reflection[0]));
    EXPECT_TRUE(sameOptimizationPoint(OptimizationPoint{0.0, 0.5}, reflection[1]));
    EXPECT_EQ(optimizer.stepCount(), 0);
}

// Port of FunctionOptimizerLoopTest.goMethodTakesStepsTowardsOptimum, as behaviour: Java's test
// drives the developer harness TestFunctionOptimizerLoop.go() (the squared distance from
// (0.2, 0.4), a controller that goes on until the new point is within 0.01 of it, the start at
// (0.5, 0.5)) with a stub optimizer; here the harness's arrangement drives the multidirectional
// search, which ends within 0.01 of the optimum in at most 50 steps (the maxSteps Java's test
// passes and its go() ignores), with at least as many evaluations as steps. The path itself is
// the probe's.
TEST(MultidirectionalSearchOptimizer, TakesStepsTowardsTheOptimum)
{
    MultidirectionalSearchOptimizer optimizer;
    CallableOptimizationFunction    function = CallableOptimizationFunction::quadratic(optimum2D());
    RecordingOptimizationController controller(harnessGoesOn);
    const OptimizerPathRecord actual = runOptimizerPath(optimizer, half2D(), function, controller);

    const OptimizationPoint resultingOptimum =
        optimizer.optimumPoint().value_or(OptimizationPoint{kNaN, kNaN});
    EXPECT_LT(resultingOptimum.sub(optimum2D()).length(), kHarnessPrecision);
    EXPECT_GT(optimizer.stepCount(), 0);
    EXPECT_LE(optimizer.stepCount(), 50);
    EXPECT_GE(function.calls(), static_cast<std::size_t>(optimizer.stepCount()));
    EXPECT_TRUE(sameOptimizerPath(parseOptimizerPath(kHarness), actual));
}
