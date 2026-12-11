// Component analysis golden tests: QtRocket's componentanalysis/ (ComponentAnalysisTables,
// CAParameterSweep) and file/CsvExport's export of a sweep against what OpenRocket's component
// analysis computes for the 16 example designs and the 13 test rockets, in
// tests/data/goldens/analysis/component-analysis/ (tools/openrocket-analysis, family
// component-analysis; the format is in that tool's README.md and GoldenComponentAnalysis.h).
//
// Every design as the goldens' harness has it: an example loaded from its file and settled
// (loadSettledGoldenExample(), the examples' environment and preferences), a test rocket built by
// its maker of tests/core/rocket/TestRockets.h and settled (the names of an empty store). Compared
// (compareComponentAnalysis() of GoldenComponentAnalysisChecks.h), per flight configuration, each
// selected with a BarrowmanCalculator of its own:
// - the General tab's three tables as the dialog opens (the angle of attack 0, Mach 0.3, the roll
//   rate 0, Worst on), at the wind direction OpenRocket's Worst found: the worst direction of a
//   symmetric design is rounding noise, so QtRocket's own Worst is checked for what an equally bad
//   direction has to give (the rule of aero_golden_tests.cpp's worst CPs);
// - the tables at fixed conditions (the wind direction 30 degrees, the angle of attack 5 degrees,
//   Mach 0.8, the roll rate 60 degrees per second, Worst off);
// and on the selected configuration: the tables at supersonic conditions (45 degrees, 10 degrees,
// Mach 1.5, 120 degrees per second, Worst off), where the force analysis warns; at the fixed
// conditions, the sweeps of the four domain parameters over their default ranges (the domain
// values of every point exactly; the values of the rocket at every point and of its other
// assemblies at every stride-th point; every column's minimum and maximum) and over Mach 0 to 2 in
// steps of 0.25 (every column of every component), and the export of the sweep over the angles of
// attack, byte for byte. Tolerances: GoldenComponentAnalysisChecks.h.
//
// OpenRocket bugs 128 and 129 are fixed in the goldens by the tool (its README, "Tool fixes"): a
// sweep runs at the parameters as they are, and its total roll coefficient is the forcing less
// the damping. Nothing is skipped silently: what each comparison compared has to be what its
// golden holds, and ComponentAnalysisGoldenMutation changes one golden value at a time and
// expects the one line that reports it.

#include <cmath>
#include <cstddef>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/componentanalysis/CADataType.h"
#include "QtRocket/componentanalysis/CADomainDataType.h"
#include "QtRocket/componentanalysis/CAParameterSweep.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/AutomaticDimensions.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenComponentAnalysisChecks.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "rocket/TestRockets.h"
#include "unit/DefaultUnitsGuard.h"

