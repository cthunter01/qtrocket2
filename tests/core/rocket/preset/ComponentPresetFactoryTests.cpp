#include "QtRocket/rocket/preset/ComponentPresetFactory.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <numbers>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/preset/ComponentPreset.h"
#include "QtRocket/rocket/preset/ComponentPresetType.h"
#include "QtRocket/rocket/preset/TypedKey.h"
#include "QtRocket/rocket/preset/TypedPropertyMap.h"
#include "QtRocket/util/Error.h"

namespace
{

using QtRocket::AnyTypedKey;
using QtRocket::ComponentPreset;
using QtRocket::ComponentPresetFactory;
using QtRocket::ComponentPresetType;
using QtRocket::Manufacturer;
using QtRocket::Material;
using QtRocket::TransitionShape;
using QtRocket::TypedPropertyMap;
using InvalidPreset = ComponentPresetFactory::InvalidPreset;
using Outcome       = std::expected<ComponentPreset, InvalidPreset>;

/// The factory against an empty material storage (the Java tests' Databases hold no material
/// they would find).
class ComponentPresetFactoryTest : public ::testing::Test
{
protected:
    [[nodiscard]] Outcome create(const TypedPropertyMap& props) const
    {
        return ComponentPresetFactory::tryCreate(props, m_materials);
    }

    QtRocket::MaterialStorage m_materials;
};

/// A preset type as the parameter of a test. ctest names a parameterised test by what GoogleTest
/// prints for its parameter, and GoogleTest prints an enum of the core as its bytes; a PrintTo()
/// for the core's enum here, seen by this file and not by the others that print the enum, would
/// give GoogleTest's printer of the enum two definitions (simulation/StepperMethodCase.h). So the
/// test takes the preset type in a type of its own, which prints its name.
struct PresetTypeCase
{
    ComponentPresetType type;
};

/// What GoogleTest prints for a case: the type's name ("BODY_TUBE").
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const PresetTypeCase& presetCase, std::ostream* out)
{
    *out << QtRocket::componentPresetTypeName(presetCase.type);
}

/// PresetAssertHelper.assertInvalidPresetException: @p outcome is a failure whose invalid
/// parameters are exactly @p keys (in any order) and whose errors are as many as @p messages,
/// each message contained in one of them.
void expectInvalidKeys(const InvalidPreset& problems, std::initializer_list<AnyTypedKey> keys)
{
    EXPECT_EQ(problems.invalidParameters.size(), keys.size());
    for (const AnyTypedKey& expectedKey : keys)
    {
        EXPECT_NE(std::ranges::find(problems.invalidParameters, expectedKey),
                  problems.invalidParameters.end())
            << "Expected key " << expectedKey.toString() << " not in exception";
    }
}

/// True when one of @p errors contains @p expectedMessage.
[[nodiscard]] bool reported(const std::vector<std::string>& errors,
                            std::string_view                expectedMessage)
{
    return std::ranges::any_of(errors, [expectedMessage](const std::string& error) {
        return error.contains(expectedMessage);
    });
}

void expectErrors(const InvalidPreset& problems, std::initializer_list<std::string_view> messages)
{
    EXPECT_EQ(problems.errors.size(), messages.size());
    for (const std::string_view expectedMessage : messages)
    {
        EXPECT_TRUE(reported(problems.errors, expectedMessage))
            << "Expected string \"" << expectedMessage << "\" not reported in errors";
    }
}

void expectInvalidPreset(const Outcome& outcome, std::initializer_list<AnyTypedKey> keys,
                         std::initializer_list<std::string_view> messages)
{
    ASSERT_FALSE(outcome.has_value()) << "the preset was accepted";
    expectInvalidKeys(outcome.error(), keys);
    expectErrors(outcome.error(), messages);
}

/// A spec of @p type, with a manufacturer and a part number when asked for.
[[nodiscard]] TypedPropertyMap spec(ComponentPresetType type, bool withManufacturer = true,
                                    bool withPartNo = true)
{
    TypedPropertyMap props;
    props.put(ComponentPreset::kType, type);
    if (withManufacturer)
    {
        props.put(ComponentPreset::kManufacturer, Manufacturer::getManufacturer("manufacturer"));
    }
    if (withPartNo)
    {
        props.put(ComponentPreset::kPartNo, "partno");
    }
    return props;
}

[[nodiscard]] Material testMaterial()
{
    return Material::newMaterial(Material::Type::BULK, "test", 2.0, true);
}

// The preset component tests, which load presets into components, are with the components' tests:
// BodyTubeComponentTests, NoseConeComponentTests and TransitionComponentTests in BodyTubeTests.cpp,
// NoseConeTests.cpp and TransitionTests.cpp; BulkHeadComponentTests, CenteringRingComponentTests,
// EngineBlockComponentTests, ParachuterComponentTests, StreamerComponentTests and
// TubeCouplerComponentTests in BulkheadTests.cpp, CenteringRingTests.cpp, EngineBlockTests.cpp,
// ParachuteTests.cpp, StreamerTests.cpp and TubeCouplerTests.cpp; LaunchLugComponentTests in
// LaunchLugTests.cpp.

// ================================================================================ tubes
// BodyTubePresetTests, TubeCouplerPresetTests, LaunchLugPresetTests, CenteringRingPresetTests
// and EngineBlockPresetTests are the same tests for five types.

class TubePresetTest : public ComponentPresetFactoryTest,
                       public ::testing::WithParamInterface<PresetTypeCase>
{ };

/// The material name a tube preset's mass gives without a material.
[[nodiscard]] std::string_view customMaterialName(ComponentPresetType type)
{
    switch (type)
    {
        case ComponentPresetType::CENTERING_RING:
            return "CenteringRingCustom";
        case ComponentPresetType::ENGINE_BLOCK:
            return "EngineBlockCustom";
        default:
            return "TubeCustom";
    }
}

