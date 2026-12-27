#include "QtRocket/file/rocksim/export/BodyTubeDto.h"

// The body tube of the RockSim export, rule by rule (OpenRocket's BodyTubeDTO.java:92-166), with
// QtRocket's warnings for a child the format has no place for and for an override that covers
// subcomponents, the defects RockSimExportContext.h names. OpenRocket's JUnit tests pin none of
// this: the expectations are the Java source's.

#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::InnerTube;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::TestPartDto;

/// The text of the body tube element of @p tube, made with a context of its own.
[[nodiscard]] std::string bodyTubeTextOf(BodyTube& tube)
{
    RockSimExportContext context;
    return rktTextOf(BodyTubeDto(tube, context));
}

/// The body tube part of an inner tube: BodyTubeDto's constructor for its subclass, which the
/// export's inner tube uses.
class InnerTubePart final : public BodyTubeDto
{
public:
    InnerTubePart(const InnerTube& tube, RockSimExportContext& context) : BodyTubeDto(tube, context)
    {
    }
};

// JAXB's order: the base part's fields, then the body tube's seven.
TEST(BodyTubeDto, ABodyTubeWritesItsFieldsAfterTheBaseParts)
{
    BodyTube          tube(0.3, 0.0125, 0.001);
    const std::string text = bodyTubeTextOf(tube);
    EXPECT_TRUE(text.starts_with("<BodyTube>\n"));
    EXPECT_TRUE(text.ends_with("\n</BodyTube>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 27U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "IsMotorMount", "MotorDia", "EngineOverhang",
                                        "IsInsideTube", "AttachedParts"}));
}

// OD and ID are the outer and inner diameters, MotorDia the motor mount diameter (a body tube's
// inner one) and EngineOverhang the motor overhang, in millimetres; IsInsideTube is 0
// (BodyTubeDTO.java:109-114).
TEST(BodyTubeDto, TheDiametersAndLengthsAreInMillimetres)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMotorOverhang(0.005);
    const std::string text = bodyTubeTextOf(tube);
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.0125 * 2000);
    EXPECT_EQ(rktElementText(text, "OD"), "25.0");
    EXPECT_EQ(rktElementNumber(text, "ID"), tube.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 23.0, 0.0001);
    EXPECT_EQ(rktElementNumber(text, "MotorDia"), (tube.getMotorMountDiameter() / 2) * 2000);
    EXPECT_NEAR(rktElementNumber(text, "MotorDia"), 23.0, 0.0001);
    EXPECT_EQ(rktElementNumber(text, "EngineOverhang"), 0.005 * 1000);
    EXPECT_EQ(rktElementText(text, "EngineOverhang"), "5.0");
    EXPECT_EQ(rktElementText(text, "IsInsideTube"), "0");
    EXPECT_EQ(rktElementText(text, "Len"), "300.0");
}

// A motor mount is written as one and registers its serial number with the context, under its
// id (BodyTubeDTO.java:111, 115-117).
TEST(BodyTubeDto, AMotorMountRegistersItsSerialNumber)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMotorMount(true);
    RockSimExportContext context;
    const TestPartDto    before(context);
    const BodyTubeDto    part(tube, context);
    EXPECT_EQ(rktElementText(rktTextOf(part), "IsMotorMount"), "1");
    EXPECT_EQ(part.getSerialNumber(), 2);
    EXPECT_EQ(context.getMotorMountSerialNumbers(tube.getId()), std::vector<int>{2});
}

TEST(BodyTubeDto, ATubeThatIsNoMotorMountRegistersNothing)
{
    BodyTube             tube(0.3, 0.0125, 0.001);
    RockSimExportContext context;
    const BodyTubeDto    part(tube, context);
    EXPECT_EQ(rktElementText(rktTextOf(part), "IsMotorMount"), "0");
    EXPECT_EQ(context.getMotorMountSerialNumbers(tube.getId()), std::vector<int>{});
}

