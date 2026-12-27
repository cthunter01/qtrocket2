#include "QtRocket/file/rocksim/RockSimLoader.h"

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/file/rocksim/export/RockSimSaver.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FreeformFinSet.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/rocket/Transition.h"
#include "QtRocket/rocket/TransitionShape.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/MathUtil.h"
#include "TestPaths.h"
#include "file/openrocket/HandlerTestSupport.h"

// RockSimLoader: a RockSim document read into a document. First what the loader does around the
// handlers, on small documents and on the rocket and stages of OpenRocket's test files (the names
// and stages OpenRocket's import gives them: the scout's probe-output-clean.txt and
// extra-output.txt); then the ports of OpenRocket's RockSimLoaderTest, on the test files of
// tests/data/rkt/ (Java loads each file twice, through its helper loadRockSimRocket() and again
// through the same code inline: one load here; Java's DocumentLoadingContext with a document and
// a motor finder is HandlerFixture's context).

namespace
{

using QtRocket::ComponentKind;
using QtRocket::Coordinate;
using QtRocket::DocumentLoadingContext;
using QtRocket::ErrorCode;
using QtRocket::FreeformFinSet;
using QtRocket::LoaderWarnings;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::RockSimLoader;
using QtRocket::StorageOptions;
using QtRocket::stringToBytes;
using QtRocket::Transition;
using QtRocket::TransitionShape;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

constexpr double kEpsilon = QtRocket::MathUtil::kEpsilon;

/// Loads @p text into the document of @p fixture.
[[nodiscard]] Result<void> loadText(HandlerFixture& fixture, std::string_view text,
                                    WarningSet& warnings)
{
    return RockSimLoader::load(fixture.context(), stringToBytes(text), warnings);
}

/// The message of the failure of @p result, or "" when there is none.
[[nodiscard]] std::string loadFailure(const Result<void>& result)
{
    return result.has_value() ? std::string() : result.error().message;
}

constexpr std::string_view kDesign =
    "<RockSimDocument>\n<FileVersion>4</FileVersion>\n<DesignInformation>\n<RocketDesign>\n"
    "<Name>Small</Name>\n<StageCount>2</StageCount>\n<Stage3Mass>100</Stage3Mass>\n"
    "<Stage3Parts>\n</Stage3Parts>\n<Stage2Parts>\n</Stage2Parts>\n</RocketDesign>\n"
    "</DesignInformation>\n<SimulationResultsList>\n<SimulationResults/>\n"
    "</SimulationResultsList>\n</RockSimDocument>\n";

TEST(RockSimLoader, ReadsTheDesignAndMakesTheDocumentARockSimOne)
{
    HandlerFixture fixture;
    // What the load clears.
    fixture.document().setFile(std::filesystem::path("old.ork"));
    fixture.document().addUndoPosition("Before");
    fixture.rocket().setName("Before");
    ASSERT_TRUE(fixture.document().isUndoAvailable());

    WarningSet         warnings;
    const Result<void> loaded = loadText(fixture, kDesign, warnings);
    EXPECT_TRUE(loaded.has_value()) << loadFailure(loaded);
    EXPECT_EQ(warnings.size(), 0U);
    EXPECT_EQ(fixture.rocket().getName(), "Small");
    ASSERT_EQ(fixture.rocket().getChildCount(), 2U);
    EXPECT_TRUE(fixture.rocket().getChild(0).isMassOverridden());
    EXPECT_EQ(fixture.rocket().getChild(0).getOverrideMass(), 0.1);
    // RockSimLoader.java:62-64.
    EXPECT_EQ(fixture.document().getFile(), std::nullopt);
    EXPECT_FALSE(fixture.document().isUndoAvailable());
    EXPECT_EQ(fixture.document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::ROCKSIM);
    // A RockSim file imports no simulation.
    EXPECT_TRUE(fixture.document().getSimulations().empty());
}

// OpenRocket's import of E13-unknown-root.rkt: the empty rocket.
TEST(RockSimLoader, AnotherDocumentElementLoadsTheEmptyRocket)
{
    HandlerFixture     fixture;
    WarningSet         warnings;
    const Result<void> loaded =
        loadText(fixture, "<RockSimDocumentX><DesignInformation/></RockSimDocumentX>", warnings);
    EXPECT_TRUE(loaded.has_value());
    EXPECT_EQ(warningTexts(warnings), (Texts{"Unknown element RockSimDocumentX, ignoring."}));
    EXPECT_EQ(fixture.rocket().getChildCount(), 0U);
    EXPECT_EQ(fixture.document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::ROCKSIM);
}

TEST(RockSimLoader, MalformedXmlFailsWithJavasMessage)
{
    HandlerFixture fixture;
    fixture.document().setFile(std::filesystem::path("old.ork"));
    WarningSet         warnings;
    const Result<void> loaded =
        loadText(fixture, "<RockSimDocument><DesignInformation></RockSimDocument>", warnings);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().code, ErrorCode::PARSE);
    EXPECT_EQ(loaded.error().message, "Malformed XML in input.");
    // None of the steps after the reading has run.
    EXPECT_EQ(fixture.document().getFile(), std::optional(std::filesystem::path("old.ork")));
    EXPECT_EQ(fixture.document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
}

TEST(RockSimLoader, AnEncodingTheReaderDoesNotKnowIsAnIoError)
{
    HandlerFixture     fixture;
    WarningSet         warnings;
    const Result<void> loaded = loadText(
        fixture, R"(<?xml version="1.0" encoding="klingon"?><RockSimDocument/>)", warnings);
    ASSERT_FALSE(loaded.has_value());
    EXPECT_EQ(loaded.error().code, ErrorCode::IO);
    EXPECT_EQ(loaded.error().message, "I/O error: klingon");
}

/// Whether the design kDesign loads in @p context.
[[nodiscard]] bool loadsTheDesign(const DocumentLoadingContext& context)
{
    WarningSet warnings;
    return RockSimLoader::load(context, stringToBytes(kDesign), warnings).has_value();
}

TEST(RockSimLoader, AContextWithoutADocumentIsAProgrammingError)
{
    const DocumentLoadingContext context;
    EXPECT_THROW(static_cast<void>(loadsTheDesign(context)), QtRocket::BugError);
}

// Not OpenRocket's: parts nest no deeper than the .ork loader's components. A file of a
// thousand subassemblies within each other loads with one warning.
TEST(RockSimLoader, PartsNestedTooDeeplyAreNotRead)
{
    constexpr int kLevels = 1000;
    std::string   text    = "<RockSimDocument><DesignInformation><RocketDesign><Stage3Parts>";
    for (int i = 0; i < kLevels; ++i)
    {
        text += "<SubAssembly><AttachedParts>";
    }
    for (int i = 0; i < kLevels; ++i)
    {
        text += "</AttachedParts></SubAssembly>";
    }
    text += "</Stage3Parts></RocketDesign></DesignInformation></RockSimDocument>";
    HandlerFixture     fixture;
    WarningSet         warnings;
    const Result<void> loaded = loadText(fixture, text, warnings);
    EXPECT_TRUE(loaded.has_value());
    EXPECT_EQ(warningTexts(warnings),
              (Texts{LoaderWarnings::rockSimElementNestedTooDeeply("SubAssembly")}));
}

// --------------------------------------------------------------------- the test files

/// A RockSim test file and what OpenRocket's import makes of its rocket.
struct TestFile
{
    std::string_view name;
    std::string_view rocketName;
    /// The axial stages (OpenRocket's stage counts also count the parallel stages of pods).
    std::size_t stages;
};

constexpr std::array<TestFile, 11> kTestFiles{{
    {.name = "BodyTubeChildrenTest.rkt", .rocketName = "Body Tube Children Test", .stages = 1},
    {.name = "FinsOnTransitions.rkt", .rocketName = "FinsOnTransitions", .stages = 1},
    // No <Name> of the rocket: Rocket's default.
    {.name = "PodFins.rkt", .rocketName = "Rocket", .stages = 1},
    {.name = "PodTest.rkt", .rocketName = "Pod Test", .stages = 1},
    {.name = "rocksimTestRocket1.rkt", .rocketName = "FooBar Test", .stages = 1},
    {.name       = "rocksimTestRocket2.rkt",
     .rocketName = "Three Stage Everything Included Rocket",
     .stages     = 3},
    {.name       = "rocksimTestRocket3.rkt",
     .rocketName = "Three Stage Everything Included Rocket - Override Total Mass/CG",
     .stages     = 3},
    {.name = "SubAssemblyTest.rkt", .rocketName = "SubAssembly Test", .stages = 1},
    {.name = "TubeFins1.rkt", .rocketName = "Airplane Look-A-Like Design", .stages = 1},
    {.name = "TubeFins2.rkt", .rocketName = "Airplane Look-A-Like Design", .stages = 1},
    {.name = "apocdecals.rkt", .rocketName = "apocalypse", .stages = 1},
}};

/// What loading the test file @p file gives, as a line: "<file>: <rocket name>, <stages>
/// stages, <file type>", or the failure.
[[nodiscard]] std::string loadedTestFile(const TestFile& file)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(QtRocket::Test::testDataDir() / "rkt" / file.name);
    if (!bytes)
    {
        return std::string(file.name) + ": " + bytes.error().message;
    }
    HandlerFixture     fixture;
    WarningSet         warnings;
    const Result<void> loaded = RockSimLoader::load(fixture.context(), *bytes, warnings);
    if (!loaded)
    {
        return std::string(file.name) + ": " + loaded.error().message;
    }
    return std::format("{}: {}, {} stages, {}", file.name, fixture.rocket().getName(),
                       fixture.rocket().getChildCount(),
                       QtRocket::name(fixture.document().getDefaultStorageOptions().getFileType()));
}

