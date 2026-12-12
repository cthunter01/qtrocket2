// MonteCarloDistribution, the distributions of the landing-dispersion sampler. No JUnit test
// exists for the enum: its sample() is OpenRocket's formula (core simulation/montecarlo/
// MonteCarloDistribution.java:30-41) on QtRocket's own generator (the user's decision U-M7-2 of
// 2026-12-10), so these tests compare each draw with the formula on a generator of the same
// seed; MonteCarloSamplerTests compares whole samplers with Java's own sample() fed the same
// generator (tools/openrocket-probes/monte-carlo-sampler).

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/GaussianRandom.h"
#include "QtRocket/util/Strings.h"

namespace
{

using QtRocket::GaussianRandom;
using QtRocket::kAllMonteCarloDistributions;
using QtRocket::kAllMonteCarloParameters;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloParameter;

/// The bits of @p value.
[[nodiscard]] std::uint64_t bitsOfVariation(double value)
{
    return std::bit_cast<std::uint64_t>(value);
}

/// Whether @p first and @p second draw the same next 64 bits (their states are the same).
[[nodiscard]] bool sameState(GaussianRandom first, GaussianRandom second)
{
    return first.nextBits() == second.nextBits();
}

/// The value the formula of @p distribution makes of @p reference's next draws with @p spread,
/// written out as Java writes it.
[[nodiscard]] double javasFormula(MonteCarloDistribution distribution, GaussianRandom& reference,
                                  double spread)
{
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            return reference.nextGaussian() * spread;
        case MonteCarloDistribution::UNIFORM:
        {
            const double centered = (2 * reference.nextDouble()) - 1;
            return centered * spread;
        }
        case MonteCarloDistribution::LOG_NORMAL:
            return GaussianRandom::strictExpm1(reference.nextGaussian() * spread);
    }
    return 0;
}

/// Whether ten draws of @p distribution with @p spread from a generator of the seed 7 are, bit
/// for bit, Java's formula on another generator of that seed, each within @p lowest and
/// @p highest.
[[nodiscard]] testing::AssertionResult drawsAreJavasFormula(MonteCarloDistribution distribution,
                                                            double spread, double lowest,
                                                            double highest)
{
    GaussianRandom random(7);
    GaussianRandom reference(7);
    for (int i = 0; i < 10; ++i)
    {
        const double variation = QtRocket::sample(distribution, random, spread);
        const double expected  = javasFormula(distribution, reference, spread);
        if (bitsOfVariation(variation) != bitsOfVariation(expected))
        {
            return testing::AssertionFailure()
                   << "draw " << i << ": " << variation << " instead of " << expected;
        }
        if (variation < lowest || variation > highest)
        {
            return testing::AssertionFailure() << "draw " << i << ": " << variation << " outside ["
                                               << lowest << ", " << highest << "]";
        }
    }
    return testing::AssertionSuccess();
}

/// Whether sample() of @p distribution with the spread @p spread gives +0 and leaves the
/// generator as it was.
[[nodiscard]] testing::AssertionResult drawsNothing(MonteCarloDistribution distribution,
                                                    double                 spread)
{
    GaussianRandom random(11);
    const double   variation = QtRocket::sample(distribution, random, spread);
    if (bitsOfVariation(variation) != 0)
    {
        return testing::AssertionFailure() << variation << " instead of +0";
    }
    if (!sameState(random, GaussianRandom(11)))
    {
        return testing::AssertionFailure() << "the generator drew";
    }
    return testing::AssertionSuccess();
}

/// The names of the parameters @p distribution is available for, in the parameters' order.
[[nodiscard]] std::vector<std::string> availableFor(MonteCarloDistribution distribution)
{
    std::vector<std::string> names;
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        if (QtRocket::isDistributionAvailable(distribution, parameter))
        {
            names.emplace_back(QtRocket::monteCarloParameterName(parameter));
        }
    }
    return names;
}

/// Whether orkName() of every distribution is Strings::toOrkEnumName() of its name.
[[nodiscard]] bool orkNamesAreTheOrkSpellingsOfTheNames()
{
    return std::ranges::all_of(kAllMonteCarloDistributions,
                               [](MonteCarloDistribution distribution) {
                                   return QtRocket::orkName(distribution) ==
                                          QtRocket::Strings::toOrkEnumName(
                                              QtRocket::monteCarloDistributionName(distribution));
                               });
}

