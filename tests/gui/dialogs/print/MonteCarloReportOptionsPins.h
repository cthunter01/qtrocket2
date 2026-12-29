#pragma once

// The pins of OpenRocket's choice of the simulations of the Monte Carlo report (swing
// gui/dialogs/MonteCarloReportOptionsPanel):
// tests/data/goldens/gui/monte-carlo-report-options/monte-carlo-report-options.json, which
// tools/openrocket-gui-pins/generate.sh writes from its MonteCarloReportOptionsProbe (family
// monte-carlo-report-options; its README.md and the probe's class comment say what each value is).
// The panel over the example "A simple model rocket" with its five simulations configured in every
// way the panel tells apart, as it opens and after each step of a user. No bug of OpenRocket's is
// fixed in it. Read once per test process. And QtRocket's table in the pins' form, with settings
// and results as the probe makes them.

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class MonteCarloResult;
}  // namespace QtRocket

namespace QtRocket::Gui
{
class MonteCarloReportTableModel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The schema version of the table (gen_monte_carlo_report_options_pins.py's SCHEMA_VERSION).
inline constexpr int kMonteCarloReportOptionsPinsSchemaVersion = 1;

/// A simulation of the design as the probe set it up.
struct MonteCarloReportSimulationPin
{
    std::string name;
    /// The run count of its settings; nullopt without settings.
    std::optional<int> runs;
    /// The run count of the result the cache holds; nullopt for none.
    std::optional<int> cachedRuns;
};

/// A column of the table.
struct MonteCarloReportColumnPin
{
    std::string name;
    int         preferredWidth{0};
    /// nullopt for no limit.
    std::optional<int> maxWidth;
    /// getColumnClass().
    std::string javaClass;
};

/// A row of the table.
struct MonteCarloReportRowPin
{
    bool               ticked{false};
    std::string        simulation;
    std::string        configuration;
    std::optional<int> runs;
    std::string        status;
};

/// What a step does.
enum class MonteCarloReportAction
{
    /// Nothing: the panel as it opens.
    OPEN,
    /// The row's Include cell is ticked or unticked.
    TICK,
    UNTICK,
    /// The row is selected.
    SELECT,
    /// "Configure..." is pressed; the row is the selected one.
    CONFIGURE,
    /// The row's simulation loses its settings (not by the panel), and the panel is refreshed.
    REFRESH,
};

/// The setup dialog a step opened.
struct MonteCarloReportSetupPin
{
    /// The simulation it was opened for.
    std::string simulation;
    /// The run count of the settings it stored, or nullopt when it stored none.
    std::optional<int> runs;
};

/// A step and the panel after it.
struct MonteCarloReportStatePin
{
    MonteCarloReportAction                  action{MonteCarloReportAction::OPEN};
    std::optional<int>                      row;
    std::optional<MonteCarloReportSetupPin> setup;
    std::vector<MonteCarloReportRowPin>     rows;
    bool                                    configureEnabled{false};
    std::optional<int>                      selectedRow;
    /// getSelectedSimulations(), by name.
    std::vector<std::string> chosen;
};

/// The table.
struct MonteCarloReportOptionsPins
{
    std::string openrocketCommit;
    /// The design's file, and its simulations.
    std::string                                file;
    std::vector<MonteCarloReportSimulationPin> simulations;
    /// The panel: its preferred size, its columns and its button's text.
    int                                    preferredWidth{0};
    int                                    preferredHeight{0};
    std::vector<MonteCarloReportColumnPin> columns;
    std::string                            configure;
    /// The steps, each on the panel as the one before left it.
    std::vector<MonteCarloReportStatePin> states;
};

/// The table, read and parsed at the first call. Fails with ErrorCode::PARSE when it is not the
/// table of this schema version, else as loadGoldenJson() fails.
[[nodiscard]] const Result<MonteCarloReportOptionsPins>& monteCarloReportOptionsPins();

/// The table, or nullptr after a test failure (ADD_FAILURE()).
[[nodiscard]] const MonteCarloReportOptionsPins* monteCarloReportOptionsPinsOrFail();

/// A row as a line of text ("[x] Simulation 1 | [A8-3] | 40 | Cached"), equal exactly for equal
/// rows.
[[nodiscard]] std::string monteCarloReportRowLine(const MonteCarloReportRowPin& row);
/// monteCarloReportRowLine() of every row.
[[nodiscard]] std::vector<std::string> monteCarloReportRowLines(
    const std::vector<MonteCarloReportRowPin>& rows);
/// QtRocket's table @p model in the same form, from what its cells show.
[[nodiscard]] std::vector<std::string> monteCarloReportRowLines(
    const MonteCarloReportTableModel& model);
/// The names of @p model's selectedSimulations().
[[nodiscard]] std::vector<std::string> monteCarloReportChosenNames(
    const MonteCarloReportTableModel& model);

/// Settings of @p runs runs, all parameters fixed (the probe's settings()).
[[nodiscard]] MonteCarloSettings monteCarloReportSettings(int runs);
/// A result of settings of @p runs runs whose trajectories were not flown (the probe's result()).
[[nodiscard]] std::shared_ptr<const MonteCarloResult> monteCarloReportResult(int runs);

}  // namespace QtRocket::Gui::Test