TEST(RockSimLoader, LoadsTheRocketAndStagesOfOpenRocketsTestFiles)
{
    for (const TestFile& file : kTestFiles)
    {
        EXPECT_EQ(loadedTestFile(file), std::format("{}: {}, {} stages, ROCKSIM", file.name,
                                                    file.rocketName, file.stages));
    }
}

/// What overrides @p stage: "mass <kg>, cg <m>, subcomponents <mass> <cg>", "none" for a mass or
/// a CG that is not overridden.
[[nodiscard]] std::string overrideOf(const RocketComponent& stage)
{
    return std::format(
        "mass {}, cg {}, subcomponents {} {}",
        stage.isMassOverridden() ? std::format("{}", stage.getOverrideMass()) : "none",
        stage.isCGOverridden() ? std::format("{}", stage.getOverrideCGX()) : "none",
        stage.isSubcomponentsOverriddenMass(), stage.isSubcomponentsOverriddenCG());
}

/// What overrides the first stage of the test file @p name, as overrideOf() says it.
[[nodiscard]] std::string stageOverrideOf(std::string_view name)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(QtRocket::Test::testDataDir() / "rkt" / name);
    HandlerFixture fixture;
    WarningSet     warnings;
    if (!bytes || !RockSimLoader::load(fixture.context(), *bytes, warnings) ||
        fixture.rocket().getChildCount() == 0)
    {
        return "not loaded";
    }
    return overrideOf(fixture.rocket().getChild(0));
}

