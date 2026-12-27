#include "QtRocket/file/rocksim/export/InnerBodyTubeDto.h"

// The inner tube of the RockSim export, rule by rule (OpenRocket's InnerBodyTubeDTO.java:59-141):
// a body tube inside a tube, and a cluster as one tube for each of its members. With the cluster
// half of the port of RockSimDocumentDTOTest.testInstancedComponentsExportPreservesMiddleOffsets()
// (PodSetDtoTests.cpp has the test whole); the other expectations are the Java source's.

#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <pugixml.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "QtRocket/rocket/CenteringRing.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/rocket/position/RadiusMethod.h"
#include "QtRocket/util/Coordinate.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::ClusterConfiguration;
using QtRocket::InnerTube;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::warningTexts;

/// A body tube named "Body", 300 mm long and 50 mm wide, to hold inner tubes.
[[nodiscard]] std::unique_ptr<BodyTube> bodyToHoldTubes()
{
    auto body = std::make_unique<BodyTube>(0.3, 0.025, 0.001);
    body->setName("Body");
    return body;
}

/// The text of the body tube element of @p body, made with @p context.
[[nodiscard]] std::string bodyTextOf(BodyTube& body, RockSimExportContext& context)
{
    return rktTextOf(BodyTubeDto(body, context));
}

// ============================================================================== a single tube

// An inner tube is RockSim's body tube inside a tube: the body tube's seven fields after the
// base part's, with IsInsideTube 1 (InnerBodyTubeDTO.java:61-67).
TEST(InnerBodyTubeDto, AnInnerTubeIsABodyTubeInsideATube)
{
    const std::unique_ptr<BodyTube> body = bodyToHoldTubes();
    auto&                           tube = rktAddNamed<InnerTube>(*body, "Inner");
    tube.setOuterRadius(0.012);
    tube.setThickness(0.001);
    tube.setLength(0.08);
    tube.setMotorOverhang(0.004);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Inner");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<BodyTube>\n"));
    const std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 27U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "IsMotorMount", "MotorDia", "EngineOverhang",
                                        "IsInsideTube", "AttachedParts"}));
    EXPECT_EQ(rktElementText(text, "IsInsideTube"), "1");
    EXPECT_EQ(rktElementText(text, "IsMotorMount"), "0");
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.012 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), tube.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 22.0, 0.0001);
    // The motor mount diameter is the inner diameter.
    EXPECT_EQ(rktElementNumber(text, "MotorDia"), (tube.getMotorMountDiameter() / 2) * 2000);
    EXPECT_NEAR(rktElementNumber(text, "MotorDia"), 22.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "EngineOverhang"), "4.0");
    EXPECT_EQ(rktElementText(text, "Len"), "80.0");
    EXPECT_EQ(rktElementText(text, "SerialNo"), "2");
    EXPECT_TRUE(text.contains("<AttachedParts/>"));
}

// RadialAngle is the tube's radial direction, in radians, and RadialLoc its radial position, in
// mm (InnerBodyTubeDTO.java:68-69).
TEST(InnerBodyTubeDto, TheRadialPlaceIsTheTubes)
{
    const std::unique_ptr<BodyTube> body = bodyToHoldTubes();
    auto&                           tube = rktAddNamed<InnerTube>(*body, "Inner");
    tube.setRadialPosition(0.007);
    tube.setRadialDirection(0.25);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Inner");
    EXPECT_EQ(rktElementText(text, "RadialLoc"), "7.0");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.25");
}

// A tube that is a motor mount says so and registers its serial number with the context, under
// its id; one that is none registers nothing (InnerBodyTubeDTO.java:108-110).
TEST(InnerBodyTubeDto, AMotorMountRegistersItsSerialNumber)
{
    const std::unique_ptr<BodyTube> body  = bodyToHoldTubes();
    auto&                           mount = rktAddNamed<InnerTube>(*body, "Mount");
    mount.setMotorMount(true);
    rktAddNamed<QtRocket::EngineBlock>(mount, "Block");
    const auto&          plain = rktAddNamed<InnerTube>(*body, "Plain");
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Mount"), "IsMotorMount"), "1");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Plain"), "IsMotorMount"), "0");
    EXPECT_EQ(context.getMotorMountSerialNumbers(mount.getId()), std::vector<int>{2});
    EXPECT_EQ(context.getMotorMountSerialNumbers(plain.getId()), std::vector<int>{});
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "2", "3", "4"}));
}

