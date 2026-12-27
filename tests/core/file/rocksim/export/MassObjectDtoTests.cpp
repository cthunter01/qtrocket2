#include "QtRocket/file/rocksim/export/MassObjectDto.h"

// The mass object of the RockSim export, rule by rule (OpenRocket's MassObjectDTO.java:31-39),
// with QtRocket's fixes of the three defects MassObjectDto.h names: the location mode, the shock
// cord and the components inside a mass component. OpenRocket's JUnit tests pin none of this: the
// expectations are the Java source's.

#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::ClusterConfiguration;
using QtRocket::InnerTube;
using QtRocket::MassComponent;
using QtRocket::MassObjectDto;
using QtRocket::Material;
using QtRocket::OpenRocketDocument;
using QtRocket::Parachute;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;
using QtRocket::ShockCord;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktComponentNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the body tube element of @p tube, made with a context of its own.
[[nodiscard]] std::string tubeWithMassesTextOf(BodyTube& tube)
{
    RockSimExportContext context;
    return rktTextOf(BodyTubeDto(tube, context));
}

// ============================================================================== Java's rules

// JAXB's order: the base part's fields, then TypeCode, in the element <MassObject>; a mass
// component is a general mass object, TypeCode 0.
TEST(MassObjectDto, AMassObjectWritesItsTypeCodeAfterTheBaseParts)
{
    const MassComponent  mass(0.03, 0.01, 0.02);
    RockSimExportContext context;
    const std::string    text = rktTextOf(MassObjectDto(mass, context));
    EXPECT_TRUE(text.starts_with("<MassObject>\n"));
    EXPECT_TRUE(text.ends_with("\n</MassObject>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 21U);
    EXPECT_EQ(fields.back(), "TypeCode");
    EXPECT_EQ(rktElementText(text, "TypeCode"), "0");
}

// MassObjectDTO.java:33-38: the radial place is the object's; the computed mass and CG are 0.0,
// and the known CG is the object's Xb, used (RockSim's mass object is a point at its place). The
// known mass and the length are the base part's.
TEST(MassObjectDto, TheBasePartsFieldsOfAMassObject)
{
    BodyTube       tube(0.3, 0.025, 0.001);
    MassComponent& mass = tube.addChild(std::make_unique<MassComponent>(0.03, 0.01, 0.02));
    mass.setName("Mass");
    mass.setRadialPosition(0.006);
    mass.setRadialDirection(0.5);
    mass.setAxialMethod(AxialMethod::TOP);
    mass.setAxialOffset(0.07);
    const std::string text = rktPartNamed(tubeWithMassesTextOf(tube), "Mass");
    ASSERT_NE(text, "");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.5");
    EXPECT_EQ(rktElementText(text, "RadialLoc"), "6.0");
    EXPECT_EQ(rktElementText(text, "CalcMass"), "0.0");
    EXPECT_EQ(rktElementText(text, "CalcCG"), "0.0");
    EXPECT_EQ(rktElementText(text, "Xb"), "70.0");
    EXPECT_EQ(rktElementText(text, "KnownCG"), "70.0");
    EXPECT_EQ(rktElementText(text, "UseKnownCG"), "1");
    EXPECT_EQ(rktElementText(text, "KnownMass"), "20.0");
    EXPECT_EQ(rktElementText(text, "Len"), "30.0");
    // A mass component has no material: the base part's defaults, as in Java.
    EXPECT_EQ(rktElementText(text, "Density"), "0.0");
    EXPECT_EQ(rktElementText(text, "Material"), "");
    EXPECT_EQ(rktElementText(text, "DensityType"), "0");
}

// ============================================================================== the location mode

/// The location mode and Xb of a mass component 20 mm long that is placed by @p method with the
/// offset @p offset in a body tube 300 mm long: "<LocationMode> <Xb>".
[[nodiscard]] std::string modeAndXbOfAMassAt(AxialMethod method, double offset)
{
    BodyTube       tube(0.3, 0.025, 0.001);
    MassComponent& mass = tube.addChild(std::make_unique<MassComponent>(0.02, 0.01, 0.02));
    mass.setName("Mass");
    mass.setAxialMethod(method);
    mass.setAxialOffset(offset);
    const std::string text = rktPartNamed(tubeWithMassesTextOf(tube), "Mass");
    return rktElementText(text, "LocationMode").value_or("?") + " " +
           rktElementText(text, "Xb").value_or("?");
}

// The first fix: LocationMode says what Xb is measured from. From the top: mode 0. Absolutely:
// mode 1. From the bottom: mode 2, with RockSim's sign. By the middle: Xb is the distance of the
// fronts, so mode 0. (Java writes 0 for all four.)
TEST(MassObjectDto, TheLocationModeIsTheOneXbIsMeasuredBy)
{
    EXPECT_EQ(modeAndXbOfAMassAt(AxialMethod::TOP, 0.05), "0 50.0");
    EXPECT_EQ(modeAndXbOfAMassAt(AxialMethod::ABSOLUTE, 0.05), "1 50.0");
    EXPECT_EQ(modeAndXbOfAMassAt(AxialMethod::BOTTOM, -0.05), "2 50.0");
    // 10 + (300 - 20) / 2.
    EXPECT_EQ(modeAndXbOfAMassAt(AxialMethod::MIDDLE, 0.01), "0 150.0");
}

/// rktDocumentOfATube()'s design with four mass components 20 mm long in its tube, named by
/// their axial methods, and a shock cord "Cord" from the bottom.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfMasses()
{
    std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    BodyTube&                           tube     = QtRocket::Test::rktTubeOf(*document);
    const auto addMass = [&tube](const std::string& name, AxialMethod method, double offset) {
        MassComponent& mass = tube.addChild(std::make_unique<MassComponent>(0.02, 0.01, 0.02));
        mass.setName(name);
        mass.setAxialMethod(method);
        mass.setAxialOffset(offset);
    };
    addMass("Top", AxialMethod::TOP, 0.03);
    addMass("Middle", AxialMethod::MIDDLE, -0.04);
    addMass("Bottom", AxialMethod::BOTTOM, -0.05);
    addMass("Absolute", AxialMethod::ABSOLUTE, 0.25);
    auto& cord = rktAddNamed<ShockCord>(tube, "Cord");
    cord.setCordLengthAutomatic(false);
    cord.setCordLength(0.75);
    cord.setAxialMethod(AxialMethod::BOTTOM);
    cord.setAxialOffset(-0.02);
    return document;
}

/// The distance of the front of the component named @p name of @p rocket from the front of its
/// parent, in mm; NaN after a failure when there is no such component.
[[nodiscard]] double placeInMmOf(const QtRocket::Rocket& rocket, const std::string& name)
{
    const RocketComponent* const component = rktComponentNamed(rocket, name);
    if (component == nullptr)
    {
        ADD_FAILURE() << "no component named " << name;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return component->getPosition().x * 1000;
}

/// The distance of the end of the component named @p name of @p rocket from the front of its
/// parent, in mm; NaN after a failure when there is no such component.
[[nodiscard]] double endInMmOf(const QtRocket::Rocket& rocket, const std::string& name)
{
    const RocketComponent* const component = rktComponentNamed(rocket, name);
    if (component == nullptr)
    {
        ADD_FAILURE() << "no component named " << name;
        return std::numeric_limits<double>::quiet_NaN();
    }
    return (component->getPosition().x + component->getLength()) * 1000;
}

// The round trip of the first fix: mass components placed from the top, by the middle, from the
// bottom and absolutely come back at their places. (As Java writes them the one from the bottom
// comes back 50 mm behind the tube's front, not before its end, and the absolute one 250 mm
// behind the tube's front, not the nose's tip.)
TEST(MassObjectDto, MassObjectsComeBackAtTheirPlaces)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfMasses();
    const QtRocket::Rocket&                   original = document->getRocket();
    EXPECT_NEAR(placeInMmOf(original, "Top"), 30.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(original, "Middle"), 100.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(original, "Bottom"), 230.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(original, "Absolute"), 150.0, 0.0001);

    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(exported.text);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const QtRocket::Rocket& rocket = imported->loaded.document->getRocket();
    EXPECT_NEAR(placeInMmOf(rocket, "Top"), 30.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(rocket, "Middle"), 100.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(rocket, "Bottom"), 230.0, 0.0001);
    EXPECT_NEAR(placeInMmOf(rocket, "Absolute"), 150.0, 0.0001);
    // The shock cord, placed from the bottom: its end comes back where it was, 20 mm before the
    // tube's end. (Its front does not: the file holds the length of the cord, not of the packed
    // cord, which the import makes a hundredth of the cord's length.)
    EXPECT_NEAR(endInMmOf(original, "Cord"), 280.0, 0.0001);
    EXPECT_NEAR(endInMmOf(rocket, "Cord"), 280.0, 0.0001);
}

// ============================================================================== the shock cord

// The second fix: a shock cord is RockSim's shock cord, TypeCode 1, with the length of the cord,
// its line material without the prefix of a RockSim material, that material's density and the
// density type of a line. (Java writes TypeCode 0, the packed length and no material.)
TEST(MassObjectDto, AShockCordIsRockSimsShockCord)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    cord = rktAddNamed<ShockCord>(tube, "Cord");
    cord.setCordLengthAutomatic(false);
    cord.setCordLength(0.6);
    cord.setLength(0.012);
    cord.setMaterial(
        Material::newMaterial(Material::Type::LINE, "RS: Kevlar thread", 0.0045, true));
    const std::string text = rktPartNamed(tubeWithMassesTextOf(tube), "Cord");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<MassObject>\n"));
    EXPECT_EQ(rktElementText(text, "TypeCode"), "1");
    EXPECT_EQ(rktElementText(text, "Len"), "600.0");
    EXPECT_EQ(rktElementText(text, "Material"), "Kevlar thread");
    EXPECT_EQ(rktElementText(text, "Density"), "0.0045");
    EXPECT_EQ(rktElementText(text, "DensityType"), "2");
    // The rest is a mass object's.
    EXPECT_EQ(rktElementText(text, "CalcMass"), "0.0");
    EXPECT_EQ(rktElementText(text, "UseKnownCG"), "1");
    EXPECT_EQ(rktElementText(text, "KnownCG"), rktElementText(text, "Xb"));
    EXPECT_NEAR(rktElementNumber(text, "KnownMass"), 0.6 * 0.0045 * 1000, 0.0001);
}

// A cord material that is no RockSim material keeps its name.
TEST(MassObjectDto, AShockCordsMaterialKeepsItsNameWithoutThePrefix)
{
    ShockCord cord;
    cord.setMaterial(Material::newMaterial(Material::Type::LINE, "Elastic cord", 0.0018, true));
    RockSimExportContext context;
    const std::string    text = rktTextOf(MassObjectDto(cord, context));
    EXPECT_EQ(rktElementText(text, "Material"), "Elastic cord");
    EXPECT_EQ(rktElementText(text, "Density"), "0.0018");
    EXPECT_EQ(rktElementText(text, "TypeCode"), "1");
}

// The round trip of the second fix: a shock cord comes back a shock cord with its cord length
// (as Java writes it, it comes back a mass component), and a mass component a mass component.
TEST(MassObjectDto, AShockCordComesBackAShockCordWithItsCordLength)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfMasses();
    const RktExport                           exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(exported.text);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const QtRocket::Rocket& rocket = imported->loaded.document->getRocket();
    const auto* const cord = dynamic_cast<const ShockCord*>(rktComponentNamed(rocket, "Cord"));
    ASSERT_NE(cord, nullptr);
    EXPECT_NEAR(cord->getCordLength(), 0.75, 0.0001);
    EXPECT_NE(dynamic_cast<const MassComponent*>(rktComponentNamed(rocket, "Top")), nullptr);
}