TEST_P(TubePresetTest, ManufacturerRequired)
{
    expectInvalidPreset(
        create(spec(GetParam().type, false, false)),
        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo, ComponentPreset::kLength},
        {"No Manufacturer specified", "No PartNo specified", "No Length specified",
         "Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, PartNoRequired)
{
    expectInvalidPreset(
        create(spec(GetParam().type, true, false)),
        {ComponentPreset::kPartNo, ComponentPreset::kLength},
        {"No PartNo specified", "No Length specified", "Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, LengthRequired)
{
    expectInvalidPreset(create(spec(GetParam().type)), {ComponentPreset::kLength},
                        {"No Length specified", "Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, OnlyOuterDiameter)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    expectInvalidPreset(create(props), {}, {"Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, OnlyInnerDiameter)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 2.0);
    expectInvalidPreset(create(props), {}, {"Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, OnlyThicknessDiameter)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kThickness, 2.0);
    expectInvalidPreset(create(props), {}, {"Preset dimensions underspecified"});
}

TEST_P(TubePresetTest, ComputeInnerDiameter)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kThickness, 0.5);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(1.0, preset->get(ComponentPreset::kInnerDiameter));
}

TEST_P(TubePresetTest, ComputeOuterDiameter)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kThickness, 0.5);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(2.0, preset->get(ComponentPreset::kOuterDiameter));
}

TEST_P(TubePresetTest, ComputeThickness)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(0.5, preset->get(ComponentPreset::kThickness));
}

TEST_P(TubePresetTest, ComputeThicknessLooses)
{
    // If all OUTER_DIAMETER, INNER_DIAMETER and THICKNESS are specified, THICKNESS is recomputed.
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kThickness, 15.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(0.5, preset->get(ComponentPreset::kThickness));
}

TEST_P(TubePresetTest, Material)
{
    // Not in BodyTubePresetTests, where it is commented out; the other four have it.
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
    EXPECT_NEAR(2.0, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_P(TubePresetTest, ComputeDensityNoMaterial)
{
    // The commented-out testComputeDensityNoMaterial of the Java tests (Databases.findMaterial
    // could not run under Ant there).
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kMass, 100.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    // Compute the volume by hand here using a slightly different formula from the real
    // implementation.
    double volume = (std::numbers::pi * 1.0) - (std::numbers::pi * .25);  // outer - inner area
    volume *= 2.0;                                                        // times length
    const double density = 100.0 / volume;

    const Material& material = preset->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), customMaterialName(GetParam().type));
    EXPECT_EQ(material.getType(), Material::Type::BULK);
    EXPECT_NEAR(density, material.getDensity(), 0.0005);
    // A material the storage does not know: a new user-defined document material.
    EXPECT_TRUE(material.isUserDefined());
    EXPECT_TRUE(material.isDocumentMaterial());
}

TEST_P(TubePresetTest, ComputeDensityWithMaterial)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kMass, 100.0);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    double volume = (std::numbers::pi * 1.0) - (std::numbers::pi * .25);
    volume *= 2.0;
    const double density = 100.0 / volume;
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_P(TubePresetTest, LengthMissingWithDiametersReportsTheLength)
{
    // Deviation: OpenRocket's computeVolumeOfTube throws a BugException from get(LENGTH).
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    expectInvalidPreset(create(props), {ComponentPreset::kLength}, {"No Length specified"});
}

TEST_P(TubePresetTest, DerivedDiametersAreAppendedToTheProperties)
{
    TypedPropertyMap props = spec(GetParam().type);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kThickness, 0.25);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    const std::vector<AnyTypedKey> keys = preset->getProperties().keySet();
    ASSERT_EQ(keys.size(), 7U);
    EXPECT_EQ(keys[4], ComponentPreset::kThickness);
    EXPECT_EQ(keys[5], ComponentPreset::kOuterDiameter);
    EXPECT_EQ(keys[6], ComponentPreset::kInnerDiameter);
    EXPECT_EQ(preset->get(ComponentPreset::kInnerDiameter), 1.5);
}

INSTANTIATE_TEST_SUITE_P(ComponentPresetFactory, TubePresetTest,
                         ::testing::Values(PresetTypeCase{ComponentPresetType::BODY_TUBE},
                                           PresetTypeCase{ComponentPresetType::TUBE_COUPLER},
                                           PresetTypeCase{ComponentPresetType::LAUNCH_LUG},
                                           PresetTypeCase{ComponentPresetType::CENTERING_RING},
                                           PresetTypeCase{ComponentPresetType::ENGINE_BLOCK}),
                         [](const ::testing::TestParamInfo<PresetTypeCase>& paramInfo) {
                             return std::string(
                                 QtRocket::componentPresetTypeName(paramInfo.param.type));
                         });

// ============================================================================ BulkHeadPresetTests

TEST_F(ComponentPresetFactoryTest, BulkHeadManufacturerRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::BULK_HEAD, false, false)),
                        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo,
                         ComponentPreset::kLength, ComponentPreset::kOuterDiameter},
                        {"No Manufacturer specified", "No PartNo specified", "No Length specified",
                         "No OuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, BulkHeadPartNoRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::BULK_HEAD, true, false)),
        {ComponentPreset::kPartNo, ComponentPreset::kLength, ComponentPreset::kOuterDiameter},
        {"No PartNo specified", "No Length specified", "No OuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, BulkHeadLengthRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::BULK_HEAD)),
                        {ComponentPreset::kLength, ComponentPreset::kOuterDiameter},
                        {"No Length specified", "No OuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, BulkHeadOuterDiameterRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    expectInvalidPreset(create(props), {ComponentPreset::kOuterDiameter},
                        {"No OuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, BulkHeadMaterial)
{
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
    EXPECT_NEAR(2.0, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
    // A bulkhead's diameters are not completed.
    EXPECT_FALSE(preset->has(ComponentPreset::kInnerDiameter));
    EXPECT_FALSE(preset->has(ComponentPreset::kThickness));
}

TEST_F(ComponentPresetFactoryTest, BulkHeadComputeDensityNoMaterial)
{
    // BulkHeadPresetTests.testComputeDensityNoMaterial, commented out there.
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kMass, 100.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    const double density = 100.0 / (std::numbers::pi * 1.0 * 2.0);
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "BulkHeadCustom");
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_F(ComponentPresetFactoryTest, BulkHeadComputeDensityWithMaterial)
{
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kMass, 100.0);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    const double density = 100.0 / (std::numbers::pi * 1.0 * 2.0);
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_F(ComponentPresetFactoryTest, BulkHeadInnerDiameterCountsInTheVolume)
{
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kInnerDiameter, 1.0);
    props.put(ComponentPreset::kMass, 100.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    // Exactly Java's computeVolumeOfTube: PI * (or * or - ir * ir) * l.
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getDensity(),
              100.0 / (std::numbers::pi * ((1.0 * 1.0) - (0.5 * 0.5)) * 2.0));
}

TEST_F(ComponentPresetFactoryTest, BulkHeadMassWithoutDiameterReportsIt)
{
    // Deviation: OpenRocket's computeVolumeOfTube throws a BugException from
    // get(OUTER_DIAMETER).
    TypedPropertyMap props = spec(ComponentPresetType::BULK_HEAD);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kMass, 100.0);
    expectInvalidPreset(create(props), {ComponentPreset::kOuterDiameter},
                        {"No OuterDiameter specified"});
}

// ============================================================================ NoseConePresetTests

TEST_F(ComponentPresetFactoryTest, NoseConeManufacturerRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::NOSE_CONE, false, false)),
        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo, ComponentPreset::kLength,
         ComponentPreset::kAftOuterDiameter, ComponentPreset::kShape},
        {"No Manufacturer specified", "No PartNo specified", "No Length specified",
         "No AftOuterDiameter specified", "No Shape specified"});
}

