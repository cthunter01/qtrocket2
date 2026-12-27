#include "QtRocket/file/rocksim/export/LaunchLugDto.h"

// The launch lug of the RockSim export, rule by rule (OpenRocket's LaunchLugDTO.java:36-41), with
// QtRocket's warning for a lug of several instances, the defect LaunchLugDto.h names.
// OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <memory>
#include <numbers>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::LaunchLug;
using QtRocket::LaunchLugDto;
using QtRocket::OpenRocketDocument;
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

/// The text of the launch lug element of @p lug, made with a context of its own.
[[nodiscard]] std::string lugTextOf(const LaunchLug& lug)
{
    RockSimExportContext context;
    return rktTextOf(LaunchLugDto(lug, context));
}

// JAXB's order: the base part's fields, then OD and ID, in the element <LaunchLug>.
TEST(LaunchLugDto, ALaunchLugWritesItsFieldsAfterTheBaseParts)
{
    const LaunchLug   lug;
    const std::string text = lugTextOf(lug);
    EXPECT_TRUE(text.starts_with("<LaunchLug>\n"));
    EXPECT_TRUE(text.ends_with("\n</LaunchLug>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 22U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID"}));
}

// OD and ID are the outer and inner diameters, in mm (LaunchLugDTO.java:38-39).
TEST(LaunchLugDto, TheDiametersAreInMillimetres)
{
    LaunchLug lug;
    lug.setOuterRadius(0.004);
    lug.setThickness(0.0005);
    lug.setLength(0.05);
    const std::string text = lugTextOf(lug);
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.004 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), lug.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 7.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "Len"), "50.0");
}

// RadialAngle is the lug's angle around the tube, in radians (LaunchLugDTO.java:40): pi for a
// new lug.
TEST(LaunchLugDto, TheRadialAngleIsTheLugsAngle)
{
    LaunchLug lug;
    EXPECT_EQ(rktElementNumber(lugTextOf(lug), "RadialAngle"), std::numbers::pi);
    lug.setAngleOffset(0.75);
    EXPECT_EQ(rktElementText(lugTextOf(lug), "RadialAngle"), "0.75");
    EXPECT_EQ(rktElementText(lugTextOf(lug), "RadialLoc"), "0.0");
}

// The base part's fields of a lug, an external component: its place along the tube, its material
// and its finish.
TEST(LaunchLugDto, TheBasePartHoldsTheLugsPlaceAndMaterial)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    lug = rktAddNamed<LaunchLug>(tube, "Lug");
    lug.setLength(0.04);
    lug.setAxialMethod(QtRocket::AxialMethod::BOTTOM);
    lug.setAxialOffset(-0.01);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Lug");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<LaunchLug>\n"));
    EXPECT_EQ(rktElementText(text, "LocationMode"), "2");
    // From the bottom RockSim counts the other way.
    EXPECT_EQ(rktElementText(text, "Xb"), "10.0");
    EXPECT_EQ(rktElementText(text, "Material"), lug.getMaterial().getName());
    EXPECT_EQ(rktElementNumber(text, "Density"), lug.getMaterial().getDensity());
    EXPECT_EQ(rktElementText(text, "SerialNo"), "2");
    EXPECT_EQ(warningTexts(context.warnings()), std::vector<std::string>{});
}

// ============================================================================== the instances

// The warning's text.
TEST(LaunchLugDto, TheWarningNamesTheLugAndItsInstances)
{
    EXPECT_EQ(RockSimExportContext::launchLugInstances("Lugs", 3),
              "The launch lug 'Lugs' has 3 instances; the RockSim file holds one.");
}

// A lug of several instances is written as one lug, as Java writes it, the first of the row; the
// export says so. A lug of one instance gives no warning.
TEST(LaunchLugDto, ALugOfSeveralInstancesIsWrittenAsOneWithAWarning)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    single = rktAddNamed<LaunchLug>(tube, "Single");
    single.setAxialMethod(QtRocket::AxialMethod::TOP);
    single.setAxialOffset(0.02);
    auto& row = rktAddNamed<LaunchLug>(tube, "Row");
    row.setAxialMethod(QtRocket::AxialMethod::TOP);
    row.setAxialOffset(0.02);
    row.setInstanceCount(3);
    row.setInstanceSeparation(0.08);
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body Tube", "Single", "Row"}));
    EXPECT_EQ(context.lastSerialNumber(), 3);
    // The one lug is the first of the row: the place and the length of a single lug.
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Row"), "Xb"), "20.0");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Row"), "Len"),
              rktElementText(rktPartNamed(text, "Single"), "Len"));
    EXPECT_EQ(warningTexts(context.warnings()),
              std::vector<std::string>{RockSimExportContext::launchLugInstances("Row", 3)});
}

// The warning is an export's: RockSimSaver gives it, and none for a design whose lugs are single.
TEST(LaunchLugDto, TheExportOfADesignGivesTheWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto&           lug    = rktAddNamed<LaunchLug>(QtRocket::Test::rktTubeOf(*document), "Guide");
    const RktExport single = rktExportOf(*document);
    ASSERT_EQ(single.error, "");
    EXPECT_EQ(single.warnings, std::vector<std::string>{});

    lug.setInstanceCount(2);
    const RktExport two = rktExportOf(*document);
    ASSERT_EQ(two.error, "");
    EXPECT_EQ(two.warnings,
              std::vector<std::string>{
                  "The launch lug 'Guide' has 2 instances; the RockSim file holds one."});
    // One lug either way.
    EXPECT_EQ(QtRocket::Test::rktElementsNamed(two.text, "LaunchLug").size(), 1U);
    EXPECT_EQ(QtRocket::Test::rktElementsNamed(single.text, "LaunchLug").size(), 1U);
}

}  // namespace
