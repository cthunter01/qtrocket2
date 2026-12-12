#include "QtRocket/optimization/StabilityParameter.h"

#include <array>
#include <cmath>
#include <format>
#include <memory>
#include <stop_token>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/ComponentModifier.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "optimization/RocketOptimizationTestSupport.h"
#include "unit/DefaultUnitsGuard.h"

// The values are those of the probe rocket-optimization (tools/openrocket-probes, its POINT and
// STABILITY lines): OpenRocket's StabilityParameter of "A simple model rocket" at points of its
// fin set's height and nose cone's length, and of four other examples as they load. A value goes
// through transcendental functions (the worst CP): relative 1e-9; the modified dimensions are
// + - * / of the modifiers' ranges: exact.

namespace
{

using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::StabilityParameter;
using QtRocket::UnitGroupId;
using QtRocket::Test::loadSimpleModelRocketOptimization;
using QtRocket::Test::relativelyEqualOptimizationValue;
using QtRocket::Test::simpleModelRocketCopyAt;
using QtRocket::Test::SimpleModelRocketOptimization;

constexpr double kRelative = 1e-9;

/// The default Mach number of the CP (the probe's preferences: 0.3).
[[nodiscard]] double defaultMach()
{
    const QtRocket::InMemoryPreferences preferences;
    return preferences.getDefaultMach();
}

/// The probe's line for a point of "A simple model rocket": the scaled height and length, the
/// dimensions they give, and the relative and the absolute stability.
struct StabilityPin
{
    double height;
    double length;
    double heightValue;
    double lengthValue;
    double relative;
    double absolute;
};

constexpr std::array<StabilityPin, 8> kSimpleModelRocketPins{{
    {.height      = 1.0 / 3.0,
     .length      = 1.0 / 3.0,
     .heightValue = 0.03,
     .lengthValue = 0.1,
     .relative    = 3.303570447461426,
     .absolute    = 0.08258926118653565},
    {.height      = 0.0,
     .length      = 0.0,
     .heightValue = 0.015,
     .lengthValue = 0.05,
     .relative    = 0.8300316438672728,
     .absolute    = 0.02075079109668182},
    {.height      = 1.0,
     .length      = 1.0,
     .heightValue = 0.06,
     .lengthValue = 0.2,
     .relative    = 5.087568473129744,
     .absolute    = 0.1271892118282436},
    {.height      = 0.0,
     .length      = 1.0,
     .heightValue = 0.015,
     .lengthValue = 0.2,
     .relative    = 1.8318599097630828,
     .absolute    = 0.04579649774407707},
    {.height      = 1.0,
     .length      = 0.0,
     .heightValue = 0.06,
     .lengthValue = 0.05,
     .relative    = 3.33392451110045,
     .absolute    = 0.08334811277751125},
    {.height      = 0.08333333333333337,
     .length      = 0.3333333333333333,
     .heightValue = 0.018750000000000003,
     .lengthValue = 0.1,
     .relative    = 2.038028435665886,
     .absolute    = 0.050950710891647155},
    {.height      = 0.5,
     .length      = 0.25,
     .heightValue = 0.0375,
     .lengthValue = 0.08750000000000001,
     .relative    = 3.50176148339797,
     .absolute    = 0.08754403708494926},
    {.height      = -0.25,
     .length      = 0.5,
     .heightValue = 0.00375,
     .lengthValue = 0.125,
     .relative    = -5.466340561007641,
     .absolute    = -0.13665851402519102},
}};

/// The value of @p parameter for @p simulation; NaN, and a failure, when it gives an Error.
[[nodiscard]] double stabilityOf(const StabilityParameter& parameter, const Simulation& simulation)
{
    const Result<double> value = parameter.computeValue(simulation, std::stop_token{});
    if (!value.has_value())
    {
        ADD_FAILURE() << value.error().message;
        return std::nan("");
    }
    return *value;
}

/// Whether the copy of @p rocket at @p pin has the pin's dimensions and stabilities.
[[nodiscard]] testing::AssertionResult matchesStabilityPin(
    const SimpleModelRocketOptimization& rocket, const StabilityPin& pin)
{
    const std::unique_ptr<Simulation> copy =
        simpleModelRocketCopyAt(rocket, pin.height, pin.length);
    const double height = rocket.height->getCurrentSIValue(*copy).value_or(std::nan(""));
    const double length = rocket.length->getCurrentSIValue(*copy).value_or(std::nan(""));
    if (height != pin.heightValue || length != pin.lengthValue)
    {
        return testing::AssertionFailure()
               << std::format("at ({}, {}): the state [{}, {}], not [{}, {}]", pin.height,
                              pin.length, height, length, pin.heightValue, pin.lengthValue);
    }
    const StabilityParameter relative(false, defaultMach());
    const StabilityParameter absolute(true, defaultMach());
    if (const testing::AssertionResult same =
            relativelyEqualOptimizationValue(pin.relative, stabilityOf(relative, *copy), kRelative);
        !same)
    {
        return testing::AssertionFailure()
               << std::format("at ({}, {}): relative ", pin.height, pin.length) << same.message();
    }
    if (const testing::AssertionResult same =
            relativelyEqualOptimizationValue(pin.absolute, stabilityOf(absolute, *copy), kRelative);
        !same)
    {
        return testing::AssertionFailure()
               << std::format("at ({}, {}): absolute ", pin.height, pin.length) << same.message();
    }
    return testing::AssertionSuccess();
}

/// Whether every pin of "A simple model rocket" holds.
[[nodiscard]] testing::AssertionResult matchesSimpleModelRocketPins(
    const SimpleModelRocketOptimization& rocket)
{
    for (const StabilityPin& pin : kSimpleModelRocketPins)
    {
        if (const testing::AssertionResult matched = matchesStabilityPin(rocket, pin); !matched)
        {
            return matched;
        }
    }
    return testing::AssertionSuccess();
}

/// The probe's STABILITY line of an example as it loads (its first simulation).
struct DesignPin
{
    std::string_view file;
    double           relative;
    double           absolute;
};

constexpr std::array<DesignPin, 4> kDesignPins{{
    {.file     = "Pods--airframes and winglets.ork",
     .relative = 2.0294648001445537,
     .absolute = 0.06830163784886495},
    {.file     = "Parallel booster staging.ork",
     .relative = 2.7943829068280537,
     .absolute = 0.16040875638355756},
    {.file     = "Clustered motors.ork",
     .relative = 1.989812171866859,
     .absolute = 0.10943966945267725},
    {.file     = "Two stage high power rocket.ork",
     .relative = 2.2440622042207217,
     .absolute = 0.2279967199488253},
}};

/// Whether the first simulation of the example of @p pin has the pin's stabilities.
[[nodiscard]] testing::AssertionResult matchesDesignPin(const DesignPin& pin)
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(pin.file);
    if (example == nullptr)
    {
        return testing::AssertionFailure() << "no example " << pin.file;
    }
    const Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() == 0)
    {
        return testing::AssertionFailure() << pin.file << " did not load";
    }
    const std::unique_ptr<Simulation> copy =
        loaded->document->getSimulation(0)->duplicateForIndependentSimulation();
    const testing::AssertionResult relative = relativelyEqualOptimizationValue(
        pin.relative, stabilityOf(StabilityParameter(false, defaultMach()), *copy), kRelative);
    const testing::AssertionResult absolute = relativelyEqualOptimizationValue(
        pin.absolute, stabilityOf(StabilityParameter(true, defaultMach()), *copy), kRelative);
    if (!relative || !absolute)
    {
        return testing::AssertionFailure() << pin.file << ": relative " << relative.message()
                                           << ", absolute " << absolute.message();
    }
    return testing::AssertionSuccess();
}

