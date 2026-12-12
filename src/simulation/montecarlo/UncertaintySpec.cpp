#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

namespace
{

/// Java's message of an invalid spread.
constexpr std::string_view kInvalidSpread = "Uncertainty spread must be finite and non-negative";

}  // namespace

UncertaintySpec UncertaintySpec::none()
{
    return {MonteCarloDistribution::NORMAL, 0.0};
}

UncertaintySpec::UncertaintySpec(MonteCarloDistribution distribution, double spread)
  : m_distribution(distribution), m_spread(spread)
{
    if (!isValidSpread(spread))
    {
        bug(kInvalidSpread);
    }
}

Result<UncertaintySpec> UncertaintySpec::create(MonteCarloDistribution distribution, double spread)
{
    if (!isValidSpread(spread))
    {
        return fail(ErrorCode::INVALID_ARGUMENT, std::string(kInvalidSpread));
    }
    return UncertaintySpec(distribution, spread);
}

bool UncertaintySpec::isValidSpread(double spread) noexcept
{
    // Java refuses !Double.isFinite(spread) || spread < 0 (so -0 passes).
    return std::isfinite(spread) && spread >= 0;
}

bool UncertaintySpec::operator==(const UncertaintySpec& other) const noexcept
{
    return m_distribution == other.m_distribution &&
           std::bit_cast<std::uint64_t>(m_spread) == std::bit_cast<std::uint64_t>(other.m_spread);
}

}  // namespace QtRocket
