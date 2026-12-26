#include "QtRocket/file/rocksim/export/BasePartDto.h"

// The base part of the RockSim export, rule by rule (OpenRocket's BasePartDTO.java:121-219), on a
// part of the tests' own (TestPartDto) for the components the export's first parts do not make
// one of, and on the real ones where they can show the rule; and the rule of QtRocket's warning
// for an override that covers subcomponents (RockSimExportContext::warnOfSubcomponentOverride()),
// which every chain of the export gives for the children it converts. OpenRocket's JUnit tests
// pin none of this: the expectations are the Java source's.

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Color.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::Color;
using QtRocket::Finish;
using QtRocket::InnerTube;
using QtRocket::Material;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktBasePartTextOf;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::TestPartDto;

/// A body tube 300 mm long with an inner tube 100 mm long in it, which the test places.
struct TubeWithInnerTube
{
    BodyTube   tube{0.3, 0.0125, 0.001};
    InnerTube* inner{&tube.addChild(std::make_unique<InnerTube>())};

    TubeWithInnerTube() { inner->setLength(0.1); }

    /// The inner tube placed @p offset by @p method.
    [[nodiscard]] InnerTube& placed(AxialMethod method, double offset) const
    {
        inner->setAxialMethod(method);
        inner->setAxialOffset(offset);
        return *inner;
    }
};

/// A bulk material of the name @p name and the density @p density.
[[nodiscard]] Material bulk(const std::string& name, double density)
{
    return Material::newMaterial(Material::Type::BULK, name, density, false);
}

// A part made without a component has Java's defaults (BasePartDTO.java:41-87): UseKnownCG 1,
// Opacity 1.0, UseSingleColor 1, empty texts for the material and the name, and no colour, which
// JAXB leaves out.
TEST(BasePartDto, APartWithoutAComponentHasJavasDefaults)
{
    RockSimExportContext context;
    EXPECT_EQ(rktTextOf(TestPartDto(context)),
              "<Part>\n"
              "    <KnownMass>0.0</KnownMass>\n"
              "    <Density>0.0</Density>\n"
              "    <Material></Material>\n"
              "    <Name></Name>\n"
              "    <KnownCG>0.0</KnownCG>\n"
              "    <UseKnownCG>1</UseKnownCG>\n"
              "    <Xb>0.0</Xb>\n"
              "    <CalcMass>0.0</CalcMass>\n"
              "    <CalcCG>0.0</CalcCG>\n"
              "    <DensityType>0</DensityType>\n"
              "    <RadialLoc>0.0</RadialLoc>\n"
              "    <RadialAngle>0.0</RadialAngle>\n"
              "    <Opacity>1.0</Opacity>\n"
              "    <UseSingleColor>1</UseSingleColor>\n"
              "    <LocationMode>0</LocationMode>\n"
              "    <Len>0.0</Len>\n"
              "    <FinishCode>0</FinishCode>\n"
              "    <SerialNo>1</SerialNo>\n"
              "</Part>");
}

// The 21 fields in JAXB's order, the order of BasePartDTO's fields; a component with an
// appearance has all three colours.
TEST(BasePartDto, APartWritesItsTwentyOneFieldsInJaxbsOrder)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setAppearance(QtRocket::Appearance(Color{1, 2, 3}, 0.5));
    EXPECT_EQ(rktFieldNames(rktBasePartTextOf(tube)),
              (std::vector<std::string>{
                  "KnownMass",      "Density",      "Material", "Name",         "KnownCG",
                  "UseKnownCG",     "Xb",           "CalcMass", "CalcCG",       "DensityType",
                  "RadialLoc",      "RadialAngle",  "Opacity",  "DiffuseColor", "AbientColor",
                  "UseSingleColor", "LocationMode", "Len",      "FinishCode",   "SerialNo",
                  "Color"}));
}

// Each part takes the context's next serial number, from 1.
TEST(BasePartDto, EachPartTakesTheNextSerialNumber)
{
    RockSimExportContext context;
    const BodyTube       tube(0.3, 0.0125, 0.001);
    const TestPartDto    first(tube, context);
    const TestPartDto    second(context);
    const TestPartDto    third(tube, context);
    EXPECT_EQ(first.getSerialNumber(), 1);
    EXPECT_EQ(second.getSerialNumber(), 2);
    EXPECT_EQ(third.getSerialNumber(), 3);
    EXPECT_EQ(rktElementText(rktTextOf(third), "SerialNo"), "3");
    EXPECT_EQ(context.lastSerialNumber(), 3);
}