TEST_F(ComponentPresetFactoryTest, NoseConePartNoRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::NOSE_CONE, true, false)),
                        {ComponentPreset::kPartNo, ComponentPreset::kLength,
                         ComponentPreset::kAftOuterDiameter, ComponentPreset::kShape},
                        {"No PartNo specified", "No Length specified",
                         "No AftOuterDiameter specified", "No Shape specified"});
}

TEST_F(ComponentPresetFactoryTest, NoseConeLengthRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::NOSE_CONE)),
        {ComponentPreset::kLength, ComponentPreset::kAftOuterDiameter, ComponentPreset::kShape},
        {"No Length specified", "No AftOuterDiameter specified", "No Shape specified"});
}

TEST_F(ComponentPresetFactoryTest, NoseConeShapeRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::NOSE_CONE);
    props.put(ComponentPreset::kLength, 2.0);
    expectInvalidPreset(create(props),
                        {ComponentPreset::kAftOuterDiameter, ComponentPreset::kShape},
                        {"No AftOuterDiameter specified", "No Shape specified"});
}

TEST_F(ComponentPresetFactoryTest, NoseConeAftOuterDiameterRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::NOSE_CONE);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    expectInvalidPreset(create(props), {ComponentPreset::kAftOuterDiameter},
                        {"No AftOuterDiameter specified"});
}

/// A complete NOSE_CONE spec: conical, length 2, aft diameter 2.
[[nodiscard]] TypedPropertyMap noseConeSpec()
{
    TypedPropertyMap props = spec(ComponentPresetType::NOSE_CONE);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    props.put(ComponentPreset::kAftOuterDiameter, 2.0);
    return props;
}

TEST_F(ComponentPresetFactoryTest, NoseConeFilledParameterExplicitlyTrue)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kFilled, true);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_TRUE(preset->get(ComponentPreset::kFilled))
        << "Preset should be filled when explicitly set to true";
}

TEST_F(ComponentPresetFactoryTest, NoseConeFilledParameterExplicitlyFalse)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kFilled, false);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_FALSE(preset->get(ComponentPreset::kFilled))
        << "Preset should not be filled when explicitly set to false";
}

TEST_F(ComponentPresetFactoryTest, NoseConeFilledParameterWithThickness)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kThickness, 0.002);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_FALSE(preset->has(ComponentPreset::kFilled))
        << "Preset with thickness should not be filled";
    EXPECT_NEAR(0.002, preset->get(ComponentPreset::kThickness), 0.0001);
}

TEST_F(ComponentPresetFactoryTest, NoseConeMaterial)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_NEAR(2.0, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_F(ComponentPresetFactoryTest, NoseConeOverriddenMass)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kFilled, true);
    props.put(ComponentPreset::kMass, 0.123);  // Override calculated mass

    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_NEAR(0.123, preset->get(ComponentPreset::kMass), 0.0001);
}

/// The density NoseConePresetTests expects of a filled cone of length 2 and base radius 1 with a
/// mass of 100.
[[nodiscard]] double filledConeDensity()
{
    // constants put into the presetspec above.
    double volume = std::numbers::pi;  // base area
    volume *= 2.0 / 3.0;               // times height / one third
    return 100.0 / volume;
}

TEST_F(ComponentPresetFactoryTest, NoseConeComputeDensityNoMaterial)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kFilled, true);
    props.put(ComponentPreset::kMass, 100.0);

    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    const double density = filledConeDensity();
    // note - epsilon is 1% of the simple computation of density
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 0.01 * density);
    // The integration of a cone is exact up to rounding, and the material is a new custom one.
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 1e-12 * density);
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "NoseConeCustom");
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getType(), Material::Type::BULK);
}

TEST_F(ComponentPresetFactoryTest, NoseConeComputeDensityWithMaterial)
{
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kFilled, true);
    props.put(ComponentPreset::kMass, 100.0);
    props.put(ComponentPreset::kMaterial, testMaterial());

    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    const double density = filledConeDensity();
    // note - epsilon is 1% of the simple computation of density
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 0.01 * density);
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
}

TEST_F(ComponentPresetFactoryTest, NoseConeDensityCountsTheShoulderAndTheWall)
{
    // Not in OpenRocket's tests: the volume is the loaded nose cone's, with its wall thickness
    // (not filled) and its shoulder.
    TypedPropertyMap props = noseConeSpec();
    props.put(ComponentPreset::kThickness, 0.1);
    props.put(ComponentPreset::kAftShoulderLength, 0.5);
    props.put(ComponentPreset::kAftShoulderDiameter, 1.8);
    props.put(ComponentPreset::kMass, 1.0);

    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    TypedPropertyMap withoutMass = props;
    ASSERT_TRUE(withoutMass.remove(ComponentPreset::kMass));
    const Outcome massless = create(withoutMass);
    ASSERT_TRUE(massless.has_value());
    QtRocket::NoseCone noseCone;
    noseCone.loadPreset(&*massless);
    EXPECT_DOUBLE_EQ(preset->get(ComponentPreset::kMaterial).getDensity(),
                     1.0 / noseCone.getComponentVolume());
}

// =========================================================================== TransitionPresetTests

