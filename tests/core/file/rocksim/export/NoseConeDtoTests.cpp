#include "QtRocket/file/rocksim/export/NoseConeDto.h"

// The nose cone of the RockSim export, rule by rule (OpenRocket's NoseConeDTO.java:36-41 and
// AbstractTransitionDTO.java:78-123, the fields a nose cone shares with a transition).
// OpenRocket's JUnit tests pin none of this but the tree of RockSimDocumentDTOTest.testDTO(),
// whose nose cone the first test makes: the expectations are the Java source's.

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/Finish.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::NoseCone;
using QtRocket::NoseConeDto;
using QtRocket::RockSimExportContext;
using QtRocket::TransitionShape;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktTextOf;

/// The text of the nose cone element of @p noseCone, made with a context of its own.
[[nodiscard]] std::string noseConeTextOf(NoseCone& noseCone)
{
    RockSimExportContext context;
    return rktTextOf(NoseConeDto(noseCone, context));
}

// The nose cone of RockSimDocumentDTOTest.testDTO(): Java's defaults (an ogive's ShapeCode 1, a
// hollow shape's ConstructionType 1, nothing attached) with a base diameter and a CG.
TEST(NoseConeDto, ANoseConeWithoutAComponentHasJavasDefaults)
{
    RockSimExportContext context;
    NoseConeDto          noseCone(context);
    noseCone.setBaseDia(10.0);
    noseCone.setCalcCG(1.3);
    EXPECT_EQ(rktTextOf(noseCone),
              "<NoseCone>\n"
              "    <KnownMass>0.0</KnownMass>\n"
              "    <Density>0.0</Density>\n"
              "    <Material></Material>\n"
              "    <Name></Name>\n"
              "    <KnownCG>0.0</KnownCG>\n"
              "    <UseKnownCG>1</UseKnownCG>\n"
              "    <Xb>0.0</Xb>\n"
              "    <CalcMass>0.0</CalcMass>\n"
              "    <CalcCG>1.3</CalcCG>\n"
              "    <DensityType>0</DensityType>\n"
              "    <RadialLoc>0.0</RadialLoc>\n"
              "    <RadialAngle>0.0</RadialAngle>\n"
              "    <Opacity>1.0</Opacity>\n"
              "    <UseSingleColor>1</UseSingleColor>\n"
              "    <LocationMode>0</LocationMode>\n"
              "    <Len>0.0</Len>\n"
              "    <FinishCode>0</FinishCode>\n"
              "    <SerialNo>1</SerialNo>\n"
              "    <ShapeCode>1</ShapeCode>\n"
              "    <ConstructionType>1</ConstructionType>\n"
              "    <WallThickness>0.0</WallThickness>\n"
              "    <ShapeParameter>0.0</ShapeParameter>\n"
              "    <AttachedParts/>\n"
              "    <BaseDia>10.0</BaseDia>\n"
              "    <ShoulderLen>0.0</ShoulderLen>\n"
              "    <ShoulderOD>0.0</ShoulderOD>\n"
              "</NoseCone>");
}

// JAXB's order: the base part's fields, the transition's five, then the nose cone's three.
TEST(NoseConeDto, ANoseConeWritesItsFieldsAfterTheTransitions)
{
    NoseCone                       noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    const std::vector<std::string> fields = rktFieldNames(noseConeTextOf(noseCone));
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 28U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"ShapeCode", "ConstructionType", "WallThickness",
                                        "ShapeParameter", "AttachedParts", "BaseDia", "ShoulderLen",
                                        "ShoulderOD"}));
}

// BaseDia is the aft diameter, ShoulderLen and ShoulderOD the aft shoulder's length and diameter
// and WallThickness the thickness, in millimetres (NoseConeDTO.java:38-40,
// AbstractTransitionDTO.java:82).
TEST(NoseConeDto, TheDiametersAndLengthsAreInMillimetres)
{
    NoseCone noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    noseCone.setThickness(0.002);
    noseCone.setAftShoulderRadius(0.011);
    noseCone.setAftShoulderLength(0.02);
    const std::string text = noseConeTextOf(noseCone);
    EXPECT_EQ(rktElementNumber(text, "BaseDia"), 0.0125 * 2000);
    EXPECT_EQ(rktElementText(text, "BaseDia"), "25.0");
    EXPECT_EQ(rktElementNumber(text, "ShoulderLen"), 0.02 * 1000);
    EXPECT_EQ(rktElementText(text, "ShoulderLen"), "20.0");
    EXPECT_EQ(rktElementNumber(text, "ShoulderOD"), 0.011 * 2000);
    EXPECT_EQ(rktElementText(text, "ShoulderOD"), "22.0");
    EXPECT_EQ(rktElementNumber(text, "WallThickness"), 0.002 * 1000);
    EXPECT_EQ(rktElementText(text, "WallThickness"), "2.0");
    EXPECT_EQ(rktElementText(text, "Len"), "100.0");
}