// setCalcCG() is the one setter the hand-made tree of RockSimDocumentDTOTest.testDTO() uses.
TEST(BasePartDto, SetCalcCGSetsTheField)
{
    RockSimExportContext context;
    TestPartDto          part(context);
    part.setCalcCG(1.3);
    EXPECT_EQ(rktElementText(rktTextOf(part), "CalcCG"), "1.3");
}

// ============================================================================== mass and position

// The masses are in grams and the lengths in millimetres: CalcCG is getCG().x, CalcMass
// getComponentMass(), KnownCG getOverrideCGX(), KnownMass getMass() and Len getLength()
// (BasePartDTO.java:123-131). A tube 300 mm long has its CG at 150 mm.
TEST(BasePartDto, TheMassesAreInGramsAndTheLengthsInMillimetres)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMaterial(bulk("Cardboard", 680.0));
    const std::string text = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementNumber(text, "CalcCG"), tube.getCG().x * 1000);
    EXPECT_NEAR(rktElementNumber(text, "CalcCG"), 150.0, 0.0001);
    EXPECT_EQ(rktElementNumber(text, "CalcMass"), tube.getComponentMass() * 1000);
    EXPECT_GT(rktElementNumber(text, "CalcMass"), 1.0);
    EXPECT_EQ(rktElementNumber(text, "Len"), 0.3 * 1000);
    EXPECT_EQ(rktElementText(text, "Len"), "300.0");
    // Without an override the known mass and the known CG are the component's own, which
    // getMass() and getOverrideCGX() then give.
    EXPECT_EQ(rktElementNumber(text, "KnownMass"), tube.getComponentMass() * 1000);
    EXPECT_EQ(rktElementNumber(text, "KnownCG"), tube.getCG().x * 1000);
}

// The override values are written as they are set, in grams and millimetres.
TEST(BasePartDto, TheKnownMassAndCGAreTheOverrides)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setOverrideMass(0.05);
    tube.setMassOverridden(true);
    tube.setOverrideCGX(0.125);
    tube.setCGOverridden(true);
    const std::string text = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementNumber(text, "KnownMass"), 0.05 * 1000);
    EXPECT_EQ(rktElementText(text, "KnownMass"), "50.0");
    EXPECT_EQ(rktElementText(text, "KnownCG"), "125.0");
    // The calculated values stay the component's own.
    EXPECT_EQ(rktElementNumber(text, "CalcMass"), tube.getComponentMass() * 1000);
    EXPECT_EQ(rktElementNumber(text, "CalcCG"), tube.getCG().x * 1000);
}

/// UseKnownCG of a body tube with its mass overridden or not and its CG overridden or not.
[[nodiscard]] std::optional<std::string> useKnownCGOf(bool massOverridden, bool cgOverridden)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMassOverridden(massOverridden);
    tube.setCGOverridden(cgOverridden);
    return rktElementText(rktBasePartTextOf(tube), "UseKnownCG");
}

// UseKnownCG is 1 when the mass or the CG is overridden (BasePartDTO.java:136).
TEST(BasePartDto, UseKnownCGIsOneWhenTheMassOrTheCGIsOverridden)
{
    EXPECT_EQ(useKnownCGOf(false, false), "0");
    EXPECT_EQ(useKnownCGOf(true, false), "1");
    EXPECT_EQ(useKnownCGOf(false, true), "1");
    EXPECT_EQ(useKnownCGOf(true, true), "1");
}

// A fin set's Len is not written from its length, the root chord (BasePartDTO.java:129-131).
TEST(BasePartDto, AFinSetKeepsLenZero)
{
    const QtRocket::TrapezoidFinSet fins(3, 0.05, 0.03, 0.02, 0.04);
    EXPECT_EQ(fins.getLength(), 0.05);
    EXPECT_EQ(rktElementText(rktBasePartTextOf(fins), "Len"), "0.0");
}

TEST(BasePartDto, TheNameIsTheComponents)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setName("Payload bay");
    EXPECT_EQ(rktElementText(rktBasePartTextOf(tube), "Name"), "Payload bay");
}

// ============================================================================== Xb

// TOP: the offset, in millimetres.
TEST(BasePartDto, XbOfAPartPlacedFromTheTopIsItsOffset)
{
    const TubeWithInnerTube parts;
    const std::string       text = rktBasePartTextOf(parts.placed(AxialMethod::TOP, 0.02));
    EXPECT_EQ(rktElementNumber(text, "Xb"), 0.02 * 1000);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
}

