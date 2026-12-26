#include "QtRocket/file/rocksim/export/EngineBlockDto.h"

// The engine block of the RockSim export (OpenRocket's EngineBlockDTO.java:13-30): a ring with
// the usage code of an engine block. OpenRocket's JUnit tests pin none of this: the expectations
// are the Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EngineBlock.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::EngineBlock;
using QtRocket::EngineBlockDto;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the ring element of @p block, made with a context of its own.
[[nodiscard]] std::string engineBlockTextOf(const EngineBlock& block)
{
    RockSimExportContext context;
    return rktTextOf(EngineBlockDto(block, context));
}

// An engine block is RockSim's ring with the usage code 2 (EngineBlockDTO.java:26-29): the
// ring's four fields after the base part's.
TEST(EngineBlockDto, AnEngineBlockIsARingWithTheUsageCode2)
{
    EngineBlock block;
    block.setName("Block");
    const std::string text = engineBlockTextOf(block);
    EXPECT_TRUE(text.starts_with("<Ring>\n"));
    EXPECT_TRUE(text.ends_with("\n</Ring>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    ASSERT_EQ(fields.size(), 24U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"OD", "ID", "UsageCode", "AutoSize"}));
    EXPECT_EQ(rktElementText(text, "Name"), "Block");
    EXPECT_EQ(rktElementText(text, "UsageCode"), "2");
    EXPECT_EQ(rktElementText(text, "AutoSize"), "0");
}

// OD is the outer diameter and ID the outer less the wall on both sides, in mm.
TEST(EngineBlockDto, TheDiametersAreTheBlocks)
{
    EngineBlock block;
    block.setOuterRadiusAutomatic(false);
    block.setOuterRadius(0.012);
    block.setThickness(0.003);
    block.setLength(0.006);
    const std::string text = engineBlockTextOf(block);
    EXPECT_EQ(rktElementNumber(text, "OD"), 0.012 * 2000);
    EXPECT_EQ(rktElementNumber(text, "ID"), block.getInnerRadius() * 2000);
    EXPECT_NEAR(rktElementNumber(text, "ID"), 18.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "Len"), "6.0");
}

// In a body tube: the block of an automatic radius is written with the tube's inner diameter,
// and it is attached as a Ring.
TEST(EngineBlockDto, AnEngineBlockInATubeTakesTheTubesInnerDiameter)
{
    BodyTube     tube(0.3, 0.025, 0.001);
    EngineBlock& block = tube.addChild(std::make_unique<EngineBlock>());
    block.setName("Block");
    block.setThickness(0.004);
    RockSimExportContext context;
    const std::string    ring = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Block");
    ASSERT_NE(ring, "");
    EXPECT_TRUE(ring.contains("<Ring>\n"));
    EXPECT_NEAR(rktElementNumber(ring, "OD"), 48.0, 0.0001);
    EXPECT_NEAR(rktElementNumber(ring, "ID"), 40.0, 0.0001);
    EXPECT_EQ(rktElementText(ring, "UsageCode"), "2");
    EXPECT_EQ(rktElementText(ring, "SerialNo"), "2");
}

}  // namespace
