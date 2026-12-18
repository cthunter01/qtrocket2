#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/AbstractSimulationExtension.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Config.h"
#include "rocket/TestRockets.h"

// The window's Monte Carlo cache (OpenRocket's LandingDispersionAnalysisCache): which result a
// simulation finds, for which settings, and what makes it invalid. Port of swing's
// LandingDispersionAnalysisCacheTest, with QtRocket's additions (the 4-ulp rule, simulations that
// have gone, the flight configuration, put()'s refusals).

namespace QtRocket::Gui
{

namespace
{

using LandingDispersionAnalysisCacheTest = Gui::Test::GuiTest;
using Cache                              = LandingDispersionAnalysisCache;

/// The settings of the Java test: 2 runs, the seed @p seed, AXIAL_DRAG NORMAL with
/// @p axialDragSpread (Java's settings(seed, threadCount, axialDragSpread) without the thread
/// count, which QtRocket's settings do not have).
[[nodiscard]] MonteCarloSettings cacheSettings(std::int32_t seed, double axialDragSpread)
{
    auto built = MonteCarloSettings::builder(seed)
                     .runCount(2)
                     .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL,
                                  axialDragSpread)
                     .build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(seed).build().value();
    }
    return *built;
}

/// Java's result(settings): new MonteCarloResult(settings, null, List.of(), 0), with a nominal
/// run that landed nowhere in place of Java's null.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> cacheResult(
    const MonteCarloSettings& settings)
{
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(settings.getSeed()), {},
                                      std::numeric_limits<double>::quiet_NaN(),
                                      std::numeric_limits<double>::quiet_NaN(), std::nullopt);
    return std::make_shared<const MonteCarloResult>(settings, nominal,
                                                    std::vector<MonteCarloRunResult>{}, 0);
}

/// The double @p count ulps above @p value.
[[nodiscard]] double ulpsAbove(double value, int count)
{
    double above = value;
    for (int step = 0; step < count; ++step)
    {
        above = std::nextafter(above, std::numeric_limits<double>::infinity());
    }
    return above;
}

/// Java's TestExtension: safe for an analysis, its configuration one Integer "Value".
class ValueExtension final : public AbstractSimulationExtension
{
public:
    ValueExtension() : AbstractSimulationExtension("test.ValueExtension", "Value extension") { }

    [[nodiscard]] bool isMonteCarloSafe() const override { return true; }

    void initialize(SimulationConditions& /*conditions*/) override { }

    [[nodiscard]] std::unique_ptr<SimulationExtension> clone() const override
    {
        return std::make_unique<ValueExtension>(*this);
    }

    void setValue(int value)
    {
        Config config;
        config.put("Value", value);
        setConfig(config);
    }
};

/// The Estes Alpha III of OpenRocket's TestRockets and a simulation of it (Java's
/// new Simulation(TestRockets.makeEstesAlphaIII())).
struct AlphaSimulation
{
    QtRocket::Test::TestEstesAlphaIII alpha;
    std::shared_ptr<Simulation>       simulation = std::make_shared<Simulation>(*alpha.rocket);
};

// Port of LandingDispersionAnalysisCacheTest.testResultRequiresMatchingAnalysisSettings.
TEST_F(LandingDispersionAnalysisCacheTest, ResultRequiresMatchingAnalysisSettings)
{
    const AlphaSimulation    scene;
    Cache                    cache;
    const MonteCarloSettings settings = cacheSettings(12345, 0.1);
    const auto               result   = cacheResult(settings);
    cache.put(scene.simulation, result);

    EXPECT_EQ(cache.get(*scene.simulation, settings), result);
    // Distinct simulation objects must not share a cached result.
    const Simulation other(*scene.alpha.rocket);
    EXPECT_EQ(cache.get(other, settings), nullptr);
    // Java: the worker count is not a dispersion definition; here the settings have none, so the
    // same settings built again are the definition.
    EXPECT_EQ(cache.get(*scene.simulation, cacheSettings(12345, 0.1)), result);
    EXPECT_EQ(cache.get(*scene.simulation, cacheSettings(54321, 0.1)), nullptr);
    EXPECT_EQ(cache.get(*scene.simulation, cacheSettings(12345, 0.2)), nullptr);
    // A settings mismatch hides but does not discard an otherwise valid result.
    EXPECT_EQ(cache.get(*scene.simulation), result);
}

// Port of LandingDispersionAnalysisCacheTest.testSimulationOptionChangeInvalidatesResult.
TEST_F(LandingDispersionAnalysisCacheTest, SimulationOptionChangeInvalidatesResult)
{
    const AlphaSimulation scene;
    Cache                 cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(12345, 0.1)));

    // launchIntoWind is deliberately checked even though Java's SimulationOptions.equals omits it
    // (QtRocket's operator== has it: OpenRocket bug 29).
    SimulationOptions& options = scene.simulation->getOptions();
    options.setLaunchIntoWind(!options.getLaunchIntoWind());

    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

// Port of LandingDispersionAnalysisCacheTest.testRocketChangeInvalidatesResult.
TEST_F(LandingDispersionAnalysisCacheTest, RocketChangeInvalidatesResult)
{
    const AlphaSimulation scene;
    Cache                 cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(12345, 0.1)));

    scene.simulation->getRocket().setName("Modified rocket");

    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