TEST_F(ComponentPresetFactoryTest, TransitionManufacturerRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::TRANSITION, false, false)),
        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo, ComponentPreset::kLength,
         ComponentPreset::kAftOuterDiameter, ComponentPreset::kForeOuterDiameter},
        {"No Manufacturer specified", "No PartNo specified", "No Length specified",
         "No AftOuterDiameter specified", "No ForeOuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, TransitionPartNoRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::TRANSITION, true, false)),
                        {ComponentPreset::kPartNo, ComponentPreset::kLength,
                         ComponentPreset::kAftOuterDiameter, ComponentPreset::kForeOuterDiameter},
                        {"No PartNo specified", "No Length specified",
                         "No AftOuterDiameter specified", "No ForeOuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, TransitionLengthRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::TRANSITION)),
        {ComponentPreset::kLength, ComponentPreset::kAftOuterDiameter,
         ComponentPreset::kForeOuterDiameter},
        {"No Length specified", "No AftOuterDiameter specified", "No ForeOuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, TransitionAftOuterDiameterRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::TRANSITION);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    expectInvalidPreset(create(props),
                        {ComponentPreset::kAftOuterDiameter, ComponentPreset::kForeOuterDiameter},
                        {"No AftOuterDiameter specified", "No ForeOuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, TransitionForeOuterDiameterRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::TRANSITION);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    props.put(ComponentPreset::kAftOuterDiameter, 2.0);
    expectInvalidPreset(create(props), {ComponentPreset::kForeOuterDiameter},
                        {"No ForeOuterDiameter specified"});
}

TEST_F(ComponentPresetFactoryTest, TransitionMaterial)
{
    TypedPropertyMap props = spec(ComponentPresetType::TRANSITION);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    props.put(ComponentPreset::kAftOuterDiameter, 2.0);
    props.put(ComponentPreset::kForeOuterDiameter, 1.0);
    props.put(ComponentPreset::kFilled, true);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "test");
    EXPECT_NEAR(2.0, preset->get(ComponentPreset::kMaterial).getDensity(), 0.0005);
}

TEST_F(ComponentPresetFactoryTest, TransitionComputeDensity)
{
    // TransitionPresetTests has its density tests commented out; makeTransition() derives the
    // density as makeNoseCone() does, over the volume of the transition loaded from the preset.
    TypedPropertyMap props = spec(ComponentPresetType::TRANSITION);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kShape, TransitionShape::CONICAL);
    props.put(ComponentPreset::kAftOuterDiameter, 2.0);
    props.put(ComponentPreset::kForeOuterDiameter, 1.0);
    props.put(ComponentPreset::kFilled, true);
    props.put(ComponentPreset::kMass, 100.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());

    // A filled conical frustum, integrated exactly up to rounding.
    const double volume  = std::numbers::pi * 2.0 * ((0.5 * 0.5) + (0.5 * 1.0) + (1.0 * 1.0)) / 3.0;
    const double density = 100.0 / volume;
    EXPECT_NEAR(density, preset->get(ComponentPreset::kMaterial).getDensity(), 1e-12 * density);
    EXPECT_EQ(preset->get(ComponentPreset::kMaterial).getName(), "TransitionCustom");
}

TEST_F(ComponentPresetFactoryTest, TransitionShapeIsOptional)
{
    // makeTransition does not require a shape (makeNoseCone does).
    TypedPropertyMap props = spec(ComponentPresetType::TRANSITION);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kAftOuterDiameter, 2.0);
    props.put(ComponentPreset::kForeOuterDiameter, 1.0);
    EXPECT_TRUE(create(props).has_value());
}

// =========================================================================== ParachutePresetTests

TEST_F(ComponentPresetFactoryTest, ParachuteManufacturerRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::PARACHUTE, false, false)),
        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo, ComponentPreset::kDiameter,
         ComponentPreset::kLineCount, ComponentPreset::kLineLength},
        {"No Manufacturer specified", "No PartNo specified", "No Diameter specified",
         "No LineCount specified", "No LineLength specified"});
}

TEST_F(ComponentPresetFactoryTest, ParachutePartNoRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::PARACHUTE, true, false)),
                        {ComponentPreset::kPartNo, ComponentPreset::kDiameter,
                         ComponentPreset::kLineCount, ComponentPreset::kLineLength},
                        {"No PartNo specified", "No Diameter specified", "No LineCount specified",
                         "No LineLength specified"});
}

TEST_F(ComponentPresetFactoryTest, ParachuteDiameterRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::PARACHUTE)),
        {ComponentPreset::kDiameter, ComponentPreset::kLineCount, ComponentPreset::kLineLength},
        {"No Diameter specified", "No LineCount specified", "No LineLength specified"});
}

TEST_F(ComponentPresetFactoryTest, ParachuteLineCountRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::PARACHUTE);
    props.put(ComponentPreset::kDiameter, 2.0);
    expectInvalidPreset(create(props), {ComponentPreset::kLineCount, ComponentPreset::kLineLength},
                        {"No LineCount specified", "No LineLength specified"});
}

TEST_F(ComponentPresetFactoryTest, ParachuteLineLengthRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::PARACHUTE);
    props.put(ComponentPreset::kDiameter, 2.0);
    props.put(ComponentPreset::kLineCount, 6);
    expectInvalidPreset(create(props), {ComponentPreset::kLineLength}, {"No LineLength specified"});
}

TEST_F(ComponentPresetFactoryTest, ParachuteMassIsKept)
{
    // Recovery devices keep their mass; no material is derived from it.
    TypedPropertyMap props = spec(ComponentPresetType::PARACHUTE);
    props.put(ComponentPreset::kDiameter, 2.0);
    props.put(ComponentPreset::kLineCount, 6);
    props.put(ComponentPreset::kLineLength, 1.5);
    props.put(ComponentPreset::kMass, 0.05);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->get(ComponentPreset::kMass), 0.05);
    EXPECT_FALSE(preset->has(ComponentPreset::kMaterial));
}

TEST_F(ComponentPresetFactoryTest, ParachuteMaterialsMustHaveTheirTypes)
{
    // No Java counterpart: OpenRocket accepts any material here (see the header).
    TypedPropertyMap props = spec(ComponentPresetType::PARACHUTE);
    props.put(ComponentPreset::kDiameter, 2.0);
    props.put(ComponentPreset::kLineCount, 6);
    props.put(ComponentPreset::kLineLength, 1.5);
    props.put(ComponentPreset::kMaterial,
              Material::newMaterial(Material::Type::SURFACE, "Silk", 0.05, true));
    props.put(ComponentPreset::kLineMaterial,
              Material::newMaterial(Material::Type::LINE, "Kevlar", 0.003, true));
    EXPECT_TRUE(create(props).has_value());

    props.put(ComponentPreset::kMaterial, testMaterial());
    props.put(ComponentPreset::kLineMaterial,
              Material::newMaterial(Material::Type::SURFACE, "Silk", 0.05, true));
    expectInvalidPreset(create(props), {ComponentPreset::kMaterial, ComponentPreset::kLineMaterial},
                        {R"(Material "test" is not a SURFACE material)",
                         R"(LineMaterial "Silk" is not a LINE material)"});
}

// ============================================================================ StreamerPresetTests

TEST_F(ComponentPresetFactoryTest, StreamerManufacturerRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::STREAMER, false, false)),
                        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo,
                         ComponentPreset::kLength, ComponentPreset::kWidth},
                        {"No Manufacturer specified", "No PartNo specified", "No Length specified",
                         "No Width specified"});
}

TEST_F(ComponentPresetFactoryTest, StreamerPartNoRequired)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::STREAMER, true, false)),
        {ComponentPreset::kPartNo, ComponentPreset::kLength, ComponentPreset::kWidth},
        {"No PartNo specified", "No Length specified", "No Width specified"});
}

