#include "QtRocket/file/rocksim/export/TubeCouplerDto.h"

// The tube coupler of the RockSim export, rule by rule (OpenRocket's TubeCouplerDTO.java:60-91):
// a ring with the usage code of a tube coupler, whose children are moved out of it, into the
// coupler's parent. With the port of RockSimDocumentDTOTest.testTubeCouplerChildrenExport(); the
// other expectations are the Java source's.

#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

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
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/ShockCord.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/TubeCoupler.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;
using QtRocket::TubeCoupler;
using QtRocket::TubeCouplerDto;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementsNamed;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktPartNames;
using QtRocket::Test::rktTextOf;

// ============================================================================== the ring

// A tube coupler is RockSim's ring with the usage code 4 (TubeCouplerDTO.java:61-62): the ring's
// four fields after the base part's, and nothing attached to it.
TEST(TubeCouplerDto, ATubeCouplerIsARingWithTheUsageCode4)
{
    TubeCoupler coupler;
    coupler.setName("Coupler");
    coupler.setOuterRadiusAutomatic(false);
    coupler.setOuterRadius(0.024);
    coupler.setThickness(0.002);
    coupler.addChild(std::make_unique<QtRocket::MassComponent>());
    RockSimExportContext context;
    const std::string    text = rktTextOf(TubeCouplerDto(coupler, context));
    EXPECT_TRUE(text.starts_with("<Ring>\n"));
    EXPECT_TRUE(text.ends_with("\n</Ring>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 24U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "UsageCode", "AutoSize"}));
    EXPECT_EQ(rktElementText(text, "UsageCode"), "4");
    EXPECT_EQ(rktElementText(text, "AutoSize"), "0");
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.024 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), coupler.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 44.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "Len"), "60.0");
    // The constructor makes the ring alone: the child's part is attachTo()'s.
    EXPECT_EQ(context.lastSerialNumber(), 1);
}

// ============================================================================== OpenRocket's test

/// Port of RockSimDocumentDTOTest.makeTubeCouplerRocket().
[[nodiscard]] std::unique_ptr<OpenRocketDocument> makeTubeCouplerRocket()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    AxialStage* const                   stage    = document->getRocket().getStage(0);
    if (stage == nullptr)
    {
        ADD_FAILURE() << "a new rocket has no stage";
        return document;
    }

    // Stage children
    rktAddNamed<QtRocket::NoseCone>(*stage, "Nose Cone");
    auto& tube = rktAddNamed<BodyTube>(*stage, "Body Tube");

    // Body tube children
    auto& coupler  = rktAddNamed<TubeCoupler>(tube, "Tube coupler 1");
    auto& coupler3 = rktAddNamed<TubeCoupler>(tube, "Tube Coupler 3");

    // Tube coupler 1 children
    rktAddNamed<QtRocket::InnerTube>(coupler, "Inner Tube");
    rktAddNamed<TubeCoupler>(coupler, "Tube Coupler 2");
    rktAddNamed<QtRocket::CenteringRing>(coupler, "Centering Ring");
    rktAddNamed<QtRocket::Bulkhead>(coupler, "Bulkhead");
    rktAddNamed<QtRocket::EngineBlock>(coupler, "Engine Block");
    rktAddNamed<QtRocket::Parachute>(coupler, "Parachute 1");
    rktAddNamed<QtRocket::Streamer>(coupler, "Streamer");
    rktAddNamed<QtRocket::ShockCord>(coupler, "Shock Cord");
    rktAddNamed<QtRocket::MassComponent>(coupler, "Mass Component");

    // Tube coupler 3 children
    rktAddNamed<QtRocket::Parachute>(coupler3, "Parachute 2");

    return document;
}

/// The names of @p components, in their order.
[[nodiscard]] std::vector<std::string> namesOf(
    const std::vector<const RocketComponent*>& components)
{
    std::vector<std::string> names;
    names.reserve(components.size());
    for (const RocketComponent* const component : components)
    {
        names.push_back(component->getName());
    }
    return names;
}

