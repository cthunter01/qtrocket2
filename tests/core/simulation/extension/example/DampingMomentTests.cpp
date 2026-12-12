#include "QtRocket/simulation/extension/example/DampingMoment.h"

#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/SimulationConditions.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/DampingMomentProvider.h"
#include "QtRocket/util/Config.h"
#include "QtRocket/util/ModId.h"
#include "simulation/extension/example/StableExtensionFlight.h"

namespace
{

using QtRocket::Config;
using QtRocket::DampingMoment;
using QtRocket::DampingMomentProvider;
using QtRocket::FlightDataType;
using QtRocket::FlightDataTypeId;
using QtRocket::SimulationConditions;
using QtRocket::SimulationExtension;
using QtRocket::Test::flyStableSimpleRocket;
using QtRocket::Test::rowsAndWarningsOf;
using QtRocket::Test::StableExtensionFlight;
using QtRocket::Test::stableFlightDifferences;

// OpenRocket has no test of DampingMoment, a deprecated extension that does nothing. The
// expectations here are the Java source's (DampingMoment.java, DampingMomentProvider.java), the
// provider and its extension as the M7 extensions scout's probe printed them
// (handoff/m7-scout/evidence/m7-scout-extensions/evidence/java-gui-transcript.txt, "== providers":
// monteCarloSafe=true, flightDataTypes=1 [Damping moment coefficient|Cdm|...]), and its flight
// (java-simulations-transcript.txt: "DAMPINGMOMENT identical altitude column: true").

static_assert(std::is_final_v<DampingMoment>);
static_assert(!std::is_copy_assignable_v<DampingMoment>);

TEST(DampingMoment, HasOpenRocketsIdNameAndDescription)
{
    const DampingMoment damping;
    EXPECT_EQ(DampingMoment::kId,
              "info.openrocket.core.simulation.extension.example.DampingMoment");
    EXPECT_EQ(damping.getId(), DampingMoment::kId);
    EXPECT_EQ(damping.getName(), "Damping moment coefficient (Cdm) (built-in)");
    EXPECT_EQ(damping.getDescription(),
              "Deprecated simulation extension: Cdm is now computed as a built-in flight data "
              "type.");
    EXPECT_TRUE(damping.isMonteCarloSafe());
    EXPECT_TRUE(damping.getConfig().keySet().empty());
    EXPECT_TRUE(damping.getInputNumbers().empty());
}

// The one type is the built-in Cdm, which every simulation computes: the extension creates no
// type of its own.
TEST(DampingMoment, ReportsTheBuiltInDampingMomentCoefficient)
{
    const DampingMoment                      damping;
    const std::vector<const FlightDataType*> types = damping.getFlightDataTypes();
    ASSERT_EQ(types.size(), 1U);
    EXPECT_EQ(types[0], &FlightDataType::builtin(FlightDataTypeId::TYPE_DAMPING_MOMENT_COEFF));
    EXPECT_EQ(types[0]->getName(), "Damping moment coefficient");
    EXPECT_EQ(types[0]->getSymbol(), "Cdm");
}

TEST(DampingMoment, InitializeAddsNoListenerAndChangesNothing)
{
    DampingMoment         damping;
    SimulationConditions  conditions;
    const QtRocket::ModId before = conditions.getModId();
    damping.initialize(conditions);
    EXPECT_TRUE(conditions.getSimulationListenerList().empty());
    EXPECT_EQ(conditions.getModId(), before);
}

TEST(DampingMoment, CloneCopiesTheConfiguration)
{
    DampingMoment damping;
    Config        config;
    config.put("a", 5);
    damping.setConfig(config);
    const std::unique_ptr<SimulationExtension> copy = damping.clone();
    ASSERT_NE(dynamic_cast<DampingMoment*>(copy.get()), nullptr);
    EXPECT_EQ(copy->getId(), DampingMoment::kId);
    EXPECT_TRUE(copy->getConfig().sameEntries(config));
    EXPECT_TRUE(copy->isMonteCarloSafe());
}

TEST(DampingMomentProvider, MakesDampingMomentsUnderOpenRocketsMenuName)
{
    const DampingMomentProvider provider;
    EXPECT_EQ(provider.getIds(), (std::vector<std::string>{std::string(DampingMoment::kId)}));
    EXPECT_EQ(
        provider.getName(DampingMoment::kId),
        (std::vector<std::string>{"Deprecated", "Damping moment coefficient (Cdm) (built-in)"}));
    EXPECT_EQ(provider.getName("something.Else"), std::nullopt);

    const std::unique_ptr<SimulationExtension> made = provider.getInstance(DampingMoment::kId);
    ASSERT_NE(dynamic_cast<DampingMoment*>(made.get()), nullptr);
    EXPECT_TRUE(made->getConfig().keySet().empty());
    EXPECT_NE(provider.getInstance(DampingMoment::kId), made);
}

// The flight with the extension is the flight without it, to the last bit (the wall clock
// aside), as in OpenRocket.
TEST(DampingMomentFlight, FliesAsTheFlightWithoutIt)
{
    const StableExtensionFlight plain = flyStableSimpleRocket({});
    const StableExtensionFlight with  = flyStableSimpleRocket({std::make_shared<DampingMoment>()});
    ASSERT_TRUE(plain.flew) << plain.error;
    ASSERT_TRUE(with.flew) << with.error;
    EXPECT_EQ(stableFlightDifferences(plain, with), "");
    // OpenRocket's flight (the scout's probe): 575 rows, ending with the ground hit, and no
    // warning.
    EXPECT_EQ(rowsAndWarningsOf(with), "rows=575 warnings=0");
}

}  // namespace
