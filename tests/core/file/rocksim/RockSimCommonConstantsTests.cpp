// QtRocket's own tests of RockSimCommonConstants (OpenRocket has no JUnit test of
// file/rocksim/RockSimCommonConstants): every element name is Java's text, in Java's order, each
// one distinct; the unit conversions keep Java's values and types; the material prefix is
// BaseHandler.ROCKSIM_MATERIAL_PREFIX.

#include "QtRocket/file/rocksim/RockSimCommonConstants.h"

#include <array>
#include <cstddef>
#include <set>
#include <string_view>
#include <type_traits>
#include <utility>

#include <gtest/gtest.h>

namespace
{

using QtRocket::RockSimCommonConstants;

/// Every element name of RockSimCommonConstants.java (160 String constants, in the order of the
/// file) with the text Java gives it.
constexpr std::array<std::pair<std::string_view, std::string_view>, 160> kJavaElementNames{{
    {RockSimCommonConstants::kShapeCode, "ShapeCode"},
    {RockSimCommonConstants::kConstructionType, "ConstructionType"},
    {RockSimCommonConstants::kWallThickness, "WallThickness"},
    {RockSimCommonConstants::kShapeParameter, "ShapeParameter"},
    {RockSimCommonConstants::kAttachedParts, "AttachedParts"},
    {RockSimCommonConstants::kSubassembly, "SubAssembly"},
    {RockSimCommonConstants::kBodyTube, "BodyTube"},
    {RockSimCommonConstants::kFinSet, "FinSet"},
    {RockSimCommonConstants::kCustomFinSet, "CustomFinSet"},
    {RockSimCommonConstants::kRing, "Ring"},
    {RockSimCommonConstants::kStreamer, "Streamer"},
    {RockSimCommonConstants::kParachute, "Parachute"},
    {RockSimCommonConstants::kMassObject, "MassObject"},
    {RockSimCommonConstants::kKnownMass, "KnownMass"},
    {RockSimCommonConstants::kDensity, "Density"},
    {RockSimCommonConstants::kMaterial, "Material"},
    {RockSimCommonConstants::kName, "Name"},
    {RockSimCommonConstants::kKnownCg, "KnownCG"},
    {RockSimCommonConstants::kUseKnownCg, "UseKnownCG"},
    {RockSimCommonConstants::kXb, "Xb"},
    {RockSimCommonConstants::kCalcMass, "CalcMass"},
    {RockSimCommonConstants::kCalcCg, "CalcCG"},
    {RockSimCommonConstants::kDensityType, "DensityType"},
    {RockSimCommonConstants::kRadialLoc, "RadialLoc"},
    {RockSimCommonConstants::kRadialAngle, "RadialAngle"},
    {RockSimCommonConstants::kAutoCalcRadialDistance, "AutoCalcRadialDistance"},
    {RockSimCommonConstants::kAutoCalcRadialAngle, "AutoCalcRadialAngle"},
    {RockSimCommonConstants::kLocationMode, "LocationMode"},
    {RockSimCommonConstants::kFinishCode, "FinishCode"},
    {RockSimCommonConstants::kSerialNumber, "SerialNo"},
    {RockSimCommonConstants::kLen, "Len"},
    {RockSimCommonConstants::kOd, "OD"},
    {RockSimCommonConstants::kId, "ID"},
    {RockSimCommonConstants::kIsMotorMount, "IsMotorMount"},
    {RockSimCommonConstants::kMotorDia, "MotorDia"},
    {RockSimCommonConstants::kEngineOverhang, "EngineOverhang"},
    {RockSimCommonConstants::kIsInsideTube, "IsInsideTube"},
    {RockSimCommonConstants::kLaunchLug, "LaunchLug"},
    {RockSimCommonConstants::kUsageCode, "UsageCode"},
    {RockSimCommonConstants::kAutoSize, "AutoSize"},
    {RockSimCommonConstants::kPointList, "PointList"},
    {RockSimCommonConstants::kFinCount, "FinCount"},
    {RockSimCommonConstants::kRootChord, "RootChord"},
    {RockSimCommonConstants::kTipChord, "TipChord"},
    {RockSimCommonConstants::kSemiSpan, "SemiSpan"},
    {RockSimCommonConstants::kSweepDistance, "SweepDistance"},
    {RockSimCommonConstants::kThickness, "Thickness"},
    {RockSimCommonConstants::kTipShapeCode, "TipShapeCode"},
    {RockSimCommonConstants::kTabLength, "TabLength"},
    {RockSimCommonConstants::kTabDepth, "TabDepth"},
    {RockSimCommonConstants::kTabOffset, "TabOffset"},
    {RockSimCommonConstants::kSweepMode, "SweepMode"},
    {RockSimCommonConstants::kCantAngle, "CantAngle"},
    {RockSimCommonConstants::kTypeCode, "TypeCode"},
    {RockSimCommonConstants::kNoseCone, "NoseCone"},
    {RockSimCommonConstants::kBaseDia, "BaseDia"},
    {RockSimCommonConstants::kShoulderLen, "ShoulderLen"},
    {RockSimCommonConstants::kShoulderOd, "ShoulderOD"},
    {RockSimCommonConstants::kDiameter, "Dia"},
    {RockSimCommonConstants::kSpillHoleDia, "SpillHoleDia"},
    {RockSimCommonConstants::kShroudLineCount, "ShroudLineCount"},
    {RockSimCommonConstants::kShroudLineLen, "ShroudLineLen"},
    {RockSimCommonConstants::kChuteCount, "ChuteCount"},
    {RockSimCommonConstants::kShroudLineMassPerMm, "ShroudLineMassPerMM"},
    {RockSimCommonConstants::kShroudLineMaterial, "ShroudLineMaterial"},
    {RockSimCommonConstants::kDragCoefficient, "DragCoefficient"},
    {RockSimCommonConstants::kRocketDesign, "RocketDesign"},
    {RockSimCommonConstants::kTransition, "Transition"},
    {RockSimCommonConstants::kWidth, "Width"},
    {RockSimCommonConstants::kFrontShoulderLen, "FrontShoulderLen"},
    {RockSimCommonConstants::kRearShoulderLen, "RearShoulderLen"},
    {RockSimCommonConstants::kFrontShoulderDia, "FrontShoulderDia"},
    {RockSimCommonConstants::kRearShoulderDia, "RearShoulderDia"},
    {RockSimCommonConstants::kFrontDia, "FrontDia"},
    {RockSimCommonConstants::kRearDia, "RearDia"},
    {RockSimCommonConstants::kRockSimDocument, "RockSimDocument"},
    {RockSimCommonConstants::kFileVersion, "FileVersion"},
    {RockSimCommonConstants::kDesignInformation, "DesignInformation"},
    {RockSimCommonConstants::kTubeFinSet, "TubeFinSet"},
    {RockSimCommonConstants::kRingTail, "RingTail"},
    {RockSimCommonConstants::kExternalPod, "ExternalPod"},
    {RockSimCommonConstants::kDetachable, "Detachable"},
    {RockSimCommonConstants::kRemoved, "Removed"},
    {RockSimCommonConstants::kTexture, "Texture"},
    {RockSimCommonConstants::kTubeCount, "TubeCount"},
    {RockSimCommonConstants::kMaxTubesAllowed, "MaxTubesAllowed"},
    {RockSimCommonConstants::kColor, "Color"},
    {RockSimCommonConstants::kDiffuseColor, "DiffuseColor"},
    {RockSimCommonConstants::kAmbientColor, "AbientColor"},
    {RockSimCommonConstants::kSpecularColor, "SpecularColor"},
    {RockSimCommonConstants::kUseSingleColor, "UseSingleColor"},
    {RockSimCommonConstants::kOpacity, "Opacity"},
    {RockSimCommonConstants::kSimulationResultsList, "SimulationResultsList"},
    {RockSimCommonConstants::kSimulationResults, "SimulationResults"},
    {RockSimCommonConstants::kEngineSet, "EngineSet"},
    {RockSimCommonConstants::kEngineCount, "EngineCount"},
    {RockSimCommonConstants::kEngineCode, "EngineCode"},
    {RockSimCommonConstants::kIgnitionDelay, "IgnitionDelay"},
    {RockSimCommonConstants::kEngineMfg, "EngineMfg"},
    {RockSimCommonConstants::kCasingCg, "CasingCG"},
    {RockSimCommonConstants::kMountSerialNumber, "MountSerialNo"},
    {RockSimCommonConstants::kEjectionDelay, "EjectionDelay"},
    {RockSimCommonConstants::kRotateXAboutY, "RotateXaboutY"},
    {RockSimCommonConstants::kRotateEngineAxisAboutX, "RotateEngineAxisAboutX"},
    {RockSimCommonConstants::kFinalState, "FinalState"},
    {RockSimCommonConstants::kLaunchGuideType, "LaunchGuideType"},
    {RockSimCommonConstants::kLaunchGuideLen, "LaunchGuideLen"},
    {RockSimCommonConstants::kLaunchWindDirection, "LaunchWindDirection"},
    {RockSimCommonConstants::kLaunchWindSpeed, "LaunchWindSpeed"},
    {RockSimCommonConstants::kLaunchDirection, "LaunchDirection"},
    {RockSimCommonConstants::kLaunchAngle, "LaunchAngle"},
    {RockSimCommonConstants::kLaunchGuideAzimuth, "LaunchGuideAzimuth"},
    {RockSimCommonConstants::kLaunchBarometer, "LaunchBarometer"},
    {RockSimCommonConstants::kLaunchLatitude, "LaunchLatitude"},
    {RockSimCommonConstants::kLaunchLongitude, "LaunchLongitude"},
    {RockSimCommonConstants::kLaunchHumidity, "LaunchHumidity"},
    {RockSimCommonConstants::kLaunchTemperature, "LaunchTemperature"},
    {RockSimCommonConstants::kLaunchAltitude, "LaunchAltitude"},
    {RockSimCommonConstants::kLaunchLandingAltitude, "LaunchLandingAltitude"},
    {RockSimCommonConstants::kLaunchWindPreset, "LaunchWindPreset"},
    {RockSimCommonConstants::kLaunchWindLowSpeed, "LaunchWindLowSpeed"},
    {RockSimCommonConstants::kLaunchWindHighSpeed, "LaunchWindHighSpeed"},
    {RockSimCommonConstants::kLaunchWindTurbulencePreset, "LaunchWindTurbulencePreset"},
    {RockSimCommonConstants::kLaunchUseRandomConditions, "LaunchUseRandomConditions"},
    {RockSimCommonConstants::kLaunchWindTableSize, "LaunchWindTableSize"},
    {RockSimCommonConstants::kLaunchWindAltTable, "LaunchWindAltTable"},
    {RockSimCommonConstants::kLaunchWindSpeedTable, "LaunchWindSpeedTable"},
    {RockSimCommonConstants::kLaunchWindDirectionTable, "LaunchWindDirectionTable"},
    {RockSimCommonConstants::kCnaMultiplier, "CNaMultiplier"},
    {RockSimCommonConstants::kCdMultiplier, "CdMultiplier"},
    {RockSimCommonConstants::kCpOffset, "CPOffset"},
    {RockSimCommonConstants::kMaxSimTime, "MaxSimTim"},
    {RockSimCommonConstants::kSimulationName, "SimulationName"},
    {RockSimCommonConstants::kComments, "Comments"},
    {RockSimCommonConstants::kCalcResolution, "CalcResolution"},
    {RockSimCommonConstants::kSimulationType, "SimulationType"},
    {RockSimCommonConstants::kCalculationFlags, "CalculationFlags"},
    {RockSimCommonConstants::kSimulationEvents, "SimulationEvents"},
    {RockSimCommonConstants::kSimulationEvent, "SimulationEvent"},
    {RockSimCommonConstants::kPartSerialNumber, "PartSerialNo"},
    {RockSimCommonConstants::kEventType, "Type"},
    {RockSimCommonConstants::kDeployAltitude, "DeployAltitude"},
    {RockSimCommonConstants::kDeplyTime, "DeplyTime"},
    {RockSimCommonConstants::kHasDeployed, "HasDeployed"},
    {RockSimCommonConstants::kDeployedAtAltitude, "DeployedAt_Altitude"},
    {RockSimCommonConstants::kDeployedAtVelocity, "DeployedAt_Velocity"},
    {RockSimCommonConstants::kDeployedAtRange, "DeployedAt_Range"},
    {RockSimCommonConstants::kDeployedAtTime, "DeployedAt_Time"},
    {RockSimCommonConstants::kDeviceId, "DeviceID"},
    {RockSimCommonConstants::kTestType, "TestType"},
    {RockSimCommonConstants::kTestCondition, "TestCondition"},
    {RockSimCommonConstants::kTestValueAltitude, "TestValueAltitude"},
    {RockSimCommonConstants::kTestValueDegrees, "TestValueDegrees"},
    {RockSimCommonConstants::kTestValuePressure, "TestValuePressure"},
    {RockSimCommonConstants::kTestValueMach, "TestValueMach"},
    {RockSimCommonConstants::kTestValueTime, "TestValueTime"},
    {RockSimCommonConstants::kTestValueQ, "TestValueQ"},
    {RockSimCommonConstants::kStage1Engines, "Stage1Engines"},
    {RockSimCommonConstants::kStage2Engines, "Stage2Engines"},
    {RockSimCommonConstants::kStage3Engines, "Stage3Engines"},
}};

// Java's types: ROCKSIM_TO_OPENROCKET_SURFACE_DENSITY is a double (1 / 10.0d), the five others are
// ints, so that a handler's double divided by one of them is Java's division.
static_assert(
    std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketLength), const int>);
