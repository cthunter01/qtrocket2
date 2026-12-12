#include "QtRocket/file/openrocket/LandingDispersionSettingsHandler.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/openrocket/SimulationsHandler.h"
#include "QtRocket/file/simplesax/ElementHandler.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"
#include "file/RocketLoaderTestSupport.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/openrocket/SimulationTestSupport.h"
#include "rocket/TestRockets.h"
#include "simulation/SimulationRunSupport.h"
#include "unit/DefaultUnitsGuard.h"

// The cases are <simulations> elements whose simulation has a <landingdispersion> element, run
// through SimulationsHandler as the loader runs them; their expectations are what OpenRocket
// makes of the same elements (the Java probe SimProbe of run 9b, part S3; see
// SimulationTestSupport.h). Since the user's decision U-M7-3 of 2026-12-10 QtRocket reads the
// element as OpenRocket does, into typed settings (MonteCarloSettings), so every case is
// OpenRocket's outcome; while QtRocket kept the element as text (decision L9 of tier 9), the
// cases in which OpenRocket refuses something stated QtRocket's own outcome, and those
// statements went with the text. The loads of the Monte Carlo scout's probe (ork.txt) follow
// the handler's own tests.

namespace
{

using QtRocket::ElementHandler;
using QtRocket::LandingDispersionSettingsHandler;
using QtRocket::LoadedDocument;
using QtRocket::MonteCarloDistribution;
using QtRocket::MonteCarloParameter;
using QtRocket::MonteCarloSettings;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::SimulationsHandler;
using QtRocket::WarningSet;
using QtRocket::Test::DefaultUnitsGuard;
using QtRocket::Test::describeDispersion;
using QtRocket::Test::expectSimulationCase;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using QtRocket::Test::SimulationCase;
using QtRocket::Test::simulationCaseTestName;
using QtRocket::Test::SimulationFixture;

using Texts = std::vector<std::string>;

constexpr auto kLandingDispersionCases = std::to_array<SimulationCase>({
    // BEGIN GENERATED: dispersion
    {.name     = "s3: landing dispersion as OpenRocket writes it",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="500" seed="12345">
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
      <uncertainty parameter="airdensity" distribution="uniform" spread="0.01"/>
      <uncertainty parameter="totalmass" distribution="lognormal" spread="0.02"/>
    </landingdispersion>
    <flightdata maxaltitude="1.5"/>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=LOADED presync=OUTDATED status=LOADED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=500, seed=12345} [{distribution=normal, parameter=windspeed, spread=0.5}, {distribution=uniform, parameter=airdensity, spread=0.01}, {distribution=lognormal, parameter=totalmass, spread=0.02}]
    data: branches=0 maxAlt=1.5 maxVel=NaN maxAcc=NaN maxMach=NaN tApogee=NaN tFlight=NaN vGround=NaN vRod=NaN vDeploy=NaN optDelay=NaN
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion without uncertainties",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="2" seed="-7"/>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=2, seed=-7} []
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion without attributes",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion>
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
    </landingdispersion>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  W[Other,NORMAL] Missing landing-dispersion run count, ignoring settings.
  W[Other,NORMAL] Missing landing-dispersion seed, ignoring settings.
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion with numbers OpenRocket refuses",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>One</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="ten" seed="1.5"/>
  </simulation>
  <simulation status="uptodate">
    <name>Two</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="1" seed="5"/>
  </simulation>
  <simulation status="uptodate">
    <name>Three</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="100001" seed="5"/>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  W[Other,NORMAL] Invalid landing-dispersion run count, ignoring settings.
  W[Other,NORMAL] Invalid landing-dispersion seed, ignoring settings.
  W[Other,NORMAL] Invalid landing-dispersion settings, ignoring.
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 3
  sim[0] name='One' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    data: null
  sim[1] name='Two' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    data: null
  sim[2] name='Three' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion uncertainties OpenRocket refuses",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="10" seed="5">
      <uncertainty parameter="gusts" distribution="normal" spread="0.5"/>
      <uncertainty parameter="windspeed" distribution="bell" spread="0.5"/>
      <uncertainty distribution="normal" spread="0.5"/>
      <uncertainty parameter="windspeed" distribution="normal" spread="wide"/>
      <uncertainty parameter="windspeed" distribution="normal"/>
      <uncertainty parameter="windspeed" distribution="normal" spread="-1"/>
      <uncertainty parameter="windspeed" distribution="normal" spread="NaN"/>
      <uncertainty parameter="windspeed" distribution="normal" spread="Inf"/>
      <uncertainty parameter="windspeed" distribution="lognormal" spread="0.5"/>
    </landingdispersion>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  W[Other,NORMAL] Invalid landing-dispersion uncertainty parameter or distribution, ignoring.
  W[Other,NORMAL] Invalid landing-dispersion uncertainty spread, ignoring.
  W[Other,NORMAL] Invalid landing-dispersion uncertainty, ignoring.
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=10, seed=5} []
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion with a parameter twice and a spread of zero",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="10" seed="5">
      <uncertainty parameter="thrust" distribution="normal" spread="0.5"/>
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
      <uncertainty parameter="windspeed" distribution="uniform" spread="0.25"/>
      <uncertainty parameter="thrust" distribution="normal" spread="0"/>
    </landingdispersion>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=10, seed=5} [{distribution=uniform, parameter=windspeed, spread=0.25}]
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion with numbers in other spellings",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs=" 10 " seed="+5" threads="3">
      <uncertainty parameter=" windspeed " distribution="normal" spread="0.50" note="x">text</uncertainty>
    </landingdispersion>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=10, seed=5} [{distribution=normal, parameter=windspeed, spread=0.5}]
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: landing dispersion with an unknown child",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="10" seed="5">
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
      <bogus a="1"/>
      <uncertainty parameter="thrust" distribution="normal" spread="0.1"/>
    </landingdispersion>
    <flightdata maxaltitude="1.5"/>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  W[Other,NORMAL] Unknown landing-dispersion element 'bogus', ignoring.
  W[Other,NORMAL] Simulation status unknown, assuming outdated.
  W[Other,NORMAL] Unknown attributes in element 'simulation', ignoring.
  closed=simulations {status=uptodate} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=OUTDATED presync=OUTDATED status=OUTDATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=10, seed=5} [{distribution=normal, parameter=windspeed, spread=0.5}, {distribution=normal, parameter=thrust, spread=0.1}]
    data: branches=0 maxAlt=1.5 maxVel=NaN maxAcc=NaN maxMach=NaN tApogee=NaN tFlight=NaN vGround=NaN vRod=NaN vDeploy=NaN optDelay=NaN
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: a landing dispersion uncertainty with a child",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="10" seed="5">
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"><child parameter="thrust" distribution="uniform" spread="0.1"/></uncertainty>
    </landingdispersion>
    <flightdata maxaltitude="1.5"/>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  W[Other,NORMAL] Unknown element child, ignoring.
  W[Other,NORMAL] Simulation status unknown, assuming outdated.
  W[Other,NORMAL] Unknown attributes in element 'simulation', ignoring.
  closed=simulations {status=uptodate} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=OUTDATED presync=OUTDATED status=OUTDATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=10, seed=5} [{distribution=uniform, parameter=thrust, spread=0.1}]
    data: branches=0 maxAlt=1.5 maxVel=NaN maxAcc=NaN maxMach=NaN tApogee=NaN tFlight=NaN vGround=NaN vRod=NaN vDeploy=NaN optDelay=NaN
)out",
     .qtrocket = "",
     .why      = ""},
    {.name     = "s3: a second landing dispersion element replaces the first",
     .setup    = "",
     .xml      = R"xml(
<simulations>
  <simulation status="uptodate">
    <name>Sim</name>
    <conditions><configid>11111111-1111-1111-1111-111111111111</configid></conditions>
    <landingdispersion runs="10" seed="5">
      <uncertainty parameter="windspeed" distribution="normal" spread="0.5"/>
    </landingdispersion>
    <landingdispersion runs="20" seed="6">
      <uncertainty parameter="thrust" distribution="normal" spread="0.1"/>
    </landingdispersion>
  </simulation>
</simulations>
)xml",
     .java     = R"out(
  closed=simulations {} []
  configs: 11111111-1111-1111-1111-111111111111
  sims: 1
  sim[0] name='Sim' stored=NOT_SIMULATED presync=NOT_SIMULATED status=NOT_SIMULATED fcid=11111111-1111-1111-1111-111111111111 simulated=equal
    dispersion: {runs=20, seed=6} [{distribution=normal, parameter=thrust, spread=0.1}]
    data: null
)out",
     .qtrocket = "",
     .why      = ""},
    // END GENERATED: dispersion
});