/// The ShapeCode element of a nose cone of the shape @p shape.
[[nodiscard]] std::optional<std::string> shapeCodeOf(TransitionShape shape)
{
    NoseCone noseCone(shape, 0.1, 0.0125);
    return rktElementText(noseConeTextOf(noseCone), "ShapeCode");
}

// The shape as RockSimNoseConeCode.toCode() gives it: conical 0, ogive 1, elliptical 3 (an
// ellipsoid is never RockSim's parabolic, 2), power series 4, parabolic series 5 and Haack 6.
TEST(NoseConeDto, TheShapeCodeIsRockSimsOfTheShape)
{
    EXPECT_EQ(shapeCodeOf(TransitionShape::CONICAL), "0");
    EXPECT_EQ(shapeCodeOf(TransitionShape::OGIVE), "1");
    EXPECT_EQ(shapeCodeOf(TransitionShape::ELLIPSOID), "3");
    EXPECT_EQ(shapeCodeOf(TransitionShape::POWER), "4");
    EXPECT_EQ(shapeCodeOf(TransitionShape::PARABOLIC), "5");
    EXPECT_EQ(shapeCodeOf(TransitionShape::HAACK), "6");
}

/// The ShapeParameter element of a nose cone of the shape @p shape with the shape parameter
/// 0.25, which every shape with a parameter takes.
[[nodiscard]] std::optional<std::string> shapeParameterOf(TransitionShape shape)
{
    NoseCone noseCone(shape, 0.1, 0.0125);
    noseCone.setShapeParameter(0.25);
    return rktElementText(noseConeTextOf(noseCone), "ShapeParameter");
}

// The shape parameter is written for the power series, the Haack series and the parabolic series
// alone (AbstractTransitionDTO.java:84-88); an ogive's is not, though an ogive has one.
TEST(NoseConeDto, TheShapeParameterIsWrittenForThePowerHaackAndParabolicSeriesAlone)
{
    EXPECT_EQ(shapeParameterOf(TransitionShape::POWER), "0.25");
    EXPECT_EQ(shapeParameterOf(TransitionShape::HAACK), "0.25");
    EXPECT_EQ(shapeParameterOf(TransitionShape::PARABOLIC), "0.25");
    EXPECT_EQ(shapeParameterOf(TransitionShape::CONICAL), "0.0");
    EXPECT_EQ(shapeParameterOf(TransitionShape::OGIVE), "0.0");
    EXPECT_EQ(shapeParameterOf(TransitionShape::ELLIPSOID), "0.0");

    NoseCone ogive(TransitionShape::OGIVE, 0.1, 0.0125);
    ogive.setShapeParameter(0.25);
    EXPECT_EQ(ogive.getShapeParameter(), 0.25);
}

// A filled nose cone is RockSim's solid construction, 0; a hollow one 1
// (AbstractTransitionDTO.java:81).
TEST(NoseConeDto, AFilledNoseConeIsOfTheSolidConstruction)
{
    NoseCone noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    noseCone.setFilled(true);
    EXPECT_EQ(rktElementText(noseConeTextOf(noseCone), "ConstructionType"), "0");
    noseCone.setFilled(false);
    EXPECT_EQ(rktElementText(noseConeTextOf(noseCone), "ConstructionType"), "1");
}

// A nose cone is an external component: its finish and its material are the base part's.
TEST(NoseConeDto, ANoseConeIsABasePart)
{
    NoseCone noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    noseCone.setName("Ogive");
    noseCone.setFinish(QtRocket::Finish::POLISHED);
    const std::string text = noseConeTextOf(noseCone);
    EXPECT_EQ(rktElementText(text, "Name"), "Ogive");
    EXPECT_EQ(rktElementText(text, "FinishCode"), "0");
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(0,0,240)");
    EXPECT_TRUE(text.starts_with("<NoseCone>\n"));
    EXPECT_TRUE(text.ends_with("\n</NoseCone>"));
}