// A number of the design that is not finite is written as JAXB writes it.
TEST(BodyTubeDto, AnInfiniteOverhangIsWrittenAsJaxbWritesIt)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setMotorOverhang(std::numeric_limits<double>::infinity());
    EXPECT_EQ(rktElementText(bodyTubeTextOf(tube), "EngineOverhang"), "INF");
    tube.setMotorOverhang(-std::numeric_limits<double>::infinity());
    EXPECT_EQ(rktElementText(bodyTubeTextOf(tube), "EngineOverhang"), "-INF");
}

/// What the export makes of a new @p C on a body tube: the name of the element attached to the
/// tube, with the usage code of a ring and the type code of a mass object ("Ring 2",
/// "MassObject 1"), "-" when nothing is attached, and after it " warned" when the context holds
/// a warning.
template <class C>
[[nodiscard]] std::string partOfATubeWithANew()
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.addChild(std::make_unique<C>()).setName("Child");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    const std::string    part = QtRocket::Test::rktPartNamed(text, "Child");
    std::string          kind = "-";
    if (!part.empty())
    {
        const std::size_t from = part.find('<');
        kind                   = part.substr(from + 1, part.find('>') - from - 1);
        EXPECT_EQ(context.lastSerialNumber(), 2);
    }
    if (kind == "Ring")
    {
        kind += " " + rktElementText(part, "UsageCode").value_or("?");
    }
    if (kind == "MassObject")
    {
        kind += " " + rktElementText(part, "TypeCode").value_or("?");
    }
    if (!context.warnings().empty())
    {
        kind += " warned";
    }
    return kind;
}

// Each kind Java attaches to a body tube makes its part, by the first of Java's tests it meets
// (BodyTubeDTO.java:121-163): an inner tube a body tube, the rings by their usage codes, a
// streamer and a parachute their own elements before the MassObject they are, a mass component
// and a shock cord a MassObject, a freeform fin set a CustomFinSet before the FinSet it is.
TEST(BodyTubeDto, EachKindOfChildMakesItsPart)
{
    EXPECT_EQ(partOfATubeWithANew<InnerTube>(), "BodyTube");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::EngineBlock>(), "Ring 2");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::TubeCoupler>(), "Ring 4");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::CenteringRing>(), "Ring 0");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::Bulkhead>(), "Ring 1");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::LaunchLug>(), "LaunchLug");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::Streamer>(), "Streamer");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::Parachute>(), "Parachute");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::MassComponent>(), "MassObject 0");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::ShockCord>(), "MassObject 1");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::FreeformFinSet>(), "CustomFinSet");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::TrapezoidFinSet>(), "FinSet");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::EllipticalFinSet>(), "FinSet");
    EXPECT_EQ(partOfATubeWithANew<QtRocket::TubeFinSet>(), "TubeFinSet");
}

// A pod set and a parallel stage are attached as one pod for each of their instances
// (BodyTubeDTO.java:155-162), where their set is among the tube's children: the pods of a set of
// two are named by the split, a booster is a pod that can be detached. The set must be in a
// rocket to be split, so the tube is a design's.
TEST(BodyTubeDto, APodSetAndAParallelStageAreAttachedAsAPodForEachInstance)
{
    const std::unique_ptr<QtRocket::OpenRocketDocument> document =
        QtRocket::Test::rktDocumentOfATube();
    BodyTube& tube = QtRocket::Test::rktTubeOf(*document);
    tube.addChild(std::make_unique<QtRocket::LaunchLug>()).setName("Lug");
    tube.addChild(std::make_unique<QtRocket::ParallelStage>()).setName("Boosters");
    tube.addChild(std::make_unique<QtRocket::PodSet>()).setName("Pods");
    tube.addChild(std::make_unique<QtRocket::Bulkhead>()).setName("Bulkhead");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Tube", "Lug", "Boosters #1", "Boosters #2", "Pods #1",
                                        "Pods #2", "Bulkhead"}));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6", "7"}));
    // The tube's own parts: the pods' AttachedParts are empty elements.
    EXPECT_EQ(rktFieldNames(QtRocket::Test::rktElementsNamed(text, "AttachedParts").front()),
              (std::vector<std::string>{"LaunchLug", "ExternalPod", "ExternalPod", "ExternalPod",
                                        "ExternalPod", "Ring"}));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "Detachable"),
              (std::vector<std::string>{"1", "1", "0", "0"}));
    EXPECT_TRUE(context.warnings().empty());
}