// Port of LandingDispersionAnalysisCacheTest.testExtensionConfigurationChangeInvalidatesResult.
TEST_F(LandingDispersionAnalysisCacheTest, ExtensionConfigurationChangeInvalidatesResult)
{
    const AlphaSimulation scene;
    const auto            extension = std::make_shared<ValueExtension>();
    extension->setValue(1);
    scene.simulation->getSimulationExtensions().push_back(extension);
    Cache cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(12345, 0.1)));

    extension->setValue(2);

    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

TEST_F(LandingDispersionAnalysisCacheTest, AnInvalidResultIsDroppedForGood)
{
    const AlphaSimulation scene;
    const auto            extension = std::make_shared<ValueExtension>();
    extension->setValue(1);
    scene.simulation->getSimulationExtensions().push_back(extension);
    Cache cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(12345, 0.1)));
    EXPECT_EQ(cache.size(), 1U);

    extension->setValue(2);
    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
    EXPECT_EQ(cache.size(), 0U);
    // Undoing the change does not bring the result back (Java's iterator.remove()).
    extension->setValue(1);
    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

TEST_F(LandingDispersionAnalysisCacheTest, AnotherFlightConfigurationInvalidatesResult)
{
    const AlphaSimulation scene;
    Cache                 cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(12345, 0.1)));
    ASSERT_NE(cache.get(*scene.simulation), nullptr);

    scene.simulation->setFlightConfigurationId(QtRocket::Test::testFcid(1));

    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

TEST_F(LandingDispersionAnalysisCacheTest, ASimulationThatHasGoneTakesItsResultWithIt)
{
    QtRocket::Test::TestEstesAlphaIII alpha;
    Cache                             cache;
    auto                              gone = std::make_shared<Simulation>(*alpha.rocket);
    cache.put(gone, cacheResult(cacheSettings(1, 0.1)));
    gone.reset();
    EXPECT_EQ(cache.size(), 1U);

    const auto kept = std::make_shared<Simulation>(*alpha.rocket);
    EXPECT_EQ(cache.get(*kept), nullptr);
    EXPECT_EQ(cache.size(), 0U);
}

TEST_F(LandingDispersionAnalysisCacheTest, PutReplacesTheSimulationsResult)
{
    const AlphaSimulation scene;
    Cache                 cache;
    const auto            first  = cacheResult(cacheSettings(1, 0.1));
    const auto            second = cacheResult(cacheSettings(2, 0.1));
    cache.put(scene.simulation, first);
    cache.put(scene.simulation, second);
    EXPECT_EQ(cache.size(), 1U);
    EXPECT_EQ(cache.get(*scene.simulation), second);

    cache.clear();
    EXPECT_EQ(cache.get(*scene.simulation), nullptr);
}

TEST_F(LandingDispersionAnalysisCacheTest, PutRefusesNothing)
{
    const AlphaSimulation scene;
    Cache                 cache;
    EXPECT_THROW(cache.put(nullptr, cacheResult(cacheSettings(1, 0.1))), BugError);
    EXPECT_THROW(cache.put(scene.simulation, nullptr), BugError);
    EXPECT_EQ(cache.size(), 0U);
}

TEST_F(LandingDispersionAnalysisCacheTest, NoSettingsFindNothing)
{
    const AlphaSimulation scene;
    Cache                 cache;
    cache.put(scene.simulation, cacheResult(cacheSettings(1, 0.1)));
    EXPECT_EQ(cache.get(*scene.simulation, std::optional<MonteCarloSettings>()), nullptr);
    EXPECT_NE(cache.get(*scene.simulation, std::optional(cacheSettings(1, 0.1))), nullptr);
    EXPECT_FALSE(Cache::settingsMatch(std::nullopt, std::optional(cacheSettings(1, 0.1))));
    EXPECT_FALSE(Cache::settingsMatch(std::optional(cacheSettings(1, 0.1)), std::nullopt));
}

TEST_F(LandingDispersionAnalysisCacheTest, SpreadsMatchWithinFourUlps)
{
    // Java's sameSpread(): 4 * Math.max(Math.ulp(first), Math.ulp(second)).
    const double spread = 0.1;
    const double fourUp = ulpsAbove(spread, 4);
    const double fiveUp = ulpsAbove(spread, 5);
    EXPECT_TRUE(Cache::settingsMatch(cacheSettings(1, spread), cacheSettings(1, fourUp)));
    EXPECT_FALSE(cacheSettings(1, spread) == cacheSettings(1, fourUp));
    EXPECT_FALSE(Cache::settingsMatch(cacheSettings(1, spread), cacheSettings(1, fiveUp)));
    // The run count, the seed and the distribution count too.
    EXPECT_FALSE(Cache::settingsMatch(cacheSettings(1, spread), cacheSettings(2, spread)));
    auto otherDistribution =
        MonteCarloSettings::builder(1)
            .runCount(2)
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::UNIFORM, spread)
            .build();
    ASSERT_TRUE(otherDistribution.has_value());
    EXPECT_FALSE(Cache::settingsMatch(cacheSettings(1, spread), *otherDistribution));
    auto moreRuns =
        MonteCarloSettings::builder(1)
            .runCount(3)
            .uncertainty(MonteCarloParameter::AXIAL_DRAG, MonteCarloDistribution::NORMAL, spread)
            .build();
    ASSERT_TRUE(moreRuns.has_value());
    EXPECT_FALSE(Cache::settingsMatch(cacheSettings(1, spread), *moreRuns));
}

}  // namespace

}  // namespace QtRocket::Gui
