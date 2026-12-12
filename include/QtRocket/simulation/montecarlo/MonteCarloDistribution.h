#pragma once

#include <array>
#include <string_view>

#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/util/GaussianRandom.h"

namespace QtRocket
{

/// The probability distributions of the landing-dispersion sampler (OpenRocket's
/// simulation/montecarlo/MonteCarloDistribution). Java's enum methods are the free functions
/// below, as for the other ported enums.
enum class MonteCarloDistribution
{
    /// The configured spread is one standard deviation.
    NORMAL,
    /// The configured spread is the symmetric half-range around the nominal value.
    UNIFORM,
    /// Multiplicative distribution for quantities that cannot become negative, such as a drag
    /// or thrust multiplier. The configured spread is the standard deviation of the natural
    /// logarithm of the multiplier, so the multiplier stays strictly positive and its median is
    /// one. Unlike the symmetric distributions the mean is slightly above the nominal value,
    /// which is inherent to a log-normal and not a sampling error.
    LOG_NORMAL,
};

/// Every distribution, in declaration order (MonteCarloDistribution.values()).
inline constexpr std::array<MonteCarloDistribution, 3> kAllMonteCarloDistributions{
    MonteCarloDistribution::NORMAL, MonteCarloDistribution::UNIFORM,
    MonteCarloDistribution::LOG_NORMAL};

/// Java's sample(random, spread): a zero-centred variation drawn from @p distribution, @p spread
/// being one standard deviation for NORMAL, the half-range for UNIFORM, or the standard
/// deviation of the log-multiplier for LOG_NORMAL:
/// - a spread of 0 (or -0) gives +0 without drawing anything from @p random;
/// - NORMAL: random.nextGaussian() * spread;
/// - UNIFORM: (2 * random.nextDouble() - 1) * spread;
/// - LOG_NORMAL: GaussianRandom::strictExpm1(random.nextGaussian() * spread), which keeps the
///   result above -1, so 1 + variation is always positive.
///
/// Deviation (the user's decision U-M7-2 of 2026-12-10): @p random is QtRocket's own generator,
/// GaussianRandom, where Java draws from a java.util.Random; Java's Math.expm1 is StrictMath's
/// fdlibm expm1, which strictExpm1() transcribes. The formulas are Java's.
[[nodiscard]] double sample(MonteCarloDistribution distribution, GaussianRandom& random,
                            double spread) noexcept;

/// Java's requiresRelativeParameter(): whether @p distribution may only be applied to relative
/// parameters (isRelative()); true for LOG_NORMAL only. A multiplicative distribution is
/// meaningless for an additive offset such as a wind direction or a deployment delay.
[[nodiscard]] bool requiresRelativeParameter(MonteCarloDistribution distribution) noexcept;

/// Whether @p distribution may be applied to @p parameter: not requiresRelativeParameter(), or
/// a relative parameter. Java checks this in three places, which all call it here: the Swing
/// dialog's isDistributionAvailable() (LandingDispersionDialog.java:596-598, the name kept),
/// MonteCarloSettings.Builder.uncertainty() and the .ork reader (LandingDispersionSettingsHandler).
[[nodiscard]] bool isDistributionAvailable(MonteCarloDistribution distribution,
                                           MonteCarloParameter    parameter) noexcept;

/// Java's Enum.name(): "NORMAL", "UNIFORM" or "LOG_NORMAL" (the texts of Java's exception
/// messages, which name the constants).
[[nodiscard]] std::string_view monteCarloDistributionName(
    MonteCarloDistribution distribution) noexcept;

/// The .ork spelling, the attribute "distribution" of an <uncertainty> of <landingdispersion>
/// (OpenRocketSaver.enumToXMLName(): the name in lower case without '_'): "normal", "uniform"
/// or "lognormal". The reader matches it as DocumentConfig.findEnum() does
/// (DocumentConfig::findEnum() over kAllMonteCarloDistributions and
/// monteCarloDistributionName()).
[[nodiscard]] std::string_view orkName(MonteCarloDistribution distribution) noexcept;

}  // namespace QtRocket