// Port of RockSimDocumentDTOTest.testTubeCouplerChildrenExport(): tests exporting a design where
// a tube coupler has children, which is not supported by RockSim, so the children need to be
// moved outside the tube coupler. (Java writes the text to a temporary file and loads that; the
// import here reads the same bytes from memory.)
TEST(TubeCouplerDto, TestTubeCouplerChildrenExport)
{
    const std::unique_ptr<OpenRocketDocument> originalDocument = makeTubeCouplerRocket();
    const Rocket&                             originalRocket   = originalDocument->getRocket();

    // Convert to RockSim XML
    const RktExport result = rktExportOf(*originalDocument);
    ASSERT_EQ(result.error, "");

    // Read the file
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(result.text);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const Rocket& importedRocket = imported->loaded.document->getRocket();

    // Test children counts
    const std::vector<const RocketComponent*> originalChildren = originalRocket.getAllChildren();
    const std::vector<const RocketComponent*> importedChildren = importedRocket.getAllChildren();
    ASSERT_EQ(originalChildren.size(), importedChildren.size())
        << " Number of total children doesn't match";
    ASSERT_EQ(1U, importedRocket.getChildCount()) << " Number of rocket children doesn't match";
    const auto* const stage = dynamic_cast<const AxialStage*>(&importedRocket.getChild(0));
    ASSERT_NE(stage, nullptr);
    ASSERT_EQ(2U, stage->getChildCount()) << " Number of stage children doesn't match";
    const auto* const tube = dynamic_cast<const BodyTube*>(&stage->getChild(1));
    ASSERT_NE(tube, nullptr);
    EXPECT_EQ(12U, tube->getChildCount()) << " Number of body tube children doesn't match";

    // Test component names (Java's loop from the index 1: the stage's name is not compared).
    std::vector<std::string> originalNames = namesOf(originalChildren);
    std::vector<std::string> importedNames = namesOf(importedChildren);
    originalNames.erase(originalNames.begin());
    importedNames.erase(importedNames.begin());
    EXPECT_EQ(originalNames, importedNames);
    EXPECT_EQ(originalNames.size(), 14U);
}

// ============================================================================== the children

// The coupler's ring is attached to the coupler's parent first, then its children's parts, in
// their order, and after them what follows the coupler in its parent: the serial numbers run in
// that order, the ring holds no part, and each moved child is placed absolutely, RockSim's
// location mode 1.
TEST(TubeCouplerDto, TheCouplerComesFirstAndItsChildrenFollowItInTheParentsList)
{
    BodyTube tube(0.3, 0.025, 0.001);
    tube.setName("Tube");
    rktAddNamed<QtRocket::Bulkhead>(tube, "Before");
    auto& coupler = rktAddNamed<TubeCoupler>(tube, "Coupler");
    rktAddNamed<QtRocket::MassComponent>(coupler, "First child");
    rktAddNamed<QtRocket::Bulkhead>(coupler, "Second child");
    rktAddNamed<QtRocket::Bulkhead>(tube, "After");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));

    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Tube", "Before", "Coupler", "First child", "Second child",
                                        "After"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6"}));
    EXPECT_EQ(context.lastSerialNumber(), 6);
    // All five are parts of the tube itself: nothing is attached to the ring of the coupler.
    EXPECT_FALSE(rktPartNamed(text, "Coupler").contains("AttachedParts"));
    EXPECT_EQ(rktFieldNames(rktPartNamed(text, "Coupler")).size(), 24U);
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Coupler"), "UsageCode"), "4");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "First child"), "LocationMode"), "1");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Second child"), "LocationMode"), "1");
    // The coupler itself and its siblings keep their own modes: a ring's default, the bottom.
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Coupler"), "LocationMode"), "2");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "After"), "LocationMode"), "2");
}

/// rktDocumentOfATube()'s design with the tube coupler "Coupler" in its tube, 60 mm long and
/// 100 mm from the tube's front.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfACoupler()
{
    std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& coupler = rktAddNamed<TubeCoupler>(QtRocket::Test::rktTubeOf(*document), "Coupler");
    coupler.setAxialMethod(AxialMethod::TOP);
    coupler.setAxialOffset(0.1);
    return document;
}

/// The coupler of documentOfACoupler()'s design.
[[nodiscard]] TubeCoupler& couplerOf(OpenRocketDocument& document)
{
    return dynamic_cast<TubeCoupler&>(QtRocket::Test::rktTubeOf(document).getChild(0));
}

