// The RockSim export goldens (tests/data/goldens/interchange/rocksim-export,
// tools/openrocket-interchange's family rocksim-export; GoldenRockSimExport.h): the tables as the
// generator wrote them (RockSimExportGoldenTables), the comparison the export's tests use,
// rockSimTextDifferences() (RockSimExportGoldenText), and QtRocket's export of each design against
// its export.rkt (RockSimExportGolden), over the twenty designs: the text, the warnings from a
// table whose lines are checked against the design, the file GeneralRocketSaver saves, and that the
// design is as it was; and QtRocket's RockSim import of each export.rkt against OpenRocket's own,
// which the goldens record, and the places of a design's parts after an export and its import
// (RockSimExportGoldenReimport).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/file/rocksim/export/RockSimExportContext.h"
#include "QtRocket/file/rocksim/export/RockSimSaver.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/motor/Motor.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/LaunchLug.h"
#include "QtRocket/rocket/MassObject.h"
#include "QtRocket/rocket/MotorConfiguration.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/RailButton.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/ModId.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenRockSim.h"
#include "goldens/GoldenRockSimExport.h"

namespace
{

using QtRocket::Test::GoldenRockSimExportCase;
using QtRocket::Test::GoldenRockSimExportFile;
using QtRocket::Test::GoldenRockSimExportManifest;
using QtRocket::Test::GoldenRockSimInputEntry;
using QtRocket::Test::GoldenRockSimInputKind;
using QtRocket::Test::GoldenRockSimToolFix;
using QtRocket::Test::RockSimExportDesignCase;

/// The synthetic designs of the family, in the manifest's order.
constexpr std::array<std::string_view, 4> kSyntheticDesigns{
    "synthetic-airframe", "synthetic-attachments", "synthetic-pods-and-boosters",
    "synthetic-simulations"};

/// The input of the trees made by hand, the manifest's last.
constexpr std::string_view kTextRules = "text-rules";

/// A tool fix as the manifest must hold it: its switch and its OpenRocket bug, by number and title.
struct ExpectedToolFix
{
    std::string_view id;
    std::string_view bug;
    std::string_view title;
};

/// The nine fixes in the manifest's order.
constexpr std::array<ExpectedToolFix, 9> kToolFixes{{
    {.id    = "stage-cg",
     .bug   = "183",
     .title = "The computed CG is written as Stage3CG, which the import takes as a stage override"},
    {.id    = "stage-count",
     .bug   = "213",
     .title = "A design of more than three stages is exported with its real StageCount but three "
              "stages"},
    {.id    = "mass-object-location-mode",
     .bug   = "211",
     .title = "A mass object is exported without its LocationMode"},
    {.id = "shock-cord", .bug = "212", .title = "A shock cord is exported as a plain mass object"},
    {.id    = "streamer-length",
     .bug   = "217",
     .title = "A streamer's Len is its packed length, not its strip's"},
    {.id    = "forbidden-characters",
     .bug   = "214",
     .title = "A character XML 1.0 forbids in a name makes an export no reader opens"},
    {.id    = "cluster-radial-place",
     .bug   = "258",
     .title = "A cluster in a pod or a booster is exported with the pod's distance from the axis "
              "counted twice"},
    {.id    = "cluster-coupler-place",
     .bug   = "259",
     .title = "The parts in a tube coupler of a clustered tube are exported at a wrong place along "
              "the rocket"},
    {.id    = "launch-lug-angle",
     .bug   = "260",
     .title = "A launch lug whose angle and its pod's exceed half a turn is exported at half a "
              "turn"},
}};

/// The manifest, or an empty one after reporting why it cannot be read.
[[nodiscard]] const GoldenRockSimExportManifest& rktManifestOrFail()
{
    static const GoldenRockSimExportManifest             kEmpty;
    const QtRocket::Result<GoldenRockSimExportManifest>& manifest =
        QtRocket::Test::goldenRockSimExportManifest();
    if (!manifest)
    {
        ADD_FAILURE() << manifest.error().toString();
        return kEmpty;
    }
    return *manifest;
}

/// The table of @p input, or an empty one after reporting why it cannot be read.
[[nodiscard]] GoldenRockSimExportCase rktCaseOrFail(std::string_view input)
{
    QtRocket::Result<GoldenRockSimExportCase> golden =
        QtRocket::Test::loadGoldenRockSimExportCase(input);
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    return std::move(*golden);
}

/// The text of the export @p file of @p input, or an empty one after reporting that there is
/// none.
[[nodiscard]] std::string exportTextOrFail(std::string_view input, std::string_view file)
{
    const GoldenRockSimExportCase        golden = rktCaseOrFail(input);
    const GoldenRockSimExportFile* const found  = golden.findExport(file);
    if (found == nullptr)
    {
        ADD_FAILURE() << input << " has no export " << file;
        return {};
    }
    return found->text;
}

/// The golden inputs of the sixteen examples, in the goldens' order.
[[nodiscard]] std::vector<std::string> exampleInputs()
{
    std::vector<std::string> names;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        names.push_back(example.name);
    }
    return names;
}

/// The twenty design inputs: the examples, then the synthetic designs.
[[nodiscard]] std::vector<std::string> designInputs()
{
    std::vector<std::string> names = exampleInputs();
    names.insert(names.end(), kSyntheticDesigns.begin(), kSyntheticDesigns.end());
    return names;
}

/// The twenty-one inputs: the designs, then the text rules.
[[nodiscard]] std::vector<std::string> everyInput()
{
    std::vector<std::string> names = designInputs();
    names.emplace_back(kTextRules);
    return names;
}

/// The kind an input of the name @p name must have.
[[nodiscard]] GoldenRockSimInputKind kindOfInput(std::string_view name)
{
    if (name == kTextRules)
    {
        return GoldenRockSimInputKind::TEXT_RULES;
    }
    return name.starts_with("synthetic-") ? GoldenRockSimInputKind::SYNTHETIC
                                          : GoldenRockSimInputKind::EXAMPLE;
}

// ============================================================================== the tables

TEST(RockSimExportGoldenTables, TheManifestIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenRockSimExportManifest& manifest = rktManifestOrFail();
    EXPECT_EQ(manifest.schemaVersion, QtRocket::Test::kGoldenRockSimExportSchemaVersion);
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    EXPECT_EQ(manifest.openrocketCommit, goldens->openrocketCommit);
    EXPECT_EQ(manifest.openrocketVersion, goldens->openrocketVersion);
    EXPECT_FALSE(manifest.dirty);
}

/// How the manifest's inputs are not @p names in their order, each with the kind of its name and
/// its table in its directory.
[[nodiscard]] std::vector<std::string> inputProblems(const GoldenRockSimExportManifest& manifest,
                                                     const std::vector<std::string>&    names)
{
    std::vector<std::string> problems;
    if (manifest.inputs.size() != names.size())
    {
        problems.push_back(
            std::format("{} inputs, expected {}", manifest.inputs.size(), names.size()));
    }
    for (std::size_t i = 0; i < std::min(manifest.inputs.size(), names.size()); ++i)
    {
        const GoldenRockSimInputEntry& input = manifest.inputs[i];
        if (input.name != names[i] || input.kind != kindOfInput(names[i]) ||
            input.table != names[i] + "/export.json")
        {
            problems.push_back(std::format("input {}: {} with the table {}, expected {}", i + 1,
                                           input.name, input.table, names[i]));
        }
    }
    return problems;
}

// The 21 inputs in their order: the sixteen examples in the order of the goldens' manifest, the
// four synthetic designs, and the text rules.
TEST(RockSimExportGoldenTables, TheInputsAreTheExamplesTheSyntheticDesignsAndTheTextRules)
{
    const std::vector<std::string> names = everyInput();
    EXPECT_EQ(names.size(), 21U);
    EXPECT_EQ(inputProblems(rktManifestOrFail(), names), std::vector<std::string>{});
}

/// How the export @p exported of @p input is not the file its table records: its size and
/// SHA-256, JAXB's fragment (the root element first and last, no final line feed) and no carriage
/// return, which JAXB writes as a reference.
[[nodiscard]] std::vector<std::string> exportProblems(std::string_view               input,
                                                      const GoldenRockSimExportFile& exported)
{
    std::vector<std::string> problems;
    const std::string        label = std::format("{}/{}", input, exported.file);
    if (QtRocket::Test::rockSimDigestOf(exported.text) != exported.digest)
    {
        problems.push_back(label + ": not the text its size and SHA-256 record");
    }
    if (exported.text.ends_with('\n'))
    {
        problems.push_back(label + ": a final line feed");
    }
    if (!exported.text.starts_with("<RockSimDocument>\n") ||
        !exported.text.ends_with("\n</RockSimDocument>"))
    {
        problems.push_back(label + ": not a RockSimDocument alone");
    }
    if (exported.text.contains('\r'))
    {
        problems.push_back(label + ": a carriage return");
    }
    if (exported.openRocketDigest.size == 0 || exported.openRocketDigest.sha256.size() != 64)
    {
        problems.push_back(label + ": no digest of OpenRocket's own text");
    }
    return problems;
}

/// The files of the exports of an input of @p kind.
[[nodiscard]] std::vector<std::string> exportFilesOf(GoldenRockSimInputKind kind)
{
    if (kind == GoldenRockSimInputKind::TEXT_RULES)
    {
        return {"hand-made.rkt", "texts.rkt"};
    }
    return {"export.rkt"};
}

/// Whether @p golden's source and description are those of an input of @p kind: an example's file
/// of data/examples without a description, a synthetic design's design.ork and the text rules'
/// none with one.
[[nodiscard]] bool hasTheSourceOfItsKind(const GoldenRockSimExportCase& golden)
{
    switch (golden.kind)
    {
        case GoldenRockSimInputKind::EXAMPLE:
            return golden.source.starts_with("data/examples/") && golden.description.empty();
        case GoldenRockSimInputKind::SYNTHETIC:
            return golden.source == "design.ork" && !golden.description.empty();
        case GoldenRockSimInputKind::TEXT_RULES:
            return golden.source.empty() && !golden.description.empty();
    }
    return false;
}

