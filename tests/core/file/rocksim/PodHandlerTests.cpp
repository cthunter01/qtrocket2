#include "QtRocket/file/rocksim/PodHandler.h"

#include <cstddef>
#include <format>
#include <memory>
#include <numbers>
#include <string>
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/BaseHandler.h"
#include "QtRocket/file/rocksim/BodyTubeHandler.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RingInstanceable.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/rocket/position/RadiusMethod.h"
#include "QtRocket/util/Color.h"
#include "file/openrocket/HandlerTestSupport.h"

// PodHandler: a RockSim pod, a pod set or a parallel stage. OpenRocket has no JUnit test of it
// (RockSimLoaderTest.testPodRocket loads PodTest.rkt: RockSimLoaderTests.cpp); these are
// QtRocket's: the stage that follows the pod set's configuration as Java's configuration listener
// makes it (decision O-M8-6), the end of a detachable, removed and plain pod, and what is not
// OpenRocket's: its bugs 205, 206, 261 and 264, and the loader's bounds.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::ComponentKind;
using QtRocket::LoaderWarnings;
using QtRocket::Material;
using QtRocket::ParallelStage;
using QtRocket::PodHandler;
using QtRocket::PodSet;
using QtRocket::RadiusMethod;
using QtRocket::RocketComponent;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::HandlerRun;
using QtRocket::Test::runHandler;
using QtRocket::Test::warningTexts;
using Texts = std::vector<std::string>;

/// A rocket of one stage holding a body tube, for the pods of a test.
struct PodRocket
{
    HandlerFixture fixture;
    BodyTube*      tube{nullptr};

    PodRocket()
    {
        auto& stage = fixture.rocket().addChild(std::make_unique<QtRocket::AxialStage>());
        tube        = &stage.addChild(std::make_unique<BodyTube>());
        tube->setLength(0.3);
        tube->setOuterRadius(0.025);
    }

    /// Adds @p count empty stages behind the first.
    void addStages(std::size_t count)
    {
        for (std::size_t i = 0; i < count; ++i)
        {
            fixture.rocket().addChild(std::make_unique<QtRocket::AxialStage>());
        }
    }
};

/// The kinds of the children of @p component, in order.
[[nodiscard]] std::vector<ComponentKind> podChildKinds(const RocketComponent& component)
{
    std::vector<ComponentKind> kinds;
    for (const RocketComponent* child : component.getChildren())
    {
        kinds.push_back(child->kind());
    }
    return kinds;
}

/// RockSim's pod: one instance, its radial position measured from the centre of the parent.
void expectOneInstanceFromTheCentre(const QtRocket::RingInstanceable& pod)
{
    EXPECT_EQ(pod.getInstanceCount(), 1);
    EXPECT_EQ(pod.getRadiusMethod(), RadiusMethod::FREE);
    EXPECT_EQ(pod.getRadiusOffset(), 0.0);
}

// The constructor attaches a pod set and a parallel stage, each of one instance, measured from
// the centre of the parent; the pod set is the handler's component, of a bulk material.
TEST(PodHandler, MakesAPodSetAndAParallelStage)
{
    PodRocket  rocket;
    WarningSet warnings;
    PodHandler handler(rocket.fixture.context(), *rocket.tube, warnings);
    static_assert(std::is_same_v<decltype(handler.getComponent()), PodSet&>);
    EXPECT_EQ(podChildKinds(*rocket.tube),
              (std::vector{ComponentKind::POD_SET, ComponentKind::PARALLEL_STAGE}));
    EXPECT_EQ(&rocket.tube->getChild(0), &handler.getComponent());
    EXPECT_EQ(&rocket.tube->getChild(1), &handler.getParallelStage());
    expectOneInstanceFromTheCentre(handler.getComponent());
    expectOneInstanceFromTheCentre(handler.getParallelStage());
    EXPECT_EQ(handler.getMaterialType(), Material::Type::BULK);
    EXPECT_EQ(warnings.size(), 0U);
}