// A moved child's Xb is its distance from the tip of the nose, whatever its own axial method
// was: the nose's 100 mm, the coupler's 100 mm in the tube and the child's place in the coupler.
TEST(TubeCouplerDto, AMovedChildIsPlacedFromTheTipOfTheNose)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfACoupler();
    TubeCoupler&                              coupler  = couplerOf(*document);
    auto& fromTheTop = rktAddNamed<QtRocket::MassComponent>(coupler, "From the top");
    fromTheTop.setAxialMethod(AxialMethod::TOP);
    fromTheTop.setAxialOffset(0.01);
    auto& fromTheBottom = rktAddNamed<QtRocket::Bulkhead>(coupler, "From the bottom");
    fromTheBottom.setLength(0.002);
    fromTheBottom.setAxialMethod(AxialMethod::BOTTOM);
    fromTheBottom.setAxialOffset(-0.005);
    auto& inTheMiddle = rktAddNamed<QtRocket::Parachute>(coupler, "In the middle");
    inTheMiddle.setLength(0.02);
    inTheMiddle.setAxialMethod(AxialMethod::MIDDLE);
    inTheMiddle.setAxialOffset(0.0);

    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const std::string top    = rktPartNamed(exported.text, "From the top");
    const std::string bottom = rktPartNamed(exported.text, "From the bottom");
    const std::string middle = rktPartNamed(exported.text, "In the middle");
    // 100 + 100 + 10.
    EXPECT_NEAR(rktElementNumber(top, "Xb"), 210.0, 0.0001);
    // 100 + 100 + (60 - 2 - 5).
    EXPECT_NEAR(rktElementNumber(bottom, "Xb"), 253.0, 0.0001);
    // 100 + 100 + (60 - 20) / 2.
    EXPECT_NEAR(rktElementNumber(middle, "Xb"), 220.0, 0.0001);
    EXPECT_EQ(rktElementText(top, "LocationMode"), "1");
    EXPECT_EQ(rktElementText(bottom, "LocationMode"), "1");
    EXPECT_EQ(rktElementText(middle, "LocationMode"), "1");
    // The coupler itself stays where it is in its tube.
    EXPECT_NEAR(rktElementNumber(rktPartNamed(exported.text, "Coupler"), "Xb"), 100.0, 0.0001);
    EXPECT_EQ(rktElementText(rktPartNamed(exported.text, "Coupler"), "LocationMode"), "0");
}

/// The number Xb of the mass "Mass" in the export of rktDocumentOfATube()'s design with an inner
/// tube 30 mm behind the tube's front, of the cluster configuration @p cluster (0 is a single
/// tube, 1 two side by side), a tube coupler 50 mm behind the inner tube's front in it and the
/// mass 10 mm behind the coupler's. The mass must have the location mode 1, from the tip of the
/// nose.
[[nodiscard]] double xbOfAMassInACouplerInTubes(std::size_t cluster)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& inner = rktAddNamed<QtRocket::InnerTube>(QtRocket::Test::rktTubeOf(*document), "Inner");
    inner.setLength(0.2);
    inner.setOuterRadius(0.01);
    inner.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[cluster]);
    inner.setAxialMethod(AxialMethod::TOP);
    inner.setAxialOffset(0.03);
    auto& coupler = rktAddNamed<TubeCoupler>(inner, "Coupler");
    coupler.setLength(0.1);
    coupler.setAxialMethod(AxialMethod::TOP);
    coupler.setAxialOffset(0.05);
    auto& mass = rktAddNamed<QtRocket::MassComponent>(coupler, "Mass");
    mass.setAxialMethod(AxialMethod::TOP);
    mass.setAxialOffset(0.01);

    const RktExport exported = rktExportOf(*document);
    EXPECT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    const std::string text = rktPartNamed(exported.text, "Mass");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "1");
    return rktElementNumber(text, "Xb");
}

