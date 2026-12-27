#include "QtRocket/file/rocksim/export/ParallelStageDto.h"

// The boosters of the RockSim export, rule by rule (OpenRocket's ParallelStageDTO.java:30-66 and
// BodyTubeDTO.java:159-162): a parallel stage is one <ExternalPod> for each of its instances, as
// a pod set is (PodSetDtoTests.cpp has the pod's own rules), but one that can be detached.
// OpenRocket's JUnit tests pin none of this but through RockSimSimulationExportTest
// (rocksim_simulation_export_tests.cpp): the expectations are the Java source's.

#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/ModId.h"
#include "QtRocket/util/Uuid.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::OpenRocketDocument;
using QtRocket::ParallelStage;
using QtRocket::ParallelStageDto;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktDocumentOfATube;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementsNamed;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktLinesOf;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::rktTubeOf;

/// A design's tube (rktDocumentOfATube(): 300 mm long, 25 mm in outer radius) with the parallel
/// stage "Boosters", which holds the body tube "Booster tube", 200 mm long and 12.5 mm in outer
/// radius, a motor mount.
struct TubeWithBoosters
{
    std::unique_ptr<OpenRocketDocument> document{rktDocumentOfATube()};
    BodyTube*                           tube{&rktTubeOf(*document)};
    ParallelStage*                      boosters{&rktAddNamed<ParallelStage>(*tube, "Boosters")};
    BodyTube* boosterTube{&boosters->addChild(std::make_unique<BodyTube>(0.2, 0.0125, 0.001))};

    TubeWithBoosters()
    {
        boosterTube->setName("Booster tube");
        boosterTube->setMotorMount(true);
    }
};

// A booster is a pod that can be detached and is not ejected: the pod's 25 fields with
// Detachable 1 and Removed 0 (ParallelStageDTO.java:30-34), and the parallel stage's default
// line colour.
TEST(ParallelStageDto, ABoosterIsAPodThatCanBeDetached)
{
    const TubeWithBoosters design;
    design.boosters->setInstanceCount(1);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    const std::string text = rktPartNamed(exported.text, "Boosters");
    ASSERT_FALSE(text.empty());
    EXPECT_EQ(rktLinesOf(text).front(), "<ExternalPod>");
    EXPECT_EQ(rktLinesOf(text).back(), "</ExternalPod>");

    const std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 25U);
    EXPECT_EQ(std::vector<std::string>(fields.end() - 5, fields.end()),
              (std::vector<std::string>{"AutoCalcRadialDistance", "AutoCalcRadialAngle",
                                        "Detachable", "Removed", "AttachedParts"}));
    EXPECT_EQ(rktElementText(text, "AutoCalcRadialDistance"), "0");
    EXPECT_EQ(rktElementText(text, "AutoCalcRadialAngle"), "0");
    EXPECT_EQ(rktElementText(text, "Detachable"), "1");
    EXPECT_EQ(rktElementText(text, "Removed"), "0");
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(198,163,184)");
    EXPECT_EQ(rktElementText(text, "Len"), "200.0");
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Boosters", "Booster tube"}));
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
}

// A booster takes its place as a pod does: Xb its offset from the top of its parent, whatever
// its axial method (a new parallel stage is placed at the bottom of its parent: 300 mm less its
// own 200 mm), RadialLoc the distance of its axis from the parent's (a new one sits on the
// parent's surface: 25 mm and its own 12.5 mm) and RadialAngle its angle offset.
TEST(ParallelStageDto, ABoosterTakesItsPlaceAsAPodDoes)
{
    const TubeWithBoosters design;
    design.boosters->setInstanceCount(1);
    ASSERT_TRUE(design.boosters->getAxialMethod() == QtRocket::AxialMethod::BOTTOM);
    design.boosters->setAngleOffset(0.75);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    const std::string text = rktPartNamed(exported.text, "Boosters");
    EXPECT_NEAR(rktElementNumber(text, "Xb"), 300.0 - 200.0, 1e-9);
    EXPECT_NEAR(rktElementNumber(text, "RadialLoc"), 25.0 + 12.5, 1e-9);
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.75");
}

