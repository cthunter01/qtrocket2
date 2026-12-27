// The round trips of the RockSim export (RockSimExportRoundTrip): each RockSim design file of
// tests/data/rkt, OpenRocket's ten test files and its own export apocdecals.rkt, is imported,
// exported, imported, exported, imported and exported again, every save through
// GeneralRocketSaver with the storage options the import left (the RockSim format) and every load
// through GeneralRocketLoader. What an import makes of QtRocket's own export is a design whose
// export is that export again: the second and the third are the same text, the three imports hold
// the same components kind by kind, and their stages the same overrides (OpenRocket bug 183: Java
// writes the computed CG as the stage's, which an import takes for an override, so that each of
// its round trips would turn a stage without an override into one with one). The first export
// differs from the second where the import does not read what RockSim's own file says as the
// export writes it; those lines are pinned file by file, each with its cause.
//
// OpenRocket's own round trips of these files (its unfixed export and its import, measured for
// the plan of Milestone 8) differ in two lines for BodyTubeChildrenTest, SubAssemblyTest and
// rocksimTestRocket3, the streamers' Len, which Java writes as the packed length and reads as the
// strip's, and turn the shock cords of TubeFins1 and TubeFins2 into mass components; with
// QtRocket's fixes of those two (bugs 217 and 212) neither happens here.
//
// What the first import loses shows in no line here, as all three designs lack it: a launch lug's
// outer diameter becomes its inner diameter and twice the default wall of 1 mm, whatever the
// file's <OD> is, because LaunchLug::setInnerRadius() keeps the wall and moves the outside, in
// OpenRocket as here (PodTest's lug of 15 by 10 mm is one of 12 by 10 mm).
//
// Also the port of RockSimDocumentDTOTest.testRoundTrip, which saves a file.

#include <array>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <format>
#include <map>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/rocksim/export/RockSimSaver.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Strings.h"
#include "TestTempDir.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenRockSim.h"
#include "goldens/GoldenRockSimExport.h"