namespace
{

using QtRocket::CADataType;
using QtRocket::CADataTypeId;
using QtRocket::CADomainDataType;
using QtRocket::Test::GoldenCAComparison;
using QtRocket::Test::GoldenCACounts;
using QtRocket::Test::GoldenCAInput;
using QtRocket::Test::GoldenCAManifest;
using QtRocket::Test::GoldenCASweepDefinition;

// ============================================================================== the manifest

/// The manifest, or an empty one after a failure.
[[nodiscard]] const GoldenCAManifest& manifestOrFail()
{
    static const GoldenCAManifest             kEmpty;
    const QtRocket::Result<GoldenCAManifest>& manifest = QtRocket::Test::goldenCAManifest();
    if (!manifest)
    {
        ADD_FAILURE() << manifest.error().message;
        return kEmpty;
    }
    return *manifest;
}

/// What differs between the manifest's inputs and the goldens' examples and test rockets, in the
/// goldens' order.
[[nodiscard]] std::string inputDifferences(const GoldenCAManifest& manifest)
{
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    if (!goldens)
    {
        return goldens.error().message;
    }
    std::vector<std::string> expected;
    for (const QtRocket::Test::GoldenInput& input : goldens->inputs)
    {
        if (input.kind == "example" || input.kind == "testrocket")
        {
            expected.push_back(std::format("{} {} {}.json", input.name, input.kind, input.name));
        }
    }
    std::vector<std::string> actual;
    actual.reserve(manifest.inputs.size());
    for (const QtRocket::Test::GoldenCAInputEntry& input : manifest.inputs)
    {
        actual.push_back(std::format("{} {} {}", input.name, input.kind, input.file));
    }
    return expected == actual ? std::string{}
                              : "the inputs are not the goldens' examples and test rockets";
}

/// What differs between the domain values of @p definition and QtRocket's own of its range.
[[nodiscard]] std::string domainDifferences(const GoldenCASweepDefinition& definition)
{
    const std::vector<double> values = QtRocket::CAParameterSweep::generateSweepValues(
        definition.min, definition.max, definition.delta);
    if (values.size() != definition.values.size())
    {
        return std::format("{}: {} values, QtRocket {}\n", definition.name,
                           definition.values.size(), values.size());
    }
    std::string report;
    for (std::size_t i = 0; i < values.size(); i++)
    {
        if (values.at(i) != definition.values.at(i))
        {
            report += std::format("{}[{}]: {} against QtRocket's {}\n", definition.name, i,
                                  definition.values.at(i), values.at(i));
        }
    }
    return report;
}

/// The names of the manifest's sweeps, and those of the four default ones whose range is not the
/// domain type's default.
[[nodiscard]] std::string sweepDefinitionProblems(const GoldenCAManifest& manifest)
{
    std::string report;
    std::string names;
    for (const GoldenCASweepDefinition& definition : manifest.sweeps)
    {
        names += std::format("{} ", definition.name);
        report += domainDifferences(definition);
        const CADomainDataType& domain       = CADomainDataType::get(definition.domain);
        const bool              defaultRange = definition.name != "mach-coarse";
        if (defaultRange &&
            (definition.min != domain.getMin() || definition.max != domain.getMax() ||
             definition.delta != domain.getDelta()))
        {
            report += std::format("{}: not the default range of {}\n", definition.name,
                                  domain.getSymbol());
        }
    }
    if (names != "wind-direction mach angle-of-attack roll-rate mach-coarse ")
    {
        report += std::format("the sweeps are {}\n", names);
    }
    return report;
}

TEST(ComponentAnalysisGoldenTables, TheManifestIsOpenRocketsOfTheGoldensCommit)
{
    const GoldenCAManifest&                                manifest = manifestOrFail();
    const QtRocket::Result<QtRocket::Test::GoldenManifest> goldens =
        QtRocket::Test::loadGoldenManifest();
    ASSERT_TRUE(goldens.has_value()) << goldens.error().message;
    EXPECT_EQ(manifest.schemaVersion, QtRocket::Test::kGoldenCASchemaVersion);
    EXPECT_EQ(manifest.openrocketCommit, goldens->openrocketCommit);
    EXPECT_EQ(manifest.openrocketVersion, goldens->openrocketVersion);
    EXPECT_FALSE(manifest.dirty);
    EXPECT_EQ(inputDifferences(manifest), "");
    EXPECT_EQ(manifest.inputs.size(), 29U);
    EXPECT_EQ(manifest.toolFixes, (std::vector<int>{128, 129}));
}

TEST(ComponentAnalysisGoldenTables, TheConditionsAreTheDialogsTheFixedAndTheSupersonicOnes)
{
    // The dialog as it opens: the figure's rotation 0, the angle of attack 0, the default Mach
    // number 0.3 and the roll rate 0; the fixed conditions: 30 degrees, 5 degrees, Mach 0.8, 60
    // degrees per second; the supersonic ones: 45 degrees, 10 degrees, Mach 1.5, 120 degrees per
    // second.
    const GoldenCAManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.worst.theta, 0.0);
    EXPECT_EQ(manifest.worst.aoa, 0.0);
    EXPECT_EQ(manifest.worst.mach, 0.3);
    EXPECT_EQ(manifest.worst.rollRate, 0.0);
    EXPECT_DOUBLE_EQ(manifest.fixed.theta, std::numbers::pi / 6);
    EXPECT_DOUBLE_EQ(manifest.fixed.aoa, std::numbers::pi / 36);
    EXPECT_EQ(manifest.fixed.mach, 0.8);
    EXPECT_DOUBLE_EQ(manifest.fixed.rollRate, std::numbers::pi / 3);
    EXPECT_DOUBLE_EQ(manifest.supersonic.theta, std::numbers::pi / 4);
    EXPECT_DOUBLE_EQ(manifest.supersonic.aoa, std::numbers::pi / 18);
    EXPECT_EQ(manifest.supersonic.mach, 1.5);
    EXPECT_DOUBLE_EQ(manifest.supersonic.rollRate, 2 * std::numbers::pi / 3);
}

