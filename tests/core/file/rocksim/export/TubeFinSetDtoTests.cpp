#include "QtRocket/file/rocksim/export/TubeFinSetDto.h"

// The tube fin set of the RockSim export, rule by rule (OpenRocket's TubeFinSetDTO.java:40-46 and
// :98-101). OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/TubeFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::RockSimExportContext;
using QtRocket::TubeFinSet;
using QtRocket::TubeFinSetDto;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the tube fin set element of @p fins, made with a context of its own.
[[nodiscard]] std::string tubeFinSetTextOf(const TubeFinSet& fins)
{
    RockSimExportContext context;
    return rktTextOf(TubeFinSetDto(fins, context));
}

// JAXB's order: the base part's fields, then OD, ID, TubeCount and MaxTubesAllowed, in the
// element <TubeFinSet>.
TEST(TubeFinSetDto, ATubeFinSetWritesItsFieldsAfterTheBaseParts)
{
    const TubeFinSet  fins;
    const std::string text = tubeFinSetTextOf(fins);
    EXPECT_TRUE(text.starts_with("<TubeFinSet>\n"));
    EXPECT_TRUE(text.ends_with("\n</TubeFinSet>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 24U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "TubeCount", "MaxTubesAllowed"}));
}

// TubeFinSetDTO.java:42-45: the diameters of one tube in mm, the base rotation as the base
// part's RadialAngle, and the number of tubes, which is the largest number allowed too
// (setTubeCount(), :98-101).
TEST(TubeFinSetDto, TheFieldsAreTheTubeFinSets)
{
    TubeFinSet fins;
    fins.setOuterRadiusAutomatic(false);
    fins.setOuterRadius(0.012);
    fins.setThickness(0.001);
    fins.setLength(0.08);
    fins.setFinCount(5);
    fins.setBaseRotation(0.25);
    const std::string text = tubeFinSetTextOf(fins);
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.012 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), fins.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 22.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "TubeCount"), "5");
    EXPECT_EQ(rktElementText(text, "MaxTubesAllowed"), "5");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.25");
    EXPECT_EQ(rktElementText(text, "Len"), "80.0");
}

// In a body tube: the set is attached as <TubeFinSet>, the last kind of BodyTubeDTO's chain but
// the pods and boosters (BodyTubeDTO.java:153-154), with the base part of an external component.
TEST(TubeFinSetDto, ATubeFinSetOfATubeIsAttached)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    fins = rktAddNamed<TubeFinSet>(tube, "Tube fins");
    fins.setFinCount(6);
    fins.setAxialMethod(QtRocket::AxialMethod::TOP);
    fins.setAxialOffset(0.2);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Tube fins");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<TubeFinSet>\n"));
    EXPECT_EQ(rktElementText(text, "TubeCount"), "6");
    EXPECT_EQ(rktElementText(text, "MaxTubesAllowed"), "6");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
    EXPECT_EQ(rktElementText(text, "Xb"), "200.0");
    EXPECT_EQ(rktElementText(text, "Material"), fins.getMaterial().getName());
    EXPECT_EQ(rktElementNumber(text, "OD"), fins.getOuterRadius() * 2000);
    EXPECT_EQ(rktElementText(text, "SerialNo"), "2");
}

}  // namespace
