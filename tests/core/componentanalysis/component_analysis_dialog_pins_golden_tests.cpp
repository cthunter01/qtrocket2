// The pins of the gui-pins family component-analysis (ComponentAnalysisDialogPins.h: OpenRocket's
// component analysis dialog over the 16 examples, tools/openrocket-gui-pins/component-analysis)
// against the core's component analysis goldens they come from (GoldenComponentAnalysis.h,
// tools/openrocket-analysis): the reader takes the table, it holds the 16 examples with the three
// sets each and the Plot / Export tab, and each set's tables have the golden's rows (count and
// names) and warnings, so that the two generated tables cannot drift apart. The exit
// ComponentAnalysisExitGolden (tests/gui/exit/component_analysis_exit_tests.cpp) compares
// QtRocket's dialog with them.

#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"
#include "QtRocket/util/Strings.h"
#include "componentanalysis/ComponentAnalysisDialogPins.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"

namespace
{

using QtRocket::Test::CADialogDesignPin;
using QtRocket::Test::CADialogRowPin;
using QtRocket::Test::CADialogSetPin;
using QtRocket::Test::CADialogTable;
using QtRocket::Test::GoldenCAInput;
using QtRocket::Test::GoldenCATables;

/// The names of @p rows (their Component cells).
[[nodiscard]] std::vector<std::string> pinnedNames(const std::vector<CADialogRowPin>& rows)
{
    std::vector<std::string> names;
    names.reserve(rows.size());
    for (const CADialogRowPin& row : rows)
    {
        names.push_back(row.texts.empty() ? std::string("(no cells)") : row.texts.front());
    }
    return names;
}

/// The golden's names of a table's rows.
template <class Row>
[[nodiscard]] std::vector<std::string> goldenNames(const std::vector<Row>& rows)
{
    std::vector<std::string> names;
    names.reserve(rows.size());
    for (const Row& row : rows)
    {
        names.push_back(row.name);
    }
    return names;
}

/// The golden tables of @p set of @p input's selected configuration.
[[nodiscard]] const GoldenCATables* goldenTablesOf(const GoldenCAInput& input, std::string_view set)
{
    if (set == "supersonic")
    {
        return &input.supersonic;
    }
    const auto index = static_cast<std::size_t>(input.selectedIndex);
    if (index >= input.configurations.size())
    {
        return nullptr;
    }
    if (set == "worst")
    {
        return &input.configurations[index].worst;
    }
    return set == "fixed" ? &input.configurations[index].fixed : nullptr;
}

/// What differs between the pinned set @p pin and the golden tables @p golden.
[[nodiscard]] std::string setDifferences(const CADialogSetPin& pin, const GoldenCATables& golden)
{
    std::string report;
    const auto  compare = [&report, &pin](std::string_view                table,
                                          const std::vector<std::string>& pinned,
                                          const std::vector<std::string>& expected) {
        if (pinned != expected)
        {
            report +=
                std::format("{} {}: the pins' rows differ from the golden's\n", pin.set, table);
        }
    };
    compare("stability", pinnedNames(pin.rows(CADialogTable::STABILITY)),
            goldenNames(golden.stability));
    compare("drag", pinnedNames(pin.rows(CADialogTable::DRAG)), goldenNames(golden.drag));
    compare("roll", pinnedNames(pin.rows(CADialogTable::ROLL)), goldenNames(golden.roll));
    // The dialog shows "No warnings." (HTML) where the golden has none.
    std::vector<std::string> warnings;
    warnings.reserve(pin.general.warnings.size());
    for (const std::string& warning : pin.general.warnings)
    {
        warnings.push_back(QtRocket::Strings::removeHtmlTags(warning));
    }
    const std::vector<std::string> expected =
        golden.warnings.empty() ? std::vector<std::string>{"No warnings."} : golden.warnings;
    if (warnings != expected)
    {
        report += std::format("{}: the pins' warnings differ from the golden's\n", pin.set);
    }
    return report;
}

/// What differs between the pinned design @p pin and its golden input.
[[nodiscard]] std::string designDifferences(const CADialogDesignPin& pin)
{
    const QtRocket::Result<GoldenCAInput> input =
        QtRocket::Test::loadGoldenCAInput(pin.goldenInput);
    if (!input.has_value())
    {
        return input.error().message;
    }
    std::string                    report;
    const std::vector<std::string> sets{"worst", "fixed", "supersonic"};
    if (pin.sets.size() != sets.size())
    {
        return std::format("{}: {} sets\n", pin.name, pin.sets.size());
    }
    for (std::size_t i = 0; i < sets.size(); ++i)
    {
        const GoldenCATables* const golden = goldenTablesOf(*input, sets[i]);
        if (pin.sets[i].set != sets[i] || golden == nullptr)
        {
            report += std::format("{}: the set {} where {} is expected\n", pin.name,
                                  pin.sets[i].set, sets[i]);
            continue;
        }
        report += setDifferences(pin.sets[i], *golden);
    }
    if (pin.plotExport.exportRows.empty() || pin.plotExport.plotRows.size() != 1)
    {
        report += std::format("{}: no Plot / Export tab\n", pin.name);
    }
    return report;
}

/// What differs between the pinned designs of @p pins and the goldens' examples, in their order.
[[nodiscard]] std::string pinnedDesignsDifferences(
    const QtRocket::Test::ComponentAnalysisDialogPins& pins)
{
    const std::vector<QtRocket::Test::GoldenExample>& examples = QtRocket::Test::goldenExamples();
    if (pins.designs.size() != examples.size())
    {
        return std::format("{} designs for {} examples", pins.designs.size(), examples.size());
    }
    std::string report;
    for (std::size_t i = 0; i < examples.size(); ++i)
    {
        const CADialogDesignPin& design = pins.designs[i];
        if (design.goldenInput != examples[i].name || design.file != examples[i].file)
        {
            report += std::format("design {}: {} where the example is {}\n", i, design.goldenInput,
                                  examples[i].name);
        }
        report += designDifferences(design);
    }
    return report;
}

TEST(ComponentAnalysisDialogPinsGolden, AreTheSixteenExamplesWithTheGoldensRows)
{
    const QtRocket::Result<QtRocket::Test::ComponentAnalysisDialogPins>& pins =
        QtRocket::Test::componentAnalysisDialogPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    EXPECT_EQ(pins->dialog.title, "Component analysis");
    EXPECT_EQ(pins->designs.size(), 16U);
    EXPECT_EQ(pinnedDesignsDifferences(*pins), "");
}

TEST(ComponentAnalysisDialogPinsGolden, RefuseAnotherSchema)
{
    nlohmann::json document   = nlohmann::json::object();
    document["schema"]        = "optimizer";
    document["schemaVersion"] = 1;
    document["generator"]     = "";
    document["openrocket"]    = {{"commit", ""}};
    document["dialog"]        = nlohmann::json::object();
    document["designs"]       = nlohmann::json::array();
    const auto parsed         = QtRocket::Test::parseComponentAnalysisDialogPins(document);
    ASSERT_FALSE(parsed.has_value());
    EXPECT_EQ(parsed.error().code, QtRocket::ErrorCode::PARSE);
}

// A General tab of other than its four condition rows (wind direction, angle of attack, Mach
// number, roll rate: the probe always writes the four) is refused, so that the exit's typing of
// the four values cannot be skipped by a table with fewer.
TEST(ComponentAnalysisDialogPinsGolden, RefuseAGeneralTabWithoutItsFourConditions)
{
    const QtRocket::Result<nlohmann::json> loaded =
        QtRocket::Test::loadGoldenJson(QtRocket::Test::componentAnalysisDialogPinsPath());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    nlohmann::json  document = *loaded;
    nlohmann::json& rows = document.at("designs").at(0).at("sets").at(0).at("general").at("rows");
    ASSERT_EQ(rows.size(), 4U);
    rows.erase(rows.size() - 1);
    const auto parsed = QtRocket::Test::parseComponentAnalysisDialogPins(document);
    ASSERT_FALSE(parsed.has_value());
    EXPECT_EQ(parsed.error().code, QtRocket::ErrorCode::PARSE);
}

}  // namespace
