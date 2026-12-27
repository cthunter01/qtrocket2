#include "QtRocket/file/rocksim/export/RockSimSaver.h"

// The RockSim export of a design, rule by rule (OpenRocket's RockSimSaver.java:95-157), with
// QtRocket's fixes of OpenRocket bug 183 and of the four defects RockSimSaver.h names. Of
// OpenRocket's JUnit tests of the export, RockSimDocumentDTOTest's testTubeCouplerChildrenExport
// is ported in TubeCouplerDtoTests.cpp, the cluster half of
// testInstancedComponentsExportPreservesMiddleOffsets in InnerBodyTubeDtoTests.cpp, testPodsExport
// and that test whole in PodSetDtoTests.cpp, and RockSimSimulationExportTest in
// rocksim_simulation_export_tests.cpp; testRoundTrip, which saves a file, is ported in
// rocksim_export_round_trip_tests.cpp. The golden suite RockSimExportGolden compares a whole
// export with OpenRocket's. The save warnings for the bounds of QtRocket's own loader, which
// Java's export does not have, are at the end.

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/ComponentHandler.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ClusterConfiguration.h"
#include "QtRocket/rocket/InnerTube.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassComponent.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Parachute.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/PodSet.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/ModId.h"
#include "file/openrocket/HandlerTestSupport.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSim.h"

namespace
{

using QtRocket::AxialStage;
using QtRocket::BodyTube;
using QtRocket::ErrorCode;
using QtRocket::NoseCone;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketDocumentFactory;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::RockSimExportContext;
using QtRocket::RockSimSaver;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktElementTexts;
using QtRocket::Test::rktTextsOfElements;

/// What an export gave: its text and its warnings, or its error.
struct Exported
{
    std::string              text;
    std::vector<std::string> warnings;
    std::optional<ErrorCode> errorCode;
    std::string              errorMessage;
};

/// RockSimSaver::marshalToRockSim() of @p document.
[[nodiscard]] Exported exportOf(const OpenRocketDocument& document)
{
    QtRocket::WarningSet          warnings;
    QtRocket::Result<std::string> text = RockSimSaver::marshalToRockSim(document, warnings);
    Exported                      exported;
    exported.warnings = QtRocket::Test::warningTexts(warnings);
    if (!text)
    {
        exported.errorCode    = text.error().code;
        exported.errorMessage = text.error().message;
        return exported;
    }
    exported.text = std::move(*text);
    return exported;
}

/// A rocket named "Test rocket" without a stage.
[[nodiscard]] std::unique_ptr<Rocket> emptyRocket()
{
    auto rocket = std::make_unique<Rocket>();
    rocket->setName("Test rocket");
    return rocket;
}

/// Adds a stage named "Stage <n>" to @p rocket, with a body tube named "Tube <n>" 200 mm long
/// (the first stage with a nose cone "Nose <n>" before it), and returns it.
AxialStage& addStage(Rocket& rocket, int n)
{
    AxialStage& stage = rocket.addChild(std::make_unique<AxialStage>());
    stage.setName("Stage " + std::to_string(n));
    if (n == 1)
    {
        stage.addChild(std::make_unique<NoseCone>(QtRocket::TransitionShape::OGIVE, 0.1, 0.0125))
            .setName("Nose " + std::to_string(n));
    }
    stage.addChild(std::make_unique<BodyTube>(0.2, 0.0125, 0.001))
        .setName("Tube " + std::to_string(n));
    return stage;
}

/// A document of a rocket with @p stages stages as addStage() makes them, its events enabled as
/// a design's are.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfStages(int stages)
{
    std::unique_ptr<Rocket> rocket = emptyRocket();
    for (int n = 1; n <= stages; ++n)
    {
        addStage(*rocket, n);
    }
    rocket->enableEvents();
    return OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
}

/// The stage @p n (from 1) of @p document's rocket.
[[nodiscard]] RocketComponent& stageOf(OpenRocketDocument& document, std::size_t n)
{
    return document.getRocket().getChild(n - 1);
}

/// The body tube of the stage @p n (from 1) of @p document's rocket, its last child.
[[nodiscard]] BodyTube& tubeOf(OpenRocketDocument& document, std::size_t n)
{
    RocketComponent& stage = stageOf(document, n);
    return dynamic_cast<BodyTube&>(stage.getChild(stage.getChildCount() - 1));
}

/// The names of the parts in the element @p stageElement of the export @p text; none for an
/// empty element, and "?" alone when the element is missing.
[[nodiscard]] std::vector<std::string> partNamesIn(std::string_view text,
                                                   std::string_view stageElement)
{
    const std::string name{stageElement};
    if (text.contains("<" + name + "/>"))
    {
        return {};
    }
    const std::size_t from = text.find("<" + name + ">");
    const std::size_t to   = text.find("</" + name + ">");
    if (from == std::string_view::npos || to == std::string_view::npos)
    {
        return {"?"};
    }
    return rktElementTexts(text.substr(from, to - from), "Name");
}

/// The five CG elements of a design: Stage3CG, Stage2CGAlone, Stage1CGAlone, Stage321CG and
/// Stage32CG.
[[nodiscard]] std::vector<std::string> stageCGsOf(const std::string& text)
{
    return rktTextsOfElements(
        text, {"Stage3CG", "Stage2CGAlone", "Stage1CGAlone", "Stage321CG", "Stage32CG"});
}

/// @p text as the bytes of a design file.
[[nodiscard]] std::vector<std::byte> bytesOf(std::string_view text)
{
    std::vector<std::byte> bytes;
    bytes.reserve(text.size());
    for (const char c : text)
    {
        bytes.push_back(static_cast<std::byte>(c));
    }
    return bytes;
}

/// What QtRocket's RockSim import makes of the export @p text.
struct Reimported
{
    std::string              error;
    std::string              rocketName;
    std::vector<std::string> stageNames;
    std::vector<bool>        stageCGOverridden;
    std::vector<std::string> firstStagePartNames;
};

/// Imports the export @p text as a .rkt file is imported.
[[nodiscard]] Reimported reimport(std::string_view text)
{
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::importRockSimBytes(bytesOf(text));
    Reimported result;
    if (!imported)
    {
        result.error = imported.error().toString();
        return result;
    }
    const Rocket& rocket = imported->loaded.document->getRocket();
    result.rocketName    = rocket.getName();
    for (const RocketComponent* const stage : rocket.getChildren())
    {
        result.stageNames.push_back(stage->getName());
        result.stageCGOverridden.push_back(stage->isCGOverridden());
    }
    if (rocket.getChildCount() > 0)
    {
        for (const RocketComponent* const part : rocket.getChild(0).getChildren())
        {
            result.firstStagePartNames.push_back(part->getName());
        }
    }
    return result;
}

// ============================================================================== the design

// A rocket without a stage: StageCount 0, the last serial number 0, and the three stages as
// empty elements, with the empty simulation list (RockSimSaver.java:143-155). The whole text,
// which is the element RockSimDocument alone, without a declaration and without a final line
// end.
TEST(RockSimSaver, ARocketWithoutAStageWritesThreeEmptyStages)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createDocumentFromRocket(emptyRocket());
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_EQ(exported.text,
              "<RockSimDocument>\n"
              "    <FileVersion>4</FileVersion>\n"
              "    <DesignInformation>\n"
              "        <RocketDesign>\n"
              "            <Name>Test rocket</Name>\n"
              "            <StageCount>0</StageCount>\n"
              "            <DisplayFlags>7</DisplayFlags>\n"
              "            <ViewType>0</ViewType>\n"
              "            <ViewStageCount>3</ViewStageCount>\n"
              "            <ViewTypeEdit>0</ViewTypeEdit>\n"
              "            <ViewStageCountEdit>3</ViewStageCountEdit>\n"
              "            <ZoomFactor>0.0</ZoomFactor>\n"
              "            <ZoomFactorEdit>0.0</ZoomFactorEdit>\n"
              "            <ScrollPosX>0</ScrollPosX>\n"
              "            <ScrollPosY>0</ScrollPosY>\n"
              "            <ScrollPosXEdit>0</ScrollPosXEdit>\n"
              "            <ScrollPosYEdit>0</ScrollPosYEdit>\n"
              "            <ThreeDFlags>0</ThreeDFlags>\n"
              "            <ThreeDFlagsEdit>0</ThreeDFlagsEdit>\n"
              "            <LastSerialNumber>0</LastSerialNumber>\n"
              "            <Stage3Mass>0.0</Stage3Mass>\n"
              "            <Stage2Mass>0.0</Stage2Mass>\n"
              "            <Stage1Mass>0.0</Stage1Mass>\n"
              "            <Stage3CG>0.0</Stage3CG>\n"
              "            <Stage2CGAlone>0.0</Stage2CGAlone>\n"
              "            <Stage1CGAlone>0.0</Stage1CGAlone>\n"
              "            <Stage321CG>0.0</Stage321CG>\n"
              "            <Stage32CG>0.0</Stage32CG>\n"
              "            <CPCalcFlags>1</CPCalcFlags>\n"
              "            <CPSimFlags>1</CPSimFlags>\n"
              "            <UseKnownMass>0</UseKnownMass>\n"
              "            <Stage3Parts/>\n"
              "            <Stage2Parts/>\n"
              "            <Stage1Parts/>\n"
              "        </RocketDesign>\n"
              "    </DesignInformation>\n"
              "    <SimulationResultsList/>\n"
              "</RockSimDocument>");
}