/// How the table of @p input is not what its kind calls for: its name, kind and schema, its
/// source, the exports of its kind with the texts their digests record, and a reimport of each.
[[nodiscard]] std::vector<std::string> tableProblems(const GoldenRockSimInputEntry& input)
{
    const GoldenRockSimExportCase golden = rktCaseOrFail(input.name);
    std::vector<std::string>      problems;
    if (golden.input != input.name || golden.kind != input.kind ||
        golden.schemaVersion != QtRocket::Test::kGoldenRockSimExportSchemaVersion ||
        !hasTheSourceOfItsKind(golden))
    {
        problems.push_back(input.name + ": another input, kind, schema version or source");
    }
    std::vector<std::string> files;
    for (const GoldenRockSimExportFile& exported : golden.exports)
    {
        files.push_back(exported.file);
        const std::vector<std::string> ofExport = exportProblems(input.name, exported);
        problems.insert(problems.end(), ofExport.begin(), ofExport.end());
        // The reimport is OpenRocket's reading of the export, recorded and not judged: a tree
        // when it loaded, the exception when it did not.
        if (exported.reimport.loads ? exported.reimport.components.empty()
                                    : !exported.reimport.error.has_value())
        {
            problems.push_back(
                std::format("{}/{}: no record of its reimport", input.name, exported.file));
        }
    }
    if (files != exportFilesOf(input.kind))
    {
        problems.push_back(input.name + ": other exports");
    }
    return problems;
}

/// tableProblems() of every input of the manifest.
[[nodiscard]] std::vector<std::string> everyTablesProblems()
{
    std::vector<std::string> problems;
    for (const GoldenRockSimInputEntry& input : rktManifestOrFail().inputs)
    {
        const std::vector<std::string> ofTable = tableProblems(input);
        problems.insert(problems.end(), ofTable.begin(), ofTable.end());
    }
    return problems;
}

// Every table holds the exports of its kind (a design's export.rkt, the text rules' two trees),
// each the file its size and SHA-256 record: JAXB's fragment, which ends with its last tag and
// not with a line feed.
TEST(RockSimExportGoldenTables, EveryTableHoldsItsExportsWithoutAFinalLineFeed)
{
    EXPECT_EQ(rktManifestOrFail().inputs.size(), 21U);
    EXPECT_EQ(everyTablesProblems(), std::vector<std::string>{});
}

/// How the manifest's tool fixes are not kToolFixes in their order, each with OpenRocket's lines
/// and what the two programs write.
[[nodiscard]] std::vector<std::string> toolFixProblems(const GoldenRockSimExportManifest& manifest)
{
    std::vector<std::string> problems;
    if (manifest.toolFixes.size() != kToolFixes.size())
    {
        problems.push_back(std::format("{} tool fixes, expected {}", manifest.toolFixes.size(),
                                       kToolFixes.size()));
    }
    for (std::size_t i = 0; i < std::min(manifest.toolFixes.size(), kToolFixes.size()); ++i)
    {
        const GoldenRockSimToolFix& fix      = manifest.toolFixes[i];
        const ExpectedToolFix&      expected = kToolFixes.at(i);
        if (fix.id != expected.id || fix.bug != expected.bug)
        {
            problems.push_back(std::format(R"(fix {}: {} of "{}", expected {} of "{}")", i + 1,
                                           fix.id, fix.bug, expected.id, expected.bug));
        }
        if (fix.title != expected.title)
        {
            problems.push_back(std::format(R"({}: the title is "{}")", fix.id, fix.title));
        }
        if (fix.source.empty() || fix.java.empty() || fix.qtrocket.empty())
        {
            problems.push_back(fix.id + ": no source, java or qtrocket");
        }
    }
    return problems;
}

// The nine fixes by their switch and their OpenRocket bug, its number and its title.
TEST(RockSimExportGoldenTables, TheToolFixesAreTheNineByIdAndBug)
{
    EXPECT_EQ(toolFixProblems(rktManifestOrFail()), std::vector<std::string>{});
}

/// "<input>/<file>" of every export of the inputs @p inputs, in their order.
[[nodiscard]] std::vector<std::string> exportLabelsOf(const std::vector<std::string>& inputs)
{
    std::vector<std::string> labels;
    for (const std::string& input : inputs)
    {
        for (const std::string& file : exportFilesOf(kindOfInput(input)))
        {
            labels.push_back(std::format("{}/{}", input, file));
        }
    }
    return labels;
}

/// The exports the fix @p id changes, or none after reporting that the manifest has no such fix.
[[nodiscard]] std::vector<std::string> changesOfFix(std::string_view id)
{
    const GoldenRockSimToolFix* const fix = rktManifestOrFail().findToolFix(id);
    if (fix == nullptr)
    {
        ADD_FAILURE() << "no tool fix " << id;
        return {};
    }
    return fix->changes;
}

/// Whether the fix @p id changes the export.rkt of @p input.
[[nodiscard]] bool fixChangesDesign(std::string_view id, std::string_view input)
{
    const std::vector<std::string> changes = changesOfFix(id);
    return std::ranges::find(changes, std::format("{}/export.rkt", input)) != changes.end();
}

/// The changes of the manifest's fixes that are no export of an input, or that a fix lists out of
/// the inputs' order or twice.
[[nodiscard]] std::vector<std::string> changeProblems(const GoldenRockSimExportManifest& manifest)
{
    const std::vector<std::string> labels = exportLabelsOf(everyInput());
    std::vector<std::string>       problems;
    for (const GoldenRockSimToolFix& fix : manifest.toolFixes)
    {
        std::ptrdiff_t last = -1;
        for (const std::string& change : fix.changes)
        {
            const auto found = std::ranges::find(labels, change);
            if (found == labels.end() || found - labels.begin() <= last)
            {
                problems.push_back(std::format("{}: {}", fix.id, change));
                continue;
            }
            last = found - labels.begin();
        }
        if (fix.changes.empty())
        {
            problems.push_back(fix.id + ": changes no export");
        }
    }
    return problems;
}

// Each fix changes at least one export, and what it lists are exports of the inputs, in their
// order.
TEST(RockSimExportGoldenTables, EveryToolFixChangesExportsOfTheInputs)
{
    EXPECT_EQ(changeProblems(rktManifestOrFail()), std::vector<std::string>{});
}

// The computed CG is in every design's export (bug 183): its fix changes all twenty and neither
// tree of the text rules, which are made without RockSimSaver.
TEST(RockSimExportGoldenTables, TheStageCgFixChangesEveryDesign)
{
    EXPECT_EQ(changesOfFix("stage-cg"), exportLabelsOf(designInputs()));
    EXPECT_EQ(changesOfFix("stage-cg").size(), 20U);
}

// No name of a design holds a character XML 1.0 forbids (OpenRocket's own loader would not have
// read one from design.ork): only the text rules' texts.rkt shows the fix.
TEST(RockSimExportGoldenTables, TheForbiddenCharactersFixChangesOnlyTheTextRules)
{
    EXPECT_EQ(changesOfFix("forbidden-characters"),
              std::vector<std::string>{"text-rules/texts.rkt"});
}

// The synthetic designs show the fixes they were made for: four stages, mass components at every
// axial method, a shock cord and a streamer.
TEST(RockSimExportGoldenTables, TheSyntheticDesignsShowTheOtherFixes)
{
    EXPECT_EQ(changesOfFix("stage-count"),
              std::vector<std::string>{"synthetic-airframe/export.rkt"});
    EXPECT_TRUE(fixChangesDesign("mass-object-location-mode", "synthetic-attachments"));
    EXPECT_TRUE(fixChangesDesign("shock-cord", "synthetic-attachments"));
    EXPECT_TRUE(fixChangesDesign("shock-cord", "example-a-simple-model-rocket"));
    EXPECT_TRUE(fixChangesDesign("streamer-length", "synthetic-attachments"));
    EXPECT_TRUE(fixChangesDesign("streamer-length", "synthetic-simulations"));
}

// The three fixes of places (bugs 258 to 260) change the synthetic designs that hold a cluster and
// a launch lug on turned boosters and a coupler with contents in a cluster, and none of the sixteen
// examples: a cluster on the rocket's axis, for one, is written as OpenRocket writes it.
TEST(RockSimExportGoldenTables, TheFixesOfPlacesChangeNoExample)
{
    EXPECT_EQ(changesOfFix("cluster-radial-place"),
              std::vector<std::string>{"synthetic-pods-and-boosters/export.rkt"});
    EXPECT_EQ(changesOfFix("cluster-coupler-place"),
              std::vector<std::string>{"synthetic-attachments/export.rkt"});
    EXPECT_EQ(changesOfFix("launch-lug-angle"),
              std::vector<std::string>{"synthetic-pods-and-boosters/export.rkt"});
}

// hand-made.rkt is OpenRocket's own text, byte for byte; texts.rkt is OpenRocket's without the
// five forbidden characters of its names: U+0000, U+0001 and U+001F, one byte each, U+FFFE and
// U+FFFF, three each.
TEST(RockSimExportGoldenTables, TheTextRulesAreOpenRocketsTextWithoutTheForbiddenCharacters)
{
    const GoldenRockSimExportCase        golden   = rktCaseOrFail(kTextRules);
    const GoldenRockSimExportFile* const handMade = golden.findExport("hand-made.rkt");
    const GoldenRockSimExportFile* const texts    = golden.findExport("texts.rkt");
    ASSERT_NE(handMade, nullptr);
    ASSERT_NE(texts, nullptr);
    EXPECT_EQ(handMade->digest, handMade->openRocketDigest);
    EXPECT_EQ(texts->digest.size + 9, texts->openRocketDigest.size);
    EXPECT_NE(texts->digest.sha256, texts->openRocketDigest.sha256);
}

/// The inputs of rockSimExportDesignCases(), in their order.
[[nodiscard]] std::vector<std::string> designCaseInputs()
{
    std::vector<std::string> inputs;
    for (const RockSimExportDesignCase& design : QtRocket::Test::rockSimExportDesignCases())
    {
        inputs.push_back(design.input);
    }
    return inputs;
}

/// What GoogleTest prints for @p design.
[[nodiscard]] std::string printedCase(const RockSimExportDesignCase& design)
{
    std::ostringstream out;
    PrintTo(design, &out);
    return out.str();
}

// The cases of the export's golden tests: the twenty designs, without the text rules; a case
// prints its input's name.
TEST(RockSimExportGoldenTables, TheDesignCasesAreTheTwentyDesigns)
{
    EXPECT_EQ(designCaseInputs(), designInputs());
    EXPECT_EQ(printedCase({.input = "synthetic-airframe"}), "synthetic-airframe");
}