class LandingDispersionElements : public ::testing::TestWithParam<SimulationCase>
{
private:
    DefaultUnitsGuard m_units;
};

TEST_P(LandingDispersionElements, LoadAsInOpenRocketButWhereStated)
{
    expectSimulationCase(GetParam());
}

INSTANTIATE_TEST_SUITE_P(Probe, LandingDispersionElements,
                         ::testing::ValuesIn(kLandingDispersionCases), simulationCaseTestName);

// ---- the handler by itself ------------------------------------------------------------------

/// The element the tests below load: settings as OpenRocket writes them.
constexpr std::string_view kElement =
    "<landingdispersion runs='500' seed='12345'>"
    "<uncertainty parameter='windspeed' distribution='normal' spread='0.5'/>"
    "<uncertainty parameter='totalmass' distribution='lognormal' spread='0.02'/>"
    "</landingdispersion>";

/// What kElement holds.
[[nodiscard]] MonteCarloSettings expectedSettings()
{
    return MonteCarloSettings::builder(12345)
        .runCount(500)
        .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 0.5)
        .uncertainty(MonteCarloParameter::TOTAL_MASS, MonteCarloDistribution::LOG_NORMAL, 0.02)
        .build()
        .value();
}

/// The attributes of a <landingdispersion> element with the number of runs @p runs and the seed
/// @p seed, each left out when it is nullopt.
[[nodiscard]] ElementHandler::Attributes numbers(std::optional<std::string_view> runs,
                                                 std::optional<std::string_view> seed)
{
    ElementHandler::Attributes attributes;
    if (runs.has_value())
    {
        attributes.emplace("runs", *runs);
    }
    if (seed.has_value())
    {
        attributes.emplace("seed", *seed);
    }
    return attributes;
}

/// What a handler made with @p attributes reads of the element @p xml: the warnings of its
/// constructor and of the element, in order, and the settings it gives.
struct HandlerOutcome
{
    Texts                             warnings;
    std::optional<MonteCarloSettings> settings;
};