TEST(MonteCarloDistribution, TheThreeAreInJavasOrder)
{
    EXPECT_EQ(kAllMonteCarloDistributions.size(), 3U);
    EXPECT_EQ(QtRocket::monteCarloDistributionName(kAllMonteCarloDistributions[0]), "NORMAL");
    EXPECT_EQ(QtRocket::monteCarloDistributionName(kAllMonteCarloDistributions[1]), "UNIFORM");
    EXPECT_EQ(QtRocket::monteCarloDistributionName(kAllMonteCarloDistributions[2]), "LOG_NORMAL");
}

// OpenRocketSaver.enumToXMLName(): the name in lower case without '_' (the Monte Carlo scout's
// probe ork.txt, "SAVED").
TEST(MonteCarloDistribution, TheOrkNamesAreTheNamesInLowerCaseWithoutUnderscores)
{
    EXPECT_EQ(QtRocket::orkName(MonteCarloDistribution::NORMAL), "normal");
    EXPECT_EQ(QtRocket::orkName(MonteCarloDistribution::UNIFORM), "uniform");
    EXPECT_EQ(QtRocket::orkName(MonteCarloDistribution::LOG_NORMAL), "lognormal");
    EXPECT_TRUE(orkNamesAreTheOrkSpellingsOfTheNames());
}

TEST(MonteCarloDistribution, NormalIsAGaussianTimesTheSpread)
{
    EXPECT_TRUE(drawsAreJavasFormula(MonteCarloDistribution::NORMAL, 2.5, -20, 20));
}

TEST(MonteCarloDistribution, UniformIsTwiceADoubleLessOneTimesTheSpread)
{
    EXPECT_TRUE(drawsAreJavasFormula(MonteCarloDistribution::UNIFORM, 0.5, -0.5, 0.5));
}

// Java: Math.expm1(random.nextGaussian() * spread), "expm1 keeps the result above -1".
TEST(MonteCarloDistribution, LogNormalIsTheStrictExpm1OfAGaussianTimesTheSpread)
{
    EXPECT_TRUE(drawsAreJavasFormula(MonteCarloDistribution::LOG_NORMAL, 0.3, -0.999, 10));
}

// Java: if (spread == 0) return 0; before any draw. The generator is left as it was, and the
// result is +0 also for a spread of -0.
TEST(MonteCarloDistribution, ASpreadOfZeroGivesZeroWithoutDrawing)
{
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::NORMAL, 0.0));
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::UNIFORM, 0.0));
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::LOG_NORMAL, 0.0));
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::NORMAL, -0.0));
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::UNIFORM, -0.0));
    EXPECT_TRUE(drawsNothing(MonteCarloDistribution::LOG_NORMAL, -0.0));
}

// A NORMAL or LOG_NORMAL draw takes the second value of the polar method's pair at its next
// draw, as Java's nextGaussian() does: two draws take the generator where one nextGaussian()
// pair takes it.
TEST(MonteCarloDistribution, GaussianDrawsShareThePolarMethodsPairs)
{
    GaussianRandom random(3);
    GaussianRandom same(3);
    (void)QtRocket::sample(MonteCarloDistribution::NORMAL, random, 1.0);
    (void)QtRocket::sample(MonteCarloDistribution::LOG_NORMAL, random, 1.0);
    (void)same.nextGaussian();
    (void)same.nextGaussian();
    EXPECT_TRUE(sameState(random, same));
}

TEST(MonteCarloDistribution, OnlyLogNormalRequiresARelativeParameter)
{
    EXPECT_FALSE(QtRocket::requiresRelativeParameter(MonteCarloDistribution::NORMAL));
    EXPECT_FALSE(QtRocket::requiresRelativeParameter(MonteCarloDistribution::UNIFORM));
    EXPECT_TRUE(QtRocket::requiresRelativeParameter(MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(availableFor(MonteCarloDistribution::NORMAL).size(), 13U);
    EXPECT_EQ(availableFor(MonteCarloDistribution::UNIFORM).size(), 13U);
    EXPECT_EQ(availableFor(MonteCarloDistribution::LOG_NORMAL),
              (std::vector<std::string>{"AIR_DENSITY", "TOTAL_MASS", "AXIAL_DRAG", "NORMAL_FORCE",
                                        "THRUST", "RECOVERY_DRAG"}));
}

}  // namespace
