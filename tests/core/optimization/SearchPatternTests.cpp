#include "QtRocket/optimization/SearchPattern.h"

#include <cmath>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/optimization/OptimizationPoint.h"
#include "QtRocket/util/BugError.h"
#include "optimization/OptimizerPathTranscript.h"

namespace
{

namespace SearchPattern = QtRocket::SearchPattern;
using QtRocket::OptimizationPoint;
using QtRocket::Test::sameOptimizationPoint;

/// TestSearchPattern's tolerance.
constexpr double kTolerance = 0.000000001;

/// TestSearchPattern.testRegularSimplex's checks of one dimension: @p dim points, every pair's dot
/// product 0.5, every coordinate non-negative, every length 1.
[[nodiscard]] testing::AssertionResult isRegularSimplex(std::size_t dim)
{
    const std::vector<OptimizationPoint> points = SearchPattern::regularSimplex(dim);
    if (points.size() != dim)
    {
        return testing::AssertionFailure() << dim << " dimensions: " << points.size() << " points";
    }
    for (std::size_t i = 0; i < dim; ++i)
    {
        // Test dot product
        for (std::size_t j = i + 1; j < dim; ++j)
        {
            double dot = 0;
            for (std::size_t k = 0; k < dim; ++k)
            {
                dot += points[i].get(k) * points[j].get(k);
            }
            if (std::abs(dot - 0.5) > kTolerance)
            {
                return testing::AssertionFailure()
                       << dim << " dimensions: dot product " << dot << " of " << i << " and " << j;
            }
        }
        // Test positive coordinates
        for (std::size_t j = 0; j < dim; ++j)
        {
            if (!(points[i].get(j) >= 0))
            {
                return testing::AssertionFailure()
                       << dim << " dimensions: " << points[i].toString();
            }
        }
        // Test length
        if (std::abs(points[i].length() - 1.0) > kTolerance)
        {
            return testing::AssertionFailure()
                   << dim << " dimensions: length " << points[i].length() << " of " << i;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether @p actual has exactly @p expected's points.
[[nodiscard]] testing::AssertionResult samePoints(const std::vector<OptimizationPoint>& expected,
                                                  const std::vector<OptimizationPoint>& actual)
{
    if (expected.size() != actual.size())
    {
        return testing::AssertionFailure()
               << actual.size() << " points, expected " << expected.size();
    }
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        testing::AssertionResult same = sameOptimizationPoint(expected[i], actual[i]);
        if (!same)
        {
            return same << " (point " << i << ")";
        }
    }
    return testing::AssertionSuccess();
}

}  // namespace

// Port of TestSearchPattern.testRegularSimplex.
TEST(SearchPattern, RegularSimplex)
{
    for (std::size_t dim = 1; dim < 20; ++dim)
    {
        EXPECT_TRUE(isRegularSimplex(dim));
    }
}

// What the probe optimizer-paths (tools/openrocket-probes) printed (its SIMPLEX lines), bit for
// bit: + - * / and sqrt round alike on every platform.
TEST(SearchPattern, RegularSimplexIsJavas)
{
    EXPECT_TRUE(samePoints({OptimizationPoint{1.0}}, SearchPattern::regularSimplex(1)));
    EXPECT_TRUE(
        samePoints({OptimizationPoint{0.8660254037844388, 0.5}, OptimizationPoint{0.0, 1.0}},
                   SearchPattern::regularSimplex(2)));
    EXPECT_TRUE(
        samePoints({OptimizationPoint{0.8164965809277259, 0.28867513459481287, 0.49999999999999994},
                    OptimizationPoint{0.0, 0.8660254037844385, 0.49999999999999994},
                    OptimizationPoint{0.0, 0.0, 0.9999999999999999}},
                   SearchPattern::regularSimplex(3)));
    EXPECT_TRUE(samePoints(
        {OptimizationPoint{0.7905694150420949, 0.2041241452319315, 0.2886751345948128, 0.5},
         OptimizationPoint{0.0, 0.816496580927726, 0.2886751345948128, 0.5},
         OptimizationPoint{0.0, 0.0, 0.8660254037844387, 0.5},
         OptimizationPoint{0.0, 0.0, 0.0, 1.0}},
        SearchPattern::regularSimplex(4)));
}

// Java: IllegalArgumentException "Illegal dimensionality 0".
TEST(SearchPattern, RegularSimplexNeedsADimension)
{
    EXPECT_THROW(static_cast<void>(SearchPattern::regularSimplex(0)), QtRocket::BugError);
}

// The probe's SQUARE lines.
TEST(SearchPattern, SquareIsTheUnitVectors)
{
    EXPECT_TRUE(samePoints({OptimizationPoint{1.0}}, SearchPattern::square(1)));
    EXPECT_TRUE(samePoints({OptimizationPoint{1.0, 0.0}, OptimizationPoint{0.0, 1.0}},
                           SearchPattern::square(2)));
    EXPECT_TRUE(samePoints({OptimizationPoint{1.0, 0.0, 0.0}, OptimizationPoint{0.0, 1.0, 0.0},
                            OptimizationPoint{0.0, 0.0, 1.0}},
                           SearchPattern::square(3)));
    EXPECT_TRUE(SearchPattern::square(0).empty());
}
