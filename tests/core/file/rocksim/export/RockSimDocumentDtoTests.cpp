#include "QtRocket/file/rocksim/export/RockSimDocumentDto.h"

// The document of the RockSim export and what it holds down to the stages: the port of
// OpenRocket's RockSimDocumentDTOTest.testDTO(), whose tree is written byte for byte as JAXB
// writes it (the goldens' text-rules/hand-made.rkt, tools/openrocket-interchange), and the rules
// of RockSimDocumentDTO, RockSimDesignDTO and RocketDesignDTO one by one. The other methods of
// RockSimDocumentDTOTest export whole designs: TubeCouplerDtoTests.cpp, InnerBodyTubeDtoTests.cpp
// and PodSetDtoTests.cpp port them, but testRoundTrip, which saves a file.

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/rocksim/export/NoseConeDto.h"
#include "QtRocket/file/rocksim/export/RockSimDesignDto.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimXmlWriter.h"
#include "QtRocket/file/rocksim/export/RocketDesignDto.h"
#include "QtRocket/file/rocksim/export/SimulationResultsListDto.h"
#include "QtRocket/file/rocksim/export/StageDto.h"
#include "QtRocket/util/Error.h"
#include "file/rocksim/export/RockSimExportTestSupport.h"
#include "goldens/GoldenRockSimExport.h"

