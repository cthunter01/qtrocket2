#pragma once

#include <array>
#include <cstddef>
#include <string_view>

namespace QtRocket
{

/// The independent uncertainty inputs of a landing-dispersion (Monte Carlo) analysis
/// (OpenRocket's simulation/montecarlo/MonteCarloParameter). Their sampled values are in
/// OpenRocket's internal SI units: angles in radians, and a relative parameter's value a fraction
/// that multiplies the nominal value (1 + variation) rather than an offset added to it.
///
/// Java's enum has one field, relative; here it is the free function isRelative(), as for the
/// other ported enums. The declaration order is Java's (values() and ordinal()): the sampler
/// gives each parameter a random stream of its own in this order (MonteCarloSampler), and the
/// .ork saver writes the uncertainties in it. The .ork spelling is orkName() (OpenRocketSaver's
/// enumToXMLName(): the constant name in lower case without '_', "windspeed"); the units, the
/// default spreads and the texts of the rows belong to the Swing dialog
/// (LandingDispersionDialog), not to this enum.
enum class MonteCarloParameter
{
    WIND_SPEED,
    WIND_DIRECTION,
    AIR_DENSITY,  ///< relative
    LAUNCH_GUIDE_ANGLE,
    LAUNCH_GUIDE_DIRECTION,
    TOTAL_MASS,  ///< relative
    CG_AXIAL,
    AXIAL_DRAG,    ///< relative
    NORMAL_FORCE,  ///< relative
    THRUST,        ///< relative
    IGNITION_DELAY,
    RECOVERY_DRAG,  ///< relative
    DEPLOYMENT_DELAY,
};

/// How many parameters there are (MonteCarloParameter.values().length).
inline constexpr std::size_t kMonteCarloParameterCount = 13;

/// Every parameter, in declaration order (MonteCarloParameter.values()).
inline constexpr std::array<MonteCarloParameter, kMonteCarloParameterCount>
    kAllMonteCarloParameters{MonteCarloParameter::WIND_SPEED,
                             MonteCarloParameter::WIND_DIRECTION,
                             MonteCarloParameter::AIR_DENSITY,
                             MonteCarloParameter::LAUNCH_GUIDE_ANGLE,
                             MonteCarloParameter::LAUNCH_GUIDE_DIRECTION,
                             MonteCarloParameter::TOTAL_MASS,
                             MonteCarloParameter::CG_AXIAL,
                             MonteCarloParameter::AXIAL_DRAG,
                             MonteCarloParameter::NORMAL_FORCE,
                             MonteCarloParameter::THRUST,
                             MonteCarloParameter::IGNITION_DELAY,
                             MonteCarloParameter::RECOVERY_DRAG,
                             MonteCarloParameter::DEPLOYMENT_DELAY};

/// The position of @p parameter in the declaration (Java: ordinal()), WIND_SPEED being 0: the
/// index of its value in MonteCarloSample::getVariations().
[[nodiscard]] constexpr std::size_t ordinal(MonteCarloParameter parameter) noexcept
{
    return static_cast<std::size_t>(parameter);
}

/// Java's isRelative(): whether a sampled value of @p parameter is a fraction applied as a
/// multiplier around the nominal value rather than an offset added to it. Only a relative
/// parameter can be sampled from a strictly positive distribution such as
/// MonteCarloDistribution::LOG_NORMAL. The relative ones: AIR_DENSITY, TOTAL_MASS, AXIAL_DRAG,
/// NORMAL_FORCE, THRUST and RECOVERY_DRAG.
[[nodiscard]] bool isRelative(MonteCarloParameter parameter) noexcept;

/// Java's Enum.name(): "WIND_SPEED", "WIND_DIRECTION", ... (the texts of Java's exception
/// messages, which name the constants).
[[nodiscard]] std::string_view monteCarloParameterName(MonteCarloParameter parameter) noexcept;

/// The .ork spelling, the attribute "parameter" of an <uncertainty> of <landingdispersion>
/// (OpenRocketSaver.enumToXMLName(): the name in lower case without '_'): "windspeed",
/// "winddirection", "airdensity", ... The reader matches it as DocumentConfig.findEnum() does
/// (DocumentConfig::findEnum() over kAllMonteCarloParameters and monteCarloParameterName()).
[[nodiscard]] std::string_view orkName(MonteCarloParameter parameter) noexcept;

}  // namespace QtRocket