TEST_F(ComponentPresetFactoryTest, StreamerLengthRequired)
{
    expectInvalidPreset(create(spec(ComponentPresetType::STREAMER)),
                        {ComponentPreset::kLength, ComponentPreset::kWidth},
                        {"No Length specified", "No Width specified"});
}

TEST_F(ComponentPresetFactoryTest, StreamerWidthRequired)
{
    TypedPropertyMap props = spec(ComponentPresetType::STREAMER);
    props.put(ComponentPreset::kLength, 2.0);
    expectInvalidPreset(create(props), {ComponentPreset::kWidth}, {"No Width specified"});
}

TEST_F(ComponentPresetFactoryTest, StreamerMaterialMustBeASurfaceMaterial)
{
    // No Java counterpart: OpenRocket accepts the preset and its loading throws a
    // ClassCastException. A streamer's line material is not checked (Streamer ignores it).
    TypedPropertyMap props = spec(ComponentPresetType::STREAMER);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kWidth, 0.1);
    props.put(ComponentPreset::kLineMaterial, testMaterial());
    props.put(ComponentPreset::kMaterial,
              Material::newMaterial(Material::Type::LINE, "Kevlar", 0.003, true));
    expectInvalidPreset(create(props), {ComponentPreset::kMaterial},
                        {R"(Material "Kevlar" is not a SURFACE material)"});

    props.put(ComponentPreset::kMaterial,
              Material::newMaterial(Material::Type::SURFACE, "Mylar", 0.021, true));
    EXPECT_TRUE(create(props).has_value());
}

// ============================================================================== rail button

TEST_F(ComponentPresetFactoryTest, RailButtonRequiredFields)
{
    expectInvalidPreset(
        create(spec(ComponentPresetType::RAIL_BUTTON)),
        {ComponentPreset::kHeight, ComponentPreset::kOuterDiameter, ComponentPreset::kInnerDiameter,
         ComponentPreset::kFlangeHeight, ComponentPreset::kBaseHeight},
        {"No Height specified", "No OuterDiameter specified", "No InnerDiameter specified",
         "No FlangeHeight specified", "No BaseHeight specified"});
    TypedPropertyMap props = spec(ComponentPresetType::RAIL_BUTTON);
    props.put(ComponentPreset::kHeight, 0.01);
    props.put(ComponentPreset::kOuterDiameter, 0.01);
    props.put(ComponentPreset::kInnerDiameter, 0.005);
    props.put(ComponentPreset::kFlangeHeight, 0.002);
    props.put(ComponentPreset::kBaseHeight, 0.002);
    EXPECT_TRUE(create(props).has_value());
}

// ================================================================ shaped presets with a mass

/// A complete spec of the NOSE_CONE, TRANSITION or RAIL_BUTTON @p type: every required key.
[[nodiscard]] TypedPropertyMap shapedSpec(ComponentPresetType type)
{
    if (type == ComponentPresetType::NOSE_CONE)
    {
        return noseConeSpec();
    }
    TypedPropertyMap props = spec(type);
    if (type == ComponentPresetType::TRANSITION)
    {
        props.put(ComponentPreset::kLength, 2.0);
        props.put(ComponentPreset::kAftOuterDiameter, 2.0);
        props.put(ComponentPreset::kForeOuterDiameter, 1.0);
    }
    else
    {
        props.put(ComponentPreset::kHeight, 0.01);
        props.put(ComponentPreset::kOuterDiameter, 0.01);
        props.put(ComponentPreset::kInnerDiameter, 0.005);
        props.put(ComponentPreset::kFlangeHeight, 0.002);
        props.put(ComponentPreset::kBaseHeight, 0.002);
    }
    return props;
}

/// The material name a shaped preset's mass gives without a material.
[[nodiscard]] std::string_view customShapedMaterialName(ComponentPresetType type)
{
    switch (type)
    {
        case ComponentPresetType::NOSE_CONE:
            return "NoseConeCustom";
        case ComponentPresetType::TRANSITION:
            return "TransitionCustom";
        default:
            return "RailButtonCustom";
    }
}

/// The presets whose density OpenRocket derives through their component's getComponentVolume()
/// (ComponentPresetFactory.makeNoseCone, makeTransition and makeRailButton).
class ShapedPresetWithAMassTest : public ComponentPresetFactoryTest,
                                  public ::testing::WithParamInterface<PresetTypeCase>
{ };

TEST_P(ShapedPresetWithAMassTest, IsAcceptedWithoutAMass)
{
    const Outcome preset = create(shapedSpec(GetParam().type));
    ASSERT_TRUE(preset.has_value());
    EXPECT_FALSE(preset->has(ComponentPreset::kMass));
}

INSTANTIATE_TEST_SUITE_P(ComponentPresetFactory, ShapedPresetWithAMassTest,
                         ::testing::Values(PresetTypeCase{ComponentPresetType::NOSE_CONE},
                                           PresetTypeCase{ComponentPresetType::TRANSITION},
                                           PresetTypeCase{ComponentPresetType::RAIL_BUTTON}),
                         [](const ::testing::TestParamInfo<PresetTypeCase>& paramInfo) {
                             return std::string(
                                 QtRocket::componentPresetTypeName(paramInfo.param.type));
                         });

TEST_F(ComponentPresetFactoryTest, RailButtonMassBecomesADensityOverTheButtonsVolume)
{
    // ComponentPresetFactory.makeRailButton: the mass over the volume of a new RailButton with
    // the preset loaded. The density, the flags and the digest are OpenRocket's own (computed
    // with a Java program on OpenRocket's classes).
    TypedPropertyMap props = shapedSpec(ComponentPresetType::RAIL_BUTTON);
    props.put(ComponentPreset::kMass, 0.123);
    const Outcome outcome = create(props);
    ASSERT_TRUE(outcome.has_value());
    EXPECT_EQ(outcome->get(ComponentPreset::kMass), 0.123) << "the mass is kept";
    const Material& material = outcome->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), "RailButtonCustom");
    EXPECT_EQ(material.getType(), Material::Type::BULK);
    EXPECT_DOUBLE_EQ(material.getDensity(), 284742.6618225909);
    // A material the storage does not know: a new user-defined document material.
    EXPECT_TRUE(material.isUserDefined());
    EXPECT_TRUE(material.isDocumentMaterial());
    EXPECT_EQ(outcome->getDigest(), "d26b187acc69fe5f758af8cdcfc3105e");
}