// A new design, a rocket with a stage without a part: one stage, no serial number.
TEST(RockSimSaver, ANewDesignHasOneStageWithoutAPart)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementText(exported.text, "Name"), "Rocket");
    EXPECT_EQ(rktElementText(exported.text, "StageCount"), "1");
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "0");
    EXPECT_TRUE(exported.text.contains("            <Stage3Parts/>\n"));
}

// The design's name is the rocket's, with XML's special characters as references.
TEST(RockSimSaver, TheDesignsNameIsTheRockets)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    document->getRocket().setName("Alpha <III> & \"more\"");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementText(exported.text, "Name"), "Alpha &lt;III&gt; &amp; \"more\"");
    EXPECT_EQ(reimport(exported.text).rocketName, "Alpha <III> & \"more\"");
}

// The rocket's first stage is RockSim's Stage3, the top one, also when it is the only one; the
// second is Stage2 and the third Stage1; an absent one is an empty element
// (RockSimSaver.java:144-152).
TEST(RockSimSaver, TheFirstStageIsStage3)
{
    const Exported one = exportOf(*documentOfStages(1));
    ASSERT_EQ(one.errorMessage, "");
    EXPECT_EQ(rktElementText(one.text, "StageCount"), "1");
    EXPECT_EQ(partNamesIn(one.text, "Stage3Parts"), (std::vector<std::string>{"Nose 1", "Tube 1"}));
    EXPECT_EQ(partNamesIn(one.text, "Stage2Parts"), std::vector<std::string>{});
    EXPECT_EQ(partNamesIn(one.text, "Stage1Parts"), std::vector<std::string>{});

    const Exported two = exportOf(*documentOfStages(2));
    ASSERT_EQ(two.errorMessage, "");
    EXPECT_EQ(rktElementText(two.text, "StageCount"), "2");
    EXPECT_EQ(partNamesIn(two.text, "Stage3Parts"), (std::vector<std::string>{"Nose 1", "Tube 1"}));
    EXPECT_EQ(partNamesIn(two.text, "Stage2Parts"), std::vector<std::string>{"Tube 2"});
    EXPECT_EQ(partNamesIn(two.text, "Stage1Parts"), std::vector<std::string>{});

    const Exported three = exportOf(*documentOfStages(3));
    ASSERT_EQ(three.errorMessage, "");
    EXPECT_EQ(rktElementText(three.text, "StageCount"), "3");
    EXPECT_EQ(partNamesIn(three.text, "Stage3Parts"),
              (std::vector<std::string>{"Nose 1", "Tube 1"}));
    EXPECT_EQ(partNamesIn(three.text, "Stage2Parts"), std::vector<std::string>{"Tube 2"});
    EXPECT_EQ(partNamesIn(three.text, "Stage1Parts"), std::vector<std::string>{"Tube 3"});
    EXPECT_EQ(three.warnings, std::vector<std::string>{});
}