static_assert(
    std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketMass), const int>);
static_assert(
    std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketBulkDensity), const int>);
static_assert(std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity),
                             const double>);
static_assert(
    std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketLineDensity), const int>);
static_assert(
    std::is_same_v<decltype(RockSimCommonConstants::kRockSimToOpenRocketRadius), const int>);

/// Expects each constant of kJavaElementNames to hold Java's text.
void expectJavasElementNames()
{
    for (std::size_t i = 0; i < kJavaElementNames.size(); ++i)
    {
        const auto& [constant, java] = kJavaElementNames.at(i);
        EXPECT_EQ(constant, java) << "the element name number " << i << " of the Java file";
    }
}

/// The element names of kJavaElementNames, each once.
[[nodiscard]] std::set<std::string_view> distinctElementNames()
{
    std::set<std::string_view> names;
    for (const auto& entry : kJavaElementNames)
    {
        names.insert(entry.first);
    }
    return names;
}

TEST(RockSimCommonConstants, EveryElementNameIsJavasText)
{
    expectJavasElementNames();
}

TEST(RockSimCommonConstants, NoTwoElementNamesAreTheSame)
{
    EXPECT_EQ(distinctElementNames().size(), kJavaElementNames.size());
}

TEST(RockSimCommonConstants, RockSimsOwnSpellingsAreKept)
{
    // "This is not a typo! This is how RockSim spells it." (RockSimCommonConstants.java:95)
    EXPECT_EQ(RockSimCommonConstants::kAmbientColor, "AbientColor");
    EXPECT_EQ(RockSimCommonConstants::kMaxSimTime, "MaxSimTim");
    EXPECT_EQ(RockSimCommonConstants::kDeplyTime, "DeplyTime");
    EXPECT_EQ(RockSimCommonConstants::kRotateXAboutY, "RotateXaboutY");
}