// A parent that takes neither gets two warnings, with Java's class names (kept by decision
// U-M8-3; PodHandler.java:40-45). Its end, that of a removed pod below a part in no rocket, is
// OpenRocket bug 205 (fixed): Java throws an IllegalStateException there.
TEST(PodHandler, AParentThatTakesNoPodGetsTwoWarnings)
{
    HandlerFixture     fixture;
    QtRocket::NoseCone nose;
    WarningSet         warnings;
    PodHandler         handler(fixture.context(), nose, warnings);
    EXPECT_EQ(nose.getChildCount(), 0U);
    EXPECT_EQ(warningTexts(warnings),
              (Texts{"info.openrocket.core.rocketcomponent.PodSet can not be attached to Nose "
                     "Cone, ignoring component.",
                     "info.openrocket.core.rocketcomponent.ParallelStage can not be attached to "
                     "Nose Cone, ignoring component."}));
    // The pod's parts and its end go on without a tree.
    const HandlerRun run =
        runHandler(handler,
                   "<ExternalPod><Name>Lost</Name><Detachable>1</Detachable><Removed>1</Removed>"
                   "<BodyTube><Name>Tube</Name></BodyTube></ExternalPod>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(handler.getParallelStage().getChildCount(), 1U);
}

/// The XML of a pod with what every pod of these tests has, and @p extra.
[[nodiscard]] std::string podXml(const std::string& extra)
{
    return "<ExternalPod><Name>Pod 7</Name><Color>rgb(1,2,3)</Color><KnownMass>40</KnownMass>"
           "<KnownCG>120</KnownCG><UseKnownCG>1</UseKnownCG><Xb>50</Xb>"
           "<LocationMode>0</LocationMode><RadialAngle>1.5</RadialAngle><RadialLoc>60</RadialLoc>"
           "<BodyTube><Name>Pod tube</Name><Len>100</Len></BodyTube>" +
           extra + "</ExternalPod>";
}

/// What the parallel stage of a detachable pod has of the pod set's name, colour and override.
void expectStageNamedAndOverriddenAsThePodSet(const ParallelStage& stage)
{
    EXPECT_EQ(stage.getName(), "Pod 7");
    EXPECT_EQ(stage.getColor(), Color(1, 2, 3));
    EXPECT_TRUE(stage.isMassOverridden());
    EXPECT_TRUE(stage.isCGOverridden());
    EXPECT_EQ(stage.getOverrideMass(), 0.04);
    EXPECT_EQ(stage.getOverrideCGX(), 0.12);
}

/// What the parallel stage of a detachable pod has of the pod set's place.
void expectStagePlacedAsThePodSet(const ParallelStage& stage)
{
    EXPECT_FALSE(stage.isSubcomponentsOverriddenMass());
    EXPECT_FALSE(stage.isSubcomponentsOverriddenCG());
    EXPECT_EQ(stage.getInstanceCount(), 1);
    EXPECT_EQ(stage.getAngleOffset(), 1.5);
    EXPECT_EQ(stage.getRadiusMethod(), RadiusMethod::FREE);
}

/// What the parallel stage of a detachable pod has of the pod set's offsets.
void expectStageOffsetAsThePodSet(const ParallelStage& stage)
{
    EXPECT_EQ(stage.getRadiusOffset(), 0.06);
    EXPECT_EQ(stage.getAxialMethod(), AxialMethod::TOP);
    EXPECT_EQ(stage.getAxialOffset(), 0.05);
}

// A detachable pod is a parallel stage: QtRocket has no configuration listeners, so the handler
// gives the stage every value Java's listener hands on from the pod set, then the pod set's
// children and offsets; the pod set leaves the tree (PodHandler.java:86-110).
TEST(PodHandler, ADetachablePodIsAParallelStage)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run = runHandler(handler, podXml("<Detachable>1</Detachable>"));
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{});
    ASSERT_EQ(podChildKinds(*rocket.tube), (std::vector{ComponentKind::PARALLEL_STAGE}));
    const ParallelStage& stage = handler.getParallelStage();
    EXPECT_EQ(&rocket.tube->getChild(0), &stage);
    expectStageNamedAndOverriddenAsThePodSet(stage);
    expectStagePlacedAsThePodSet(stage);
    expectStageOffsetAsThePodSet(stage);
    ASSERT_EQ(stage.getChildCount(), 1U);
    EXPECT_EQ(stage.getChild(0).getName(), "Pod tube");
    EXPECT_EQ(handler.getComponent().getChildCount(), 0U);
    EXPECT_EQ(handler.getComponent().getParent(), nullptr);
    EXPECT_EQ(rocket.fixture.rocket().getStageCount(), 2U);
    EXPECT_TRUE(
        rocket.fixture.rocket().getSelectedConfiguration().isStageActive(stage.getStageNumber()));
}