// A parallel stage of several boosters is one pod for each, named "<name> #<n>" by the split,
// each a turn divided by the count further around than the one before
// (ParallelStageDTO.java:54-66); a parallel stage keeps its angle offset within half a turn
// either way. Each booster takes its serial number before its children.
TEST(ParallelStageDto, AStageOfSeveralBoostersIsAPodForEachNamedByTheSplit)
{
    const TubeWithBoosters design;
    design.boosters->setInstanceCount(3);
    design.boosters->setAngleOffset(0.5);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(
        QtRocket::Test::rktPartNames(exported.text),
        (std::vector<std::string>{"Nose", "Tube", "Boosters #1", "Booster tube", "Boosters #2",
                                  "Booster tube", "Boosters #3", "Booster tube"}));
    EXPECT_EQ(rktElementTexts(exported.text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6", "7", "8"}));
    EXPECT_EQ(rktElementTexts(exported.text, "Detachable"),
              (std::vector<std::string>{"1", "1", "1"}));
    const std::vector<std::string> pods = rktElementsNamed(exported.text, "ExternalPod");
    ASSERT_EQ(pods.size(), 3U);
    const double third = 2 * std::numbers::pi / 3;
    EXPECT_EQ(rktElementText(pods[0], "RadialAngle"), "0.5");
    EXPECT_NEAR(rktElementNumber(pods[1], "RadialAngle"), 0.5 + third, 1e-12);
    // 0.5 and two thirds of a turn are beyond half a turn: a turn less.
    EXPECT_NEAR(rktElementNumber(pods[2], "RadialAngle"),
                0.5 + (2 * third) - (2 * std::numbers::pi), 1e-12);
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
}

// The motor mount and the recovery device inside a booster have a part in each instance, and
// the serial numbers of those parts are filed under the ids of the design's components: what a
// simulation's engines and recovery events find them by.
TEST(ParallelStageDto, TheMountsOfTheBoostersAreFiledUnderTheDesignsMount)
{
    const TubeWithBoosters design;
    const auto&            chute   = rktAddNamed<QtRocket::Parachute>(*design.boosterTube, "Chute");
    const QtRocket::Uuid   mountId = design.boosterTube->getId();
    const QtRocket::Uuid   chuteId = chute.getId();
    ASSERT_EQ(design.boosters->getInstanceCount(), 2);

    RockSimExportContext context;
    const std::string    text = rktTextOf(QtRocket::BodyTubeDto(*design.tube, context));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Tube", "Boosters #1", "Booster tube", "Chute",
                                        "Boosters #2", "Booster tube", "Chute"}));
    EXPECT_EQ(context.getMotorMountSerialNumbers(mountId), (std::vector<int>{3, 6}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(chuteId), (std::vector<int>{4, 7}));
    EXPECT_EQ(context.lastSerialNumber(), 7);
    EXPECT_TRUE(context.warnings().empty());
}

// The parts of a parallel stage's instances are made from the stage that
// generateParallelStageDtos() is given, which is taken out of its rocket for a stage of several
// boosters: the parts hold values and outlive it, and the boosters stand in its place.
TEST(ParallelStageDto, GenerateParallelStageDtosGivesAPartForEachInstanceInTheirOrder)
{
    const TubeWithBoosters                               design;
    RockSimExportContext                                 context;
    const std::vector<std::unique_ptr<ParallelStageDto>> pods =
        ParallelStageDto::generateParallelStageDtos(*design.boosters, context);
    ASSERT_EQ(pods.size(), 2U);
    EXPECT_EQ(rktElementText(rktTextOf(*pods[0]), "Name"), "Boosters #1");
    EXPECT_EQ(rktElementText(rktTextOf(*pods[1]), "Name"), "Boosters #2");
    EXPECT_EQ(pods[0]->getSerialNumber(), 1);
    EXPECT_EQ(pods[1]->getSerialNumber(), 3);
    EXPECT_EQ(context.lastSerialNumber(), 4);
    ASSERT_EQ(design.tube->getChildCount(), 2U);
    EXPECT_EQ(design.tube->getChild(0).getName(), "Boosters #1");
    EXPECT_EQ(design.tube->getChild(1).getName(), "Boosters #2");

    // A stage of one booster is its own part, with its name, and stays where it is.
    const TubeWithBoosters single;
    single.boosters->setInstanceCount(1);
    RockSimExportContext                                 singleContext;
    const std::vector<std::unique_ptr<ParallelStageDto>> one =
        ParallelStageDto::generateParallelStageDtos(*single.boosters, singleContext);
    ASSERT_EQ(one.size(), 1U);
    EXPECT_EQ(rktElementText(rktTextOf(*one[0]), "Name"), "Boosters");
    ASSERT_EQ(single.tube->getChildCount(), 1U);
    EXPECT_EQ(&single.tube->getChild(0), static_cast<RocketComponent*>(single.boosters));
}