// OpenRocket bug 259 (fixed): a coupler in an inner tube. Its child's place is from the tip of the
// nose, 100 + 30 + 50 + 10 mm, in a single tube and in a cluster, whose tubes are exported from
// copies that stand in no tree. There OpenRocket writes the place from the tube's front,
// 50 + 10 mm, though the file says from the tip of the nose.
TEST(TubeCouplerDto, AChildOfACouplerInAClusterIsPlacedFromTheTipOfTheNose)
{
    EXPECT_NEAR(xbOfAMassInACouplerInTubes(0), 190.0, 0.0001);
    EXPECT_NEAR(xbOfAMassInACouplerInTubes(1), 190.0, 0.0001);
}

/// The places Xb of the parts named @p name of the export @p xml that are of the element
/// @p element, in their order; NaN for one without the location mode 1, from the tip of the nose.
[[nodiscard]] std::vector<double> absolutePlacesOf(std::string_view xml, std::string_view element,
                                                   std::string_view name)
{
    std::vector<double> places;
    for (const std::string& part : rktElementsNamed(xml, element))
    {
        if (rktElementText(part, "Name") == name)
        {
            places.push_back(rktElementText(part, "LocationMode") == "1"
                                 ? rktElementNumber(part, "Xb")
                                 : std::numeric_limits<double>::quiet_NaN());
        }
    }
    return places;
}

// OpenRocket bug 259 (fixed), however the parts are placed: in a clustered tube placed from its
// parent's end, a coupler with a mass in its middle, a coupler in it with a mass at its end, and
// a cluster in that one whose own coupler holds a mass, and beside the first coupler a single tube
// whose coupler holds a mass. Every tube of a cluster has the same places, from the tip of the
// nose.
TEST(TubeCouplerDto, ThePartsOfNestedCouplersInAClusterArePlacedFromTheTipOfTheNose)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    const auto placed = [](RocketComponent& component, AxialMethod method, double offset) {
        component.setAxialMethod(method);
        component.setAxialOffset(offset);
    };
    BodyTube& tube  = QtRocket::Test::rktTubeOf(*document);
    auto&     outer = rktAddNamed<QtRocket::InnerTube>(tube, "Outer");
    outer.setLength(0.2);
    outer.setOuterRadius(0.01);
    outer.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    placed(outer, AxialMethod::BOTTOM, -0.01);
    auto& coupler = rktAddNamed<TubeCoupler>(outer, "Coupler");
    coupler.setLength(0.1);
    placed(coupler, AxialMethod::BOTTOM, -0.02);
    auto& middle = rktAddNamed<QtRocket::MassComponent>(coupler, "Middle");
    middle.setLength(0.01);
    placed(middle, AxialMethod::MIDDLE, 0.003);
    auto& inside = rktAddNamed<TubeCoupler>(coupler, "Inside");
    inside.setLength(0.06);
    placed(inside, AxialMethod::TOP, 0.03);
    auto& end = rktAddNamed<QtRocket::MassComponent>(inside, "End");
    end.setLength(0.01);
    placed(end, AxialMethod::BOTTOM, -0.001);
    auto& nested = rktAddNamed<QtRocket::InnerTube>(inside, "Nested");
    nested.setLength(0.05);
    nested.setOuterRadius(0.003);
    nested.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    placed(nested, AxialMethod::TOP, 0.004);
    auto& nestedCoupler = rktAddNamed<TubeCoupler>(nested, "Nested coupler");
    nestedCoupler.setLength(0.03);
    placed(nestedCoupler, AxialMethod::TOP, 0.005);
    auto& deepest = rktAddNamed<QtRocket::MassComponent>(nestedCoupler, "Deepest");
    placed(deepest, AxialMethod::TOP, 0.006);
    auto& sleeve = rktAddNamed<QtRocket::InnerTube>(outer, "Sleeve");
    sleeve.setLength(0.05);
    sleeve.setOuterRadius(0.003);
    placed(sleeve, AxialMethod::TOP, 0.007);
    auto& sleeveCoupler = rktAddNamed<TubeCoupler>(sleeve, "Sleeve coupler");
    sleeveCoupler.setLength(0.03);
    placed(sleeveCoupler, AxialMethod::TOP, 0.008);
    auto& sleeved = rktAddNamed<QtRocket::MassComponent>(sleeveCoupler, "Sleeved");
    placed(sleeved, AxialMethod::TOP, 0.009);
    const auto fromTheTip = [](const RocketComponent& component) {
        return component.getComponentLocations().front().x * 1000.0;
    };
    const double middleX  = fromTheTip(middle);
    const double insideX  = fromTheTip(inside);
    const double endX     = fromTheTip(end);
    const double nestedX  = fromTheTip(nested);
    const double deepestX = fromTheTip(deepest);
    const double sleevedX = fromTheTip(sleeved);

    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const auto expectEach = [&exported](std::string_view element, std::string_view name,
                                        std::size_t count, double place) {
        const std::vector<double> places = absolutePlacesOf(exported.text, element, name);
        EXPECT_EQ(places.size(), count) << name;
        for (const double written : places)
        {
            EXPECT_NEAR(written, place, 0.0001) << name;
        }
    };
    expectEach("MassObject", "Middle", 2, middleX);
    expectEach("Ring", "Inside", 2, insideX);
    expectEach("MassObject", "End", 2, endX);
    expectEach("BodyTube", "Nested #1", 2, nestedX);
    expectEach("BodyTube", "Nested #2", 2, nestedX);
    expectEach("MassObject", "Deepest", 4, deepestX);
    expectEach("MassObject", "Sleeved", 2, sleevedX);
}