/// What the part named @p name of @p xml is: its element's name, with the usage code of a ring
/// and the type code of a mass object ("Ring 4", "MassObject 1", "BodyTube").
[[nodiscard]] std::string kindOfTheTubesPartNamed(const std::string& xml, const std::string& name)
{
    const std::string part = rktPartNamed(xml, name);
    if (part.empty())
    {
        return "(no part)";
    }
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

// The children of a single tube are attached to it, each kind an inner tube admits as its part
// (InnerBodyTubeDTO.java:81-107): an inner tube a BodyTube inside this one, the rings by their
// usage codes, a streamer and a parachute their own elements (tested before the MassObject they
// are), a mass component and a shock cord a MassObject.
TEST(InnerBodyTubeDto, TheChildrenOfASingleTubeAreAttachedToIt)
{
    const std::unique_ptr<BodyTube> body  = bodyToHoldTubes();
    auto&                           inner = rktAddNamed<InnerTube>(*body, "Inner");
    rktAddNamed<QtRocket::MassComponent>(inner, "a mass");
    rktAddNamed<QtRocket::Parachute>(inner, "a parachute");
    rktAddNamed<QtRocket::Streamer>(inner, "a streamer");
    rktAddNamed<QtRocket::Bulkhead>(inner, "a bulkhead");
    rktAddNamed<QtRocket::CenteringRing>(inner, "a ring");
    rktAddNamed<QtRocket::EngineBlock>(inner, "a block");
    rktAddNamed<InnerTube>(inner, "a tube");
    rktAddNamed<QtRocket::ShockCord>(inner, "a cord");
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Inner");
    ASSERT_NE(text, "");
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Inner", "a mass", "a parachute", "a streamer",
                                        "a bulkhead", "a ring", "a block", "a tube", "a cord"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"2", "3", "4", "5", "6", "7", "8", "9", "10"}));
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a mass"), "MassObject 0");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a parachute"), "Parachute");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a streamer"), "Streamer");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a bulkhead"), "Ring 1");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a ring"), "Ring 0");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a block"), "Ring 2");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a tube"), "BodyTube");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "a tube"), "IsInsideTube"), "1");
    EXPECT_EQ(kindOfTheTubesPartNamed(text, "a cord"), "MassObject 1");
    EXPECT_EQ(warningTexts(context.warnings()), std::vector<std::string>{});
    // The recovery devices are registered with the context, by their ids.
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(inner.getChild(1).getId()),
              std::vector<int>{4});
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(inner.getChild(2).getId()),
              std::vector<int>{5});
}

// A tube coupler in an inner tube: its ring and, after it, its children's parts are attached to
// the inner tube, placed absolutely.
TEST(InnerBodyTubeDto, ACouplerInAnInnerTubeIsMovedOutIntoTheTube)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           inner   = rktAddNamed<InnerTube>(*body, "Inner");
    auto&                           coupler = rktAddNamed<QtRocket::TubeCoupler>(inner, "Coupler");
    rktAddNamed<QtRocket::MassComponent>(coupler, "Moved");
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Inner");
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Inner", "Coupler", "Moved"}));
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Moved"), "LocationMode"), "1");
    EXPECT_FALSE(rktPartNamed(text, "Coupler").contains("AttachedParts"));
}