// The parts are numbered from 1 in the order they are made, the design's pre-order, and the
// design records the last number (RockSimSaver.java:154-155).
TEST(RockSimSaver, TheSerialNumbersCountThePartsFromOne)
{
    const Exported exported = exportOf(*documentOfStages(3));
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exported.text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4"}));
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "4");
}

// A stage's mass override is the design's known mass of its stage (StageDto).
TEST(RockSimSaver, AStagesMassOverrideIsTheDesignsKnownMass)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(2);
    stageOf(*document, 2).setOverrideMass(0.25);
    stageOf(*document, 2).setMassOverridden(true);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktTextsOfElements(exported.text,
                                 {"Stage3Mass", "Stage2Mass", "Stage1Mass", "UseKnownMass"}),
              (std::vector<std::string>{"0.0", "250.0", "0.0", "1"}));
    // It adds to the masses of the stage's parts in the design and stands for them in the file.
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{RockSimExportContext::stageOverride("Stage 2")});
}

// ============================================================================== OpenRocket bug 183

// OpenRocket bug 183: Java writes the CG of the whole structure as Stage3CG for a design of one
// stage, which an import reads as a CG override of the stage. A stage without a CG override of
// its own has none in the file.
TEST(RockSimSaver, AStageWithoutACGOverrideHasNoneInTheFile)
{
    const Exported one = exportOf(*documentOfStages(1));
    ASSERT_EQ(one.errorMessage, "");
    EXPECT_EQ(stageCGsOf(one.text), (std::vector<std::string>{"0.0", "0.0", "0.0", "0.0", "0.0"}));
    // Java's Stage3CG would be the rocket's CG, above zero: the parts have a mass.
    EXPECT_GT(QtRocket::Test::rktElementNumber(one.text, "CalcMass"), 0.0);

    // Two stages: Java writes the structure's CG as Stage32CG. Three: as Stage321CG.
    const Exported two = exportOf(*documentOfStages(2));
    ASSERT_EQ(two.errorMessage, "");
    EXPECT_EQ(stageCGsOf(two.text), (std::vector<std::string>{"0.0", "0.0", "0.0", "0.0", "0.0"}));
    const Exported three = exportOf(*documentOfStages(3));
    ASSERT_EQ(three.errorMessage, "");
    EXPECT_EQ(stageCGsOf(three.text),
              (std::vector<std::string>{"0.0", "0.0", "0.0", "0.0", "0.0"}));
}

// What the fix is for: the export of a design of one stage comes back without a CG override of
// its stage.
TEST(RockSimSaver, AnExportedStageComesBackWithoutACGOverride)
{
    const Exported exported = exportOf(*documentOfStages(1));
    ASSERT_EQ(exported.errorMessage, "");
    const Reimported back = reimport(exported.text);
    ASSERT_EQ(back.error, "");
    EXPECT_EQ(back.stageNames.size(), 1U);
    EXPECT_EQ(back.stageCGOverridden, std::vector<bool>{false});
    EXPECT_EQ(back.firstStagePartNames, (std::vector<std::string>{"Nose 1", "Tube 1"}));
}

/// The CG elements of the export of a design of @p stages stages, each with a CG override at
/// n times 100 mm.
[[nodiscard]] std::vector<std::string> stageCGsWithEveryStageOverridden(int stages)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(stages);
    for (int n = 1; n <= stages; ++n)
    {
        RocketComponent& stage = stageOf(*document, static_cast<std::size_t>(n));
        stage.setOverrideCGX(0.125 * n);
        stage.setCGOverridden(true);
    }
    const Exported exported = exportOf(*document);
    EXPECT_EQ(exported.errorMessage, "");
    return stageCGsOf(exported.text);
}

// A stage's own CG override is its stage's CG in the file, and the CGs of the stages together
// stay 0.0 whatever the number of stages (bug 183).
TEST(RockSimSaver, AStagesOwnCGOverrideIsItsCGInTheFile)
{
    EXPECT_EQ(stageCGsWithEveryStageOverridden(1),
              (std::vector<std::string>{"125.0", "0.0", "0.0", "0.0", "0.0"}));
    EXPECT_EQ(stageCGsWithEveryStageOverridden(2),
              (std::vector<std::string>{"125.0", "250.0", "0.0", "0.0", "0.0"}));
    EXPECT_EQ(stageCGsWithEveryStageOverridden(3),
              (std::vector<std::string>{"125.0", "250.0", "375.0", "0.0", "0.0"}));
}

// Only the stage with the override has a CG in the file.
TEST(RockSimSaver, OnlyTheStageWithACGOverrideHasACGInTheFile)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(3);
    stageOf(*document, 2).setOverrideCGX(0.25);
    stageOf(*document, 2).setCGOverridden(true);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(stageCGsOf(exported.text),
              (std::vector<std::string>{"0.0", "250.0", "0.0", "0.0", "0.0"}));
}

// ============================================================================== more than three
// stages

// A design of four stages: the file holds three and says three (Java says four), and the export
// warns of the stage it leaves out; no part of the fourth is in the file.
TEST(RockSimSaver, AFourthStageIsLeftOutWithAWarning)
{
    const Exported exported = exportOf(*documentOfStages(4));
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementText(exported.text, "StageCount"), "3");
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{RockSimExportContext::stageLeftOut("Stage 4")});
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{"The stage 'Stage 4' was left out of the RockSim file: the "
                                       "format holds three stages."});
    EXPECT_EQ(partNamesIn(exported.text, "Stage1Parts"), std::vector<std::string>{"Tube 3"});
    EXPECT_FALSE(exported.text.contains("Tube 4"));
    EXPECT_FALSE(exported.text.contains("Stage 4"));
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "4");
    // What the count is for: the file comes back as its three stages.
    const Reimported back = reimport(exported.text);
    ASSERT_EQ(back.error, "");
    EXPECT_EQ(back.stageNames.size(), 3U);
}

