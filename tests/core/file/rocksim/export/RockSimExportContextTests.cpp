#include "QtRocket/file/rocksim/export/RockSimExportContext.h"

// The state of one RockSim export (OpenRocket's RockSimExportContext, with the serial numbers
// Java counts in BasePartDTO's static field): the serial numbers, the motor mounts' and recovery
// devices' serial numbers by component id, the copies of a split tree filed under their source,
// and what QtRocket adds, the export's warnings.
// OpenRocket has no JUnit test of the class: the expectations are the Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "file/openrocket/HandlerTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::InnerTube;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;

/// A body tube with two inner tubes.
struct TubeWithTwoInnerTubes
{
    BodyTube   tube{0.3, 0.0125, 0.001};
    InnerTube* first{&tube.addChild(std::make_unique<InnerTube>())};
    InnerTube* second{&tube.addChild(std::make_unique<InnerTube>())};
};

// The serial numbers of an export start at 1, and the last one of an export without a part is 0.
// Every export counts for itself (Java resets BasePartDTO's static counter around each export).
TEST(RockSimExportContext, TheSerialNumbersOfAnExportStartAtOne)
{
    RockSimExportContext context;
    EXPECT_EQ(context.lastSerialNumber(), 0);
    EXPECT_EQ(context.nextSerialNumber(), 1);
    EXPECT_EQ(context.nextSerialNumber(), 2);
    EXPECT_EQ(context.nextSerialNumber(), 3);
    EXPECT_EQ(context.lastSerialNumber(), 3);

    RockSimExportContext another;
    EXPECT_EQ(another.nextSerialNumber(), 1);
    EXPECT_EQ(context.lastSerialNumber(), 3);
}

// A motor mount's serial numbers are kept under its id, in the order they were registered (a
// mount that was split into its instances has several); an id without any has none.
TEST(RockSimExportContext, AMotorMountsSerialNumbersAreKeptUnderItsId)
{
    const TubeWithTwoInnerTubes parts;
    RockSimExportContext        context;
    context.registerMotorMount(parts.first->getId(), 4);
    context.registerMotorMount(parts.second->getId(), 5);
    context.registerMotorMount(parts.first->getId(), 9);
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.first->getId()), (std::vector<int>{4, 9}));
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.second->getId()), std::vector<int>{5});
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.tube.getId()), std::vector<int>{});
    // The recovery devices are another table.
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(parts.first->getId()), std::vector<int>{});
}

TEST(RockSimExportContext, ARecoveryDevicesSerialNumbersAreKeptUnderItsId)
{
    const TubeWithTwoInnerTubes parts;
    RockSimExportContext        context;
    context.registerRecoveryDevice(parts.first->getId(), 7);
    context.registerRecoveryDevice(parts.first->getId(), 8);
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(parts.first->getId()),
              (std::vector<int>{7, 8}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(parts.second->getId()), std::vector<int>{});
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.first->getId()), std::vector<int>{});
}

// The components of a copy made while a tree is split (a pod set's or a booster's instances) are
// filed under the components they were copied from: a simulation asks by the design's ids.
TEST(RockSimExportContext, ASplitTreesCopiesAreFiledUnderTheirSource)
{
    const TubeWithTwoInnerTubes            parts;
    const std::unique_ptr<RocketComponent> copy = parts.tube.copyWithNewIds();
    ASSERT_EQ(copy->getChildCount(), 2U);
    ASSERT_NE(copy->getChild(0).getId(), parts.first->getId());

    RockSimExportContext context;
    context.registerSplitComponentTree(parts.tube, *copy);
    context.registerMotorMount(copy->getChild(0).getId(), 3);
    context.registerMotorMount(parts.first->getId(), 4);
    context.registerRecoveryDevice(copy->getChild(1).getId(), 5);
    context.registerMotorMount(copy->getId(), 6);

    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.first->getId()), (std::vector<int>{3, 4}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(parts.second->getId()), std::vector<int>{5});
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.tube.getId()), std::vector<int>{6});
    // The getters look an id up as it is (Java): a copy's own id has nothing.
    EXPECT_EQ(context.getMotorMountSerialNumbers(copy->getChild(0).getId()), std::vector<int>{});
}

