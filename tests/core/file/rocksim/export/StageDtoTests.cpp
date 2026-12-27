#include "QtRocket/file/rocksim/export/StageDto.h"

// The stage of the RockSim export, rule by rule (OpenRocket's StageDTO.java:56-110).
// OpenRocket's JUnit tests pin none of this but the stage of RockSimDocumentDTOTest.testDTO(), a
// nose cone added by hand: the expectations are the Java source's.

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/NoseConeDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::NoseCone;
using QtRocket::RocketDesignDto;
using QtRocket::RockSimExportContext;
using QtRocket::StageDto;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::Test::rktDesignTextOf;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::rktFieldNames;
using QtRocket::Test::rktStageTextOf;
using QtRocket::Test::rktTextsOfElements;

/// A stage with a nose cone, a body tube, a transition and a second body tube, named by their
/// kinds.
void fillAirframe(AxialStage& stage)
{
    stage.addChild(std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.0125)).setName("Nose");
    stage.addChild(std::make_unique<BodyTube>(0.3, 0.0125, 0.001)).setName("Fore tube");
    stage.addChild(std::make_unique<Transition>()).setName("Reducer");
    stage.addChild(std::make_unique<BodyTube>(0.2, 0.01, 0.001)).setName("Aft tube");
}

/// The design's text after the conversion of a stage with the overrides asked for, as the stage
/// of the number @p stageNumber: a mass override of 250 g and a CG override at 110 mm.
[[nodiscard]] std::string designAfterAStage(int stageNumber, bool massOverridden, bool cgOverridden)
{
    AxialStage stage;
    stage.setOverrideMass(0.25);
    stage.setMassOverridden(massOverridden);
    stage.setOverrideCGX(0.11);
    stage.setCGOverridden(cgOverridden);
    RocketDesignDto      design;
    RockSimExportContext context;
    const StageDto       converted(stage, design, stageNumber, context);
    return rktDesignTextOf(design);
}

/// The stage fields of a design: the three masses, the three CGs and UseKnownMass.
[[nodiscard]] std::vector<std::string> stageFieldsOf(const std::string& designText)
{
    return rktTextsOfElements(designText, {"Stage3Mass", "Stage2Mass", "Stage1Mass", "Stage3CG",
                                           "Stage2CGAlone", "Stage1CGAlone", "UseKnownMass"});
}

// A stage without a part writes nothing into its element, which is then an empty one.
TEST(StageDto, AStageWithoutAPartWritesNothing)
{
    EXPECT_EQ(rktStageTextOf(StageDto()), "<Stage3Parts/>");
}

// The stage of RockSimDocumentDTOTest.testDTO(): a part added by hand.
TEST(StageDto, AddExternalPartAppendsAPart)
{
    RockSimExportContext context;
    StageDto             stage;
    stage.addExternalPart(std::make_unique<QtRocket::NoseConeDto>(context));
    stage.addExternalPart(std::make_unique<QtRocket::Test::TestPartDto>(context));
    const std::string text = rktStageTextOf(stage);
    EXPECT_EQ(rktFieldNames(text), (std::vector<std::string>{"NoseCone", "Part"}));
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "2"}));
}

// The stage's children become its parts in their order: a nose cone, a body tube, a transition
// (StageDTO.java:91-100).
TEST(StageDto, TheChildrenBecomeThePartsInTheirOrder)
{
    AxialStage stage;
    fillAirframe(stage);
    RocketDesignDto      design;
    RockSimExportContext context;
    const std::string    text = rktStageTextOf(StageDto(stage, design, 3, context));
    EXPECT_EQ(rktFieldNames(text),
              (std::vector<std::string>{"NoseCone", "BodyTube", "Transition", "BodyTube"}));
    EXPECT_EQ(rktElementTexts(text, "Name"),
              (std::vector<std::string>{"Nose", "Fore tube", "Reducer", "Aft tube"}));
    // The serial numbers in the order the parts are made.
    EXPECT_EQ(rktElementTexts(text, "SerialNo"), (std::vector<std::string>{"1", "2", "3", "4"}));
    EXPECT_EQ(context.lastSerialNumber(), 4);
}