// One warning for each stage beyond the third, in the stages' order.
TEST(RockSimSaver, EveryStageBeyondTheThirdIsLeftOutWithAWarning)
{
    const Exported exported = exportOf(*documentOfStages(5));
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementText(exported.text, "StageCount"), "3");
    EXPECT_EQ(exported.warnings,
              (std::vector<std::string>{RockSimExportContext::stageLeftOut("Stage 4"),
                                        RockSimExportContext::stageLeftOut("Stage 5")}));
    EXPECT_FALSE(exported.text.contains("Tube 4"));
    EXPECT_FALSE(exported.text.contains("Tube 5"));
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "4");
}

// ============================================================================== texts

// A character XML 1.0 forbids in a name is left out, with the .ork save's warning, once however
// many there were; the file is one a reader opens (Java writes the characters, and no XML reader
// opens the file).
TEST(RockSimSaver, AForbiddenCharacterInANameIsLeftOutWithOneWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    document->getRocket().setName(
        "Ro\x01"
        "cket\xEF\xBF\xBF");
    tubeOf(*document, 1)
        .setName(
            "Tu\x1F"
            "be\xEF\xBF\xBE one");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exported.text, "Name"),
              (std::vector<std::string>{"Rocket", "Nose 1", "Tube one"}));
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{std::string{QtRocket::OpenRocketSaver::kDroppedCharacters}});

    const Reimported back = reimport(exported.text);
    ASSERT_EQ(back.error, "");
    EXPECT_EQ(back.rocketName, "Rocket");
    EXPECT_EQ(back.firstStagePartNames, (std::vector<std::string>{"Nose 1", "Tube one"}));
}

// Invalid UTF-8 in a name becomes U+FFFD, without a warning, as in the .ork save; the file is
// one a reader opens.
TEST(RockSimSaver, InvalidUtf8InANameBecomesTheReplacementCharacter)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    tubeOf(*document, 1).setName("bad\xFF tube");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exported.text, "Name"),
              (std::vector<std::string>{"Test rocket", "Nose 1", "bad\xEF\xBF\xBD tube"}));
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});

    const Reimported back = reimport(exported.text);
    ASSERT_EQ(back.error, "");
    EXPECT_EQ(back.firstStagePartNames,
              (std::vector<std::string>{"Nose 1", "bad\xEF\xBF\xBD tube"}));
}

// Both in one export: the forbidden character is left out, the bytes that are no UTF-8 become
// U+FFFD, and the export gives the one warning of the characters it left out.
TEST(RockSimSaver, AForbiddenCharacterAndInvalidUtf8GiveOneWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    stageOf(*document, 1).getChild(0).setName("No\xC3se\x02");
    tubeOf(*document, 1)
        .setName(
            "\x80Tu\x0B"
            "be");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exported.text, "Name"),
              (std::vector<std::string>{"Test rocket", "No\xEF\xBF\xBDse", "\xEF\xBF\xBDTube"}));
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{std::string{QtRocket::OpenRocketSaver::kDroppedCharacters}});

    const Reimported back = reimport(exported.text);
    ASSERT_EQ(back.error, "");
    EXPECT_EQ(back.firstStagePartNames,
              (std::vector<std::string>{"No\xEF\xBF\xBDse", "\xEF\xBF\xBDTube"}));
}

// ============================================================================== numbers

// A NaN of the design is written as Java writes it, "NaN", and the export warns of it once.
TEST(RockSimSaver, ANaNIsWrittenAsJavaWritesItWithOneWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    tubeOf(*document, 1).setOverrideCGX(std::numeric_limits<double>::quiet_NaN());
    tubeOf(*document, 1).setCGOverridden(true);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    // The nose cone's, then the tube's.
    const std::vector<std::string> knownCGs = rktElementTexts(exported.text, "KnownCG");
    ASSERT_EQ(knownCGs.size(), 2U);
    EXPECT_NE(knownCGs.front(), "NaN");
    EXPECT_EQ(knownCGs.back(), "NaN");
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{std::string{RockSimExportContext::kNonFiniteNumbers}});
}

// The infinities are written as JAXB writes them, "INF" and "-INF"; one warning for an export,
// however many such numbers it holds.
TEST(RockSimSaver, InfinitiesAreWrittenAsJavaWritesThemWithOneWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(2);
    tubeOf(*document, 1).setMotorOverhang(std::numeric_limits<double>::infinity());
    tubeOf(*document, 2).setMotorOverhang(-std::numeric_limits<double>::infinity());
    stageOf(*document, 1).setOverrideCGX(std::numeric_limits<double>::quiet_NaN());
    stageOf(*document, 1).setCGOverridden(true);
    stageOf(*document, 1).setSubcomponentsOverriddenCG(true);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exported.text, "EngineOverhang"),
              (std::vector<std::string>{"INF", "-INF"}));
    EXPECT_EQ(rktElementText(exported.text, "Stage3CG"), "NaN");
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{std::string{RockSimExportContext::kNonFiniteNumbers}});
}

// An export of finite numbers has no such warning.
TEST(RockSimSaver, AnExportOfFiniteNumbersHasNoWarning)
{
    const Exported exported = exportOf(*documentOfStages(3));
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_FALSE(exported.text.contains("NaN"));
    EXPECT_FALSE(exported.text.contains("INF"));
}

// The warnings of an export are added to those the caller already has, in the order they arose:
// the stages left out, then the texts, then the numbers.
TEST(RockSimSaver, TheWarningsAreAddedToTheCallersInTheirOrder)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(4);
    tubeOf(*document, 1)
        .setName(
            "Tu\x01"
            "be");
    tubeOf(*document, 1).setMotorOverhang(std::numeric_limits<double>::infinity());
    QtRocket::WarningSet warnings;
    warnings.add("An earlier warning.");
    const QtRocket::Result<std::string> text = RockSimSaver::marshalToRockSim(*document, warnings);
    ASSERT_TRUE(text.has_value()) << text.error().toString();
    EXPECT_EQ(QtRocket::Test::warningTexts(warnings),
              (std::vector<std::string>{
                  "An earlier warning.",
                  RockSimExportContext::stageLeftOut("Stage 4"),
                  std::string{QtRocket::OpenRocketSaver::kDroppedCharacters},
                  std::string{RockSimExportContext::kNonFiniteNumbers},
              }));
}

// ============================================================================== the document

/// What an export must leave as it was.
struct DocumentState
{
    QtRocket::ModId          rocketModId;
    QtRocket::ModId          treeModId;
    bool                     saved{false};
    std::vector<std::string> stageNames;
    std::size_t              simulations{0};