/// Why the design of the synthetic input @p input does not load from its design.ork without a
/// warning and settle into a rocket with a stage; empty when it does.
[[nodiscard]] std::string syntheticDesignProblem(std::string_view input)
{
    const GoldenRockSimExportCase golden = rktCaseOrFail(input);
    if (golden.kind != GoldenRockSimInputKind::SYNTHETIC)
    {
        return std::format("{}: not a synthetic design", input);
    }
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenRockSimExportDesign(golden);
    if (!loaded)
    {
        return std::format("{}: {}", input, loaded.error().toString());
    }
    if (!loaded->warnings.empty())
    {
        return std::format("{}: {} warnings, the first: {}", input, loaded->warnings.size(),
                           loaded->warnings.begin()->toString());
    }
    if (loaded->document->getRocket().getChildCount() == 0)
    {
        return std::format("{}: a rocket without a stage", input);
    }
    return {};
}

/// syntheticDesignProblem() of every synthetic design that has one.
[[nodiscard]] std::vector<std::string> syntheticDesignProblems()
{
    std::vector<std::string> problems;
    for (const std::string_view input : kSyntheticDesigns)
    {
        if (std::string problem = syntheticDesignProblem(input); !problem.empty())
        {
            problems.push_back(std::move(problem));
        }
    }
    return problems;
}

// Each design.ork OpenRocket saved loads without a warning in the examples' environment and
// settles.
TEST(RockSimExportGoldenTables, EachSyntheticDesignLoadsAndSettles)
{
    EXPECT_EQ(syntheticDesignProblems(), std::vector<std::string>{});
}

// An example is loaded as the goldens load it, and settled; the text rules have no design.
TEST(RockSimExportGoldenTables, AnExampleLoadsSettledAndTheTextRulesHaveNoDesign)
{
    const QtRocket::Result<QtRocket::LoadedDocument> example =
        QtRocket::Test::loadSettledGoldenRockSimExportDesign(
            rktCaseOrFail("example-a-simple-model-rocket"));
    ASSERT_TRUE(example.has_value()) << example.error().toString();
    EXPECT_EQ(example->document->getRocket().getName(), "A simple model rocket");

    const QtRocket::Result<QtRocket::LoadedDocument> textRules =
        QtRocket::Test::loadSettledGoldenRockSimExportDesign(rktCaseOrFail(kTextRules));
    ASSERT_FALSE(textRules.has_value());
    EXPECT_EQ(textRules.error().code, QtRocket::ErrorCode::NOT_FOUND);
}

// An input the manifest does not list is not found.
TEST(RockSimExportGoldenTables, AnUnknownInputIsNotFound)
{
    const QtRocket::Result<GoldenRockSimExportCase> golden =
        QtRocket::Test::loadGoldenRockSimExportCase("example-no-such-design");
    ASSERT_FALSE(golden.has_value());
    EXPECT_EQ(golden.error().code, QtRocket::ErrorCode::NOT_FOUND);
}

// ============================================================================== the comparison

/// rockSimTextDifferences() of @p actual against @p expected with the goldens' tolerances.
[[nodiscard]] std::vector<std::string> differencesOf(std::string_view actual,
                                                     std::string_view expected)
{
    return QtRocket::Test::rockSimTextDifferences(actual, expected);
}

/// The number of differences rockSimTextDifferences() reports for @p actual against @p expected.
[[nodiscard]] std::size_t differenceCount(std::string_view actual, std::string_view expected)
{
    return differencesOf(actual, expected).size();
}

/// One line: the element @p name with the text @p text, at one level.
[[nodiscard]] std::string elementLine(std::string_view name, std::string_view text)
{
    return std::format("    <{}>{}</{}>", name, text, name);
}

/// Whether the text @p actual of an element @p name is reported against @p expected.
[[nodiscard]] bool isReported(std::string_view name, std::string_view actual,
                              std::string_view expected)
{
    return differenceCount(elementLine(name, actual), elementLine(name, expected)) == 1;
}

/// Whether the text @p actual of an element @p name agrees with @p expected.
[[nodiscard]] bool agrees(std::string_view name, std::string_view actual, std::string_view expected)
{
    return differenceCount(elementLine(name, actual), elementLine(name, expected)) == 0;
}

/// The exports of the goldens that differ from themselves.
[[nodiscard]] std::vector<std::string> exportsThatDifferFromThemselves()
{
    std::vector<std::string> differing;
    for (const GoldenRockSimInputEntry& input : rktManifestOrFail().inputs)
    {
        for (const GoldenRockSimExportFile& exported : rktCaseOrFail(input.name).exports)
        {
            if (exported.text.empty() || differenceCount(exported.text, exported.text) != 0)
            {
                differing.push_back(std::format("{}/{}", input.name, exported.file));
            }
        }
    }
    return differing;
}

TEST(RockSimExportGoldenText, EqualTextsDoNotDiffer)
{
    EXPECT_EQ(differenceCount("", ""), 0U);
    EXPECT_EQ(differenceCount("<A/>", "<A/>"), 0U);
    EXPECT_EQ(exportsThatDifferFromThemselves(), std::vector<std::string>{});
}

// A double agrees within 1e-9 of the expected one's magnitude: 5e-10 off does, 2e-9 off does not,
// either way.
TEST(RockSimExportGoldenText, ADoubleAgreesWithinTheRelativeTolerance)
{
    EXPECT_TRUE(agrees("KnownCG", "103.87720099084208", "103.87720099084208"));
    EXPECT_TRUE(agrees("KnownCG", "103.87720104278068", "103.87720099084208"));
    EXPECT_TRUE(agrees("KnownCG", "103.87720093890348", "103.87720099084208"));
    EXPECT_TRUE(isReported("KnownCG", "103.87720119859648", "103.87720099084208"));
    EXPECT_TRUE(isReported("KnownCG", "103.87720078308767", "103.87720099084208"));
    // The scientific notation, and a negative number.
    EXPECT_TRUE(agrees("Len", "1.0000000005E7", "1.0E7"));
    EXPECT_TRUE(isReported("Len", "1.000000002E7", "1.0E7"));
    EXPECT_TRUE(agrees("RadialAngle", "-3.1415926551", "-3.141592653589793"));
    EXPECT_TRUE(isReported("RadialAngle", "-3.14159266", "-3.141592653589793"));
    EXPECT_TRUE(isReported("RadialAngle", "3.141592653589793", "-3.141592653589793"));
    // Another notation of the same value agrees: the digits are compared by value.
    EXPECT_TRUE(agrees("Len", "10000000.0", "1.0E7"));
    EXPECT_TRUE(agrees("Len", "1.50", "1.5"));
}

// Below 1e-9 the absolute floor decides: a value that is zero but for rounding agrees with zero.
TEST(RockSimExportGoldenText, ADoubleAgreesWithinTheAbsoluteFloor)
{
    EXPECT_TRUE(agrees("Xb", "5.0E-10", "0.0"));
    EXPECT_TRUE(agrees("Xb", "0.0", "5.0E-10"));
    EXPECT_TRUE(agrees("Xb", "-5.0E-10", "0.0"));
    EXPECT_TRUE(agrees("Xb", "3.0E-12", "1.0E-12"));
    EXPECT_TRUE(isReported("Xb", "2.0E-9", "0.0"));
    EXPECT_TRUE(isReported("Xb", "0.0", "2.0E-9"));
    EXPECT_TRUE(isReported("Density", "3.4E-4", "3.3E-4"));
}

// Two zeros agree only with the same sign: RockSim's Xb of a part at the bottom is "-0.0".
TEST(RockSimExportGoldenText, ZerosAgreeOnlyWithTheSameSign)
{
    EXPECT_TRUE(agrees("Xb", "-0.0", "-0.0"));
    EXPECT_TRUE(agrees("Xb", "0.0", "0.0"));
    EXPECT_TRUE(isReported("Xb", "-0.0", "0.0"));
    EXPECT_TRUE(isReported("Xb", "0.0", "-0.0"));
    EXPECT_TRUE(isReported("PointList", "0.0,-0.0|", "0.0,0.0|"));
}

/// The elements of @p names in which "1.50" is not reported against "1.5".
[[nodiscard]] std::vector<std::string> elementsComparedByValue(
    const std::vector<std::string>& names)
{
    std::vector<std::string> byValue;
    for (const std::string& name : names)
    {
        if (!isReported(name, "1.50", "1.5"))
        {
            byValue.push_back(name);
        }
    }
    return byValue;
}

// A text of the design is compared exactly, whatever it looks like: a part named "1.50" is not
// one named "1.5", and a simulation's name holds its motors' delays.
TEST(RockSimExportGoldenText, ATextOfTheDesignIsComparedExactly)
{
    EXPECT_TRUE(isReported("Name", "1.50", "1.5"));
    EXPECT_TRUE(isReported("SimulationName", "-0.30", "-0.3"));
    EXPECT_TRUE(isReported("SimulationName", "[C6-0.5-0.30] ", "[C6-0.5-0.3] "));
    EXPECT_EQ(elementsComparedByValue({"Name", "Material", "ShroudLineMaterial", "Comments",
                                       "SimulationName", "EngineCode", "EngineMfg"}),
              std::vector<std::string>{});
    EXPECT_EQ(elementsComparedByValue({"Len", "KnownMass", "Names", "name"}),
              (std::vector<std::string>{"Len", "KnownMass", "Names", "name"}));
}

TEST(RockSimExportGoldenText, AChangedTextIsReported)
{
    EXPECT_TRUE(isReported("Material", "Balsa", "Basswood"));
    EXPECT_TRUE(isReported("Name", "Nose cone", "Nose Cone"));
    EXPECT_TRUE(isReported("Name", "a &amp; b", "a & b"));
    EXPECT_TRUE(isReported("Color", "rgb(0,0,240)", "rgb(0,0,241)"));
    EXPECT_TRUE(isReported("Name", "", "x"));
    // Another element, another indentation, another kind of tag: also around equal numbers.
    EXPECT_EQ(differenceCount("    <Len>1.0</Len>", "    <Length>1.0</Length>"), 1U);
    EXPECT_EQ(differenceCount("        <Len>1.0</Len>", "    <Len>1.0</Len>"), 1U);
    EXPECT_EQ(differenceCount("        <Len>1.0000000001</Len>", "    <Len>1.0</Len>"), 1U);
    EXPECT_EQ(differenceCount("    <Len>1.0</Len> ", "    <Len>1.0</Len>"), 1U);
    EXPECT_EQ(differenceCount("    <AttachedParts/>", "    <AttachedParts></AttachedParts>"), 1U);
    EXPECT_EQ(differenceCount("    <Len>1.0</Len>\r", "    <Len>1.0</Len>"), 1U);
}