// A copy of a copy (a split inside a split) is filed under the first source.
TEST(RockSimExportContext, ACopyOfACopyIsFiledUnderTheFirstSource)
{
    const TubeWithTwoInnerTubes            parts;
    const std::unique_ptr<RocketComponent> copy       = parts.tube.copyWithNewIds();
    const std::unique_ptr<RocketComponent> copyOfCopy = copy->copyWithNewIds();

    RockSimExportContext context;
    context.registerSplitComponentTree(parts.tube, *copy);
    context.registerSplitComponentTree(*copy, *copyOfCopy);
    context.registerMotorMount(copyOfCopy->getChild(1).getId(), 11);
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.second->getId()), std::vector<int>{11});
    EXPECT_EQ(context.getMotorMountSerialNumbers(copy->getChild(1).getId()), std::vector<int>{});
}

// Trees that differ in their children are paired as far as both go (Java: Math.min() of the
// child counts).
TEST(RockSimExportContext, TreesOfDifferentChildCountsArePairedAsFarAsBothGo)
{
    const TubeWithTwoInnerTubes parts;
    BodyTube                    shorter(0.3, 0.0125, 0.001);
    const InnerTube&            only = shorter.addChild(std::make_unique<InnerTube>());

    RockSimExportContext context;
    context.registerSplitComponentTree(parts.tube, shorter);
    context.registerMotorMount(only.getId(), 2);
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.first->getId()), std::vector<int>{2});
    EXPECT_EQ(context.getMotorMountSerialNumbers(parts.second->getId()), std::vector<int>{});
}

// QtRocket's warnings of an export, as the user reads them.
TEST(RockSimExportContext, TheWarningsTexts)
{
    EXPECT_EQ(RockSimExportContext::stageLeftOut("Booster"),
              "The stage 'Booster' was left out of the RockSim file: the format holds three "
              "stages.");
    EXPECT_EQ(RockSimExportContext::stageLeftOut(""),
              "The stage '' was left out of the RockSim file: the format holds three stages.");
    EXPECT_EQ(RockSimExportContext::rocketOverride("Alpha"),
              "The mass override of the rocket 'Alpha' was left out of the RockSim file: the "
              "format has no place for it.");
    EXPECT_EQ(RockSimExportContext::stageOverride("Booster"),
              "The override of the stage 'Booster' does not cover its subcomponents; the RockSim "
              "file holds it as that of the whole stage.");
    EXPECT_EQ(RockSimExportContext::kNonFiniteNumbers,
              "The RockSim file holds numbers that are not finite (NaN, INF or -INF); RockSim and "
              "QtRocket may not open it.");
}

// The warnings of a simulation's engines: one that Java files under a stage of the file that
// does not hold its mount, and one the file's record lacks, with its reason.
TEST(RockSimExportContext, TheWarningsOfASimulationsEngines)
{
    EXPECT_EQ(
        RockSimExportContext::motorMisfiled("C6", "Booster mount", "Flight 1", "Stage2Engines"),
        "The motor C6 of 'Booster mount' in the simulation 'Flight 1' is filed under "
        "Stage2Engines, a RockSim stage that does not hold its mount.");
    EXPECT_EQ(RockSimExportContext::kMotorNeverIgnites, "it never ignites");
    EXPECT_EQ(RockSimExportContext::kMotorMountNotInFile, "its mount is not in the file");
    EXPECT_EQ(RockSimExportContext::kMotorStageBeyondThird, "its stage is beyond the third");
    EXPECT_EQ(RockSimExportContext::motorLeftOut("D12", "Sustainer mount", "Flight 2",
                                                 RockSimExportContext::kMotorNeverIgnites),
              "The motor D12 of 'Sustainer mount' in the simulation 'Flight 2' was left out of "
              "the RockSim file: it never ignites.");
    EXPECT_EQ(RockSimExportContext::motorLeftOut("", "", "",
                                                 RockSimExportContext::kMotorStageBeyondThird),
              "The motor  of '' in the simulation '' was left out of the RockSim file: its stage "
              "is beyond the third.");
}

// The export's warnings are collected in the order they arise.
TEST(RockSimExportContext, TheWarningsAreCollectedInTheirOrder)
{
    RockSimExportContext context;
    EXPECT_TRUE(context.warnings().empty());
    context.warnings().add(RockSimExportContext::stageLeftOut("Fourth"));
    context.warnings().add(RockSimExportContext::kNonFiniteNumbers);
    const RockSimExportContext& read = context;
    EXPECT_EQ(QtRocket::Test::warningTexts(read.warnings()),
              (std::vector<std::string>{
                  RockSimExportContext::stageLeftOut("Fourth"),
                  std::string{RockSimExportContext::kNonFiniteNumbers},
              }));
}

}  // namespace