TEST_F(ComponentPresetFactoryTest, RailButtonDensityCountsTheScrewHeadButNotItsMass)
{
    // The screw height adds the screw head's volume; the screw's and the nut's masses, which a
    // RailButton adds to its override mass, do not enter the density. A given material keeps
    // its name.
    TypedPropertyMap props = shapedSpec(ComponentPresetType::RAIL_BUTTON);
    props.put(ComponentPreset::kMass, 0.123);
    props.put(ComponentPreset::kScrewHeight, 0.003);
    props.put(ComponentPreset::kScrewMass, 0.001);
    props.put(ComponentPreset::kNutMass, 0.002);
    props.put(ComponentPreset::kCd, 0.7);
    props.put(ComponentPreset::kMaterial, testMaterial());
    const Outcome outcome = create(props);
    ASSERT_TRUE(outcome.has_value());
    const Material& material = outcome->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), "test");
    EXPECT_DOUBLE_EQ(material.getDensity(), 208811.28367708367);
}

TEST_F(ComponentPresetFactoryTest, RailButtonMassWithoutTheRequiredFieldsReportsOnlyThem)
{
    // The density is still computed (over the default button's volume), as in OpenRocket, and
    // adds no problem of its own.
    TypedPropertyMap props = spec(ComponentPresetType::RAIL_BUTTON);
    props.put(ComponentPreset::kMass, 0.123);
    const Outcome outcome = create(props);
    ASSERT_FALSE(outcome.has_value()) << "the preset was accepted";
    const InvalidPreset& problems = outcome.error();
    EXPECT_EQ(problems.errors,
              (std::vector<std::string>{"No Height specified", "No OuterDiameter specified",
                                        "No InnerDiameter specified", "No FlangeHeight specified",
                                        "No BaseHeight specified"}));
    EXPECT_EQ(
        problems.invalidParameters,
        (std::vector<AnyTypedKey>{ComponentPreset::kHeight, ComponentPreset::kOuterDiameter,
                                  ComponentPreset::kInnerDiameter, ComponentPreset::kFlangeHeight,
                                  ComponentPreset::kBaseHeight}));
}

/// One rail button of OpenRocket's bundled component database
/// (datafiles/components/internal/RailButton_Database.orc), with the values its loader hands the
/// factory (the file's manufacturer, part number and description; its inches and grams in SI
/// units) and what OpenRocket makes of them: the density of the material, the volume of a
/// RailButton with the preset loaded, its mass (the button's, the screw's and the nut's), and
/// the digest of the preset.
struct BundledRailButton
{
    std::string_view manufacturer;
    std::string_view partNo;
    std::string_view description;
    std::string_view materialName;
    double           outerDiameter;
    double           innerDiameter;
    double           height;
    double           baseHeight;
    double           flangeHeight;
    double           screwHeight;
    double           mass;
    double           screwMass;
    double           nutMass;
    double           density;
    double           volume;
    double           totalMass;
    std::string_view digest;
};

constexpr std::string_view kBinderDesign = "Binder Design-Rail Button Supply House";
constexpr std::string_view kRailButtons  = "Rail-Buttons.com";
constexpr std::string_view kWildman      = "Wildman Rocketry";

constexpr std::array<BundledRailButton, 8> kBundledRailButtons{{
    {.manufacturer  = kBinderDesign,
     .partNo        = "Std 1010 RB",
     .description   = "Standard 1010 Rail Button, Countersunk 8-32 Screw, and T-Nut",
     .materialName  = "Delrin",
     .outerDiameter = 0.011112499999999999,
     .innerDiameter = 0.0058039,
     .height        = 0.007556499999999999,
     .baseHeight    = 0.0018541999999999999,
     .flangeHeight  = 0.0018541999999999999,
     .screwHeight   = 0.0,
     .mass          = 4.4500000000000003E-4,
     .screwMass     = 0.001395,
     .nutMass       = 0.0010249999999999999,
     .density       = 964.3031373843921,
     .volume        = 4.6147314340077E-7,
     .totalMass     = 0.002865,
     .digest        = "b98091c05ff7076f2518ebcd304daab7"},
    {.manufacturer  = kBinderDesign,
     .partNo        = "Std 1515 RB",
     .description   = "Standard 1515 Rail Button, Countersunk 10-32 Screw, and T-Nut",
     .materialName  = "Delrin",
     .outerDiameter = 0.015747999999999998,
     .innerDiameter = 0.007607299999999999,
     .height        = 0.0114173,
     .baseHeight    = 0.003175,
     .flangeHeight  = 0.003175,
     .screwHeight   = 0.0,
     .mass          = 0.0014650000000000002,
     .screwMass     = 0.0033650000000000004,
     .nutMass       = 0.002675,
     .density       = 998.5274976789511,
     .volume        = 1.4671603970900662E-6,
     .totalMass     = 0.007505000000000001,
     .digest        = "a738c3c07e37716f856efa4429922a34"},
    {.manufacturer  = kRailButtons,
     .partNo        = "RB-Micro",
     .description   = "2 Piece Micro Rail Button with 2-56 Screw  (10mm Rail)",
     .materialName  = "Nylon",
     .outerDiameter = 0.004191,
     .innerDiameter = 0.0030353,
     .height        = 0.0040513,
     .baseHeight    = 0.0010414,
     .flangeHeight  = 0.0,
     .screwHeight   = 0.0011811,
     .mass          = 1.0E-5,
     .screwMass     = 4.0E-5,
     .nutMass       = 0.0,
     .density       = 212.73036595434928,
     .volume        = 4.700786347608664E-8,
     .totalMass     = 5.0E-5,
     .digest        = "3b34718b356236806fe0fa3d75e4fcfd"},
    {.manufacturer  = kRailButtons,
     .partNo        = "1PMB",
     .description   = "1 Piece Mini Rail Button with Countersunk 6-32 Screw",
     .materialName  = "Delrin",
     .outerDiameter = 0.0063246,
     .innerDiameter = 0.0049022,
     .height        = 0.005207,
     .baseHeight    = 9.651999999999999E-4,
     .flangeHeight  = 9.651999999999999E-4,
     .screwHeight   = 0.0,
     .mass          = 8.999999999999999E-5,
     .screwMass     = 4.15E-4,
     .nutMass       = 0.0,
     .density       = 734.7547784740698,
     .volume        = 1.2248984645858438E-7,
     .totalMass     = 5.05E-4,
     .digest        = "c85574d97a3f84f10bd994e3a4df8407"},
    {.manufacturer  = kRailButtons,
     .partNo        = "RB-10-D",
     .description   = "3 Piece 1010 Rail Button with 8-32 Screw",
     .materialName  = "Delrin",
     .outerDiameter = 0.0070612,
     .innerDiameter = 0.0039115999999999995,
     .height        = 0.006858,
     .baseHeight    = 0.001524,
     .flangeHeight  = 0.001524,
     .screwHeight   = 0.002921,
     .mass          = 3.05E-4,
     .screwMass     = 0.0017150000000000002,
     .nutMass       = 0.0,
     .density       = 1263.441086779584,
     .volume        = 2.414042120297211E-7,
     .totalMass     = 0.00202,
     .digest        = "04216650db516d1f28e4680615250f6e"},
    {.manufacturer  = kRailButtons,
     .partNo        = "1P1010DLX",
     .description   = "1 Piece 1010 Rail Button with Countersunk 8-32 Screw",
     .materialName  = "Delrin",
     .outerDiameter = 0.0094615,
     .innerDiameter = 0.0062992,
     .height        = 0.0077469999999999995,
     .baseHeight    = 0.0019812,
     .flangeHeight  = 0.0019812,
     .screwHeight   = 0.0,
     .mass          = 3.2E-4,
     .screwMass     = 0.0012350000000000002,
     .nutMass       = 0.0,
     .density       = 806.986459971087,
     .volume        = 3.965370125435129E-7,
     .totalMass     = 0.0015550000000000002,
     .digest        = "874b5832ce64fe0a612ba5042558bc61"},
    {.manufacturer  = kRailButtons,
     .partNo        = "RB1515S",
     .description   = "1 Piece 1515 Rail Button, Countersunk 10-32 Screw, and T-Nut",
     .materialName  = "Delrin",
     .outerDiameter = 0.012445999999999999,
     .innerDiameter = 0.007365999999999999,
     .height        = 0.014224,
     .baseHeight    = 0.004762499999999999,
     .flangeHeight  = 0.004762499999999999,
     .screwHeight   = 0.0,
     .mass          = 0.001355,
     .screwMass     = 0.00272,
     .nutMass       = 0.0,
     .density       = 997.0129438821765,
     .volume        = 1.3590595872545955E-6,
     .totalMass     = 0.0040750000000000005,
     .digest        = "30ddc4df54063b9aacb3b58b916581c4"},
    {.manufacturer  = kWildman,
     .partNo        = "2052-LG",
     .description   = "1 Piece 1515 Rail Button, Countersunk 10-32 Screw, and T-Nut",
     .materialName  = "Delrin",
     .outerDiameter = 0.0157734,
     .innerDiameter = 0.007823199999999999,
     .height        = 0.0173863,
     .baseHeight    = 0.0085852,
     .flangeHeight  = 0.0042545000000000005,
     .screwHeight   = 0.0,
     .mass          = 0.003215,
     .screwMass     = 0.003795,
     .nutMass       = 0.002195,
     .density       = 1178.7278102349876,
     .volume        = 2.7275168805587673E-6,
     .totalMass     = 0.009205000000000001,
     .digest        = "0f5a44778735e75f4f5e22184b5e1c9a"},
}};

