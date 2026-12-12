#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"

#include <cstdint>
#include <map>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket
{

MonteCarloSample::MonteCarloSample(int runNumber, std::int32_t simulationSeed) noexcept
  : m_runNumber(runNumber), m_simulationSeed(simulationSeed)
{
}

MonteCarloSample::MonteCarloSample(int runNumber, std::int32_t simulationSeed,
                                   const std::map<MonteCarloParameter, double>& variations)
  : MonteCarloSample(runNumber, simulationSeed)
{
    for (const auto& [parameter, variation] : variations)
    {
        m_variations.at(ordinal(parameter)) = variation;
    }
}

MonteCarloSample MonteCarloSample::nominal(std::int32_t simulationSeed) noexcept
{
    return {0, simulationSeed};
}

MonteCarloSample MonteCarloSample::ofVariations(int runNumber, std::int32_t simulationSeed,
                                                const Variations& variations) noexcept
{
    MonteCarloSample sample(runNumber, simulationSeed);
    sample.m_variations = variations;
    return sample;
}

}  // namespace QtRocket