namespace
{

using QtRocket::GeneralRocketSaver;
using QtRocket::OpenRocketDocument;
using QtRocket::Result;
using QtRocket::RocketComponent;
using QtRocket::StorageOptions;
using QtRocket::Test::ImportedRockSim;
using QtRocket::Test::TempDir;

/// A RockSim design file of tests/data/rkt, by its stem ("PodTest": PodTest.rkt, whose import
/// the goldens name rocksim-podtest).
struct RoundTripFile
{
    std::string_view stem;
};

// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const RoundTripFile& file, std::ostream* out)
{
    *out << file.stem;
}

/// The eleven files, in the order of the goldens' manifest.
constexpr std::array<RoundTripFile, 11> kFiles{{
    {.stem = "BodyTubeChildrenTest"},
    {.stem = "FinsOnTransitions"},
    {.stem = "PodFins"},
    {.stem = "PodTest"},
    {.stem = "SubAssemblyTest"},
    {.stem = "TubeFins1"},
    {.stem = "TubeFins2"},
    {.stem = "apocdecals"},
    {.stem = "rocksimTestRocket1"},
    {.stem = "rocksimTestRocket2"},
    {.stem = "rocksimTestRocket3"},
}};

/// A line in which the first export of a file differs from the second: how
/// rockSimTextDifferences() words it begins (the line, the element, and the two numbers where no
/// math library has a say in them), and why.
struct PinnedDifference
{
    std::string_view stem;
    std::string_view line;
    std::string_view cause;
};

/// The lines in which the export of a file's import differs from the export of that export's
/// import: five of rocksimTestRocket1, whose transition has a rear shoulder as wide as its rear
/// end, 53.34 mm. RockSim's file has RearDia before RearShoulderDia; the export writes
/// RearShoulderDia first (Java's order of TransitionDTO's fields), and the import clamps a
/// shoulder's radius to the radius the transition has when it reads the element
/// (Transition::setAftShoulderRadius()): still the automatic one, which without a next component
/// is the default 25 mm. So the second import's rear shoulder is 50 mm wide, and the transition's
/// mass and CG follow. OpenRocket's own round trip gives the same five lines: the import's rule,
/// which the export does not work around.
constexpr std::string_view kShoulderClamped =
    "the import clamps the rear shoulder to the transition's default rear radius, as the export "
    "writes RearShoulderDia before RearDia";
constexpr std::string_view kShoulderMass = "the mass and CG of the transition with that shoulder";
constexpr std::array<PinnedDifference, 5> kFirstExportDifferences{{
    {.stem = "rocksimTestRocket1", .line = "line 95 (<KnownMass>): ", .cause = kShoulderMass},
    {.stem = "rocksimTestRocket1", .line = "line 99 (<KnownCG>): ", .cause = kShoulderMass},
    {.stem = "rocksimTestRocket1", .line = "line 102 (<CalcMass>): ", .cause = kShoulderMass},
    {.stem = "rocksimTestRocket1", .line = "line 103 (<CalcCG>): ", .cause = kShoulderMass},
    {.stem  = "rocksimTestRocket1",
     .line  = "line 124 (<RearShoulderDia>): 53.34 where 50.0 is expected (number 1 of 1)",
     .cause = kShoulderClamped},
}};

/// How @p differences are not the lines kFirstExportDifferences pins for the file @p stem, one
/// by one in their order: each difference that does not begin as its pinned line, with that line
/// and its cause, and each pinned line without a difference.
[[nodiscard]] std::vector<std::string> unpinnedDifferences(
    const std::vector<std::string>& differences, std::string_view stem)
{
    std::vector<std::string> problems;
    std::size_t              next = 0;
    for (const PinnedDifference& pinned : kFirstExportDifferences)
    {
        if (pinned.stem != stem)
        {
            continue;
        }
        if (next >= differences.size())
        {
            problems.push_back(std::format(R"(no difference "{}")", pinned.line));
            continue;
        }
        if (!differences[next].starts_with(pinned.line))
        {
            problems.push_back(std::format(R"("{}" where "{}" is pinned ({}))", differences[next],
                                           pinned.line, pinned.cause));
        }
        ++next;
    }
    for (; next < differences.size(); ++next)
    {
        problems.push_back(differences[next]);
    }
    return problems;
}

/// The import of a step of a round trip, or the failure of the test and nothing.
[[nodiscard]] Result<ImportedRockSim> imported(Result<ImportedRockSim> import,
                                               std::string_view        step)
{
    if (!import)
    {
        ADD_FAILURE() << step << ": " << import.error().toString();
    }
    return import;
}

/// The golden input of the import of @p file, loaded as the goldens' harness imported it
/// (importRockSim(): GeneralRocketLoader on the file).
[[nodiscard]] Result<ImportedRockSim> importFile(const RoundTripFile& file)
{
    const Result<QtRocket::Test::GoldenInput> input =
        QtRocket::Test::goldenRockSimImport("rocksim-" + QtRocket::Strings::toLower(file.stem));
    if (!input)
    {
        ADD_FAILURE() << input.error().toString();
        return std::unexpected(input.error());
    }
    return imported(QtRocket::Test::importRockSim(*input), "the import of the file");
}

/// Saves @p document as @p name in @p directory through GeneralRocketSaver, with its default
/// storage options, which an import leaves in the RockSim format, and gives the file's text; a
/// failure of the test and an empty text when the save fails, has a warning, or the document's
/// options are of another format.
[[nodiscard]] std::string savedAsRockSim(OpenRocketDocument& document, const TempDir& directory,
                                         std::string_view name)
{
    EXPECT_EQ(document.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM)
        << name;
    const std::filesystem::path         file = directory.resolve(name);
    const QtRocket::InMemoryPreferences preferences;
    GeneralRocketSaver                  saver(preferences);
    const Result<void>                  saved = saver.save(file, document);
    if (!saved)
    {
        ADD_FAILURE() << name << ": " << saved.error().toString();
        return {};
    }
    for (const QtRocket::Warning& warning : saver.getWarnings())
    {
        ADD_FAILURE() << name << ": " << warning.toString();
    }
    const Result<std::string> text = QtRocket::readTextFile(file);
    if (!text)
    {
        ADD_FAILURE() << name << ": " << text.error().toString();
        return {};
    }
    return *text;
}

/// The number of components of each kind below @p component, added to @p counts by the kind's
/// Java class.
void countKinds(const RocketComponent& component, std::map<std::string, int>& counts)
{
    for (const RocketComponent* const child : component.getChildren())
    {
        ++counts[QtRocket::DocumentConfig::javaClassName(*child)];
        countKinds(*child, counts);
    }
}

/// The components of @p document's rocket kind by kind: "<Java class> <count>", sorted.
[[nodiscard]] std::vector<std::string> kindsOf(const OpenRocketDocument& document)
{
    std::map<std::string, int> counts;
    countKinds(document.getRocket(), counts);
    std::vector<std::string> lines;
    lines.reserve(counts.size());
    for (const auto& [kind, count] : counts)
    {
        lines.push_back(std::format("{} {}", kind, count));
    }
    return lines;
}

/// What overrides the stages of @p document's rocket, a line for each: "<name>: mass <kg>, cg
/// <m>, subcomponents <mass> <cg>", "none" for a mass or a CG that is not overridden.
[[nodiscard]] std::vector<std::string> stageOverridesOf(const OpenRocketDocument& document)
{
    std::vector<std::string> lines;
    for (const RocketComponent* const stage : document.getRocket().getChildren())
    {
        lines.push_back(std::format(
            "{}: mass {}, cg {}, subcomponents {} {}", stage->getName(),
            stage->isMassOverridden() ? std::format("{}", stage->getOverrideMass()) : "none",
            stage->isCGOverridden() ? std::format("{}", stage->getOverrideCGX()) : "none",
            stage->isSubcomponentsOverriddenMass(), stage->isSubcomponentsOverriddenCG()));
    }
    return lines;
}

/// The differences of the export @p actual from @p expected, every one of them
/// (rockSimTextDifferences() with the goldens' tolerances and no bound that an export reaches).
[[nodiscard]] std::vector<std::string> everyDifference(std::string_view actual,
                                                       std::string_view expected)
{
    constexpr std::size_t kNoBound = 1000000;
    return QtRocket::Test::rockSimTextDifferences(
        actual, expected, QtRocket::Test::kGoldenRockSimExportRelativeTolerance,
        QtRocket::Test::kGoldenRockSimExportAbsoluteFloor, kNoBound);
}

class RockSimExportRoundTrip : public ::testing::TestWithParam<RoundTripFile>
{ };

// Import, export, import, export, import, export: every step succeeds without a save warning;
// the three imports hold the same components kind by kind and their stages the same overrides;
// the second and the third export are the same text; and the first differs from the second in
// the pinned lines alone.
TEST_P(RockSimExportRoundTrip, AnExportIsReadBackIntoTheDesignItWasMadeFrom)
{
    const RoundTripFile&          file  = GetParam();
    const Result<ImportedRockSim> first = importFile(file);
    ASSERT_TRUE(first.has_value());
    ASSERT_GT(first->loaded.document->getRocket().getChildCount(), 0U);
    const TempDir     directory;
    const std::string export1 = savedAsRockSim(*first->loaded.document, directory, "export1.rkt");
    ASSERT_TRUE(export1.starts_with("<RockSimDocument>\n"));

    const Result<ImportedRockSim> second = imported(
        QtRocket::Test::importRockSimBytes(QtRocket::stringToBytes(export1)), "the second import");
    ASSERT_TRUE(second.has_value());
    const std::string export2 = savedAsRockSim(*second->loaded.document, directory, "export2.rkt");
    ASSERT_TRUE(export2.starts_with("<RockSimDocument>\n"));

    const Result<ImportedRockSim> third = imported(
        QtRocket::Test::importRockSimBytes(QtRocket::stringToBytes(export2)), "the third import");
    ASSERT_TRUE(third.has_value());
    const std::string export3 = savedAsRockSim(*third->loaded.document, directory, "export3.rkt");
    ASSERT_TRUE(export3.starts_with("<RockSimDocument>\n"));

    const std::vector<std::string> kinds = kindsOf(*first->loaded.document);
    EXPECT_GT(kinds.size(), 1U);
    EXPECT_EQ(kindsOf(*second->loaded.document), kinds);
    EXPECT_EQ(kindsOf(*third->loaded.document), kinds);

    const std::vector<std::string> overrides = stageOverridesOf(*first->loaded.document);
    EXPECT_EQ(stageOverridesOf(*second->loaded.document), overrides);
    EXPECT_EQ(stageOverridesOf(*third->loaded.document), overrides);

    EXPECT_EQ(everyDifference(export3, export2), std::vector<std::string>{});
    EXPECT_EQ(unpinnedDifferences(everyDifference(export1, export2), file.stem),
              std::vector<std::string>{});
}

/// The name of the test of a file: its stem.
[[nodiscard]] std::string roundTripTestName(const ::testing::TestParamInfo<RoundTripFile>& file)
{
    return std::string{file.param.stem};
}

INSTANTIATE_TEST_SUITE_P(Files, RockSimExportRoundTrip, ::testing::ValuesIn(kFiles),
                         roundTripTestName);

// Port of RockSimDocumentDTOTest.testRoundTrip: rocksimTestRocket3.rkt is loaded, marshalled and
// written to a file. Java writes "rt.rkt" into the current directory with a FileWriter, deletes
// it and checks nothing (its comment says that the checks are still to be written); here the
// file is saved through GeneralRocketSaver into a directory of the test's, and it is there, holds
// the text RockSimSaver marshals and loads as a RockSim design of the same components.
TEST(RockSimExportRoundTripFile, TestRoundTrip)
{
    const Result<ImportedRockSim> ord = importFile({.stem = "rocksimTestRocket3"});
    ASSERT_TRUE(ord.has_value());

    QtRocket::WarningSet      warnings;
    const Result<std::string> result =
        QtRocket::RockSimSaver::marshalToRockSim(*ord->loaded.document, warnings);
    ASSERT_TRUE(result.has_value()) << result.error().toString();
    EXPECT_TRUE(warnings.empty());

    const TempDir               directory;
    const std::filesystem::path output = directory.resolve("rt.rkt");
    StorageOptions              options;
    options.setFileType(StorageOptions::FileType::ROCKSIM);
    const QtRocket::InMemoryPreferences preferences;
    GeneralRocketSaver                  saver(preferences);
    const Result<void>                  saved = saver.save(output, *ord->loaded.document, options);
    ASSERT_TRUE(saved.has_value()) << saved.error().toString();
    EXPECT_TRUE(saver.getWarnings().empty());
    EXPECT_TRUE(saver.getErrors().empty());

    ASSERT_TRUE(std::filesystem::is_regular_file(output));
    const Result<std::vector<std::byte>> written = QtRocket::readFile(output);
    ASSERT_TRUE(written.has_value()) << written.error().toString();
    EXPECT_TRUE(QtRocket::bytesToString(*written) == *result) << "the file is not the text";
    EXPECT_EQ(std::filesystem::file_size(output), result->size());

    const Result<ImportedRockSim> again =
        imported(QtRocket::Test::importRockSimBytes(*written), "the import of rt.rkt");
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(again->loaded.document->getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::ROCKSIM);
    EXPECT_EQ(again->loaded.document->getRocket().getName(),
              ord->loaded.document->getRocket().getName());
    EXPECT_EQ(kindsOf(*again->loaded.document), kindsOf(*ord->loaded.document));
}

}  // namespace