// BOTTOM: the offset with the other sign, as RockSim counts it toward the front
// (BasePartDTO.java:142-148).
TEST(BasePartDto, XbOfAPartPlacedFromTheBottomIsItsOffsetNegated)
{
    const TubeWithInnerTube parts;
    EXPECT_EQ(rktElementNumber(rktBasePartTextOf(parts.placed(AxialMethod::BOTTOM, -0.03)), "Xb"),
              0.03 * 1000);
    const std::string text = rktBasePartTextOf(parts.placed(AxialMethod::BOTTOM, 0.01));
    EXPECT_EQ(rktElementNumber(text, "Xb"), -0.01 * 1000);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "2");
}

// Java's "-1 * offset" of an offset of 0 is the negative zero, which Double.toString() writes
// with its sign.
TEST(BasePartDto, XbOfAPartAtTheBottomIsTheNegativeZero)
{
    const TubeWithInnerTube parts;
    EXPECT_EQ(rktElementText(rktBasePartTextOf(parts.placed(AxialMethod::BOTTOM, 0.0)), "Xb"),
              "-0.0");
}

// MIDDLE: the offset from the parent's top (BasePartDTO.java:149-151), with the location mode of
// a part placed from the top, RockSim having none for the middle.
TEST(BasePartDto, XbOfAPartPlacedFromTheMiddleIsItsOffsetFromTheTop)
{
    const TubeWithInnerTube parts;
    const std::string       text = rktBasePartTextOf(parts.placed(AxialMethod::MIDDLE, 0.01));
    EXPECT_EQ(rktElementNumber(text, "Xb"), (0.01 + ((0.3 - 0.1) / 2)) * 1000);
    EXPECT_NEAR(rktElementNumber(text, "Xb"), 110.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
}

// MIDDLE without a parent (a copy taken out of its tree): the position the component keeps
// (BasePartDTO.java:152-156).
TEST(BasePartDto, XbOfADetachedPartPlacedFromTheMiddleIsItsPosition)
{
    const TubeWithInnerTube                          parts;
    const std::unique_ptr<QtRocket::RocketComponent> detached =
        parts.placed(AxialMethod::MIDDLE, 0.01).copyWithOriginalId();
    ASSERT_EQ(detached->getParent(), nullptr);
    ASSERT_EQ(detached->getAxialMethod(), AxialMethod::MIDDLE);
    const std::string text = rktBasePartTextOf(*detached);
    EXPECT_EQ(rktElementNumber(text, "Xb"), detached->getPosition().x * 1000);
    EXPECT_NEAR(rktElementNumber(text, "Xb"), 110.0, 0.0001);
}

// ABSOLUTE: the offset, from the tip of the nose.
TEST(BasePartDto, XbOfAPartPlacedAbsolutelyIsItsOffset)
{
    const TubeWithInnerTube parts;
    const std::string       text = rktBasePartTextOf(parts.placed(AxialMethod::ABSOLUTE, 0.25));
    EXPECT_EQ(rktElementNumber(text, "Xb"), 0.25 * 1000);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "1");
}

// AFTER, the airframe's method: the offset, 0, with the location mode of a part placed from the
// top.
TEST(BasePartDto, XbOfAPartPlacedAfterItsSiblingIsZero)
{
    QtRocket::Rocket      rocket;
    QtRocket::AxialStage& stage = rocket.addChild(std::make_unique<QtRocket::AxialStage>());
    stage.addChild(
        std::make_unique<QtRocket::NoseCone>(QtRocket::TransitionShape::OGIVE, 0.1, 0.0125));
    const BodyTube& tube = stage.addChild(std::make_unique<BodyTube>(0.3, 0.0125, 0.001));
    rocket.enableEvents();
    ASSERT_EQ(tube.getAxialMethod(), AxialMethod::AFTER);
    // The tube sits 100 mm behind the stage's front, and its offset after the nose cone is 0.
    ASSERT_EQ(tube.getPosition().x, 0.1);
    const std::string text = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementText(text, "Xb"), "0.0");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
}

// ============================================================================== the material