// The same lines: one missing or one more is reported, with every line it moves.
TEST(RockSimExportGoldenText, AMissingOrAnExtraLineIsReported)
{
    const std::string_view expected = "<A>\n    <B>1.0</B>\n    <C>2.0</C>\n</A>";
    EXPECT_EQ(differenceCount(expected, expected), 0U);
    EXPECT_EQ(differencesOf("<A>\n    <B>1.0</B>\n    <C>2.0</C>", expected),
              std::vector<std::string>{"3 lines, expected 4"});
    EXPECT_EQ(differencesOf("<A>\n    <B>1.0</B>\n    <C>2.0</C>\n</A>\n</A>", expected),
              std::vector<std::string>{"5 lines, expected 4"});
    EXPECT_EQ(differencesOf("<A>\n    <C>2.0</C>\n</A>", expected),
              (std::vector<std::string>{"3 lines, expected 4",
                                        R"(line 2: "<C>2.0</C>" where "<B>1.0</B>" is expected)",
                                        R"(line 3: "</A>" where "<C>2.0</C>" is expected)"}));
    EXPECT_EQ(differencesOf("", expected), std::vector<std::string>{"0 lines, expected 4"});
    // An empty line is a line.
    EXPECT_EQ(differenceCount("<A>\n\n</A>", "<A>\n</A>"), 2U);
}

// The same end: JAXB writes nothing after the last tag, and a final line feed is no line.
TEST(RockSimExportGoldenText, AFinalLineFeedIsReported)
{
    const std::string_view expected = "<A>\n    <B>1.0</B>\n</A>";
    EXPECT_EQ(differencesOf("<A>\n    <B>1.0</B>\n</A>\n", expected),
              std::vector<std::string>{"the text ends with a line feed, expected none"});
    EXPECT_EQ(differencesOf(expected, "<A>\n    <B>1.0</B>\n</A>\n"),
              std::vector<std::string>{"the text ends without a line feed, expected one"});
    EXPECT_EQ(differenceCount("<A>\n    <B>1.0</B>\n</A>\n", "<A>\n    <B>1.0</B>\n</A>\n"), 0U);
}

// Double.toString() always writes a decimal point: an int is no double, and neither is compared
// by value with the other.
TEST(RockSimExportGoldenText, AnIntegerWrittenAsADoubleIsReported)
{
    EXPECT_TRUE(isReported("SerialNo", "3.0", "3"));
    EXPECT_TRUE(isReported("SerialNo", "3", "3.0"));
    EXPECT_TRUE(isReported("StageCount", "4", "3"));
    EXPECT_TRUE(isReported("Len", "1", "1.0"));
    EXPECT_TRUE(isReported("Len", "1.", "1.0"));
    EXPECT_TRUE(isReported("Len", ".5", "0.5"));
    EXPECT_TRUE(isReported("Len", "1.0e7", "1.0E7"));
    EXPECT_TRUE(isReported("Len", "1.0E+7", "1.0E7"));
    EXPECT_TRUE(isReported("Len", "+1.0", "1.0"));
    EXPECT_TRUE(isReported("Len", " 1.0", "1.0"));
    EXPECT_TRUE(isReported("Len", "1.0E", "1.0"));
    EXPECT_TRUE(isReported("Len", "0x1.0p0", "1.0"));
}

// NaN, INF and -INF are compared as texts: each agrees only with itself.
TEST(RockSimExportGoldenText, ANaNOrAnInfinityAgreesOnlyWithItself)
{
    EXPECT_TRUE(agrees("BaseDia", "NaN", "NaN"));
    EXPECT_TRUE(agrees("BaseDia", "INF", "INF"));
    EXPECT_TRUE(agrees("BaseDia", "-INF", "-INF"));
    EXPECT_TRUE(isReported("BaseDia", "NaN", "1.0"));
    EXPECT_TRUE(isReported("BaseDia", "1.0", "NaN"));
    EXPECT_TRUE(isReported("BaseDia", "NaN", "0.0"));
    EXPECT_TRUE(isReported("BaseDia", "INF", "-INF"));
    EXPECT_TRUE(isReported("BaseDia", "INF", "NaN"));
    EXPECT_TRUE(isReported("BaseDia", "INF", "1.7976931348623157E308"));
    EXPECT_TRUE(isReported("BaseDia", "-INF", "-1.7976931348623157E308"));
    // Java's own texts of the infinities are not JAXB's.
    EXPECT_TRUE(isReported("BaseDia", "Infinity", "INF"));
    EXPECT_TRUE(isReported("BaseDia", "-Infinity", "-INF"));
    EXPECT_TRUE(isReported("PointList", "1.0,NaN|", "1.0,2.0|"));
    EXPECT_TRUE(agrees("PointList", "1.0000000001,NaN|", "1.0,NaN|"));
}

// A PointList ("x,y|x,y|") and a wind table ("a,b,c") are compared number by number, with the same
// separators and the same count.
TEST(RockSimExportGoldenText, AListOfDoublesIsComparedNumberByNumber)
{
    const std::string_view points = "59.99999999999999,7.5|50.0,30.0|20.0,30.0|0.0,0.0|";
    EXPECT_TRUE(agrees("PointList", "60.0,7.5|50.0,30.0|20.0,30.0|0.0,0.0|", points));
    EXPECT_TRUE(agrees("PointList", "60.0,7.5|50.00000000001,30.0|20.0,30.0|0.0,0.0|", points));
    EXPECT_TRUE(isReported("PointList", "60.1,7.5|50.0,30.0|20.0,30.0|0.0,0.0|", points));
    EXPECT_TRUE(isReported("PointList", "60.0,7.5|50.0,30.0|20.0,30.1|0.0,0.0|", points));
    // Another separator, a missing last bar, a point more or less.
    EXPECT_TRUE(isReported("PointList", "60.0,7.5,50.0,30.0|20.0,30.0|0.0,0.0|", points));
    EXPECT_TRUE(isReported("PointList", "60.0,7.5|50.0,30.0|20.0,30.0|0.0,0.0", points));
    EXPECT_TRUE(isReported("PointList", "60.0,7.5|50.0,30.0|20.0,30.0|", points));
    EXPECT_TRUE(isReported("PointList", "60.0,7.5|50.0,30.0|20.0,30.0|0.0,0.0|0.0,0.0|", points));
    EXPECT_TRUE(isReported("PointList", "60.0,7.5|50.0,30.0|20.0,30.0|0.0,0.0||", points));
    EXPECT_TRUE(isReported("PointList", "", points));

    EXPECT_TRUE(agrees("LaunchWindSpeedTable", "3.0,9.000000001,0.0", "3.0,9.0,0.0"));
    EXPECT_TRUE(isReported("LaunchWindSpeedTable", "3.0,9.1,0.0", "3.0,9.0,0.0"));
    EXPECT_TRUE(isReported("LaunchWindSpeedTable", "3.0,9.0", "3.0,9.0,0.0"));
    EXPECT_TRUE(isReported("LaunchWindSpeedTable", "3.0,9,0.0", "3.0,9.0,0.0"));
    EXPECT_TRUE(isReported("LaunchWindSpeedTable", "3.0, 9.0,0.0", "3.0,9.0,0.0"));
}

// A difference names its line (from 1), the element and the two numbers, or shows the two lines
// without their indentation.
TEST(RockSimExportGoldenText, ADifferenceNamesItsLineAndWhatDiffers)
{
    EXPECT_EQ(
        differencesOf("<A>\n    <Len>2.0</Len>\n</A>", "<A>\n    <Len>1.0</Len>\n</A>"),
        std::vector<std::string>{"line 2 (<Len>): 2.0 where 1.0 is expected (number 1 of 1)"});
    EXPECT_EQ(differencesOf(elementLine("PointList", "1.0,2.0|3.0,4.5|"),
                            elementLine("PointList", "1.0,2.0|3.0,4.0|")),
              std::vector<std::string>{
                  "line 1 (<PointList>): 4.5 where 4.0 is expected (number 4 of 4)"});
    EXPECT_EQ(differencesOf(elementLine("Name", "Nose"), elementLine("Name", "Tail")),
              std::vector<std::string>{
                  R"(line 1: "<Name>Nose</Name>" where "<Name>Tail</Name>" is expected)"});
}

/// @p count lines of an element Len with the numbers from @p first on.
[[nodiscard]] std::string lengthLines(int count, int first)
{
    std::string text;
    for (int i = 0; i < count; ++i)
    {
        text += std::format("{}<Len>{}.0</Len>", i == 0 ? "" : "\n", first + i);
    }
    return text;
}

// At most the asked number of differences is listed, then how many more there are.
TEST(RockSimExportGoldenText, TheListOfDifferencesIsBounded)
{
    const std::string actual   = lengthLines(30, 100);
    const std::string expected = lengthLines(30, 200);
    EXPECT_EQ(differenceCount(actual, expected), 21U);
    EXPECT_EQ(differencesOf(actual, expected).back(), "and 10 more");

    const std::vector<std::string> five =
        QtRocket::Test::rockSimTextDifferences(actual, expected, 1e-9, 1e-9, 5);
    ASSERT_EQ(five.size(), 6U);
    EXPECT_EQ(five.front(), "line 1 (<Len>): 100.0 where 200.0 is expected (number 1 of 1)");
    EXPECT_EQ(five.back(), "and 25 more");
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(actual, expected, 1e-9, 1e-9, 30).size(), 30U);
}

// The tolerances are the caller's: a wider one lets more agree, none lets only equal values.
TEST(RockSimExportGoldenText, TheTolerancesAreTheCallers)
{
    const std::string actual   = elementLine("Len", "100.001");
    const std::string expected = elementLine("Len", "100.0");
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(actual, expected).size(), 1U);
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(actual, expected, 1e-4).size(), 0U);
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(actual, expected, 0.0, 0.01).size(), 0U);
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(actual, expected, 0.0, 0.0).size(), 1U);
    EXPECT_EQ(
        QtRocket::Test::rockSimTextDifferences(elementLine("Len", "100.00"), expected, 0.0, 0.0)
            .size(),
        0U);
}

/// @p text with the first occurrence of @p from replaced by @p to.
[[nodiscard]] std::string replacedOnce(std::string text, std::string_view from, std::string_view to)
{
    const std::size_t position = text.find(from);
    EXPECT_NE(position, std::string::npos) << from;
    if (position != std::string::npos)
    {
        text.replace(position, from.size(), to);
    }
    return text;
}