    [[nodiscard]] bool operator==(const DocumentState&) const = default;
};

[[nodiscard]] DocumentState stateOf(const OpenRocketDocument& document)
{
    DocumentState state;
    state.rocketModId = document.getRocket().getModId();
    state.treeModId   = document.getRocket().getTreeModId();
    state.saved       = document.isSaved();
    state.simulations = document.getSimulationCount();
    for (const RocketComponent* const stage : document.getRocket().getChildren())
    {
        state.stageNames.push_back(stage->getName());
    }
    return state;
}

// The export works on a copy of the rocket: two exports of one document give the same text, and
// the document is as it was (RockSimSaver.java:100).
TEST(RockSimSaver, TwoExportsGiveTheSameTextAndLeaveTheDocumentAsItWas)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(4);
    tubeOf(*document, 1).setMotorMount(true);
    const DocumentState before = stateOf(*document);
    const Exported      first  = exportOf(*document);
    const Exported      second = exportOf(*document);
    ASSERT_EQ(first.errorMessage, "");
    EXPECT_EQ(first.text, second.text);
    EXPECT_EQ(first.warnings, second.warnings);
    EXPECT_TRUE(stateOf(*document) == before);
    EXPECT_EQ(rktElementTexts(second.text, "SerialNo"),
              (std::vector<std::string>{"1", "2", "3", "4"}));
}

// estimateFileSize() is the size of the text in bytes (Java counts UTF-16 code units, one less
// for this name), whatever the design holds: no design makes the export fail.
TEST(RockSimSaver, EstimateFileSizeIsTheTextsSizeInBytes)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(2);
    document->getRocket().setName("Caf\xC3\xA9");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_GT(exported.text.size(), 1000U);
    EXPECT_EQ(RockSimSaver::estimateFileSize(*document),
              static_cast<std::int64_t>(exported.text.size()));

    tubeOf(*document, 1).addChild(std::make_unique<QtRocket::PodSet>());
    document->addSimulation(
        std::make_shared<QtRocket::Simulation>(document.get(), document->getRocket()));
    const Exported withAPodAndASimulation = exportOf(*document);
    ASSERT_EQ(withAPodAndASimulation.errorMessage, "");
    EXPECT_GT(withAPodAndASimulation.text.size(), exported.text.size());
    EXPECT_EQ(RockSimSaver::estimateFileSize(*document),
              static_cast<std::int64_t>(withAPodAndASimulation.text.size()));
}

// ============================================================================== what Java leaves
// out

// Java has no branch for a rail button on a body tube and leaves it out without a word: the
// export leaves it out too, as RockSim has no rail button, and says so.
TEST(RockSimSaver, ARailButtonIsLeftOutWithAWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    tubeOf(*document, 1).addChild(std::make_unique<QtRocket::LaunchLug>()).setName("Lug");
    const Exported without = exportOf(*document);
    ASSERT_EQ(without.errorMessage, "");
    EXPECT_EQ(without.warnings, std::vector<std::string>{});
    EXPECT_EQ(rktElementText(without.text, "LastSerialNumber"), "3");

    tubeOf(*document, 1).addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{"The component 'Button' was left out of the RockSim file: "
                                       "the format has no place for it there."});
    EXPECT_EQ(exported.warnings,
              std::vector<std::string>{RockSimExportContext::componentLeftOut("Button")});
    EXPECT_FALSE(exported.text.contains("Button"));
    // The rest of the file is the one without the rail button.
    EXPECT_EQ(exported.text, without.text);
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "3");
}

// A stage's own override that covers its subcomponents is the design's known mass or CG of the
// stage, which the file holds (Stage3Mass, Stage3CG): it gives no warning. A part of the stage
// whose override covers what it holds does.
TEST(RockSimSaver, AStagesCoveringOverrideGivesNoWarningAndAPartsDoes)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    RocketComponent&                          stage    = stageOf(*document, 1);
    stage.setOverrideMass(0.5);
    stage.setMassOverridden(true);
    stage.setSubcomponentsOverriddenMass(true);
    stage.setOverrideCGX(0.12);
    stage.setCGOverridden(true);
    stage.setSubcomponentsOverriddenCG(true);
    const Exported ofTheStage = exportOf(*document);
    ASSERT_EQ(ofTheStage.errorMessage, "");
    EXPECT_EQ(ofTheStage.warnings, std::vector<std::string>{});
    EXPECT_EQ(rktElementText(ofTheStage.text, "Stage3Mass"), "500.0");
    EXPECT_EQ(rktElementText(ofTheStage.text, "Stage3CG"), "120.0");

    BodyTube& tube = tubeOf(*document, 1);
    tube.addChild(std::make_unique<QtRocket::LaunchLug>());
    tube.setOverrideMass(0.2);
    tube.setMassOverridden(true);
    tube.setSubcomponentsOverriddenMass(true);
    const Exported ofTheTube = exportOf(*document);
    ASSERT_EQ(ofTheTube.errorMessage, "");
    EXPECT_EQ(ofTheTube.warnings,
              std::vector<std::string>{RockSimExportContext::subcomponentOverride("Tube 1")});
    // The tube's override is its part's known mass, and the lug keeps its own.
    EXPECT_EQ(rktElementTexts(ofTheTube.text, "KnownMass").at(1), "200.0");
}

/// Overrides the mass of each of the stages @p numbers (from 1) of @p document's rocket at 500 g,
/// without covering its subcomponents.
void addMassToStages(OpenRocketDocument& document, std::initializer_list<std::size_t> numbers)
{
    for (const std::size_t number : numbers)
    {
        RocketComponent& stage = stageOf(document, number);
        stage.setOverrideMass(0.5);
        stage.setMassOverridden(true);
    }
}