// An external component: its bulk material's density as it is (kg/m3), the bulk density type 0,
// and the material's name (BasePartDTO.java:153-165).
TEST(BasePartDto, AnExternalComponentWritesItsBulkMaterial)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMaterial(bulk("Cardboard", 680.0));
    const std::string text = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementText(text, "Density"), "680.0");
    EXPECT_EQ(rktElementText(text, "DensityType"), "0");
    EXPECT_EQ(rktElementText(text, "Material"), "Cardboard");
}

/// The Material element of a body tube of a material named @p name.
[[nodiscard]] std::optional<std::string> materialTextOf(const std::string& name)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMaterial(bulk(name, 128.0));
    return rktElementText(rktBasePartTextOf(tube), "Material");
}

// The prefix the import gives a RockSim material's name, "RS: ", is taken off again, where the
// name starts with it (Java: startsWith() and substring()).
TEST(BasePartDto, TheMaterialsNameLosesTheImportsPrefix)
{
    EXPECT_EQ(materialTextOf("RS: Balsa"), "Balsa");
    EXPECT_EQ(materialTextOf("RS: "), "");
    EXPECT_EQ(materialTextOf("Balsa"), "Balsa");
    EXPECT_EQ(materialTextOf("Balsa RS: light"), "Balsa RS: light");
    EXPECT_EQ(materialTextOf("RS:Balsa"), "RS:Balsa");
    EXPECT_EQ(materialTextOf("RS: RS: Balsa"), "RS: Balsa");
}

/// The FinishCode element of a body tube of the finish @p finish.
[[nodiscard]] std::optional<std::string> finishCodeOf(Finish finish)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setFinish(finish);
    return rktElementText(rktBasePartTextOf(tube), "FinishCode");
}

// An external component's finish as RockSimFinishCode.toCode() gives it: polished 0, gloss
// (SMOOTH) 1, unfinished 3, and matt, 2, for every other finish.
TEST(BasePartDto, AnExternalComponentWritesItsFinishCode)
{
    EXPECT_EQ(finishCodeOf(Finish::POLISHED), "0");
    EXPECT_EQ(finishCodeOf(Finish::SMOOTH), "1");
    EXPECT_EQ(finishCodeOf(Finish::NORMAL), "2");
    EXPECT_EQ(finishCodeOf(Finish::UNFINISHED), "3");
    EXPECT_EQ(finishCodeOf(Finish::ROUGH), "2");
    EXPECT_EQ(finishCodeOf(Finish::MIRROR), "2");
}

/// The LocationMode element of a launch lug on a body tube, placed by @p method.
[[nodiscard]] std::optional<std::string> locationModeOfALug(AxialMethod method)
{
    BodyTube             tube(0.3, 0.0125, 0.001);
    QtRocket::LaunchLug& lug = tube.addChild(std::make_unique<QtRocket::LaunchLug>());
    lug.setAxialMethod(method);
    return rktElementText(rktBasePartTextOf(lug), "LocationMode");
}

// An external component's location mode as RockSimLocationMode.toCode() gives it: 0 from the top,
// 1 absolute, 2 from the bottom, and 0 for the middle, which RockSim does not have.
TEST(BasePartDto, AnExternalComponentWritesItsLocationMode)
{
    EXPECT_EQ(locationModeOfALug(AxialMethod::TOP), "0");
    EXPECT_EQ(locationModeOfALug(AxialMethod::ABSOLUTE), "1");
    EXPECT_EQ(locationModeOfALug(AxialMethod::BOTTOM), "2");
    EXPECT_EQ(locationModeOfALug(AxialMethod::MIDDLE), "0");
}

// A structural component: its location mode and its bulk material, and no finish
// (BasePartDTO.java:166-176).
TEST(BasePartDto, AStructuralComponentWritesItsMaterialAndNoFinish)
{
    BodyTube                 tube(0.3, 0.0125, 0.001);
    QtRocket::CenteringRing& ring = tube.addChild(std::make_unique<QtRocket::CenteringRing>());
    ring.setMaterial(bulk("RS: Plywood", 630.0));
    ring.setAxialMethod(AxialMethod::BOTTOM);
    const std::string text = rktBasePartTextOf(ring);
    EXPECT_EQ(rktElementText(text, "Density"), "630.0");
    EXPECT_EQ(rktElementText(text, "DensityType"), "0");
    EXPECT_EQ(rktElementText(text, "Material"), "Plywood");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "2");
    EXPECT_EQ(rktElementText(text, "FinishCode"), "0");
}