// Any other pod is a pod set, and the parallel stage leaves the tree.
TEST(PodHandler, APodThatDoesNotDetachIsAPodSet)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run = runHandler(handler, podXml("<Detachable>0</Detachable>"));
    EXPECT_TRUE(run.result.has_value());
    ASSERT_EQ(podChildKinds(*rocket.tube), (std::vector{ComponentKind::POD_SET}));
    const PodSet& pods = handler.getComponent();
    EXPECT_EQ(pods.getName(), "Pod 7");
    EXPECT_EQ(pods.getAngleOffset(), 1.5);
    EXPECT_EQ(pods.getRadiusOffset(), 0.06);
    EXPECT_EQ(pods.getAxialOffset(), 0.05);
    ASSERT_EQ(pods.getChildCount(), 1U);
    EXPECT_EQ(handler.getParallelStage().getParent(), nullptr);
    EXPECT_EQ(rocket.fixture.rocket().getStageCount(), 1U);
}

// A removed pod is a parallel stage too, inactive in the selected flight configuration
// (PodHandler.java:111-113; the scout's probe E17: 3 of 4 stages active).
TEST(PodHandler, ARemovedPodIsAnInactiveParallelStage)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run = runHandler(handler, podXml("<Removed>1</Removed>"));
    EXPECT_TRUE(run.result.has_value());
    ASSERT_EQ(podChildKinds(*rocket.tube), (std::vector{ComponentKind::PARALLEL_STAGE}));
    const QtRocket::FlightConfiguration& configuration =
        rocket.fixture.rocket().getSelectedConfiguration();
    EXPECT_FALSE(configuration.isStageActive(handler.getParallelStage().getStageNumber()));
    EXPECT_TRUE(configuration.isStageActive(0));
}

// RockSim gives the angle offsets of the pod's parts around the rocket: the pod set's is taken
// from every one of them, not below an assembly (PodHandler.java:120-129).
TEST(PodHandler, TheAngleOffsetOfThePodIsTakenFromItsParts)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run = runHandler(
        handler,
        "<ExternalPod><RadialAngle>0.5</RadialAngle><BodyTube><AttachedParts><LaunchLug>"
        "<RadialAngle>2</RadialAngle></LaunchLug></AttachedParts></BodyTube></ExternalPod>");
    EXPECT_TRUE(run.result.has_value());
    const PodSet& pods = handler.getComponent();
    ASSERT_EQ(pods.getChildCount(), 1U);
    ASSERT_EQ(pods.getChild(0).getChildCount(), 1U);
    const auto& lug = dynamic_cast<const QtRocket::LaunchLug&>(pods.getChild(0).getChild(0));
    EXPECT_EQ(lug.getAngleOffset(), 2.0 - 0.5);
}

/// The angle offset of a launch lug whose <RadialAngle> is @p lugAngle, on a tube of a pod whose
/// <RadialAngle> is @p podAngle; the failure of the test and 0 without one.
[[nodiscard]] double lugAngleOnAPod(double lugAngle, double podAngle)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run = runHandler(
        handler, std::format("<ExternalPod><RadialAngle>{}</RadialAngle><BodyTube><AttachedParts>"
                             "<LaunchLug><RadialAngle>{}</RadialAngle></LaunchLug>"
                             "</AttachedParts></BodyTube></ExternalPod>",
                             podAngle, lugAngle));
    EXPECT_TRUE(run.result.has_value());
    const PodSet& pods = handler.getComponent();
    if (pods.getChildCount() != 1 || pods.getChild(0).getChildCount() != 1)
    {
        ADD_FAILURE() << "no tube with a lug on the pod";
        return 0.0;
    }
    return dynamic_cast<const QtRocket::LaunchLug&>(pods.getChild(0).getChild(0)).getAngleOffset();
}

// OpenRocket bug 261 (fixed): Import: a launch lug on a pod can come back at half a turn. The lug
// clamps an angle to [-pi, pi]; its angle less the pod's is reduced first. The first lug is the one
// the export writes for a lug at 1 on a pod at 2.5: Java, which clamps the difference, reads it at
// -pi.
TEST(PodHandler, ALugsAngleLessThePodsIsReducedToHalfATurn)
{
    EXPECT_NEAR(lugAngleOnAPod(-2.7832, 2.5), 1.0, 0.0001);
    EXPECT_NEAR(lugAngleOnAPod(2.7832, -2.5), -1.0, 0.0001);
    // Within half a turn the difference is Java's, to the last bit.
    EXPECT_EQ(lugAngleOnAPod(0.0, -0.18963), 0.18963);
    EXPECT_EQ(lugAngleOnAPod(-1.25, 1.75), -3.0);
}

