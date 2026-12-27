#include "QtRocket/file/rocksim/export/FinSetDto.h"

// The fin set of the RockSim export, rule by rule (OpenRocket's FinSetDTO.java:61-88): the
// element of a trapezoidal and of an elliptical fin set, and the base of a freeform one's.
// OpenRocket's JUnit tests pin none of this: the expectations are the Java source's.

#include <memory>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/BodyTubeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/EllipticalFinSet.h"
#include "QtRocket/rocket/FinSet.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/TrapezoidFinSet.h"
#include "QtRocket/rocket/position/AxialMethod.h"
#include "file/rocksim/export/RockSimAttachedPartsTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::AxialMethod;
using QtRocket::BodyTube;
using QtRocket::BodyTubeDto;
using QtRocket::EllipticalFinSet;
using QtRocket::FinCrossSection;
using QtRocket::FinSet;
using QtRocket::FinSetDto;
using QtRocket::FreeformFinSet;
using QtRocket::RockSimExportContext;
using QtRocket::TrapezoidFinSet;
using QtRocket::Test::rktAddNamed;
using QtRocket::Test::rktElementNumber;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktPartNamed;
using QtRocket::Test::rktTextOf;
using QtRocket::Test::rktTextsOfElements;

/// The text of the fin set element of @p fins, made with a context of its own.
[[nodiscard]] std::string finSetTextOf(const FinSet& fins)
{
    RockSimExportContext context;
    return rktTextOf(FinSetDto(fins, context));
}

/// The five fields of a fin's shape: ShapeCode, RootChord, TipChord, SemiSpan and SweepDistance.
[[nodiscard]] std::vector<std::string> shapeFieldsOf(const std::string& text)
{
    return rktTextsOfElements(text,
                              {"ShapeCode", "RootChord", "TipChord", "SemiSpan", "SweepDistance"});
}

// JAXB's order: the base part's fields, then the fin set's thirteen, in the element <FinSet>.
TEST(FinSetDto, AFinSetWritesItsFieldsAfterTheBaseParts)
{
    const TrapezoidFinSet fins;
    const std::string     text = finSetTextOf(fins);
    EXPECT_TRUE(text.starts_with("<FinSet>\n"));
    EXPECT_TRUE(text.ends_with("\n</FinSet>"));
    const std::vector<std::string> fields = rktFieldNames(text);
    // No appearance: 20 fields of the base part.
    ASSERT_EQ(fields.size(), 33U);
    EXPECT_EQ(
        std::vector<std::string>(fields.begin() + 20, fields.end()),
        (std::vector<std::string>{"FinCount", "RootChord", "TipChord", "SemiSpan", "SweepDistance",
                                  "Thickness", "ShapeCode", "TipShapeCode", "TabLength", "TabDepth",
                                  "TabOffset", "SweepMode", "CantAngle"}));
}

// FinSetDTO.java:64-71: the number of fins, the cant angle as it is (radians), the thickness in
// mm, the base rotation as the base part's RadialAngle; SweepMode is always 1, and the base
// part's Len of a fin set is 0.0 (BasePartDTO.java:104-106).
TEST(FinSetDto, TheFieldsEveryFinSetHas)
{
    TrapezoidFinSet fins(4, 0.1, 0.05, 0.03, 0.06);
    fins.setCantAngle(0.05);
    fins.setThickness(0.003);
    fins.setBaseRotation(0.25);
    const std::string text = finSetTextOf(fins);
    EXPECT_EQ(rktElementText(text, "FinCount"), "4");
    EXPECT_EQ(rktElementText(text, "CantAngle"), "0.05");
    EXPECT_EQ(rktElementText(text, "Thickness"), "3.0");
    EXPECT_EQ(rktElementText(text, "RadialAngle"), "0.25");
    EXPECT_EQ(rktElementText(text, "SweepMode"), "1");
    EXPECT_EQ(rktElementText(text, "Len"), "0.0");
}

/// TipShapeCode of a fin set with the cross-section @p crossSection.
[[nodiscard]] std::string tipShapeCodeOf(FinCrossSection crossSection)
{
    TrapezoidFinSet fins;
    fins.setCrossSection(crossSection);
    return rktElementText(finSetTextOf(fins), "TipShapeCode").value_or("?");
}

// TipShapeCode is RockSim's code of the fins' cross-section (TipShapeCode.java): square 0,
// rounded 1, airfoil 2.
TEST(FinSetDto, TheTipShapeCodeIsTheCrossSections)
{
    EXPECT_EQ(tipShapeCodeOf(FinCrossSection::SQUARE), "0");
    EXPECT_EQ(tipShapeCodeOf(FinCrossSection::ROUNDED), "1");
    EXPECT_EQ(tipShapeCodeOf(FinCrossSection::AIRFOIL), "2");
}

