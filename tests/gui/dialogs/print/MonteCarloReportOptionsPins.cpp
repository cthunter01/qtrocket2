#include "dialogs/print/MonteCarloReportOptionsPins.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>  // IWYU pragma: keep (Result<nlohmann::json> needs the complete type)
#include <nlohmann/json_fwd.hpp>

#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloRunResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSample.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"
#include "goldens/GoldenData.h"
#include "goldens/SwingPinJson.h"

namespace QtRocket::Gui::Test
{

namespace
{

using Json   = nlohmann::json;
using Action = MonteCarloReportAction;
using Model  = MonteCarloReportTableModel;
using QtRocket::Test::requireSwingPinArray;
using QtRocket::Test::requireSwingPinMembers;
using QtRocket::Test::swingPinBool;
using QtRocket::Test::SwingPinFormatError;
using QtRocket::Test::swingPinInt;
using QtRocket::Test::swingPinMember;
using QtRocket::Test::swingPinString;
using QtRocket::Test::swingPinStrings;

/// The probe's SEED.
constexpr std::int32_t kSeed = 20'261'228;

/// The steps by the probe's names.
constexpr std::array<std::pair<std::string_view, Action>, 6> kActions{
    {{"open", Action::OPEN},
     {"tick", Action::TICK},
     {"untick", Action::UNTICK},
     {"select", Action::SELECT},
     {"configure", Action::CONFIGURE},
     {"refresh", Action::REFRESH}}};

/// The Java class of a cell's value by column.
constexpr std::array<std::string_view, Model::kColumnCount> kCellClasses{
    "java.lang.Boolean", "java.lang.String", "java.lang.String", "java.lang.Integer",
    "java.lang.String"};

[[nodiscard]] std::string textOf(const Json& object, std::string_view key)
{
    return swingPinString(swingPinMember(object, key), key);
}

[[nodiscard]] int numberOf(const Json& object, std::string_view key)
{
    return swingPinInt(swingPinMember(object, key), key);
}

/// The int @p key of @p object, or nullopt for a null.
[[nodiscard]] std::optional<int> numberOrNullOf(const Json& object, std::string_view key)
{
    const Json& value = swingPinMember(object, key);
    if (value.is_null())
    {
        return std::nullopt;
    }
    return swingPinInt(value, key);
}

/// The elements of the array @p key of @p object, each read by @p read.
template <class Read>
[[nodiscard]] auto elementsOf(const Json& object, std::string_view key, Read read)
{
    const Json& value = swingPinMember(object, key);
    requireSwingPinArray(value, key);
    std::vector<decltype(read(value.at(0)))> list;
    list.reserve(value.size());
    for (const Json& element : value)
    {
        list.push_back(read(element));
    }
    return list;
}

[[nodiscard]] MonteCarloReportSimulationPin simulationOf(const Json& value)
{
    requireSwingPinMembers(value, {"name", "runs", "cachedRuns"}, "a simulation");
    return {.name       = textOf(value, "name"),
            .runs       = numberOrNullOf(value, "runs"),
            .cachedRuns = numberOrNullOf(value, "cachedRuns")};
}

[[nodiscard]] MonteCarloReportColumnPin columnOf(const Json& value)
{
    requireSwingPinMembers(value, {"name", "preferredWidth", "maxWidth", "class"}, "a column");
    return {.name           = textOf(value, "name"),
            .preferredWidth = numberOf(value, "preferredWidth"),
            .maxWidth       = numberOrNullOf(value, "maxWidth"),
            .javaClass      = textOf(value, "class")};
}

/// The value of the cell @p column of the row @p row; only a run count may be null.
[[nodiscard]] const Json& cellOf(const Json& row, int column)
{
    const auto        at        = static_cast<std::size_t>(column);
    const Json&       cell      = row.at(at);
    const Json&       value     = swingPinMember(cell, "value");
    const Json&       javaClass = swingPinMember(cell, "class");
    const std::string what      = std::format("cell {}", column);
    requireSwingPinMembers(cell, {"value", "class"}, what);
    if (column == Model::kRunsColumn && value.is_null() && javaClass.is_null())
    {
        return value;
    }
    if (swingPinString(javaClass, what) != kCellClasses.at(at))
    {
        throw SwingPinFormatError(std::format("{}: a {}", what, javaClass.dump()));
    }
    return value;
}

[[nodiscard]] MonteCarloReportRowPin rowOf(const Json& value)
{
    requireSwingPinArray(value, "a row", kCellClasses.size());
    MonteCarloReportRowPin row;
    row.ticked        = swingPinBool(cellOf(value, Model::kIncludeColumn), "a tick");
    row.simulation    = swingPinString(cellOf(value, Model::kSimulationColumn), "a simulation");
    row.configuration = swingPinString(cellOf(value, Model::kConfigurationColumn), "its name");
    const Json& runs  = cellOf(value, Model::kRunsColumn);
    if (!runs.is_null())
    {
        row.runs = swingPinInt(runs, "a run count");
    }
    row.status = swingPinString(cellOf(value, Model::kStatusColumn), "a status");
    return row;
}

[[nodiscard]] Action actionOf(const Json& state)
{
    const std::string name = textOf(state, "action");
    for (const auto& [known, action] : kActions)
    {
        if (known == name)
        {
            return action;
        }
    }
    throw SwingPinFormatError(std::format("no action {}", name));
}

[[nodiscard]] std::optional<MonteCarloReportSetupPin> setupOf(const Json& value)
{
    if (value.is_null())
    {
        return std::nullopt;
    }
    requireSwingPinMembers(value, {"simulation", "runs"}, "a setup dialog");
    return MonteCarloReportSetupPin{.simulation = textOf(value, "simulation"),
                                    .runs       = numberOrNullOf(value, "runs")};
}

[[nodiscard]] MonteCarloReportStatePin stateOf(const Json& value)
{
    requireSwingPinMembers(
        value, {"action", "row", "setup", "rows", "configureEnabled", "selectedRow", "chosen"},
        "a state");
    return {.action = actionOf(value),
            .row    = numberOrNullOf(value, "row"),
            .setup  = setupOf(swingPinMember(value, "setup")),
            .rows   = elementsOf(value, "rows", rowOf),
            .configureEnabled =
                swingPinBool(swingPinMember(value, "configureEnabled"), "configureEnabled"),
            .selectedRow = numberOrNullOf(value, "selectedRow"),
            .chosen      = swingPinStrings(swingPinMember(value, "chosen"), "chosen")};
}

/// The table @p root (SwingPinFormatError when it is none).
[[nodiscard]] MonteCarloReportOptionsPins pinsOf(const Json& root)
{
    requireSwingPinMembers(
        root, {"schema", "schemaVersion", "openrocket", "generator", "design", "panel", "states"},
        "monte-carlo-report-options.json");
    if (textOf(root, "schema") != "monte-carlo-report-options" ||
        numberOf(root, "schemaVersion") != kMonteCarloReportOptionsPinsSchemaVersion)
    {
        throw SwingPinFormatError(
            std::format("not a table of schema monte-carlo-report-options version {}",
                        kMonteCarloReportOptionsPinsSchemaVersion));
    }
    MonteCarloReportOptionsPins pins;
    pins.openrocketCommit = textOf(swingPinMember(root, "openrocket"), "commit");
    const Json& design    = swingPinMember(root, "design");
    requireSwingPinMembers(design, {"file", "rocket", "simulations"}, "design");
    pins.file         = textOf(design, "file");
    pins.simulations  = elementsOf(design, "simulations", simulationOf);
    const Json& panel = swingPinMember(root, "panel");
    requireSwingPinMembers(panel, {"preferredSize", "columns", "configure"}, "panel");
    const Json& size = swingPinMember(panel, "preferredSize");
    requireSwingPinArray(size, "preferredSize", 2);
    pins.preferredWidth  = swingPinInt(size.at(0), "a width");
    pins.preferredHeight = swingPinInt(size.at(1), "a height");
    pins.columns         = elementsOf(panel, "columns", columnOf);
    pins.configure       = textOf(panel, "configure");
    pins.states          = elementsOf(root, "states", stateOf);
    return pins;
}

[[nodiscard]] Result<MonteCarloReportOptionsPins> loadPins()
{
    const Result<Json> root =
        QtRocket::Test::loadGoldenJson(std::filesystem::path("gui") / "monte-carlo-report-options" /
                                       "monte-carlo-report-options.json");
    if (!root.has_value())
    {
        return std::unexpected(root.error());
    }
    try
    {
        return pinsOf(*root);
    }
    catch (const SwingPinFormatError& error)
    {
        return fail(ErrorCode::PARSE,
                    std::format("monte-carlo-report-options.json: {}", error.what()));
    }
}

/// A row's line of its tick and the texts of its other cells.
[[nodiscard]] std::string lineOf(bool ticked, std::string_view simulation,
                                 std::string_view configuration, std::string_view runs,
                                 std::string_view status)
{
    return std::format("[{}] {} | {} | {} | {}", ticked ? 'x' : ' ', simulation, configuration,
                       runs, status);
}

}  // namespace

const Result<MonteCarloReportOptionsPins>& monteCarloReportOptionsPins()
{
    static const Result<MonteCarloReportOptionsPins> kPins = loadPins();
    return kPins;
}

const MonteCarloReportOptionsPins* monteCarloReportOptionsPinsOrFail()
{
    const Result<MonteCarloReportOptionsPins>& loaded = monteCarloReportOptionsPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return nullptr;
    }
    return &*loaded;
}