// The children of a booster are its parts as a pod's are, and take the booster's angle: the fins
// on the tube of the second of two boosters are half a turn further around than the first's,
// which a fin set keeps within half a turn either way (FinSet.setAngleOffset() reduces it).
TEST(ParallelStageDto, TheChildrenOfABoosterAreItsPartsAndTakeItsAngle)
{
    const TubeWithBoosters design;
    rktAddNamed<QtRocket::NoseCone>(*design.boosters, "Booster tail").setFlipped(true);
    rktAddNamed<QtRocket::TrapezoidFinSet>(*design.boosterTube, "Booster fins")
        .setAngleOffset(0.25);
    const RktExport exported = rktExportOf(*design.document);
    ASSERT_EQ(exported.error, "");
    const std::vector<std::string> pods = rktElementsNamed(exported.text, "ExternalPod");
    ASSERT_EQ(pods.size(), 2U);
    EXPECT_EQ(rktFieldNames(rktElementsNamed(pods[0], "AttachedParts").front()),
              (std::vector<std::string>{"BodyTube", "Transition"}));
    EXPECT_EQ(rktElementText(rktPartNamed(pods[0], "Booster fins"), "RadialAngle"), "0.25");
    EXPECT_NEAR(rktElementNumber(rktPartNamed(pods[1], "Booster fins"), "RadialAngle"),
                0.25 - std::numbers::pi, 1e-12);
}

/// What an export must leave as it was, of a design with a parallel stage.
struct BoosterDesignState
{
    QtRocket::ModId             rocketModId;
    QtRocket::ModId             treeModId;
    std::vector<std::string>    names;
    std::vector<QtRocket::Uuid> ids;
    std::vector<int>            stageNumbers;
    int                         instanceCount{0};

    [[nodiscard]] bool operator==(const BoosterDesignState&) const = default;
};

[[nodiscard]] BoosterDesignState stateOf(const TubeWithBoosters& design)
{
    const QtRocket::Rocket& rocket = design.document->getRocket();
    BoosterDesignState      state;
    state.rocketModId   = rocket.getModId();
    state.treeModId     = rocket.getTreeModId();
    state.instanceCount = design.boosters->getInstanceCount();
    for (const RocketComponent* const component : rocket.getAllChildren())
    {
        state.names.push_back(component->getName());
        state.ids.push_back(component->getId());
        if (const auto* const stage = dynamic_cast<const QtRocket::AxialStage*>(component))
        {
            state.stageNumbers.push_back(stage->getStageNumber());
        }
    }
    return state;
}

// The export splits the parallel stages of a copy of the rocket (RockSimSaver.java:100): the
// design keeps its stage of several boosters, its components and its stages' numbers, and a
// second export gives the same text.
TEST(ParallelStageDto, TheExportLeavesTheDesignsParallelStageAsItWas)
{
    const TubeWithBoosters design;
    design.boosters->setInstanceCount(3);
    const BoosterDesignState before = stateOf(design);
    const RktExport          first  = rktExportOf(*design.document);
    const RktExport          second = rktExportOf(*design.document);
    ASSERT_EQ(first.error, "");
    EXPECT_EQ(first.text, second.text);
    EXPECT_EQ(rktElementsNamed(first.text, "ExternalPod").size(), 3U);
    EXPECT_TRUE(stateOf(design) == before);
    EXPECT_EQ(before.names,
              (std::vector<std::string>{"Stage", "Nose", "Tube", "Boosters", "Booster tube"}));
    EXPECT_EQ(before.stageNumbers, (std::vector<int>{0, 1}));
}

}  // namespace