/// The number of differences of @p golden with its first @p from replaced by @p to, against
/// @p golden.
[[nodiscard]] std::size_t mutationCount(const std::string& golden, std::string_view from,
                                        std::string_view to)
{
    return differenceCount(replacedOnce(golden, from, to), golden);
}

// The comparison of a design's export reports what differs and nothing within the tolerance: the
// export of the attachments against itself changed once at a time.
TEST(RockSimExportGoldenText, EveryChangeOfAnExportIsReportedAndNothingWithinTheTolerance)
{
    const std::string golden = exportTextOrFail("synthetic-attachments", "export.rkt");
    ASSERT_FALSE(golden.empty());

    EXPECT_EQ(differenceCount(golden, golden), 0U);
    // A double: its last bits, then more than the tolerance; a negative zero.
    EXPECT_EQ(mutationCount(golden, ">-3.141592653589793<", ">-3.1415926535897936<"), 0U);
    EXPECT_EQ(mutationCount(golden, ">-3.141592653589793<", ">-3.141592654<"), 0U);
    EXPECT_EQ(mutationCount(golden, ">-3.141592653589793<", ">-3.1415927<"), 1U);
    EXPECT_EQ(mutationCount(golden, ">-3.141592653589793<", ">3.141592653589793<"), 1U);
    EXPECT_EQ(mutationCount(golden, "<Density>3.3E-4<", "<Density>3.30000000001E-4<"), 0U);
    EXPECT_EQ(mutationCount(golden, "<Density>3.3E-4<", "<Density>3.4E-4<"), 1U);
    EXPECT_EQ(mutationCount(golden, "<Xb>-0.0</Xb>", "<Xb>0.0</Xb>"), 1U);
    // A list of doubles.
    EXPECT_EQ(mutationCount(golden, ">59.99999999999999,7.5|", ">60.0,7.5|"), 0U);
    EXPECT_EQ(mutationCount(golden, ">59.99999999999999,7.5|", ">59.0,7.5|"), 1U);
    EXPECT_EQ(mutationCount(golden, ">59.99999999999999,7.5|", ">59.99999999999999,7.5,"), 1U);
    // An int and the texts exactly.
    EXPECT_EQ(mutationCount(golden, "<LastSerialNumber>57<", "<LastSerialNumber>57.0<"), 1U);
    EXPECT_EQ(mutationCount(golden, "<LastSerialNumber>57<", "<LastSerialNumber>58<"), 1U);
    EXPECT_EQ(mutationCount(golden, "Nose bulkhead", "Nose Bulkhead"), 1U);
    EXPECT_EQ(mutationCount(golden, R"(("birch"))", "(&quot;birch&quot;)"), 1U);
    EXPECT_EQ(mutationCount(golden, "Kevlar thread &lt;138&gt;", "Kevlar thread &lt;138.0&gt;"),
              1U);
    EXPECT_EQ(mutationCount(golden, "<AttachedParts/>", "<AttachedParts></AttachedParts>"), 1U);
    EXPECT_EQ(mutationCount(golden, "    <FileVersion>", "<FileVersion>"), 1U);
    // A line more or less, and the end.
    EXPECT_EQ(mutationCount(golden, "\n</RockSimDocument>", ""), 1U);
    EXPECT_EQ(differenceCount(golden + "\n", golden), 1U);
    EXPECT_EQ(differenceCount(golden + "\n</RockSimDocument>", golden), 1U);
    EXPECT_GT(mutationCount(golden, "            <UseKnownMass>0</UseKnownMass>\n", ""), 1U);
}

// The same on the export of the simulations: the names of the simulations and of the motors are
// texts, the wind tables lists of doubles.
TEST(RockSimExportGoldenText, EveryChangeOfASimulationIsReportedAndNothingWithinTheTolerance)
{
    const std::string golden = exportTextOrFail("synthetic-simulations", "export.rkt");
    ASSERT_FALSE(golden.empty());

    EXPECT_EQ(differenceCount(golden, golden), 0U);
    EXPECT_EQ(mutationCount(golden, "[C6-0.5-0.30, ", "[C6-0.5-0.3, "), 1U);
    EXPECT_EQ(mutationCount(golden, "<EngineCode>D12<", "<EngineCode>D12.0<"), 1U);
    EXPECT_EQ(mutationCount(golden, "<EngineMfg>Estes<", "<EngineMfg>estes<"), 1U);
    EXPECT_EQ(mutationCount(golden, "<Comments>Defaults<", "<Comments>defaults<"), 1U);
    EXPECT_EQ(mutationCount(golden, "Table>3.0,9.0,0.0,", "Table>3.0,9.000000001,0.0,"), 0U);
    EXPECT_EQ(mutationCount(golden, "Table>3.0,9.0,0.0,", "Table>3.0,9.5,0.0,"), 1U);
    EXPECT_EQ(mutationCount(golden, "Table>3.0,9.0,0.0,", "Table>3.0,9.0,-0.0,"), 1U);
    EXPECT_EQ(mutationCount(golden, "Table>3.0,9.0,0.0,", "Table>3.0,9.0,"), 1U);
    EXPECT_EQ(mutationCount(golden, ">0.08726646259971647<", ">0.08726646259971648<"), 0U);
    EXPECT_EQ(mutationCount(golden, ">0.08726646259971647<", ">0.0872665<"), 1U);
    EXPECT_EQ(mutationCount(golden, ">712.5585985689613<", ">712.5585985<"), 0U);
    EXPECT_EQ(mutationCount(golden, ">712.5585985689613<", ">712.55<"), 1U);
}

// ============================================================================== the export

/// A warning of a simulation's motor, as the tables below hold it: the simulation's name, the
/// name of the motor's mount, the motor's code, and the element Java files the motor under
/// though the file's stage of that element does not hold its mount; without an element, a motor
/// that never ignites and is left out of the file.
struct MotorLine
{
    std::string_view simulation;
    std::string_view mount;
    std::string_view code;
    std::string_view misfiledUnder;
};

/// The export's warning of @p line.
[[nodiscard]] std::string warningOf(const MotorLine& line)
{
    using QtRocket::RockSimExportContext;
    if (line.misfiledUnder.empty())
    {
        return RockSimExportContext::motorLeftOut(line.code, line.mount, line.simulation,
                                                  RockSimExportContext::kMotorNeverIgnites);
    }
    return RockSimExportContext::motorMisfiled(line.code, line.mount, line.simulation,
                                               line.misfiledUnder);
}

/// What the export of one simulation of the design synthetic-simulations warns of. The design
/// has the stages Sustainer, Boosters (a parallel stage on the sustainer's tube) and Lower stage,
/// numbered 0, 1 and 2, of which the file holds two: Stage3Parts, the sustainer with its
/// boosters, and Stage2Parts, the lower stage.
struct SimulationsFlight
{
    /// The simulation's name.
    std::string_view simulation;
    /// The code of the sustainer's motor when it never ignites, else empty.
    std::string_view sustainerThatNeverIgnites;
    /// The code of the boosters' motor, which is filed under Stage2Engines.
    std::string_view booster;
    /// The code of the lower stage's motor, which is filed under Stage1Engines.
    std::string_view lower;
};

/// The simulations of the design synthetic-simulations that have motors, in the document's
/// order (the seventh, "No motors", has none and gives no warning).
constexpr std::array<SimulationsFlight, 6> kSimulationsFlights{{
    {.simulation = "Defaults", .sustainerThatNeverIgnites = "", .booster = "C6", .lower = "F52T"},
    {.simulation                = "Average wind, into the wind",
     .sustainerThatNeverIgnites = "",
     .booster                   = "B6",
     .lower                     = "G80T"},
    {.simulation                = "Average wind & a rod direction <123>",
     .sustainerThatNeverIgnites = "",
     .booster                   = "D21T",
     .lower                     = "116G126-13A"},
    {.simulation                = "Multi-level wind, two levels above sea level",
     .sustainerThatNeverIgnites = "",
     .booster                   = "C6",
     .lower                     = "F52T"},
    {.simulation                = "Multi-level wind, 26 levels above ground",
     .sustainerThatNeverIgnites = "D12",
     .booster                   = "C6",
     .lower                     = "F52T"},
    {.simulation                = "A motor that never ignites",
     .sustainerThatNeverIgnites = "D12",
     .booster                   = "C6",
     .lower                     = "F52T"},
}};

/// The motor warnings of the design synthetic-simulations: for each simulation, in the order of
/// its motors, the sustainer's motor that never ignites and is left out, the boosters' motor,
/// which Java files under Stage2Engines though the boosters are parts of the file's first stage
/// (one warning for the two boosters: equal texts), and the lower stage's, which Java files under
/// Stage1Engines, a stage the file does not have.
[[nodiscard]] std::vector<MotorLine> simulationsMotorLines()
{
    std::vector<MotorLine> lines;
    for (const SimulationsFlight& flight : kSimulationsFlights)
    {
        if (!flight.sustainerThatNeverIgnites.empty())
        {
            lines.push_back({.simulation    = flight.simulation,
                             .mount         = "Sustainer mount",
                             .code          = flight.sustainerThatNeverIgnites,
                             .misfiledUnder = ""});
        }
        lines.push_back({.simulation    = flight.simulation,
                         .mount         = "Booster mount",
                         .code          = flight.booster,
                         .misfiledUnder = "Stage2Engines"});
        lines.push_back({.simulation    = flight.simulation,
                         .mount         = "Lower mount",
                         .code          = flight.lower,
                         .misfiledUnder = "Stage1Engines"});
    }
    return lines;
}

/// The warnings of a design's export: those of its parts and stages, then those of its
/// simulations' motors, each in the export's order.
struct ExpectedWarnings
{
    std::vector<std::string> ofTheDesign;
    std::vector<MotorLine>   ofTheMotors;

    /// The texts, in the export's order.
    [[nodiscard]] std::vector<std::string> texts() const
    {
        std::vector<std::string> all = ofTheDesign;
        for (const MotorLine& line : ofTheMotors)
        {
            all.push_back(warningOf(line));
        }
        return all;
    }
};

