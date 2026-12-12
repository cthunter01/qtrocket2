#include "QtRocket/optimization/StabilityDomain.h"

#include <array>
#include <cstddef>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/IdentitySimulationDomain.h"
#include "QtRocket/optimization/SimulationDomain.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenExamples.h"
#include "optimization/RocketOptimizationTestSupport.h"
#include "unit/DefaultUnitsGuard.h"

// The values are those of the probe rocket-optimization (tools/openrocket-probes, its DOMAIN
// lines): OpenRocket's StabilityDomain with eight sets of limits at points of "A simple model
// rocket" and for four other examples as they load. The stabilities go through transcendental
// functions (the worst CP), and a distance is a difference of one with a limit: relative 1e-9; a
// distance of 0 is exact (no limit was passed). The references are in the default units of the
// probe, cm and cal (UnitGroup.java's defaults).

namespace
{

using QtRocket::IdentitySimulationDomain;
using QtRocket::Result;
using QtRocket::Simulation;
using QtRocket::SimulationDomain;
using QtRocket::StabilityDomain;
using QtRocket::Test::loadSimpleModelRocketOptimization;
using QtRocket::Test::relativelyEqualOptimizationValue;
using QtRocket::Test::simpleModelRocketCopyAt;
using QtRocket::Test::SimpleModelRocketOptimization;

constexpr double kRelative = 1e-9;
constexpr double kMach     = 0.3;
constexpr double kNoLimit  = std::numeric_limits<double>::quiet_NaN();

/// A domain of the probe, and whether its reference is the absolute stability (in cm).
struct ProbeDomain
{
    std::string_view name;
    StabilityDomain  domain;
    bool             absoluteReference;
};

/// The probe's eight stability domains, in its order.
[[nodiscard]] std::array<ProbeDomain, 8> probeDomains()
{
    return {{
        {.name              = "min 1 cal",
         .domain            = StabilityDomain(1, false, kNoLimit, false, kMach),
         .absoluteReference = false},
        {.name              = "max 3 cal",
         .domain            = StabilityDomain(kNoLimit, false, 3, false, kMach),
         .absoluteReference = false},
        {.name              = "min 0.02 m max 0.08 m",
         .domain            = StabilityDomain(0.02, true, 0.08, true, kMach),
         .absoluteReference = true},
        {.name              = "min 1 cal max 0.08 m",
         .domain            = StabilityDomain(1, false, 0.08, true, kMach),
         .absoluteReference = false},
        {.name              = "min 0.02 m max 3 cal",
         .domain            = StabilityDomain(0.02, true, 3, false, kMach),
         .absoluteReference = false},
        {.name              = "min 4 cal max 5 cal",
         .domain            = StabilityDomain(4, false, 5, false, kMach),
         .absoluteReference = false},
        {.name              = "none relative",
         .domain            = StabilityDomain(kNoLimit, false, kNoLimit, false, kMach),
         .absoluteReference = false},
        {.name              = "none absolute",
         .domain            = StabilityDomain(kNoLimit, true, kNoLimit, true, kMach),
         .absoluteReference = true},
    }};
}

/// The probe's DOMAIN lines of one simulation: its relative and absolute stability (the
/// references) and the distances of the first six domains (the last two are always 0).
struct DomainPin
{
    double                relative;
    double                absolute;
    std::array<double, 6> distances;
};

/// A point of "A simple model rocket" (the scaled height and length) with its pin.
struct PointPin
{
    double    height;
    double    length;
    DomainPin pin;
};

constexpr std::array<PointPin, 8> kSimpleModelRocketPins{{
    {.height = 1.0 / 3.0,
     .length = 1.0 / 3.0,
     .pin    = {.relative  = 3.303570447461426,
                .absolute  = 0.08258926118653565,
                .distances = {0.0, 0.3035704474614258, 0.0025892611865356435, 0.0025892611865356435,
                              0.3035704474614258, 0.6964295525385742}}},
    {.height = 0.0,
     .length = 0.0,
     .pin    = {.relative  = 0.8300316438672728,
                .absolute  = 0.02075079109668182,
                .distances = {0.1699683561327272, 0.0, 0.0, 0.1699683561327272, 0.0,
                              3.169968356132727}}},
    {.height = 1.0,
     .length = 1.0,
     .pin    = {.relative  = 5.087568473129744,
                .absolute  = 0.1271892118282436,
                .distances = {0.0, 2.0875684731297444, 0.04718921182824361, 0.04718921182824361,
                              2.0875684731297444, 0.08756847312974436}}},
    {.height = 0.0,
     .length = 1.0,
     .pin    = {.relative  = 1.8318599097630828,
                .absolute  = 0.04579649774407707,
                .distances = {0.0, 0.0, 0.0, 0.0, 0.0, 2.1681400902369172}}},
    {.height = 1.0,
     .length = 0.0,
     .pin    = {.relative  = 3.33392451110045,
                .absolute  = 0.08334811277751125,
                .distances = {0.0, 0.33392451110045007, 0.00334811277751125, 0.00334811277751125,
                              0.33392451110045007, 0.6660754888995499}}},
    {.height = 0.08333333333333337,
     .length = 0.3333333333333333,
     .pin    = {.relative  = 2.038028435665886,
                .absolute  = 0.050950710891647155,
                .distances = {0.0, 0.0, 0.0, 0.0, 0.0, 1.9619715643341138}}},
    {.height = 0.5,
     .length = 0.25,
     .pin    = {.relative  = 3.50176148339797,
                .absolute  = 0.08754403708494926,
                .distances = {0.0, 0.5017614833979702, 0.007544037084949259, 0.007544037084949259,
                              0.5017614833979702, 0.4982385166020298}}},
    {.height = -0.25,
     .length = 0.5,
     .pin    = {.relative  = -5.466340561007641,
                .absolute  = -0.13665851402519102,
                .distances = {6.466340561007641, 0.0, 0.15665851402519101, 6.466340561007641,
                              0.15665851402519101, 9.466340561007641}}},
}};

/// An example as it loads, with its pin.
struct DesignPin
{
    std::string_view file;
    DomainPin        pin;
};

constexpr std::array<DesignPin, 4> kDesignPins{{
    {.file = "Pods--airframes and winglets.ork",
     .pin  = {.relative  = 2.0294648001445537,
              .absolute  = 0.06830163784886495,
              .distances = {0.0, 0.0, 0.0, 0.0, 0.0, 1.9705351998554463}}},
    {.file = "Parallel booster staging.ork",
     .pin  = {.relative  = 2.7943829068280537,
              .absolute  = 0.16040875638355756,
              .distances = {0.0, 0.0, 0.08040875638355756, 0.08040875638355756, 0.0,
                            1.2056170931719463}}},
    {.file = "Clustered motors.ork",
     .pin  = {.relative  = 1.989812171866859,
              .absolute  = 0.10943966945267725,
              .distances = {0.0, 0.0, 0.029439669452677245, 0.029439669452677245, 0.0,
                            2.010187828133141}}},
    {.file = "Two stage high power rocket.ork",
     .pin  = {.relative  = 2.2440622042207217,
              .absolute  = 0.2279967199488253,
              .distances = {0.0, 0.0, 0.1479967199488253, 0.1479967199488253, 0.0,
                            1.7559377957792783}}},
}};

/// Whether @p domain gives @p simulation the distance @p distance and the reference @p reference
/// in the unit @p unit.
[[nodiscard]] testing::AssertionResult hasDistance(const ProbeDomain& domain,
                                                   const Simulation& simulation, double distance,
                                                   double reference, std::string_view unit)
{
    const SimulationDomain::Distance actual = domain.domain.getDistanceToDomain(simulation);
    if (const testing::AssertionResult same =
            relativelyEqualOptimizationValue(distance, actual.distance, kRelative);
        !same)
    {
        return testing::AssertionFailure() << domain.name << ": distance " << same.message();
    }
    if (!actual.reference.has_value())
    {
        return testing::AssertionFailure() << domain.name << ": no reference";
    }
    if (const testing::AssertionResult same =
            relativelyEqualOptimizationValue(reference, actual.reference->getValue(), kRelative);
        !same)
    {
        return testing::AssertionFailure() << domain.name << ": reference " << same.message();
    }
    if (actual.reference->getUnit().getUnit() != unit)
    {
        return testing::AssertionFailure()
               << domain.name << ": the reference in " << actual.reference->getUnit().getUnit();
    }
    return testing::AssertionSuccess();
}

/// Whether the eight domains give @p simulation what @p pin says.
[[nodiscard]] testing::AssertionResult matchesDomainPin(const Simulation& simulation,
                                                        const DomainPin&  pin)
{
    const std::array<ProbeDomain, 8> domains = probeDomains();
    for (std::size_t i = 0; i < domains.size(); i++)
    {
        const double distance  = i < pin.distances.size() ? pin.distances.at(i) : 0.0;
        const bool   absolute  = domains.at(i).absoluteReference;
        const double reference = absolute ? pin.absolute : pin.relative;
        if (const testing::AssertionResult matched = hasDistance(
                domains.at(i), simulation, distance, reference, absolute ? "cm" : "cal");
            !matched)
        {
            return matched;
        }
    }
    return testing::AssertionSuccess();
}

/// Whether every point of "A simple model rocket" matches its pin.
[[nodiscard]] testing::AssertionResult matchesSimpleModelRocketPins(
    const SimpleModelRocketOptimization& rocket)
{
    for (const PointPin& point : kSimpleModelRocketPins)
    {
        const std::unique_ptr<Simulation> copy =
            simpleModelRocketCopyAt(rocket, point.height, point.length);
        if (const testing::AssertionResult matched = matchesDomainPin(*copy, point.pin); !matched)
        {
            return testing::AssertionFailure()
                   << std::format("at ({}, {}): ", point.height, point.length) << matched.message();
        }
    }
    return testing::AssertionSuccess();
}

/// Whether the first simulation of the example of @p design matches its pin.
[[nodiscard]] testing::AssertionResult matchesDesignPin(const DesignPin& design)
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(design.file);
    if (example == nullptr)
    {
        return testing::AssertionFailure() << "no example " << design.file;
    }
    const Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenExample(*example);
    if (!loaded.has_value() || loaded->document->getSimulationCount() == 0)
    {
        return testing::AssertionFailure() << design.file << " did not load";
    }
    const std::unique_ptr<Simulation> copy =
        loaded->document->getSimulation(0)->duplicateForIndependentSimulation();
    if (const testing::AssertionResult matched = matchesDomainPin(*copy, design.pin); !matched)
    {
        return testing::AssertionFailure() << design.file << ": " << matched.message();
    }
    return testing::AssertionSuccess();
}

