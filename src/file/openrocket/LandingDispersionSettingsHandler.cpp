#include "QtRocket/file/openrocket/LandingDispersionSettingsHandler.h"

#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/file/simplesax/PlainTextHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket
{

namespace
{

/// Java's parseInteger(): the attribute @p value as Integer.valueOf(value.trim()), or nullopt
/// with "Missing landing-dispersion <description>, ignoring settings." when there is none and
/// "Invalid landing-dispersion <description>, ignoring settings." when it is no int.
[[nodiscard]] std::optional<int> parseInteger(std::optional<std::string_view> value,
                                              std::string_view description, WarningSet& warnings)
{
    if (!value.has_value())
    {
        warnings.add(std::format("Missing landing-dispersion {}, ignoring settings.", description));
        return std::nullopt;
    }
    const std::optional<int> parsed = Strings::parseInt(Strings::trim(*value));
    if (!parsed.has_value())
    {
        warnings.add(std::format("Invalid landing-dispersion {}, ignoring settings.", description));
    }
    return parsed;
}

}  // namespace

LandingDispersionSettingsHandler::LandingDispersionSettingsHandler(const Attributes& attributes,
                                                                   WarningSet&       warnings)
  : m_runCount(parseInteger(DocumentConfig::attribute(attributes, "runs"), "run count", warnings)),
    m_seed(parseInteger(DocumentConfig::attribute(attributes, "seed"), "seed", warnings))
{
}

Result<ElementHandler*> LandingDispersionSettingsHandler::openElement(
    std::string_view element, const Attributes& /*attributes*/, WarningSet& warnings)
{
    if (element == "uncertainty")
    {
        return &PlainTextHandler::instance();
    }
    warnings.add("Unknown landing-dispersion element '" + std::string(element) + "', ignoring.");
    return nullptr;
}

Result<void> LandingDispersionSettingsHandler::closeElement(std::string_view  element,
                                                            const Attributes& attributes,
                                                            std::string_view /*content*/,
                                                            WarningSet& warnings)
{
    if (element != "uncertainty")
    {
        return {};
    }

    const std::optional<MonteCarloParameter> parameter =
        DocumentConfig::findEnum(DocumentConfig::attribute(attributes, "parameter"),
                                 kAllMonteCarloParameters, &monteCarloParameterName);
    const std::optional<MonteCarloDistribution> distribution =
        DocumentConfig::findEnum(DocumentConfig::attribute(attributes, "distribution"),
                                 kAllMonteCarloDistributions, &monteCarloDistributionName);
    if (!parameter.has_value() || !distribution.has_value())
    {
        warnings.add("Invalid landing-dispersion uncertainty parameter or distribution, ignoring.");
        return {};
    }

    const Result<double> spread =
        DocumentConfig::stringToDouble(DocumentConfig::attribute(attributes, "spread"));
    if (!spread.has_value())
    {
        warnings.add("Invalid landing-dispersion uncertainty spread, ignoring.");
        return {};
    }

    // Java: new UncertaintySpec() throws for a spread that is not finite or negative, and the
    // handler throws for a distribution that does not fit the parameter; it catches both.
    if (!UncertaintySpec::isValidSpread(*spread) ||
        !isDistributionAvailable(*distribution, *parameter))
    {
        warnings.add("Invalid landing-dispersion uncertainty, ignoring.");
        return {};
    }
    // Java's own test, before the Builder's (which drops a spread of 0 again).
    if (*spread == 0)
    {
        m_uncertainties.erase(*parameter);
    }
    else
    {
        m_uncertainties.insert_or_assign(*parameter, UncertaintySpec(*distribution, *spread));
    }
    return {};
}

Result<void> LandingDispersionSettingsHandler::endHandler(std::string_view /*element*/,
                                                          const Attributes& /*attributes*/,
                                                          std::string_view /*content*/,
                                                          WarningSet& warnings)
{
    if (!m_runCount.has_value() || !m_seed.has_value())
    {
        return {};
    }

    MonteCarloSettings::Builder builder(*m_seed);
    builder.runCount(*m_runCount);
    for (const auto& [parameter, uncertainty] : m_uncertainties)
    {
        builder.uncertainty(parameter, uncertainty);
    }
    Result<MonteCarloSettings> settings = builder.build();
    if (!settings.has_value())
    {
        warnings.add("Invalid landing-dispersion settings, ignoring.");
        return {};
    }
    m_settings.emplace(std::move(*settings));
    return {};
}

}  // namespace QtRocket