// Xb of a tube placed by its middle in its parent: the distance of its front from the parent's
// (BasePartDTO.java:117-121).
TEST(InnerBodyTubeDto, ASingleTubePlacedByItsMiddleIsWrittenFromTheParentsFront)
{
    const std::unique_ptr<BodyTube> body = bodyToHoldTubes();
    auto&                           tube = rktAddNamed<InnerTube>(*body, "Inner");
    tube.setLength(0.1);
    tube.setAxialMethod(AxialMethod::MIDDLE);
    tube.setAxialOffset(0.02);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Inner");
    // 20 + (300 - 100) / 2.
    EXPECT_NEAR(rktElementNumber(text, "Xb"), 120.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
}

// ============================================================================== a cluster

/// What the export wrote of a tube: its name and its Xb.
struct ExportedTube
{
    std::string name;
    double      xb{0.0};
};

/// The tubes inside the body tube named @p bodyName of the top stage of the export @p text whose
/// names start with @p prefix, in their order: Java's loop over the unmarshalled parts of
/// findBodyTubeByName()'s tube (IsInsideTube 1 and the name), read with pugixml.
[[nodiscard]] std::vector<ExportedTube> insideTubesOf(const std::string& text,
                                                      std::string_view   bodyName,
                                                      std::string_view   prefix)
{
    std::vector<ExportedTube> tubes;
    pugi::xml_document        xml;
    if (!xml.load_string(text.c_str()))
    {
        ADD_FAILURE() << "the export is no XML";
        return tubes;
    }
    const pugi::xml_node stage = xml.child("RockSimDocument")
                                     .child("DesignInformation")
                                     .child("RocketDesign")
                                     .child("Stage3Parts");
    for (const pugi::xml_node body : stage.children("BodyTube"))
    {
        if (std::string_view{body.child_value("Name")} != bodyName)
        {
            continue;
        }
        for (const pugi::xml_node part : body.child("AttachedParts").children("BodyTube"))
        {
            const std::string_view name = part.child_value("Name");
            if (part.child("IsInsideTube").text().as_int() == 1 && name.starts_with(prefix))
            {
                tubes.push_back(
                    {.name = std::string{name}, .xb = part.child("Xb").text().as_double()});
            }
        }
    }
    return tubes;
}

// The cluster half of the port of
// RockSimDocumentDTOTest.testInstancedComponentsExportPreservesMiddleOffsets(): verifies that
// instanced components (clustered inner tubes) export MIDDLE axial offsets without losing
// position data. (Java unmarshals the text with JAXB; here pugixml reads it.)
TEST(InnerBodyTubeDto, TestInstancedComponentsExportPreservesMiddleOffsetsOfACluster)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    QtRocket::AxialStage* const stage = document->getRocket().getStage(0);
    ASSERT_NE(stage, nullptr);

    // Base body tube that will host instanced components.
    auto& bodyTube = rktAddNamed<BodyTube>(*stage, "Main Body");
    bodyTube.setLength(1.0);

    // Clustered inner tube: export splits into detached instances.
    auto& innerTube = rktAddNamed<InnerTube>(bodyTube, "Cluster Tube");
    innerTube.setLength(0.2);
    innerTube.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    innerTube.setAxialMethod(AxialMethod::MIDDLE);
    innerTube.setAxialOffset(0.05);

    const double expectedInnerTubeXb = innerTube.getPosition().x * 1000;
    // 50 + (1000 - 200) / 2.
    EXPECT_NEAR(expectedInnerTubeXb, 450.0, 0.0001);

    const RktExport result = rktExportOf(*document);
    ASSERT_EQ(result.error, "") << "Exported RockSim XML should not be null.";

    const std::vector<ExportedTube> clusteredInnerTubes =
        insideTubesOf(result.text, "Main Body", "Cluster Tube");
    ASSERT_EQ(2U, clusteredInnerTubes.size()) << "Clustered inner tube instances missing.";
    EXPECT_NEAR(expectedInnerTubeXb, clusteredInnerTubes[0].xb, 0.0001)
        << "Clustered inner tube Xb mismatch.";
    EXPECT_NEAR(expectedInnerTubeXb, clusteredInnerTubes[1].xb, 0.0001)
        << "Clustered inner tube Xb mismatch.";
    EXPECT_EQ(clusteredInnerTubes[0].name, "Cluster Tube #1");
    EXPECT_EQ(clusteredInnerTubes[1].name, "Cluster Tube #2");
}