// The children are attached in their order, whatever their kinds, and the serial numbers run in
// that order.
TEST(BodyTubeDto, TheChildrenAreAttachedInTheirOrder)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.setName("Tube");
    tube.addChild(std::make_unique<QtRocket::TubeFinSet>()).setName("a");
    tube.addChild(std::make_unique<QtRocket::MassComponent>()).setName("b");
    tube.addChild(std::make_unique<InnerTube>()).setName("c");
    tube.addChild(std::make_unique<QtRocket::LaunchLug>()).setName("d");
    tube.addChild(std::make_unique<QtRocket::TrapezoidFinSet>()).setName("e");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Tube", "a", "b", "c", "d", "e"}));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6"}));
    EXPECT_EQ(
        rktFieldNames(QtRocket::Test::rktElementsNamed(text, "AttachedParts").front()),
        (std::vector<std::string>{"TubeFinSet", "MassObject", "BodyTube", "LaunchLug", "FinSet"}));
}

// ============================================================================== what Java leaves
// out

// The warning's text.
TEST(BodyTubeDto, TheWarningOfAComponentLeftOutNamesIt)
{
    EXPECT_EQ(RockSimExportContext::componentLeftOut("Button"),
              "The component 'Button' was left out of the RockSim file: the format has no place "
              "for it there.");
}

// Java has no branch for a rail button, and leaves it out without a word: here it makes no part
// either, it takes no serial number, and the export says so.
TEST(BodyTubeDto, ARailButtonMakesNoPartAndTheExportSaysSo)
{
    EXPECT_EQ(partOfATubeWithANew<QtRocket::RailButton>(), "- warned");

    BodyTube tube(0.3, 0.0125, 0.001);
    tube.addChild(std::make_unique<QtRocket::LaunchLug>()).setName("Lug");
    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    tube.addChild(std::make_unique<QtRocket::Bulkhead>()).setName("Bulkhead");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body Tube", "Lug", "Bulkhead"}));
    EXPECT_EQ(context.lastSerialNumber(), 3);
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::componentLeftOut("Button")});
}

// A tube without a rail button gives no warning, and two rail buttons of one name give one: a
// WarningSet keeps one of equal texts.
TEST(BodyTubeDto, ATubeWithoutARailButtonGivesNoWarningAndTwoOfOneNameGiveOne)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.addChild(std::make_unique<QtRocket::LaunchLug>());
    RockSimExportContext without;
    const BodyTubeDto    plain(tube, without);
    EXPECT_EQ(QtRocket::Test::warningTexts(without.warnings()), std::vector<std::string>{});

    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Another");
    RockSimExportContext with;
    const BodyTubeDto    part(tube, with);
    EXPECT_EQ(QtRocket::Test::warningTexts(with.warnings()),
              (std::vector<std::string>{RockSimExportContext::componentLeftOut("Button"),
                                        RockSimExportContext::componentLeftOut("Another")}));
    EXPECT_EQ(with.lastSerialNumber(), 2);
}

// ============================================================================== an override that
// covers the subcomponents

/// Gives @p component a mass override, which covers its subcomponents when @p covering.
void overrideTheMassOf(QtRocket::RocketComponent& component, bool covering)
{
    component.setOverrideMass(0.05);
    component.setMassOverridden(true);
    component.setSubcomponentsOverriddenMass(covering);
}