// OpenRocket's own export writes the computed CG as Stage3CG, which its import takes as an
// override (bug 183, fixed in the export: run 2): apocdecals.rkt's stage is overridden with
// 4000 g at 1058.29 mm, BodyTubeChildrenTest.rkt's at 426.6301716552979 mm.
TEST(RockSimLoader, TheStageOverridesOfOpenRocketsOwnExports)
{
    EXPECT_EQ(
        stageOverrideOf("apocdecals.rkt"),
        std::format("mass {}, cg {}, subcomponents true true", 4000.0 / 1000, 1058.29 / 1000));
    EXPECT_EQ(stageOverrideOf("BodyTubeChildrenTest.rkt"),
              std::format("mass none, cg {}, subcomponents false true", 426.6301716552979 / 1000));
    EXPECT_EQ(stageOverrideOf("rocksimTestRocket1.rkt"),
              "mass none, cg none, subcomponents false false");
}

/// A design of @p stages stages, each with a body tube 200 mm long, the first with a nose cone
/// before it; its events enabled as a design's are.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> designOfStages(int stages)
{
    auto rocket = std::make_unique<QtRocket::Rocket>();
    rocket->setName("Round trip");
    for (int n = 1; n <= stages; ++n)
    {
        auto& stage = rocket->addChild(std::make_unique<QtRocket::AxialStage>());
        stage.setName(std::format("Stage {}", n));
        if (n == 1)
        {
            stage.addChild(
                std::make_unique<QtRocket::NoseCone>(TransitionShape::OGIVE, 0.1, 0.0125));
        }
        stage.addChild(std::make_unique<QtRocket::BodyTube>(0.2, 0.0125, 0.001));
    }
    rocket->enableEvents();
    return QtRocket::OpenRocketDocumentFactory::createDocumentFromRocket(std::move(rocket));
}

/// Overrides the CG of the stage @p n (from 1) of @p document's rocket, with what it holds, at
/// @p cg metres.
void overrideStageCG(OpenRocketDocument& document, std::size_t n, double cg)
{
    RocketComponent& stage = document.getRocket().getChild(n - 1);
    stage.setOverrideCGX(cg);
    stage.setCGOverridden(true);
    stage.setSubcomponentsOverriddenCG(true);
}

/// What overrides the stages of the design that RockSimLoader reads from QtRocket's own RockSim
/// export of @p document (RockSimSaver::marshalToRockSim()), a line for each stage as
/// overrideOf() says it; one line that says so when the export or the load fails or has a
/// warning.
[[nodiscard]] Texts stageOverridesOfTheExportOf(const OpenRocketDocument& document)
{
    WarningSet                exportWarnings;
    const Result<std::string> text =
        QtRocket::RockSimSaver::marshalToRockSim(document, exportWarnings);
    if (!text || !exportWarnings.empty())
    {
        return {"not exported"};
    }
    HandlerFixture fixture;
    WarningSet     warnings;
    if (!RockSimLoader::load(fixture.context(), stringToBytes(*text), warnings) ||
        !warnings.empty())
    {
        return {"not loaded"};
    }
    Texts overrides;
    for (const RocketComponent* const stage : fixture.rocket().getChildren())
    {
        overrides.push_back(overrideOf(*stage));
    }
    return overrides;
}

constexpr std::string_view kNoStageOverride = "mass none, cg none, subcomponents false false";

// The other half of bug 183, QtRocket's own exports (the fix is in the export,
// RocketDesignDto): the export of a design of one stage without an override comes back without
// one, where OpenRocket's comes back with the computed CG as a CG override of the stage (the
// files above). With a CG override of the stage's own, the stage comes back with that CG, which
// covers the stage's subcomponents, as the import takes every CG a file gives a stage to do (the
// export of one that does not cover them has a warning: RockSimSaverTests).
TEST(RockSimLoader, AOneStageExportOfQtRocketsComesBackWithTheStagesOwnOverride)
{
    const std::unique_ptr<OpenRocketDocument> design = designOfStages(1);
    EXPECT_EQ(stageOverridesOfTheExportOf(*design), Texts{std::string{kNoStageOverride}});

    overrideStageCG(*design, 1, 0.25);
    EXPECT_EQ(stageOverridesOfTheExportOf(*design),
              Texts{"mass none, cg 0.25, subcomponents false true"});
}