// QtRocket's fix: a stage's override that does not cover its subcomponents, which the file holds
// as the mass and CG of the whole stage, gives a warning, for the stages of the file; the numbers
// are Java's. What it is for: in the design the stage weighs its parts and 500 g, and the import
// reads a stage of 500 g with its parts.
TEST(RockSimSaver, AStagesOverrideThatDoesNotCoverItsPartsGivesAWarning)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(4);
    addMassToStages(*document, {1, 3, 4});
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{
                                     RockSimExportContext::stageOverride("Stage 1"),
                                     RockSimExportContext::stageOverride("Stage 3"),
                                     RockSimExportContext::stageLeftOut("Stage 4"),
                                 }));
    EXPECT_EQ(rktTextsOfElements(exported.text, {"Stage3Mass", "Stage2Mass", "Stage1Mass"}),
              (std::vector<std::string>{"500.0", "0.0", "500.0"}));

    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::importRockSimBytes(bytesOf(exported.text));
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    const RocketComponent& back = imported->loaded.document->getRocket().getChild(0);
    EXPECT_FALSE(stageOf(*document, 1).isSubcomponentsOverriddenMass());
    EXPECT_TRUE(back.isMassOverridden());
    EXPECT_TRUE(back.isSubcomponentsOverriddenMass());
}

/// An override of a component: none, one of the component alone, or one that covers its
/// subcomponents.
enum class OverrideCase
{
    NONE,
    ALONE,
    COVERING,
};

/// What an export of a design of one stage gives when the rocket itself has the overrides
/// @p mass and @p cg: its warnings, after checking that the text is @p plain, that of the design
/// without them.
[[nodiscard]] std::vector<std::string> warningsOfARocketWith(const std::string& plain,
                                                             OverrideCase mass, OverrideCase cg)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    Rocket&                                   rocket   = document->getRocket();
    rocket.setOverrideMass(0.75);
    rocket.setMassOverridden(mass != OverrideCase::NONE);
    rocket.setSubcomponentsOverriddenMass(mass == OverrideCase::COVERING);
    rocket.setOverrideCGX(0.15);
    rocket.setCGOverridden(cg != OverrideCase::NONE);
    rocket.setSubcomponentsOverriddenCG(cg == OverrideCase::COVERING);
    const Exported exported = exportOf(*document);
    EXPECT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.text, plain);
    return exported.warnings;
}

// QtRocket's fix: neither RockSim's design nor Java's export has a place for an override of the
// rocket itself. One that covers the rocket's subcomponents gives the warning any component's
// does; a mass override that does not adds a mass to the design, which the file lacks, and gives
// one of its own; a CG override that does not cover them changes nothing in the design. The text
// is the same for all of them.
TEST(RockSimSaver, AnOverrideOfTheRocketItselfIsLeftOutWithAWarning)
{
    const std::string plain = exportOf(*documentOfStages(1)).text;
    ASSERT_NE(plain, "");
    const std::vector<std::string> none;
    const std::vector<std::string> covering{
        RockSimExportContext::subcomponentOverride("Test rocket")};
    const std::vector<std::string> added{RockSimExportContext::rocketOverride("Test rocket")};
    using enum OverrideCase;
    EXPECT_EQ(warningsOfARocketWith(plain, NONE, NONE), none);
    EXPECT_EQ(warningsOfARocketWith(plain, COVERING, NONE), covering);
    EXPECT_EQ(warningsOfARocketWith(plain, NONE, COVERING), covering);
    EXPECT_EQ(warningsOfARocketWith(plain, ALONE, NONE), added);
    EXPECT_EQ(warningsOfARocketWith(plain, NONE, ALONE), none);
    // A CG that covers the parts and a mass that adds to theirs: both.
    EXPECT_EQ(warningsOfARocketWith(plain, ALONE, COVERING),
              (std::vector<std::string>{covering.front(), added.front()}));
}

// The rocket's warning comes before those of its stages; a rocket without a stage, whose mass is
// its override's whatever it covers, has it too.
TEST(RockSimSaver, TheRocketsWarningIsTheFirst)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    document->getRocket().setMassOverridden(true);
    stageOf(*document, 1).setMassOverridden(true);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{
                                     RockSimExportContext::rocketOverride("Test rocket"),
                                     RockSimExportContext::stageOverride("Stage 1"),
                                 }));

    std::unique_ptr<Rocket> rocket = emptyRocket();
    rocket->setMassOverridden(true);
    rocket->setSubcomponentsOverriddenMass(true);
    const Exported ofNothing =
        exportOf(*OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket)));
    ASSERT_EQ(ofNothing.errorMessage, "");
    EXPECT_EQ(ofNothing.warnings,
              std::vector<std::string>{RockSimExportContext::rocketOverride("Test rocket")});
}

// The warnings of the parts come in the order the parts are met, before those of the design.
TEST(RockSimSaver, ThePartsWarningsComeInTheOrderOfTheDesign)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(4);
    tubeOf(*document, 2).addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    QtRocket::LaunchLug& lug =
        tubeOf(*document, 1).addChild(std::make_unique<QtRocket::LaunchLug>());
    lug.setName("Lugs");
    lug.setInstanceCount(2);
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{
                                     RockSimExportContext::launchLugInstances("Lugs", 2),
                                     RockSimExportContext::componentLeftOut("Button"),
                                     RockSimExportContext::stageLeftOut("Stage 4"),
                                 }));
}

// ============================================================================== the pods and the
// simulations

// A pod set on a body tube is an <ExternalPod> among the tube's parts, after the parts before it,
// and takes the serial number after theirs; the warnings of the design around it are given as
// without it.
TEST(RockSimSaver, APodSetIsAPartOfItsTube)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(4);
    BodyTube&                                 tube     = tubeOf(*document, 1);
    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    tube.addChild(std::make_unique<QtRocket::PodSet>()).setName("Pods");
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_TRUE(exported.errorCode == std::nullopt);
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{
                                     RockSimExportContext::componentLeftOut("Button"),
                                     RockSimExportContext::stageLeftOut("Stage 4"),
                                 }));
    // The default pod set has two instances: one pod each, named by the split.
    EXPECT_EQ(partNamesIn(exported.text, "Stage3Parts"),
              (std::vector<std::string>{"Nose 1", "Tube 1", "Pods #1", "Pods #2"}));
    EXPECT_EQ(rktElementTexts(exported.text, "Detachable"), (std::vector<std::string>{"0", "0"}));
    EXPECT_EQ(rktElementText(exported.text, "LastSerialNumber"), "6");
}

