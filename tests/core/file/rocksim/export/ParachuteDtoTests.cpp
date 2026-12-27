#include "QtRocket/file/rocksim/export/ParachuteDto.h"

// The parachute of the RockSim export, rule by rule (OpenRocket's ParachuteDTO.java:57-78).
// OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::Material;
using QtRocket::Parachute;
using QtRocket::ParachuteDto;
using QtRocket::RockSimExportContext;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;

/// The text of the parachute element of @p parachute, made with a context of its own.
[[nodiscard]] std::string parachuteTextOf(const Parachute& parachute)
{
    RockSimExportContext context;
    return rktTextOf(ParachuteDto(parachute, context));
}

// JAXB's order: the base part's fields, then the parachute's eight, in the element <Parachute>.
TEST(ParachuteDto, AParachuteWritesItsFieldsAfterTheBaseParts)
{
    const Parachute   parachute;
    const std::string text = parachuteTextOf(parachute);
    EXPECT_TRUE(text.starts_with("<Parachute>\n"));
    EXPECT_TRUE(text.ends_with("\n</Parachute>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 28U);
    EXPECT_EQ(std::vector<std::string>(fields.begin() + 20, fields.end()),
              (std::vector<std::string>{"Dia", "ShroudLineCount", "Thickness", "ShroudLineLen",
                                        "ChuteCount", "ShroudLineMassPerMM", "ShroudLineMaterial",
                                        "DragCoefficient"}));
}

// ParachuteDTO.java:63-76: the canopy's diameter and the lines' length in mm, the number of
// lines, the drag coefficient; the thickness is always 0.0 and there is always one chute.
TEST(ParachuteDto, TheFieldsAreTheParachutes)
{
    Parachute parachute;
    parachute.setDiameter(0.45);
    parachute.setLineCount(8);
    parachute.setLineLength(0.5);
    parachute.setCD(0.9);
    const std::string text = parachuteTextOf(parachute);
    EXPECT_EQ(rktElementNumber(text, "Dia"), 0.45 * 1000);
    EXPECT_EQ(rktElementText(text, "ShroudLineCount"), "8");
    EXPECT_EQ(rktElementText(text, "Thickness"), "0.0");
    EXPECT_EQ(rktElementText(text, "ShroudLineLen"), "500.0");
    EXPECT_EQ(rktElementText(text, "ChuteCount"), "1");
    EXPECT_EQ(rktElementText(text, "DragCoefficient"), "0.9");
}

// The shroud lines' material: its density, in RockSim's unit for a line (the same number), and
// its name without the prefix of a RockSim material (ParachuteDTO.java:69-76).
TEST(ParachuteDto, TheShroudLineMaterialIsTheLinesWithoutThePrefix)
{
    Parachute parachute;
    parachute.setLineMaterial(
        Material::newMaterial(Material::Type::LINE, "RS: Carpet thread", 0.00033, true));
    std::string text = parachuteTextOf(parachute);
    EXPECT_EQ(rktElementText(text, "ShroudLineMaterial"), "Carpet thread");
    EXPECT_EQ(rktElementText(text, "ShroudLineMassPerMM"), "3.3E-4");

    parachute.setLineMaterial(
        Material::newMaterial(Material::Type::LINE, "Elastic cord", 0.0018, true));
    text = parachuteTextOf(parachute);
    EXPECT_EQ(rktElementText(text, "ShroudLineMaterial"), "Elastic cord");
    EXPECT_EQ(rktElementText(text, "ShroudLineMassPerMM"), "0.0018");
}

// The base part's fields of a parachute, a recovery device: its canopy's material as a surface
// density in RockSim's unit (a tenth of the number), and its place along the parent.
TEST(ParachuteDto, TheBasePartHoldsTheCanopysMaterialAndThePlace)
{
    BodyTube tube(0.3, 0.025, 0.001);
    auto&    parachute = rktAddNamed<Parachute>(tube, "Parachute");
    parachute.setMaterial(
        Material::newMaterial(Material::Type::SURFACE, "RS: Rip stop nylon", 0.067, true));
    parachute.setLength(0.05);
    parachute.setAxialMethod(QtRocket::AxialMethod::TOP);
    parachute.setAxialOffset(0.04);
    RockSimExportContext context;
    const std::string    text = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Parachute");
    ASSERT_NE(text, "");
    EXPECT_TRUE(text.contains("<Parachute>\n"));
    EXPECT_EQ(rktElementText(text, "Material"), "Rip stop nylon");
    EXPECT_EQ(rktElementNumber(text, "Density"), 0.067 * (1 / 10.0));
    EXPECT_EQ(rktElementText(text, "DensityType"), "1");
    EXPECT_EQ(rktElementText(text, "LocationMode"), "0");
    EXPECT_EQ(rktElementText(text, "Xb"), "40.0");
    EXPECT_EQ(rktElementText(text, "Len"), "50.0");
}

// A parachute registers its serial number with the context, under its id, from which a
// simulation's deployment events name it (ParachuteDTO.java:59-61).
TEST(ParachuteDto, AParachuteRegistersItsSerialNumber)
{
    BodyTube             tube(0.3, 0.025, 0.001);
    const auto&          first  = rktAddNamed<Parachute>(tube, "First");
    const auto&          second = rktAddNamed<Parachute>(tube, "Second");
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "2", "3"}));
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(first.getId()), std::vector<int>{2});
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(second.getId()), std::vector<int>{3});
    EXPECT_EQ(context.getRecoveryDeviceSerialNumbers(tube.getId()), std::vector<int>{});
}

}  // namespace
