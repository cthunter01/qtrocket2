// The SVG export goldens (tests/data/goldens/interchange/svg-export, tools/openrocket-interchange's
// family svg-export; GoldenSvgExport.h): QtRocket's SvgRocketPartsExporter against OpenRocket's
// own SVG parts export with QtRocket's fixes of OpenRocket bugs 187, 188 and 189 (the tool fixes).
// OpenRocket has no JUnit test of SVGRocketPartsExporter; its exporters' tests are ported in
// tests/core/file/svg/.

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/Uuid.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenSvgExport.h"

namespace
{

using QtRocket::Test::GoldenExample;
using QtRocket::Test::GoldenSvgExportCase;
using QtRocket::Test::GoldenSvgExportManifest;
using QtRocket::Test::GoldenSvgInputKind;
using QtRocket::Test::GoldenSvgOfferedComponent;
using QtRocket::Test::GoldenSvgSheet;
using QtRocket::Test::GoldenSvgToolFix;

/// The synthetic designs of the family, in the manifest's order.
constexpr std::array<std::string_view, 2> kSyntheticDesigns{"synthetic-profiles",
                                                            "synthetic-fins-and-rings"};

/// kSyntheticDesigns as strings.
[[nodiscard]] std::vector<std::string> syntheticInputNames()
{
    return {kSyntheticDesigns.begin(), kSyntheticDesigns.end()};
}

/// The manifest, or an empty one after reporting why it cannot be read.
[[nodiscard]] const GoldenSvgExportManifest& svgManifestOrFail()
{
    static const GoldenSvgExportManifest             kEmpty;
    const QtRocket::Result<GoldenSvgExportManifest>& manifest =
        QtRocket::Test::goldenSvgExportManifest();
    if (!manifest)
    {
        ADD_FAILURE() << manifest.error().toString();
        return kEmpty;
    }
    return *manifest;
}

/// The table of @p input, or an empty one after reporting why it cannot be read.
[[nodiscard]] GoldenSvgExportCase svgCaseOrFail(std::string_view input)
{
    QtRocket::Result<GoldenSvgExportCase> golden = QtRocket::Test::loadGoldenSvgExportCase(input);
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    return std::move(*golden);
}

/// The options of the option set @p name, or the dialog's defaults after reporting that there is
/// none.
[[nodiscard]] QtRocket::SvgExportOptions svgOptionsOrFail(const GoldenSvgExportManifest& manifest,
                                                          std::string_view               name)
{
    if (const QtRocket::Test::GoldenSvgOptionSet* const set = manifest.findOptions(name))
    {
        return set->options;
    }
    ADD_FAILURE() << "no option set " << name;
    const QtRocket::InMemoryPreferences preferences;
    return QtRocket::SvgExportOptions{
        preferences.getSvgStrokeColor(),   preferences.getSvgStrokeWidth(),
        preferences.isSvgDrawCrosshair(),  preferences.getSvgCrosshairColor(),
        preferences.getSvgCrosshairSize(), preferences.isSvgShowLabels(),
        preferences.getSvgLabelColor(),    preferences.getSvgPartSpacing()};
}

// ============================================================================== comparing

/// How the components @p offered of @p rocket differ from the golden ones: their golden paths,
/// Java classes and names, in order.
[[nodiscard]] std::vector<std::string> offeredDifferences(
    const QtRocket::Rocket& rocket, const std::vector<QtRocket::Uuid>& offered,
    const std::vector<GoldenSvgOfferedComponent>& golden)
{
    std::vector<std::string> differences;
    if (offered.size() != golden.size())
    {
        differences.push_back(
            std::format("{} components offered, expected {}", offered.size(), golden.size()));
    }
    for (std::size_t i = 0; i < std::min(offered.size(), golden.size()); ++i)
    {
        const QtRocket::RocketComponent* const component = rocket.findComponent(offered[i]);
        if (component == nullptr)
        {
            differences.push_back(std::format("offered component {} is not in the rocket", i));
            continue;
        }
        const std::string path      = QtRocket::Test::goldenPathOf(*component);
        const std::string javaClass = QtRocket::DocumentConfig::javaClassName(*component);
        if (path != golden[i].path || javaClass != golden[i].javaClass ||
            component->getName() != golden[i].name)
        {
            differences.push_back(std::format(
                "offered component {}: {} {} '{}', expected {} {} '{}'", i, path, javaClass,
                component->getName(), golden[i].path, golden[i].javaClass, golden[i].name));
        }
    }
    return differences;
}

/// How QtRocket's sheet of the components @p offered of @p rocket with @p options differs from
/// @p golden: nothing when they are the same bytes; else what differs beyond one unit of the last
/// decimal, or that only the last decimals differ (a rounding tie that another libm breaks the
/// other way, which the examples' sheets are not expected to have: only "Clustered motors"'
/// elliptical fins and "Tube fin rocket"'s automatic tube-fin radius come from libm, and on Linux
/// their numbers are far from a tie; see GoldenSvgExport.h).
[[nodiscard]] std::vector<std::string> exampleSheetDifferences(
    const QtRocket::Rocket& rocket, const std::vector<QtRocket::Uuid>& offered,
    const QtRocket::SvgExportOptions& options, const GoldenSvgSheet& golden)
{
    const QtRocket::Result<std::string> text =
        QtRocket::SvgRocketPartsExporter::exportText(rocket, offered, options);
    if (!text)
    {
        return {golden.file + ": " + text.error().toString()};
    }
    if (*text == golden.text)
    {
        return {};
    }
    std::vector<std::string> differences = QtRocket::Test::svgSheetDifferences(
        *text, golden.text, QtRocket::Test::kGoldenSvgSyntheticTolerance);
    if (differences.empty())
    {
        differences.emplace_back("only numbers differ, each by one unit of its last decimal");
    }
    differences.insert(differences.begin(), golden.file + " is not OpenRocket's:");
    return differences;
}

/// How QtRocket's export of each offered component of @p rocket alone with @p options differs
/// from the golden ones (their digests, or no part).
[[nodiscard]] std::vector<std::string> singleExportDifferences(
    const QtRocket::Rocket& rocket, const std::vector<QtRocket::Uuid>& offered,
    const QtRocket::SvgExportOptions& options, const std::vector<GoldenSvgOfferedComponent>& golden)
{
    std::vector<std::string> differences;
    for (std::size_t i = 0; i < std::min(offered.size(), golden.size()); ++i)
    {
        const std::vector<QtRocket::Uuid>   selection{offered[i]};
        const QtRocket::Result<std::string> text =
            QtRocket::SvgRocketPartsExporter::exportText(rocket, selection, options);
        const std::string what = std::format("alone/{} ({})", i, golden[i].name);
        const std::optional<QtRocket::Test::GoldenSvgDigest>& alone = golden[i].alone;
        if (!alone.has_value())
        {
            if (text || text.error().code != QtRocket::ErrorCode::NOT_FOUND)
            {
                differences.push_back(what + ": exported, expected no part");
            }
            continue;
        }
        if (!text)
        {
            differences.push_back(what + ": " + text.error().toString());
            continue;
        }
        const QtRocket::Test::GoldenSvgDigest digest = QtRocket::Test::svgDigestOf(*text);
        if (digest != *alone)
        {
            differences.push_back(std::format("{}: {} bytes {}, expected {} bytes {}", what,
                                              digest.size, digest.sha256, alone->size,
                                              alone->sha256));
        }
    }
    return differences;
}

/// How QtRocket's sheet of a synthetic design differs from @p golden beyond the tolerance.
[[nodiscard]] std::vector<std::string> syntheticSheetDifferences(
    const QtRocket::Rocket& rocket, const std::vector<QtRocket::Uuid>& offered,
    const QtRocket::SvgExportOptions& options, const GoldenSvgSheet& golden)
{
    const QtRocket::Result<std::string> text =
        QtRocket::SvgRocketPartsExporter::exportText(rocket, offered, options);
    if (!text)
    {
        return {golden.file + ": " + text.error().toString()};
    }
    std::vector<std::string> differences = QtRocket::Test::svgSheetDifferences(
        *text, golden.text, QtRocket::Test::kGoldenSvgSyntheticTolerance);
    if (!differences.empty())
    {
        differences.insert(differences.begin(), golden.file + " is not OpenRocket's:");
    }
    return differences;
}

/// Checks every sheet of @p golden against QtRocket's export of @p rocket (bytes for an example,
/// structure and tolerance for a synthetic design).
void expectTheSheets(const QtRocket::Rocket& rocket, const std::vector<QtRocket::Uuid>& offered,
                     const GoldenSvgExportCase& golden)
{
    const GoldenSvgExportManifest& manifest = svgManifestOrFail();
    for (const GoldenSvgSheet& sheet : golden.sheets)
    {
        const QtRocket::SvgExportOptions options = svgOptionsOrFail(manifest, sheet.options);
        EXPECT_EQ(golden.kind == GoldenSvgInputKind::EXAMPLE
                      ? exampleSheetDifferences(rocket, offered, options, sheet)
                      : syntheticSheetDifferences(rocket, offered, options, sheet),
                  std::vector<std::string>{});
    }
}

// ============================================================================== the tables

TEST(SvgExportGoldenTables, TheManifestIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenSvgExportManifest& manifest = svgManifestOrFail();
    EXPECT_EQ(manifest.schemaVersion, QtRocket::Test::kGoldenSvgExportSchemaVersion);
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    EXPECT_EQ(manifest.openrocketCommit, goldens->openrocketCommit);
    EXPECT_EQ(manifest.openrocketVersion, goldens->openrocketVersion);
    EXPECT_FALSE(manifest.dirty);
}

/// The names of the manifest's inputs of @p kind, in its order.
[[nodiscard]] std::vector<std::string> svgInputNames(const GoldenSvgExportManifest& manifest,
                                                     GoldenSvgInputKind             kind)
{
    std::vector<std::string> names;
    for (const QtRocket::Test::GoldenSvgInputEntry& input : manifest.inputs)
    {
        if (input.kind == kind)
        {
            names.push_back(input.name);
        }
    }
    return names;
}

/// The golden inputs of the sixteen examples, in the goldens' order.
[[nodiscard]] std::vector<std::string> exampleInputNames()
{
    std::vector<std::string> names;
    for (const GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        names.push_back(example.name);
    }
    return names;
}

// The inputs are the sixteen examples, in the order of the goldens' manifest, then the synthetic
// designs; examples first in the list too.
TEST(SvgExportGoldenTables, TheInputsAreTheExamplesAndTheSyntheticDesigns)
{
    const GoldenSvgExportManifest& manifest = svgManifestOrFail();
    EXPECT_EQ(svgInputNames(manifest, GoldenSvgInputKind::EXAMPLE), exampleInputNames());
    EXPECT_EQ(svgInputNames(manifest, GoldenSvgInputKind::SYNTHETIC), syntheticInputNames());
    EXPECT_EQ(manifest.inputs.size(), exampleInputNames().size() + kSyntheticDesigns.size());
}

/// How the table of @p input is not what its kind calls for: its name, kind and schema, the
/// sheets of its kind with the texts their digests record, the singles of an example.
[[nodiscard]] std::vector<std::string> tableProblems(
    const QtRocket::Test::GoldenSvgInputEntry& input)
{
    const GoldenSvgExportCase golden = svgCaseOrFail(input.name);
    std::vector<std::string>  problems;
    if (golden.input != input.name || golden.kind != input.kind ||
        golden.schemaVersion != QtRocket::Test::kGoldenSvgExportSchemaVersion)
    {
        problems.push_back(input.name + ": another input, kind or schema version");
    }
    const bool                     example = input.kind == GoldenSvgInputKind::EXAMPLE;
    const std::vector<std::string> sheets =
        example ? std::vector<std::string>{"dialog", "crosshair"}
                : std::vector<std::string>{"dialog", "crosshair", "unlabelled"};
    std::vector<std::string> recorded;
    for (const GoldenSvgSheet& sheet : golden.sheets)
    {
        recorded.push_back(sheet.options);
        if (sheet.file != sheet.options + ".svg" ||
            QtRocket::Test::svgDigestOf(sheet.text) != sheet.digest)
        {
            problems.push_back(input.name + "/" + sheet.file + ": not the text its digest records");
        }
    }
    if (recorded != sheets || golden.singles.has_value() != example ||
        (example && golden.singles != "dialog") || golden.offered.empty())
    {
        problems.push_back(input.name + ": other sheets, singles or no offered component");
    }
    return problems;
}

// Every table holds the sheets of its kind (an example's with the dialog's and the crosshair
// options, a synthetic design's with the three option sets) whose texts are the files the digests
// record, an example's single exports with the dialog's options, and the offered components.
TEST(SvgExportGoldenTables, EveryTableHoldsTheSheetsOfItsKind)
{
    for (const QtRocket::Test::GoldenSvgInputEntry& input : svgManifestOrFail().inputs)
    {
        EXPECT_EQ(tableProblems(input), std::vector<std::string>{});
    }
}

// The dialog's option set is what the SVG Export Options dialog takes from the preferences'
// defaults (the eight SVG preferences of a store without them, the values QtRocket's GUI shows);
// the other two change every option.
TEST(SvgExportGoldenTables, TheDialogsOptionsAreThePreferencesDefaults)
{
    const GoldenSvgExportManifest&      manifest = svgManifestOrFail();
    const QtRocket::InMemoryPreferences preferences;
    const QtRocket::SvgExportOptions    defaults{
        preferences.getSvgStrokeColor(),   preferences.getSvgStrokeWidth(),
        preferences.isSvgDrawCrosshair(),  preferences.getSvgCrosshairColor(),
        preferences.getSvgCrosshairSize(), preferences.isSvgShowLabels(),
        preferences.getSvgLabelColor(),    preferences.getSvgPartSpacing()};
    EXPECT_EQ(svgOptionsOrFail(manifest, "dialog"), defaults);

    const QtRocket::SvgExportOptions crosshair = svgOptionsOrFail(manifest, "crosshair");
    EXPECT_TRUE(crosshair.isDrawCrosshair());
    EXPECT_EQ(crosshair.getPartSpacingM(), 0.0);
    const QtRocket::SvgExportOptions unlabelled = svgOptionsOrFail(manifest, "unlabelled");
    EXPECT_FALSE(unlabelled.isShowLabels());
    EXPECT_GT(unlabelled.getPartSpacingM(), defaults.getPartSpacingM());
    EXPECT_EQ(manifest.options.size(), 3U);
}

/// Whether the tool fix of @p bug changes @p export.
[[nodiscard]] bool fixChanges(const GoldenSvgExportManifest& manifest, int bug,
                              std::string_view exported)
{
    const GoldenSvgToolFix* const fix = manifest.findToolFix(bug);
    return fix != nullptr && std::ranges::find(fix->changes, exported) != fix->changes.end();
}

/// The bugs of the tool fixes, in the manifest's order.
[[nodiscard]] std::vector<int> toolFixBugs(const GoldenSvgExportManifest& manifest)
{
    std::vector<int> bugs;
    bugs.reserve(manifest.toolFixes.size());
    for (const GoldenSvgToolFix& fix : manifest.toolFixes)
    {
        bugs.push_back(fix.bug);
    }
    return bugs;
}

/// The examples whose sheet with the dialog's options (a part spacing of 10 mm) the fix of bug
/// 189 does not change, or whose sheet with the crosshair options (no part spacing) it changes.
[[nodiscard]] std::vector<std::string> examplesWhereTheSpacingFixIsNotAsExpected(
    const GoldenSvgExportManifest& manifest)
{
    std::vector<std::string> examples;
    for (const std::string& example : exampleInputNames())
    {
        if (!fixChanges(manifest, 189, example + "/dialog.svg") ||
            fixChanges(manifest, 189, example + "/crosshair.svg"))
        {
            examples.push_back(example);
        }
    }
    return examples;
}

/// The exports the tool fix of @p bug changes.
[[nodiscard]] std::vector<std::string> fixChangesOf(const GoldenSvgExportManifest& manifest,
                                                    int                            bug)
{
    const GoldenSvgToolFix* const fix = manifest.findToolFix(bug);
    return fix == nullptr ? std::vector<std::string>{} : fix->changes;
}

// The tool fixes are QtRocket's fixes of OpenRocket bugs 187 to 189 (bug 190, the stroke width's
// micrometre, changes no file: the options are in mm; UnitGroupTests pins it), each changing what
// it is about: a fin tab beyond its fin only in the synthetic fins (no example has one); a fore
// shoulder in "Pods--airframes and winglets" and the synthetic profiles; the part spacing in every
// example's sheet with the dialog's spacing and in none without spacing.
TEST(SvgExportGoldenTables, TheToolFixesAreQtRocketsFixesOfBugs187To189)
{
    const GoldenSvgExportManifest& manifest = svgManifestOrFail();
    EXPECT_EQ(toolFixBugs(manifest), (std::vector<int>{187, 188, 189}));

    EXPECT_EQ(fixChangesOf(manifest, 187),
              (std::vector<std::string>{"synthetic-fins-and-rings/dialog.svg",
                                        "synthetic-fins-and-rings/crosshair.svg",
                                        "synthetic-fins-and-rings/unlabelled.svg"}));
    EXPECT_TRUE(fixChanges(manifest, 188, "example-pods-airframes-and-winglets/dialog.svg"));
    EXPECT_TRUE(fixChanges(manifest, 188, "synthetic-profiles/dialog.svg"));
    EXPECT_EQ(examplesWhereTheSpacingFixIsNotAsExpected(manifest), std::vector<std::string>{});
}

// ============================================================================== the exports

class SvgExportGolden : public ::testing::TestWithParam<GoldenExample>
{ };

// Each example, settled, exported as OpenRocket's SVG Export Options dialog exports it with
// QtRocket's fixes: the components it offers (the rocket first, in tree order), Select All with the
// dialog's options and with the other options byte for byte, and each offered component alone by
// its digest.
TEST_P(SvgExportGolden, ExportsAsOpenRocketWithTheToolFixes)
{
    const GoldenSvgExportCase golden = svgCaseOrFail(GetParam().name);
    ASSERT_TRUE(golden.singles.has_value());
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenSvgExportDesign(golden);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    const QtRocket::Rocket& rocket = loaded->document->getRocket();

    const std::vector<QtRocket::Uuid> offered =
        QtRocket::SvgRocketPartsExporter::collectExportableComponents(rocket);
    EXPECT_EQ(offeredDifferences(rocket, offered, golden.offered), std::vector<std::string>{});
    expectTheSheets(rocket, offered, golden);
    const std::string singles = golden.singles.value_or(std::string{});
    EXPECT_EQ(singleExportDifferences(
                  rocket, offered, svgOptionsOrFail(svgManifestOrFail(), singles), golden.offered),
              std::vector<std::string>{});
}

INSTANTIATE_TEST_SUITE_P(Examples, SvgExportGolden,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

/// A synthetic design of the family, by its input name.
struct SyntheticSvgDesign
{
    std::string input;
};

/// What GoogleTest prints for the design of a test that failed: its input's name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const SyntheticSvgDesign& design, std::ostream* out)
{
    *out << design.input;
}

[[nodiscard]] std::vector<SyntheticSvgDesign> syntheticSvgDesigns()
{
    std::vector<SyntheticSvgDesign> designs;
    designs.reserve(kSyntheticDesigns.size());
    for (const std::string_view input : kSyntheticDesigns)
    {
        designs.push_back({.input = std::string{input}});
    }
    return designs;
}

/// The test name of a synthetic design: its input's name without "synthetic-", '_' for '-'.
[[nodiscard]] std::string syntheticSvgDesignTestName(
    const ::testing::TestParamInfo<SyntheticSvgDesign>& parameter)
{
    std::string name = parameter.param.input.substr(std::string_view{"synthetic-"}.size());
    std::ranges::replace(name, '-', '_');
    return name;
}

class SvgExportGoldenSynthetic : public ::testing::TestWithParam<SyntheticSvgDesign>
{ };

// Each synthetic design, loaded from the .ork OpenRocket saved it to, without a warning, and
// settled: the components it offers, and its sheets with the three option sets by their structure
// and every number within 0.001 (their profiles and elliptical fins come from libm).
TEST_P(SvgExportGoldenSynthetic, ExportsAsOpenRocketWithTheToolFixes)
{
    const GoldenSvgExportCase golden = svgCaseOrFail(GetParam().input);
    ASSERT_EQ(golden.kind, GoldenSvgInputKind::SYNTHETIC);
    const QtRocket::Result<QtRocket::LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenSvgExportDesign(golden);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().toString();
    EXPECT_TRUE(loaded->warnings.empty())
        << loaded->warnings.size()
        << " warnings, the first: " << loaded->warnings.begin()->toString();
    const QtRocket::Rocket& rocket = loaded->document->getRocket();

    const std::vector<QtRocket::Uuid> offered =
        QtRocket::SvgRocketPartsExporter::collectExportableComponents(rocket);
    EXPECT_EQ(offeredDifferences(rocket, offered, golden.offered), std::vector<std::string>{});
    expectTheSheets(rocket, offered, golden);
}

INSTANTIATE_TEST_SUITE_P(Designs, SvgExportGoldenSynthetic,
                         ::testing::ValuesIn(syntheticSvgDesigns()), syntheticSvgDesignTestName);

// ============================================================================== the comparison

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

/// The number of differences svgSheetDifferences() reports for @p actual against @p expected.
[[nodiscard]] std::size_t differenceCount(std::string_view actual, std::string_view expected)
{
    return QtRocket::Test::svgSheetDifferences(actual, expected,
                                               QtRocket::Test::kGoldenSvgSyntheticTolerance)
        .size();
}

// The comparison of a synthetic design's sheets reports what differs and nothing within the
// tolerance: a sheet against itself changed once at a time.
TEST(SvgExportGoldenMutation, EveryChangeIsReportedAndNothingWithinTheTolerance)
{
    const GoldenSvgExportCase   golden = svgCaseOrFail("synthetic-profiles");
    const GoldenSvgSheet* const found  = golden.findSheet("dialog");
    ASSERT_NE(found, nullptr);
    const std::string& sheet = found->text;
    ASSERT_NE(sheet.find(R"(stroke-width="0.100")"), std::string::npos);

    EXPECT_EQ(differenceCount(sheet, sheet), 0U);
    // One unit of the last decimal is within the tolerance, two are not.
    EXPECT_EQ(differenceCount(replacedOnce(sheet, R"("0.100")", R"("0.101")"), sheet), 0U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, R"("0.100")", R"("0.099")"), sheet), 0U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, R"("0.100")", R"("0.102")"), sheet), 1U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, R"("0.100")", R"("-0.100")"), sheet), 1U);
    // The text outside the numbers exactly.
    EXPECT_EQ(differenceCount(replacedOnce(sheet, "stroke-linecap", "stroke-linejoin"), sheet), 1U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, "Tail cone", "Tail Cone"), sheet), 1U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, " Z\"", "\""), sheet), 1U);
    // A number more or less, a line more or less.
    EXPECT_EQ(differenceCount(replacedOnce(sheet, " Z\"", " L1.000,2.000 Z\""), sheet), 1U);
    EXPECT_EQ(differenceCount(replacedOnce(sheet, "</svg>\n", ""), sheet), 1U);
    EXPECT_EQ(differenceCount(sheet + "\n", sheet), 1U);
    // The final line feed: a sheet without it has the same lines.
    ASSERT_TRUE(sheet.ends_with('\n'));
    const std::string withoutFinalLineFeed = sheet.substr(0, sheet.size() - 1);
    EXPECT_EQ(differenceCount(withoutFinalLineFeed, sheet), 1U);
    EXPECT_EQ(differenceCount(sheet, withoutFinalLineFeed), 1U);
}

}  // namespace