/// Makes a handler of @p attributes and runs @p xml through it as the loader would.
[[nodiscard]] HandlerOutcome readDispersion(const ElementHandler::Attributes& attributes,
                                            std::string_view xml = "<landingdispersion/>")
{
    WarningSet                       constructed;
    LandingDispersionSettingsHandler handler(attributes, constructed);
    const HandlerRun                 run = runHandler(handler, xml);
    EXPECT_TRUE(run.result.has_value());
    HandlerOutcome outcome{.warnings = QtRocket::Test::warningTexts(constructed),
                           .settings = handler.getSettings()};
    for (const std::string& text : run.texts())
    {
        outcome.warnings.push_back(text);
    }
    return outcome;
}

/// The seed a <landingdispersion> element with the attribute seed="@p text" (and 10 runs) gives
/// its settings, or a failure that names what was read instead.
[[nodiscard]] testing::AssertionResult seedIs(std::string_view text, std::int32_t expected)
{
    const HandlerOutcome outcome = readDispersion(numbers("10", text));
    if (!outcome.warnings.empty() || !outcome.settings.has_value())
    {
        return testing::AssertionFailure()
               << "'" << text
               << "' was refused: " << QtRocket::Strings::join(" | ", outcome.warnings);
    }
    if (outcome.settings->getSeed() != expected)
    {
        return testing::AssertionFailure()
               << "'" << text << "' was read as " << outcome.settings->getSeed();
    }
    return testing::AssertionSuccess();
}

/// Whether the seed seed="@p text" is refused with OpenRocket's warning, and the settings with it.
[[nodiscard]] testing::AssertionResult seedRefused(std::string_view text)
{
    const HandlerOutcome outcome = readDispersion(numbers("10", text));
    if (outcome.warnings != Texts{"Invalid landing-dispersion seed, ignoring settings."} ||
        outcome.settings.has_value())
    {
        return testing::AssertionFailure() << "'" << text << "' gave the warnings "
                                           << QtRocket::Strings::join(" | ", outcome.warnings);
    }
    return testing::AssertionSuccess();
}

/// What the number of runs runs="@p text" gives: the number of runs of the settings, or the
/// warnings that refused them (with "none" for settings refused without a warning).
[[nodiscard]] std::string runsRead(std::string_view text)
{
    const HandlerOutcome outcome = readDispersion(numbers(text, "1"));
    if (outcome.settings.has_value())
    {
        return std::to_string(outcome.settings->getRunCount());
    }
    return outcome.warnings.empty() ? "none" : QtRocket::Strings::join(" | ", outcome.warnings);
}

// The handler reads the number of runs and the seed when the element opens, and has its settings
// when the element ends.
TEST(LandingDispersionSettingsHandler, HasItsSettingsWhenTheElementEnds)
{
    WarningSet                       warnings;
    LandingDispersionSettingsHandler handler(numbers("500", "12345"), warnings);
    EXPECT_TRUE(warnings.empty());
    EXPECT_FALSE(handler.getSettings().has_value());

    const HandlerRun run = runHandler(handler, kElement);
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{});
    ASSERT_TRUE(handler.getSettings().has_value());
    EXPECT_TRUE(handler.getSettings() == expectedSettings());
    EXPECT_EQ(describeDispersion(expectedSettings()),
              "{runs=500, seed=12345} [{distribution=normal, parameter=windspeed, spread=0.5}, "
              "{distribution=lognormal, parameter=totalmass, spread=0.02}]");
}

// Java's parseInteger(): a missing number of runs and a missing seed each give a warning, the
// number of runs first, and no settings; the uncertainties are read all the same.
TEST(LandingDispersionSettingsHandler, WarnsOfMissingNumbers)
{
    const HandlerOutcome neither = readDispersion(numbers(std::nullopt, std::nullopt), kElement);
    EXPECT_EQ(neither.warnings, (Texts{"Missing landing-dispersion run count, ignoring settings.",
                                       "Missing landing-dispersion seed, ignoring settings."}));
    EXPECT_FALSE(neither.settings.has_value());

    const HandlerOutcome noSeed = readDispersion(
        numbers("10", std::nullopt),
        "<landingdispersion><uncertainty parameter='gusts' distribution='normal' spread='1'/>"
        "</landingdispersion>");
    EXPECT_EQ(
        noSeed.warnings,
        (Texts{"Missing landing-dispersion seed, ignoring settings.",
               "Invalid landing-dispersion uncertainty parameter or distribution, ignoring."}));
    EXPECT_FALSE(noSeed.settings.has_value());
}

// Integer.valueOf(value.trim()): white space at either end (characters up to U+0020), one sign,
// the range of an int; nothing else.
TEST(LandingDispersionSettingsHandler, ReadsTheNumbersAsIntegerValueOfTheTrimmedText)
{
    EXPECT_TRUE(seedIs(" 7 ", 7));
    EXPECT_TRUE(seedIs("\t\n7\r\x01", 7));
    EXPECT_TRUE(seedIs("+5", 5));
    EXPECT_TRUE(seedIs("-0", 0));
    EXPECT_TRUE(seedIs("007", 7));
    EXPECT_TRUE(seedIs("-2147483648", std::numeric_limits<std::int32_t>::min()));
    EXPECT_TRUE(seedIs("2147483647", std::numeric_limits<std::int32_t>::max()));

    EXPECT_TRUE(seedRefused("2147483648"));
    EXPECT_TRUE(seedRefused("-2147483649"));
    EXPECT_TRUE(seedRefused("1.5"));
    EXPECT_TRUE(seedRefused("1e3"));
    EXPECT_TRUE(seedRefused("0x10"));
    EXPECT_TRUE(seedRefused("+"));
    EXPECT_TRUE(seedRefused("1 2"));
    EXPECT_TRUE(seedRefused(""));
    EXPECT_TRUE(seedRefused(" "));

    EXPECT_EQ(runsRead(" 10 "), "10");
    EXPECT_EQ(runsRead("ten"), "Invalid landing-dispersion run count, ignoring settings.");
}