// A recovery device: its location mode and its surface material, the density in RockSim's unit
// (a tenth of kg/m2's number) with the surface density type 1 (BasePartDTO.java:177-187).
TEST(BasePartDto, ARecoveryDeviceWritesItsSurfaceMaterial)
{
    BodyTube             tube(0.3, 0.0125, 0.001);
    QtRocket::Parachute& parachute = tube.addChild(std::make_unique<QtRocket::Parachute>());
    parachute.setMaterial(
        Material::newMaterial(Material::Type::SURFACE, "RS: Rip stop nylon", 0.067, false));
    parachute.setAxialMethod(AxialMethod::ABSOLUTE);
    const std::string text = rktBasePartTextOf(parachute);
    EXPECT_EQ(rktElementNumber(text, "Density"), 0.067 * 0.1);
    EXPECT_EQ(rktElementText(text, "DensityType"), "1");
    EXPECT_EQ(rktElementText(text, "Material"), "Rip stop nylon");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "1");
    EXPECT_EQ(rktElementText(text, "FinishCode"), "0");
}

// A component that is neither (a mass component, a stage) has no material: the defaults.
TEST(BasePartDto, AComponentWithoutAMaterialWritesNone)
{
    BodyTube                 tube(0.3, 0.0125, 0.001);
    QtRocket::MassComponent& mass =
        tube.addChild(std::make_unique<QtRocket::MassComponent>(0.02, 0.005, 0.01));
    mass.setAxialMethod(AxialMethod::BOTTOM);
    const std::string text = rktBasePartTextOf(mass);
    EXPECT_EQ(rktElementText(text, "Density"), "0.0");
    EXPECT_EQ(rktElementText(text, "DensityType"), "0");
    EXPECT_EQ(rktElementText(text, "Material"), "");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
    EXPECT_EQ(rktElementText(text, "FinishCode"), "0");
}

// ============================================================================== the radial
// position

// A ring component: RadialLoc is its radial position in millimetres and RadialAngle its radial
// direction as it is, in radians (BasePartDTO.java:190-194).
TEST(BasePartDto, ARingComponentWritesItsRadialPosition)
{
    const TubeWithInnerTube parts;
    parts.inner->setRadialPosition(0.004);
    parts.inner->setRadialDirection(1.25);
    const std::string text = rktBasePartTextOf(*parts.inner);
    EXPECT_EQ(rktElementNumber(text, "RadialLoc"), 0.004 * 1000);
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "1.25");
}

TEST(BasePartDto, AComponentThatIsNoRingWritesNoRadialPosition)
{
    const std::string text = rktBasePartTextOf(BodyTube(0.3, 0.0125, 0.001));
    EXPECT_EQ(rktElementText(text, "RadialLoc"), "0.0");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.0");
}

// ============================================================================== the colours

/// The Color element of the base part of a new @p C, which has no line colour of its own.
template <class C>
[[nodiscard]] std::optional<std::string> defaultColorOfANew()
{
    return rktElementText(rktBasePartTextOf(C()), "Color");
}

