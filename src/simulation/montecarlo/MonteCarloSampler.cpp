#include "QtRocket/simulation/montecarlo/MonteCarloSampler.h"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/GaussianRandom.h"

namespace QtRocket
{

namespace
{

/// The parameters' generators, seeded by the next thirteen nextBits() of @p master in the
/// parameters' order.
[[nodiscard]] std::vector<GaussianRandom> parameterStreamsOf(GaussianRandom& master)
{
    std::vector<GaussianRandom> streams;
    streams.reserve(kMonteCarloParameterCount);
    for (std::size_t i = 0; i < kMonteCarloParameterCount; ++i)
    {
        streams.emplace_back(master.nextBits());
    }
    return streams;
}

}  // namespace

MonteCarloSampler::MonteCarloSampler(const MonteCarloSettings& settings)
  : MonteCarloSampler(settings, GaussianRandom(masterState(settings.getSeed())))
{
}

MonteCarloSampler::MonteCarloSampler(MonteCarloSettings settings, GaussianRandom master)
  : m_settings(std::move(settings)),
    m_parameterStreams(parameterStreamsOf(master)),
    m_simulationSeedStream(master.nextBits())
{
}

MonteCarloSample MonteCarloSampler::nextSample(int runNumber)
{
    if (runNumber < 1)
    {
        bug("Monte Carlo run numbers start at one");
    }
    MonteCarloSample::Variations variations{};
    for (const MonteCarloParameter parameter : kAllMonteCarloParameters)
    {
        const UncertaintySpec uncertainty = m_settings.getUncertainty(parameter);
        variations.at(ordinal(parameter)) =
            sample(uncertainty.distribution(), m_parameterStreams.at(ordinal(parameter)),
                   uncertainty.spread());
    }
    return MonteCarloSample::ofVariations(
        runNumber, simulationSeedOf(m_simulationSeedStream.nextBits()), variations);
}

std::vector<MonteCarloSample> MonteCarloSampler::drawSamples(const MonteCarloSettings& settings)
{
    MonteCarloSampler             sampler(settings);
    std::vector<MonteCarloSample> samples;
    samples.reserve(static_cast<std::size_t>(settings.getRunCount()));
    for (int runNumber = 1; runNumber <= settings.getRunCount(); ++runNumber)
    {
        samples.push_back(sampler.nextSample(runNumber));
    }
    return samples;
}

std::uint64_t MonteCarloSampler::masterState(std::int32_t seed) noexcept
{
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(seed));
}

std::int32_t MonteCarloSampler::simulationSeedOf(std::uint64_t bits) noexcept
{
    return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(bits >> 32U));
}

}  // namespace QtRocket