/// What differs between @p conditions and what typing @p theta, @p aoa, @p mach and @p rollRate
/// into the General tab's spinners in their default units gives (degrees, the coefficient's unit,
/// degrees per second), to the bit.
[[nodiscard]] std::string typedDifferences(const QtRocket::Test::GoldenCAConditions& conditions,
                                           double theta, double aoa, double mach, double rollRate)
{
    const QtRocket::Unit& angle =
        QtRocket::unitGroup(QtRocket::UnitGroupId::ANGLE).getDefaultUnit();
    const QtRocket::Unit& coefficient =
        QtRocket::unitGroup(QtRocket::UnitGroupId::COEFFICIENT).getDefaultUnit();
    const QtRocket::Unit& roll = QtRocket::unitGroup(QtRocket::UnitGroupId::ROLL).getDefaultUnit();
    std::string           report;
    const auto            check = [&report](std::string_view what, double expected, double typed) {
        if (expected != typed)
        {
            report += std::format("{}: {} where typing gives {}\n", what, expected, typed);
        }
    };
    check("theta", conditions.theta, angle.fromUnit(theta));
    check("aoa", conditions.aoa, angle.fromUnit(aoa));
    check("mach", conditions.mach, coefficient.fromUnit(mach));
    check("rollRate", conditions.rollRate, roll.fromUnit(rollRate));
    return report;
}

TEST(ComponentAnalysisGoldenTables, TheFixedAndSupersonicConditionsAreWhatAUserTypes)
{
    // The GUI's exit (Milestone 7 run 4) sets these conditions through the General tab's spinners
    // in their default units and compares with these tables.
    const QtRocket::Test::DefaultUnitsGuard units;
    const GoldenCAManifest&                 manifest = manifestOrFail();
    EXPECT_EQ(QtRocket::unitGroup(QtRocket::UnitGroupId::ROLL).getDefaultUnit().getUnit(),
              "\xC2\xB0/s");
    EXPECT_EQ(typedDifferences(manifest.fixed, 30, 5, 0.8, 60), "");
    EXPECT_EQ(typedDifferences(manifest.supersonic, 45, 10, 1.5, 120), "");
}

TEST(ComponentAnalysisGoldenTables, TheSweepsAreTheDefaultRangesWithQtRocketsDomainValues)
{
    // The domain values are OpenRocket's (BigDecimal's rounding) and QtRocket's to the bit.
    EXPECT_EQ(sweepDefinitionProblems(manifestOrFail()), "");
}

/// The ids of CADataType::allTypes(), in order.
[[nodiscard]] std::vector<CADataTypeId> allTypeIds()
{
    std::vector<CADataTypeId> ids;
    for (const CADataType* const type : CADataType::allTypes())
    {
        ids.push_back(type->getId());
    }
    return ids;
}

