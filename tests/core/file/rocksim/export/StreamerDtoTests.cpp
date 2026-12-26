#include "QtRocket/file/rocksim/export/StreamerDto.h"

// The streamer of the RockSim export, rule by rule (OpenRocket's StreamerDTO.java:45-52), with
// QtRocket's fix of the defect StreamerDto.h names: Len is the strip's length. OpenRocket's JUnit
// tests pin none of this: the expectations are the Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/Streamer.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "QtRocket/util/Error.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::Material;
using QtRocket::OpenRocketDocument;
using QtRocket::RockSimExportContext;
using QtRocket::Streamer;
using QtRocket::StreamerDto;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::RktExport;
using QtRocket::Test::rktExportOf;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the streamer element of @p streamer, made with a context of its own.
[[nodiscard]] std::string streamerTextOf(const Streamer& streamer)
{
    RockSimExportContext context;
    return rktTextOf(StreamerDto(streamer, context));
}

// JAXB's order: the base part's fields, then Width and DragCoefficient, in the element
// <Streamer>.
TEST(StreamerDto, AStreamerWritesItsFieldsAfterTheBaseParts)
{
    const Streamer    streamer;
    const std::string text = streamerTextOf(streamer);
    EXPECT_TRUE(text.starts_with("<Streamer>\n"));
    EXPECT_TRUE(text.ends_with("\n</Streamer>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 22U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"Width", "DragCoefficient"}));
}

// StreamerDTO.java:50-51: the strip's width in mm and the drag coefficient.
TEST(StreamerDto, TheWidthAndTheDragCoefficientAreTheStreamers)
{
    Streamer streamer;
    streamer.setStripWidth(0.06);
    streamer.setCDAutomatic(false);
    streamer.setCD(0.35);
    const std::string text = streamerTextOf(streamer);
    EXPECT_EQ(rktElementNumber(text, "Width"), 0.06 * 1000);
    EXPECT_EQ(rktElementText(text, "DragCoefficient"), "0.35");
}

// The fix: Len is the length of the strip, which is what the import reads it as, and not the
// length of the packed streamer in the rocket, which Java writes.
TEST(StreamerDto, LenIsTheStripsLength)
{
    Streamer streamer;
    streamer.setStripLength(0.75);
    streamer.setLength(0.03);
    ASSERT_EQ(streamer.getLength(), 0.03);
    EXPECT_EQ(rktElementText(streamerTextOf(streamer), "Len"), "750.0");
}

// Xb is still that of the packed streamer: one placed by its middle is written by the distance
// of its packed front from the parent's front (BasePartDTO.java:117-121).
TEST(StreamerDto, ThePlaceIsThePackedStreamers)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    streamer = rktAddNamed<Streamer>(tube, "Streamer");
    streamer.setStripLength(0.75);
    streamer.setLength(0.04);
    streamer.setAxialMethod(QtRocket::AxialMethod::MIDDLE);
    streamer.setAxialOffset(0.01);
    streamer.setMaterial(Material::newMaterial(Material::Type::SURFACE, "RS: Mylar", 0.021, true));
    RockSimExportContext context;
    const std::string    text = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Streamer");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<Streamer>\n"));
    // 10 + (300 - 40) / 2.
    EXPECT_NEAR(rktElementNumber(text, "Xb"), 140.0, 0.0001);
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
    EXPECT_EQ(rktElementText(text, "Len"), "750.0");
    // The base part's material of a recovery device: a surface density, in RockSim's unit.
    EXPECT_EQ(rktElementText(text, "Material"), "Mylar");
    EXPECT_EQ(rktElementNumber(text, "Density"), 0.021 * (1 / 10.0));
    EXPECT_EQ(rktElementText(text, "DensityType"), "1");
}

// A streamer registers its serial number with the context, under its id, from which a
// simulation's deployment events name it (StreamerDTO.java:47-49).
TEST(StreamerDto, AStreamerRegistersItsSerialNumber)
{
    BodyTube             tube(0.3, 0.025, 0.001);
    const auto&          first  = rktAddNamed<Streamer>(tube, "First");
    const auto&          second = rktAddNamed<Streamer>(tube, "Second");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "2", "3"}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(first.getId()), std::vector<int>{2});
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(second.getId()), std::vector<int>{3});
}

// The round trip of the fix: a streamer comes back with its strip's length and width (as Java
// writes it, with a strip as long as the packed streamer, 30 mm).
TEST(StreamerDto, AStreamerComesBackWithItsStripsLength)
{
    const std::unique_ptr<OpenRocketDocument> document = QtRocket::Test::rktDocumentOfATube();
    auto& streamer = rktAddNamed<Streamer>(QtRocket::Test::rktTubeOf(*document), "Streamer");
    streamer.setStripLength(0.75);
    streamer.setStripWidth(0.06);
    streamer.setLength(0.03);
    const RktExport exported = rktExportOf(*document);
    ASSERT_EQ(exported.error, "");
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::rktReimport(exported.text);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const auto* const back = dynamic_cast<const Streamer*>(
        QtRocket::Test::rktComponentNamed(imported->loaded.document->getRocket(), "Streamer"));
    ASSERT_NE(back, nullptr);
    EXPECT_NEAR(back->getStripLength(), 0.75, 0.0001);
    EXPECT_NEAR(back->getStripWidth(), 0.06, 0.0001);
}

}  // namespace