// MonteCarloSettings' validation, which the handler applies when the element ends: 2 to 100000
// runs, else "Invalid landing-dispersion settings, ignoring." and no settings.
TEST(LandingDispersionSettingsHandler, RefusesSettingsOfFewerThanTwoOrMoreThanAHundredThousandRuns)
{
    EXPECT_EQ(runsRead("2"), "2");
    EXPECT_EQ(runsRead("100000"), "100000");
    EXPECT_EQ(runsRead("1"), "Invalid landing-dispersion settings, ignoring.");
    EXPECT_EQ(runsRead("100001"), "Invalid landing-dispersion settings, ignoring.");
    EXPECT_EQ(runsRead("0"), "Invalid landing-dispersion settings, ignoring.");
    EXPECT_EQ(runsRead("-500"), "Invalid landing-dispersion settings, ignoring.");
}

/// describeDispersion() of @p settings, or "no settings".
[[nodiscard]] std::string describeSettings(const std::optional<MonteCarloSettings>& settings)
{
    return settings.has_value() ? describeDispersion(*settings) : "no settings";
}

/// What the settings of 10 runs and the seed 1 hold after the uncertainties @p uncertainties
/// (the children of a <landingdispersion>), as describeDispersion() prints them, followed by
/// the warnings of the element, each after " | ".
[[nodiscard]] std::string uncertaintiesRead(std::string_view uncertainties)
{
    const HandlerOutcome outcome =
        readDispersion(numbers("10", "1"),
                       std::format("<landingdispersion>{}</landingdispersion>", uncertainties));
    std::string text = describeSettings(outcome.settings);
    for (const std::string& warning : outcome.warnings)
    {
        text += " | " + warning;
    }
    return text;
}

/// An <uncertainty> of the .ork names @p parameter and @p distribution and the spread @p spread.
[[nodiscard]] std::string uncertainty(std::string_view parameter, std::string_view distribution,
                                      std::string_view spread)
{
    return std::format(R"(<uncertainty parameter="{}" distribution="{}" spread="{}"/>)", parameter,
                       distribution, spread);
}

/// The parameters a log-normal uncertainty is read for, as .ork names, in their order.
[[nodiscard]] Texts parametersTakingLogNormal()
{
    Texts names;
    for (const MonteCarloParameter parameter : QtRocket::kAllMonteCarloParameters)
    {
        const std::string read =
            uncertaintiesRead(uncertainty(QtRocket::orkName(parameter), "lognormal", "0.5"));
        if (read != "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty, ignoring.")
        {
            names.emplace_back(QtRocket::orkName(parameter));
        }
    }
    return names;
}

// The three warnings of an uncertainty, in the order the handler checks: the names, the spread as
// a number (DocumentConfig.stringToDouble: "Inf" too), the spread's value and the distribution's
// fit; the last uncertainty of a parameter wins, and a spread of 0, -0 included, removes it.
TEST(LandingDispersionSettingsHandler, ReadsEachUncertaintyAsOpenRocket)
{
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "1e-3")),
              "{runs=10, seed=1} [{distribution=normal, parameter=thrust, spread=0.001}]");
    EXPECT_EQ(uncertaintiesRead(uncertainty(" thrust\t", "\nuniform ", " 0.25 ")),
              "{runs=10, seed=1} [{distribution=uniform, parameter=thrust, spread=0.25}]");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal_", "1")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty parameter or "
              "distribution, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("wind_speed", "normal", "1")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty parameter or "
              "distribution, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("gusts", "normal", "x")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty parameter or "
              "distribution, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty spread, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "INF")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "-inf")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "-1e-300")),
              "{runs=10, seed=1} [] | Invalid landing-dispersion uncertainty, ignoring.");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "1") +
                                uncertainty("thrust", "lognormal", "0.5")),
              "{runs=10, seed=1} [{distribution=lognormal, parameter=thrust, spread=0.5}]");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "1") +
                                uncertainty("thrust", "uniform", "-0.0")),
              "{runs=10, seed=1} []");
    EXPECT_EQ(uncertaintiesRead(uncertainty("thrust", "normal", "1") +
                                uncertainty("thrust", "normal", "-1")),
              "{runs=10, seed=1} [{distribution=normal, parameter=thrust, spread=1.0}] | Invalid "
              "landing-dispersion uncertainty, ignoring.");
}

// A log-normal distribution fits the six relative parameters only (isDistributionAvailable()).
TEST(LandingDispersionSettingsHandler, ReadsALogNormalUncertaintyOfARelativeParameterOnly)
{
    EXPECT_EQ(parametersTakingLogNormal(), (Texts{"airdensity", "totalmass", "axialdrag",
                                                  "normalforce", "thrust", "recoverydrag"}));
}