namespace
{

using QtRocket::RocketDesignDto;
using QtRocket::RockSimDesignDto;
using QtRocket::RockSimDocumentDto;
using QtRocket::RockSimExportContext;
using QtRocket::RockSimXmlWriter;
using QtRocket::StageDto;
using QtRocket::Test::rktDesignTextOf;
using QtRocket::Test::rktElementText;
using QtRocket::Test::rktFieldNames;

/// The text @p document writes.
[[nodiscard]] std::string documentTextOf(const RockSimDocumentDto& document)
{
    RockSimXmlWriter writer;
    document.write(writer);
    return writer.text();
}

/// The goldens' text of the tree of RockSimDocumentDTOTest.testDTO() as JAXB writes it, or an
/// empty one after reporting why it cannot be read.
[[nodiscard]] std::string handMadeGolden()
{
    const QtRocket::Result<QtRocket::Test::GoldenRockSimExportCase> golden =
        QtRocket::Test::loadGoldenRockSimExportCase("text-rules");
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    const QtRocket::Test::GoldenRockSimExportFile* const exported =
        golden->findExport("hand-made.rkt");
    if (exported == nullptr)
    {
        ADD_FAILURE() << "text-rules has no export hand-made.rkt";
        return {};
    }
    return exported->text;
}

/// A stage with one part, a part of the tests' own.
[[nodiscard]] StageDto stageWithAPart(RockSimExportContext& context)
{
    StageDto stage;
    stage.addExternalPart(std::make_unique<QtRocket::Test::TestPartDto>(context));
    return stage;
}

// Port of RockSimDocumentDTOTest.testDTO (RockSimDocumentDTOTest.java:56): a nose cone with a
// base diameter and a CG in a stage, the stage as the design's Stage3, the design named "Test" in
// a document, marshalled. Java's test checks nothing of the text ("TODO need checks here to
// validation that correct things were done"): here the text is the one JAXB wrote for the same
// tree, byte for byte.
TEST(RockSimDocumentDto, Dto)
{
    RockSimExportContext context;

    auto noseCone = std::make_unique<QtRocket::NoseConeDto>(context);
    noseCone->setBaseDia(10.0);
    noseCone->setCalcCG(1.3);

    StageDto stage1;
    stage1.addExternalPart(std::move(noseCone));

    RocketDesignDto design2;
    design2.setName("Test");
    design2.setStage3(std::move(stage1));

    RockSimDesignDto design;
    design.setDesign(std::move(design2));
    RockSimDocumentDto message;
    message.setDesign(std::move(design));

    const std::string response = documentTextOf(message);

    const std::string golden = handMadeGolden();
    ASSERT_FALSE(golden.empty());
    EXPECT_EQ(response, golden);
}

// A document made by hand has neither a design nor a simulation list: Java's null fields, which
// JAXB leaves out. The file version is always "4".
TEST(RockSimDocumentDto, ADocumentWithoutADesignWritesItsVersionAlone)
{
    EXPECT_EQ(RockSimDocumentDto::kVersion, "4");
    EXPECT_EQ(documentTextOf(RockSimDocumentDto()),
              "<RockSimDocument>\n"
              "    <FileVersion>4</FileVersion>\n"
              "</RockSimDocument>");
}

// The simulation list of a design without a simulation is an empty element, after the design.
TEST(RockSimDocumentDto, AnEmptySimulationListIsAnEmptyElementAfterTheDesign)
{
    RockSimDocumentDto document;
    document.setSimulationResultsList(QtRocket::SimulationResultsListDto());
    EXPECT_EQ(documentTextOf(document),
              "<RockSimDocument>\n"
              "    <FileVersion>4</FileVersion>\n"
              "    <SimulationResultsList/>\n"
              "</RockSimDocument>");

    document.setDesign(RockSimDesignDto());
    EXPECT_EQ(documentTextOf(document),
              "<RockSimDocument>\n"
              "    <FileVersion>4</FileVersion>\n"
              "    <DesignInformation/>\n"
              "    <SimulationResultsList/>\n"
              "</RockSimDocument>");
}

// The design's placeholder without a design is an empty element (Java's null field); with one it
// holds the element RocketDesign.
TEST(RockSimDocumentDto, TheDesignInformationHoldsTheRocketDesign)
{
    RockSimDesignDto placeholder;
    placeholder.setDesign(RocketDesignDto());
    RockSimDocumentDto document;
    document.setDesign(std::move(placeholder));
    const std::string text = documentTextOf(document);
    EXPECT_TRUE(
        text.starts_with("<RockSimDocument>\n"
                         "    <FileVersion>4</FileVersion>\n"
                         "    <DesignInformation>\n"
                         "        <RocketDesign>\n"
                         "            <StageCount>1</StageCount>\n"));
    EXPECT_TRUE(
        text.ends_with("            <Stage1Parts/>\n"
                       "        </RocketDesign>\n"
                       "    </DesignInformation>\n"
                       "</RockSimDocument>"));
}

// A design made by hand has Java's defaults (RocketDesignDTO.java:16-76): no name, which JAXB
// leaves out, one stage, the last serial number -1, the view state RockSim keeps, no mass and no
// CG, and three stages without a part.
TEST(RockSimDocumentDto, ARocketDesignMadeByHandHasJavasDefaults)
{
    EXPECT_EQ(rktDesignTextOf(RocketDesignDto()),
              "<RocketDesign>\n"
              "    <StageCount>1</StageCount>\n"
              "    <DisplayFlags>7</DisplayFlags>\n"
              "    <ViewType>0</ViewType>\n"
              "    <ViewStageCount>3</ViewStageCount>\n"
              "    <ViewTypeEdit>0</ViewTypeEdit>\n"
              "    <ViewStageCountEdit>3</ViewStageCountEdit>\n"
              "    <ZoomFactor>0.0</ZoomFactor>\n"
              "    <ZoomFactorEdit>0.0</ZoomFactorEdit>\n"
              "    <ScrollPosX>0</ScrollPosX>\n"
              "    <ScrollPosY>0</ScrollPosY>\n"
              "    <ScrollPosXEdit>0</ScrollPosXEdit>\n"
              "    <ScrollPosYEdit>0</ScrollPosYEdit>\n"
              "    <ThreeDFlags>0</ThreeDFlags>\n"
              "    <ThreeDFlagsEdit>0</ThreeDFlagsEdit>\n"
              "    <LastSerialNumber>-1</LastSerialNumber>\n"
              "    <Stage3Mass>0.0</Stage3Mass>\n"
              "    <Stage2Mass>0.0</Stage2Mass>\n"
              "    <Stage1Mass>0.0</Stage1Mass>\n"
              "    <Stage3CG>0.0</Stage3CG>\n"
              "    <Stage2CGAlone>0.0</Stage2CGAlone>\n"
              "    <Stage1CGAlone>0.0</Stage1CGAlone>\n"
              "    <Stage321CG>0.0</Stage321CG>\n"
              "    <Stage32CG>0.0</Stage32CG>\n"
              "    <CPCalcFlags>1</CPCalcFlags>\n"
              "    <CPSimFlags>1</CPSimFlags>\n"
              "    <UseKnownMass>0</UseKnownMass>\n"
              "    <Stage3Parts/>\n"
              "    <Stage2Parts/>\n"
              "    <Stage1Parts/>\n"
              "</RocketDesign>");
}

// The design's 30 elements in JAXB's order, the order of RocketDesignDTO's fields, the name
// first.
TEST(RockSimDocumentDto, ARocketDesignWritesItsThirtyElementsInJaxbsOrder)
{
    RocketDesignDto design;
    design.setName("");
    const std::string text = rktDesignTextOf(design);
    EXPECT_EQ(rktFieldNames(text),
              (std::vector<std::string>{
                  "Name",           "StageCount",    "DisplayFlags",       "ViewType",
                  "ViewStageCount", "ViewTypeEdit",  "ViewStageCountEdit", "ZoomFactor",
                  "ZoomFactorEdit", "ScrollPosX",    "ScrollPosY",         "ScrollPosXEdit",
                  "ScrollPosYEdit", "ThreeDFlags",   "ThreeDFlagsEdit",    "LastSerialNumber",
                  "Stage3Mass",     "Stage2Mass",    "Stage1Mass",         "Stage3CG",
                  "Stage2CGAlone",  "Stage1CGAlone", "Stage321CG",         "Stage32CG",
                  "CPCalcFlags",    "CPSimFlags",    "UseKnownMass",       "Stage3Parts",
                  "Stage2Parts",    "Stage1Parts"}));
    // An empty name is an element with an empty text, not an empty element.
    EXPECT_TRUE(text.contains("    <Name></Name>\n"));
}

// Each setter sets its element.
TEST(RockSimDocumentDto, ARocketDesignsSettersSetTheirElements)
{
    RocketDesignDto design;
    design.setName("Alpha & Omega");
    design.setStageCount(2);
    design.setLastSerialNumber(17);
    design.setStage3Mass(1.5);
    design.setStage2Mass(2.5);
    design.setStage1Mass(3.5);
    design.setStage3CG(4.5);
    design.setStage2CGAlone(5.5);
    design.setStage1CGAlone(6.5);
    design.setUseKnownMass(1);
    const std::string text = rktDesignTextOf(design);
    EXPECT_EQ(rktElementText(text, "Name"), "Alpha &amp; Omega");
    EXPECT_EQ(rktElementText(text, "StageCount"), "2");
    EXPECT_EQ(rktElementText(text, "LastSerialNumber"), "17");
    EXPECT_EQ(rktElementText(text, "Stage3Mass"), "1.5");
    EXPECT_EQ(rktElementText(text, "Stage2Mass"), "2.5");
    EXPECT_EQ(rktElementText(text, "Stage1Mass"), "3.5");
    EXPECT_EQ(rktElementText(text, "Stage3CG"), "4.5");
    EXPECT_EQ(rktElementText(text, "Stage2CGAlone"), "5.5");
    EXPECT_EQ(rktElementText(text, "Stage1CGAlone"), "6.5");
    EXPECT_EQ(rktElementText(text, "UseKnownMass"), "1");
    // The CGs of the stages together have no setter: always 0.0 (OpenRocket bug 183).
    EXPECT_EQ(rktElementText(text, "Stage321CG"), "0.0");
    EXPECT_EQ(rktElementText(text, "Stage32CG"), "0.0");
}

/// The serial numbers of the parts in the element @p stageElement of the design text @p text
/// (none for an empty element).
[[nodiscard]] std::vector<std::string> serialNumbersIn(std::string_view text,
                                                       std::string_view stageElement)
{
    const std::string open  = "<" + std::string{stageElement} + ">";
    const std::string close = "</" + std::string{stageElement} + ">";
    const std::size_t from  = text.find(open);
    const std::size_t to    = text.find(close);
    if (from == std::string_view::npos || to == std::string_view::npos)
    {
        return {};
    }
    return QtRocket::Test::rktElementTexts(text.substr(from, to - from), "SerialNo");
}

// The three stages are written into Stage3Parts, Stage2Parts and Stage1Parts, each with its own
// parts.
TEST(RockSimDocumentDto, ARocketDesignWritesEachStageIntoItsElement)
{
    RockSimExportContext context;
    RocketDesignDto      design;
    design.setStage3(stageWithAPart(context));
    design.setStage2(stageWithAPart(context));
    design.setStage1(stageWithAPart(context));
    const std::string text = rktDesignTextOf(design);
    EXPECT_EQ(serialNumbersIn(text, "Stage3Parts"), std::vector<std::string>{"1"});
    EXPECT_EQ(serialNumbersIn(text, "Stage2Parts"), std::vector<std::string>{"2"});
    EXPECT_EQ(serialNumbersIn(text, "Stage1Parts"), std::vector<std::string>{"3"});

    RocketDesignDto onlyTheSecond;
    onlyTheSecond.setStage2(stageWithAPart(context));
    const std::string second = rktDesignTextOf(onlyTheSecond);
    EXPECT_TRUE(second.contains("    <Stage3Parts/>\n    <Stage2Parts>\n        <Part>\n"));
    EXPECT_TRUE(
        second.ends_with("        </Part>\n    </Stage2Parts>\n    <Stage1Parts/>\n"
                         "</RocketDesign>"));
}

}  // namespace