/// What the part named @p name of @p xml is: its element's name, with the usage code of a ring
/// and the type code of a mass object ("Ring 4", "MassObject 1", "BodyTube").
[[nodiscard]] std::string kindOfThePartNamed(const std::string& xml, const std::string& name)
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

// Each kind a tube coupler admits makes its part (TubeCouplerDTO.java:67-89): an inner tube a
// BodyTube inside a tube, the rings by their usage codes, a parachute and a streamer their own
// elements (tested before the MassObject they are), a mass component and a shock cord a
// MassObject.
TEST(TubeCouplerDto, EachKindOfChildMakesItsPart)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    coupler = rktAddNamed<TubeCoupler>(tube, "Coupler");
    rktAddNamed<QtRocket::MassComponent>(coupler, "a mass");
    rktAddNamed<QtRocket::Streamer>(coupler, "a streamer");
    rktAddNamed<QtRocket::Parachute>(coupler, "a parachute");
    rktAddNamed<QtRocket::Bulkhead>(coupler, "a bulkhead");
    rktAddNamed<QtRocket::CenteringRing>(coupler, "a ring");
    rktAddNamed<TubeCoupler>(coupler, "a coupler");
    rktAddNamed<QtRocket::EngineBlock>(coupler, "a block");
    rktAddNamed<QtRocket::InnerTube>(coupler, "a tube");
    rktAddNamed<QtRocket::ShockCord>(coupler, "a cord");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(kindOfThePartNamed(text, "a mass"), "MassObject 0");
    EXPECT_EQ(kindOfThePartNamed(text, "a streamer"), "Streamer");
    EXPECT_EQ(kindOfThePartNamed(text, "a parachute"), "Parachute");
    EXPECT_EQ(kindOfThePartNamed(text, "a bulkhead"), "Ring 1");
    EXPECT_EQ(kindOfThePartNamed(text, "a ring"), "Ring 0");
    EXPECT_EQ(kindOfThePartNamed(text, "a coupler"), "Ring 4");
    EXPECT_EQ(kindOfThePartNamed(text, "a block"), "Ring 2");
    EXPECT_EQ(kindOfThePartNamed(text, "a tube"), "BodyTube");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "a tube"), "IsInsideTube"), "1");
    EXPECT_EQ(kindOfThePartNamed(text, "a cord"), "MassObject 1");
    EXPECT_EQ(context.lastSerialNumber(), 11);
    EXPECT_EQ(QtRocket::Test::warningTexts(context.warnings()), std::vector<std::string>{});
    // The recovery devices are registered with the context, by their own ids.
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(coupler.getChild(1).getId()),
              std::vector<int>{4});
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(coupler.getChild(2).getId()),
              std::vector<int>{5});
}

