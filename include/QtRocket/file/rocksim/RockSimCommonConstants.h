#pragma once

#include <string_view>

namespace QtRocket
{

/// The element names and the unit conversions of RockSim's design files (.rkt), which the RockSim
/// import (the handlers of file/rocksim/) and the RockSim export share (OpenRocket's
/// file/rocksim/RockSimCommonConstants, line for line and in Java's order: the constant SHAPE_CODE
/// is kShapeCode here, ROCK_SIM_DOCUMENT kRockSimDocument).
///
/// The element names are RockSim's, with its own spellings: "AbientColor" (kAmbientColor),
/// "MaxSimTim" (kMaxSimTime), "DeplyTime" (kDeplyTime). A handler compares an element with them
/// (`element == RockSimCommonConstants::kShapeCode`), and the export writes them.
///
/// A RockSim file gives lengths in millimetres, masses in grams, surface densities in grams per
/// square centimetre and radii as diameters. The import divides what it reads by the conversion
/// constant to get QtRocket's SI value (`value / kRockSimToOpenRocketLength`), and the export
/// multiplies by it. The constants keep Java's types: those that are Java ints are ints here, so
/// that a double divided by one of them is Java's division (the int widened to a double, exactly).
///
/// Deviation from OpenRocket: kMaterialPrefix is Java's BaseHandler.ROCKSIM_MATERIAL_PREFIX
/// (BaseHandler.java:35), which only the export reads (BasePartDTO.java:160-185,
/// ParachuteDTO.java:73-74). What both directions share lives in this one class (plan O-M8-5), so
/// the import's BaseHandler, which never reads the prefix, does not hold it.
class RockSimCommonConstants final
{
public:
    RockSimCommonConstants() = delete;

    // ---- the element names ----

    static constexpr std::string_view kShapeCode              = "ShapeCode";
    static constexpr std::string_view kConstructionType       = "ConstructionType";
    static constexpr std::string_view kWallThickness          = "WallThickness";
    static constexpr std::string_view kShapeParameter         = "ShapeParameter";
    static constexpr std::string_view kAttachedParts          = "AttachedParts";
    static constexpr std::string_view kSubassembly            = "SubAssembly";
    static constexpr std::string_view kBodyTube               = "BodyTube";
    static constexpr std::string_view kFinSet                 = "FinSet";
    static constexpr std::string_view kCustomFinSet           = "CustomFinSet";
    static constexpr std::string_view kRing                   = "Ring";
    static constexpr std::string_view kStreamer               = "Streamer";
    static constexpr std::string_view kParachute              = "Parachute";
    static constexpr std::string_view kMassObject             = "MassObject";
    static constexpr std::string_view kKnownMass              = "KnownMass";
    static constexpr std::string_view kDensity                = "Density";
    static constexpr std::string_view kMaterial               = "Material";
    static constexpr std::string_view kName                   = "Name";
    static constexpr std::string_view kKnownCg                = "KnownCG";
    static constexpr std::string_view kUseKnownCg             = "UseKnownCG";
    static constexpr std::string_view kXb                     = "Xb";
    static constexpr std::string_view kCalcMass               = "CalcMass";
    static constexpr std::string_view kCalcCg                 = "CalcCG";
    static constexpr std::string_view kDensityType            = "DensityType";
    static constexpr std::string_view kRadialLoc              = "RadialLoc";
    static constexpr std::string_view kRadialAngle            = "RadialAngle";
    static constexpr std::string_view kAutoCalcRadialDistance = "AutoCalcRadialDistance";
    static constexpr std::string_view kAutoCalcRadialAngle    = "AutoCalcRadialAngle";
    static constexpr std::string_view kLocationMode           = "LocationMode";
    static constexpr std::string_view kFinishCode             = "FinishCode";
    static constexpr std::string_view kSerialNumber           = "SerialNo";
    static constexpr std::string_view kLen                    = "Len";
    static constexpr std::string_view kOd                     = "OD";
    static constexpr std::string_view kId                     = "ID";
    static constexpr std::string_view kIsMotorMount           = "IsMotorMount";
    static constexpr std::string_view kMotorDia               = "MotorDia";
    static constexpr std::string_view kEngineOverhang         = "EngineOverhang";
    static constexpr std::string_view kIsInsideTube           = "IsInsideTube";
    static constexpr std::string_view kLaunchLug              = "LaunchLug";
    static constexpr std::string_view kUsageCode              = "UsageCode";
    static constexpr std::string_view kAutoSize               = "AutoSize";
    static constexpr std::string_view kPointList              = "PointList";
    static constexpr std::string_view kFinCount               = "FinCount";
    static constexpr std::string_view kRootChord              = "RootChord";
    static constexpr std::string_view kTipChord               = "TipChord";
    static constexpr std::string_view kSemiSpan               = "SemiSpan";
    static constexpr std::string_view kSweepDistance          = "SweepDistance";
    static constexpr std::string_view kThickness              = "Thickness";
    static constexpr std::string_view kTipShapeCode           = "TipShapeCode";
    static constexpr std::string_view kTabLength              = "TabLength";
    static constexpr std::string_view kTabDepth               = "TabDepth";
    static constexpr std::string_view kTabOffset              = "TabOffset";
    static constexpr std::string_view kSweepMode              = "SweepMode";
    static constexpr std::string_view kCantAngle              = "CantAngle";
    static constexpr std::string_view kTypeCode               = "TypeCode";
    static constexpr std::string_view kNoseCone               = "NoseCone";
    static constexpr std::string_view kBaseDia                = "BaseDia";
    static constexpr std::string_view kShoulderLen            = "ShoulderLen";
    static constexpr std::string_view kShoulderOd             = "ShoulderOD";
    static constexpr std::string_view kDiameter               = "Dia";
    static constexpr std::string_view kSpillHoleDia           = "SpillHoleDia";
    static constexpr std::string_view kShroudLineCount        = "ShroudLineCount";
    static constexpr std::string_view kShroudLineLen          = "ShroudLineLen";
    static constexpr std::string_view kChuteCount             = "ChuteCount";
    static constexpr std::string_view kShroudLineMassPerMm    = "ShroudLineMassPerMM";
    static constexpr std::string_view kShroudLineMaterial     = "ShroudLineMaterial";
    static constexpr std::string_view kDragCoefficient        = "DragCoefficient";
    static constexpr std::string_view kRocketDesign           = "RocketDesign";
    static constexpr std::string_view kTransition             = "Transition";
    static constexpr std::string_view kWidth                  = "Width";
    static constexpr std::string_view kFrontShoulderLen       = "FrontShoulderLen";
    static constexpr std::string_view kRearShoulderLen        = "RearShoulderLen";
    static constexpr std::string_view kFrontShoulderDia       = "FrontShoulderDia";
    static constexpr std::string_view kRearShoulderDia        = "RearShoulderDia";
    static constexpr std::string_view kFrontDia               = "FrontDia";
    static constexpr std::string_view kRearDia                = "RearDia";
    static constexpr std::string_view kRockSimDocument        = "RockSimDocument";
    static constexpr std::string_view kFileVersion            = "FileVersion";
    static constexpr std::string_view kDesignInformation      = "DesignInformation";
    static constexpr std::string_view kTubeFinSet             = "TubeFinSet";
    static constexpr std::string_view kRingTail               = "RingTail";
    static constexpr std::string_view kExternalPod            = "ExternalPod";
    static constexpr std::string_view kDetachable             = "Detachable";
    /// Marks a pod as ejected.
    static constexpr std::string_view kRemoved         = "Removed";
    static constexpr std::string_view kTexture         = "Texture";
    static constexpr std::string_view kTubeCount       = "TubeCount";
    static constexpr std::string_view kMaxTubesAllowed = "MaxTubesAllowed";
    static constexpr std::string_view kColor           = "Color";
    static constexpr std::string_view kDiffuseColor    = "DiffuseColor";
    /// Not a typo: this is how RockSim spells it.
    static constexpr std::string_view kAmbientColor   = "AbientColor";
    static constexpr std::string_view kSpecularColor  = "SpecularColor";
    static constexpr std::string_view kUseSingleColor = "UseSingleColor";
    static constexpr std::string_view kOpacity        = "Opacity";

