#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string_view>

#include "QtRocket/file/simplesax/AbstractElementHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/UncertaintySpec.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{

/// Reads the <landingdispersion> element of a simulation, the optional settings of a
/// landing-dispersion (Monte Carlo) analysis (OpenRocket's
/// file/openrocket/importt/LandingDispersionSettingsHandler). The simulation's handler makes one
/// per <landingdispersion> element, with the attributes of the element, and takes getSettings()
/// when the simulation closes; a second <landingdispersion> element of a simulation is a second
/// handler, whose settings (none included) replace the first's.
///
///     <landingdispersion runs="500" seed="12345">
///       <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
///     </landingdispersion>
///
/// What is read, as OpenRocket reads it (the user's decision U-M7-3 of 2026-12-10), with
/// OpenRocket's eight warnings:
/// - When the element opens (the constructor), the attributes "runs" (the number of runs) and
///   then "seed" (the master seed), each as Integer.valueOf() of the text trimmed as
///   String.trim() trims (Strings::parseInt(): " 10 " and "+5" are numbers, "1.5" and
///   "2147483648" are not). A missing one gives "Missing landing-dispersion run count, ignoring
///   settings." or "Missing landing-dispersion seed, ignoring settings.", one that is no int
///   "Invalid landing-dispersion run count, ignoring settings." or "Invalid landing-dispersion
///   seed, ignoring settings.", and the simulation then has no settings (the uncertainties are
///   still read, with their warnings).
/// - Every <uncertainty> child, when it closes: the attributes "parameter" and "distribution" as
///   DocumentConfig.findEnum() finds a constant (trimmed, then exactly the lower-cased name
///   without '_': "windspeed", "lognormal"; orkName()), "spread" as
///   DocumentConfig.stringToDouble() reads a number ("NaN", "Inf" and "-Inf" in any case, else
///   Double.parseDouble). In this order:
///   1. a parameter or a distribution that is missing or names none: "Invalid landing-dispersion
///      uncertainty parameter or distribution, ignoring.";
///   2. a spread that is missing or no number: "Invalid landing-dispersion uncertainty spread,
///      ignoring.";
///   3. a spread that is not finite or negative, or a distribution that does not fit the
///      parameter (a log-normal one of a parameter that is not relative,
///      isDistributionAvailable()): "Invalid landing-dispersion uncertainty, ignoring.";
///   4. else a spread of 0 (or -0) removes an uncertainty of that parameter read before, and any
///      other spread replaces it: one uncertainty per parameter, the last one read.
///   Each of the three refuses that uncertainty only. The text of an <uncertainty> and the
///   attributes neither element reads are ignored, without a warning.
/// - When the element ends (endHandler()), with both numbers read: the settings of that number of
///   runs and seed and the uncertainties (MonteCarloSettings::Builder), or, for a number of runs
///   outside 2 to 100000, no settings and "Invalid landing-dispersion settings, ignoring.".
///
/// Any other child of <landingdispersion> is ignored with "Unknown landing-dispersion element
/// '<name>', ignoring.", which shifts the attributes of the elements around it by one
/// (DelegatorHandler): the simulation then ends with the attributes of the <landingdispersion>
/// element in place of its own and does not see its status. A child of an <uncertainty> gives
/// PlainTextHandler's "Unknown element <child>, ignoring." and the same slip: the <uncertainty>
/// then closes with the child's attributes, which are read as its own. Both are OpenRocket's.
///
/// Deviations from OpenRocket:
/// - The settings have no number of threads (see MonteCarloSettings); OpenRocket gives the
///   settings it reads the number of processors of the machine (Builder's default).
/// - The numbers are read with ASCII digits only (Strings::parseInt(), as DocumentConfig::
///   parseInt()); Integer.valueOf also takes the decimal digits of other scripts.
/// - The constructor's warnings go to the warning set it is given, as in Java; getSettings()
///   returns nullopt where Java returns null (no element read, numbers refused, or the settings
///   refused).
class LandingDispersionSettingsHandler final : public AbstractElementHandler
{
public:
    /// A handler of a <landingdispersion> element that opened with @p attributes: reads the
    /// number of runs and the seed, adding a warning to @p warnings for each that is missing or
    /// no int (see the class comment).
    LandingDispersionSettingsHandler(const Attributes& attributes, WarningSet& warnings);

    /// The settings the element gave: nullopt until it has ended, and when the numbers or the
    /// settings were refused (Java: getSettings(), null for none).
    [[nodiscard]] const std::optional<MonteCarloSettings>& getSettings() const noexcept
    {
        return m_settings;
    }

    /// The handler of an <uncertainty>, PlainTextHandler; nothing for any other child, with a
    /// warning.
    [[nodiscard]] Result<ElementHandler*> openElement(std::string_view  element,
                                                      const Attributes& attributes,
                                                      WarningSet&       warnings) override;

    /// Reads an <uncertainty> (see the class comment); never fails.
    [[nodiscard]] Result<void> closeElement(std::string_view element, const Attributes& attributes,
                                            std::string_view content,
                                            WarningSet&      warnings) override;

    /// Makes the settings (see the class comment); never fails.
    [[nodiscard]] Result<void> endHandler(std::string_view element, const Attributes& attributes,
                                          std::string_view content, WarningSet& warnings) override;

private:
    /// The number of runs, or nullopt when it is missing or no int (Java: null).
    std::optional<int> m_runCount;
    /// The master seed, or nullopt when it is missing or no int (Java: null).
    std::optional<std::int32_t> m_seed;
    /// The uncertainties read so far, one per parameter (Java's EnumMap).
    std::map<MonteCarloParameter, UncertaintySpec> m_uncertainties;
    std::optional<MonteCarloSettings>              m_settings;
};

}  // namespace QtRocket
