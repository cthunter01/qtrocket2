#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"

#include <cstdint>
#include <format>
#include <map>
#include <utility>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

MonteCarloSettings::Builder& MonteCarloSettings::Builder::runCount(int runCount) noexcept
{
    m_runCount = runCount;
    return *this;
}

MonteCarloSettings::Builder& MonteCarloSettings::Builder::seed(std::int32_t seed) noexcept
{
    m_seed = seed;
    return *this;
}

MonteCarloSettings::Builder& MonteCarloSettings::Builder::uncertainty(
    MonteCarloParameter parameter, const UncertaintySpec& uncertainty)
{
    if (!isDistributionAvailable(uncertainty.distribution(), parameter))
    {
        bug(std::format("{} can only be applied to a relative parameter, not {}",
                        monteCarloDistributionName(uncertainty.distribution()),
                        monteCarloParameterName(parameter)));
    }
    if (uncertainty.spread() == 0)
    {
        m_uncertainties.erase(parameter);
    }
    else
    {
        m_uncertainties.insert_or_assign(parameter, uncertainty);
    }
    return *this;
}

MonteCarloSettings::Builder& MonteCarloSettings::Builder::uncertainty(
    MonteCarloParameter parameter, MonteCarloDistribution distribution, double spread)
{
    return uncertainty(parameter, UncertaintySpec(distribution, spread));
}

Result<MonteCarloSettings> MonteCarloSettings::Builder::build() const
{
    if (!isValidRunCount(m_runCount))
    {
        return fail(ErrorCode::INVALID_ARGUMENT,
                    std::format("Run count must be between {} and {}", kMinRunCount, kMaxRunCount));
    }
    return MonteCarloSettings(m_runCount, m_seed, m_uncertainties);
}

bool MonteCarloSettings::isValidRunCount(int runCount) noexcept
{
    return runCount >= kMinRunCount && runCount <= kMaxRunCount;
}

MonteCarloSettings::MonteCarloSettings(int runCount, std::int32_t seed,
                                       std::map<MonteCarloParameter, UncertaintySpec> uncertainties)
  : m_runCount(runCount), m_seed(seed), m_uncertainties(std::move(uncertainties))
{
}

UncertaintySpec MonteCarloSettings::getUncertainty(MonteCarloParameter parameter) const
{
    const auto found = m_uncertainties.find(parameter);
    return found == m_uncertainties.end() ? UncertaintySpec::none() : found->second;
}

bool MonteCarloSettings::operator==(const MonteCarloSettings& other) const
{
    return m_runCount == other.m_runCount && m_seed == other.m_seed &&
           m_uncertainties == other.m_uncertainties;
}

}  // namespace QtRocket