// A coupler in a coupler is moved out the same way: its ring follows its place among the outer
// coupler's children, its own children follow it, and all of them are parts of the outer
// coupler's parent, placed absolutely.
TEST(TubeCouplerDto, ACouplerInACouplerIsMovedOutWithItsChildren)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    outer = rktAddNamed<TubeCoupler>(tube, "Outer");
    rktAddNamed<QtRocket::Bulkhead>(outer, "Outer first");
    auto& inner = rktAddNamed<TubeCoupler>(outer, "Inner");
    rktAddNamed<QtRocket::MassComponent>(inner, "Inner child");
    rktAddNamed<QtRocket::Bulkhead>(outer, "Outer last");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body Tube", "Outer", "Outer first", "Inner", "Inner child",
                                        "Outer last"}));
    EXPECT_EQ(rktElementTexts(text, "LocationMode"),
              (std::vector<std::string>{"0", "2", "1", "1", "1", "1"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "5", "6"}));
    EXPECT_FALSE(rktPartNamed(text, "Inner").contains("AttachedParts"));
}

// An inner tube in a coupler is moved out as a part of its own, with what it holds attached to
// it; a cluster in a coupler is split into the coupler's parent.
TEST(TubeCouplerDto, AnInnerTubeInACouplerKeepsItsChildrenAndAClusterIsSplit)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    coupler = rktAddNamed<TubeCoupler>(tube, "Coupler");
    auto&    single  = rktAddNamed<QtRocket::InnerTube>(coupler, "Single");
    rktAddNamed<QtRocket::EngineBlock>(single, "Block");
    auto& cluster = rktAddNamed<QtRocket::InnerTube>(coupler, "Cluster");
    cluster.setClusterConfiguration(QtRocket::ClusterConfiguration::configurations()[1]);
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body Tube", "Coupler", "Single", "Block", "Cluster #1",
                                        "Cluster #2"}));
    // The serial number 5 is the cluster's own part's, which is in no file.
    EXPECT_EQ(rktElementTexts(text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4", "6", "7"}));
    EXPECT_TRUE(rktPartNamed(text, "Single").contains("<Name>Block</Name>"));
    EXPECT_FALSE(rktPartNamed(text, "Coupler").contains("<Name>Single</Name>"));
}

// ============================================================================== the document

/// The axial methods and offsets of the children of @p parent, in their order.
[[nodiscard]] std::vector<std::pair<AxialMethod, double>> placesOfTheChildrenOf(
    const RocketComponent& parent)
{
    std::vector<std::pair<AxialMethod, double>> places;
    for (const RocketComponent* const child : parent.getChildren())
    {
        places.emplace_back(child->getAxialMethod(), child->getAxialOffset());
    }
    return places;
}

// The export places a coupler's children absolutely on its own copy of the rocket: the
// document's keep their axial methods and offsets, and a second export gives the same text.
TEST(TubeCouplerDto, TheDocumentsComponentsKeepTheirPlaces)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfACoupler();
    TubeCoupler&                              coupler  = couplerOf(*document);
    rktAddNamed<QtRocket::MassComponent>(coupler, "Mass").setAxialOffset(0.01);
    rktAddNamed<QtRocket::Bulkhead>(coupler, "Bulkhead").setAxialOffset(-0.005);
    auto& parachute = rktAddNamed<QtRocket::Parachute>(coupler, "Parachute");
    parachute.setAxialMethod(AxialMethod::MIDDLE);
    const std::vector<std::pair<AxialMethod, double>> before = placesOfTheChildrenOf(coupler);
    ASSERT_EQ(before.size(), 3U);
    EXPECT_TRUE(before[0].first == AxialMethod::TOP);
    EXPECT_TRUE(before[1].first == AxialMethod::BOTTOM);
    EXPECT_TRUE(before[2].first == AxialMethod::MIDDLE);
    const QtRocket::ModId modId = document->getRocket().getModId();

    const RktExport first = rktExportOf(*document);
    ASSERT_EQ(first.error, "");
    EXPECT_EQ(rktElementTexts(first.text, "LocationMode"),
              (std::vector<std::string>{"0", "0", "0", "1", "1", "1"}));
    EXPECT_TRUE(placesOfTheChildrenOf(coupler) == before);
    EXPECT_TRUE(document->getRocket().getModId() == modId);
    EXPECT_EQ(rktExportOf(*document).text, first.text);
    EXPECT_EQ(rktPartNames(first.text), (std::vector<std::string>{"Nose", "Tube", "Coupler", "Mass",
                                                                  "Bulkhead", "Parachute"}));
}

}  // namespace