// A child whose override covers what it holds: the file has the child's and its subcomponents'
// own masses, and the export says so, once for the child. A child that holds nothing, or whose
// override is its own, gives no warning.
TEST(BodyTubeDto, AChildWhoseOverrideCoversItsSubcomponentsGivesTheWarning)
{
    BodyTube   tube(0.3, 0.0125, 0.001);
    InnerTube& covering = tube.addChild(std::make_unique<InnerTube>());
    covering.setName("Covering");
    covering.addChild(std::make_unique<QtRocket::EngineBlock>());
    overrideTheMassOf(covering, true);
    InnerTube& own = tube.addChild(std::make_unique<InnerTube>());
    own.setName("Own");
    own.addChild(std::make_unique<QtRocket::EngineBlock>());
    overrideTheMassOf(own, false);
    QtRocket::MassComponent& childless = tube.addChild(std::make_unique<QtRocket::MassComponent>());
    childless.setName("Childless");
    overrideTheMassOf(childless, true);
    RockSimExportContext context;
    const BodyTubeDto    part(tube, context);
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Covering")});
    EXPECT_EQ(context.lastSerialNumber(), 6);
}

// addAttachedPart() appends: the parts are written in the order they were attached, inside
// AttachedParts, the last of the tube's fields.
TEST(BodyTubeDto, AddAttachedPartAppendsAPart)
{
    BodyTube             tube(0.3, 0.0125, 0.001);
    RockSimExportContext context;
    BodyTubeDto          part(tube, context);
    part.addAttachedPart(std::make_unique<TestPartDto>(context));
    part.addAttachedPart(std::make_unique<TestPartDto>(context));
    const std::string text = rktTextOf(part);
    EXPECT_EQ(QtRocket::Test::rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3"}));
    EXPECT_TRUE(text.contains("    <IsInsideTube>0</IsInsideTube>\n    <AttachedParts>\n"));
    EXPECT_TRUE(text.ends_with("        </Part>\n    </AttachedParts>\n</BodyTube>"));
}

// The constructor for the subclass of an inner tube (BodyTubeDTO.java:92-94) makes the base part
// alone: the tube's own fields keep Java's defaults, nothing is attached and no motor mount is
// registered, all of which is the subclass's to do.
TEST(BodyTubeDto, TheConstructorForAnInnerTubeMakesTheBasePartAlone)
{
    BodyTube   tube(0.3, 0.0125, 0.001);
    InnerTube& inner = tube.addChild(std::make_unique<InnerTube>());
    inner.setName("Motor mount");
    inner.setLength(0.07);
    inner.setMotorMount(true);
    inner.addChild(std::make_unique<QtRocket::EngineBlock>());
    RockSimExportContext context;
    const InnerTubePart  part(inner, context);
    const std::string    text = rktTextOf(part);
    EXPECT_EQ(rktElementText(text, "Name"), "Motor mount");
    EXPECT_EQ(rktElementNumber(text, "Len"), 0.07 * 1000);
    EXPECT_EQ(rktElementText(text, "Color"), "rgb(170,0,100)");
    EXPECT_EQ(rktElementText(text, "OD"), "0.0");
    EXPECT_EQ(rktElementText(text, "ID"), "0.0");
    EXPECT_EQ(rktElementText(text, "IsMotorMount"), "0");
    EXPECT_EQ(rktElementText(text, "MotorDia"), "0.0");
    EXPECT_EQ(rktElementText(text, "EngineOverhang"), "0.0");
    EXPECT_EQ(rktElementText(text, "IsInsideTube"), "0");
    EXPECT_TRUE(text.ends_with("    <AttachedParts/>\n</BodyTube>"));
    EXPECT_EQ(context.getMotorMountSerialNumbers(inner.getId()), std::vector<int>{});
}

}  // namespace