// The probe's "mach=0.3": the default Mach number the tests pass, as the caller passes
// Preferences::getDefaultMach().
TEST(StabilityParameter, TheProbesMachIsTheDefault)
{
    EXPECT_EQ(defaultMach(), 0.3);
}

// The probe's PARAMETERS lines (StabilityParameter.java:344-346, 395-401): "Stability (" and the
// default unit of the group and ")".
TEST(StabilityParameter, IsNamedWithTheDefaultUnit)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    const StabilityParameter                relative(false, 0.3);
    const StabilityParameter                absolute(true, 0.3);
    EXPECT_EQ(relative.getName(), "Stability (cal)");
    EXPECT_EQ(relative.getNameKey(), "StabilityParameter.name");
    EXPECT_EQ(relative.getNameSuffix(), " (cal)");
    EXPECT_EQ(relative.getUnitGroup(), UnitGroupId::STABILITY_CALIBERS);
    EXPECT_FALSE(relative.isAbsolute());
    EXPECT_EQ(absolute.getName(), "Stability (cm)");
    EXPECT_EQ(absolute.getNameSuffix(), " (cm)");
    EXPECT_EQ(absolute.getUnitGroup(), UnitGroupId::LENGTH);
    EXPECT_TRUE(absolute.isAbsolute());
    EXPECT_EQ(absolute.getMach(), 0.3);
    ASSERT_TRUE(QtRocket::unitGroup(UnitGroupId::LENGTH).setDefaultUnit("in"));
    EXPECT_EQ(absolute.getName(), "Stability (in)");
}

// The probe's POINT lines: the stability of the evaluation copies of "A simple model rocket".
TEST(StabilityParameter, IsOpenRocketsAtPointsOfASimpleModelRocket)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    EXPECT_TRUE(matchesSimpleModelRocketPins(*rocket));
}

// The probe's STABILITY lines of four examples: pods, boosters, a cluster and two stages (the
// diameter over the active instances).
TEST(StabilityParameter, IsOpenRocketsForExamplesWithPodsBoostersAndStages)
{
    for (const DesignPin& pin : kDesignPins)
    {
        EXPECT_TRUE(matchesDesignPin(pin));
    }
}

// The parameter computes from the simulation it is given and changes nothing of it.
TEST(StabilityParameter, ChangesNothingOfTheSimulation)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const std::shared_ptr<QtRocket::FlightData> stored = rocket->simulation->getSimulatedData();
    const StabilityParameter                    relative(false, defaultMach());
    EXPECT_TRUE(relativelyEqualOptimizationValue(
        kSimpleModelRocketPins[0].relative, stabilityOf(relative, *rocket->simulation), kRelative));
    EXPECT_EQ(rocket->simulation->getSimulatedData(), stored);
    EXPECT_EQ(rocket->height->getCurrentSIValue(*rocket->simulation).value_or(0.0), 0.03);
}

}  // namespace