// A cluster is written as one tube for each of its members, named "<name> #<n>" in the order of
// the cluster's places, in the parent's list where the cluster is. The part made for the cluster
// itself takes a serial number and is dropped: no part has that number or the cluster's name.
TEST(InnerBodyTubeDto, AClusterIsWrittenAsItsTubesAndItsOwnPartIsDropped)
{
    const std::unique_ptr<BodyTube> body = bodyToHoldTubes();
    rktAddNamed<QtRocket::Bulkhead>(*body, "Before");
    auto& cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[2]);
    ASSERT_EQ(cluster.getInstanceCount(), 3);
    rktAddNamed<QtRocket::Bulkhead>(*body, "After");
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body", "Before", "Cluster #1", "Cluster #2", "Cluster #3",
                                        "After"}));
    // The cluster's own part took 3.
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "4", "5", "6", "7"}));
    EXPECT_EQ(context.lastSerialNumber(), 7);
    EXPECT_EQ(rktElementTexts(text, "IsInsideTube"),
              (std::vector<std::string>{"0", "1", "1", "1"}));
}

// Each tube of a cluster is a single tube at its member's place: the cluster's diameters and
// length, and the radial place of the member (two tubes side by side: half the cluster's
// separation from the axis, on opposite sides).
TEST(InnerBodyTubeDto, TheTubesOfAClusterAreAtTheMembersPlaces)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setOuterRadius(0.01);
    cluster.setThickness(0.001);
    cluster.setLength(0.09);
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    cluster.setAxialMethod(AxialMethod::TOP);
    cluster.setAxialOffset(0.03);
    const double         halfSeparation = cluster.getClusterSeparation() / 2 * 1000;
    RockSimExportContext context;
    const std::string    text   = bodyTextOf(*body, context);
    const std::string    first  = rktPartNamed(text, "Cluster #1");
    const std::string    second = rktPartNamed(text, "Cluster #2");
    ASSERT_NE(first, "");
    ASSERT_NE(second, "");
    EXPECT_NEAR(halfSeparation, 10.0, 0.0001);
    EXPECT_NEAR(rktElementNumber(first, "RadialLoc"), halfSeparation, 0.0001);
    EXPECT_NEAR(rktElementNumber(second, "RadialLoc"), halfSeparation, 0.0001);
    // One tube is at the angle 0 and the other across the axis, at pi (or -pi).
    const double firstAngle  = std::abs(rktElementNumber(first, "RadialAngle"));
    const double secondAngle = std::abs(rktElementNumber(second, "RadialAngle"));
    EXPECT_NEAR(firstAngle + secondAngle, std::numbers::pi, 0.0001);
    EXPECT_NEAR(firstAngle * secondAngle, 0.0, 0.0001);
    EXPECT_EQ(rktElementText(first, "OD"), rktElementText(second, "OD"));
    EXPECT_EQ(rktElementNumber(first, "OD"), 0.01 * 2000);
    EXPECT_EQ(rktElementText(first, "Len"), "90.0");
    EXPECT_EQ(rktElementText(second, "Len"), "90.0");
    EXPECT_EQ(rktElementText(first, "Xb"), "30.0");
    EXPECT_EQ(rktElementText(second, "Xb"), "30.0");
    EXPECT_EQ(rktElementText(first, "LocationMode"), "0");
}

// A cluster of motor mounts: each of its tubes registers its serial number under the cluster's
// id, in their order; the cluster's own part, which is dropped, registers nothing.
TEST(InnerBodyTubeDto, TheTubesOfAClusterOfMountsAreRegisteredUnderTheClustersId)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[2]);
    cluster.setMotorMount(true);
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "3", "4", "5"}));
    EXPECT_EQ(context.getMotorMountSerialNumbers(cluster.getId()), (std::vector<int>{3, 4, 5}));
    EXPECT_EQ(rktElementTexts(text, "IsMotorMount"),
              (std::vector<std::string>{"0", "1", "1", "1"}));
}