TEST(ComponentAnalysisGoldenTables, TheExportIsOfTheRocketsTenTypesOverTheAnglesOfAttack)
{
    const GoldenCAManifest& manifest = manifestOrFail();
    EXPECT_EQ(manifest.csv.sweep, "angle-of-attack");
    EXPECT_EQ(manifest.csv.fields, allTypeIds());
    EXPECT_EQ(manifest.csv.fieldSeparator, ",");
    EXPECT_EQ(manifest.csv.decimalPlaces, 3);
    EXPECT_TRUE(manifest.csv.exponentialNotation);
    EXPECT_EQ(manifest.csv.commentStarter, "#");
    EXPECT_TRUE(manifest.csv.analysisComments);
    EXPECT_TRUE(manifest.csv.fieldDescriptions);
}

// ============================================================================== the designs

/// What was compared and found over several designs, and what their goldens hold.
struct GoldenCARun
{
    GoldenCACounts golden;
    GoldenCACounts compared;
    std::string    report;
};

/// Compares @p rocket, settled, with its golden @p name and adds what it found to @p run.
void compareDesign(GoldenCARun& run, std::string_view name, QtRocket::Rocket& rocket,
                   bool randomConfigurationId, const QtRocket::Preferences& preferences)
{
    const QtRocket::Result<GoldenCAInput> golden = QtRocket::Test::loadGoldenCAInput(name);
    if (!golden)
    {
        run.report += std::format("{}: {}\n", name, golden.error().message);
        return;
    }
    const GoldenCAComparison comparison = QtRocket::Test::compareComponentAnalysis(
        rocket, *golden, manifestOrFail(), randomConfigurationId, preferences);
    run.golden += QtRocket::Test::goldenCACounts(*golden);
    run.compared += comparison.compared;
    if (!comparison.report.empty())
    {
        run.report += std::format("{}:\n{}", name, comparison.report);
    }
}

/// Every example against its golden.
[[nodiscard]] GoldenCARun examplesRun()
{
    GoldenCARun run;
    for (const QtRocket::Test::GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        const QtRocket::Result<QtRocket::LoadedDocument> loaded =
            QtRocket::Test::loadSettledGoldenExample(example);
        if (!loaded)
        {
            run.report += std::format("{}: {}\n", example.name, loaded.error().message);
            continue;
        }
        compareDesign(run, example.name, loaded->document->getRocket(), false,
                      QtRocket::Test::goldenExampleEnvironment().preferences());
    }
    return run;
}

/// Every test rocket against its golden.
[[nodiscard]] GoldenCARun testRocketsRun()
{
    GoldenCARun                         run;
    const QtRocket::InMemoryPreferences preferences;  // the golden names are an empty store's
    for (const QtRocket::Test::TestRocketMaker& maker : QtRocket::Test::testRocketMakers())
    {
        const std::unique_ptr<QtRocket::Rocket> rocket = maker.make();
        const QtRocket::Result<int> settled = QtRocket::settleAutomaticDimensions(*rocket);
        if (!settled)
        {
            run.report += std::format("{}: {}\n", maker.input, settled.error().message);
            continue;
        }
        compareDesign(run, maker.input, *rocket, maker.randomConfigurationId, preferences);
    }
    return run;
}

TEST(ComponentAnalysisGolden, TheExamplesAreOpenRockets)
{
    const GoldenCARun run = examplesRun();
    EXPECT_EQ(run.report, "");
    // Everything the files hold was compared: no configuration, row, warning, column or value
    // skipped.
    EXPECT_EQ(run.compared, run.golden) << "what was compared, and what the files hold";
    EXPECT_EQ(run.golden.configurations, 66) << "the default configurations included";
    EXPECT_EQ(run.golden.sweeps, 80) << "5 per example";
    EXPECT_EQ(run.golden.exports, 16);
    EXPECT_EQ(run.golden.warnings, 16) << "the supersonic warning of each example's bodies";
}