// A child that is no <uncertainty> is ignored with OpenRocket's warning, and the element then
// closes with that child's attributes (DelegatorHandler).
TEST(LandingDispersionSettingsHandler, WarnsOfAChildThatIsNoUncertainty)
{
    WarningSet                       warnings;
    LandingDispersionSettingsHandler handler(numbers("10", "5"), warnings);
    const HandlerRun                 run =
        runHandler(handler,
                   "<landingdispersion runs='10' seed='5'>"
                   "<certainty a='1'/>"
                   "<uncertainty parameter='thrust' distribution='normal' spread='0.1'/>"
                   "</landingdispersion>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{"Unknown landing-dispersion element 'certainty', ignoring."});
    EXPECT_EQ(describeSettings(handler.getSettings()),
              "{runs=10, seed=5} [{distribution=normal, parameter=thrust, spread=0.1}]");
    EXPECT_EQ(run.attributes, (ElementHandler::Attributes{{"a", "1"}}));
}

// ---- OpenRocket's loader on the Monte Carlo scout's variants ----------------------------------

// The probe ork.txt of the Monte Carlo scout (handoff/m7-scout/evidence/m7-scout-montecarlo/java,
// MonteCarloScoutProbe.ork()): OpenRocket saved "A simple model rocket" with settings of 750
// runs, the seed -123456789 and an uncertainty of every parameter, and loaded the save again
// with the opening tag of <landingdispersion>, or its uncertainties, replaced by twenty
// variants. Here the design is TestRockets' Estes Alpha III with one simulation (the element is
// the same), saved by QtRocket and loaded by QtRocket's GeneralRocketLoader. Each line is the
// probe's, but that QtRocket's settings have no number of threads (OpenRocket's
// "threads=availableProcessors" is left out).

/// The settings of the probe: allParameters(builder().runCount(750).seed(-123456789)).
[[nodiscard]] MonteCarloSettings probeSettings()
{
    using QtRocket::MathUtil::javaToRadians;
    using enum MonteCarloParameter;
    using enum MonteCarloDistribution;
    return MonteCarloSettings::builder(-123456789)
        .runCount(750)
        .uncertainty(WIND_SPEED, NORMAL, 1.0)
        .uncertainty(WIND_DIRECTION, UNIFORM, javaToRadians(10))
        .uncertainty(AIR_DENSITY, LOG_NORMAL, 0.02)
        .uncertainty(LAUNCH_GUIDE_ANGLE, NORMAL, javaToRadians(1))
        .uncertainty(LAUNCH_GUIDE_DIRECTION, UNIFORM, javaToRadians(5))
        .uncertainty(TOTAL_MASS, NORMAL, 0.02)
        .uncertainty(CG_AXIAL, NORMAL, 0.005)
        .uncertainty(AXIAL_DRAG, LOG_NORMAL, 0.10)
        .uncertainty(NORMAL_FORCE, UNIFORM, 0.10)
        .uncertainty(THRUST, NORMAL, 0.05)
        .uncertainty(IGNITION_DELAY, NORMAL, 0.1)
        .uncertainty(RECOVERY_DRAG, LOG_NORMAL, 0.15)
        .uncertainty(DEPLOYMENT_DELAY, UNIFORM, 0.5)
        .build()
        .value();
}

/// The element OpenRocket saved for probeSettings() (ork.txt, "SAVED:").
constexpr std::string_view kProbeSaved =
    "      <landingdispersion runs=\"750\" seed=\"-123456789\">\n"
    "        <uncertainty parameter=\"windspeed\" distribution=\"normal\" spread=\"1.0\"/>\n"
    "        <uncertainty parameter=\"winddirection\" distribution=\"uniform\" "
    "spread=\"0.17453292519943295\"/>\n"
    "        <uncertainty parameter=\"airdensity\" distribution=\"lognormal\" spread=\"0.02\"/>\n"
    "        <uncertainty parameter=\"launchguideangle\" distribution=\"normal\" "
    "spread=\"0.017453292519943295\"/>\n"
    "        <uncertainty parameter=\"launchguidedirection\" distribution=\"uniform\" "
    "spread=\"0.08726646259971647\"/>\n"
    "        <uncertainty parameter=\"totalmass\" distribution=\"normal\" spread=\"0.02\"/>\n"
    "        <uncertainty parameter=\"cgaxial\" distribution=\"normal\" spread=\"0.005\"/>\n"
    "        <uncertainty parameter=\"axialdrag\" distribution=\"lognormal\" spread=\"0.1\"/>\n"
    "        <uncertainty parameter=\"normalforce\" distribution=\"uniform\" spread=\"0.1\"/>\n"
    "        <uncertainty parameter=\"thrust\" distribution=\"normal\" spread=\"0.05\"/>\n"
    "        <uncertainty parameter=\"ignitiondelay\" distribution=\"normal\" spread=\"0.1\"/>\n"
    "        <uncertainty parameter=\"recoverydrag\" distribution=\"lognormal\" "
    "spread=\"0.15\"/>\n"
    "        <uncertainty parameter=\"deploymentdelay\" distribution=\"uniform\" "
    "spread=\"0.5\"/>\n"
    "      </landingdispersion>";

/// A design of the Estes Alpha III with one simulation for TEST_FCID_0 that has probeSettings().
struct ProbeDesign
{
    /// Declared first, destroyed last: the simulation keeps the store.
    QtRocket::Test::JavaTestPreferences preferences;
    std::unique_ptr<OpenRocketDocument> document;

    ProbeDesign()
    {
        QtRocket::Test::TestEstesAlphaIII alpha;
        QtRocket::Rocket&                 rocket = *alpha.rocket;
        document =
            QtRocket::OpenRocketDocumentFactory::createDocumentFromRocket(std::move(alpha.rocket));
        const auto simulation = std::make_shared<Simulation>(rocket, preferences.store);
        simulation->setName("Probe");
        simulation->setFlightConfigurationId(QtRocket::Test::testFcid(0));
        // OpenRocket's test preferences have the time step 0, which the loader refuses with a
        // warning ("Illegal time step defined, ignoring."); the example the probe saved has one.
        simulation->getOptions().setTimeStep(0.05);
        simulation->setLandingDispersionSettings(probeSettings());
        document->addSimulation(simulation);
    }

    /// The design as QtRocket saves it, without the simulation data (as the probe saved it).
    [[nodiscard]] std::string saved() const
    {
        QtRocket::StorageOptions options;
        options.setSaveSimulationData(false);
        WarningSet                warnings;
        QtRocket::ErrorSet        errors;
        const Result<std::string> text = QtRocket::OpenRocketSaver::save(
            *document, options, preferences.store, warnings, errors);
        EXPECT_TRUE(warnings.empty());
        return text.value_or(std::string{});
    }
};

/// One variant of the probe: what replaces the opening tag of <landingdispersion> (when
/// @c uncertainties is false) or everything between it and </landingdispersion>, and the
/// probe's line of the load.
struct ProbeVariant
{
    std::string_view label;
    bool             uncertainties;
    std::string_view replacement;
    std::string_view line;
};

/// The variants of MonteCarloScoutProbe.ork() with the lines of ork.txt (see above).
constexpr auto kProbeVariants = std::to_array<ProbeVariant>({
    {.label         = "missing seed",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="10">)",
     .line = "LOAD missing seed: settings=null warnings=Messages[Missing landing-dispersion seed, "
             "ignoring settings.]"},
    {.label         = "seed not int",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="10" seed="1.5">)",
     .line = "LOAD seed not int: settings=null warnings=Messages[Invalid landing-dispersion seed, "
             "ignoring settings.]"},
    {.label         = "seed with spaces",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs=" 10 " seed=" 7 ">)",
     .line          = "LOAD seed with spaces: runs=10 seed=7 uncertainties=13 warnings=Messages[]"},
    {.label         = "runs 1",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="1" seed="7">)",
     .line = "LOAD runs 1: settings=null warnings=Messages[Invalid landing-dispersion settings, "
             "ignoring.]"},
    {.label         = "runs 100001",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="100001" seed="7">)",
     .line =
         "LOAD runs 100001: settings=null warnings=Messages[Invalid landing-dispersion settings, "
         "ignoring.]"},
    {.label         = "seed too big",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="10" seed="2147483648">)",
     .line = "LOAD seed too big: settings=null warnings=Messages[Invalid landing-dispersion seed, "
             "ignoring settings.]"},
    {.label         = "seed +5",
     .uncertainties = false,
     .replacement   = R"(<landingdispersion runs="+10" seed="+5">)",
     .line          = "LOAD seed +5: runs=10 seed=5 uncertainties=13 warnings=Messages[]"},
    {.label         = "unknown parameter",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="gusts" distribution="normal" spread="1"/>)",
     .line = "LOAD unknown parameter: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty parameter or distribution, "
             "ignoring.]"},
    {.label         = "unknown distribution",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="windspeed" distribution="cauchy" spread="1"/>)",
     .line = "LOAD unknown distribution: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty parameter or distribution, "
             "ignoring.]"},
    {.label         = "spread text",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="windspeed" distribution="normal" spread="abc"/>)",
     .line = "LOAD spread text: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty spread, ignoring.]"},
    {.label         = "spread negative",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="windspeed" distribution="normal" spread="-1"/>)",
     .line          = "LOAD spread negative: runs=750 seed=-123456789 uncertainties=0 {} "
                      "warnings=Messages[Invalid landing-dispersion uncertainty, ignoring.]"},
    {.label         = "spread NaN",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="windspeed" distribution="normal" spread="NaN"/>)",
     .line          = "LOAD spread NaN: runs=750 seed=-123456789 uncertainties=0 {} "
                      "warnings=Messages[Invalid landing-dispersion uncertainty, ignoring.]"},
    {.label         = "spread Infinity",
     .uncertainties = true,
     .replacement =
         R"(<uncertainty parameter="windspeed" distribution="normal" spread="Infinity"/>)",
     .line = "LOAD spread Infinity: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty, ignoring.]"},
    {.label         = "spread 0",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="windspeed" distribution="normal" spread="0"/>)",
     .line = "LOAD spread 0: runs=750 seed=-123456789 uncertainties=0 {} warnings=Messages[]"},
    {.label         = "lognormal on angle",
     .uncertainties = true,
     .replacement =
         R"(<uncertainty parameter="winddirection" distribution="lognormal" spread="0.1"/>)",
     .line = "LOAD lognormal on angle: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty, ignoring.]"},
    {.label         = "duplicate parameter (last wins)",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="thrust" distribution="normal" spread="0.1"/>)"
                      R"(<uncertainty parameter="thrust" distribution="uniform" spread="0.2"/>)",
     .line = "LOAD duplicate parameter (last wins): runs=750 seed=-123456789 uncertainties=1 "
             "{THRUST=UncertaintySpec[distribution=UNIFORM, spread=0.2]} warnings=Messages[]"},
    {.label         = "upper case names",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="WIND_SPEED" distribution="NORMAL" spread="1"/>)",
     .line = "LOAD upper case names: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty parameter or distribution, "
             "ignoring.]"},
    {.label         = "missing spread",
     .uncertainties = true,
     .replacement   = R"(<uncertainty parameter="thrust" distribution="normal"/>)",
     .line = "LOAD missing spread: runs=750 seed=-123456789 uncertainties=0 {} "
             "warnings=Messages[Invalid landing-dispersion uncertainty spread, ignoring.]"},
    {.label         = "unknown child",
     .uncertainties = true,
     .replacement = R"(<foo/><uncertainty parameter="thrust" distribution="normal" spread="0.3"/>)",
     .line =
         "LOAD unknown child: runs=750 seed=-123456789 uncertainties=1 "
         "{THRUST=UncertaintySpec[distribution=NORMAL, spread=0.3]} warnings=Messages[Unknown "
         "landing-dispersion element 'foo', ignoring.,Simulation status unknown, assuming "
         "outdated.,Unknown attributes in element 'simulation', ignoring.,Unknown attributes in "
         "element 'simulations', ignoring.]"},
    {.label         = "spread 1e-3 and 0.1+0.2",
     .uncertainties = true,
     .replacement =
         R"(<uncertainty parameter="thrust" distribution="normal" spread="1e-3"/>)"
         R"(<uncertainty parameter="mass" distribution="normal" spread="0.30000000000000004"/>)"
         R"(<uncertainty parameter="totalmass" distribution="normal" )"
         R"(spread="0.30000000000000004"/>)",
     .line = "LOAD spread 1e-3 and 0.1+0.2: runs=750 seed=-123456789 uncertainties=2 "
             "{TOTAL_MASS=UncertaintySpec[distribution=NORMAL, spread=0.30000000000000004], "
             "THRUST=UncertaintySpec[distribution=NORMAL, spread=0.001]} warnings=Messages[Invalid "
             "landing-dispersion uncertainty parameter or distribution, ignoring.]"},
});