/// What the export makes of a new @p C in a nose cone: the name of the element attached to the
/// nose cone, with the usage code of a ring and the type code of a mass object ("Ring 2",
/// "MassObject 1"), or "-" when nothing is attached.
template <class C>
[[nodiscard]] std::string partOfANoseConeWithANew()
{
    NoseCone noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    noseCone.addChild(std::make_unique<C>()).setName("Child");
    RockSimExportContext context;
    const std::string    text = rktTextOf(NoseConeDto(noseCone, context));
    const std::string    part = QtRocket::Test::rktPartNamed(text, "Child");
    EXPECT_EQ(context.firstUnported(), std::nullopt);
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()), std::vector<std::string>{});
    if (part.empty())
    {
        return "-";
    }
    // The part is attached to the nose cone, with the next serial number.
    EXPECT_EQ(rktElementText(part, "SerialNo"), "2");
    const std::size_t from = part.find('<');
    std::string       kind = part.substr(from + 1, part.find('>') - from - 1);
    if (kind == "Ring")
    {
        kind += " " + rktElementText(part, "UsageCode").value_or("?");
    }
    if (kind == "MassObject")
    {
        kind += " " + rktElementText(part, "TypeCode").value_or("?");
    }
    return kind;
}

// Each kind Java attaches to a nose cone or a transition makes its part, by the first of Java's
// tests it meets (AbstractTransitionDTO.java:93-121): an inner tube a body tube, the rings by
// their usage codes, a parachute and a streamer their own elements before the MassObject they
// are, a mass component and a shock cord a MassObject, a freeform fin set a CustomFinSet.
TEST(NoseConeDto, EachKindOfChildMakesItsPart)
{
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::InnerTube>(), "BodyTube");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::EngineBlock>(), "Ring 2");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::TubeCoupler>(), "Ring 4");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::CenteringRing>(), "Ring 0");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::Bulkhead>(), "Ring 1");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::Parachute>(), "Parachute");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::Streamer>(), "Streamer");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::MassComponent>(), "MassObject 0");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::ShockCord>(), "MassObject 1");
    EXPECT_EQ(partOfANoseConeWithANew<QtRocket::FreeformFinSet>(), "CustomFinSet");
}

// A tube coupler in a nose cone is moved out into the nose cone with its children, a cluster is
// split into it, and a child whose override covers what it holds gives the warning.
TEST(NoseConeDto, ACouplerAndAClusterInANoseConeAreFlattenedIntoIt)
{
    NoseCone noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    noseCone.setName("Nose");
    QtRocket::TubeCoupler& coupler = noseCone.addChild(std::make_unique<QtRocket::TubeCoupler>());
    coupler.setName("Coupler");
    coupler.addChild(std::make_unique<QtRocket::MassComponent>()).setName("Moved");
    coupler.setOverrideMass(0.03);
    coupler.setMassOverridden(true);
    coupler.setSubcomponentsOverriddenMass(true);
    QtRocket::InnerTube& cluster = noseCone.addChild(std::make_unique<QtRocket::InnerTube>());
    cluster.setName("Cluster");
    cluster.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    RockSimExportContext context;
    const std::string    text = rktTextOf(NoseConeDto(noseCone, context));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Nose", "Coupler", "Moved", "Cluster #1", "Cluster #2"}));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "5", "6"}));
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Coupler")});
}

// A nose cone without a child reports nothing.
TEST(NoseConeDto, ANoseConeWithoutAChildReportsNothing)
{
    NoseCone             noseCone(TransitionShape::OGIVE, 0.1, 0.0125);
    RockSimExportContext context;
    const NoseConeDto    part(noseCone, context);
    EXPECT_EQ(context.firstUnported(), std::nullopt);
    EXPECT_EQ(context.lastSerialNumber(), 1);
}

// addAttachedPart() appends: the parts are written in the order they were attached, inside
// AttachedParts.
TEST(NoseConeDto, AddAttachedPartAppendsAPart)
{
    RockSimExportContext context;
    NoseConeDto          noseCone(context);
    noseCone.addAttachedPart(std::make_unique<QtRocket::Test::TestPartDto>(context));
    noseCone.addAttachedPart(std::make_unique<QtRocket::Test::TestPartDto>(context));
    const std::string text = rktTextOf(noseCone);
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3"}));
    EXPECT_TRUE(text.contains("    <AttachedParts>\n        <Part>\n"));
    EXPECT_TRUE(text.contains("        </Part>\n    </AttachedParts>\n    <BaseDia>"));
}

}  // namespace