// A flipped nose cone, a tail cone, is written as a transition (StageDTO.java:104-109): RockSim
// has no nose cone that points aft.
TEST(StageDto, AFlippedNoseConeBecomesATransition)
{
    AxialStage stage;
    stage.addChild(std::make_unique<BodyTube>(0.3, 0.015, 0.001)).setName("Tube");
    NoseCone& tail = stage.addChild(std::make_unique<NoseCone>(TransitionShape::OGIVE, 0.1, 0.015));
    tail.setName("Tail cone");
    tail.setFlipped(true);
    RocketDesignDto      design;
    RockSimExportContext context;
    const std::string    text = rktStageTextOf(StageDto(stage, design, 3, context));
    EXPECT_EQ(rktFieldNames(text), (std::vector<std::string>{"BodyTube", "Transition"}));
    EXPECT_EQ(rktElementTexts(text, "Name"), (std::vector<std::string>{"Tube", "Tail cone"}));
    EXPECT_EQ(rktElementText(text, "FrontDia"), "30.0");
    EXPECT_EQ(rktElementText(text, "RearDia"), "0.0");
    EXPECT_EQ(rktElementText(text, "BaseDia"), std::nullopt);
}

// A stage without an override leaves the design's stage fields at Java's defaults.
TEST(StageDto, AStageWithoutAnOverrideLeavesTheDesignAsItIs)
{
    const std::vector<std::string> untouched{"0.0", "0.0", "0.0", "0.0", "0.0", "0.0", "0"};
    EXPECT_EQ(stageFieldsOf(designAfterAStage(3, false, false)), untouched);
    EXPECT_EQ(stageFieldsOf(designAfterAStage(2, false, false)), untouched);
    EXPECT_EQ(stageFieldsOf(designAfterAStage(1, false, false)), untouched);
}

// A stage's mass override is the design's mass of its stage number, in grams, and makes the
// design use the known masses (StageDTO.java:59-63, 70-74, 81-85).
TEST(StageDto, AMassOverrideIsTheDesignsMassOfTheStage)
{
    EXPECT_EQ(stageFieldsOf(designAfterAStage(3, true, false)),
              (std::vector<std::string>{"250.0", "0.0", "0.0", "0.0", "0.0", "0.0", "1"}));
    EXPECT_EQ(stageFieldsOf(designAfterAStage(2, true, false)),
              (std::vector<std::string>{"0.0", "250.0", "0.0", "0.0", "0.0", "0.0", "1"}));
    EXPECT_EQ(stageFieldsOf(designAfterAStage(1, true, false)),
              (std::vector<std::string>{"0.0", "0.0", "250.0", "0.0", "0.0", "0.0", "1"}));
}

// A stage's CG override is the design's CG of its stage number, in millimetres: Stage3CG,
// Stage2CGAlone or Stage1CGAlone (StageDTO.java:64-66, 75-77, 86-88). It does not make the design
// use the known masses.
TEST(StageDto, ACGOverrideIsTheDesignsCGOfTheStage)
{
    EXPECT_EQ(stageFieldsOf(designAfterAStage(3, false, true)),
              (std::vector<std::string>{"0.0", "0.0", "0.0", "110.0", "0.0", "0.0", "0"}));
    EXPECT_EQ(stageFieldsOf(designAfterAStage(2, false, true)),
              (std::vector<std::string>{"0.0", "0.0", "0.0", "0.0", "110.0", "0.0", "0"}));
    EXPECT_EQ(stageFieldsOf(designAfterAStage(1, false, true)),
              (std::vector<std::string>{"0.0", "0.0", "0.0", "0.0", "0.0", "110.0", "0"}));
    EXPECT_EQ(stageFieldsOf(designAfterAStage(2, true, true)),
              (std::vector<std::string>{"0.0", "250.0", "0.0", "0.0", "110.0", "0.0", "1"}));
}