TEST(ComponentAnalysisGolden, TheTestRocketsAreOpenRockets)
{
    const GoldenCARun run = testRocketsRun();
    EXPECT_EQ(run.report, "");
    EXPECT_EQ(run.compared, run.golden) << "what was compared, and what the files hold";
    EXPECT_EQ(run.golden.configurations, 47) << "the default configurations included";
    EXPECT_EQ(run.golden.sweeps, 65) << "5 per test rocket";
    EXPECT_EQ(run.golden.exports, 13);
    EXPECT_EQ(run.golden.warnings, 13) << "the supersonic warning of each test rocket's bodies";
}

// ================================================================================= mutations

// The comparison is not vacuous: one golden value of the Big Blue (one configuration) changed by
// four times the relative tolerance, or a domain value by one ulp, or a text by a character, or a
// warning added or dropped, is reported in the one line that names it; a value changed by a
// quarter of the tolerance is not.

/// A change to the golden of the Big Blue that the comparison has to report in one line.
struct CAMutation
{
    std::string_view                                       name;
    std::function<void(GoldenCAInput&, GoldenCAManifest&)> apply;
    std::string_view                                       context;  ///< the report's heading
    std::string_view                                       line;     ///< what its line starts with
};

constexpr double kBeyondTolerance = 4e-9;
constexpr double kWithinTolerance = 2.5e-10;

/// The changes.
[[nodiscard]] std::vector<CAMutation> caMutations()
{
    return {
        {.name = "AStageCP",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.configurations.at(0).worst.stability.at(1).cp *= 1 + kBeyondTolerance;
             },
         .context = "configuration 0:",
         .line    = "  worst.stability[1].cp: expected "},
        {.name = "ATotalCD",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.configurations.at(0).fixed.drag.at(0).totalCD *= 1 + kBeyondTolerance;
             },
         .context = "configuration 0:",
         .line    = "  fixed.drag[0].totalCD: expected "},
        {.name = "ARowName",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.configurations.at(0).fixed.roll.back().name += '!';
             },
         .context = "configuration 0:",
         .line    = "  fixed.roll["},
        {.name = "ARocketColumnValue",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.sweeps.at(1).columns.at(1).values.at(3) *= 1 + kBeyondTolerance;
             },
         .context = "sweep mach:",
         .line    = "  / CNA[3]: expected "},
        {.name = "AStageColumnValue",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.sweeps.at(1).columns.at(11).values.at(3) *= 1 + kBeyondTolerance;
             },
         .context = "sweep mach:",
         .line    = "  /0 CNA[30]: expected "},
        {.name = "AColumnMaximum",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.sweeps.at(3).columns.at(9).maximum *= 1 + kBeyondTolerance;
             },
         .context = "sweep roll-rate:",
         .line    = "  / TOTAL_ROLL_COEFFICIENT.maximum: expected "},
        {.name = "ADomainValueByAnUlp",
         .apply =
             [](GoldenCAInput&, GoldenCAManifest& manifest) {
                 double& value = manifest.sweeps.at(0).values.at(5);
                 value         = std::nextafter(value, std::numeric_limits<double>::infinity());
             },
         .context = "sweep wind-direction:",
         .line    = "  domain[5]: expected "},
        {.name    = "AMissingColumn",
         .apply   = [](GoldenCAInput& input,
                       GoldenCAManifest&) { input.sweeps.at(4).columns.pop_back(); },
         .context = "sweep mach-coarse:",
         .line    = "  /0/"},
        {.name = "AWarning",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.configurations.at(0).fixed.warnings.emplace_back("Large angle of attack");
             },
         .context = "configuration 0:",
         .line    = "  fixed.warnings: number: expected 1, got 0"},
        {.name = "ASupersonicValue",
         .apply =
             [](GoldenCAInput& input, GoldenCAManifest&) {
                 input.supersonic.drag.at(0).pressureCD *= 1 + kBeyondTolerance;
             },
         .context = "supersonic:",
         .line    = "  supersonic.drag[0].pressureCD: expected "},
        {.name    = "ASupersonicWarningText",
         .apply   = [](GoldenCAInput& input,
                       GoldenCAManifest&) { input.supersonic.warnings.at(0) += '!'; },
         .context = "supersonic:",
         .line    = "  supersonic.warnings[0]: expected "},
        {.name    = "AMissingSupersonicWarning",
         .apply   = [](GoldenCAInput& input,
                       GoldenCAManifest&) { input.supersonic.warnings.clear(); },
         .context = "supersonic:",
         .line    = "  supersonic.warnings: number: expected 0, got 1"},
        {.name    = "TheExport",
         .apply   = [](GoldenCAInput& input,
                       GoldenCAManifest&) { input.csv.at(input.csv.find("\n0,") + 1) = '9'; },
         .context = "sweep angle-of-attack:",
         .line    = "  export line 4: expected "},
    };
}