/// The uncertainties of @p settings as Java prints an EnumMap of UncertaintySpec records:
/// "{THRUST=UncertaintySpec[distribution=NORMAL, spread=0.3], ...}".
[[nodiscard]] std::string javaUncertainties(const MonteCarloSettings& settings)
{
    std::string text = "{";
    for (const auto& [parameter, uncertainty] : settings.getUncertainties())
    {
        text +=
            std::format("{}{}=UncertaintySpec[distribution={}, spread={}]",
                        text.size() > 1 ? ", " : "", QtRocket::monteCarloParameterName(parameter),
                        QtRocket::monteCarloDistributionName(uncertainty.distribution()),
                        QtRocket::Strings::javaDoubleToString(uncertainty.spread()));
    }
    return text + "}";
}

/// The probe's line of a load (MonteCarloScoutProbe.loadVariant()) of @p loaded, without the
/// number of threads.
[[nodiscard]] std::string probeLine(std::string_view label, const Result<LoadedDocument>& loaded)
{
    std::string line = std::format("LOAD {}: ", label);
    if (!loaded.has_value())
    {
        return line + "EXCEPTION " + loaded.error().toString();
    }
    const std::optional<MonteCarloSettings>& settings =
        loaded->document->getSimulation(0)->getLandingDispersionSettings();
    if (!settings.has_value())
    {
        line += "settings=null";
    }
    else
    {
        line += std::format("runs={} seed={} uncertainties={}", settings->getRunCount(),
                            settings->getSeed(), settings->getUncertainties().size());
        if (settings->getUncertainties().size() <= 3)
        {
            line += " " + javaUncertainties(*settings);
        }
    }
    return line + " warnings=" + loaded->warnings.toString();
}

