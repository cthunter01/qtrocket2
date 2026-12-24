#include "QtRocket/file/rocksim/RockSimLoader.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/DocumentLoadingContext.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestPaths.h"
#include "file/openrocket/HandlerTestSupport.h"

// RockSimLoader: a RockSim document read into a document. OpenRocket's RockSimLoaderTest needs the
// component handlers, which come with them; here is what the loader does around the handlers,
// on small documents and on the rocket and stages of OpenRocket's test files (the names and
// stages OpenRocket's import gives them: the scout's probe-output-clean.txt and
// extra-output.txt).

namespace
{

using QtRocket::DocumentLoadingContext;
using QtRocket::ErrorCode;
using QtRocket::LoaderWarnings;
using QtRocket::Result;
using QtRocket::RockSimLoader;
using QtRocket::StorageOptions;
using QtRocket::stringToBytes;
using QtRocket::WarningSet;
using QtRocket::Test::HandlerFixture;
using QtRocket::Test::warningTexts;

using Texts = std::vector<std::string>;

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

/// What overrides the first stage of the test file @p name: "mass <kg>, cg <m>, subcomponents
/// <mass> <cg>", "none" for a mass or a CG that is not overridden.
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
    const QtRocket::RocketComponent& stage = fixture.rocket().getChild(0);
    return std::format(
        "mass {}, cg {}, subcomponents {} {}",
        stage.isMassOverridden() ? std::format("{}", stage.getOverrideMass()) : "none",
        stage.isCGOverridden() ? std::format("{}", stage.getOverrideCGX()) : "none",
        stage.isSubcomponentsOverriddenMass(), stage.isSubcomponentsOverriddenCG());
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
// OpenRocket's import gives them (RockSimLoaderTest.testSubAssemblyRocket), and the two parts
// that cannot be attached: a body tube to a nose cone and a transition to a transition.
TEST(RockSimLoader, TheBodyComponentsOfTheSubAssemblyTestAreOpenRockets)
{
    const std::string tubeOnNose =
        "info.openrocket.core.rocketcomponent.BodyTube can not be "
        "attached to Nose Cone, ignoring component.";
    const std::string transitionOnTransition =
        "info.openrocket.core.rocketcomponent.Transition "
        "can not be attached to Transition, ignoring "
        "component.";
    Texts warnings;
    EXPECT_EQ(firstStagePartsOf("SubAssemblyTest.rkt", warnings),
              (Texts{"Nose Cone: Nose cone 1", "Body Tube: Body tube 2", "Transition: Transition 1",
                     "Transition: Transition 3", "Body Tube: Body tube 3"}));
    EXPECT_EQ(std::ranges::count(warnings, tubeOnNose), 1);
    EXPECT_EQ(std::ranges::count(warnings, transitionOnTransition), 1);
}

}  // namespace