/// The Big Blue, built and settled, and its golden.
struct BigBlue
{
    std::unique_ptr<QtRocket::Rocket> rocket = QtRocket::Test::TestBigBlue().rocket;
    QtRocket::Result<GoldenCAInput>   golden =
        QtRocket::Test::loadGoldenCAInput("testrocket-big-blue");
};

/// The report of the comparison of @p blue with its golden, changed by @p apply.
[[nodiscard]] std::string reportWith(
    BigBlue& blue, const std::function<void(GoldenCAInput&, GoldenCAManifest&)>& apply)
{
    GoldenCAInput    input    = *blue.golden;
    GoldenCAManifest manifest = manifestOrFail();
    apply(input, manifest);
    const QtRocket::InMemoryPreferences preferences;
    return QtRocket::Test::compareComponentAnalysis(*blue.rocket, input, manifest, false,
                                                    preferences)
        .report;
}

/// Whether @p mutation is reported in its one line.
[[nodiscard]] ::testing::AssertionResult isReportedInOneLine(BigBlue&          blue,
                                                             const CAMutation& mutation)
{
    const std::string report = reportWith(blue, mutation.apply);
    const std::string heading{mutation.context};
    const bool        oneLine = report.starts_with(heading + "\n") &&
                                report.substr(heading.size() + 1).starts_with(mutation.line) &&
                                report.find('\n', heading.size() + 1) == report.size() - 1;
    if (oneLine)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << mutation.name << " gives:\n" << report;
}

TEST(ComponentAnalysisGoldenMutation, EveryChangeIsReportedInTheLineThatNamesIt)
{
    BigBlue blue;
    ASSERT_TRUE(blue.golden.has_value()) << blue.golden.error().message;
    ASSERT_TRUE(QtRocket::settleAutomaticDimensions(*blue.rocket).has_value());
    ASSERT_EQ(reportWith(blue, [](GoldenCAInput&, GoldenCAManifest&) { }), "");
    for (const CAMutation& mutation : caMutations())
    {
        EXPECT_TRUE(isReportedInOneLine(blue, mutation));
    }
}

TEST(ComponentAnalysisGoldenMutation, AChangeWithinTheToleranceIsNotReported)
{
    BigBlue blue;
    ASSERT_TRUE(blue.golden.has_value()) << blue.golden.error().message;
    ASSERT_TRUE(QtRocket::settleAutomaticDimensions(*blue.rocket).has_value());
    EXPECT_EQ(reportWith(blue,
                         [](GoldenCAInput& input, GoldenCAManifest&) {
                             input.configurations.at(0).worst.stability.at(1).cp *=
                                 1 + kWithinTolerance;
                             input.sweeps.at(1).columns.at(1).values.at(3) *= 1 + kWithinTolerance;
                         }),
              "");
}

}  // namespace