/// The properties OpenRocket's .orc loader hands the factory for @p row
/// (RailButtonDTO.asComponentPreset), in its order: not legacy, the manufacturer, the part number,
/// the description, the material the file names for it (Delrin 1420 kg/m3 or Nylon 1150 kg/m3),
/// the masses and the dimensions. The file's <Finish> is not read, and its empty
/// <DragCoefficient> gives no CD.
[[nodiscard]] TypedPropertyMap bundledRailButtonSpec(const BundledRailButton& row)
{
    TypedPropertyMap props;
    props.put(ComponentPreset::kLegacy, false);
    props.put(ComponentPreset::kManufacturer, Manufacturer::getManufacturer(row.manufacturer));
    props.put(ComponentPreset::kPartNo, std::string(row.partNo));
    props.put(ComponentPreset::kDescription, std::string(row.description));
    props.put(ComponentPreset::kMaterial,
              Material::newMaterial(Material::Type::BULK, std::string(row.materialName),
                                    row.materialName == "Nylon" ? 1150.0 : 1420.0, false));
    props.put(ComponentPreset::kMass, row.mass);
    props.put(ComponentPreset::kInnerDiameter, row.innerDiameter);
    props.put(ComponentPreset::kOuterDiameter, row.outerDiameter);
    props.put(ComponentPreset::kHeight, row.height);
    props.put(ComponentPreset::kBaseHeight, row.baseHeight);
    props.put(ComponentPreset::kFlangeHeight, row.flangeHeight);
    props.put(ComponentPreset::kScrewHeight, row.screwHeight);
    props.put(ComponentPreset::kScrewMass, row.screwMass);
    props.put(ComponentPreset::kNutMass, row.nutMass);
    props.put(ComponentPreset::kType, ComponentPresetType::RAIL_BUTTON);
    return props;
}

/// Checks the material of the preset the factory made of @p row against OpenRocket's.
void expectOpenRocketsMaterial(const BundledRailButton& row, const Outcome& preset)
{
    ASSERT_TRUE(preset.has_value());
    const Material& material = preset->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), row.materialName);
    EXPECT_DOUBLE_EQ(material.getDensity(), row.density);
    EXPECT_TRUE(material.isUserDefined());
}

/// Checks the manufacturer and the digest of the preset the factory made of @p row against
/// OpenRocket's. The digest covers every property but LEGACY, the computed density among them.
void expectOpenRocketsDigest(const BundledRailButton& row, const Outcome& preset)
{
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->getManufacturer().getDisplayName(), row.manufacturer);
    EXPECT_EQ(preset->getDigest(), row.digest);
}

/// Checks a RailButton with the preset the factory made of @p row loaded against OpenRocket's.
void expectOpenRocketsRailButton(const BundledRailButton& row, const Outcome& preset)
{
    ASSERT_TRUE(preset.has_value());
    QtRocket::RailButton button;
    button.loadPreset(&*preset);
    EXPECT_DOUBLE_EQ(button.getComponentVolume(), row.volume);
    EXPECT_DOUBLE_EQ(button.getComponentMass(), row.mass);
    EXPECT_TRUE(button.isMassOverridden());
    EXPECT_DOUBLE_EQ(button.getMass(), row.totalMass);
}

TEST_F(ComponentPresetFactoryTest, BundledRailButtonsGetOpenRocketsDensities)
{
    // The mass replaces the density of the material the file names, so the built-in material of
    // that name no longer matches and the preset gets a user-defined material of the same name.
    QtRocket::addBuiltinMaterials(m_materials);
    for (const BundledRailButton& row : kBundledRailButtons)
    {
        SCOPED_TRACE(std::string(row.partNo));
        const Outcome preset = create(bundledRailButtonSpec(row));
        expectOpenRocketsMaterial(row, preset);
        expectOpenRocketsDigest(row, preset);
        expectOpenRocketsRailButton(row, preset);
    }
}