// OpenRocket bugs 261 and 264 (fixed): a lug's angle in the file may itself pass half a turn, as
// may the pod's. Java clamps the lug's to half a turn before it takes the pod's off.
TEST(PodHandler, ALugsAngleBeyondHalfATurnIsTheSamePlaceOnThePod)
{
    constexpr double kTurn = 2.0 * std::numbers::pi;
    EXPECT_NEAR(lugAngleOnAPod(4.712, 0.5), 4.212 - kTurn, 1e-12);
    EXPECT_NEAR(lugAngleOnAPod(-4.712, -0.5), kTurn - 4.212, 1e-12);
    EXPECT_NEAR(lugAngleOnAPod(4.712, 4.712), 0.0, 1e-12);
    EXPECT_NEAR(lugAngleOnAPod(0.5, 5.0), 0.5 - 5.0 + kTurn, 1e-12);
}

// A difference that is half a turn but for rounding is half a turn of its own sign: the lug's
// clamp, as in Java.
TEST(PodHandler, ALugsAngleOfHalfATurnButForRoundingKeepsItsSign)
{
    constexpr double kPi = std::numbers::pi;
    EXPECT_EQ(lugAngleOnAPod(1.0, 1.0 - kPi - 1e-12), kPi);
    EXPECT_EQ(lugAngleOnAPod(-1.0, kPi - 1.0 + 1e-12), -kPi);
    EXPECT_EQ(lugAngleOnAPod(kPi, 0.0), kPi);
    EXPECT_EQ(lugAngleOnAPod(-kPi, 0.0), -kPi);
}

/// The failure of a pod whose <@p element> is "abc", or "" when it loads.
[[nodiscard]] std::string podNumberFailure(const std::string& element)
{
    PodRocket        rocket;
    WarningSet       warnings;
    PodHandler       handler(rocket.fixture.context(), *rocket.tube, warnings);
    const HandlerRun run =
        runHandler(handler, "<ExternalPod><" + element + ">abc</" + element + "></ExternalPod>");
    return run.result.has_value() ? std::string() : run.result.error().message;
}

// Java reads the pod's numbers outside its try: one that cannot be read fails the load (the
// scout's probe E12).
TEST(PodHandler, APodNumberThatCannotBeReadFailsTheLoad)
{
    EXPECT_EQ(podNumberFailure("RadialAngle"), "For input string: \"abc\"");
    EXPECT_EQ(podNumberFailure("RadialLoc"), "For input string: \"abc\"");
    EXPECT_EQ(podNumberFailure("Detachable"), "For input string: \"abc\"");
    EXPECT_EQ(podNumberFailure("Removed"), "For input string: \"abc\"");
}

// Not OpenRocket's: the loader's bounds may take the pod set and refuse the stage (the bound on
// assemblies, here at the hundredth); the stage then gets nothing that needs a parent, and a
// detachable pod's parts go to the stage out of the tree.
TEST(PodHandler, AStageTheBoundsRefuseIsNotPlaced)
{
    PodRocket rocket;
    // The rocket's first stage and 98 more: the pod set is the hundredth assembly.
    rocket.addStages(QtRocket::DocumentConfig::kMaxAssemblies - 2);
    WarningSet warnings;
    PodHandler handler(rocket.fixture.context(), *rocket.tube, warnings);
    EXPECT_EQ(warningTexts(warnings), (Texts{LoaderWarnings::tooManyAssemblies("Booster Set")}));
    EXPECT_EQ(podChildKinds(*rocket.tube), (std::vector{ComponentKind::POD_SET}));
    const HandlerRun run = runHandler(handler, podXml("<Detachable>1</Detachable>"));
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(rocket.tube->getChildCount(), 0U);
    EXPECT_EQ(handler.getParallelStage().getParent(), nullptr);
    EXPECT_EQ(handler.getParallelStage().getChildCount(), 1U);
}

// Not OpenRocket's: a removed pod whose stage the loader's bounds refuse makes no stage inactive.
// Java, which has no bounds, would have attached the stage and made it inactive; out of the tree
// its stage number is 0, the sustainer's, which stays active.
TEST(PodHandler, ARemovedPodWhoseStageTheBoundsRefuseMakesNoStageInactive)
{
    PodRocket rocket;
    rocket.addStages(QtRocket::DocumentConfig::kMaxAssemblies - 2);
    const QtRocket::FlightConfiguration& configuration =
        rocket.fixture.rocket().getSelectedConfiguration();
    ASSERT_TRUE(configuration.isStageActive(0));
    const int  activeStages = configuration.getActiveStageCount();
    WarningSet warnings;
    PodHandler handler(rocket.fixture.context(), *rocket.tube, warnings);
    EXPECT_EQ(warningTexts(warnings), (Texts{LoaderWarnings::tooManyAssemblies("Booster Set")}));
    const HandlerRun run = runHandler(handler, podXml("<Removed>1</Removed>"));
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(rocket.tube->getChildCount(), 0U);
    EXPECT_EQ(handler.getParallelStage().getParent(), nullptr);
    EXPECT_TRUE(configuration.isStageActive(0));
    EXPECT_EQ(configuration.getActiveStageCount(), activeStages);
}