TEST(StabilityDomain, KeepsItsLimits)
{
    const StabilityDomain domain(1.5, false, 0.08, true, 0.7);
    EXPECT_EQ(domain.getMinimum(), 1.5);
    EXPECT_FALSE(domain.isMinAbsolute());
    EXPECT_EQ(domain.getMaximum(), 0.08);
    EXPECT_TRUE(domain.isMaxAbsolute());
    EXPECT_EQ(domain.getMach(), 0.7);
}

// The probe's DOMAIN lines at the points of "A simple model rocket": in, below the minimum and
// above the maximum of relative, absolute and mixed limits, and without limits.
TEST(StabilityDomain, IsOpenRocketsAtPointsOfASimpleModelRocket)
{
    const QtRocket::Test::DefaultUnitsGuard              guard;
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    EXPECT_TRUE(matchesSimpleModelRocketPins(*rocket));
}

// The probe's DOMAIN lines of four examples: pods, boosters, a cluster and two stages (the
// diameter over the active components).
TEST(StabilityDomain, IsOpenRocketsForExamplesWithPodsBoostersAndStages)
{
    const QtRocket::Test::DefaultUnitsGuard guard;
    for (const DesignPin& design : kDesignPins)
    {
        EXPECT_TRUE(matchesDesignPin(design));
    }
}

// IdentitySimulationDomain.java:16-18: every simulation is in it, at the distance -1, without a
// reference (the probe's "identity" lines).
TEST(IdentitySimulationDomain, IncludesEverySimulation)
{
    const std::unique_ptr<SimpleModelRocketOptimization> rocket =
        loadSimpleModelRocketOptimization();
    ASSERT_NE(rocket, nullptr);
    const SimulationDomain::Distance distance =
        IdentitySimulationDomain().getDistanceToDomain(*rocket->simulation);
    EXPECT_EQ(distance.distance, -1.0);
    EXPECT_FALSE(distance.reference.has_value());
}

}  // namespace
