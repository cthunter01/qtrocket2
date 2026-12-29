// RockSimImportGolden: QtRocket's import of the RockSim design files of tests/data/rkt
// (OpenRocket's ten RockSim test files and its old export test-writing/apocdecals.rkt) against
// OpenRocket's own import of them (tests/data/goldens/rocksim-<file>/, written by
// tools/openrocket-goldens: its README, "RockSim imports"; the manifest's "rocksim.inputs",
// GoldenRockSim.h). Each file is imported through GeneralRocketLoader, as File > Open and File >
// Import read it, in the environment the harness imported it in (DesignFileEnvironment:
// OpenRocket's test preferences and its materials; an import looks up no motor and no component
// preset), and compared in the harness's order:
// - resave/rocket.ork: QtRocket's save of the imported design without simulation data, the first
//   thing done to the design (a save stores the automatic dimensions its getters compute), against
//   OpenRocket's re-save, line by line (compareOrkTexts() of GoldenResaves.h: the creator
//   attribute set aside, nothing else). A RockSim file stores no id: both loaders draw every
//   component's, and the drawn ids are numbered by their first occurrence on both sides
//   (withDrawnIdsNumbered()). Every line has to be OpenRocket's: the components with their
//   materials, finishes, colours and appearances, the overrides of the stages and the document
//   materials.
// - load.json: the warnings of the import, every text exactly and in order (those that name a Java
//   class, as OpenRocket's do, and the two of a pod: kept as OpenRocket's, the user's decision
//   U-M8-3), the document's file type ROCKSIM, the rocket's name, its stages by stage number, the
//   active stages of its selected configuration, and no simulation.
// - geometry.json, mass.json and aero.json: the design, its automatic dimensions settled, against
//   OpenRocket's settled design, by compareLoadedDesign() of GoldenDesign.h, everything the files
//   hold (geometry, mass and aerodynamics relative 1e-9, positions absolute 1e-9 m; the plan's
//   O-M8-4), the warnings of the import again with their classes and priorities. The component
//   ids, drawn on both sides, are taken over from QtRocket's design by path before the comparison,
//   which so holds the order and the paths of the tree and nothing more of an id. For the same
//   reason the warnings of the aerodynamic calculator (the geometry warnings of a configuration
//   and the warnings of a point of aero.json) are compared in any order
//   (AeroWarningOrder::ANY): OpenRocket's calculator meets the components in the order of the
//   hash codes of their ids, which the harness drew (QtRocket's in the order of the tree), and at
//   every point of "apocdecals.rkt", whose twelve fin sets on one tube give five warnings (six
//   above Mach 1), QtRocket's order is another than OpenRocket's.
// - The same file packed as a gzip stream (a .rkt.gz), imported from memory, is the same design:
//   its save is the save of the file, every line (the drawn ids numbered).
// The figure.json of each import is compared by figure_golden_tests.cpp
// (FigureGoldenRockSimImports).
//
// The goldens hold OpenRocket's own results, but for one of the OpenRocket bugs QtRocket fixes in
// the import, which the harness fixes in its own (a tool fix, "rocksim.toolFixes" of the manifest;
// as the optimizer family fixes bug 167): the size of a launch lug, OpenRocket bug 221, which
// changes PodTest, SubAssemblyTest and rocksimTestRocket3 (the two lugs of apocdecals.rkt have the
// wall of a new lug, 1 mm, and come out right in OpenRocket too). So there is no expected
// difference: none of these files meets another of those bugs (173-179: a fin set's unknown shape
// code, a fin set without a location mode or a finish code, a custom fin set without a point that
// can be read, a colour with fewer than three numbers or a channel outside 0 to 255, a texture that
// names an image file, a parachute or streamer without area whose density is 0; 204-207: a position
// that is no number, a removed pod its parent cannot hold, a negative parachute diameter or shroud
// line mass; 261 and 264: a lug whose angle, or whose angle less its pod's, passes half a turn;
// 262: a transition's shoulder read before its end and wider than the end was then). Their fin sets
// have the shape codes 0, 1 and 2, each its location mode and finish code and every custom fin set
// its points; every colour is a name or three numbers of 0 to 255; all 147 textures name no file
// ("file=()"); every parachute and streamer has an area and a positive diameter; no pod is marked
// as removed; every lug's angle is within half a turn, 3.14 at most, and the one lug on a pod is
// 0.19 rad from its pod's; and a transition's ends come before its shoulders, but in
// apocdecals.rkt, whose fore shoulder, 49.53 mm in radius, is narrower than the tube before it,
// 50 mm, to which it would be clamped.

#include <cstddef>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GzipStream.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/MessagePriority.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenDesign.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenMismatches.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GoldenRockSim.h"
#include "goldens/GoldenWarnings.h"