// ==================================================================== inside a mass component

/// Gives the mass component @p mass, as a user can, a parachute "Chute" and an inner tube "Box
/// tube" with the mass component "Battery" in it.
void fillMassComponent(MassComponent& mass)
{
    rktAddNamed<Parachute>(mass, "Chute");
    rktAddNamed<MassComponent>(rktAddNamed<InnerTube>(mass, "Box tube"), "Battery");
}

/// The warnings of the export of what fillMassComponent() adds: one for each component, in the
/// tree's order.
[[nodiscard]] std::vector<std::string> warningsOfAFilledMassComponent()
{
    return {RockSimExportContext::componentLeftOut("Chute"),
            RockSimExportContext::componentLeftOut("Box tube"),
            RockSimExportContext::componentLeftOut("Battery")};
}

/// Sets the mass and CG of @p mass, which hold whatever is inside it too.
void overrideWithWhatIsInside(MassComponent& mass)
{
    mass.setMassOverridden(true);
    mass.setOverrideMass(0.08);
    mass.setSubcomponentsOverriddenMass(true);
    mass.setCGOverridden(true);
    mass.setOverrideCGX(0.012);
    mass.setSubcomponentsOverriddenCG(true);
}

// The third fix: RockSim's mass object holds no parts and Java leaves the components inside a
// mass component out without a word; the export names each of them, and the file is that of the
// mass component without them.
TEST(MassObjectDto, TheComponentsInsideAMassComponentAreLeftOutWithAWarningEach)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& mass = rktAddNamed<MassComponent>(QtRocket::Test::rktTubeOf(*document), "Box");
    rktAddNamed<MassComponent>(QtRocket::Test::rktTubeOf(*document), "After the box");
    const RktExport empty = rktExportOf(*document);
    ASSERT_EQ(empty.error, "");
    EXPECT_EQ(empty.warnings, std::vector<std::string>{});

    fillMassComponent(mass);
    const RktExport filled = rktExportOf(*document);
    ASSERT_EQ(filled.error, "");
    EXPECT_EQ(filled.warnings, warningsOfAFilledMassComponent());
    EXPECT_EQ(filled.text, empty.text);
}