/// Loads @p text in a new environment that finds every motor of the Alpha III.
[[nodiscard]] std::string probeLineOfLoad(std::string_view label, const std::string& text)
{
    QtRocket::Test::LoaderEnvironment environment;
    environment.findEveryMotor();
    const QtRocket::GeneralRocketLoader loader(environment.context());
    return probeLine(label, loader.load(QtRocket::stringToBytes(text)));
}

/// The lines of every variant whose load differs from the probe's, each followed by the probe's.
[[nodiscard]] Texts variantsThatDiffer(const std::string& saved)
{
    const std::size_t start = saved.find("<landingdispersion");
    const std::size_t open  = saved.find('>', start);
    const std::size_t end   = saved.find("</landingdispersion>", start);
    Texts             differ;
    for (const ProbeVariant& variant : kProbeVariants)
    {
        std::string text = saved;
        if (variant.uncertainties)
        {
            text.replace(open + 1, end - open - 1, variant.replacement);
        }
        else
        {
            text.replace(start, open + 1 - start, variant.replacement);
        }
        const std::string line = probeLineOfLoad(variant.label, text);
        if (line != variant.line)
        {
            differ.push_back(line + "\n  (OpenRocket: " + std::string(variant.line) + ")");
        }
    }
    return differ;
}

// QtRocket saves the probe's settings as OpenRocket saved them, right after </conditions>, and
// the save loads back with them and without a warning.
TEST(LandingDispersionProbe, SavesTheSettingsAsOpenRocket)
{
    const ProbeDesign design;
    const std::string saved = design.saved();
    EXPECT_TRUE(saved.contains("<openrocket version=\"1.11\""));
    EXPECT_TRUE(saved.contains(std::string("      </conditions>\n") + std::string(kProbeSaved)));
    EXPECT_EQ(probeLineOfLoad("as saved", saved),
              "LOAD as saved: runs=750 seed=-123456789 uncertainties=13 warnings=Messages[]");
}

