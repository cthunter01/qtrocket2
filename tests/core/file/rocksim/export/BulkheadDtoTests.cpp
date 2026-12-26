#include "QtRocket/file/rocksim/export/BulkheadDto.h"

// The bulkhead of the RockSim export (OpenRocket's BulkheadDTO.java:14-33): a ring with the
// usage code of a bulkhead. OpenRocket's JUnit tests pin none of this: the expectations are the
// Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Bulkhead.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::Bulkhead;
using QtRocket::BulkheadDto;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the ring element of @p bulkhead, made with a context of its own.
[[nodiscard]] std::string bulkheadTextOf(const Bulkhead& bulkhead)
{
    RockSimExportContext context;
    return rktTextOf(BulkheadDto(bulkhead, context));
}

// A bulkhead is RockSim's ring with the usage code 1 (BulkheadDTO.java:29-32): the ring's four
// fields after the base part's.
TEST(BulkheadDto, ABulkheadIsARingWithTheUsageCode1)
{
    Bulkhead bulkhead;
    bulkhead.setName("Bulkhead");
    bulkhead.setOuterRadiusAutomatic(false);
    bulkhead.setOuterRadius(0.02);
    const std::string text = bulkheadTextOf(bulkhead);
    EXPECT_TRUE(text.starts_with("<Ring>\n"));
    EXPECT_TRUE(text.ends_with("\n</Ring>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 24U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "UsageCode", "AutoSize"}));
    EXPECT_EQ(rktElementText(text, "Name"), "Bulkhead");
    EXPECT_EQ(rktElementText(text, "UsageCode"), "1");
    EXPECT_EQ(rktElementText(text, "AutoSize"), "0");
}

// OD is the outer diameter in mm; a bulkhead has no hole, so ID is 0.0.
TEST(BulkheadDto, TheDiametersAreTheBulkheads)
{
    Bulkhead bulkhead;
    bulkhead.setOuterRadiusAutomatic(false);
    bulkhead.setOuterRadius(0.02);
    bulkhead.setLength(0.005);
    const std::string text = bulkheadTextOf(bulkhead);
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.02 * 2000);
    EXPECT_EQ(rktElementText(text, "ID"), "0.0");
    EXPECT_EQ(rktElementText(text, "Len"), "5.0");
}

// In a body tube: the bulkhead of an automatic radius is written with the tube's inner diameter,
// and it is attached as a Ring.
TEST(BulkheadDto, ABulkheadInATubeTakesTheTubesInnerDiameter)
{
    BodyTube tube(0.3, 0.025, 0.001);
    tube.addChild(std::make_unique<Bulkhead>()).setName("Bulkhead");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    const std::string    ring = rktPartNamed(text, "Bulkhead");
    ASSERT_NE(ring, "");
    EXPECT_TRUE(ring.contains("<Ring>\n"));
    EXPECT_NEAR(rktElementNumber(ring, "OD"), 48.0, 0.0001);
    EXPECT_EQ(rktElementText(ring, "UsageCode"), "1");
    EXPECT_EQ(rktElementText(ring, "SerialNo"), "2");
    EXPECT_EQ(context.lastSerialNumber(), 2);
}

}  // namespace