// A design's simulations follow its design, one <SimulationResults> each in the document's
// order (RockSimSaver.java:110); a design without one has the empty list.
TEST(RockSimSaver, TheSimulationsFollowTheDesign)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    const Exported                            without  = exportOf(*document);
    ASSERT_EQ(without.errorMessage, "");
    EXPECT_TRUE(without.text.contains("    </DesignInformation>\n    <SimulationResultsList/>\n"));
    EXPECT_EQ(rktElementTexts(without.text, "Comments"), std::vector<std::string>{});

    for (const std::string_view name : {"First flight", "Second flight"})
    {
        auto simulation =
            std::make_shared<QtRocket::Simulation>(document.get(), document->getRocket());
        simulation->setName(name);
        document->addSimulation(std::move(simulation));
    }
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_TRUE(
        exported.text.contains("    </DesignInformation>\n"
                               "    <SimulationResultsList>\n"
                               "        <SimulationResults>\n"));
    EXPECT_TRUE(
        exported.text.ends_with("        </SimulationResults>\n"
                                "    </SimulationResultsList>\n"
                                "</RockSimDocument>"));
    EXPECT_EQ(rktElementTexts(exported.text, "Comments"),
              (std::vector<std::string>{"First flight", "Second flight"}));
    // The design before the simulations is the one of the export without them.
    const std::size_t designEnd = without.text.find("    <SimulationResultsList/>");
    ASSERT_NE(designEnd, std::string::npos);
    EXPECT_EQ(exported.text.substr(0, designEnd), without.text.substr(0, designEnd));
}

// ============================================================================== loader bounds

/// The warnings QtRocket's RockSim import gives for the export @p text; one line with the error
/// when it does not load.
[[nodiscard]] std::vector<std::string> reimportWarnings(std::string_view text)
{
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::importRockSimBytes(bytesOf(text));
    if (!imported)
    {
        return {"not loaded: " + imported.error().toString()};
    }
    return QtRocket::Test::warningTexts(imported->loaded.warnings);
}

/// The number of components below the rocket of @p document.
[[nodiscard]] std::size_t componentCountOf(const OpenRocketDocument& document)
{
    return QtRocket::DocumentConfig::componentCount(document.getRocket());
}

/// A design of one stage whose body tube holds a pod set of @p pods instances, each a pod
/// without a part.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfPods(int pods)
{
    std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    auto& podSet = tubeOf(*document, 1).addChild(std::make_unique<QtRocket::PodSet>());
    podSet.setName("Pods");
    podSet.setInstanceCount(pods);
    return document;
}

// A pod set is written as one <ExternalPod> for each of its instances, so a design of two
// assemblies, a stage and a pod set, can have an export of more than the loader takes. The loader
// makes a pod set and a parallel stage for each <ExternalPod> while it reads it, so with a stage
// it takes 98 pods in full and refuses the parallel stage of the 99th: the export of 98 has no
// warning, and neither has its import; the export of 99 has the save warning, with the 101
// assemblies the load comes to, and its import the loader's.
TEST(RockSimSaver, PodsBeyondTheLoadersAssembliesGiveASaveWarning)
{
    const std::unique_ptr<OpenRocketDocument> within = documentOfPods(98);
    EXPECT_EQ(QtRocket::DocumentConfig::assemblyCount(within->getRocket()), 2U);
    const Exported exportedWithin = exportOf(*within);
    ASSERT_EQ(exportedWithin.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exportedWithin.text, "Detachable").size(), 98U);
    EXPECT_EQ(exportedWithin.warnings, std::vector<std::string>{});
    EXPECT_EQ(reimportWarnings(exportedWithin.text), std::vector<std::string>{});

    const std::unique_ptr<OpenRocketDocument> beyond = documentOfPods(99);
    EXPECT_EQ(QtRocket::DocumentConfig::assemblyCount(beyond->getRocket()), 2U);
    const Exported exportedBeyond = exportOf(*beyond);
    ASSERT_EQ(exportedBeyond.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exportedBeyond.text, "Detachable").size(), 99U);
    EXPECT_EQ(QtRocket::DocumentConfig::kMaxAssemblies, 100U);
    EXPECT_EQ(
        exportedBeyond.warnings,
        std::vector<std::string>{QtRocket::OpenRocketSaver::assembliesBeyondLoaderBound(101)});
    EXPECT_EQ(reimportWarnings(exportedBeyond.text),
              std::vector<std::string>{QtRocket::LoaderWarnings::tooManyAssemblies(
                  QtRocket::ParallelStage().getComponentName())});
}

/// A design of one stage whose body tube holds a cluster of nine inner tubes, each of which holds
/// a cluster of nine with @p masses mass components: 1 + 1 + @p masses components in the tube,
/// and 9 * (1 + 9 * (1 + @p masses)) parts of its export.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfClusters(int masses)
{
    const QtRocket::ClusterConfiguration& nine =
        QtRocket::ClusterConfiguration::configurations().back();
    std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    auto& outer = tubeOf(*document, 1).addChild(std::make_unique<QtRocket::InnerTube>());
    outer.setName("Outer cluster");
    outer.setClusterConfiguration(nine);
    auto& inner = outer.addChild(std::make_unique<QtRocket::InnerTube>());
    inner.setName("Inner cluster");
    inner.setClusterConfiguration(nine);
    for (int i = 0; i < masses; ++i)
    {
        inner.addChild(std::make_unique<QtRocket::MassComponent>()).setName("Mass");
    }
    return document;
}