    // ---- the simulation and motor-configuration elements ----

    static constexpr std::string_view kSimulationResultsList      = "SimulationResultsList";
    static constexpr std::string_view kSimulationResults          = "SimulationResults";
    static constexpr std::string_view kEngineSet                  = "EngineSet";
    static constexpr std::string_view kEngineCount                = "EngineCount";
    static constexpr std::string_view kEngineCode                 = "EngineCode";
    static constexpr std::string_view kIgnitionDelay              = "IgnitionDelay";
    static constexpr std::string_view kEngineMfg                  = "EngineMfg";
    static constexpr std::string_view kCasingCg                   = "CasingCG";
    static constexpr std::string_view kMountSerialNumber          = "MountSerialNo";
    static constexpr std::string_view kEjectionDelay              = "EjectionDelay";
    static constexpr std::string_view kRotateXAboutY              = "RotateXaboutY";
    static constexpr std::string_view kRotateEngineAxisAboutX     = "RotateEngineAxisAboutX";
    static constexpr std::string_view kFinalState                 = "FinalState";
    static constexpr std::string_view kLaunchGuideType            = "LaunchGuideType";
    static constexpr std::string_view kLaunchGuideLen             = "LaunchGuideLen";
    static constexpr std::string_view kLaunchWindDirection        = "LaunchWindDirection";
    static constexpr std::string_view kLaunchWindSpeed            = "LaunchWindSpeed";
    static constexpr std::string_view kLaunchDirection            = "LaunchDirection";
    static constexpr std::string_view kLaunchAngle                = "LaunchAngle";
    static constexpr std::string_view kLaunchGuideAzimuth         = "LaunchGuideAzimuth";
    static constexpr std::string_view kLaunchBarometer            = "LaunchBarometer";
    static constexpr std::string_view kLaunchLatitude             = "LaunchLatitude";
    static constexpr std::string_view kLaunchLongitude            = "LaunchLongitude";
    static constexpr std::string_view kLaunchHumidity             = "LaunchHumidity";
    static constexpr std::string_view kLaunchTemperature          = "LaunchTemperature";
    static constexpr std::string_view kLaunchAltitude             = "LaunchAltitude";
    static constexpr std::string_view kLaunchLandingAltitude      = "LaunchLandingAltitude";
    static constexpr std::string_view kLaunchWindPreset           = "LaunchWindPreset";
    static constexpr std::string_view kLaunchWindLowSpeed         = "LaunchWindLowSpeed";
    static constexpr std::string_view kLaunchWindHighSpeed        = "LaunchWindHighSpeed";
    static constexpr std::string_view kLaunchWindTurbulencePreset = "LaunchWindTurbulencePreset";
    static constexpr std::string_view kLaunchUseRandomConditions  = "LaunchUseRandomConditions";
    static constexpr std::string_view kLaunchWindTableSize        = "LaunchWindTableSize";
    static constexpr std::string_view kLaunchWindAltTable         = "LaunchWindAltTable";
    static constexpr std::string_view kLaunchWindSpeedTable       = "LaunchWindSpeedTable";
    static constexpr std::string_view kLaunchWindDirectionTable   = "LaunchWindDirectionTable";
    static constexpr std::string_view kCnaMultiplier              = "CNaMultiplier";
    static constexpr std::string_view kCdMultiplier               = "CdMultiplier";
    static constexpr std::string_view kCpOffset                   = "CPOffset";
    static constexpr std::string_view kMaxSimTime                 = "MaxSimTim";
    static constexpr std::string_view kSimulationName             = "SimulationName";
    static constexpr std::string_view kComments                   = "Comments";
    static constexpr std::string_view kCalcResolution             = "CalcResolution";
    static constexpr std::string_view kSimulationType             = "SimulationType";
    static constexpr std::string_view kCalculationFlags           = "CalculationFlags";
    static constexpr std::string_view kSimulationEvents           = "SimulationEvents";
    static constexpr std::string_view kSimulationEvent            = "SimulationEvent";
    static constexpr std::string_view kPartSerialNumber           = "PartSerialNo";
    static constexpr std::string_view kEventType                  = "Type";
    static constexpr std::string_view kDeployAltitude             = "DeployAltitude";
    static constexpr std::string_view kDeplyTime                  = "DeplyTime";
    static constexpr std::string_view kHasDeployed                = "HasDeployed";
    static constexpr std::string_view kDeployedAtAltitude         = "DeployedAt_Altitude";
    static constexpr std::string_view kDeployedAtVelocity         = "DeployedAt_Velocity";
    static constexpr std::string_view kDeployedAtRange            = "DeployedAt_Range";
    static constexpr std::string_view kDeployedAtTime             = "DeployedAt_Time";
    static constexpr std::string_view kDeviceId                   = "DeviceID";
    static constexpr std::string_view kTestType                   = "TestType";
    static constexpr std::string_view kTestCondition              = "TestCondition";
    static constexpr std::string_view kTestValueAltitude          = "TestValueAltitude";
    static constexpr std::string_view kTestValueDegrees           = "TestValueDegrees";
    static constexpr std::string_view kTestValuePressure          = "TestValuePressure";
    static constexpr std::string_view kTestValueMach              = "TestValueMach";
    static constexpr std::string_view kTestValueTime              = "TestValueTime";
    static constexpr std::string_view kTestValueQ                 = "TestValueQ";
    static constexpr std::string_view kStage1Engines              = "Stage1Engines";
    static constexpr std::string_view kStage2Engines              = "Stage2Engines";
    static constexpr std::string_view kStage3Engines              = "Stage3Engines";