// Two stages likewise (Java writes the structure's CG as Stage32CG, which no import reads, and
// leaves the stages' own at 0): neither stage comes back with an override, and with a CG override
// of the second stage only that stage does.
TEST(RockSimLoader, ATwoStageExportOfQtRocketsComesBackWithTheStagesOwnOverrides)
{
    const std::unique_ptr<OpenRocketDocument> design = designOfStages(2);
    EXPECT_EQ(stageOverridesOfTheExportOf(*design),
              (Texts{std::string{kNoStageOverride}, std::string{kNoStageOverride}}));

    overrideStageCG(*design, 2, 0.5);
    EXPECT_EQ(
        stageOverridesOfTheExportOf(*design),
        (Texts{std::string{kNoStageOverride}, "mass none, cg 0.5, subcomponents false true"}));
}

// And three (Java: Stage321CG): none without an override, and each stage its own CG with one.
TEST(RockSimLoader, AThreeStageExportOfQtRocketsComesBackWithTheStagesOwnOverrides)
{
    const std::unique_ptr<OpenRocketDocument> design = designOfStages(3);
    EXPECT_EQ(stageOverridesOfTheExportOf(*design),
              (Texts{std::string{kNoStageOverride}, std::string{kNoStageOverride},
                     std::string{kNoStageOverride}}));

    overrideStageCG(*design, 1, 0.125);
    overrideStageCG(*design, 2, 0.25);
    overrideStageCG(*design, 3, 0.375);
    EXPECT_EQ(stageOverridesOfTheExportOf(*design),
              (Texts{"mass none, cg 0.125, subcomponents false true",
                     "mass none, cg 0.25, subcomponents false true",
                     "mass none, cg 0.375, subcomponents false true"}));
}

/// The children of the first stage of the test file @p name, each as "<component name>: <name>",
/// with the texts of the load's warnings in @p warningLines; nothing when it does not load.
[[nodiscard]] Texts firstStagePartsOf(std::string_view name, Texts& warningLines)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(QtRocket::Test::testDataDir() / "rkt" / name);
    HandlerFixture fixture;
    WarningSet     warnings;
    if (!bytes || !RockSimLoader::load(fixture.context(), *bytes, warnings) ||
        fixture.rocket().getChildCount() == 0)
    {
        return {};
    }
    warningLines = warningTexts(warnings);
    Texts parts;
    for (const QtRocket::RocketComponent* part : fixture.rocket().getChild(0).getChildren())
    {
        parts.push_back(part->getComponentName() + ": " + part->getName());
    }
    return parts;
}

// The body components of SubAssemblyTest.rkt, those of its <SubAssembly> among them, as
// OpenRocket's import gives them (RockSimLoaderTest.testSubAssemblyRocket), and its only two
// warnings, the parts that cannot be attached: a body tube to a nose cone and a transition to a
// transition.
TEST(RockSimLoader, TheBodyComponentsOfTheSubAssemblyTestAreOpenRockets)
{
    Texts warnings;
    EXPECT_EQ(firstStagePartsOf("SubAssemblyTest.rkt", warnings),
              (Texts{"Nose Cone: Nose cone 1", "Body Tube: Body tube 2", "Transition: Transition 1",
                     "Transition: Transition 3", "Body Tube: Body tube 3"}));
    EXPECT_EQ(warnings, (Texts{"info.openrocket.core.rocketcomponent.BodyTube can not be "
                               "attached to Nose Cone, ignoring component.",
                               "info.openrocket.core.rocketcomponent.Transition can not be "
                               "attached to Transition, ignoring component."}));
}

// ------------------------------------------------------------- RockSimLoaderTest's ports

/// One of OpenRocket's RockSim test files (tests/data/rkt/), loaded into a document of its own
/// (RockSimLoaderTest.loadRockSimRocket()).
class RockSimTestFile
{
public:
    explicit RockSimTestFile(std::string_view name)
    {
        const Result<std::vector<std::byte>> bytes =
            QtRocket::readFile(QtRocket::Test::testDataDir() / "rkt" / name);
        m_loaded = bytes.has_value() &&
                   RockSimLoader::load(m_fixture.context(), *bytes, m_warnings).has_value();
    }

    /// Whether the file was read and loaded.
    [[nodiscard]] bool              loaded() const noexcept { return m_loaded; }
    [[nodiscard]] QtRocket::Rocket& rocket() { return m_fixture.rocket(); }
    /// The warnings of the load (Java: loader.getWarnings()).
    [[nodiscard]] const WarningSet& warnings() const noexcept { return m_warnings; }
    /// The child @p n of the rocket, a stage.
    [[nodiscard]] QtRocket::RocketComponent& stage(std::size_t n) { return rocket().getChild(n); }

private:
    HandlerFixture m_fixture;
    WarningSet     m_warnings;
    bool           m_loaded{false};
};