namespace
{

using QtRocket::ErrorSet;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketSaver;
using QtRocket::Preferences;
using QtRocket::Result;
using QtRocket::Rocket;
using QtRocket::RocketComponent;
using QtRocket::StorageOptions;
using QtRocket::Warning;
using QtRocket::WarningSet;
using QtRocket::Test::DesignComparison;
using QtRocket::Test::DesignCounts;
using QtRocket::Test::DesignGoldens;
using QtRocket::Test::GoldenInput;
using QtRocket::Test::ImportedRockSim;

/// QtRocket's save of @p document without simulation data, with @p preferences, as the harness
/// re-saved the import; the warnings of the save go to @p warnings. The text, or the Error's text.
[[nodiscard]] std::string savedWithoutData(OpenRocketDocument& document,
                                           const Preferences& preferences, WarningSet& warnings)
{
    StorageOptions options;
    options.setSaveSimulationData(false);
    ErrorSet                  errors;
    const Result<std::string> saved =
        OpenRocketSaver::save(document, options, preferences, warnings, errors);
    return saved ? *saved : "ERROR " + saved.error().toString();
}

/// The text of the RockSim design file of @p input, which spells out no id: every id of a save of
/// its import is a drawn one (withDrawnIdsNumbered()).
[[nodiscard]] std::string rockSimText(const GoldenInput& input)
{
    const Result<std::string> text = QtRocket::readTextFile(QtRocket::Test::rockSimFileOf(input));
    return text ? *text : std::string{};
}

/// @p save, a save of an import of @p input, with its creator set aside and its drawn ids
/// numbered.
[[nodiscard]] std::string comparable(const GoldenInput& input, std::string_view save)
{
    return QtRocket::Test::withDrawnIdsNumbered(QtRocket::Test::withoutCreator(save),
                                                rockSimText(input));
}

/// What differs between @p saved, QtRocket's save of its import of @p input, and OpenRocket's
/// re-save of its own import: the differing lines (compareOrkTexts()); empty when none does.
[[nodiscard]] std::string resaveDifferences(const GoldenInput& input, std::string_view saved)
{
    const Result<std::string> resave =
        QtRocket::readTextFile(QtRocket::Test::goldensDir() / input.resave);
    if (!resave || saved.empty())
    {
        return std::format("{}: nothing to compare\n", input.name);
    }
    const QtRocket::Test::OrkTextComparison comparison =
        QtRocket::Test::compareOrkTexts(comparable(input, saved), comparable(input, *resave));
    if (comparison.differing == 0 && comparison.byValue == 0)
    {
        return "";
    }
    return std::format("{}: {} of {} lines differ, {} by value only\n{}", input.name,
                       comparison.differing, comparison.lines, comparison.byValue,
                       comparison.differences);
}

/// What differs between @p saved, QtRocket's save of its import of the file of @p input, and the
/// save of the import of the same file packed as a gzip stream, from memory; empty when nothing.
[[nodiscard]] std::string gzipImportDifferences(const GoldenInput& input, std::string_view saved)
{
    const Result<std::vector<std::byte>> bytes =
        QtRocket::readFile(QtRocket::Test::rockSimFileOf(input));
    Result<std::vector<std::byte>> packed =
        bytes ? QtRocket::gzipDeflate(*bytes) : Result<std::vector<std::byte>>{};
    if (!bytes || !packed)
    {
        return std::format("{}: the file could not be packed\n", input.name);
    }
    Result<ImportedRockSim> imported = QtRocket::Test::importRockSimBytes(std::move(*packed));
    if (!imported)
    {
        return std::format("{}: {}\n", input.name, imported.error().toString());
    }
    WarningSet        warnings;
    const std::string again = savedWithoutData(*imported->loaded.document,
                                               imported->environment->preferences(), warnings);
    return QtRocket::Test::placedLineChanges(comparable(input, saved), comparable(input, again));
}

/// The ids of the components of @p rocket by their golden paths (goldenPathOf()).
[[nodiscard]] std::map<std::string, std::string> idsByPath(const Rocket& rocket)
{
    std::map<std::string, std::string> ids;
    for (const RocketComponent& component : rocket.subtree())
    {
        ids.emplace(QtRocket::Test::goldenPathOf(component), component.getId().toString());
    }
    return ids;
}

/// Gives every component of the geometry document @p geometry that @p rocket has at its path the
/// id of @p rocket's component: the ids a RockSim import draws, which no two loads share. Returns
/// how many it gave.
int takeTheDrawnIds(nlohmann::json& geometry, const Rocket& rocket)
{
    const std::map<std::string, std::string> ids   = idsByPath(rocket);
    int                                      taken = 0;
    for (nlohmann::json& component : geometry.at("components"))
    {
        const auto id = ids.find(component.at("path").get<std::string>());
        if (id != ids.end())
        {
            component["id"] = id->second;
            ++taken;
        }
    }
    return taken;
}

/// What the comparison of an import's design with its design documents gave.
struct DesignCheck
{
    std::string      problem;  ///< why there is no comparison, else ""
    int              idsTaken{0};
    DesignCounts     golden;
    DesignComparison comparison;
};

/// Settles the design of @p imported, the import of @p input, and compares it with the design
/// documents of @p input, the drawn ids taken over (takeTheDrawnIds()).
[[nodiscard]] DesignCheck compareTheDesign(const GoldenInput& input, ImportedRockSim& imported)
{
    DesignCheck           check;
    Rocket&               rocket  = imported.loaded.document->getRocket();
    const Result<int>     settled = QtRocket::settleAutomaticDimensions(rocket);
    Result<DesignGoldens> goldens = QtRocket::Test::loadDesignGoldens(input.name);
    if (!settled || !goldens)
    {
        check.problem = std::format("{}: not settled, or no design documents", input.name);
        return check;
    }
    check.golden     = QtRocket::Test::goldenCounts(*goldens);
    check.idsTaken   = takeTheDrawnIds(goldens->geometry, rocket);
    check.comparison = QtRocket::Test::compareLoadedDesign(
        rocket, imported.loaded.warnings, *goldens, imported.environment->preferences(),
        QtRocket::Test::AeroWarningOrder::ANY);
    return check;
}

class RockSimImportGolden : public ::testing::TestWithParam<std::string>
{ };

// The file imported as OpenRocket imports it: its save, what load.json holds, the settled design
// and the same file as a gzip stream (see the top of this file).
TEST_P(RockSimImportGolden, IsOpenRocketsImport)
{
    const Result<GoldenInput> input = QtRocket::Test::goldenRockSimImport(GetParam());
    ASSERT_TRUE(input.has_value()) << input.error().toString();
    Result<ImportedRockSim> imported = QtRocket::Test::importRockSim(*input);
    ASSERT_TRUE(imported.has_value()) << imported.error().toString();

    WarningSet        saveWarnings;
    const std::string saved = savedWithoutData(*imported->loaded.document,
                                               imported->environment->preferences(), saveWarnings);
    EXPECT_EQ(saveWarnings.size(), 0U);
    EXPECT_EQ(resaveDifferences(*input, saved), "");

    const Result<QtRocket::Test::GoldenRockSimLoad> load =
        QtRocket::Test::loadGoldenRockSimLoad(*input);
    ASSERT_TRUE(load.has_value()) << load.error().toString();
    EXPECT_EQ(toText(QtRocket::Test::rockSimLoadOf(imported->loaded)), toText(*load));

    const DesignCheck design = compareTheDesign(*input, *imported);
    EXPECT_EQ(design.problem, "");
    EXPECT_EQ(design.comparison.report, "");
    EXPECT_EQ(design.comparison.compared, design.golden);
    EXPECT_EQ(design.idsTaken, design.golden.components);
    EXPECT_GT(design.golden.components, 1);

    EXPECT_EQ(gzipImportDifferences(*input, saved), "");
}

INSTANTIATE_TEST_SUITE_P(Files, RockSimImportGolden,
                         ::testing::ValuesIn(QtRocket::Test::rockSimImportNames()),
                         QtRocket::Test::rockSimImportTestName);

/// The golden form of @p warning, a warning without sources (Values.warning() of the harness).
[[nodiscard]] nlohmann::json goldenFormOf(const Warning& warning)
{
    return nlohmann::json{{"type", std::string{warning.typeName()}},
                          {"priority", std::string{QtRocket::exportLabel(warning.priority())}},
                          {"description", warning.messageDescription()},
                          {"text", warning.toString()},
                          {"sources", nlohmann::json::array()}};
}

/// The report of compareWarningsInAnyOrder() (or, @p ordered, of compareWarnings()) of @p actual
/// against @p expected, and how many golden warnings it compared.
[[nodiscard]] std::pair<std::string, int> warningsReport(const nlohmann::json& expected,
                                                         const WarningSet&     actual,
                                                         bool                  ordered = false)
{
    const Rocket                     rocket;
    QtRocket::Test::GoldenMismatches m("point");
    const int                        compared =
        ordered ? QtRocket::Test::compareWarnings(m, "w", expected, actual, rocket)
                : QtRocket::Test::compareWarningsInAnyOrder(m, "w", expected, actual, rocket);
    return {m.report(), compared};
}

// The comparison AeroWarningOrder::ANY makes for the RockSim imports: the same warnings in
// another order match (in order they do not); a warning compared with another text, and one the
// golden list does not have, are reported.
TEST(RockSimImportGoldenComparison, TheWarningsOfTheCalculatorCompareInAnyOrder)
{
    WarningSet actual;
    actual.add(Warning::kParallelFins);
    actual.add(Warning::kJaggedEdgedFin);
    actual.add(Warning::kSupersonic);
    nlohmann::json expected = nlohmann::json::array();
    for (const Warning& warning : actual)
    {
        expected.insert(expected.begin(), goldenFormOf(warning));
    }
    EXPECT_EQ(warningsReport(expected, actual), (std::pair<std::string, int>{"", 3}));
    EXPECT_NE(warningsReport(expected, actual, true).first, "");

    nlohmann::json other   = expected;
    other[0]["text"]       = "Another text";
    const std::string text = warningsReport(other, actual).first;
    EXPECT_NE(text.find("text: expected \"Another text\""), std::string::npos) << text;

    actual.add(Warning::kThickFin);
    const std::string extra = warningsReport(expected, actual).first;
    EXPECT_NE(extra.find("w: number: expected 3, got 4"), std::string::npos) << extra;
    EXPECT_NE(extra.find("not in the golden file"), std::string::npos) << extra;
}

}  // namespace