    // ---- the unit conversions ----

    /// Length conversion. RockSim is in millimeters, OpenRocket in meters.
    static constexpr int kRockSimToOpenRocketLength = 1000;
    /// Mass conversion. RockSim is in grams, OpenRocket in kilograms.
    static constexpr int kRockSimToOpenRocketMass = 1000;
    /// Bulk density conversion. RockSim is in kilograms/cubic meter, OpenRocket in kilograms/cubic
    /// meter.
    static constexpr int kRockSimToOpenRocketBulkDensity = 1;
    /// Surface density conversion. RockSim is in grams/sq centimeter, OpenRocket in kilograms/sq
    /// meter. 1000/(100*100) = 1/10
    static constexpr double kRockSimToOpenRocketSurfaceDensity = 1 / 10.0;
    /// Line density conversion. RockSim is in kilograms/meter, OpenRocket in kilograms/meter.
    static constexpr int kRockSimToOpenRocketLineDensity = 1;
    /// Radius conversion. RockSim is always in diameters, OpenRocket mostly in radius.
    static constexpr int kRockSimToOpenRocketRadius = 2 * kRockSimToOpenRocketLength;

    // ---- the material names ----

    /// The prefix of a RockSim material's name (Java: BaseHandler.ROCKSIM_MATERIAL_PREFIX,
    /// "Prepend rocksim materials."). The export writes the name of a material that starts with it
    /// without the prefix; today's import gives no material a name with it.
    static constexpr std::string_view kMaterialPrefix = "RS: ";
};

}  // namespace QtRocket