// Stage321CG and Stage32CG, the CGs of the stages together, are no stage's (OpenRocket bug 183):
// no override reaches them.
TEST(StageDto, NoOverrideReachesTheCGsOfTheStagesTogether)
{
    const std::vector<std::string> together{"Stage321CG", "Stage32CG"};
    const std::vector<std::string> zeros{"0.0", "0.0"};
    EXPECT_EQ(rktTextsOfElements(designAfterAStage(3, true, true), together), zeros);
    EXPECT_EQ(rktTextsOfElements(designAfterAStage(2, true, true), together), zeros);
    EXPECT_EQ(rktTextsOfElements(designAfterAStage(1, true, true), together), zeros);
}

/// Which of a stage's overrides are set, and which of them cover its subcomponents.
struct StageOverrides
{
    bool mass{false};
    bool massCovers{false};
    bool cg{false};
    bool cgCovers{false};
};

/// The warnings of the conversion of the stage "Upper", which holds a body tube when
/// @p withATube, with @p overrides.
[[nodiscard]] std::vector<std::string> warningsOfAStage(const StageOverrides& overrides,
                                                        bool                  withATube = true)
{
    AxialStage stage;
    stage.setName("Upper");
    if (withATube)
    {
        stage.addChild(std::make_unique<BodyTube>(0.3, 0.0125, 0.001)).setName("Tube");
    }
    stage.setMassOverridden(overrides.mass);
    stage.setSubcomponentsOverriddenMass(overrides.massCovers);
    stage.setCGOverridden(overrides.cg);
    stage.setSubcomponentsOverriddenCG(overrides.cgCovers);
    RocketDesignDto      design;
    RockSimExportContext context;
    const StageDto       converted(stage, design, 3, context);
    return QtRocket::Test::warningTexts(context.warnings());
}

// QtRocket's fix: the file holds a stage's override as the mass or CG of the whole stage, so one
// that does not cover what the stage holds gives a warning, one for both; one that covers it, a
// stage without an override and a stage without a part give none.
TEST(StageDto, AnOverrideThatDoesNotCoverTheStagesPartsGivesAWarning)
{
    const std::vector<std::string> none;
    const std::vector<std::string> one{RockSimExportContext::stageOverride("Upper")};
    EXPECT_EQ(warningsOfAStage({.mass = true}), one);
    EXPECT_EQ(warningsOfAStage({.cg = true}), one);
    EXPECT_EQ(warningsOfAStage({.mass = true, .cg = true}), one);
    EXPECT_EQ(warningsOfAStage({.mass = true, .massCovers = true, .cg = true}), one);
    EXPECT_EQ(warningsOfAStage({.mass = true, .cg = true, .cgCovers = true}), one);

    EXPECT_EQ(warningsOfAStage({}), none);
    EXPECT_EQ(warningsOfAStage({.massCovers = true, .cgCovers = true}), none);
    EXPECT_EQ(warningsOfAStage({.mass = true, .massCovers = true}), none);
    EXPECT_EQ(warningsOfAStage({.cg = true, .cgCovers = true}), none);
    EXPECT_EQ(warningsOfAStage({.mass = true, .massCovers = true, .cg = true, .cgCovers = true}),
              none);
    EXPECT_EQ(warningsOfAStage({.mass = true, .cg = true}, false), none);
}

// A stage number that is none of RockSim's three writes no override (Java's three ifs).
TEST(StageDto, AnotherStageNumberWritesNoOverride)
{
    const std::vector<std::string> untouched{"0.0", "0.0", "0.0", "0.0", "0.0", "0.0", "0"};
    EXPECT_EQ(stageFieldsOf(designAfterAStage(4, true, true)), untouched);
    EXPECT_EQ(stageFieldsOf(designAfterAStage(0, true, true)), untouched);
}

}  // namespace
