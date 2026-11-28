#include "QtRocket/rocket/ComponentScaler.h"

#include <array>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ComponentChangeEvent.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RadiusRingComponent.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/ThicknessRingComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"

// ComponentScaler: the ports of 63 of the 66 JUnit methods of OpenRocket's swing tests
// gui/dialogs/scaledialog/ (23 classes; ScaleSleeveTest's 3 are not ported, QtRocket has no
// Sleeve), one suite per Java class, then QtRocket's own tests of the collection, of scaleAll()
// and of the OpenRocket bugs 67, 70 and 72 that ComponentScaler fixes. The Java tests call the
// private scale() and scaleOffset() of a mocked ScaleDialog through reflection
// (ScaleDialogBaseTest, not ported); the ports call ComponentScaler::scale() and scaleOffset(),
// with Java's expectations, tolerances and messages. Java's scaleOffset() takes the scaleMass
// flag, which only its OverrideScaler read: since bug 70 the overrides are scale()'s, and
// scaleOffset() has no such flag (the ports pass none). A @ParameterizedTest is one test here
// that checks each of its parameters in turn.

namespace
{

using QtRocket::AxialMethod;
using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BugError;
using QtRocket::Bulkhead;
using QtRocket::CenteringRing;
using QtRocket::ComponentChangeEvent;
using QtRocket::ComponentChangeSignal;
using QtRocket::ComponentScaler;
using QtRocket::Coordinate;
using QtRocket::EllipticalFinSet;
using QtRocket::EngineBlock;
using QtRocket::FinSet;
using QtRocket::FreeformFinSet;
using QtRocket::InnerTube;
using QtRocket::LaunchLug;
using QtRocket::MassComponent;
using QtRocket::NoseCone;
using QtRocket::Parachute;
using QtRocket::PodSet;
using QtRocket::RadiusRingComponent;
using QtRocket::RailButton;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::ShockCord;
using QtRocket::Streamer;
using QtRocket::ThicknessRingComponent;
using QtRocket::Transition;
using QtRocket::TrapezoidFinSet;
using QtRocket::TubeCoupler;
using QtRocket::TubeFinSet;

using Scope = ComponentScaler::Scope;

/// The DELTA of the Java classes that declare one.
constexpr double kDelta = 1e-6;

/// The tolerance of the Java classes that compare with a literal 0.001.
constexpr double kMilli = 0.001;

// ======================================================================== IntegrationTest

/// IntegrationTest.scaleEntireRocket(): scaleOffset() (when @p scaleOffsets) and scale() of every
/// component of @p rocket, the rocket included, one component after the other in pre-order
/// (Java's rocket.iterator(true)).
void scaleEntireRocket(Rocket& rocket, double multiplier, bool scaleMass, bool scaleOffsets)
{
    for (RocketComponent& component : rocket.subtree(true))
    {
        if (scaleOffsets)
        {
            ComponentScaler::scaleOffset(component, multiplier);
        }
        ComponentScaler::scale(component, multiplier, scaleMass);
    }
}

// Port of IntegrationTest.testScaleRocket_AllPropertiesScaleCorrectly (the suite
// ScaleIntegrationTest: the simulation tests have a fixture IntegrationTest).
TEST(ScaleIntegrationTest, ScaleRocketAllPropertiesScaleCorrectly)
{
    // ARRANGE: Build a typical rocket structure (Rocket -> Stage -> BT -> (Mass, Streamer))
    Rocket         rocket;
    AxialStage&    stage    = rocket.addChild(std::make_unique<AxialStage>());
    BodyTube&      bt       = stage.addChild(std::make_unique<BodyTube>());
    MassComponent& mass     = bt.addChild(std::make_unique<MassComponent>());
    Streamer&      streamer = bt.addChild(std::make_unique<Streamer>());

    const double multiplier = 2.0;

    // --- Mass Component (Mass & Positional) ---
    mass.setComponentMass(100.0);
    mass.setLength(0.500);
    mass.setRadialPosition(0.010);

    // --- Body Tube (Dimensional & Positional) ---
    bt.setOuterRadiusAutomatic(false);
    bt.setOuterRadius(0.040);
    bt.setLength(1.000);
    bt.setAxialMethod(AxialMethod::ABSOLUTE);
    bt.setAxialOffset(0.100);

    // --- Streamer (Simple Dimensional) ---
    streamer.setStripLength(2.000);

    // --- Rocket Root (Overrides, handled by RocketComponent's OverrideScaler) ---
    rocket.setCGOverridden(true);
    rocket.setOverrideCGX(0.200);
    rocket.setMassOverridden(true);
    rocket.setOverrideMass(5.0);

    // ACT: Scale the entire hierarchy (scaleMass=true, scaleOffsets=true)
    scaleEntireRocket(rocket, multiplier, true, true);

    // --- Mass Component Assertions ---
    EXPECT_NEAR(1.000, mass.getLength(), kDelta)
        << "MassComp Length must scale linearly (0.5 * 2).";
    EXPECT_NEAR(0.020, mass.getRadialPosition(), kDelta)
        << "MassComp RadialPosition must scale linearly (0.01 * 2).";
    EXPECT_NEAR(800.0, mass.getComponentMass(), kDelta)
        << "MassComp Mass must scale cubically (100 * 8).";

    // --- Body Tube Assertions ---
    EXPECT_NEAR(2.000, bt.getLength(), kDelta) << "BodyTube Length must scale linearly (1.0 * 2).";
    EXPECT_NEAR(0.080, bt.getOuterRadius(), kDelta)
        << "BodyTube OuterRadius must scale linearly (0.04 * 2).";
    EXPECT_NEAR(0.200, bt.getAxialOffset(), kDelta)
        << "BodyTube AxialOffset must scale linearly (0.1 * 2).";

    // --- Streamer Assertions ---
    EXPECT_NEAR(4.000, streamer.getStripLength(), kDelta)
        << "Streamer Length must scale linearly (2.0 * 2).";

    // --- Rocket Root Overrides Assertions ---
    EXPECT_NEAR(0.400, rocket.getOverrideCGX(), kDelta)
        << "Rocket CG Override must scale linearly (0.2 * 2).";
    EXPECT_NEAR(40.0, rocket.getOverrideMass(), kDelta)
        << "Rocket Mass Override must scale cubically (5 * 8).";
}

// ================================================================= ScaleBodyComponentTest

// Port of ScaleBodyComponentTest.testBodyComponent.
TEST(ScaleBodyComponentTest, BodyComponent)
{
    BodyTube tube;
    tube.setLength(100.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(tube, 0.5, false);
    EXPECT_NEAR(50.0, tube.getLength(), kMilli) << "Body length should be halved";

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(tube, 1.5, false);
    EXPECT_NEAR(75.0, tube.getLength(), kMilli) << "Body length should be 50 * 1.5";
}

// ====================================================================== ScaleBodyTubeTest

// Port of ScaleBodyTubeTest.testDimensionsScale_ScaleUp.
TEST(ScaleBodyTubeTest, DimensionsScaleScaleUp)
{
    BodyTube tube;
    tube.setOuterRadiusAutomatic(false);
    tube.setOuterRadius(0.020);
    tube.setMotorOverhang(0.015);

    ComponentScaler::scale(tube, 2.0, false);

    EXPECT_NEAR(0.040, tube.getOuterRadius(), kDelta) << "OuterRadius must scale linearly.";
    EXPECT_NEAR(0.030, tube.getMotorOverhang(), kDelta) << "MotorOverhang must scale linearly.";
    EXPECT_FALSE(tube.isOuterRadiusAutomatic()) << "Automatic flag should remain OFF.";
}

// Port of ScaleBodyTubeTest.testDimensionsScale_ScaleDown.
TEST(ScaleBodyTubeTest, DimensionsScaleScaleDown)
{
    BodyTube tube;
    tube.setOuterRadiusAutomatic(false);
    tube.setOuterRadius(0.100);
    tube.setMotorOverhang(0.050);

    ComponentScaler::scale(tube, 0.5, false);

    EXPECT_NEAR(0.050, tube.getOuterRadius(), kDelta) << "OuterRadius must scale down linearly.";
    EXPECT_NEAR(0.025, tube.getMotorOverhang(), kDelta)
        << "MotorOverhang must scale down linearly.";
}

// Port of ScaleBodyTubeTest.testLengthScale.
TEST(ScaleBodyTubeTest, LengthScale)
{
    BodyTube tube;
    tube.setLength(0.500);

    ComponentScaler::scale(tube, 1.5, false);

    EXPECT_NEAR(0.750, tube.getLength(), kDelta) << "Length must scale linearly.";
}

// Port of ScaleBodyTubeTest.testOuterRadius_AutomaticOn: the body tube takes its radius from the
// nose cone ahead of it.
TEST(ScaleBodyTubeTest, OuterRadiusAutomaticOn)
{
    Rocket      rocket;
    AxialStage& stage = rocket.addChild(std::make_unique<AxialStage>());

    // Source Component: Provides the fixed radius
    NoseCone& noseCone = stage.addChild(std::make_unique<NoseCone>());
    noseCone.setAftRadius(0.050);
    noseCone.setAftRadiusAutomatic(false);

    // Subject Component: Reads the automatic radius
    BodyTube& subject = stage.addChild(std::make_unique<BodyTube>());
    subject.setMotorOverhang(0.010);

    // CRITICAL: Set automatic AFTER the subject is in the tree
    subject.setOuterRadiusAutomatic(true);

    const double originalRadius = subject.getOuterRadius();
    ASSERT_NEAR(0.050, originalRadius, kDelta)
        << "Setup verification: Subject must read the 0.050m radius from the NoseCone.";

    ComponentScaler::scale(subject, 3.0, false);

    EXPECT_NEAR(originalRadius, subject.getOuterRadius(), kDelta)
        << "OuterRadius must NOT be scaled when Automatic is TRUE.";
    EXPECT_NEAR(0.030, subject.getMotorOverhang(), kDelta)
        << "MotorOverhang must be scaled linearly.";
    EXPECT_TRUE(subject.isOuterRadiusAutomatic())
        << "The automatic flag must remain TRUE when scaling is correctly skipped.";
}

// ============================================================= ScaleComponentAssemblyTest

// Port of ScaleComponentAssemblyTest.testPodSet_RadiusOffset_ScaleUp.
TEST(ScaleComponentAssemblyTest, PodSetRadiusOffsetScaleUp)
{
    PodSet podSet;
    podSet.setRadiusOffset(0.050);

    ComponentScaler::scaleOffset(podSet, 2.0);

    EXPECT_NEAR(0.100, podSet.getRadiusOffset(), kDelta)
        << "PodSet RadiusOffset must scale linearly.";
}

// Port of ScaleComponentAssemblyTest.testPodSet_RadiusOffset_ScaleDown.
TEST(ScaleComponentAssemblyTest, PodSetRadiusOffsetScaleDown)
{
    PodSet podSet;
    podSet.setRadiusOffset(0.120);

    ComponentScaler::scaleOffset(podSet, 0.5);

    EXPECT_NEAR(0.060, podSet.getRadiusOffset(), kDelta)
        << "PodSet RadiusOffset must scale linearly.";
}

/// ScaleComponentAssemblyTest.testAssembly_Length for one parameter.
void expectAssemblyLengthNotScaled(RocketComponent& comp, const std::string& className)
{
    const double originalLength = comp.getLength();

    ComponentScaler::scale(comp, 2.0, false);

    EXPECT_NEAR(originalLength, comp.getLength(), kDelta)
        << className << ": Length must NOT be scaled by general dimension scaling.";
}

// Port of ScaleComponentAssemblyTest.testAssembly_Length, over its parameters
// componentAssemblyComponents(): a PodSet and an AxialStage.
TEST(ScaleComponentAssemblyTest, AssemblyLength)
{
    PodSet     podSet;
    AxialStage stage;
    expectAssemblyLengthNotScaled(podSet, "PodSet");
    expectAssemblyLengthNotScaled(stage, "AxialStage");
}

// Port of ScaleComponentAssemblyTest.testAxialStage_RadiusOffset.
TEST(ScaleComponentAssemblyTest, AxialStageRadiusOffset)
{
    AxialStage   stage;
    const double originalOffset = stage.getRadiusOffset();

    ComponentScaler::scaleOffset(stage, 2.0);

    EXPECT_NEAR(originalOffset, stage.getRadiusOffset(), kDelta)
        << "AxialStage RadiusOffset must NOT be scaled.";
}

// ============================================================== ScaleEllipticalFinSetTest

// Port of ScaleEllipticalFinSetTest.testDimensionsScale_ScaleUp.
TEST(ScaleEllipticalFinSetTest, DimensionsScaleScaleUp)
{
    EllipticalFinSet fins;
    fins.setLength(0.150);
    fins.setHeight(0.050);

    ComponentScaler::scale(fins, 2.0, false);

    EXPECT_NEAR(0.300, fins.getLength(), kDelta) << "Length must scale linearly.";
    EXPECT_NEAR(0.100, fins.getHeight(), kDelta) << "Height must scale linearly.";
}

// Port of ScaleEllipticalFinSetTest.testDimensionsScale_ScaleDown.
TEST(ScaleEllipticalFinSetTest, DimensionsScaleScaleDown)
{
    EllipticalFinSet fins;
    fins.setLength(0.400);
    fins.setHeight(0.160);

    ComponentScaler::scale(fins, 0.25, false);

    EXPECT_NEAR(0.100, fins.getLength(), kDelta) << "Length must scale down linearly.";
    EXPECT_NEAR(0.040, fins.getHeight(), kDelta) << "Height must scale down linearly.";
}

// Port of ScaleEllipticalFinSetTest.testDimensionsScale_ScaleDownThenUp.
TEST(ScaleEllipticalFinSetTest, DimensionsScaleScaleDownThenUp)
{
    EllipticalFinSet fins;
    const double     originalLength = 0.220;
    const double     originalHeight = 0.080;
    fins.setLength(originalLength);
    fins.setHeight(originalHeight);

    ComponentScaler::scale(fins, 0.5, false);
    ComponentScaler::scale(fins, 2.0, false);

    EXPECT_NEAR(originalLength, fins.getLength(), kDelta)
        << "Length must revert to original after 0.5 then 2.0 scaling.";
    EXPECT_NEAR(originalHeight, fins.getHeight(), kDelta)
        << "Height must revert to original after 0.5 then 2.0 scaling.";
}

// =================================================================== ScaleEngineBlockTest

// Port of ScaleEngineBlockTest.testScaleUp_AutomaticOff: the outer radius first, then the
// thickness.
TEST(ScaleEngineBlockTest, ScaleUpAutomaticOff)
{
    EngineBlock block;
    block.setOuterRadiusAutomatic(false);
    block.setOuterRadius(0.020);
    block.setThickness(0.005);

    ComponentScaler::scale(block, 2.0, false);

    EXPECT_NEAR(0.040, block.getOuterRadius(), kDelta) << "OR must scale linearly.";
    EXPECT_NEAR(0.010, block.getThickness(), kDelta) << "T must scale linearly.";
    EXPECT_NEAR(0.030, block.getInnerRadius(), kDelta) << "IR must match the difference.";
}

// Port of ScaleEngineBlockTest.testScaleDown_AutomaticOff: the thickness first, then the outer
// radius; the thickness is the outer radius (no inner radius).
TEST(ScaleEngineBlockTest, ScaleDownAutomaticOff)
{
    EngineBlock block;
    block.setOuterRadiusAutomatic(false);
    block.setOuterRadius(0.040);
    block.setThickness(0.040);

    ComponentScaler::scale(block, 0.5, false);

    EXPECT_NEAR(0.020, block.getOuterRadius(), kDelta) << "OR must scale linearly.";
    EXPECT_NEAR(0.020, block.getThickness(), kDelta) << "T must scale linearly.";
    EXPECT_NEAR(0.000, block.getInnerRadius(), kDelta) << "IR must be 0.0.";
}

// Port of ScaleEngineBlockTest.testExclusion_AutomaticOn.
TEST(ScaleEngineBlockTest, ExclusionAutomaticOn)
{
    EngineBlock  block;
    const double initialOR = 0.020;
    const double initialT  = 0.002;
    block.setOuterRadius(initialOR);
    block.setThickness(initialT);
    block.setOuterRadiusAutomatic(true);

    const double multiplier = 3.0;
    ComponentScaler::scale(block, multiplier, false);

    EXPECT_NEAR(initialOR, block.getOuterRadius(), kDelta)
        << "OR must NOT be scaled when Automatic is TRUE.";
    const double expectedT = initialT * multiplier;
    EXPECT_NEAR(expectedT, block.getThickness(), kDelta) << "T must still scale (0.002 * 3.0).";
    const double expectedIR = initialOR - expectedT;
    EXPECT_NEAR(expectedIR, block.getInnerRadius(), kDelta) << "IR must reflect the new thickness.";
    EXPECT_TRUE(block.isOuterRadiusAutomatic()) << "Automatic flag must remain TRUE.";
}

// Port of ScaleEngineBlockTest.testBoundary_AutomaticOn_MultiplierOne.
TEST(ScaleEngineBlockTest, BoundaryAutomaticOnMultiplierOne)
{
    EngineBlock  block;
    const double initialOR = 0.035;
    const double initialT  = 0.004;
    block.setOuterRadius(initialOR);
    block.setThickness(initialT);
    block.setOuterRadiusAutomatic(true);

    ComponentScaler::scale(block, 1.0, false);

    EXPECT_NEAR(initialOR, block.getOuterRadius(), kDelta) << "OR must be unchanged.";
    EXPECT_NEAR(initialT, block.getThickness(), kDelta) << "T must be unchanged.";
    EXPECT_TRUE(block.isOuterRadiusAutomatic()) << "Automatic flag must remain TRUE.";
}

// ================================================================ ScaleFreeformFinSetTest

// Port of ScaleFreeformFinSetTest.testFreeformFinSet. (Java's second step checks the y of
// pointsStep1[1] again, not of pointsStep2[1]; ported as written.)
TEST(ScaleFreeformFinSetTest, FreeformFinSet)
{
    FreeformFinSet                  fins;
    const std::array<Coordinate, 3> originalPoints{Coordinate{0, 0}, Coordinate{1.0, 0},
                                                   Coordinate{0, 1.0}};
    fins.setPoints(originalPoints);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(fins, 0.5, false);
    const std::vector<Coordinate> pointsStep1 = fins.getFinPoints();
    ASSERT_EQ(3U, pointsStep1.size());

    EXPECT_NEAR(0.5, pointsStep1[1].x, kMilli);
    EXPECT_NEAR(0.0, pointsStep1[1].y, kMilli);
    EXPECT_NEAR(0.0, pointsStep1[2].x, kMilli);
    EXPECT_NEAR(0.5, pointsStep1[2].y, kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(fins, 1.5, false);
    const std::vector<Coordinate> pointsStep2 = fins.getFinPoints();
    ASSERT_EQ(3U, pointsStep2.size());

    EXPECT_NEAR(0.75, pointsStep2[1].x, kMilli);
    EXPECT_NEAR(0.0, pointsStep1[1].y, kMilli);
    EXPECT_NEAR(0.0, pointsStep2[2].x, kMilli);
    EXPECT_NEAR(0.75, pointsStep2[2].y, kMilli);
}

// ===================================================================== ScaleInnerTubeTest

// Port of ScaleInnerTubeTest.testInnerTube.
TEST(ScaleInnerTubeTest, InnerTube)
{
    InnerTube tube;
    tube.setMotorOverhang(6.0);
    tube.setAxialOffset(12.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(tube, 0.5, false);
    ComponentScaler::scaleOffset(tube, 0.5);

    EXPECT_NEAR(3.0, tube.getMotorOverhang(), kMilli);
    EXPECT_NEAR(6.0, tube.getAxialOffset(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(tube, 1.5, false);
    ComponentScaler::scaleOffset(tube, 1.5);

    EXPECT_NEAR(4.5, tube.getMotorOverhang(), kMilli);
    EXPECT_NEAR(9.0, tube.getAxialOffset(), kMilli);
}

// ===================================================================== ScaleLaunchLugTest

// Port of ScaleLaunchLugTest.testLaunchLug.
TEST(ScaleLaunchLugTest, LaunchLug)
{
    LaunchLug lug;
    lug.setLength(40.0);
    lug.setOuterRadius(4.0);
    lug.setThickness(0.5);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(lug, 0.5, false);

    EXPECT_NEAR(20.0, lug.getLength(), kMilli);
    EXPECT_NEAR(2.0, lug.getOuterRadius(), kMilli);
    EXPECT_NEAR(0.25, lug.getThickness(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(lug, 1.5, false);

    EXPECT_NEAR(30.0, lug.getLength(), kMilli);
    EXPECT_NEAR(3.0, lug.getOuterRadius(), kMilli);
    EXPECT_NEAR(0.375, lug.getThickness(), kMilli);
}

// ================================================================= ScaleMassComponentTest

// Port of ScaleMassComponentTest.testMassScale_ScaleUp.
TEST(ScaleMassComponentTest, MassScaleScaleUp)
{
    MassComponent massComp;
    massComp.setComponentMass(1.0);

    // Expected mass: 1.0 * 2.0^3 = 8.0
    ComponentScaler::scale(massComp, 2.0, true);

    EXPECT_NEAR(8.0, massComp.getComponentMass(), kDelta) << "Mass must scale cubically.";
}

// Port of ScaleMassComponentTest.testMassScale_ScaleDown.
TEST(ScaleMassComponentTest, MassScaleScaleDown)
{
    MassComponent massComp;
    massComp.setComponentMass(16.0);

    // Expected mass: 16.0 * 0.5^3 = 2.0
    ComponentScaler::scale(massComp, 0.5, true);

    EXPECT_NEAR(2.0, massComp.getComponentMass(), kDelta) << "Mass must scale cubically.";
}

// Port of ScaleMassComponentTest.testMassScale_FlagFalse_Unchanged.
TEST(ScaleMassComponentTest, MassScaleFlagFalseUnchanged)
{
    MassComponent massComp;
    massComp.setComponentMass(10.0);

    ComponentScaler::scale(massComp, 2.0, false);

    EXPECT_NEAR(10.0, massComp.getComponentMass(), kDelta)
        << "Mass must remain unchanged when scaleMass is false.";
}

// Port of ScaleMassComponentTest.testDimensionsScale.
TEST(ScaleMassComponentTest, DimensionsScale)
{
    MassComponent massComp;
    massComp.setLength(10.0);
    massComp.setRadius(2.0);
    massComp.setRadiusAutomatic(false);

    ComponentScaler::scale(massComp, 1.5, false);

    EXPECT_NEAR(15.0, massComp.getLength(), kDelta) << "Length must scale linearly.";
    EXPECT_NEAR(3.0, massComp.getRadius(), kDelta) << "Radius must scale linearly.";
}

// Port of ScaleMassComponentTest.testRadialPositionScale_Linear.
TEST(ScaleMassComponentTest, RadialPositionScaleLinear)
{
    MassComponent massComp;
    massComp.setRadialPosition(5.0);

    ComponentScaler::scaleOffset(massComp, 0.5);

    EXPECT_NEAR(2.5, massComp.getRadialPosition(), kDelta) << "RadialPosition must scale linearly.";
}

// Port of ScaleMassComponentTest.testAllProperties_ScaleDownThenUp.
TEST(ScaleMassComponentTest, AllPropertiesScaleDownThenUp)
{
    MassComponent massComp;
    const double  originalLength = 10.0;
    const double  originalMass   = 8.0;
    massComp.setLength(originalLength);
    massComp.setComponentMass(originalMass);

    ComponentScaler::scale(massComp, 0.5, true);
    ComponentScaler::scale(massComp, 2.0, true);

    EXPECT_NEAR(originalLength, massComp.getLength(), kDelta) << "Length must revert to original.";
    EXPECT_NEAR(originalMass, massComp.getComponentMass(), kDelta)
        << "Mass must revert to original.";
}

// ==================================================================== ScaleMassObjectTest

// Port of ScaleMassObjectTest.testMassObject (on a MassComponent, as in Java).
TEST(ScaleMassObjectTest, MassObject)
{
    MassComponent mass;
    mass.setLength(10.0);
    mass.setRadius(2.0);
    mass.setRadiusAutomatic(false);
    mass.setRadialPosition(6.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(mass, 0.5, false);
    ComponentScaler::scaleOffset(mass, 0.5);

    EXPECT_NEAR(5.0, mass.getLength(), kMilli);
    EXPECT_NEAR(1.0, mass.getRadius(), kMilli);
    EXPECT_NEAR(3.0, mass.getRadialPosition(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(mass, 1.5, false);
    ComponentScaler::scaleOffset(mass, 1.5);

    EXPECT_NEAR(7.5, mass.getLength(), kMilli);
    EXPECT_NEAR(1.5, mass.getRadius(), kMilli);
    EXPECT_NEAR(4.5, mass.getRadialPosition(), kMilli);
}

// ====================================================================== ScaleNoseConeTest

// Port of ScaleNoseConeTest.testNoseCone.
TEST(ScaleNoseConeTest, NoseCone)
{
    NoseCone nose;
    nose.setLength(40.0);
    nose.setBaseRadius(10.0);
    nose.setBaseRadiusAutomatic(false);
    nose.setShoulderLength(4.0);
    nose.setShoulderRadius(8.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(nose, 0.5, false);

    EXPECT_NEAR(20.0, nose.getLength(), kMilli);
    EXPECT_NEAR(5.0, nose.getBaseRadius(), kMilli);
    EXPECT_NEAR(2.0, nose.getShoulderLength(), kMilli);
    EXPECT_NEAR(4.0, nose.getShoulderRadius(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(nose, 1.5, false);

    EXPECT_NEAR(30.0, nose.getLength(), kMilli);
    EXPECT_NEAR(7.5, nose.getBaseRadius(), kMilli);
    EXPECT_NEAR(3.0, nose.getShoulderLength(), kMilli);
    EXPECT_NEAR(6.0, nose.getShoulderRadius(), kMilli);
}

// ===================================================================== ScaleParachuteTest

// Port of ScaleParachuteTest.testParachute.
TEST(ScaleParachuteTest, Parachute)
{
    Parachute chute;
    chute.setDiameter(60.0);
    chute.setLineLength(40.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(chute, 0.5, false);

    EXPECT_NEAR(30.0, chute.getDiameter(), kMilli);
    EXPECT_NEAR(20.0, chute.getLineLength(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(chute, 1.5, false);

    EXPECT_NEAR(45.0, chute.getDiameter(), kMilli);
    EXPECT_NEAR(30.0, chute.getLineLength(), kMilli);
}

// ==================================================================== ScaleRadiusRingTest

/// ScaleRadiusRingTest.centeringRingComponentsManual()'s ring: both radii manual.
void makeRadiiManual(CenteringRing& ring)
{
    ring.setOuterRadiusAutomatic(false);
    ring.setInnerRadiusAutomatic(false);
}

/// ScaleRadiusRingTest.testDimensionsScale_ScaleUp for one parameter: the outer radius first,
/// then the inner radius.
void expectRadiusRingScalesUp(RadiusRingComponent& comp)
{
    comp.setOuterRadius(0.040);
    comp.setInnerRadius(0.025);

    ComponentScaler::scale(comp, 2.0, false);

    const double expectedOR = 0.080;
    const double expectedIR = 0.050;
    EXPECT_NEAR(expectedOR, comp.getOuterRadius(), kDelta) << "OuterRadius must scale linearly.";
    EXPECT_NEAR(expectedIR, comp.getInnerRadius(), kDelta) << "InnerRadius must scale linearly.";
    EXPECT_NEAR(expectedOR - expectedIR, comp.getThickness(), kDelta)
        << "Thickness must match the difference.";
}

/// ScaleRadiusRingTest.testDimensionsScale_ScaleDown for one parameter: the inner radius first,
/// then the outer radius.
void expectRadiusRingScalesDown(RadiusRingComponent& comp)
{
    comp.setOuterRadius(0.080);
    comp.setInnerRadius(0.050);

    ComponentScaler::scale(comp, 0.5, false);

    const double expectedOR = 0.040;
    const double expectedIR = 0.025;
    EXPECT_NEAR(expectedOR, comp.getOuterRadius(), kDelta)
        << "OuterRadius must scale down linearly.";
    EXPECT_NEAR(expectedIR, comp.getInnerRadius(), kDelta)
        << "InnerRadius must scale down linearly.";
    EXPECT_NEAR(expectedOR - expectedIR, comp.getThickness(), kDelta)
        << "Thickness must match the difference.";
}

// Port of ScaleRadiusRingTest.testDimensionsScale_ScaleUp, over its parameter
// centeringRingComponentsManual().
TEST(ScaleRadiusRingTest, DimensionsScaleScaleUp)
{
    CenteringRing ring;
    makeRadiiManual(ring);
    expectRadiusRingScalesUp(ring);
}

// Port of ScaleRadiusRingTest.testDimensionsScale_ScaleDown, over its parameter
// centeringRingComponentsManual().
TEST(ScaleRadiusRingTest, DimensionsScaleScaleDown)
{
    CenteringRing ring;
    makeRadiiManual(ring);
    expectRadiusRingScalesDown(ring);
}

// Port of ScaleRadiusRingTest.testInnerRadius_AutomaticOn.
TEST(ScaleRadiusRingTest, InnerRadiusAutomaticOn)
{
    CenteringRing comp;

    // 1. Set OR state: Manual (scales)
    comp.setOuterRadiusAutomatic(false);
    comp.setOuterRadius(0.050);

    // 2. Set IR value (resets flag), then set flag TRUE LAST (critical order)
    comp.setInnerRadius(0.020);
    comp.setInnerRadiusAutomatic(true);

    const double originalIR = comp.getInnerRadius();

    ComponentScaler::scale(comp, 2.0, false);

    EXPECT_NEAR(0.100, comp.getOuterRadius(), kDelta) << "OuterRadius must scale.";
    EXPECT_NEAR(originalIR, comp.getInnerRadius(), kDelta)
        << "InnerRadius must NOT scale when Automatic is TRUE.";
}

// Port of ScaleRadiusRingTest.testBulkhead_InnerRadiusIsFixedZero.
TEST(ScaleRadiusRingTest, BulkheadInnerRadiusIsFixedZero)
{
    Bulkhead bulkhead;
    bulkhead.setOuterRadiusAutomatic(false);
    bulkhead.setOuterRadius(0.030);

    ComponentScaler::scale(bulkhead, 2.0, false);

    EXPECT_NEAR(0.060, bulkhead.getOuterRadius(), kDelta) << "Bulkhead OuterRadius must scale.";
    EXPECT_NEAR(0.0, bulkhead.getInnerRadius(), kDelta) << "Bulkhead InnerRadius must remain 0.0.";
}

// Port of ScaleRadiusRingTest.testInheritedProperties_ScaleLinearly.
TEST(ScaleRadiusRingTest, InheritedPropertiesScaleLinearly)
{
    CenteringRing comp;
    comp.setLength(0.010);
    comp.setRadialPosition(0.005);

    ComponentScaler::scale(comp, 2.0, false);
    ComponentScaler::scaleOffset(comp, 2.0);

    EXPECT_NEAR(0.020, comp.getLength(), kDelta) << "Length must scale linearly.";
    EXPECT_NEAR(0.010, comp.getRadialPosition(), kDelta) << "RadialPosition must scale linearly.";
}

// ==================================================================== ScaleRailButtonTest

// Port of ScaleRailButtonTest.testDimensionsScale_ScaleUp: the outer diameter, inner diameter,
// total height, base height and flange height in this order.
TEST(ScaleRailButtonTest, DimensionsScaleScaleUp)
{
    RailButton button;
    button.setOuterDiameter(0.010);
    button.setInnerDiameter(0.005);
    button.setTotalHeight(0.020);
    button.setBaseHeight(0.008);
    button.setFlangeHeight(0.004);

    ComponentScaler::scale(button, 2.0, false);

    EXPECT_NEAR(0.020, button.getOuterDiameter(), kDelta) << "OuterDiameter must scale linearly.";
    EXPECT_NEAR(0.010, button.getInnerDiameter(), kDelta) << "InnerDiameter must scale linearly.";
    EXPECT_NEAR(0.040, button.getTotalHeight(), kDelta) << "TotalHeight must scale linearly.";
    EXPECT_NEAR(0.016, button.getBaseHeight(), kDelta) << "BaseHeight must scale linearly.";
    EXPECT_NEAR(0.008, button.getFlangeHeight(), kDelta) << "FlangeHeight must scale linearly.";
}

// Port of ScaleRailButtonTest.testDimensionsScale_ScaleDown: the inner diameter, outer diameter,
// base height, flange height and total height in this order.
TEST(ScaleRailButtonTest, DimensionsScaleScaleDown)
{
    RailButton button;
    button.setOuterDiameter(0.020);
    button.setInnerDiameter(0.010);
    button.setTotalHeight(0.040);
    button.setBaseHeight(0.016);
    button.setFlangeHeight(0.008);

    ComponentScaler::scale(button, 0.5, false);

    EXPECT_NEAR(0.010, button.getOuterDiameter(), kDelta)
        << "OuterDiameter must scale down linearly.";
    EXPECT_NEAR(0.005, button.getInnerDiameter(), kDelta)
        << "InnerDiameter must scale down linearly.";
    EXPECT_NEAR(0.020, button.getTotalHeight(), kDelta) << "TotalHeight must scale down linearly.";
    EXPECT_NEAR(0.008, button.getBaseHeight(), kDelta) << "BaseHeight must scale down linearly.";
    EXPECT_NEAR(0.004, button.getFlangeHeight(), kDelta)
        << "FlangeHeight must scale down linearly.";
}

// Port of ScaleRailButtonTest.testPositionalScale_InstanceSeparation.
TEST(ScaleRailButtonTest, PositionalScaleInstanceSeparation)
{
    RailButton button;
    button.setInstanceSeparation(0.500);

    ComponentScaler::scaleOffset(button, 1.5);

    EXPECT_NEAR(0.750, button.getInstanceSeparation(), kDelta)
        << "InstanceSeparation must scale linearly.";
}

// Port of ScaleRailButtonTest.testAllProperties_ScaleDownThenUp.
TEST(ScaleRailButtonTest, AllPropertiesScaleDownThenUp)
{
    RailButton   button;
    const double originalOD  = 0.015;
    const double originalSep = 0.600;
    button.setOuterDiameter(originalOD);
    button.setInstanceSeparation(originalSep);

    ComponentScaler::scale(button, 0.5, false);
    ComponentScaler::scaleOffset(button, 0.5);

    ComponentScaler::scale(button, 2.0, false);
    ComponentScaler::scaleOffset(button, 2.0);

    EXPECT_NEAR(originalOD, button.getOuterDiameter(), kDelta)
        << "OuterDiameter must revert to original.";
    EXPECT_NEAR(originalSep, button.getInstanceSeparation(), kDelta)
        << "InstanceSeparation must revert to original.";
}

// ============================================================== ScaleRocketComponentTest

// Port of ScaleRocketComponentTest.testRocketComponent_Overrides, with the call of OpenRocket
// bug 70's fix: Java scales the overrides in scaleOffset() (its OverrideScaler is an offset
// scaler, so "Update explicit mass values" needed "Scale component offsets"); here they are
// dimensions, which scale() scales. The expectations are Java's.
TEST(ScaleRocketComponentTest, RocketComponentOverrides)
{
    // We use BodyTube as a concrete implementation of RocketComponent
    BodyTube comp;

    comp.setCGOverridden(true);
    comp.setOverrideCGX(10.0);

    comp.setMassOverridden(true);
    comp.setOverrideMass(8.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(comp, 0.5, true);

    EXPECT_NEAR(5.0, comp.getOverrideCGX(), kMilli) << "Override CGX should halve";
    // Mass scales by cube: 0.5^3 = 0.125. Mass 8 * 0.125 = 1.0
    EXPECT_NEAR(1.0, comp.getOverrideMass(), kMilli) << "Override Mass should scale by cube (0.5)";

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(comp, 1.5, true);

    EXPECT_NEAR(7.5, comp.getOverrideCGX(), kMilli) << "Override CGX should scale by 1.5";
    // Previous Mass (1.0) * 1.5^3 (3.375) = 3.375
    EXPECT_NEAR(3.375, comp.getOverrideMass(), kMilli)
        << "Override Mass should scale by cube (1.5)";
}

// ==================================================================== ScaleShockCordTest

// Port of ScaleShockCordTest.testShockCord.
TEST(ScaleShockCordTest, ShockCord)
{
    ShockCord cord;
    cord.setCordLength(100.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(cord, 0.5, false);
    EXPECT_NEAR(50.0, cord.getCordLength(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(cord, 1.5, false);
    EXPECT_NEAR(75.0, cord.getCordLength(), kMilli);
}

// ===================================================================== ScaleStreamerTest

// Port of ScaleStreamerTest.testDimensionsScale_ScaleUp.
TEST(ScaleStreamerTest, DimensionsScaleScaleUp)
{
    Streamer streamer;
    streamer.setStripLength(0.75);
    streamer.setStripWidth(0.05);

    ComponentScaler::scale(streamer, 3.0, false);

    EXPECT_NEAR(2.25, streamer.getStripLength(), kDelta) << "StripLength must scale linearly.";
    EXPECT_NEAR(0.15, streamer.getStripWidth(), kDelta) << "StripWidth must scale linearly.";
}

// Port of ScaleStreamerTest.testDimensionsScale_ScaleDown.
TEST(ScaleStreamerTest, DimensionsScaleScaleDown)
{
    Streamer streamer;
    streamer.setStripLength(1.0);
    streamer.setStripWidth(0.2);

    ComponentScaler::scale(streamer, 0.5, false);

    EXPECT_NEAR(0.5, streamer.getStripLength(), kDelta) << "StripLength must scale down linearly.";
    EXPECT_NEAR(0.1, streamer.getStripWidth(), kDelta) << "StripWidth must scale down linearly.";
}

// Port of ScaleStreamerTest.testDimensionsScale_MultiplierOne.
TEST(ScaleStreamerTest, DimensionsScaleMultiplierOne)
{
    Streamer streamer;
    streamer.setStripLength(0.55);
    streamer.setStripWidth(0.12);

    ComponentScaler::scale(streamer, 1.0, false);

    EXPECT_NEAR(0.55, streamer.getStripLength(), kDelta)
        << "StripLength must be unchanged when multiplier is 1.0.";
    EXPECT_NEAR(0.12, streamer.getStripWidth(), kDelta)
        << "StripWidth must be unchanged when multiplier is 1.0.";
}

// Port of ScaleStreamerTest.testDimensionsScale_ScaleDownThenUp.
TEST(ScaleStreamerTest, DimensionsScaleScaleDownThenUp)
{
    Streamer     streamer;
    const double originalLength = 0.9;
    const double originalWidth  = 0.3;
    streamer.setStripLength(originalLength);
    streamer.setStripWidth(originalWidth);

    ComponentScaler::scale(streamer, 0.5, false);
    ComponentScaler::scale(streamer, 2.0, false);

    EXPECT_NEAR(originalLength, streamer.getStripLength(), kDelta)
        << "StripLength must return to original state.";
    EXPECT_NEAR(originalWidth, streamer.getStripWidth(), kDelta)
        << "StripWidth must return to original state.";
}

// Port of ScaleStreamerTest.testMassScaling_FlagTrue.
TEST(ScaleStreamerTest, MassScalingFlagTrue)
{
    Streamer streamer;
    streamer.setStripLength(1.0);
    streamer.setStripWidth(0.1);

    ComponentScaler::scale(streamer, 2.0, true);

    EXPECT_NEAR(2.0, streamer.getStripLength(), kDelta)
        << "StripLength must be linear despite scaleMass=true.";
    EXPECT_NEAR(0.2, streamer.getStripWidth(), kDelta)
        << "StripWidth must be linear despite scaleMass=true.";
}

// ======================================================= ScaleThicknessRingComponentTest

/// ScaleThicknessRingComponentTest.thicknessRingComponents()'s components: an engine block and a
/// tube coupler, both with a manual outer radius.
struct ThicknessRings
{
    EngineBlock block;
    TubeCoupler coupler;

    ThicknessRings()
    {
        block.setOuterRadiusAutomatic(false);
        coupler.setOuterRadiusAutomatic(false);
    }
};

/// ScaleThicknessRingComponentTest.testDimensionsScale_ScaleUp for one parameter: the outer
/// radius first, then the thickness.
void expectThicknessRingScalesUp(ThicknessRingComponent& comp, const std::string& className)
{
    comp.setOuterRadius(0.020);
    comp.setThickness(0.005);

    ComponentScaler::scale(comp, 2.0, false);

    EXPECT_NEAR(0.040, comp.getOuterRadius(), kDelta) << className << ": OR must scale linearly.";
    EXPECT_NEAR(0.010, comp.getThickness(), kDelta) << className << ": T must scale linearly.";
    EXPECT_NEAR(0.030, comp.getInnerRadius(), kDelta)
        << className << ": IR must match the difference.";
}

/// ScaleThicknessRingComponentTest.testDimensionsScale_ScaleDown for one parameter: the
/// thickness first, then the outer radius (the thickness is the outer radius).
void expectThicknessRingScalesDown(ThicknessRingComponent& comp, const std::string& className)
{
    comp.setOuterRadius(0.040);
    comp.setThickness(0.040);

    ComponentScaler::scale(comp, 0.5, false);

    EXPECT_NEAR(0.020, comp.getOuterRadius(), kDelta) << className << ": OR must scale linearly.";
    EXPECT_NEAR(0.020, comp.getThickness(), kDelta) << className << ": T must scale linearly.";
    EXPECT_NEAR(0.000, comp.getInnerRadius(), kDelta) << className << ": IR must be 0.0.";
}

/// ScaleThicknessRingComponentTest.testOuterRadius_AutomaticOn for one parameter, after
/// @p setAutomatic made its outer radius automatic.
void expectThicknessRingSkipsAutomaticRadius(ThicknessRingComponent& comp,
                                             const std::string&      className,
                                             void (*setAutomatic)(ThicknessRingComponent&))
{
    const double initialOR = 0.020;
    const double initialT  = 0.002;
    comp.setOuterRadius(initialOR);
    comp.setThickness(initialT);

    // Set flag to TRUE (Must use the public wrapper on the concrete component)
    setAutomatic(comp);

    const double multiplier = 3.0;
    ComponentScaler::scale(comp, multiplier, false);

    EXPECT_NEAR(initialOR, comp.getOuterRadius(), kDelta)
        << className << ": OR must NOT be scaled when Automatic is TRUE.";
    EXPECT_NEAR(initialT * multiplier, comp.getThickness(), kDelta)
        << className << ": T must still scale (0.002 * 3.0).";
    EXPECT_NEAR(initialOR - (initialT * multiplier), comp.getInnerRadius(), kDelta)
        << className << ": IR must reflect the new thickness (0.020 - 0.006 = 0.014).";
}

void setEngineBlockRadiusAutomatic(ThicknessRingComponent& comp)
{
    dynamic_cast<EngineBlock&>(comp).setOuterRadiusAutomatic(true);
}

void setTubeCouplerRadiusAutomatic(ThicknessRingComponent& comp)
{
    dynamic_cast<TubeCoupler&>(comp).setOuterRadiusAutomatic(true);
}

// Port of ScaleThicknessRingComponentTest.testDimensionsScale_ScaleUp, over its parameters
// thicknessRingComponents().
TEST(ScaleThicknessRingComponentTest, DimensionsScaleScaleUp)
{
    ThicknessRings rings;
    expectThicknessRingScalesUp(rings.block, "EngineBlock");
    expectThicknessRingScalesUp(rings.coupler, "TubeCoupler");
}

// Port of ScaleThicknessRingComponentTest.testDimensionsScale_ScaleDown, over its parameters
// thicknessRingComponents().
TEST(ScaleThicknessRingComponentTest, DimensionsScaleScaleDown)
{
    ThicknessRings rings;
    expectThicknessRingScalesDown(rings.block, "EngineBlock");
    expectThicknessRingScalesDown(rings.coupler, "TubeCoupler");
}

// Port of ScaleThicknessRingComponentTest.testOuterRadius_AutomaticOn, over its parameters
// thicknessRingComponents().
TEST(ScaleThicknessRingComponentTest, OuterRadiusAutomaticOn)
{
    ThicknessRings rings;
    expectThicknessRingSkipsAutomaticRadius(rings.block, "EngineBlock",
                                            &setEngineBlockRadiusAutomatic);
    expectThicknessRingSkipsAutomaticRadius(rings.coupler, "TubeCoupler",
                                            &setTubeCouplerRadiusAutomatic);
}

// =================================================================== ScaleTransitionTest

/// ScaleTransitionTest.createTransitionInRocket(): in @p rocket's stage, a nose cone, a fore body
/// tube of radius @p foreBodyRadius, the transition (its radii automatic as asked, else set to
/// the two radii), and with an automatic aft radius an aft body tube of radius
/// @p aftBodyRadius.
Transition& createTransitionInRocket(Rocket& rocket, double foreBodyRadius, double aftBodyRadius,
                                     bool foreAuto, bool aftAuto)
{
    AxialStage& stage = rocket.addChild(std::make_unique<AxialStage>());

    // Nose cone (required first component)
    NoseCone& nose = stage.addChild(std::make_unique<NoseCone>());
    nose.setLength(0.100);
    nose.setAftRadius(foreBodyRadius);

    // Fore body tube (for automatic fore radius reference)
    BodyTube& foreBody = stage.addChild(std::make_unique<BodyTube>());
    foreBody.setOuterRadiusAutomatic(false);
    foreBody.setOuterRadius(foreBodyRadius);
    foreBody.setLength(0.100);

    // Transition under test
    Transition& trans = stage.addChild(std::make_unique<Transition>());
    trans.setLength(0.100);

    // Set automatic modes
    trans.setForeRadiusAutomatic(foreAuto);
    trans.setAftRadiusAutomatic(aftAuto);

    // Set manual values if not automatic
    if (!foreAuto)
    {
        trans.setForeRadius(foreBodyRadius);
    }
    if (!aftAuto)
    {
        trans.setAftRadius(aftBodyRadius);
    }

    // Aft body tube (for automatic aft radius reference, if needed)
    if (aftAuto)
    {
        BodyTube& aftBody = stage.addChild(std::make_unique<BodyTube>());
        aftBody.setOuterRadiusAutomatic(false);
        aftBody.setOuterRadius(aftBodyRadius);
        aftBody.setLength(0.100);
    }

    return trans;
}

// Port of ScaleTransitionTest.testScaleWhenBothRadiiAreManual.
TEST(ScaleTransitionTest, ScaleWhenBothRadiiAreManual)
{
    Transition trans;
    trans.setLength(20.0);

    trans.setForeRadius(10.0);
    trans.setForeRadiusAutomatic(false);
    trans.setAftRadius(16.0);
    trans.setAftRadiusAutomatic(false);

    trans.setForeShoulderLength(2.0);
    trans.setAftShoulderLength(4.0);

    // Scale by 0.5
    ComponentScaler::scale(trans, 0.5, false);

    EXPECT_NEAR(10.0, trans.getLength(), kMilli);
    EXPECT_NEAR(5.0, trans.getForeRadius(), kMilli);
    EXPECT_NEAR(8.0, trans.getAftRadius(), kMilli);
    EXPECT_NEAR(1.0, trans.getForeShoulderLength(), kMilli);
    EXPECT_NEAR(2.0, trans.getAftShoulderLength(), kMilli);

    // Scale by 1.5
    ComponentScaler::scale(trans, 1.5, false);

    EXPECT_NEAR(15.0, trans.getLength(), kMilli);
    EXPECT_NEAR(7.5, trans.getForeRadius(), kMilli);
    EXPECT_NEAR(12.0, trans.getAftRadius(), kMilli);
    EXPECT_NEAR(1.5, trans.getForeShoulderLength(), kMilli);
    EXPECT_NEAR(3.0, trans.getAftShoulderLength(), kMilli);
}

// Port of ScaleTransitionTest.testManualRadiiScaleCorrectly.
TEST(ScaleTransitionTest, ManualRadiiScaleCorrectly)
{
    const double initialForeRadius = 0.025;
    const double initialAftRadius  = 0.050;
    const double multiplier        = 2.0;

    Transition trans;
    trans.setForeRadiusAutomatic(false);
    trans.setAftRadiusAutomatic(false);
    trans.setForeRadius(initialForeRadius);
    trans.setAftRadius(initialAftRadius);

    ComponentScaler::scale(trans, multiplier, true);

    EXPECT_NEAR(initialForeRadius * multiplier, trans.getForeRadius(), kDelta)
        << "ForeRadius should scale correctly when manual";
    EXPECT_NEAR(initialAftRadius * multiplier, trans.getAftRadius(), kDelta)
        << "AftRadius should scale correctly when manual";
}

// Port of ScaleTransitionTest.testAftRadiusScalesWhenForeIsAutomatic.
TEST(ScaleTransitionTest, AftRadiusScalesWhenForeIsAutomatic)
{
    const double foreBodyRadius = 0.025;
    const double aftRadius      = 0.015;
    const double multiplier     = 2.0;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreBodyRadius, aftRadius, true, false);

    ComponentScaler::scale(trans, multiplier, true);

    EXPECT_NEAR(foreBodyRadius, trans.getForeRadius(), kDelta)
        << "Fore radius must not scale when automatic";
    EXPECT_NEAR(aftRadius * multiplier, trans.getAftRadius(), kDelta)
        << "Aft radius must scale when manual, regardless of fore radius setting";
}

// Port of ScaleTransitionTest.testAftRadiusScalesDownWhenForeIsAutomatic.
TEST(ScaleTransitionTest, AftRadiusScalesDownWhenForeIsAutomatic)
{
    const double foreBodyRadius = 0.030;
    const double aftRadius      = 0.040;
    const double multiplier     = 0.5;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreBodyRadius, aftRadius, true, false);

    ComponentScaler::scale(trans, multiplier, false);

    EXPECT_NEAR(foreBodyRadius, trans.getForeRadius(), kDelta)
        << "Fore radius unchanged (automatic)";
    EXPECT_NEAR(aftRadius * multiplier, trans.getAftRadius(), kDelta)
        << "Aft radius must scale down correctly";
}

// Port of ScaleTransitionTest.testAftShouldersScaleWhenAftRadiusIsManual.
TEST(ScaleTransitionTest, AftShouldersScaleWhenAftRadiusIsManual)
{
    const double foreBodyRadius = 0.025;
    const double aftRadius      = 0.020;
    const double shoulderRadius = 0.018;
    const double shoulderLength = 0.015;
    const double multiplier     = 2.0;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreBodyRadius, aftRadius, true, false);

    trans.setAftShoulderRadius(shoulderRadius);
    trans.setAftShoulderLength(shoulderLength);
    trans.setAftShoulderThickness(0.002);

    ComponentScaler::scale(trans, multiplier, true);

    EXPECT_NEAR(aftRadius * multiplier, trans.getAftRadius(), kDelta) << "Aft radius should scale";
    EXPECT_NEAR(shoulderRadius * multiplier, trans.getAftShoulderRadius(), kDelta)
        << "Aft shoulder radius should scale";
    EXPECT_NEAR(shoulderLength * multiplier, trans.getAftShoulderLength(), kDelta)
        << "Aft shoulder length should scale";
}

// Port of ScaleTransitionTest.testNeitherRadiusScalesWhenBothAreAutomatic.
TEST(ScaleTransitionTest, NeitherRadiusScalesWhenBothAreAutomatic)
{
    const double foreBodyRadius = 0.025;
    const double aftBodyRadius  = 0.015;
    const double multiplier     = 2.0;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreBodyRadius, aftBodyRadius, true, true);

    ComponentScaler::scale(trans, multiplier, true);

    EXPECT_NEAR(foreBodyRadius, trans.getForeRadius(), kDelta)
        << "Fore radius must not scale (automatic)";
    EXPECT_NEAR(aftBodyRadius, trans.getAftRadius(), kDelta)
        << "Aft radius must not scale (automatic)";
}

// Port of ScaleTransitionTest.testTransitionBetweenTwoBodyTubesScalesCorrectly.
TEST(ScaleTransitionTest, TransitionBetweenTwoBodyTubesScalesCorrectly)
{
    const double largeBodyRadius = 0.025;
    const double smallBodyRadius = 0.015;
    const double multiplier      = 1.5;

    Rocket      rocket;
    AxialStage& stage = rocket.addChild(std::make_unique<AxialStage>());

    NoseCone& nose = stage.addChild(std::make_unique<NoseCone>());
    nose.setLength(0.100);
    nose.setAftRadius(largeBodyRadius);

    BodyTube& largeBody = stage.addChild(std::make_unique<BodyTube>());
    largeBody.setOuterRadiusAutomatic(false);
    largeBody.setOuterRadius(largeBodyRadius);
    largeBody.setLength(0.200);

    // Java sets these before adding the transition to the stage.
    auto transition = std::make_unique<Transition>();
    transition->setLength(0.100);
    transition->setForeRadiusAutomatic(true);
    transition->setAftRadiusAutomatic(false);
    transition->setAftRadius(smallBodyRadius);
    transition->setAftShoulderRadius(0.014);
    transition->setAftShoulderLength(0.020);
    Transition& trans = stage.addChild(std::move(transition));

    BodyTube& smallBody = stage.addChild(std::make_unique<BodyTube>());
    smallBody.setOuterRadiusAutomatic(false);
    smallBody.setOuterRadius(smallBodyRadius);
    smallBody.setLength(0.150);

    ComponentScaler::scale(largeBody, multiplier, false);
    ComponentScaler::scale(trans, multiplier, false);
    ComponentScaler::scale(smallBody, multiplier, false);

    EXPECT_NEAR(largeBodyRadius * multiplier, largeBody.getOuterRadius(), kDelta)
        << "Large body tube must scale";
    EXPECT_NEAR(0.100 * multiplier, trans.getLength(), kDelta) << "Transition length must scale";
    EXPECT_NEAR(smallBodyRadius * multiplier, trans.getAftRadius(), kDelta)
        << "Transition aft radius must scale";
    EXPECT_NEAR(smallBodyRadius * multiplier, smallBody.getOuterRadius(), kDelta)
        << "Small body tube must scale";
    EXPECT_NEAR(0.014 * multiplier, trans.getAftShoulderRadius(), kDelta)
        << "Shoulder must scale with transition";
}

// Port of ScaleTransitionTest.testScaleByOneResultsInNoChange.
TEST(ScaleTransitionTest, ScaleByOneResultsInNoChange)
{
    const double foreRadius = 0.025;
    const double aftRadius  = 0.015;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreRadius, aftRadius, true, false);

    ComponentScaler::scale(trans, 1.0, false);

    EXPECT_NEAR(foreRadius, trans.getForeRadius(), kDelta);
    EXPECT_NEAR(aftRadius, trans.getAftRadius(), kDelta);
}

// Port of ScaleTransitionTest.testScaleWithSmallMultiplier.
TEST(ScaleTransitionTest, ScaleWithSmallMultiplier)
{
    const double foreRadius = 0.050;
    const double aftRadius  = 0.040;
    const double multiplier = 0.1;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreRadius, aftRadius, true, false);

    ComponentScaler::scale(trans, multiplier, false);

    EXPECT_NEAR(foreRadius, trans.getForeRadius(), kDelta) << "Fore unchanged (automatic)";
    EXPECT_NEAR(aftRadius * multiplier, trans.getAftRadius(), kDelta)
        << "Aft must scale with small multiplier";
}

// Port of ScaleTransitionTest.testScaleWithLargeMultiplier.
TEST(ScaleTransitionTest, ScaleWithLargeMultiplier)
{
    const double foreRadius = 0.010;
    const double aftRadius  = 0.008;
    const double multiplier = 10.0;

    Rocket      rocket;
    Transition& trans = createTransitionInRocket(rocket, foreRadius, aftRadius, true, false);

    ComponentScaler::scale(trans, multiplier, false);

    EXPECT_NEAR(foreRadius, trans.getForeRadius(), kDelta) << "Fore unchanged (automatic)";
    EXPECT_NEAR(aftRadius * multiplier, trans.getAftRadius(), kDelta)
        << "Aft must scale with large multiplier";
}

// ============================================================== ScaleTrapezoidFinSetTest

// Port of ScaleTrapezoidFinSetTest.testTrapezoidFinSet.
TEST(ScaleTrapezoidFinSetTest, TrapezoidFinSet)
{
    TrapezoidFinSet fins;
    fins.setRootChord(20.0);
    fins.setTipChord(10.0);
    fins.setHeight(10.0);
    fins.setSweep(6.0);
    fins.setThickness(2.0);

    // --- STEP 1: Scale by 0.5 ---
    ComponentScaler::scale(fins, 0.5, false);

    EXPECT_NEAR(10.0, fins.getRootChord(), kMilli);
    EXPECT_NEAR(5.0, fins.getTipChord(), kMilli);
    EXPECT_NEAR(5.0, fins.getHeight(), kMilli);
    EXPECT_NEAR(3.0, fins.getSweep(), kMilli);
    EXPECT_NEAR(1.0, fins.getThickness(), kMilli);

    // --- STEP 2: Scale by 1.5 ---
    ComponentScaler::scale(fins, 1.5, false);

    EXPECT_NEAR(15.0, fins.getRootChord(), kMilli);
    EXPECT_NEAR(7.5, fins.getTipChord(), kMilli);
    EXPECT_NEAR(7.5, fins.getHeight(), kMilli);
    EXPECT_NEAR(4.5, fins.getSweep(), kMilli);
    EXPECT_NEAR(1.5, fins.getThickness(), kMilli);
}

// ================================================================== ScaleTubeCouplerTest

// Port of ScaleTubeCouplerTest.testDimensionsScale_ScaleUp.
TEST(ScaleTubeCouplerTest, DimensionsScaleScaleUp)
{
    TubeCoupler comp;
    comp.setOuterRadiusAutomatic(false);
    comp.setOuterRadius(0.020);
    comp.setThickness(0.005);

    ComponentScaler::scale(comp, 2.0, false);

    EXPECT_NEAR(0.040, comp.getOuterRadius(), kDelta) << "OR must scale linearly.";
    EXPECT_NEAR(0.010, comp.getThickness(), kDelta) << "T must scale linearly.";
    EXPECT_NEAR(0.030, comp.getInnerRadius(), kDelta) << "IR must match the difference.";
}

// Port of ScaleTubeCouplerTest.testDimensionsScale_ScaleDown.
TEST(ScaleTubeCouplerTest, DimensionsScaleScaleDown)
{
    TubeCoupler comp;
    comp.setOuterRadiusAutomatic(false);
    comp.setOuterRadius(0.040);
    comp.setThickness(0.040);

    ComponentScaler::scale(comp, 0.5, false);

    EXPECT_NEAR(0.020, comp.getOuterRadius(), kDelta) << "OR must scale linearly.";
    EXPECT_NEAR(0.020, comp.getThickness(), kDelta) << "T must scale linearly.";
    EXPECT_NEAR(0.000, comp.getInnerRadius(), kDelta) << "IR must be 0.0.";
}

// Port of ScaleTubeCouplerTest.testExclusion_OuterRadiusAutomatic.
TEST(ScaleTubeCouplerTest, ExclusionOuterRadiusAutomatic)
{
    TubeCoupler  comp;
    const double initialOR = 0.020;
    const double initialT  = 0.002;
    comp.setOuterRadius(initialOR);
    comp.setThickness(initialT);
    comp.setOuterRadiusAutomatic(true);

    const double multiplier = 3.0;
    ComponentScaler::scale(comp, multiplier, false);

    EXPECT_NEAR(initialOR, comp.getOuterRadius(), kDelta)
        << "OR must NOT be scaled when Automatic is TRUE.";
    const double expectedT = initialT * multiplier;
    EXPECT_NEAR(expectedT, comp.getThickness(), kDelta) << "T must still scale (0.002 * 3.0).";
    const double expectedIR = initialOR - expectedT;
    EXPECT_NEAR(expectedIR, comp.getInnerRadius(), kDelta)
        << "IR must reflect the new thickness (0.020 - 0.006 = 0.014).";
}

// Port of ScaleTubeCouplerTest.testInheritedLengthAndPosition.
TEST(ScaleTubeCouplerTest, InheritedLengthAndPosition)
{
    TubeCoupler comp;
    comp.setLength(0.010);
    comp.setRadialPosition(0.005);

    ComponentScaler::scale(comp, 2.0, false);
    ComponentScaler::scaleOffset(comp, 2.0);

    EXPECT_NEAR(0.020, comp.getLength(), kDelta) << "Length must scale linearly.";
    EXPECT_NEAR(0.010, comp.getRadialPosition(), kDelta) << "RadialPosition must scale linearly.";
}

// ============================================================== QtRocket's own: collection

/// A rocket of one stage holding a body tube with a fin set and an inner tube, the inner tube
/// holding a mass component, and a second body tube: the tree of the collection tests.
class ScalerTree : public testing::Test
{
protected:
    Rocket         m_rocket;
    AxialStage*    m_stage{&m_rocket.addChild(std::make_unique<AxialStage>())};
    BodyTube*      m_body{&m_stage->addChild(std::make_unique<BodyTube>())};
    FinSet*        m_fins{&m_body->addChild(std::make_unique<TrapezoidFinSet>())};
    InnerTube*     m_mount{&m_body->addChild(std::make_unique<InnerTube>())};
    MassComponent* m_mass{&m_mount->addChild(std::make_unique<MassComponent>())};
    BodyTube*      m_tail{&m_stage->addChild(std::make_unique<BodyTube>())};
};

// The entire rocket: the rocket, then every component in pre-order; the selection is not read.
TEST_F(ScalerTree, RocketScopeIsTheRocketAndEveryComponentInTreeOrder)
{
    const std::vector<RocketComponent*> selection{m_tail};
    const std::vector<RocketComponent*> expected{&m_rocket, m_stage, m_body, m_fins,
                                                 m_mount,   m_mass,  m_tail};
    EXPECT_EQ(expected, ComponentScaler::components(m_rocket, Scope::ROCKET, selection));
    EXPECT_EQ(expected, ComponentScaler::components(m_rocket, Scope::ROCKET, {}));
}

// "Selection and all subcomponents": the selection in its order, then each selected component's
// subcomponents in pre-order, none twice (Java's addChildrenToSelection()).
TEST_F(ScalerTree, SubselectionAppendsTheSubcomponentsOfEachSelectedComponentOnce)
{
    const std::vector<RocketComponent*> selection{m_tail, m_mount, m_body};
    const std::vector<RocketComponent*> expected{m_tail, m_mount, m_body, m_mass, m_fins};
    EXPECT_EQ(expected, ComponentScaler::components(m_rocket, Scope::SUBSELECTION, selection));
}

// "Only selected component(s)": the selection as it is.
TEST_F(ScalerTree, SelectionScopeIsTheSelection)
{
    const std::vector<RocketComponent*> selection{m_mass, m_body};
    EXPECT_EQ(selection, ComponentScaler::components(m_rocket, Scope::SELECTION, selection));
    EXPECT_TRUE(ComponentScaler::components(m_rocket, Scope::SELECTION, {}).empty());
}

// A selected component that is null or not in the rocket is a programming error.
TEST_F(ScalerTree, ASelectionOutsideTheRocketIsABug)
{
    Rocket                              other;
    AxialStage&                         stranger = other.addChild(std::make_unique<AxialStage>());
    const std::vector<RocketComponent*> foreign{m_body, &stranger};
    const std::vector<RocketComponent*> null{nullptr};
    EXPECT_THROW((void)ComponentScaler::components(m_rocket, Scope::SELECTION, foreign), BugError);
    EXPECT_THROW((void)ComponentScaler::components(m_rocket, Scope::ROCKET, null), BugError);
}

// ============================================================== QtRocket's own: scaleAll()

/// The source and the type of an event.
using RecordedEvent = std::pair<const RocketComponent*, int>;

/// A listener that records every event (a named functor: a lambda would count towards the
/// cognitive complexity of the TEST body).
struct EventRecorder
{
    std::vector<RecordedEvent>* events;

    void operator()(const ComponentChangeEvent& e) const
    {
        events->emplace_back(e.getSource(), e.getType());
    }
};

// scaleAll() scales the offsets of every component first, then the dimensions of every one
// (doScale()): the events come in that order.
TEST_F(ScalerTree, ScaleAllScalesEveryOffsetBeforeAnyDimension)
{
    m_mount->setLength(0.07);
    m_mount->setAxialOffset(0.01);
    m_mass->setAxialOffset(0.02);
    m_mass->setLength(0.03);
    m_rocket.enableEvents();

    std::vector<RecordedEvent> events;
    const auto                 connection = ComponentChangeSignal::ScopedConnection{
        m_rocket.addComponentChangeListener(EventRecorder{&events})};

    const std::vector<RocketComponent*> scaled{m_mount, m_mass};
    ComponentScaler::scaleAll(scaled, 2.0, false, true);

    ASSERT_GE(events.size(), 4U);
    // The two axial offsets (AEROMASS_CHANGE), the inner tube's first.
    EXPECT_EQ(m_mount, events[0].first);
    EXPECT_EQ(ComponentChangeEvent::kAeromassChange, events[0].second);
    EXPECT_EQ(m_mass, events[1].first);
    EXPECT_EQ(ComponentChangeEvent::kAeromassChange, events[1].second);
    // Then the dimensions, the inner tube's first.
    EXPECT_EQ(m_mount, events[2].first);
    EXPECT_EQ(m_mass, events.back().first);
    EXPECT_NEAR(0.02, m_mount->getAxialOffset(), 1e-15);
    EXPECT_NEAR(0.04, m_mass->getAxialOffset(), 1e-15);
    EXPECT_NEAR(0.14, m_mount->getLength(), 1e-15);
    EXPECT_NEAR(0.06, m_mass->getLength(), 1e-15);
}

// Without "Scale component offsets" the offsets stay.
TEST_F(ScalerTree, ScaleAllWithoutOffsetsKeepsTheOffsets)
{
    m_mount->setAxialOffset(0.01);
    m_mass->setRadialPosition(0.005);

    const std::vector<RocketComponent*> scaled{m_mount, m_mass};
    ComponentScaler::scaleAll(scaled, 2.0, true, false);

    EXPECT_EQ(0.01, m_mount->getAxialOffset());
    EXPECT_EQ(0.005, m_mass->getRadialPosition());
}

// A multiplier of 1 (within MathUtil::equals) changes nothing and fires nothing: Java's doScale()
// returns at once.
TEST_F(ScalerTree, ScaleAllByOneDoesNothing)
{
    m_rocket.enableEvents();
    int        events     = 0;
    const auto connection = ComponentChangeSignal::ScopedConnection{
        m_rocket.addComponentChangeListener([&events](const ComponentChangeEvent&) { ++events; })};

    const std::vector<RocketComponent*> all =
        ComponentScaler::components(m_rocket, Scope::ROCKET, {});
    EXPECT_TRUE(ComponentScaler::isIdentity(1.0));
    EXPECT_TRUE(ComponentScaler::isIdentity(1.0 + 1e-12));
    EXPECT_FALSE(ComponentScaler::isIdentity(1.01));
    ComponentScaler::scaleAll(all, 1.0, true, true);
    ComponentScaler::scaleDesign(m_rocket, Scope::ROCKET, {}, 1.0 + 1e-12, true, true);

    EXPECT_EQ(0, events);
}

// A multiplier outside 1 % ... 10000 % (or a NaN) is a programming error; nothing is scaled.
TEST_F(ScalerTree, ScaleAllRefusesAMultiplierOutOfRange)
{
    m_body->setLength(0.3);
    const std::vector<RocketComponent*> scaled{m_body};
    EXPECT_THROW(ComponentScaler::scaleAll(scaled, 0.009, true, true), BugError);
    EXPECT_THROW(ComponentScaler::scaleAll(scaled, 100.5, true, true), BugError);
    EXPECT_THROW(
        ComponentScaler::scaleAll(scaled, std::numeric_limits<double>::quiet_NaN(), true, true),
        BugError);
    EXPECT_THROW(ComponentScaler::scaleDesign(m_rocket, Scope::ROCKET, {}, 0.0, true, true),
                 BugError);
    EXPECT_EQ(0.3, m_body->getLength());

    ComponentScaler::scaleAll(scaled, ComponentScaler::kScaleMin, false, false);
    ComponentScaler::scaleAll(scaled, ComponentScaler::kScaleMax, false, false);
    EXPECT_NEAR(0.3, m_body->getLength(), 1e-15);
}

// scaleDesign() is components() and scaleAll(): the subselection of the body tube scales its
// subcomponents but not the tail.
TEST_F(ScalerTree, ScaleDesignScalesWhatTheScopeCovers)
{
    m_body->setLength(0.3);
    m_tail->setLength(0.2);
    m_mount->setLength(0.07);
    m_mass->setLength(0.03);

    const std::vector<RocketComponent*> selection{m_body};
    ComponentScaler::scaleDesign(m_rocket, Scope::SUBSELECTION, selection, 2.0, true, true);

    EXPECT_EQ(0.6, m_body->getLength());
    EXPECT_EQ(0.14, m_mount->getLength());
    EXPECT_EQ(0.06, m_mass->getLength());
    EXPECT_EQ(0.2, m_tail->getLength());
}

// ======================================================= QtRocket's own: a transition's shoulders

/// A transition with manual radii and both shoulders, the fore shoulder's radius close to the
/// fore radius and the aft shoulder's clearly inside the aft radius (the transition of the legacy
/// file "APOCD" with an aft shoulder), set as OpenRocket's setters would be called.
struct ShoulderedTransition
{
    static constexpr double kForeRadius            = 0.05;
    static constexpr double kAftRadius             = 0.03975;
    static constexpr double kThickness             = 0.002;
    static constexpr double kLength                = 0.1;
    static constexpr double kForeShoulderRadius    = 0.04953;
    static constexpr double kForeShoulderLength    = 0.00635;
    static constexpr double kForeShoulderThickness = 0.00521;
    static constexpr double kAftShoulderRadius     = 0.03;
    static constexpr double kAftShoulderLength     = 0.02;
    static constexpr double kAftShoulderThickness  = 0.003;

    Transition transition;

    ShoulderedTransition()
    {
        transition.setLength(kLength);
        transition.setForeRadius(kForeRadius);
        transition.setAftRadius(kAftRadius);
        transition.setThickness(kThickness);
        transition.setForeShoulderLength(kForeShoulderLength);
        transition.setForeShoulderRadius(kForeShoulderRadius);
        transition.setForeShoulderThickness(kForeShoulderThickness);
        transition.setAftShoulderLength(kAftShoulderLength);
        transition.setAftShoulderRadius(kAftShoulderRadius);
        transition.setAftShoulderThickness(kAftShoulderThickness);
    }
};

/// The values of @p t that a scale changes, in the order of ShoulderedTransition's constants.
[[nodiscard]] std::array<double, 10> shoulderedTransitionValues(const Transition& t)
{
    return {t.getForeRadius(),
            t.getAftRadius(),
            t.getThickness(),
            t.getLength(),
            t.getForeShoulderRadius(),
            t.getForeShoulderLength(),
            t.getForeShoulderThickness(),
            t.getAftShoulderRadius(),
            t.getAftShoulderLength(),
            t.getAftShoulderThickness()};
}

/// Scales a ShoulderedTransition by @p multiplier and expects every value of it multiplied, as
/// OpenRocket's TransitionScaler and Transition's table (ScaleDialog.java:113-118 and 746-771)
/// set them: each value is its stored value times the multiplier, bit for bit (the scale-dialog
/// family's shoulder-* cases compare a transition with both shoulders through OpenRocket's real
/// dialog). Scaling the radii first below a multiplier of 1 would clamp the shoulders to the
/// smaller radii (setForeRadius() and setAftRadius() limit them): the fore shoulder's radius at
/// 0.5 would be 0.0125, the aft one's 0.0099375.
void expectTheShoulderedTransitionScaledBy(double multiplier)
{
    using S = ShoulderedTransition;
    const std::array<double, 10> expected{S::kForeRadius * multiplier,
                                          S::kAftRadius * multiplier,
                                          S::kThickness * multiplier,
                                          S::kLength * multiplier,
                                          S::kForeShoulderRadius * multiplier,
                                          S::kForeShoulderLength * multiplier,
                                          S::kForeShoulderThickness * multiplier,
                                          S::kAftShoulderRadius * multiplier,
                                          S::kAftShoulderLength * multiplier,
                                          S::kAftShoulderThickness * multiplier};
    ShoulderedTransition         shouldered;
    ComponentScaler::scale(shouldered.transition, multiplier, false);
    EXPECT_FALSE(shouldered.transition.isForeRadiusAutomatic()) << multiplier;
    EXPECT_FALSE(shouldered.transition.isAftRadiusAutomatic()) << multiplier;
    EXPECT_EQ(shoulderedTransitionValues(shouldered.transition), expected) << multiplier;
}

// The fore and aft shoulders' radii, thicknesses and lengths are scaled with the transition:
// above a multiplier of 1 the radii first, below it the shoulders first, so that no clamp to a
// radius changes a shoulder (the Java ports pin only the aft shoulder's radius).
TEST(ComponentScalerShoulders, EveryShoulderValueOfATransitionIsScaled)
{
    expectTheShoulderedTransitionScaledBy(0.5);
    expectTheShoulderedTransitionScaledBy(2.0);
    expectTheShoulderedTransitionScaledBy(0.25);
    expectTheShoulderedTransitionScaledBy(3.0);
}

// ============================================================ QtRocket's own: kept as Java

// A flipped nose cone (a tail cone) is scaled through the base accessors, its base being the fore
// end: Transition's scalers, which would scale the fore radius a second time, are skipped.
TEST(ComponentScalerKeptAsJava, AFlippedNoseConeScalesItsBase)
{
    NoseCone nose;
    nose.setBaseRadius(0.02);
    nose.setBaseRadiusAutomatic(false);
    nose.setShoulderLength(0.03);
    nose.setShoulderRadius(0.018);
    nose.setFlipped(true);
    ASSERT_EQ(0.02, nose.getForeRadius());

    ComponentScaler::scale(nose, 2.0, false);

    EXPECT_EQ(0.04, nose.getBaseRadius());
    EXPECT_EQ(0.04, nose.getForeRadius());
    EXPECT_EQ(0.0, nose.getAftRadius());
    EXPECT_EQ(0.036, nose.getShoulderRadius());
    EXPECT_EQ(0.06, nose.getShoulderLength());
    EXPECT_EQ(0.06, nose.getForeShoulderLength());
}

// An automatic line length has no "auto" test in Java's tables (its GeneralScaler for LineLength
// has none, ScaleDialog.java:174): it is read as computed from the diameter just scaled (1.5 times
// it) and set, which makes it manual, so it ends up scaled twice (as OpenRocket does; not one of
// the bugs the user decided to fix).
TEST(ComponentScalerKeptAsJava, AnAutomaticLineLengthBecomesManual)
{
    Parachute chute;
    chute.setDiameter(0.3);
    ASSERT_TRUE(chute.isLineLengthAutomatic());
    EXPECT_NEAR(0.45, chute.getLineLength(), 1e-15);

    ComponentScaler::scale(chute, 2.0, false);

    EXPECT_EQ(0.6, chute.getDiameter());
    EXPECT_FALSE(chute.isLineLengthAutomatic());
    EXPECT_NEAR(1.8, chute.getLineLength(), 1e-15);
}

// ================================================================= OpenRocket bug 67

/// A trapezoidal fin set of root chord @p rootChord on a body tube of a rocket, with a tab of
/// height 0.005 and length @p tabLength placed by @p method at offset 0.
struct FinWithTab
{
    Rocket           rocket;
    BodyTube*        body{&rocket.addChild(std::make_unique<AxialStage>())
                               .addChild(std::make_unique<BodyTube>(0.5, 0.05, 0.001))};
    TrapezoidFinSet* fins{&body->addChild(std::make_unique<TrapezoidFinSet>())};

    FinWithTab(double rootChord, double tabLength, AxialMethod method)
    {
        fins->setRootChord(rootChord);
        fins->setTabHeight(0.005);
        fins->setTabLength(tabLength);
        fins->setTabOffsetMethod(method);
        fins->setTabOffset(0.0);
    }
};

// OpenRocket bug 67: a trapezoidal fin's tab placed from the MIDDLE keeps its place on the scaled
// fin. "A simple model rocket"'s fins (root chord 0.0508, tab length 0.05, offset 0): the tab runs
// 0.0004 ... 0.0504 and, scaled by 2, 0.0008 ... 0.1008 (OpenRocket: 0.0262 ... 0.1262, behind
// the 0.1016 m root chord; scaled by 0.5, -0.0125 ... 0.0125, ahead of the fin).
TEST(ComponentScalerBug67, AMiddleTabStaysOnTheTrapezoidalFin)
{
    const FinWithTab up(0.0508, 0.05, AxialMethod::MIDDLE);
    const double     front = up.fins->getTabFrontEdge();
    EXPECT_NEAR(0.0004, front, 1e-15);

    ComponentScaler::scale(*up.fins, 2.0, false);

    EXPECT_EQ(0.1016, up.fins->getRootChord());
    EXPECT_EQ(front * 2.0, up.fins->getTabFrontEdge());
    EXPECT_NEAR(0.1008, up.fins->getTabTrailingEdge(), 1e-15);
    EXPECT_EQ(AxialMethod::MIDDLE, up.fins->getTabOffsetMethod());
    EXPECT_NEAR(0.0, up.fins->getTabOffset(), 1e-15);

    const FinWithTab down(0.0508, 0.05, AxialMethod::MIDDLE);
    ComponentScaler::scale(*down.fins, 0.5, false);
    EXPECT_EQ(front * 0.5, down.fins->getTabFrontEdge());
    EXPECT_NEAR(0.0252, down.fins->getTabTrailingEdge(), 1e-15);
    EXPECT_NEAR(0.0, down.fins->getTabOffset(), 1e-15);
}

// OpenRocket bug 67 for a tab placed from the BOTTOM (Java moves it back by (multiplier - 1) *
// root chord) and from the TOP (which Java got right): the scaled tab is the tab scaled, and its
// offset the offset scaled. A trapezoidal fin's tab is placed by that offset, as its setters
// place it: the position is the one the scaled offset gives on the scaled fin.
TEST(ComponentScalerBug67, BottomAndTopTabsScaleWithTheFin)
{
    const FinWithTab bottom(0.1, 0.04, AxialMethod::BOTTOM);
    bottom.fins->setTabOffset(-0.01);
    const double front  = bottom.fins->getTabFrontEdge();
    const double offset = bottom.fins->getTabOffset();
    EXPECT_NEAR(0.05, front, 1e-15);

    ComponentScaler::scale(*bottom.fins, 3.0, false);

    EXPECT_EQ(AxialMethod::BOTTOM, bottom.fins->getTabOffsetMethod());
    EXPECT_EQ(QtRocket::getAsPosition(AxialMethod::BOTTOM, offset * 3.0,
                                      bottom.fins->getTabLength(), bottom.fins->getRootChord()),
              bottom.fins->getTabFrontEdge());
    EXPECT_NEAR(front * 3.0, bottom.fins->getTabFrontEdge(), 1e-15);
    EXPECT_NEAR(-0.03, bottom.fins->getTabOffset(), 1e-15);
    EXPECT_NEAR(0.27, bottom.fins->getTabTrailingEdge(), 1e-15);

    const FinWithTab top(0.1, 0.04, AxialMethod::TOP);
    top.fins->setTabOffset(0.02);
    ComponentScaler::scale(*top.fins, 0.5, false);
    EXPECT_EQ(AxialMethod::TOP, top.fins->getTabOffsetMethod());
    EXPECT_NEAR(0.01, top.fins->getTabFrontEdge(), 1e-15);
    EXPECT_NEAR(0.01, top.fins->getTabOffset(), 1e-15);
}

/// Scales the tab of a FinWithTab placed from the MIDDLE at offset 0 by @p multiplier and expects
/// its offset to stay exactly 0 (worked out from the scaled position, it would come back as a
/// rounding residue for every multiplier but a power of 2: 1.3877787807814457E-17 for 3).
void expectAMiddleTabAtZeroStaysAtZero(double multiplier)
{
    const FinWithTab tab(0.0508, 0.05, AxialMethod::MIDDLE);
    const double     front = tab.fins->getTabFrontEdge();
    ComponentScaler::scale(*tab.fins, multiplier, false);
    EXPECT_EQ(0.0, tab.fins->getTabOffset()) << multiplier;
    EXPECT_NEAR(front * multiplier, tab.fins->getTabFrontEdge(), 1e-15) << multiplier;
}

// OpenRocket bug 67: a trapezoidal fin's tab in the middle of the fin (offset 0 from the MIDDLE)
// stays there with an offset of exactly 0, whatever the multiplier, so the save shows 0.0.
TEST(ComponentScalerBug67, AMiddleTabAtZeroKeepsAnOffsetOfExactlyZero)
{
    expectAMiddleTabAtZeroStaysAtZero(2.0);
    expectAMiddleTabAtZeroStaysAtZero(3.0);
    expectAMiddleTabAtZeroStaysAtZero(1.5);
    expectAMiddleTabAtZeroStaysAtZero(0.3);
    expectAMiddleTabAtZeroStaysAtZero(0.07);
}

/// Whether the offset @p fins keeps for its tab gives the tab's position again: what Java's
/// scale left stale for an elliptical or freeform fin (bug 67's second half).
void expectTabOffsetMatchesPosition(const FinSet& fins)
{
    EXPECT_NEAR(fins.getTabFrontEdge(), fins.getTabPosition(fins.getTabOffsetMethod()), 1e-15);
}

// OpenRocket bug 67 for elliptical and freeform fins: Java's tab ends up where it belongs, but
// the offset it keeps is the one of the old length, so the next updateTabPosition() (a change of
// the tab length) moves the tab; here the offset is that of the scaled fin.
TEST(ComponentScalerBug67, TheTabOffsetOfEllipticalAndFreeformFinsFollowsTheScaledLength)
{
    Rocket            rocket;
    BodyTube&         body       = rocket.addChild(std::make_unique<AxialStage>())
                                       .addChild(std::make_unique<BodyTube>(0.5, 0.05, 0.001));
    EllipticalFinSet& elliptical = body.addChild(std::make_unique<EllipticalFinSet>());
    elliptical.setLength(0.1);
    elliptical.setTabHeight(0.005);
    elliptical.setTabLength(0.04);
    elliptical.setTabOffset(0.0);
    const double ellipticalFront = elliptical.getTabFrontEdge();

    FreeformFinSet&                 freeform = body.addChild(std::make_unique<FreeformFinSet>());
    const std::array<Coordinate, 4> points{Coordinate{0, 0}, Coordinate{0.02, 0.05},
                                           Coordinate{0.06, 0.05}, Coordinate{0.08, 0}};
    freeform.setPoints(points);
    freeform.setTabHeight(0.005);
    freeform.setTabLength(0.04);
    freeform.setTabOffset(0.0);
    const double freeformFront = freeform.getTabFrontEdge();

    ComponentScaler::scale(elliptical, 2.0, false);
    ComponentScaler::scale(freeform, 2.0, false);

    EXPECT_EQ(ellipticalFront * 2.0, elliptical.getTabFrontEdge());
    EXPECT_EQ(freeformFront * 2.0, freeform.getTabFrontEdge());
    expectTabOffsetMatchesPosition(elliptical);
    expectTabOffsetMatchesPosition(freeform);
    EXPECT_NEAR(0.0, elliptical.getTabOffset(), 1e-15);
    EXPECT_NEAR(0.0, freeform.getTabOffset(), 1e-15);
}

// ================================================================= OpenRocket bug 70

// OpenRocket bug 70: the override mass and the CG override are scaled with the dimensions
// (scale()), so "Update explicit mass values" scales the override mass without "Scale component
// offsets" (OpenRocket left it); the CG override follows the dimensions whatever the mass box
// says, and scaleOffset() leaves both alone.
TEST(ComponentScalerBug70, OverridesAreScaledWithTheDimensions)
{
    Parachute chute;
    chute.setMassOverridden(true);
    chute.setOverrideMass(0.1);
    chute.setCGOverridden(true);
    chute.setOverrideCGX(0.02);

    ComponentScaler::scaleOffset(chute, 2.0);
    EXPECT_EQ(0.1, chute.getOverrideMass());
    EXPECT_EQ(0.02, chute.getOverrideCGX());

    ComponentScaler::scale(chute, 2.0, false);
    EXPECT_EQ(0.1, chute.getOverrideMass());
    EXPECT_EQ(0.04, chute.getOverrideCGX());

    ComponentScaler::scale(chute, 2.0, true);
    EXPECT_EQ(0.8, chute.getOverrideMass());
    EXPECT_EQ(0.08, chute.getOverrideCGX());
}

// OpenRocket bug 70 as the dialog meets it: "Only selected component(s)" unticks the offsets, and
// the selected parachute's override mass is scaled (OpenRocket's probe dual-chute-sel-x2: the
// override mass unchanged); with the offsets ticked too it is scaled once, not twice.
TEST(ComponentScalerBug70, TheOverrideMassIsScaledOnceWhateverTheOffsets)
{
    Rocket     rocket;
    BodyTube&  body  = rocket.addChild(std::make_unique<AxialStage>())
                           .addChild(std::make_unique<BodyTube>(0.5, 0.05, 0.001));
    Parachute& chute = body.addChild(std::make_unique<Parachute>());
    chute.setMassOverridden(true);
    chute.setOverrideMass(0.1);

    const std::vector<RocketComponent*> selection{&chute};
    ComponentScaler::scaleDesign(rocket, Scope::SELECTION, selection, 2.0, true, false);
    EXPECT_EQ(0.8, chute.getOverrideMass());

    ComponentScaler::scaleDesign(rocket, Scope::SELECTION, selection, 0.5, true, true);
    EXPECT_EQ(0.1, chute.getOverrideMass());

    // Without "Update explicit mass values" the override mass stays.
    ComponentScaler::scaleDesign(rocket, Scope::SELECTION, selection, 2.0, false, true);
    EXPECT_EQ(0.1, chute.getOverrideMass());
}

// ================================================================= OpenRocket bug 72

// OpenRocket bug 72: a tube fin set with a manual outer radius is scaled: its length, outer
// radius and wall thickness (OpenRocket's probe tubefin-rocket-x2: the tube fin set's lines
// unchanged). Scaling down takes the thickness first, so a wall as thick as the radius halves
// with it.
TEST(ComponentScalerBug72, TubeFinsScaleWithAManualRadius)
{
    TubeFinSet up;
    up.setLength(0.1);
    up.setOuterRadius(0.02);
    up.setThickness(0.002);

    ComponentScaler::scale(up, 2.0, false);

    EXPECT_EQ(0.2, up.getLength());
    EXPECT_EQ(0.04, up.getOuterRadius());
    EXPECT_EQ(0.004, up.getThickness());
    EXPECT_FALSE(up.isOuterRadiusAutomatic());

    TubeFinSet down;
    down.setOuterRadius(0.02);
    down.setThickness(0.02);

    ComponentScaler::scale(down, 0.5, false);

    EXPECT_EQ(0.01, down.getOuterRadius());
    EXPECT_EQ(0.01, down.getThickness());
}

// OpenRocket bug 72 with the automatic outer radius: the radius follows the body, which the
// entire rocket's scale scales first; the length and the wall thickness are scaled.
TEST(ComponentScalerBug72, AutomaticTubeFinsFollowTheScaledBody)
{
    Rocket      rocket;
    BodyTube&   body  = rocket.addChild(std::make_unique<AxialStage>())
                            .addChild(std::make_unique<BodyTube>(0.5, 0.02, 0.001));
    TubeFinSet& tubes = body.addChild(std::make_unique<TubeFinSet>());
    tubes.setLength(0.1);
    tubes.setThickness(0.001);
    ASSERT_TRUE(tubes.isOuterRadiusAutomatic());
    const double radius = tubes.getOuterRadius();

    ComponentScaler::scaleDesign(rocket, Scope::ROCKET, {}, 2.0, true, true);

    EXPECT_TRUE(tubes.isOuterRadiusAutomatic());
    EXPECT_NEAR(radius * 2.0, tubes.getOuterRadius(), 1e-15);
    EXPECT_EQ(0.2, tubes.getLength());
    EXPECT_EQ(0.002, tubes.getThickness());
}

}  // namespace
