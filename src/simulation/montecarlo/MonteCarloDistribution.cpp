#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"

#include <string_view>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/GaussianRandom.h"

namespace QtRocket
{

double sample(MonteCarloDistribution distribution, GaussianRandom& random, double spread) noexcept
{
    if (spread == 0)
    {
        return 0.0;
    }
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            return random.nextGaussian() * spread;
        case MonteCarloDistribution::UNIFORM:
        {
            // (2 * random.nextDouble() - 1) * spread, the product apart (it is exact anyway).
            const double twice    = 2 * random.nextDouble();
            const double centered = twice - 1;
            return centered * spread;
        }
        case MonteCarloDistribution::LOG_NORMAL:
            // expm1 keeps the result above -1, so 1 + variation is always positive.
            return GaussianRandom::strictExpm1(random.nextGaussian() * spread);
    }
    return 0.0;  // not reached: the switch covers every distribution
}

bool requiresRelativeParameter(MonteCarloDistribution distribution) noexcept
{
    return distribution == MonteCarloDistribution::LOG_NORMAL;
}

bool isDistributionAvailable(MonteCarloDistribution distribution,
                             MonteCarloParameter    parameter) noexcept
{
    return !requiresRelativeParameter(distribution) || isRelative(parameter);
}

std::string_view monteCarloDistributionName(MonteCarloDistribution distribution) noexcept
{
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            return "NORMAL";
        case MonteCarloDistribution::UNIFORM:
            return "UNIFORM";
        case MonteCarloDistribution::LOG_NORMAL:
            return "LOG_NORMAL";
    }
    return "";  // not reached
}

std::string_view orkName(MonteCarloDistribution distribution) noexcept
{
    switch (distribution)
    {
        case MonteCarloDistribution::NORMAL:
            return "normal";
        case MonteCarloDistribution::UNIFORM:
            return "uniform";
        case MonteCarloDistribution::LOG_NORMAL:
            return "lognormal";
    }
    return "";  // not reached
}

}  // namespace QtRocket