// Every load of the probe gives OpenRocket's settings and warnings.
TEST(LandingDispersionProbe, LoadsTheTwentyVariantsAsOpenRocket)
{
    const ProbeDesign design;
    const std::string saved = design.saved();
    ASSERT_TRUE(saved.contains(kProbeSaved));
    EXPECT_EQ(variantsThatDiffer(saved), Texts{});
}

// ---- the settings of a loaded simulation ------------------------------------------------------

/// A fixture whose document has one simulation, loaded from a file with kElement.
class LoadedLandingDispersion : public ::testing::Test
{
protected:
    LoadedLandingDispersion()
    {
        SimulationsHandler handler(m_fixture.context());
        const HandlerRun   run =
            runHandler(handler, std::string("<simulations><simulation status='uptodate'>"
                                            "<name>Sim</name><conditions><configid>"
                                            "11111111-1111-1111-1111-111111111111</configid>"
                                            "</conditions>") +
                                    std::string(kElement) + "</simulation></simulations>");
        EXPECT_TRUE(run.result.has_value());
        EXPECT_EQ(run.texts(), Texts{});
        EXPECT_EQ(m_fixture.document().getSimulationCount(), 1U);
        // What the loader does when the document is read.
        m_fixture.document().clearUndo();
    }

    [[nodiscard]] OpenRocketDocument& document() noexcept { return m_fixture.document(); }
    /// The simulation of the document, looked up afresh: an undo may replace the object.
    [[nodiscard]] std::shared_ptr<Simulation> simulation()
    {
        return m_fixture.document().getSimulation(0);
    }

private:
    SimulationFixture m_fixture;
};

TEST_F(LoadedLandingDispersion, TheSimulationHasTheSettingsOfTheFile)
{
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == expectedSettings());
}

// The settings are kept through every way a simulation is copied.
TEST_F(LoadedLandingDispersion, TheSettingsAreKeptThroughCopies)
{
    const std::shared_ptr<Simulation> loaded = simulation();
    EXPECT_TRUE(loaded->copy()->getLandingDispersionSettings() == expectedSettings());
    EXPECT_TRUE(loaded->clone()->getLandingDispersionSettings() == expectedSettings());
    EXPECT_TRUE(loaded->cloneForUndo()->getLandingDispersionSettings() == expectedSettings());
    EXPECT_TRUE(loaded->duplicateForIndependentSimulation()->getLandingDispersionSettings() ==
                expectedSettings());
    // A copy is equal to the simulation, and no longer when its settings differ.
    const std::unique_ptr<Simulation> copy = loaded->copy();
    EXPECT_TRUE(*copy == *loaded);
    copy->setLandingDispersionSettings(std::nullopt);
    EXPECT_FALSE(*copy == *loaded);
}

// An undo brings back the settings a change took away, into the same simulation object.
TEST_F(LoadedLandingDispersion, AnUndoBringsBackSettingsThatWereRemoved)
{
    const std::shared_ptr<Simulation> loaded = simulation();
    document().addUndoPosition("Remove landing dispersion");
    loaded->setLandingDispersionSettings(std::nullopt);
    EXPECT_FALSE(simulation()->getLandingDispersionSettings().has_value());
    EXPECT_TRUE(document().isUndoAvailable());

    document().undo();
    EXPECT_EQ(simulation(), loaded);
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == expectedSettings());

    document().redo();
    EXPECT_FALSE(simulation()->getLandingDispersionSettings().has_value());
}

// An undo brings back changed settings as they were.
TEST_F(LoadedLandingDispersion, AnUndoBringsBackSettingsThatWereChanged)
{
    document().addUndoPosition("Change landing dispersion");
    const MonteCarloSettings changed =
        MonteCarloSettings::builder(12345)
            .runCount(500)
            .uncertainty(MonteCarloParameter::WIND_SPEED, MonteCarloDistribution::NORMAL, 0.5)
            .uncertainty(MonteCarloParameter::TOTAL_MASS, MonteCarloDistribution::LOG_NORMAL, 0.02)
            .uncertainty(MonteCarloParameter::THRUST, MonteCarloDistribution::NORMAL, 1)
            .build()
            .value();
    simulation()->setLandingDispersionSettings(changed);
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == changed);

    document().undo();
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == expectedSettings());
    document().redo();
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == changed);
}

// An undo that brings back a deleted simulation makes a new object, which has the settings.
TEST_F(LoadedLandingDispersion, AnUndoOfADeletionBringsBackTheSimulationWithItsSettings)
{
    const std::shared_ptr<Simulation> loaded = simulation();
    document().addUndoPosition("Delete simulation");
    document().removeSimulation(*loaded);
    ASSERT_EQ(document().getSimulationCount(), 0U);

    document().undo();
    ASSERT_EQ(document().getSimulationCount(), 1U);
    EXPECT_NE(simulation(), loaded);
    EXPECT_EQ(simulation()->getName(), "Sim");
    EXPECT_TRUE(simulation()->getLandingDispersionSettings() == expectedSettings());
}

}  // namespace