// The tab: TabDepth is its height and TabLength its length, in mm; TabOffset is the distance of
// its front from the front of the fin, whatever the tab's offset is measured from in the design
// (FinSetDTO.java:66-68).
TEST(FinSetDto, TheTabIsWrittenFromTheFrontOfTheFin)
{
    BodyTube         tube(0.3, 0.025, 0.001);
    TrapezoidFinSet& fins =
        tube.addChild(std::make_unique<TrapezoidFinSet>(3, 0.1, 0.05, 0.03, 0.06));
    fins.setName("Fins");
    fins.setTabHeight(0.01);
    fins.setTabLength(0.04);
    fins.setTabOffsetMethod(AxialMethod::TOP);
    fins.setTabOffset(0.02);
    RockSimExportContext context;
    std::string          text = rktPartNamed(rktTextOf(BodyTubeDto(tube, context)), "Fins");
    EXPECT_EQ(rktElementText(text, "TabDepth"), "10.0");
    EXPECT_EQ(rktElementText(text, "TabLength"), "40.0");
    EXPECT_NEAR(rktElementNumber(text, "TabOffset"), 20.0, 0.0001);

    // The same tab measured from the end of the fin: 100 - 40 - 20 before it.
    fins.setTabOffsetMethod(AxialMethod::BOTTOM);
    EXPECT_NEAR(fins.getTabOffset(), -0.04, 0.0000001);
    RockSimExportContext second;
    text = rktPartNamed(rktTextOf(BodyTubeDto(tube, second)), "Fins");
    EXPECT_NEAR(rktElementNumber(text, "TabOffset"), 20.0, 0.0001);
    EXPECT_EQ(rktElementNumber(text, "TabOffset"), fins.getTabOffset(AxialMethod::TOP) * 1000);
}

// A trapezoidal fin set: ShapeCode 0, the root chord (the fin set's length), the tip chord, the
// height as SemiSpan and the sweep as SweepDistance, in mm (FinSetDTO.java:73-79).
TEST(FinSetDto, ATrapezoidalFinSetHasTheShapeCode0AndItsFourLengths)
{
    const TrapezoidFinSet fins(3, 0.125, 0.0625, 0.03125, 0.075);
    EXPECT_EQ(shapeFieldsOf(finSetTextOf(fins)),
              (std::vector<std::string>{"0", "125.0", "62.5", "75.0", "31.25"}));
}

// An elliptical fin set: ShapeCode 1, the root chord and the height; no tip chord and no sweep
// (FinSetDTO.java:80-84).
TEST(FinSetDto, AnEllipticalFinSetHasTheShapeCode1AndItsChordAndSpan)
{
    EllipticalFinSet fins;
    fins.setLength(0.125);
    fins.setHeight(0.0625);
    EXPECT_EQ(shapeFieldsOf(finSetTextOf(fins)),
              (std::vector<std::string>{"1", "125.0", "0.0", "62.5", "0.0"}));
}

// A freeform fin set: ShapeCode 2 and none of the four lengths (FinSetDTO.java:85-87); its
// outline is CustomFinSetDto's.
TEST(FinSetDto, AFreeformFinSetHasTheShapeCode2AndNoLengths)
{
    const FreeformFinSet fins;
    EXPECT_EQ(shapeFieldsOf(finSetTextOf(fins)),
              (std::vector<std::string>{"2", "0.0", "0.0", "0.0", "0.0"}));
}

// In a body tube: a trapezoidal and an elliptical fin set are attached as <FinSet> and a freeform
// one, which is tested for first, as <CustomFinSet> (BodyTubeDTO.java:147-152). The base part of
// a fin set is an external component's: its place by its axial method, its material.
TEST(FinSetDto, TheFinSetsOfATubeAreAttachedByTheirKinds)
{
    BodyTube    tube(0.3, 0.025, 0.001);
    const auto& trapezoid = rktAddNamed<TrapezoidFinSet>(tube, "Trapezoid");
    rktAddNamed<FreeformFinSet>(tube, "Freeform");
    auto& elliptical = rktAddNamed<EllipticalFinSet>(tube, "Elliptical");
    elliptical.setAxialMethod(AxialMethod::TOP);
    elliptical.setAxialOffset(0.05);
    RockSimExportContext context;
    const std::string    text = rktTextOf(BodyTubeDto(tube, context));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Body Tube", "Trapezoid", "Freeform", "Elliptical"}));
    EXPECT_EQ(rktElementTexts(text, "ShapeCode"), (std::vector<std::string>{"0", "2", "1"}));
    EXPECT_TRUE(rktPartNamed(text, "Trapezoid").starts_with("        <FinSet>\n"));
    EXPECT_TRUE(rktPartNamed(text, "Freeform").starts_with("        <CustomFinSet>\n"));
    EXPECT_TRUE(rktPartNamed(text, "Elliptical").starts_with("        <FinSet>\n"));
    EXPECT_EQ(QtRocket::Test::rktElementsNamed(text, "FinSet").size(), 2U);
    EXPECT_EQ(QtRocket::Test::rktElementsNamed(text, "CustomFinSet").size(), 1U);
    // A new fin set is placed from the bottom of its tube, at its end.
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Trapezoid"), "LocationMode"), "2");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Trapezoid"), "Xb"), "-0.0");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Trapezoid"), "Material"),
              trapezoid.getMaterial().getName());
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Elliptical"), "LocationMode"), "0");
    EXPECT_EQ(rktElementText(rktPartNamed(text, "Elliptical"), "Xb"), "50.0");
    EXPECT_EQ(context.lastSerialNumber(), 4);
}

}  // namespace