TEST(RockSimCommonConstants, ConversionsAreJavasValues)
{
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketLength, 1000);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketMass, 1000);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketBulkDensity, 1);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity, 1 / 10.0);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketSurfaceDensity, 0.1);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketLineDensity, 1);
    EXPECT_EQ(RockSimCommonConstants::kRockSimToOpenRocketRadius, 2000);
}

TEST(RockSimCommonConstants, AConversionGivesWhatJavaGives)
{
    // Double.parseDouble(content) / ROCKSIM_TO_OPENROCKET_LENGTH and /
    // ROCKSIM_TO_OPENROCKET_RADIUS: the <Len> 254 mm is 0.254 m, and the <OD> 66.04 mm of
    // rocksimTestRocket1.rkt's first body tube is the radius 0.03302 m OpenRocket's import gives
    // it.
    EXPECT_EQ(254.0 / RockSimCommonConstants::kRockSimToOpenRocketLength, 0.254);
    EXPECT_EQ(66.04 / RockSimCommonConstants::kRockSimToOpenRocketRadius, 0.03302);
}

TEST(RockSimCommonConstants, MaterialPrefixIsBaseHandlersRockSimMaterialPrefix)
{
    // BaseHandler.ROCKSIM_MATERIAL_PREFIX = "RS: " (BaseHandler.java:35); the export strips
    // substring(ROCKSIM_MATERIAL_PREFIX.length()), four characters.
    EXPECT_EQ(RockSimCommonConstants::kMaterialPrefix, "RS: ");
    EXPECT_EQ(RockSimCommonConstants::kMaterialPrefix.size(), 4U);
}

}  // namespace