// The children of a cluster are exported once for each of its tubes, attached to that tube; a
// recovery device among them registers one serial number per tube under its own id.
TEST(InnerBodyTubeDto, TheChildrenOfAClusterAreExportedOncePerTube)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    rktAddNamed<QtRocket::EngineBlock>(cluster, "Block");
    const auto&          parachute = rktAddNamed<QtRocket::Parachute>(cluster, "Parachute");
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body", "Cluster #1", "Block", "Parachute", "Cluster #2",
                                        "Block", "Parachute"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "3", "4", "5", "6", "7", "8"}));
    EXPECT_TRUE(rktPartNamed(text, "Cluster #1").contains("<Name>Block</Name>"));
    EXPECT_TRUE(rktPartNamed(text, "Cluster #2").contains("<Name>Parachute</Name>"));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(parachute.getId()), (std::vector<int>{5, 8}));
}

// A cluster in an inner tube is split into that tube's parts.
TEST(InnerBodyTubeDto, AClusterInAnInnerTubeIsSplitIntoThatTube)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           outer   = rktAddNamed<InnerTube>(*body, "Outer");
    auto&                           cluster = rktAddNamed<InnerTube>(outer, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(bodyTextOf(*body, context), "Outer");
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Outer", "Cluster #1", "Cluster #2"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"2", "4", "5"}));
}

// OpenRocket bug 258 (fixed): a cluster off the rocket's axis, here in the tube of a booster 60 mm
// from it. The places of the cluster's tubes are written from the axis of the tube they are in, as
// the file's reader takes them, 6 mm to either side of it. OpenRocket writes their places from the
// rocket's axis, 54 and 66 mm at the booster's angle: the booster's distance is counted twice. A
// single tube there is where it is, on the booster's axis.
TEST(InnerBodyTubeDto, AClusterInABoosterIsWrittenAtItsPlacesFromTheBoostersAxis)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto&                                     booster =
        rktAddNamed<QtRocket::ParallelStage>(QtRocket::Test::rktTubeOf(*document), "Booster");
    booster.setInstanceCount(1);
    booster.setAngleOffset(0.5);
    booster.setRadiusMethod(QtRocket::RadiusMethod::FREE);
    booster.setRadiusOffset(0.06);
    BodyTube& boosterTube = booster.addChild(std::make_unique<BodyTube>(0.2, 0.02, 0.001));
    auto&     cluster     = rktAddNamed<InnerTube>(boosterTube, "Cluster");
    cluster.setOuterRadius(0.006);
    const RktExport single = rktExportOf(*document);
    ASSERT_EQ(single.error, "");
    EXPECT_EQ(rktElementText(rktPartNamed(single.text, "Cluster"), "RadialLoc"), "0.0");

    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    const std::string pod = rktPartNamed(exported.text, "Booster");
    EXPECT_NEAR(rktElementNumber(pod, "RadialLoc"), 60.0, 0.0001);
    const std::string first  = rktPartNamed(exported.text, "Cluster #1");
    const std::string second = rktPartNamed(exported.text, "Cluster #2");
    EXPECT_NEAR(rktElementNumber(first, "RadialLoc"), 6.0, 0.0001);
    EXPECT_NEAR(rktElementNumber(second, "RadialLoc"), 6.0, 0.0001);
    EXPECT_NEAR(rktElementNumber(first, "RadialAngle"), std::numbers::pi, 0.0001);
    EXPECT_NEAR(rktElementNumber(second, "RadialAngle"), 0.0, 0.0001);
}