// A component without a line colour takes its class's from Java's table of the figure's default
// colours, DEFAULT_FIGURE_COLORS (BasePartDTO.java:93-106, 221-229), by the first row it is an
// instance of: the body components, the fin sets, the launch lugs and rail buttons, the internal
// components, the pod sets and the parallel stages; black for the rest.
TEST(BasePartDto, AComponentWithoutALineColourTakesItsClasssDefault)
{
    EXPECT_EQ(defaultColorOfANew<QtRocket::NoseCone>(), "rgb(0,0,240)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::Transition>(), "rgb(0,0,240)");
    EXPECT_EQ(defaultColorOfANew<BodyTube>(), "rgb(0,0,240)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::TubeFinSet>(), "rgb(0,0,200)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::TrapezoidFinSet>(), "rgb(0,0,200)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::LaunchLug>(), "rgb(0,0,180)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::RailButton>(), "rgb(0,0,180)");
    EXPECT_EQ(defaultColorOfANew<InnerTube>(), "rgb(170,0,100)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::CenteringRing>(), "rgb(170,0,100)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::PodSet>(), "rgb(160,160,215)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::ParallelStage>(), "rgb(198,163,184)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::AxialStage>(), "rgb(0,0,0)");
}

// The rows of the mass objects (black) and of the recovery devices (red) are never reached: both
// are internal components, whose row comes first in Java's LinkedHashMap. Kept as Java has it.
TEST(BasePartDto, AMassObjectAndARecoveryDeviceTakeTheInternalComponentsColour)
{
    EXPECT_EQ(defaultColorOfANew<QtRocket::MassComponent>(), "rgb(170,0,100)");
    EXPECT_EQ(defaultColorOfANew<QtRocket::Parachute>(), "rgb(170,0,100)");
}

// Without an appearance the diffuse colour is the default colour too, the opacity 1 and there is
// no ambient colour, which JAXB leaves out (BasePartDTO.java:214-217).
TEST(BasePartDto, AComponentWithoutAnAppearanceHasNoAmbientColour)
{
    const std::string text = rktBasePartTextOf(BodyTube(0.3, 0.0125, 0.001));
    EXPECT_EQ(rktElementText(text, "DiffuseColor"), "rgb(0,0,240)");
    EXPECT_EQ(rktElementText(text, "AbientColor"), std::nullopt);
    EXPECT_EQ(rktElementText(text, "Opacity"), "1.0");
    EXPECT_EQ(rktElementText(text, "UseSingleColor"), "1");
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(0,0,240)");
}

// A line colour is the Color and, without an appearance, the diffuse colour, with its alpha over
// 255 as the opacity.
TEST(BasePartDto, ALineColourIsTheColourAndTheDiffuseColour)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setColor(Color{10, 20, 30, 51});
    const std::string text = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(10,20,30)");
    EXPECT_EQ(rktElementText(text, "DiffuseColor"), "rgb(10,20,30)");
    EXPECT_EQ(rktElementText(text, "AbientColor"), std::nullopt);
    EXPECT_EQ(rktElementNumber(text, "Opacity"), 51 / 255.0);
    EXPECT_EQ(rktElementText(text, "Opacity"), "0.2");
}

// An appearance's paint is the diffuse and the ambient colour, and its alpha over 255 the
// opacity; the Color stays the line colour, or the class's default (BasePartDTO.java:204-213).
TEST(BasePartDto, AnAppearancesPaintIsTheDiffuseAndTheAmbientColour)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setAppearance(QtRocket::Appearance(Color{200, 100, 50, 102}, 0.3));
    const std::string withoutALineColour = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementText(withoutALineColour, "DiffuseColor"), "rgb(200,100,50)");
    EXPECT_EQ(rktElementText(withoutALineColour, "AbientColor"), "rgb(200,100,50)");
    EXPECT_EQ(rktElementText(withoutALineColour, "Opacity"), "0.4");
    EXPECT_EQ(rktElementText(withoutALineColour, "Color"), "rgb(0,0,240)");

    tube.setColor(Color{10, 20, 30, 51});
    const std::string withALineColour = rktBasePartTextOf(tube);
    EXPECT_EQ(rktElementText(withALineColour, "DiffuseColor"), "rgb(200,100,50)");
    EXPECT_EQ(rktElementText(withALineColour, "AbientColor"), "rgb(200,100,50)");
    EXPECT_EQ(rktElementText(withALineColour, "Opacity"), "0.4");
    EXPECT_EQ(rktElementText(withALineColour, "Color"), "rgb(10,20,30)");
}

// The real parts are base parts: a body tube's element starts with the 21 fields.
TEST(BasePartDto, ABodyTubesElementStartsWithTheBasePartsFields)
{
    BodyTube                       tube(0.3, 0.0125, 0.001);
    RockSimExportContext           context;
    const std::vector<std::string> fields =
        rktFieldNames(rktTextOf(QtRocket::BodyTubeDto(tube, context)));
    ASSERT_GE(fields.size(), 20U);
    EXPECT_EQ(fields.front(), "KnownMass");
    // No appearance: no AbientColor, and the Color is the twentieth.
    EXPECT_EQ(fields.at(19), "Color");
}

// ============================================================================== an override that
// covers the subcomponents

/// The warnings the export's context gives for the inner tube of a body tube, a child with a
/// child of its own (an engine block) when @p withAChild, after @p change changed it.
template <class Change>
[[nodiscard]] std::vector<std::string> overrideWarningsAfter(bool withAChild, Change change)
{
    BodyTube   tube(0.3, 0.0125, 0.001);
    InnerTube& inner = tube.addChild(std::make_unique<InnerTube>());
    inner.setName("Mount");
    if (withAChild)
    {
        inner.addChild(std::make_unique<QtRocket::EngineBlock>());
    }
    change(inner);
    RockSimExportContext context;
    context.warnOfSubcomponentOverride(inner);
    return QtRocket::Test::warningTexts(context.warnings());
}