// A cluster is written as one inner tube for each of its tubes, each with the cluster's children,
// so a design of 16 components can have an export of more components than the loader takes: a
// nose cone, a body tube and 9 * (1 + 9 * (1 + 11)) = 981 inner tubes and mass components are 983
// parts, with the stage 984 components, within the thousand; with a twelfth mass component they
// are 1065.
TEST(RockSimSaver, ClustersBeyondTheLoadersComponentsGiveASaveWarning)
{
    EXPECT_EQ(QtRocket::ClusterConfiguration::configurations().back().getClusterCount(), 9);
    EXPECT_EQ(QtRocket::DocumentConfig::kMaxComponents, 1000U);

    const std::unique_ptr<OpenRocketDocument> within = documentOfClusters(11);
    EXPECT_EQ(componentCountOf(*within), 16U);
    const Exported exportedWithin = exportOf(*within);
    ASSERT_EQ(exportedWithin.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exportedWithin.text, "SerialNo").size(), 983U);
    EXPECT_EQ(exportedWithin.warnings, std::vector<std::string>{});

    const std::unique_ptr<OpenRocketDocument> beyond = documentOfClusters(12);
    EXPECT_EQ(componentCountOf(*beyond), 17U);
    const Exported exportedBeyond = exportOf(*beyond);
    ASSERT_EQ(exportedBeyond.errorMessage, "");
    EXPECT_EQ(rktElementTexts(exportedBeyond.text, "SerialNo").size(), 1064U);
    EXPECT_EQ(
        exportedBeyond.warnings,
        std::vector<std::string>{QtRocket::OpenRocketSaver::componentsBeyondLoaderBound(1065)});
}

// The loader on those two exports: it reads the 984 components without a warning, and of the
// 1065 it refuses the inner tubes past the thousand, each with its mass components. Run by hand:
// the import of a thousand components takes most of a minute in a debug build (the tests of the
// assemblies and of the nesting hold the save warnings to the loader in every run).
TEST(RockSimSaver, DISABLED_TheLoaderAgreesAboutClustersBeyondItsComponents)
{
    const Exported within = exportOf(*documentOfClusters(11));
    ASSERT_EQ(within.errorMessage, "");
    EXPECT_EQ(reimportWarnings(within.text), std::vector<std::string>{});

    const Exported beyond = exportOf(*documentOfClusters(12));
    ASSERT_EQ(beyond.errorMessage, "");
    EXPECT_EQ(reimportWarnings(beyond.text),
              std::vector<std::string>{QtRocket::LoaderWarnings::tooManyComponents(
                  QtRocket::InnerTube().getComponentName())});
}

/// A design of one stage whose body tube holds @p tubes inner tubes, each in the one before it:
/// the innermost stands 2 + @p tubes levels below the rocket.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> documentOfNestedTubes(int tubes)
{
    std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    RocketComponent*                    parent   = &tubeOf(*document, 1);
    for (int i = 0; i < tubes; ++i)
    {
        parent = &parent->addChild(std::make_unique<QtRocket::InnerTube>());
    }
    return document;
}

// A part more levels below the rocket than the loader reads: the hundredth level is read, the
// export of a part at the next has the save warning, and its import the loader's for the element
// it passes over.
TEST(RockSimSaver, APartNestedDeeperThanTheLoaderReadsGivesASaveWarning)
{
    EXPECT_EQ(QtRocket::ComponentHandler::kMaxDepth, 100);
    const Exported within = exportOf(*documentOfNestedTubes(98));
    ASSERT_EQ(within.errorMessage, "");
    EXPECT_EQ(within.warnings, std::vector<std::string>{});
    EXPECT_EQ(reimportWarnings(within.text), std::vector<std::string>{});

    const Exported beyond = exportOf(*documentOfNestedTubes(99));
    ASSERT_EQ(beyond.errorMessage, "");
    EXPECT_EQ(beyond.warnings,
              std::vector<std::string>{QtRocket::OpenRocketSaver::nestingBeyondLoaderBound(101)});
    EXPECT_EQ(reimportWarnings(beyond.text),
              std::vector<std::string>{
                  QtRocket::LoaderWarnings::rockSimElementNestedTooDeeply("BodyTube")});
}

// A parachute of more lines than the loader takes for a count: the save warning with how many
// such counts there are and the largest, and the loader's for each on the way back.
TEST(RockSimSaver, AParachuteOfMoreLinesThanTheLoaderTakesGivesASaveWarning)
{
    EXPECT_EQ(QtRocket::DocumentConfig::kMaxCount, 10000);
    const std::unique_ptr<OpenRocketDocument> document = documentOfStages(1);
    auto& first = tubeOf(*document, 1).addChild(std::make_unique<QtRocket::Parachute>());
    first.setLineCount(10000);
    const Exported within = exportOf(*document);
    ASSERT_EQ(within.errorMessage, "");
    EXPECT_EQ(within.warnings, std::vector<std::string>{});
    EXPECT_EQ(reimportWarnings(within.text), std::vector<std::string>{});

    first.setLineCount(10001);
    tubeOf(*document, 1).addChild(std::make_unique<QtRocket::Parachute>()).setLineCount(20000);
    const Exported beyond = exportOf(*document);
    ASSERT_EQ(beyond.errorMessage, "");
    EXPECT_EQ(beyond.warnings, std::vector<std::string>{
                                   QtRocket::OpenRocketSaver::countsBeyondLoaderBound(2, 20000)});
    EXPECT_EQ(reimportWarnings(beyond.text),
              std::vector<std::string>{QtRocket::LoaderWarnings::countAboveBound(10000)});
}

// The warnings of the loader's bounds come after the export's others, in the .ork save's order.
TEST(RockSimSaver, TheBoundWarningsFollowTheOthersInTheOrkSavesOrder)
{
    const std::unique_ptr<OpenRocketDocument> document = documentOfPods(99);
    document->getRocket().setName("bad\x01name");
    BodyTube& tube = tubeOf(*document, 1);
    tube.addChild(std::make_unique<QtRocket::RailButton>()).setName("Button");
    tube.addChild(std::make_unique<QtRocket::Parachute>()).setLineCount(10001);
    RocketComponent* parent = &tube;
    for (int i = 0; i < 99; ++i)
    {
        parent = &parent->addChild(std::make_unique<QtRocket::InnerTube>());
    }
    const Exported exported = exportOf(*document);
    ASSERT_EQ(exported.errorMessage, "");
    EXPECT_EQ(exported.warnings, (std::vector<std::string>{
                                     RockSimExportContext::componentLeftOut("Button"),
                                     std::string{QtRocket::OpenRocketSaver::kDroppedCharacters},
                                     QtRocket::OpenRocketSaver::nestingBeyondLoaderBound(101),
                                     QtRocket::OpenRocketSaver::assembliesBeyondLoaderBound(101),
                                     QtRocket::OpenRocketSaver::countsBeyondLoaderBound(1, 10001),
                                 }));
}

}  // namespace
