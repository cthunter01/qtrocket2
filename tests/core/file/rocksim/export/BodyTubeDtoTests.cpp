#include "QtRocket/file/rocksim/export/BodyTubeDto.h"

// The body tube of the RockSim export, rule by rule (OpenRocket's BodyTubeDTO.java:92-166).
// OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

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
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/TubeFinSet.h"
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

/// The Java class the export reports as not ported yet for a body tube with a new @p C on it, or
/// "" when it reports none.
template <class C>
[[nodiscard]] std::string unportedOfATubeWithANew()
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.addChild(std::make_unique<C>());
    RockSimExportContext context;
    const BodyTubeDto    part(tube, context);
    // Nothing is attached for a kind that is not ported.
    EXPECT_TRUE(rktTextOf(part).contains("    <AttachedParts/>\n"));
    EXPECT_EQ(context.lastSerialNumber(), 1);
    return context.firstUnported().value_or("");
}

// Not ported yet: each kind Java attaches to a body tube (BodyTubeDTO.java:121-163) is reported
// by its Java class: a mass component and a shock cord as the MassObject they are, a trapezoidal
// and an elliptical fin set as the FinSet they are.
TEST(BodyTubeDto, AnAttachedPartOfAKindThatIsNotPortedYetIsReported)
{
    EXPECT_EQ(unportedOfATubeWithANew<InnerTube>(), "InnerTube");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::EngineBlock>(), "EngineBlock");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::TubeCoupler>(), "TubeCoupler");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::CenteringRing>(), "CenteringRing");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::Bulkhead>(), "Bulkhead");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::LaunchLug>(), "LaunchLug");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::Streamer>(), "Streamer");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::Parachute>(), "Parachute");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::MassComponent>(), "MassObject");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::ShockCord>(), "MassObject");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::FreeformFinSet>(), "FreeformFinSet");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::TrapezoidFinSet>(), "FinSet");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::EllipticalFinSet>(), "FinSet");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::TubeFinSet>(), "TubeFinSet");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::PodSet>(), "PodSet");
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::ParallelStage>(), "ParallelStage");
}

// Java has no branch for a rail button: it makes no part, and it is not a kind that waits to be
// ported.
TEST(BodyTubeDto, ARailButtonMakesNoPartAsInJava)
{
    EXPECT_EQ(unportedOfATubeWithANew<QtRocket::RailButton>(), "");
}

// The kind of the first child in the tube's order is the one reported.
TEST(BodyTubeDto, TheFirstKindThatIsNotPortedIsTheOneReported)
{
    BodyTube tube(0.3, 0.0125, 0.001);
    tube.addChild(std::make_unique<QtRocket::RailButton>());
    tube.addChild(std::make_unique<QtRocket::LaunchLug>());
    tube.addChild(std::make_unique<QtRocket::Parachute>());
    RockSimExportContext context;
    const BodyTubeDto    part(tube, context);
    EXPECT_EQ(context.firstUnported(), "LaunchLug");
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
    EXPECT_EQ(context.firstUnported(), std::nullopt);
}

}  // namespace