/// The warnings the export of the design @p input gives, in their order; a design that is not
/// named gives none (twelve of the examples and the pods and boosters, whose heavy pod's
/// override covers no subcomponent).
/// - Four examples hold rail buttons, which the format has no place for: Chute release, Dual
///   parachute deployment and Parallel booster staging one, Two stage high power rocket two of
///   one name, which are one warning (equal texts). Dual parachute deployment's override that
///   covers subcomponents is its stage's, which the file's stage holds: no warning.
/// - Parallel booster staging has one stage, whose body tube holds the boosters, a parallel
///   stage: its stage number is 1, so Java files the boosters' motor under Stage2Engines, while
///   the boosters are parts of the file's one stage, Stage3Parts (one warning for the two
///   boosters: equal texts).
/// - Of the airframe the rocket's own mass override, for which the format has no place, the
///   overrides of the second and the third stage, which do not cover their parts and which the
///   file holds as those of the whole stages, and the fourth stage, which it cannot hold.
/// - Of the attachments, in the order of the design: the launch lug of two instances, the rail
///   button, the three components inside the payload box, a mass component, and the body tube
///   whose mass override covers its subcomponents.
/// - Of the simulations those of their engines (simulationsMotorLines()).
[[nodiscard]] ExpectedWarnings expectedExportWarnings(std::string_view input)
{
    using QtRocket::RockSimExportContext;
    if (input == "example-chute-release" || input == "example-dual-parachute-deployment" ||
        input == "example-two-stage-high-power-rocket")
    {
        return {.ofTheDesign = {RockSimExportContext::componentLeftOut("Rail Button")},
                .ofTheMotors = {}};
    }
    if (input == "example-parallel-booster-staging")
    {
        return {.ofTheDesign = {RockSimExportContext::componentLeftOut("Rail Button")},
                .ofTheMotors = {{.simulation    = "Simulation 1",
                                 .mount         = "Booster Motor Tube",
                                 .code          = "E12",
                                 .misfiledUnder = "Stage2Engines"}}};
    }
    if (input == "synthetic-airframe")
    {
        return {
            .ofTheDesign =
                {
                    RockSimExportContext::rocketOverride(R"(Airframe: <four> stages & "shapes")"),
                    RockSimExportContext::stageOverride("Second"),
                    RockSimExportContext::stageOverride("Third"),
                    RockSimExportContext::stageLeftOut("Fourth"),
                },
            .ofTheMotors = {}};
    }
    if (input == "synthetic-attachments")
    {
        return {.ofTheDesign =
                    {
                        RockSimExportContext::launchLugInstances("Two lugs", 2),
                        RockSimExportContext::componentLeftOut("Rail buttons"),
                        RockSimExportContext::componentLeftOut("Boxed parachute"),
                        RockSimExportContext::componentLeftOut("Boxed tube"),
                        RockSimExportContext::componentLeftOut("Boxed battery"),
                        RockSimExportContext::subcomponentOverride(
                            "Tube with a covering mass override"),
                    },
                .ofTheMotors = {}};
    }
    if (input == "synthetic-simulations")
    {
        return {.ofTheDesign = {}, .ofTheMotors = simulationsMotorLines()};
    }
    return {};
}

/// The differences of the export of the design @p input from OpenRocket's that come from outside
/// the export (another subsystem's number beyond the comparison's tolerance), pinned as
/// rockSimTextDifferences() words them, each with the element, its cause and its OpenRocket bug:
/// none. A difference is pinned here with its cause, never met by a wider tolerance.
[[nodiscard]] std::vector<std::string> pinnedExportDifferences(std::string_view /*input*/)
{
    return {};
}

/// What QtRocket's export of a design of the goldens gave: its text and its warnings, or why
/// there is none.
struct DesignExport
{
    std::string              text;
    std::vector<std::string> warnings;
    std::string              error;
};

/// The texts of @p warnings, in their order.
[[nodiscard]] std::vector<std::string> textsOf(const QtRocket::WarningSet& warnings)
{
    std::vector<std::string> texts;
    for (const QtRocket::Warning& warning : warnings)
    {
        texts.push_back(warning.toString());
    }
    return texts;
}

/// RockSimSaver::marshalToRockSim() of @p document.
[[nodiscard]] DesignExport exportOf(const QtRocket::OpenRocketDocument& document)
{
    QtRocket::WarningSet          warnings;
    QtRocket::Result<std::string> text =
        QtRocket::RockSimSaver::marshalToRockSim(document, warnings);
    DesignExport exported;
    exported.warnings = textsOf(warnings);
    if (!text)
    {
        exported.error = text.error().toString();
        return exported;
    }
    exported.text = std::move(*text);
    return exported;
}

/// GeneralRocketSaver::saveToBytes() of @p document with storage options of the RockSim format:
/// the file's bytes as a text, and the save's warnings.
[[nodiscard]] DesignExport saveOf(QtRocket::OpenRocketDocument& document)
{
    const QtRocket::InMemoryPreferences preferences;
    QtRocket::GeneralRocketSaver        saver(preferences);
    QtRocket::StorageOptions            options;
    options.setFileType(QtRocket::StorageOptions::FileType::ROCKSIM);
    const QtRocket::Result<std::vector<std::byte>> bytes = saver.saveToBytes(document, options);
    DesignExport                                   saved;
    saved.warnings = textsOf(saver.getWarnings());
    if (!bytes)
    {
        saved.error = bytes.error().toString();
        return saved;
    }
    saved.text = QtRocket::bytesToString(*bytes);
    return saved;
}

class RockSimExportGolden : public ::testing::TestWithParam<RockSimExportDesignCase>
{
protected:
    /// The design of the case, loaded and settled as the generator exported it; a failure of the
    /// test and no document when it does not load.
    [[nodiscard]] static QtRocket::Result<QtRocket::LoadedDocument> loadDesign()
    {
        QtRocket::Result<QtRocket::LoadedDocument> loaded =
            QtRocket::Test::loadSettledGoldenRockSimExportDesign(rktCaseOrFail(GetParam().input));
        if (!loaded)
        {
            ADD_FAILURE() << loaded.error().toString();
        }
        return loaded;
    }
};

// QtRocket's export of a design is OpenRocket's with QtRocket's fixes, export.rkt: the same
// lines, the doubles within the goldens' tolerance and everything else exactly; and its warnings
// are exactly the table's.
TEST_P(RockSimExportGolden, TheExportIsOpenRocketsWithQtRocketsFixes)
{
    const std::string& input    = GetParam().input;
    const std::string  expected = exportTextOrFail(input, "export.rkt");
    ASSERT_FALSE(expected.empty());
    const QtRocket::Result<QtRocket::LoadedDocument> loaded = loadDesign();
    ASSERT_TRUE(loaded.has_value());
    const DesignExport exported = exportOf(*loaded->document);
    ASSERT_EQ(exported.error, "");
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(exported.text, expected),
              pinnedExportDifferences(input));
    EXPECT_EQ(exported.warnings, expectedExportWarnings(input).texts());
}

// A save of the design in the RockSim format is that text and nothing else, byte for byte, with
// the export's warnings.
TEST_P(RockSimExportGolden, TheSavedRockSimFileIsTheExportsText)
{
    const QtRocket::Result<QtRocket::LoadedDocument> loaded = loadDesign();
    ASSERT_TRUE(loaded.has_value());
    const DesignExport exported = exportOf(*loaded->document);
    ASSERT_EQ(exported.error, "");
    const DesignExport saved = saveOf(*loaded->document);
    ASSERT_EQ(saved.error, "");
    EXPECT_TRUE(saved.text == exported.text) << "the saved file is not the export's text";
    EXPECT_EQ(saved.warnings, exported.warnings);
}

/// The .ork save of @p document (without storage options of its own), or its error's text.
[[nodiscard]] std::string orkTextOf(QtRocket::OpenRocketDocument& document)
{
    const QtRocket::InMemoryPreferences preferences;
    QtRocket::WarningSet                warnings;
    QtRocket::ErrorSet                  errors;
    const QtRocket::Result<std::string> text =
        QtRocket::OpenRocketSaver::save(document, preferences, warnings, errors);
    return text ? *text : text.error().toString();
}

// An export changes nothing of the design: it splits the clusters and pods, moves the couplers'
// children and turns the pods' parts in a copy of the rocket. The design's own .ork save, its
// rocket's modification ids and its state of being saved are the same after three exports, whose
// texts are one, and estimateFileSize() is that text's size.
TEST_P(RockSimExportGolden, TheExportLeavesTheDesignAsItWas)
{
    const QtRocket::Result<QtRocket::LoadedDocument> loaded = loadDesign();
    ASSERT_TRUE(loaded.has_value());
    QtRocket::OpenRocketDocument& document = *loaded->document;
    // A save stores the automatic dimensions it computes, as Java's getters do.
    static_cast<void>(orkTextOf(document));
    const std::string     before    = orkTextOf(document);
    const QtRocket::ModId modId     = document.getRocket().getModId();
    const QtRocket::ModId treeModId = document.getRocket().getTreeModId();
    const bool            isSaved   = document.isSaved();
    ASSERT_TRUE(before.contains("<openrocket"));

    const DesignExport first = exportOf(document);
    ASSERT_EQ(first.error, "");
    EXPECT_EQ(QtRocket::RockSimSaver::estimateFileSize(document),
              static_cast<std::int64_t>(first.text.size()));
    const DesignExport second = exportOf(document);
    EXPECT_TRUE(second.text == first.text) << "the second export differs from the first";
    EXPECT_EQ(second.warnings, first.warnings);

    EXPECT_TRUE(orkTextOf(document) == before) << "the export changed the design";
    EXPECT_TRUE(document.getRocket().getModId() == modId);
    EXPECT_TRUE(document.getRocket().getTreeModId() == treeModId);
    EXPECT_EQ(document.isSaved(), isSaved);
}

/// The component of @p rocket that is a direct stage and holds @p component, or nullptr.
[[nodiscard]] const QtRocket::RocketComponent* directStageOf(
    const QtRocket::Rocket& rocket, const QtRocket::RocketComponent& component)
{
    const QtRocket::RocketComponent* top = &component;
    while (top->getParent() != nullptr && top->getParent() != &rocket)
    {
        top = top->getParent();
    }
    return top->getParent() == &rocket ? top : nullptr;
}

/// Whether the mass or CG override of @p component covers subcomponents it has.
[[nodiscard]] bool coversSubcomponents(const QtRocket::RocketComponent& component)
{
    const bool mass = component.isMassOverridden() && component.isSubcomponentsOverriddenMass();
    const bool cg   = component.isCGOverridden() && component.isSubcomponentsOverriddenCG();
    return component.getChildCount() > 0 && (mass || cg);
}