// Port of RockSimLoaderTest.testFinsOnInnerTube: a bug reported via automated bug report (a fin
// set hanging off an inner body tube), reproduced by a modified RockSim file.
TEST(RockSimLoader, FinsOnInnerTube)
{
    const RockSimTestFile file("PodFins.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open PodFins.rkt";
    EXPECT_EQ(file.warnings().size(), 2U);
}

// Port of RockSimLoaderTest.testFinsOnTransitions.
TEST(RockSimLoader, FinsOnTransitions)
{
    RockSimTestFile file("FinsOnTransitions.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open FinsOnTransitions.rkt";
    EXPECT_EQ(file.rocket().getName(), "FinsOnTransitions");
    EXPECT_TRUE(file.warnings().empty());
    EXPECT_EQ(1U, file.rocket().getStageCount());
    RocketComponent& stage1 = file.stage(0);

    const auto* const transition1 = dynamic_cast<const Transition*>(&stage1.getChild(0));
    const auto* const transition2 = dynamic_cast<const Transition*>(&stage1.getChild(1));
    ASSERT_NE(transition1, nullptr);
    ASSERT_NE(transition2, nullptr);
    EXPECT_EQ(transition1->kind(), ComponentKind::TRANSITION)
        << " Component should have been transition";
    EXPECT_EQ(transition2->kind(), ComponentKind::TRANSITION)
        << " Component should have been transition";
    EXPECT_EQ(transition1->getName(), "Transition 1");
    EXPECT_EQ(transition2->getName(), "Transition 2");
    EXPECT_EQ(1U, transition1->getChildCount());
    EXPECT_EQ(1U, transition2->getChildCount());

    EXPECT_NEAR(0.075, transition1->getLength(), kEpsilon) << " Transition 1 length does not match";
    EXPECT_NEAR(0.0125, transition1->getForeRadius(), kEpsilon)
        << " Transition 1 fore radius does not match";
    EXPECT_NEAR(0.025, transition1->getAftRadius(), kEpsilon)
        << " Transition 1 aft radius does not match";
    EXPECT_EQ(TransitionShape::CONICAL, transition1->getShapeType())
        << " Transition 1 shape does not match";

    EXPECT_NEAR(0.075, transition2->getLength(), kEpsilon) << " Transition 2 length does not match";
    EXPECT_NEAR(0.025, transition2->getForeRadius(), kEpsilon)
        << " Transition 2 fore radius does not match";
    EXPECT_NEAR(0.0125, transition2->getAftRadius(), kEpsilon)
        << " Transition 2 aft radius does not match";
    EXPECT_EQ(TransitionShape::CONICAL, transition2->getShapeType())
        << " Transition 2 shape does not match";

    const auto* const freeformFinSet1 =
        dynamic_cast<const FreeformFinSet*>(&transition1->getChild(0));
    const auto* const freeformFinSet2 =
        dynamic_cast<const FreeformFinSet*>(&transition2->getChild(0));
    ASSERT_NE(freeformFinSet1, nullptr) << " Component should have been free form fin set";
    ASSERT_NE(freeformFinSet2, nullptr) << " Component should have been free form fin set";
    EXPECT_EQ(freeformFinSet1->kind(), ComponentKind::FREEFORM_FIN_SET);
    EXPECT_EQ(freeformFinSet2->kind(), ComponentKind::FREEFORM_FIN_SET);
    EXPECT_EQ(freeformFinSet1->getName(), "Fin set 1");
    EXPECT_EQ(freeformFinSet2->getName(), "Fin set 2");

    EXPECT_EQ(3, freeformFinSet1->getFinCount());
    EXPECT_EQ(3, freeformFinSet2->getFinCount());

    // Java's assertArrayEquals compares with Coordinate.equals(), as Coordinate's == does.
    const std::vector<Coordinate> expectedPoints1{
        Coordinate(0.0, 0.0, 0.0), Coordinate(0.035, 0.03, 0.0), Coordinate(0.07250, 0.03, 0.0),
        Coordinate(0.07500, 0.01250, 0.0)};
    EXPECT_TRUE(freeformFinSet1->getFinPoints() == expectedPoints1)
        << " Fin set 1 fin points do not match";
    EXPECT_NEAR(0.05, freeformFinSet1->getTabLength(), kEpsilon)
        << " Fin set 1 fin tab length does not match";
    EXPECT_NEAR(0.0075, freeformFinSet1->getTabHeight(), kEpsilon)
        << " Fin set 1 fin tab height does not match";
    EXPECT_NEAR(0.01, freeformFinSet1->getTabOffset(), kEpsilon)
        << " Fin set 1 fin tab offset does not match";

    const std::vector<Coordinate> expectedPoints2{
        Coordinate(0.0, 0.0, 0.0), Coordinate(0.025, 0.035, 0.0), Coordinate(0.05, 0.03, 0.0),
        Coordinate(0.06, -0.01, 0.0)};
    EXPECT_TRUE(freeformFinSet2->getFinPoints() == expectedPoints2)
        << " Fin set 2 fin points do not match";
    EXPECT_NEAR(0.03, freeformFinSet2->getTabLength(), kEpsilon)
        << " Fin set 2 fin tab length does not match";
    EXPECT_NEAR(0.005, freeformFinSet2->getTabHeight(), kEpsilon)
        << " Fin set 2 fin tab height does not match";
    EXPECT_NEAR(0, freeformFinSet2->getTabOffset(), kEpsilon)
        << " Fin set 2 fin tab offset does not match";
}

// Port of RockSimLoaderTest.testLoadFromStream: a single stage rocket.
TEST(RockSimLoader, LoadFromStreamOfASingleStageRocket)
{
    RockSimTestFile file("rocksimTestRocket1.rkt");
    ASSERT_TRUE(file.loaded());
    EXPECT_EQ(file.rocket().getName(), "FooBar Test");
    EXPECT_TRUE(file.warnings().empty());
}

// Port of RockSimLoaderTest.testLoadFromStream, its second file. Do some simple asserts; the
// important thing here is just validating that the mass and cg were not overridden for each
// stage.
TEST(RockSimLoader, LoadFromStreamOfAThreeStageRocket)
{
    RockSimTestFile file("rocksimTestRocket2.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open rocksimTestRocket2.rkt";
    EXPECT_EQ(file.rocket().getName(), "Three Stage Everything Included Rocket");
    EXPECT_EQ(0U, file.warnings().size());
    EXPECT_EQ(3U, file.rocket().getStageCount());
    EXPECT_FALSE(file.stage(0).isMassOverridden());
    EXPECT_FALSE(file.stage(0).isCGOverridden());
    EXPECT_FALSE(file.stage(1).isMassOverridden());
    EXPECT_FALSE(file.stage(1).isCGOverridden());
    EXPECT_FALSE(file.stage(2).isMassOverridden());
    EXPECT_FALSE(file.stage(2).isCGOverridden());
}

// Port of RockSimLoaderTest.testLoadFromStream, its third file. Do some 1st level and simple
// asserts; the idea here is to not do a deep validation as that should have been covered
// elsewhere. Assert that the stage overrides are correct.
TEST(RockSimLoader, LoadFromStreamOfARocketWithStageOverrides)
{
    RockSimTestFile file("rocksimTestRocket3.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open rocksimTestRocket3.rkt";
    EXPECT_EQ(file.rocket().getName(),
              "Three Stage Everything Included Rocket - Override Total Mass/CG");
    EXPECT_EQ(4U, file.rocket().getStageCount());
    RocketComponent& stage1 = file.stage(0);
    RocketComponent& stage2 = file.stage(1);
    RocketComponent& stage3 = file.stage(2);

    ASSERT_EQ(2U, stage1.getChildCount());
    EXPECT_EQ(stage1.getChild(0).getName(), "Nose cone");
    EXPECT_EQ(stage1.getChild(1).getName(), "Body tube");
    EXPECT_TRUE(stage1.isMassOverridden());
    EXPECT_NEAR(0.185, stage1.getOverrideMass(), 0.001);
    EXPECT_TRUE(stage1.isCGOverridden());
    EXPECT_NEAR(0.3, stage1.getOverrideCG().x, 0.001);
    EXPECT_EQ(2U, file.warnings().size());

    RocketComponent& nc = stage1.getChild(0);
    EXPECT_EQ(nc.kind(), ComponentKind::NOSE_CONE);
    ASSERT_EQ(2U, nc.getChildCount());
    EXPECT_EQ(nc.getChild(0).getName(), "Clay");
    RocketComponent& it = nc.getChild(1);
    EXPECT_EQ(it.kind(), ComponentKind::INNER_TUBE);
    EXPECT_EQ(it.getName(), "Attachment Rod");

    ASSERT_EQ(3U, it.getChildCount());
    EXPECT_EQ(it.getChild(0).kind(), ComponentKind::CENTERING_RING);
    EXPECT_EQ(it.getChild(0).getName(), "Plate");
    EXPECT_EQ(it.getChild(1).kind(), ComponentKind::CENTERING_RING);
    EXPECT_EQ(it.getChild(1).getName(), "Sleeve ");
    EXPECT_EQ(it.getChild(2).kind(), ComponentKind::PARACHUTE);
    EXPECT_EQ(it.getChild(2).getName(), "Nose Cone Parachute");

    RocketComponent& bt1 = stage1.getChild(1);
    EXPECT_EQ(bt1.kind(), ComponentKind::BODY_TUBE);
    ASSERT_EQ(5U, bt1.getChildCount());
    EXPECT_EQ(bt1.getChild(0).getName(), "Centering ring");
    EXPECT_EQ(bt1.getChild(1).getName(), "Centering ring");
    EXPECT_EQ(bt1.getChild(2).kind(), ComponentKind::INNER_TUBE);
    EXPECT_EQ(bt1.getChild(2).getName(), "Body tube");
    EXPECT_EQ(bt1.getChild(3).getName(), "Launch lug");
    EXPECT_EQ(bt1.getChild(4).getName(), "Pod");

    RocketComponent& pod = bt1.getChild(4);
    EXPECT_EQ(pod.kind(), ComponentKind::PARALLEL_STAGE);
    ASSERT_EQ(1U, pod.getChildCount());
    EXPECT_EQ(pod.getChild(0).kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ(pod.getChild(0).getName(), "Body tube");

    ASSERT_EQ(1U, stage2.getChildCount());
    EXPECT_EQ(stage2.getChild(0).getName(), "2nd Stage Tube");
    EXPECT_TRUE(stage2.isMassOverridden());
    EXPECT_NEAR(0.21, stage2.getOverrideMass(), 0.001);
    EXPECT_TRUE(stage2.isCGOverridden());
    EXPECT_NEAR(0.4, stage2.getOverrideCG().x, 0.001);

    RocketComponent&  bt2 = stage2.getChild(0);
    const auto* const ll  = dynamic_cast<const QtRocket::LaunchLug*>(&bt2.getChild(6));
    ASSERT_NE(ll, nullptr);
    EXPECT_NEAR(1.22, ll->getAngleOffset(), 0.001);

    ASSERT_EQ(2U, stage3.getChildCount());
    EXPECT_EQ(stage3.getChild(0).getName(), "Transition");
    EXPECT_EQ(stage3.getChild(1).getName(), "Body tube");
    // Java asserts stage2's overrides here again, and stage3's values.
    EXPECT_TRUE(stage2.isMassOverridden());
    EXPECT_NEAR(0.33, stage3.getOverrideMass(), 0.001);
    EXPECT_TRUE(stage2.isCGOverridden());
    EXPECT_NEAR(0.5, stage3.getOverrideCG().x, 0.001);
}

// Port of RockSimLoaderTest.testBodyTubeChildrenRocket.
TEST(RockSimLoader, BodyTubeChildrenRocket)
{
    RockSimTestFile file("BodyTubeChildrenTest.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open BodyTubeChildrenTest.rkt";
    EXPECT_EQ(file.rocket().getName(), "Body Tube Children Test");
    EXPECT_TRUE(file.warnings().empty());
    EXPECT_EQ(1U, file.rocket().getStageCount());
    RocketComponent& stage1 = file.stage(0);
    ASSERT_EQ(3U, stage1.getChildCount());
    EXPECT_EQ(stage1.getChild(0).getName(), "Nose cone");
    EXPECT_EQ(stage1.getChild(1).getName(), "Forward Body tube");
    EXPECT_EQ(stage1.getChild(2).getName(), "Aft Body tube");

    RocketComponent& subassemblyBodyTube = stage1.getChild(2);
    EXPECT_EQ(subassemblyBodyTube.kind(), ComponentKind::BODY_TUBE);
    ASSERT_EQ(8U, subassemblyBodyTube.getChildCount());
    EXPECT_EQ(subassemblyBodyTube.getChild(0).getName(), "Engine block");
    EXPECT_EQ(subassemblyBodyTube.getChild(1).getName(), "Fin set-1");
    EXPECT_EQ(subassemblyBodyTube.getChild(2).getName(), "Fin set");
    EXPECT_EQ(subassemblyBodyTube.getChild(3).getName(), "Fin set-2");
    EXPECT_EQ(subassemblyBodyTube.getChild(4).getName(), "Fin set-3");
    EXPECT_EQ(subassemblyBodyTube.getChild(5).getName(), "Fin set-4");
    EXPECT_EQ(subassemblyBodyTube.getChild(6).getName(), "Centering ring");
    EXPECT_EQ(subassemblyBodyTube.getChild(7).getName(), "Centering ring");
}

// Port of RockSimLoaderTest.testSubAssemblyRocket.
TEST(RockSimLoader, SubAssemblyRocket)
{
    RockSimTestFile file("SubAssemblyTest.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open SubAssemblyTest.rkt";
    EXPECT_EQ(file.rocket().getName(), "SubAssembly Test");
    // can't add BodyTube to NoseCone, and can't add Transition to Transition
    EXPECT_EQ(2U, file.warnings().size());
    EXPECT_EQ(1U, file.rocket().getStageCount());
    RocketComponent& stage1 = file.stage(0);

    ASSERT_EQ(5U, stage1.getChildCount());
    RocketComponent& noseCone1   = stage1.getChild(0);
    RocketComponent& bodyTube2   = stage1.getChild(1);
    RocketComponent& transition1 = stage1.getChild(2);
    RocketComponent& transition3 = stage1.getChild(3);
    RocketComponent& bodyTube3   = stage1.getChild(4);
    EXPECT_EQ(noseCone1.kind(), ComponentKind::NOSE_CONE);
    EXPECT_EQ(bodyTube2.kind(), ComponentKind::BODY_TUBE);
    EXPECT_NE(dynamic_cast<const Transition*>(&transition1), nullptr);
    EXPECT_NE(dynamic_cast<const Transition*>(&transition3), nullptr);
    EXPECT_EQ(bodyTube3.kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ(noseCone1.getName(), "Nose cone 1");
    EXPECT_EQ(bodyTube2.getName(), "Body tube 2");
    EXPECT_EQ(transition1.getName(), "Transition 1");
    EXPECT_EQ(transition3.getName(), "Transition 3");
    EXPECT_EQ(bodyTube3.getName(), "Body tube 3");

    ASSERT_EQ(1U, noseCone1.getChildCount());
    EXPECT_EQ(noseCone1.getChild(0).getName(), "Mass object 1");

    ASSERT_EQ(12U, bodyTube2.getChildCount());
    EXPECT_EQ(bodyTube2.getChild(0).getName(), "Mass object 2");
    EXPECT_EQ(bodyTube2.getChild(1).getName(), "Launch lug 1");
    EXPECT_EQ(bodyTube2.getChild(2).getName(), "Centering ring 1");
    EXPECT_EQ(bodyTube2.getChild(3).getName(), "Tube coupler 1");
    EXPECT_EQ(bodyTube2.getChild(4).getName(), "Fin set 1");
    EXPECT_EQ(bodyTube2.getChild(5).getName(), "Fin set 2");
    EXPECT_EQ(bodyTube2.getChild(6).getName(), "Parachute 1");
    EXPECT_EQ(bodyTube2.getChild(7).getName(), "Streamer 1");
    EXPECT_EQ(bodyTube2.getChild(8).getName(), "Bulkhead 1");
    EXPECT_EQ(bodyTube2.getChild(9).getName(), "Engine block 1");
    EXPECT_EQ(bodyTube2.getChild(10).getName(), "Tube fins 1");
    EXPECT_EQ(bodyTube2.getChild(11).getName(), "Sleeve 1");

    ASSERT_EQ(3U, transition1.getChildCount());
    EXPECT_EQ(transition1.getChild(0).getName(), "Mass object 3");
    EXPECT_EQ(transition1.getChild(1).getName(), "Fin set 3");
    EXPECT_EQ(transition1.getChild(2).getName(), "Fin set 4");

    EXPECT_EQ(0U, transition3.getChildCount());

    EXPECT_EQ(0U, bodyTube3.getChildCount());
}

// Port of RockSimLoaderTest.testPodRocket.
TEST(RockSimLoader, PodRocket)
{
    RockSimTestFile file("PodTest.rkt");
    ASSERT_TRUE(file.loaded()) << "Could not open PodTest.rkt";
    EXPECT_EQ("Pod Test", file.rocket().getName());
    EXPECT_EQ(5U, file.warnings().size());
    EXPECT_EQ(3U, file.rocket().getStageCount());
    RocketComponent& stage1 = file.stage(0);

    ASSERT_EQ(3U, stage1.getChildCount());
    RocketComponent& noseCone1   = stage1.getChild(0);
    RocketComponent& bodyTube1   = stage1.getChild(1);
    RocketComponent& transition1 = stage1.getChild(2);
    EXPECT_EQ(noseCone1.kind(), ComponentKind::NOSE_CONE);
    EXPECT_EQ(bodyTube1.kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ(transition1.kind(), ComponentKind::TRANSITION);
    EXPECT_EQ("Nose cone 1", noseCone1.getName());
    EXPECT_EQ("Body tube 1", bodyTube1.getName());
    EXPECT_EQ("Transition 1", transition1.getName());

    ASSERT_EQ(1U, noseCone1.getChildCount());
    EXPECT_EQ(noseCone1.getChild(0).kind(), ComponentKind::MASS_COMPONENT);
    EXPECT_EQ("Mass object 1", noseCone1.getChild(0).getName());

    ASSERT_EQ(2U, bodyTube1.getChildCount());
    RocketComponent& pod2 = bodyTube1.getChild(0);
    EXPECT_EQ(pod2.kind(), ComponentKind::PARALLEL_STAGE);
    EXPECT_EQ("Pod 2", pod2.getName());
    EXPECT_EQ(bodyTube1.getChild(1).kind(), ComponentKind::BULKHEAD);
    EXPECT_EQ("Bulkhead 1", bodyTube1.getChild(1).getName());

    ASSERT_EQ(3U, pod2.getChildCount());
    RocketComponent& noseCone2 = pod2.getChild(0);
    EXPECT_EQ(noseCone2.kind(), ComponentKind::NOSE_CONE);
    EXPECT_EQ("Nose cone 2", noseCone2.getName());
    RocketComponent& bodyTube2 = pod2.getChild(1);
    EXPECT_EQ(bodyTube2.kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ("Body tube 2", bodyTube2.getName());
    EXPECT_EQ(pod2.getChild(2).kind(), ComponentKind::TRANSITION);
    EXPECT_EQ("Transition 2", pod2.getChild(2).getName());

    ASSERT_EQ(1U, noseCone2.getChildCount());
    EXPECT_EQ(noseCone2.getChild(0).kind(), ComponentKind::MASS_COMPONENT);
    EXPECT_EQ("Mass object 2", noseCone2.getChild(0).getName());

    ASSERT_EQ(3U, bodyTube2.getChildCount());
    EXPECT_EQ(bodyTube2.getChild(0).kind(), ComponentKind::TRAPEZOID_FIN_SET);
    EXPECT_EQ("Fin set 2", bodyTube2.getChild(0).getName());
    RocketComponent& pod3 = bodyTube2.getChild(1);
    EXPECT_EQ(pod3.kind(), ComponentKind::PARALLEL_STAGE);
    EXPECT_EQ("Pod 3", pod3.getName());
    EXPECT_EQ(bodyTube2.getChild(2).kind(), ComponentKind::LAUNCH_LUG);
    EXPECT_EQ("Launch lug 1", bodyTube2.getChild(2).getName());

    ASSERT_EQ(1U, pod3.getChildCount());
    EXPECT_EQ(pod3.getChild(0).kind(), ComponentKind::BODY_TUBE);
    EXPECT_EQ("Body tube 3", pod3.getChild(0).getName());
    const auto& pod3Stage = dynamic_cast<const QtRocket::ParallelStage&>(pod3);
    EXPECT_NEAR(0.04, pod3Stage.getAxialOffset(), kEpsilon);
    EXPECT_NEAR(1.76043, pod3Stage.getAngleOffset(), 0.0001);
    EXPECT_NEAR(0.05, pod3Stage.getRadiusOffset(), kEpsilon);

    ASSERT_EQ(1U, transition1.getChildCount());
    EXPECT_EQ(transition1.getChild(0).kind(), ComponentKind::MASS_COMPONENT);
    EXPECT_EQ("Mass object 3", transition1.getChild(0).getName());
}

}  // namespace