// A mass component whose override covers what is inside it: the file's known mass is right about
// them, so the export only says that they are left out, not that they have masses of their own in
// the file.
TEST(MassObjectDto, ACoveringOverrideOfAMassComponentGivesNoWarningOfItsOwn)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& mass = rktAddNamed<MassComponent>(QtRocket::Test::rktTubeOf(*document), "Box");
    fillMassComponent(mass);
    overrideWithWhatIsInside(mass);
    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, warningsOfAFilledMassComponent());
    const std::string box = rktPartNamed(exported.text, "Box");
    EXPECT_EQ(rktElementText(box, "KnownMass"), "80.0");
}

// The same mass component inside a cluster of two: each tube of the file has its "Box", and what
// is inside it, which each copy repeats, is named once.
TEST(MassObjectDto, TheComponentsInsideAClustersMassComponentAreNamedOnce)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& cluster = rktAddNamed<InnerTube>(QtRocket::Test::rktTubeOf(*document), "Cluster");
    cluster.setOuterRadius(0.006);
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    fillMassComponent(rktAddNamed<MassComponent>(cluster, "Box"));
    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, warningsOfAFilledMassComponent());
    const std::vector<std::string> names = QtRocket::Test::rktPartNames(exported.text);
    EXPECT_EQ(std::ranges::count(names, "Box"), 2);
    EXPECT_EQ(std::ranges::count(names, "Chute"), 0);
}

}  // namespace