// OpenRocket bug 206 (fixed): Import: a removed pod that its parent cannot hold makes the rocket's
// first stage inactive. A stage in no rocket has the number 0, and Java makes the stage of that
// number inactive (PodHandler.java:111-113); every stage stays active here.
TEST(PodHandler, ARemovedPodThatIsNotAttachedLeavesEveryStageActive)
{
    HandlerFixture   fixture;
    auto&            stage = fixture.rocket().addChild(std::make_unique<QtRocket::AxialStage>());
    auto&            nose  = stage.addChild(std::make_unique<QtRocket::NoseCone>());
    WarningSet       warnings;
    PodHandler       handler(fixture.context(), nose, warnings);
    const HandlerRun run = runHandler(handler, "<ExternalPod><Removed>1</Removed></ExternalPod>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(nose.getChildCount(), 0U);
    EXPECT_TRUE(fixture.rocket().getSelectedConfiguration().isStageActive(0));
}

// OpenRocket bug 205 (fixed): a removed pod below a part in no rocket keeps Java's design from
// opening (getRocket() throws an IllegalStateException). In a design, a pod on the tube of a pod
// that its parent, the nose cone, could not take: it ends without an error, and every stage of the
// rocket stays active.
TEST(PodHandler, ARemovedPodBelowAPartInNoRocketChangesNoStage)
{
    HandlerFixture fixture;
    auto&          stage = fixture.rocket().addChild(std::make_unique<QtRocket::AxialStage>());
    auto&          nose  = stage.addChild(std::make_unique<QtRocket::NoseCone>());
    fixture.rocket()
        .addChild(std::make_unique<QtRocket::AxialStage>())
        .addChild(std::make_unique<BodyTube>());
    const QtRocket::FlightConfiguration& configuration =
        fixture.rocket().getSelectedConfiguration();
    ASSERT_EQ(configuration.getActiveStageCount(), 2);
    WarningSet       warnings;
    PodHandler       handler(fixture.context(), nose, warnings);
    const HandlerRun run =
        runHandler(handler,
                   "<ExternalPod><Name>Lost</Name><BodyTube><Name>Tube</Name><AttachedParts>"
                   "<ExternalPod><Name>Removed</Name><Removed>1</Removed></ExternalPod>"
                   "</AttachedParts></BodyTube></ExternalPod>");
    EXPECT_TRUE(run.result.has_value());
    EXPECT_EQ(run.texts(), Texts{});
    // The removed pod is the stage of the tube, which is in no rocket.
    const PodSet& lost = handler.getComponent();
    ASSERT_EQ(lost.getChildCount(), 1U);
    EXPECT_EQ(podChildKinds(lost.getChild(0)), (std::vector{ComponentKind::PARALLEL_STAGE}));
    EXPECT_EQ(nose.getChildCount(), 0U);
    EXPECT_EQ(configuration.getActiveStageCount(), 2);
}

// The pod's <BodyTube> is a part one level deeper; beyond the deepest level it is not read.
TEST(PodHandler, ThePodsBodyTubeIsAPartOneLevelDeeper)
{
    PodRocket         rocket;
    WarningSet        warnings;
    PodHandler        handler(rocket.fixture.context(), *rocket.tube, warnings, 3);
    const auto* const tube = dynamic_cast<const QtRocket::BodyTubeHandler*>(
        handler.openElement("BodyTube", {}, warnings).value_or(nullptr));
    ASSERT_NE(tube, nullptr);
    EXPECT_EQ(tube->getDepth(), 4);

    PodHandler deepest(rocket.fixture.context(), *rocket.tube, warnings,
                       QtRocket::ComponentHandler::kMaxDepth);
    WarningSet deeper;
    EXPECT_EQ(deepest.openElement("BodyTube", {}, deeper).value_or(nullptr), nullptr);
    EXPECT_EQ(warningTexts(deeper),
              (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("BodyTube")}));
}

}  // namespace