/// Adds to @p lines the warnings that @p component, a component below one of the first three
/// stages of a design, and the components below it call for by what they are, whatever the
/// export does: whatever is inside a mass component, which the file writes without its contents;
/// a rail button, which the format has no place for; a launch lug of several instances, of which
/// the file holds one; a component whose mass or CG override covers subcomponents it has.
void addPartLines(const QtRocket::RocketComponent& component, std::vector<std::string>& lines)
{
    using QtRocket::RockSimExportContext;
    if (dynamic_cast<const QtRocket::MassObject*>(&component) != nullptr)
    {
        for (const QtRocket::RocketComponent* const inside : component.getAllChildren())
        {
            lines.push_back(RockSimExportContext::componentLeftOut(inside->getName()));
        }
        return;
    }
    if (dynamic_cast<const QtRocket::RailButton*>(&component) != nullptr)
    {
        lines.push_back(RockSimExportContext::componentLeftOut(component.getName()));
    }
    if (const auto* const lug = dynamic_cast<const QtRocket::LaunchLug*>(&component);
        lug != nullptr && lug->getInstanceCount() > 1)
    {
        lines.push_back(
            RockSimExportContext::launchLugInstances(lug->getName(), lug->getInstanceCount()));
    }
    if (coversSubcomponents(component))
    {
        lines.push_back(RockSimExportContext::subcomponentOverride(component.getName()));
    }
    for (const QtRocket::RocketComponent* const child : component.getChildren())
    {
        addPartLines(*child, lines);
    }
}

/// Adds to @p lines the warnings that @p rocket itself calls for: of an override that covers its
/// stages, and of a mass override that adds to their masses, neither of which has a place in the
/// file.
void addRocketLines(const QtRocket::Rocket& rocket, std::vector<std::string>& lines)
{
    using QtRocket::RockSimExportContext;
    if (coversSubcomponents(rocket))
    {
        lines.push_back(RockSimExportContext::subcomponentOverride(rocket.getName()));
    }
    if (rocket.isMassOverridden() && !rocket.isSubcomponentsOverriddenMass())
    {
        lines.push_back(RockSimExportContext::rocketOverride(rocket.getName()));
    }
}

/// Whether @p stage, a direct stage that holds parts, has a mass or CG override that does not
/// cover them, which the file holds as that of the whole stage.
[[nodiscard]] bool overridesOnlyItself(const QtRocket::RocketComponent& stage)
{
    const bool mass = stage.isMassOverridden() && !stage.isSubcomponentsOverriddenMass();
    const bool cg   = stage.isCGOverridden() && !stage.isSubcomponentsOverriddenCG();
    return stage.getChildCount() > 0 && (mass || cg);
}

/// The warnings the design @p rocket calls for by what it holds, sorted and each once: those of
/// the rocket's own overrides (addRocketLines()), of the overrides of its first three stages, of
/// their parts (addPartLines()) and one for each stage beyond the third.
[[nodiscard]] std::vector<std::string> designLinesOf(const QtRocket::Rocket& rocket)
{
    std::vector<std::string> lines;
    std::size_t              stageIndex = 0;
    addRocketLines(rocket, lines);
    for (const QtRocket::RocketComponent* const stage : rocket.getChildren())
    {
        if (stageIndex++ >= 3)
        {
            lines.push_back(QtRocket::RockSimExportContext::stageLeftOut(stage->getName()));
            continue;
        }
        if (overridesOnlyItself(*stage))
        {
            lines.push_back(QtRocket::RockSimExportContext::stageOverride(stage->getName()));
        }
        for (const QtRocket::RocketComponent* const part : stage->getChildren())
        {
            addPartLines(*part, lines);
        }
    }
    std::ranges::sort(lines);
    const auto repeated = std::ranges::unique(lines);
    lines.erase(repeated.begin(), repeated.end());
    return lines;
}

/// @p lines sorted.
[[nodiscard]] std::vector<std::string> sorted(std::vector<std::string> lines)
{
    std::ranges::sort(lines);
    return lines;
}

/// The first component named @p name below @p component, in pre-order, or nullptr.
[[nodiscard]] const QtRocket::RocketComponent* findNamed(const QtRocket::RocketComponent& component,
                                                         std::string_view                 name)
{
    for (const QtRocket::RocketComponent* const child : component.getChildren())
    {
        if (child->getName() == name)
        {
            return child;
        }
        if (const QtRocket::RocketComponent* const found = findNamed(*child, name))
        {
            return found;
        }
    }
    return nullptr;
}

/// The element under which Java files the engines of a mount of the stage number @p stageNumber
/// (SimulationResultsDTO), "?" beyond the third.
[[nodiscard]] std::string_view engineElementOfStage(int stageNumber)
{
    constexpr std::array<std::string_view, 3> kElements{"Stage3Engines", "Stage2Engines",
                                                        "Stage1Engines"};
    return stageNumber >= 0 && stageNumber < 3 ? kElements.at(static_cast<std::size_t>(stageNumber))
                                               : std::string_view{"?"};
}

/// The index of the direct stage of @p rocket that holds @p component, or -1.
[[nodiscard]] int directStageIndexOf(const QtRocket::Rocket&          rocket,
                                     const QtRocket::RocketComponent& component)
{
    const QtRocket::RocketComponent* const top   = directStageOf(rocket, component);
    int                                    index = 0;
    for (const QtRocket::RocketComponent* const stage : rocket.getChildren())
    {
        if (stage == top)
        {
            return index;
        }
        ++index;
    }
    return -1;
}

/// Why @p line is not a warning the design @p document calls for; empty when it is: the design
/// has a simulation of the line's name, in whose flight configuration the motor mount of the
/// line's name holds a motor of the line's code, which either never ignites (a motor left out)
/// or stands in a stage whose number, which counts the parallel stages, is the line's element
/// and not the direct stage's that holds the mount (a motor filed under another stage).
[[nodiscard]] std::string motorLineProblem(const QtRocket::OpenRocketDocument& document,
                                           const MotorLine&                    line)
{
    const std::vector<std::shared_ptr<QtRocket::Simulation>> simulations =
        document.getSimulations();
    const auto simulation = std::ranges::find_if(simulations, [&line](const auto& candidate) {
        return candidate->getName() == line.simulation;
    });
    if (simulation == simulations.end())
    {
        return std::format("no simulation '{}'", line.simulation);
    }
    const QtRocket::Rocket&                rocket    = document.getRocket();
    const QtRocket::RocketComponent* const component = findNamed(rocket, line.mount);
    const auto* const mount = dynamic_cast<const QtRocket::MotorMount*>(component);
    if (component == nullptr || mount == nullptr)
    {
        return std::format("no motor mount '{}'", line.mount);
    }
    const QtRocket::MotorConfiguration& configuration =
        mount->getMotorConfig((*simulation)->getFlightConfigurationId());
    const std::shared_ptr<const QtRocket::Motor> motor = configuration.getMotor();
    if (motor == nullptr || (motor->getCode() != line.code && motor->getDesignation() != line.code))
    {
        return std::format("'{}' holds no motor {} in '{}'", line.mount, line.code,
                           line.simulation);
    }
    const bool neverIgnites = configuration.getIgnitionEvent() == QtRocket::IgnitionEvent::NEVER;
    if (line.misfiledUnder.empty())
    {
        return neverIgnites ? "" : std::format("the motor of '{}' ignites", line.mount);
    }
    const int stageNumber = component->getStageNumber();
    if (neverIgnites || engineElementOfStage(stageNumber) != line.misfiledUnder ||
        directStageIndexOf(rocket, *component) == stageNumber)
    {
        return std::format("the motor of '{}' is not misfiled under {}", line.mount,
                           line.misfiledUnder);
    }
    return {};
}

/// motorLineProblem() of every line of @p lines that has one.
[[nodiscard]] std::vector<std::string> motorLineProblems(
    const QtRocket::OpenRocketDocument& document, const std::vector<MotorLine>& lines)
{
    std::vector<std::string> problems;
    for (const MotorLine& line : lines)
    {
        if (std::string problem = motorLineProblem(document, line); !problem.empty())
        {
            problems.push_back(std::move(problem));
        }
    }
    return problems;
}

// Each line of the table is a warning the design calls for, read from the design and not from the
// export: the table's warnings of the parts and stages are exactly those of the rail buttons, the
// contents of mass components, the launch lugs of several instances, the overrides of the rocket,
// of the stages and of the parts and the stages beyond the third that the design holds, and each
// of its motors stands in the design as the line says.
TEST_P(RockSimExportGolden, TheTablesWarningsAreWhatTheDesignHolds)
{
    const QtRocket::Result<QtRocket::LoadedDocument> loaded = loadDesign();
    ASSERT_TRUE(loaded.has_value());
    const ExpectedWarnings expected = expectedExportWarnings(GetParam().input);
    EXPECT_EQ(designLinesOf(loaded->document->getRocket()), sorted(expected.ofTheDesign));
    EXPECT_EQ(motorLineProblems(*loaded->document, expected.ofTheMotors),
              std::vector<std::string>{});
}

INSTANTIATE_TEST_SUITE_P(Designs, RockSimExportGolden,
                         ::testing::ValuesIn(QtRocket::Test::rockSimExportDesignCases()),
                         QtRocket::Test::rockSimExportDesignCaseTestName);

// ============================================================================== the reimport

/// A component of a tree as a line: its depth (0 for the rocket), its Java class and its name.
[[nodiscard]] std::string treeLine(int depth, std::string_view javaClass, std::string_view name)
{
    return std::format("{} {} | {}", depth, javaClass, name);
}

/// Adds @p component, which stands at @p depth, and the components below it to @p lines, in
/// pre-order.
void addTreeLines(const QtRocket::RocketComponent& component, int depth,
                  std::vector<std::string>& lines)
{
    lines.push_back(
        treeLine(depth, QtRocket::DocumentConfig::javaClassName(component), component.getName()));
    for (const QtRocket::RocketComponent* const child : component.getChildren())
    {
        addTreeLines(*child, depth + 1, lines);
    }
}

/// What a loader made of an export: its tree, line by line, and its warnings; or why it did not
/// load.
struct Reimport
{
    std::vector<std::string> tree;
    std::vector<std::string> warnings;
    std::string              error;
};

