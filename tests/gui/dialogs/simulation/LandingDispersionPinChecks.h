#pragma once

// The comparison of QtRocket's Monte Carlo dialogs with the landing-dispersion pins
// (goldens/LandingDispersionPins.h): the setup dialog (LandingDispersionDialog) as it opens over a
// simulation without Monte Carlo settings, and the results dialog (LandingDispersionResultsDialog
// with its metrics panel) over OpenRocket's own result of a Monte Carlo golden case
// (GoldenMonteCarloCase::result()). Both dialogs are compared as a walk of their widgets in the
// form of OpenRocket's walk (monteCarloDialogWalk(), monteCarloPinWalk()) and through their models:
// the parameter table's rows, the summaries, the run tables, the metrics tables and the charts.
// Used by the exit MonteCarloExitGolden (tests/gui/exit/monte_carlo_exit_tests.cpp).
//
// QtRocket shows OpenRocket's walks line for line and its texts and numbers exactly: no expected
// difference. What QtRocket shows otherwise lies outside what the pins hold (the deviations of the
// dialogs' headers: the columns' first widths, the splitters' first sizes, the charts' look and
// gestures, the readouts, Cancel's wait, ...).

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "goldens/LandingDispersionPins.h"
#include "goldens/SwingEntryPin.h"

class QWidget;

namespace QtRocket::Gui
{
class LandingDispersionDialog;
class LandingDispersionResultsDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The text a walk shows for the setup dialog's seed field when it holds a signed 32-bit seed (a
/// random one: OpenRocket's walk leaves its text out).
inline constexpr std::string_view kWalkRandomSeed = "<a signed 32-bit seed>";

/// The widgets of @p root, a Monte Carlo dialog, in the order of their layouts (a container
/// widget's layout in its place; a QStackedWidget's pages, a QSplitter's widgets and a
/// QScrollArea's widget in their places), one line each in the form of monteCarloPinWalk()'s:
/// - "LABEL <text>" (a QLabel, " icon" after it when it shows a picture), or "TEXTAREA <text>
///   readonly" for a word-wrapped QLabel (Java's read-only JTextArea); "BUTTON <text>" (a
///   QPushButton, " icon" when it has one); "FIELD <text>" (a QLineEdit, " readonly" when it is;
///   kWalkRandomSeed for the text of the field named "seedField" when it is a signed 32-bit
///   integer); "TEXTAREA <text>" (a QPlainTextEdit, " readonly"); "SPINNER <text>" (a QSpinBox);
///   "COMBO <shown text> items=<item>|<item>... selected=<index>" (a QComboBox); "TABLE
///   columns=<header>|<header>... rows=<count>" (a QTableView, its model's headers);
/// - a titled QGroupBox as "BORDER <title>" with the lines of its widgets indented by two spaces;
///   a QTabWidget as "TABS selected=<index>", then for each tab "  TAB <title>" and the lines of
///   its page (shown or not) indented by four spaces;
/// - each line but BORDER's, TABS' and TAB's followed by " disabled" when the widget is disabled,
///   " hidden" when it would stay hidden were its parent shown (Java's own isVisible(); a hidden
///   container that is no BORDER is left out with its widgets, as Java's walk leaves out a hidden
///   card) and " tip=<tool tip>" when it has one;
/// - line breaks as "\n"; the charts (LandingDispersionPlot, MonteCarloMetricPlot) give no line,
///   as Java's ChartPanel gives none.
[[nodiscard]] std::vector<std::string> monteCarloDialogWalk(const QWidget& root);

/// The walk @p walk of OpenRocket's dialog (the pins' SwingEntryPins), one line per entry in the
/// form of monteCarloDialogWalk()'s, an entry indented by two spaces per level of its parents;
/// the entry @p randomSeedEntry (the setup's seed field, whose random text the pins leave out)
/// with kWalkRandomSeed for its text.
[[nodiscard]] std::vector<std::string> monteCarloPinWalk(
    const std::vector<QtRocket::Test::SwingEntryPin>& walk,
    std::optional<std::size_t>                        randomSeedEntry = std::nullopt);

/// Whether @p dialog, open over the first simulation of the example @p design without Monte Carlo
/// settings, shows OpenRocket's @p setup: its title and modality, its walk, the parameter table's
/// rows (each cell's text, which are bold and editable), each row's help in the "Selected
/// parameter" box while it is selected (the first row is selected again afterwards) and the
/// distributions the row's editor offers (text, enabled, tool tip) with its selected one.
[[nodiscard]] testing::AssertionResult landingDispersionSetupMatchesPins(
    const LandingDispersionDialog& dialog, const QtRocket::Test::LandingDispersionSetupPin& setup,
    const QtRocket::Test::LandingDispersionDesignPin& design);

/// Whether @p dialog, the results dialog of OpenRocket's own result of a Monte Carlo golden case,
/// shows @p pin: its title and modality, its walk, for every landing body, selected in the body
/// combo box, the summary, the landing chart's model (title, subtitle, axis labels, each series'
/// name, points and whether the legend lists it) and what the chart draws of it (title, subtitle,
/// axis labels and legend, read back from the plot), and the run table (headers, header tool tips,
/// every cell in the model's order), and for every flight branch, selected in the metrics panel,
/// the metrics table (headers, tool tips, cells) and for every row, selected, its histogram and its
/// box plot (titles, subtitles, axis labels, legend, bins, box, markers and the interval's
/// opacity; the texts also as the chart draws them). The dialog's selections are left at the first
/// body, branch and row, its plot type at the histogram.
[[nodiscard]] testing::AssertionResult landingDispersionResultsMatchPins(
    const LandingDispersionResultsDialog&              dialog,
    const QtRocket::Test::LandingDispersionResultsPin& pin);

}  // namespace QtRocket::Gui::Test