std::string monteCarloReportRowLine(const MonteCarloReportRowPin& row)
{
    return lineOf(row.ticked, row.simulation, row.configuration,
                  row.runs.has_value() ? std::to_string(*row.runs) : std::string(), row.status);
}

std::vector<std::string> monteCarloReportRowLines(const std::vector<MonteCarloReportRowPin>& rows)
{
    std::vector<std::string> lines;
    lines.reserve(rows.size());
    std::ranges::transform(rows, std::back_inserter(lines), monteCarloReportRowLine);
    return lines;
}

std::vector<std::string> monteCarloReportRowLines(const MonteCarloReportTableModel& model)
{
    std::vector<std::string> lines;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const auto text = [&model, row](int column) {
            return QtStrings::toUtf8(model.index(row, column).data(Qt::DisplayRole).toString());
        };
        const int tick = model.index(row, Model::kIncludeColumn).data(Qt::CheckStateRole).toInt();
        lines.push_back(lineOf(tick == static_cast<int>(Qt::Checked),
                               text(Model::kSimulationColumn), text(Model::kConfigurationColumn),
                               text(Model::kRunsColumn), text(Model::kStatusColumn)));
    }
    return lines;
}

std::vector<std::string> monteCarloReportChosenNames(const MonteCarloReportTableModel& model)
{
    std::vector<std::string> names;
    for (const std::shared_ptr<Simulation>& simulation : model.selectedSimulations())
    {
        names.push_back(simulation->getName());
    }
    return names;
}

MonteCarloSettings monteCarloReportSettings(int runs)
{
    auto built = MonteCarloSettings::builder(kSeed).runCount(runs).build();
    if (!built.has_value())
    {
        ADD_FAILURE() << built.error().toString();
        return MonteCarloSettings::builder(kSeed).build().value();
    }
    return *built;
}

std::shared_ptr<const MonteCarloResult> monteCarloReportResult(int runs)
{
    constexpr double          kNaN = std::numeric_limits<double>::quiet_NaN();
    const MonteCarloRunResult nominal(MonteCarloSample::nominal(kSeed), {}, kNaN, kNaN,
                                      std::nullopt);
    return std::make_shared<const MonteCarloResult>(monteCarloReportSettings(runs), nominal,
                                                    std::vector<MonteCarloRunResult>{}, 0);
}

}  // namespace QtRocket::Gui::Test
