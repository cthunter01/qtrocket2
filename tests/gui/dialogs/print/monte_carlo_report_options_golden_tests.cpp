// The choice of the simulations of the Monte Carlo report (dialogs/print/
// MonteCarloReportOptionsDialog over its MonteCarloReportTableModel) against OpenRocket's own
// panel over the example "A simple model rocket", as the gui-pins family
// monte-carlo-report-options recorded it (MonteCarloReportOptionsPins.h): the panel's size, its
// columns and its button; then, as it opens and after each of the probe's steps (ticks with and
// without a setup dialog, a selection, "Configure...", settings that went), its rows, the state of
// the button, the selected row and the simulations chosen. MonteCarloReportTableModelTests.cpp and
// MonteCarloReportOptionsDialogTests.cpp hold what the table does not.
//
// One difference is expected: Java's refreshStatuses() clears the selection and so disables
// "Configure...", QtRocket's refresh() keeps both.

#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QCoreApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QModelIndexList>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/util/Error.h"
#include "RecordingSimulationDialogs.h"
#include "TestGuiServices.h"
#include "dialogs/print/MonteCarloReportOptionsPins.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Gui
{

namespace
{

using Action = Gui::Test::MonteCarloReportAction;
using Model  = MonteCarloReportTableModel;
using Gui::Test::expectSameLines;
using Gui::Test::monteCarloReportChosenNames;
using Gui::Test::MonteCarloReportColumnPin;
using Gui::Test::MonteCarloReportOptionsPins;
using Gui::Test::monteCarloReportOptionsPinsOrFail;
using Gui::Test::monteCarloReportResult;
using Gui::Test::monteCarloReportRowLines;
using Gui::Test::monteCarloReportSettings;
using Gui::Test::MonteCarloReportSimulationPin;
using Gui::Test::MonteCarloReportStatePin;
using Gui::Test::TestGuiServices;
using QtRocket::Test::GoldenExample;

using Lines = std::vector<std::string>;

using MonteCarloReportOptionsGolden = Gui::Test::GuiTest;

/// Gives the simulations of @p document the settings, and @p cache the results, the probe gave
/// them. Whether they are the pins' simulations.
[[nodiscard]] bool setUp(const OpenRocketDocument& document, LandingDispersionAnalysisCache& cache,
                         const std::vector<MonteCarloReportSimulationPin>& pins)
{
    const std::vector<std::shared_ptr<Simulation>> simulations = document.getSimulations();
    if (simulations.size() != pins.size())
    {
        ADD_FAILURE() << simulations.size() << " simulations, not " << pins.size();
        return false;
    }
    for (std::size_t i = 0; i < pins.size(); ++i)
    {
        const MonteCarloReportSimulationPin& pin        = pins[i];
        const std::shared_ptr<Simulation>&   simulation = simulations[i];
        EXPECT_EQ(simulation->getName(), pin.name);
        if (pin.runs.has_value())
        {
            simulation->setLandingDispersionSettings(monteCarloReportSettings(*pin.runs));
        }
        if (pin.cachedRuns.has_value())
        {
            cache.put(simulation, monteCarloReportResult(*pin.cachedRuns));
        }
    }
    return true;
}

/// The setup dialogs of the steps: each stores the settings of its step, if the step has some, and
/// is closed at once.
class SetupDialogs
{
public:
    explicit SetupDialogs(Gui::Test::RecordingSimulationDialogs& dialogs)
    {
        dialogs.whileShowingLandingDispersion(
            [this](QWidget* /*parent*/,
                   const SimulationDialogs::LandingDispersionRequest& request) {
                m_opened.push_back(request.simulation->getName());
                if (m_runs.has_value())
                {
                    request.simulation->setLandingDispersionSettings(
                        monteCarloReportSettings(*m_runs));
                }
                request.pauseBackgroundRuns(true);
                request.pauseBackgroundRuns(false);
            });
    }

    /// The run count of the settings the next one stores; nullopt for none.
    void setRuns(std::optional<int> runs) { m_runs = runs; }

    /// The simulations of the dialogs opened since the last call.
    [[nodiscard]] Lines takeOpened() { return std::exchange(m_opened, {}); }

private:
    std::optional<int> m_runs;
    Lines              m_opened;
};

void setTick(Model& model, int row, bool ticked)
{
    model.setData(model.index(row, Model::kIncludeColumn),
                  static_cast<int>(ticked ? Qt::Checked : Qt::Unchecked), Qt::CheckStateRole);
}

/// Does the step of @p state in @p dialog.
void doStep(const MonteCarloReportOptionsDialog& dialog, const MonteCarloReportStatePin& state)
{
    const int row = state.row.value_or(-1);
    switch (state.action)
    {
        case Action::OPEN:
            break;
        case Action::TICK:
            setTick(dialog.model(), row, true);
            break;
        case Action::UNTICK:
            setTick(dialog.model(), row, false);
            break;
        case Action::SELECT:
            dialog.table().setRowSelection(row);
            break;
        case Action::CONFIGURE:
            dialog.configureButton().click();
            break;
        case Action::REFRESH:
            dialog.model().simulationAt(row)->setLandingDispersionSettings(std::nullopt);
            dialog.model().refresh();
            break;
    }
    // The setup dialog opens in the next turn.
    QCoreApplication::processEvents();
}

/// The state of the button, the selected row and the simulations chosen, as lines of text.
[[nodiscard]] Lines factLines(bool configureEnabled, std::optional<int> selectedRow,
                              const Lines& chosen)
{
    Lines lines{configureEnabled ? "Configure enabled" : "Configure disabled",
                selectedRow.has_value() ? std::format("row {} selected", *selectedRow)
                                        : std::string("no row selected")};
    for (const std::string& name : chosen)
    {
        lines.push_back("chosen: " + name);
    }
    return lines;
}

/// @p first and @p second in one.
[[nodiscard]] Lines joined(Lines first, const Lines& second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

/// The state QtRocket must have where OpenRocket has @p pin: the same, but after a refresh.
[[nodiscard]] Lines expectedLines(const MonteCarloReportStatePin& pin)
{
    if (pin.action == Action::REFRESH)
    {
        // Java's fireTableDataChanged() clears the table's selection; QtRocket's row stays.
        EXPECT_EQ(factLines(pin.configureEnabled, pin.selectedRow, {}),
                  factLines(false, std::nullopt, {}));
        return joined(monteCarloReportRowLines(pin.rows), factLines(true, 3, pin.chosen));
    }
    return joined(monteCarloReportRowLines(pin.rows),
                  factLines(pin.configureEnabled, pin.selectedRow, pin.chosen));
}

/// @p dialog as it is.
[[nodiscard]] Lines linesOf(const MonteCarloReportOptionsDialog& dialog)
{
    const QModelIndexList rows = dialog.table().selectionModel()->selectedRows();
    return joined(
        monteCarloReportRowLines(dialog.model()),
        factLines(dialog.configureButton().isEnabled(),
                  rows.isEmpty() ? std::nullopt : std::optional<int>(rows.constFirst().row()),
                  monteCarloReportChosenNames(dialog.model())));
}

/// The names of the simulations @p state opened a setup dialog for: one, or none.
[[nodiscard]] Lines setupsOf(const MonteCarloReportStatePin& state)
{
    return state.setup.has_value() ? Lines{state.setup->simulation} : Lines{};
}

/// How a column's cells show their values, by the Java class of the column.
[[nodiscard]] std::string_view shownAs(std::string_view javaClass)
{
    if (javaClass == "java.lang.Boolean")
    {
        return "check box";
    }
    return javaClass == "java.lang.Integer" ? "text at the right" : "text";
}

/// The columns of the pins as they must open: "<name>: <width>, <how it shows>". A JTable gives
/// each column but "Include", which has its greatest width, the same share of what the preferred
/// widths leave; the width of "Simulation", which takes what the table's frame leaves, is not
/// compared.
[[nodiscard]] Lines expectedColumns(const std::vector<MonteCarloReportColumnPin>& pins)
{
    Lines lines;
    for (const MonteCarloReportColumnPin& pin : pins)
    {
        const int width =
            pin.maxWidth.value_or(pin.preferredWidth + MonteCarloReportOptionsDialog::kColumnShare);
        lines.push_back(std::format("{}: {}, {}", pin.name,
                                    pin.name == "Simulation" ? "the rest" : std::to_string(width),
                                    shownAs(pin.javaClass)));
    }
    return lines;
}

/// The columns of @p dialog's table in the same form.
[[nodiscard]] Lines columnsOf(const MonteCarloReportOptionsDialog& dialog)
{
    const Model& model = dialog.model();
    Lines        lines;
    for (int column = 0; column < model.columnCount(); ++column)
    {
        const QModelIndex cell      = model.index(0, column);
        const bool        checkable = model.flags(cell).testFlag(Qt::ItemIsUserCheckable);
        const bool        right     = cell.data(Qt::TextAlignmentRole).isValid();
        lines.push_back(std::format(
            "{}: {}, {}{}", QtStrings::toUtf8(model.headerData(column, Qt::Horizontal).toString()),
            column == Model::kSimulationColumn ? "the rest"
                                               : std::to_string(dialog.table().columnWidth(column)),
            checkable ? "check box" : "text", right ? " at the right" : ""));
    }
    return lines;
}

TEST_F(MonteCarloReportOptionsGolden, HasOpenRocketsTableAfterEveryStep)
{
    const MonteCarloReportOptionsPins* const pins = monteCarloReportOptionsPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const GoldenExample* const example = QtRocket::Test::findGoldenExample(pins->file);
    ASSERT_NE(example, nullptr);
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    LandingDispersionAnalysisCache cache;
    ASSERT_TRUE(setUp(*loaded->document, cache, pins->simulations));

    TestGuiServices services;
    // The goldens' preference: a motor's designation in the configurations' names.
    services.preferences().setMotorNameColumn(false);
    SetupDialogs                  setups(services.simulationDialogs());
    QWidget                       window;
    MonteCarloReportOptionsDialog dialog(services.services(), {.document = loaded->document.get(),
                                                               .window   = &window,
                                                               .cache    = &cache,
                                                               .pauseBackgroundRuns = {}});
    dialog.show();
    EXPECT_EQ(MonteCarloReportOptionsDialog::kPanelSize,
              QSize(pins->preferredWidth, pins->preferredHeight));
    EXPECT_EQ(QtStrings::toUtf8(dialog.configureButton().text()), pins->configure);
    expectSameLines(columnsOf(dialog), expectedColumns(pins->columns));
    ASSERT_EQ(pins->states.size(), 10U);
    for (const MonteCarloReportStatePin& state : pins->states)
    {
        SCOPED_TRACE(testing::Message()
                     << "step " << static_cast<int>(state.action) << " of row "
                     << state.row.value_or(-1) << " with " << setupsOf(state).size() << " setups");
        setups.setRuns(state.setup.has_value() ? state.setup->runs : std::nullopt);
        doStep(dialog, state);
        EXPECT_EQ(setups.takeOpened(), setupsOf(state));
        expectSameLines(linesOf(dialog), expectedLines(state));
    }
}

}  // namespace

}  // namespace QtRocket::Gui