// The warning's text.
TEST(BasePartDto, TheWarningOfACoveringOverrideNamesTheComponent)
{
    EXPECT_EQ(RockSimExportContext::subcomponentOverride("Mount"),
              "The override of 'Mount' covers its subcomponents, which the RockSim file cannot "
              "say: they are exported with their own masses.");
}

// A mass override that covers the subcomponents: RockSim's part has a known mass of its own
// alone, so the file holds the component's and its subcomponents' own masses, and the export
// says so.
TEST(BasePartDto, AMassOverrideThatCoversTheSubcomponentsGivesTheWarning)
{
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setOverrideMass(0.05);
                                        inner.setMassOverridden(true);
                                        inner.setSubcomponentsOverriddenMass(true);
                                    }),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Mount")});
}

// So does a CG override that covers the subcomponents.
TEST(BasePartDto, ACGOverrideThatCoversTheSubcomponentsGivesTheWarning)
{
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setOverrideCGX(0.02);
                                        inner.setCGOverridden(true);
                                        inner.setSubcomponentsOverriddenCG(true);
                                    }),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Mount")});
}

// Both together give the one warning.
TEST(BasePartDto, AMassAndACGOverrideThatCoverTheSubcomponentsGiveOneWarning)
{
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setOverrideMass(0.05);
                                        inner.setMassOverridden(true);
                                        inner.setSubcomponentsOverriddenMass(true);
                                        inner.setOverrideCGX(0.02);
                                        inner.setCGOverridden(true);
                                        inner.setSubcomponentsOverriddenCG(true);
                                    }),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Mount")});
}

// An override of the component alone is what RockSim's known mass and CG say: no warning. Nor
// for a component that is to cover its subcomponents but is not overridden, nor for an override
// of the drag coefficient, of which the file holds nothing.
TEST(BasePartDto, AnOverrideThatCoversNoSubcomponentGivesNoWarning)
{
    EXPECT_EQ(overrideWarningsAfter(true, [](InnerTube&) { }), std::vector<std::string>{});
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setOverrideMass(0.05);
                                        inner.setMassOverridden(true);
                                        inner.setOverrideCGX(0.02);
                                        inner.setCGOverridden(true);
                                    }),
              std::vector<std::string>{});
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setSubcomponentsOverriddenMass(true);
                                        inner.setSubcomponentsOverriddenCG(true);
                                    }),
              std::vector<std::string>{});
    EXPECT_EQ(overrideWarningsAfter(true,
                                    [](InnerTube& inner) {
                                        inner.setCDOverridden(true);
                                        inner.setSubcomponentsOverriddenCD(true);
                                    }),
              std::vector<std::string>{});
}

// A component that holds nothing has no subcomponent to cover: no warning.
TEST(BasePartDto, ACoveringOverrideOfAComponentWithoutAChildGivesNoWarning)
{
    EXPECT_EQ(overrideWarningsAfter(false,
                                    [](InnerTube& inner) {
                                        inner.setOverrideMass(0.05);
                                        inner.setMassOverridden(true);
                                        inner.setSubcomponentsOverriddenMass(true);
                                        inner.setOverrideCGX(0.02);
                                        inner.setCGOverridden(true);
                                        inner.setSubcomponentsOverriddenCG(true);
                                    }),
              std::vector<std::string>{});
}

// The warning is given where a component's children are converted, once for each child that is
// a component of the design: a base part made by itself gives none, so the tubes a cluster is
// written as, which are made that way, give none of their own.
TEST(BasePartDto, MakingABasePartGivesNoWarning)
{
    BodyTube   tube(0.3, 0.0125, 0.001);
    InnerTube& inner = tube.addChild(std::make_unique<InnerTube>());
    inner.addChild(std::make_unique<QtRocket::EngineBlock>());
    inner.setOverrideMass(0.05);
    inner.setMassOverridden(true);
    inner.setSubcomponentsOverriddenMass(true);
    RockSimExportContext context;
    const TestPartDto    part(inner, context);
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()), std::vector<std::string>{});
    // The file's numbers are the component's own, as Java's: its override as the known mass.
    EXPECT_EQ(rktElementText(rktTextOf(part), "KnownMass"), "50.0");
    EXPECT_EQ(rktElementText(rktTextOf(part), "UseKnownCG"), "1");
}

}  // namespace