/// The presets whose mass becomes a density over the volume of their component (NoseCone,
/// Transition, RailButton).
class DensityFromComponentVolumeTest : public ComponentPresetFactoryTest,
                                       public ::testing::WithParamInterface<PresetTypeCase>
{ };

TEST_P(DensityFromComponentVolumeTest, MassBecomesACustomMaterial)
{
    TypedPropertyMap props = shapedSpec(GetParam().type);
    props.put(ComponentPreset::kMass, 0.123);
    const Outcome outcome = create(props);
    ASSERT_TRUE(outcome.has_value());
    EXPECT_EQ(outcome->get(ComponentPreset::kMass), 0.123) << "the mass is kept";
    const Material& material = outcome->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), customShapedMaterialName(GetParam().type));
    EXPECT_GT(material.getDensity(), 0.0);
}

INSTANTIATE_TEST_SUITE_P(ComponentPresetFactory, DensityFromComponentVolumeTest,
                         ::testing::Values(PresetTypeCase{ComponentPresetType::NOSE_CONE},
                                           PresetTypeCase{ComponentPresetType::TRANSITION},
                                           PresetTypeCase{ComponentPresetType::RAIL_BUTTON}),
                         [](const ::testing::TestParamInfo<PresetTypeCase>& paramInfo) {
                             return std::string(
                                 QtRocket::componentPresetTypeName(paramInfo.param.type));
                         });

// ================================================================================== general

TEST_F(ComponentPresetFactoryTest, TypeMissingStopsAtOnce)
{
    TypedPropertyMap props;
    props.put(ComponentPreset::kLength, 2.0);
    expectInvalidPreset(
        create(props),
        {ComponentPreset::kManufacturer, ComponentPreset::kPartNo, ComponentPreset::kType},
        {"No Manufacturer specified", "No PartNo specified", "No Type specified"});
    TypedPropertyMap named = spec(ComponentPresetType::STREAMER);
    ASSERT_TRUE(named.remove(ComponentPreset::kType));
    expectInvalidPreset(create(named), {ComponentPreset::kType}, {"No Type specified"});
}

TEST_F(ComponentPresetFactoryTest, ProblemsInOrderAndAsError)
{
    const Outcome outcome = create(spec(ComponentPresetType::STREAMER, false, true));
    ASSERT_FALSE(outcome.has_value());
    const InvalidPreset& problems = outcome.error();
    EXPECT_TRUE(problems.hasProblems());
    EXPECT_EQ(problems.problemCount(), 3U);
    ASSERT_EQ(problems.errors.size(), 3U);
    EXPECT_EQ(problems.errors[0], "No Manufacturer specified");
    EXPECT_EQ(problems.errors[1], "No Length specified");
    EXPECT_EQ(problems.errors[2], "No Width specified");
    ASSERT_EQ(problems.invalidParameters.size(), 3U);
    EXPECT_EQ(problems.invalidParameters[0], ComponentPreset::kManufacturer);
    EXPECT_EQ(problems.invalidParameters[1], ComponentPreset::kLength);
    EXPECT_EQ(problems.invalidParameters[2], ComponentPreset::kWidth);

    const QtRocket::Result<ComponentPreset> result = ComponentPresetFactory::create(
        spec(ComponentPresetType::STREAMER, false, true), m_materials);
    ASSERT_FALSE(result.has_value());
    EXPECT_EQ(result.error().code, QtRocket::ErrorCode::INVALID_ARGUMENT);
    EXPECT_EQ(result.error().message,
              "Invalid preset specification. No Manufacturer specified; No Length specified; No "
              "Width specified");

    // problemCount is the larger of the two lists: "Preset dimensions underspecified" has no key.
    const Outcome tube = create(spec(ComponentPresetType::BODY_TUBE));
    ASSERT_FALSE(tube.has_value());
    EXPECT_EQ(tube.error().invalidParameters.size(), 1U);
    EXPECT_EQ(tube.error().errors.size(), 2U);
    EXPECT_EQ(tube.error().problemCount(), 2U);

    const InvalidPreset none;
    EXPECT_FALSE(none.hasProblems());
    EXPECT_EQ(none.problemCount(), 0U);
    EXPECT_EQ(none.toError().message, "Invalid preset specification.");
}

TEST_F(ComponentPresetFactoryTest, DimensionsAreNotRangeChecked)
{
    // As in OpenRocket, only presence is checked.
    TypedPropertyMap props = spec(ComponentPresetType::BODY_TUBE);
    props.put(ComponentPreset::kLength, -2.0);
    props.put(ComponentPreset::kOuterDiameter, 1.0);
    props.put(ComponentPreset::kInnerDiameter, 3.0);
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    EXPECT_EQ(preset->get(ComponentPreset::kThickness), -1.0);
}

TEST_F(ComponentPresetFactoryTest, MassFindsAKnownMaterial)
{
    // Databases.findMaterial: a material of the storage with the name (ignoring case) and the
    // density is taken as it is.
    QtRocket::addBuiltinMaterials(m_materials);
    const double outerRadius = 0.0125;
    const double innerRadius = 0.012;
    const double length      = 0.5;
    const double volume =
        std::numbers::pi * ((outerRadius * outerRadius) - (innerRadius * innerRadius)) * length;
    TypedPropertyMap props = spec(ComponentPresetType::BODY_TUBE);
    props.put(ComponentPreset::kLength, length);
    props.put(ComponentPreset::kOuterDiameter, outerRadius * 2);
    props.put(ComponentPreset::kInnerDiameter, innerRadius * 2);
    props.put(ComponentPreset::kMass, 680.0 * volume);
    props.put(ComponentPreset::kMaterial,
              Material::newMaterial(Material::Type::BULK, "cardboard", 1.0, true));
    const Outcome preset = create(props);
    ASSERT_TRUE(preset.has_value());
    const Material& material = preset->get(ComponentPreset::kMaterial);
    EXPECT_EQ(material.getName(), "Cardboard");
    EXPECT_NEAR(material.getDensity(), 680.0, 1e-9);
    EXPECT_FALSE(material.isUserDefined());
}

TEST_F(ComponentPresetFactoryTest, TheSpecIsNotModified)
{
    TypedPropertyMap props = spec(ComponentPresetType::BODY_TUBE);
    props.put(ComponentPreset::kLength, 2.0);
    props.put(ComponentPreset::kOuterDiameter, 2.0);
    props.put(ComponentPreset::kThickness, 0.5);
    const std::size_t size = props.size();
    ASSERT_TRUE(create(props).has_value());
    EXPECT_EQ(props.size(), size);
    EXPECT_FALSE(props.containsKey(ComponentPreset::kInnerDiameter));
}

}  // namespace
