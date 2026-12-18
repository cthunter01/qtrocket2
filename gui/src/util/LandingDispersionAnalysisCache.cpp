#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/SimulationExtensionSnapshot.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/ModId.h"

namespace QtRocket::Gui
{

namespace
{

/// Java's Math.ulp(double): the distance from @p value to the next double of a larger magnitude
/// (the smallest subnormal for zero and the subnormals, the magnitude itself for an infinity or
/// NaN).
[[nodiscard]] double javaUlp(double value) noexcept
{
    const double magnitude = std::fabs(value);
    if (!std::isfinite(magnitude))
    {
        return magnitude;
    }
    if (magnitude < std::numeric_limits<double>::min())
    {
        return std::numeric_limits<double>::denorm_min();
    }
    int exponent = 0;
    // magnitude = fraction * 2^exponent with the fraction in [0.5, 1): its last bit is
    // 2^(exponent - 53), a subnormal power of two for the smallest normal magnitudes.
    static_cast<void>(std::frexp(magnitude, &exponent));
    return std::ldexp(1.0, exponent - std::numeric_limits<double>::digits);
}

/// Java's sameSpread(): equal (Double.compare()), or within 4 ulps of the larger of the two.
[[nodiscard]] bool sameSpread(double first, double second) noexcept
{
    if (MathUtil::javaDoubleCompare(first, second) == 0)
    {
        return true;
    }
    const double tolerance = 4 * MathUtil::javaMax(javaUlp(first), javaUlp(second));
    return std::fabs(first - second) <= tolerance;
}

}  // namespace

/// What a simulation flew with when its result was put (Java's SimulationInputState with its
/// OptionsState and ExtensionState list).
struct LandingDispersionAnalysisCache::Entry
{
    /// Captures @p captured as it is now, with the result @p kept.
    Entry(const std::shared_ptr<const Simulation>& captured,
          std::shared_ptr<const MonteCarloResult>  kept)
      : simulation(captured),
        rocketModId(captured->getRocket().getModId()),
        configurationId(captured->getFlightConfigurationId()),
        configurationModId(captured->getActiveConfiguration().getModId()),
        options(captured->getOptions()),
        extensions(captured->getSimulationExtensions()),
        result(std::move(kept))
    {
    }

    /// Whether @p current flies with what the entry captured (Java's SimulationInputState.
    /// matches()).
    [[nodiscard]] bool matches(const Simulation& current) const
    {
        return rocketModId == current.getRocket().getModId() &&
               configurationId == current.getFlightConfigurationId() &&
               configurationModId == current.getActiveConfiguration().getModId() &&
               optionsMatch(current.getOptions()) &&
               extensions.matches(current.getSimulationExtensions());
    }

    /// Java's OptionsState.matches(): equals() and what it leaves out. QtRocket's operator== has
    /// the flags, the geodetic computation and the paths (bug 29); the CSV rows remain.
    [[nodiscard]] bool optionsMatch(const SimulationOptions& current) const
    {
        return options == current &&
               options.getDragLookupCsvRows() == current.getDragLookupCsvRows() &&
               options.getStabilityLookupCsvRows() == current.getStabilityLookupCsvRows();
    }

    std::weak_ptr<const Simulation>         simulation;
    ModId                                   rocketModId;
    FlightConfigurationId                   configurationId;
    ModId                                   configurationModId;
    SimulationOptions                       options;
    SimulationExtensionSnapshot             extensions;
    std::shared_ptr<const MonteCarloResult> result;
};

LandingDispersionAnalysisCache::LandingDispersionAnalysisCache()  = default;
LandingDispersionAnalysisCache::~LandingDispersionAnalysisCache() = default;

std::shared_ptr<const MonteCarloResult> LandingDispersionAnalysisCache::get(
    const Simulation& simulation)
{
    for (auto entry = m_entries.begin(); entry != m_entries.end();)
    {
        const std::shared_ptr<const Simulation> cached = (*entry)->simulation.lock();
        if (cached == nullptr)
        {
            entry = m_entries.erase(entry);
            continue;
        }
        if (cached.get() != &simulation)
        {
            ++entry;
            continue;
        }
        if (!(*entry)->matches(simulation))
        {
            m_entries.erase(entry);
            return nullptr;
        }
        return (*entry)->result;
    }
    return nullptr;
}

std::shared_ptr<const MonteCarloResult> LandingDispersionAnalysisCache::get(
    const Simulation& simulation, const MonteCarloSettings& settings)
{
    if (std::shared_ptr<const MonteCarloResult> result = get(simulation);
        result != nullptr && settingsMatch(result->getSettings(), settings))
    {
        return result;
    }
    return nullptr;
}

std::shared_ptr<const MonteCarloResult> LandingDispersionAnalysisCache::get(
    const Simulation& simulation, const std::optional<MonteCarloSettings>& settings)
{
    return settings.has_value() ? get(simulation, *settings) : nullptr;
}

void LandingDispersionAnalysisCache::put(const std::shared_ptr<const Simulation>& simulation,
                                         std::shared_ptr<const MonteCarloResult>  result)
{
    if (simulation == nullptr || result == nullptr)
    {
        bug("LandingDispersionAnalysisCache::put: no simulation or no result");
    }
    std::erase_if(m_entries, [&simulation](const std::unique_ptr<Entry>& entry) {
        const std::shared_ptr<const Simulation> cached = entry->simulation.lock();
        return cached == nullptr || cached == simulation;
    });
    m_entries.push_back(std::make_unique<Entry>(simulation, std::move(result)));
}

void LandingDispersionAnalysisCache::clear() noexcept
{
    m_entries.clear();
}

bool LandingDispersionAnalysisCache::settingsMatch(const MonteCarloSettings& first,
                                                   const MonteCarloSettings& second)
{
    if (first.getRunCount() != second.getRunCount() || first.getSeed() != second.getSeed())
    {
        return false;
    }
    return std::ranges::all_of(kAllMonteCarloParameters, [&](MonteCarloParameter parameter) {
        const UncertaintySpec firstSpec  = first.getUncertainty(parameter);
        const UncertaintySpec secondSpec = second.getUncertainty(parameter);
        return firstSpec.distribution() == secondSpec.distribution() &&
               sameSpread(firstSpec.spread(), secondSpec.spread());
    });
}

bool LandingDispersionAnalysisCache::settingsMatch(const std::optional<MonteCarloSettings>& first,
                                                   const std::optional<MonteCarloSettings>& second)
{
    return first.has_value() && second.has_value() && settingsMatch(*first, *second);
}

}  // namespace QtRocket::Gui