/// What OpenRocket's loader made of @p exported, as its table records it.
[[nodiscard]] Reimport openRocketsReimportOf(const GoldenRockSimExportFile& exported)
{
    Reimport reimport;
    reimport.error    = exported.reimport.loads ? "" : exported.reimport.error.value_or("?");
    reimport.warnings = exported.reimport.warnings;
    for (const QtRocket::Test::GoldenRockSimReimportedComponent& component :
         exported.reimport.components)
    {
        reimport.tree.push_back(treeLine(component.depth, component.javaClass, component.name));
    }
    return reimport;
}

/// What QtRocket's loader makes of the export @p text, read as a .rkt file is.
[[nodiscard]] Reimport qtRocketsReimportOf(std::string_view text)
{
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::importRockSimBytes(QtRocket::stringToBytes(text));
    Reimport reimport;
    if (!imported)
    {
        reimport.error = imported.error().toString();
        return reimport;
    }
    reimport.warnings = textsOf(imported->loaded.warnings);
    addTreeLines(imported->loaded.document->getRocket(), 0, reimport.tree);
    return reimport;
}

/// The line @p index of @p lines, or "(none)" beyond its last.
[[nodiscard]] std::string lineAt(const std::vector<std::string>& lines, std::size_t index)
{
    return index < lines.size() ? lines[index] : "(none)";
}

/// How the tree @p actual is not @p expected, line by line: "line <n>: <actual> where <expected>
/// is expected", with "(none)" for a line one of them lacks.
[[nodiscard]] std::vector<std::string> treeDifferences(const std::vector<std::string>& actual,
                                                       const std::vector<std::string>& expected)
{
    std::vector<std::string> differences;
    for (std::size_t i = 0; i < std::max(actual.size(), expected.size()); ++i)
    {
        const std::string actualLine   = lineAt(actual, i);
        const std::string expectedLine = lineAt(expected, i);
        if (actualLine != expectedLine)
        {
            differences.push_back(
                std::format("line {}: {} where {} is expected", i + 1, actualLine, expectedLine));
        }
    }
    return differences;
}

/// The differences of QtRocket's reading of the export of the design @p input from OpenRocket's
/// that the import causes, pinned as reimportDifferences() words them, each with its cause: none.
/// QtRocket's RockSim import reads every export of the goldens into the tree OpenRocket's reads
/// it into, without a warning, as OpenRocket's.
[[nodiscard]] std::vector<std::string> pinnedReimportDifferences(std::string_view /*input*/)
{
    return {};
}

/// How the reading @p actual of an export is not the reading @p expected: treeDifferences() of
/// the trees, then "warning: <text>" for each warning of @p actual that @p expected lacks.
[[nodiscard]] std::vector<std::string> reimportDifferences(const Reimport& actual,
                                                           const Reimport& expected)
{
    std::vector<std::string> differences = treeDifferences(actual.tree, expected.tree);
    for (const std::string& warning : actual.warnings)
    {
        if (std::ranges::find(expected.warnings, warning) == expected.warnings.end())
        {
            differences.push_back("warning: " + warning);
        }
    }
    return differences;
}

class RockSimExportGoldenReimport : public ::testing::TestWithParam<RockSimExportDesignCase>
{ };

// QtRocket's RockSim import reads a design's export.rkt into the tree OpenRocket's own import
// read it into (export.json's reimport: every component's depth, class and name, in pre-order),
// with OpenRocket's warnings, of which no design's export has one.
TEST_P(RockSimExportGoldenReimport, QtRocketReadsTheExportAsOpenRocketDoes)
{
    const std::string&                   input    = GetParam().input;
    const GoldenRockSimExportCase        golden   = rktCaseOrFail(input);
    const GoldenRockSimExportFile* const exported = golden.findExport("export.rkt");
    ASSERT_NE(exported, nullptr);
    const Reimport expected = openRocketsReimportOf(*exported);
    ASSERT_EQ(expected.error, "");
    ASSERT_GT(expected.tree.size(), 1U);
    const Reimport actual = qtRocketsReimportOf(exported->text);
    ASSERT_EQ(actual.error, "");
    EXPECT_EQ(reimportDifferences(actual, expected), pinnedReimportDifferences(input));
    EXPECT_EQ(expected.warnings, std::vector<std::string>{});
}

/// @p name without the number " #<n>" of a copy the export split off a cluster, a pod set or a
/// parallel stage.
[[nodiscard]] std::string nameWithoutTheCopysNumber(const std::string& name)
{
    const std::size_t numberSign = name.rfind(" #");
    if (numberSign == std::string::npos || numberSign + 2 == name.size() ||
        name.find_first_not_of("0123456789", numberSign + 2) != std::string::npos)
    {
        return name;
    }
    return name.substr(0, numberSign);
}

/// The places of the components of a design in the rocket's frame (every instance of each), by
/// their names.
using PlacesByName = std::map<std::string, std::vector<QtRocket::Coordinate>>;

/// Adds the places of @p component and of the components below it to @p places, by their names
/// without the numbers of copies.
void addPlaces(const QtRocket::RocketComponent& component, PlacesByName& places)
{
    std::vector<QtRocket::Coordinate>& ofTheName =
        places[nameWithoutTheCopysNumber(component.getName())];
    for (const QtRocket::Coordinate& place : component.getComponentLocations())
    {
        ofTheName.push_back(place);
    }
    for (const QtRocket::RocketComponent* const child : component.getChildren())
    {
        addPlaces(*child, places);
    }
}

/// The places of what the first three stages of @p rocket hold.
[[nodiscard]] PlacesByName placesOf(const QtRocket::Rocket& rocket)
{
    PlacesByName places;
    std::size_t  stageIndex = 0;
    for (const QtRocket::RocketComponent* const stage : rocket.getChildren())
    {
        if (stageIndex++ < 3)
        {
            for (const QtRocket::RocketComponent* const part : stage->getChildren())
            {
                addPlaces(*part, places);
            }
        }
    }
    return places;
}

/// The distance of @p place from the nearest of @p places, in mm; infinity when there is none.
[[nodiscard]] double distanceInMm(const QtRocket::Coordinate&              place,
                                  const std::vector<QtRocket::Coordinate>& places)
{
    double nearest = std::numeric_limits<double>::infinity();
    for (const QtRocket::Coordinate& candidate : places)
    {
        nearest = std::min(nearest, place.sub(candidate).length() * 1000);
    }
    return nearest;
}

/// How the places @p actual of the components of a design that came back differ from those of the
/// design, @p expected, by more than a thousandth of a millimetre: a line for each name, "<name>:
/// not in the file", "<name>: <n> places where <m> are expected" or "<name>: up to <d> mm off".
[[nodiscard]] std::vector<std::string> placeDifferences(const PlacesByName& actual,
                                                        const PlacesByName& expected)
{
    std::vector<std::string> differences;
    for (const auto& [name, places] : expected)
    {
        const auto found = actual.find(name);
        if (found == actual.end())
        {
            differences.push_back(name + ": not in the file");
            continue;
        }
        if (found->second.size() != places.size())
        {
            differences.push_back(std::format("{}: {} places where {} are expected", name,
                                              found->second.size(), places.size()));
            continue;
        }
        double farthest = 0.0;
        for (const QtRocket::Coordinate& place : places)
        {
            farthest = std::max(farthest, distanceInMm(place, found->second));
        }
        if (farthest > 0.001)
        {
            differences.push_back(std::format("{}: up to {:.2f} mm off", name, farthest));
        }
    }
    return differences;
}

/// The components of the design @p input that do not come back at their places, as
/// placeDifferences() words them, by their causes. The places the export writes are right.
/// - Not in the file, or fewer than the design has, each with a save warning: a rail button,
///   whatever is inside a mass component, a launch lug's second instance.
/// - Read by the import, as by OpenRocket's, from what the file holds: a launch lug as 2 mm wider
///   than its inside, so that its axis moves out; a canted fin set without its cant; the packed
///   size of a parachute (approximated) and of a shock cord (a hundredth of the cord), whose
///   fronts move when they are placed from the bottom.
[[nodiscard]] std::vector<std::string> pinnedPlaceDifferences(std::string_view input)
{
    if (input == "example-chute-release" || input == "example-dual-parachute-deployment" ||
        input == "example-parallel-booster-staging" ||
        input == "example-two-stage-high-power-rocket")
    {
        return {"Rail Button: not in the file"};
    }
    if (input == "example-arc-payload-rocket")
    {
        return {R"(Elliptical 12-Gore 12" Parachute: up to 4.13 mm off)"};
    }
    if (input == "example-pods-airframes-and-winglets" || input == "example-tube-fin-rocket")
    {
        return {"Launch Lug: up to 0.78 mm off"};
    }
    if (input == "example-simulation-extensions")
    {
        return {"CONTROL: up to 1.74 mm off", "Main fin set: up to 4.32 mm off"};
    }
    if (input == "example-simulation-scripting")
    {
        return {"Main fin set: up to 4.32 mm off"};
    }
    if (input == "synthetic-attachments")
    {
        return {
            "Boxed battery: not in the file",
            "Boxed parachute: not in the file",
            "Boxed tube: not in the file",
            "Lug: up to 0.70 mm off",
            "Nose parachute: up to 18.75 mm off",
            "Rail buttons: not in the file",
            "Shock cord of 1.25 m: up to 17.50 mm off",
            "Trapezoidal fins, tab & cant: up to 1.40 mm off",
            "Two lugs: 1 places where 2 are expected",
        };
    }
    return {};
}

// The parts of a design come back at their places: each component's instances, in the rocket's
// frame, after QtRocket's export and its import, but for those of the table.
TEST_P(RockSimExportGoldenReimport, ThePartsComeBackAtTheirPlaces)
{
    const std::string&                               input = GetParam().input;
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenRockSimExportDesign(rktCaseOrFail(input));
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const DesignExport exported = exportOf(*loaded->document);
    ASSERT_EQ(exported.error, "");
    const QtRocket::Result<QtRocket::Test::ImportedRockSim> imported =
        QtRocket::Test::importRockSimBytes(QtRocket::stringToBytes(exported.text));
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();
    EXPECT_EQ(placeDifferences(placesOf(imported->loaded.document->getRocket()),
                               placesOf(loaded->document->getRocket())),
              pinnedPlaceDifferences(input));
}

INSTANTIATE_TEST_SUITE_P(Designs, RockSimExportGoldenReimport,
                         ::testing::ValuesIn(QtRocket::Test::rockSimExportDesignCases()),
                         QtRocket::Test::rockSimExportDesignCaseTestName);

}  // namespace