// OpenRocket bug 258 (fixed), without a pod: a cluster, itself off its tube's axis, turned and
// spread, in an inner tube 10 mm off the axis of the body tube. Its tubes are written at their
// places from the inner tube's axis; OpenRocket adds the inner tube's 10 mm to them.
TEST(InnerBodyTubeDto, AClusterInATubeOffTheAxisIsWrittenAtItsPlacesFromThatTubesAxis)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& outer = rktAddNamed<InnerTube>(QtRocket::Test::rktTubeOf(*document), "Outer");
    outer.setOuterRadius(0.012);
    outer.setRadialPosition(0.01);
    outer.setRadialDirection(0.8);
    auto& cluster = rktAddNamed<InnerTube>(outer, "Cluster");
    cluster.setOuterRadius(0.003);
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[1]);
    cluster.setClusterRotation(0.4);
    cluster.setClusterScale(1.5);
    cluster.setRadialPosition(0.002);
    cluster.setRadialDirection(1.1);

    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    // Each tube is 1.5 * 3 mm from the cluster's middle, which is 2 mm from the outer tube's axis;
    // the line of the two is turned by the cluster's direction less its rotation.
    const QtRocket::Coordinate middle{0.0, 2.0 * std::cos(1.1), 2.0 * std::sin(1.1)};
    const QtRocket::Coordinate arm{0.0, 4.5 * std::cos(1.1 - 0.4), 4.5 * std::sin(1.1 - 0.4)};
    const std::vector<QtRocket::Coordinate> places{middle.sub(arm), middle.add(arm)};
    for (std::size_t i = 0; i < places.size(); ++i)
    {
        const std::string tube  = rktPartNamed(exported.text, "Cluster #" + std::to_string(i + 1));
        const double      loc   = rktElementNumber(tube, "RadialLoc");
        const double      angle = rktElementNumber(tube, "RadialAngle");
        EXPECT_NEAR(loc * std::cos(angle), places[i].y, 0.0001) << i;
        EXPECT_NEAR(loc * std::sin(angle), places[i].z, 0.0001) << i;
    }
}

// ============================================================================== the warnings

// A cluster whose override covers its subcomponents gives the warning once, by the cluster's
// name: the tubes it is written as are not components of the design, and what they hold has the
// names of the cluster's children.
TEST(InnerBodyTubeDto, AClusterWithACoveringOverrideGivesOneWarning)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[2]);
    rktAddNamed<QtRocket::EngineBlock>(cluster, "Block");
    cluster.setOverrideMass(0.05);
    cluster.setMassOverridden(true);
    cluster.setSubcomponentsOverriddenMass(true);
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "Name").size(), 7U);
    EXPECT_EQ(warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Cluster")});
}

// A covering override of a component inside a cluster is met once for each tube of the cluster
// and gives one warning: a WarningSet keeps one of equal texts.
TEST(InnerBodyTubeDto, ACoveringOverrideInsideAClusterGivesOneWarning)
{
    const std::unique_ptr<BodyTube> body    = bodyToHoldTubes();
    auto&                           cluster = rktAddNamed<InnerTube>(*body, "Cluster");
    cluster.setClusterConfiguration(ClusterConfiguration::configurations()[2]);
    auto& inside = rktAddNamed<InnerTube>(cluster, "Inside");
    rktAddNamed<QtRocket::EngineBlock>(inside, "Block");
    inside.setOverrideCGX(0.01);
    inside.setCGOverridden(true);
    inside.setSubcomponentsOverriddenCG(true);
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "Name").size(), 10U);
    EXPECT_EQ(warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Inside")});
}

// A single tube whose override covers what it holds gives the warning; one whose override is its
// own, or which holds nothing, gives none.
TEST(InnerBodyTubeDto, ASingleTubeWithACoveringOverrideGivesTheWarning)
{
    const std::unique_ptr<BodyTube> body     = bodyToHoldTubes();
    auto&                           covering = rktAddNamed<InnerTube>(*body, "Covering");
    rktAddNamed<QtRocket::EngineBlock>(covering, "Block");
    covering.setOverrideMass(0.05);
    covering.setMassOverridden(true);
    covering.setSubcomponentsOverriddenMass(true);
    auto& own = rktAddNamed<InnerTube>(*body, "Own");
    rktAddNamed<QtRocket::EngineBlock>(own, "Block");
    own.setOverrideMass(0.05);
    own.setMassOverridden(true);
    auto& childless = rktAddNamed<InnerTube>(*body, "Childless");
    childless.setOverrideMass(0.05);
    childless.setMassOverridden(true);
    childless.setSubcomponentsOverriddenMass(true);
    RockSimExportContext context;
    const std::string    text = bodyTextOf(*body, context);
    EXPECT_EQ(rktElementTexts(text, "Name").size(), 6U);
    EXPECT_EQ(warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Covering")});
}

}  // namespace
