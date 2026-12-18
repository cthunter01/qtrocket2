// The exit suite of Milestone 7's simulation extensions (plan section 14.6's GUI exits,
// SimulationExtensionsExitGolden; the tests-exit scout's E2 and T7b; Milestone 7 run 4, part T3):
// OpenRocket's example designs whose simulations hold extensions, each opened through File > Open
// of a New design's window (exit/OpenDesignWindows.h), as a user opens it, its simulations'
// settings dialogs opened with the Flight simulations tab's Edit and worked on as a user works
// (ScenarioInput.h: the buttons clicked, the fields typed into, the menu's items chosen), against
// OpenRocket's own tab and configurators over the same designs (the gui-pins family
// simulation-extensions, simulation/extension/SimulationExtensionsDialogPins.h, through
// SimulationExtensionsDialogPinChecks.h):
// - the simulation options tab over every simulation of "Simulation extensions" and "Simulation
//   scripting": the list's rows and buttons (a script's without Configure: QtRocket has no
//   configurator of a script, U-M7-1, O-M7-9), the line shown without extensions, the "Add
//   extension" menu (against the probe extension-menu's pins where it pins the simulation's menu,
//   dialogs/simulation/SimulationExtensionMenuPins.h; its "Copy extension" submenu against the
//   table) and the dialog of each row's Configure, closed with Escape as OpenRocket's closes with
//   it, which changes nothing; Cancel then leaves the design as it was;
// - the edits of "Simulation extensions", each session a settings dialog of its own (Edit, the
//   steps, OK): the third simulation's Air-start configured (its launch altitude typed) and its
//   Roll Control configured (its desired roll rate typed), the first simulation's "Copy extension"
//   of the third's Air-start, the second simulation's Roll Control deleted. After each step every
//   simulation's extensions are OpenRocket's (ids, names, configurations), the edited tab's rows
//   and "Copy extension" submenu OpenRocket's; after each session the statuses are the table's
//   (OpenRocket bug 136: the simulations whose extensions changed are OUTDATED, and OK asks to run
//   the edited one, which the test cancels; OpenRocket's stay as they were and run nothing);
//   then Edit > Undo three times and Edit > Redo three times, each giving the state of a session's
//   end (QtRocket's undoable simulation edits: OpenRocket's undo does not hold a simulation's
//   extensions); and Save as, the save opened again in windows of their own: the same extensions
//   and configurations, the same statuses;
// - "A simple model rocket" #1 (a fresh flight the GUI tests may fly) with an Air-start, a Stop
//   Simulation (its Stop Time typed as 1 s) and a CSV Save added through the "Add extension" menu,
//   run with the Run button on the window's executor (ManualSimulationExecutor: the run dialog's
//   job runs in its event loop): structure only (a fresh flight at OpenRocket's default step: no
//   value is pinned but what the extensions set): the flight starts at the air start's 100 m and
//   50 m/s with OpenRocket's warning that listeners modified it, lifts off and clears its rod at
//   once, and Stop Simulation ends it at the first step at or after 1 s, before the apogee; the
//   run is the only job of the executor; Stop Simulation's reports go to the extensions' output of
//   the windows (a CapturingExtensionOutput) and CSV Save's file into its CSV directory (the
//   test's), nothing to the standard output and no file of CSV Save's into the current directory
//   (OpenRocket's CSV Save writes there: QtRocket's output is injected, U-M7-9).
// Nothing else is asked, no Qt warning, no error report (GuiTest).
//
// The environment of the windows: exit/AnalysisExitSupport.h's AnalysisExitServices (a
// DesignFileEnvironment with the six component presets of the example designs over the bundled
// motors, its loading context's extensions those of the program over a CapturingExtensionOutput
// whose CSV directory is the test's, OpenRocket's built-in materials, the scripted questions, the
// design view's estimate off, the tests' executor running a job in the next turn of the event loop
// (only the flight's), and the application's simulation settings dialog).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <QDialog>
#include <QLabel>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/gui/configdialog/ConfigFields.h"
#include "QtRocket/gui/dialogs/extension/SimulationExtensionConfiguratorDialog.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionList.h"
#include "QtRocket/gui/dialogs/simulation/SimulationExtensionMenu.h"
#include "QtRocket/gui/dialogs/simulation/SimulationOptionsPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/simulation/SimulationPanel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightDataType.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/example/CSVSave.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "dialogs/extension/ExtensionConfiguratorTestSupport.h"
#include "dialogs/simulation/SimulationExtensionMenuPins.h"
#include "dialogs/simulation/SimulationExtensionMenuTestSupport.h"
#include "exit/AnalysisExitSupport.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "exit/SimulationExtensionsDialogPinChecks.h"
#include "simulation/extension/SimulationExtensionsDialogPins.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::ExtensionTabDifferences;
using QtRocket::Test::ExtensionTabAction;
using QtRocket::Test::ExtensionTabConfiguratorPin;
using QtRocket::Test::ExtensionTabDesignPin;
using QtRocket::Test::ExtensionTabSimulationPin;
using QtRocket::Test::ExtensionTabStepPin;
using QtRocket::Test::SimulationExtensionsDialogPins;
namespace Input    = Gui::Test::ScenarioInput;
namespace MenuPins = Gui::Test::SimulationExtensionMenuPins;

/// The designs of the table.
constexpr std::string_view kExtensionsExample = "Simulation extensions";
constexpr std::string_view kScriptingExample  = "Simulation scripting";

/// The table, or an empty one after a test failure.
[[nodiscard]] const SimulationExtensionsDialogPins& pins()
{
    static const SimulationExtensionsDialogPins   kEmpty;
    const Result<SimulationExtensionsDialogPins>& loaded =
        QtRocket::Test::simulationExtensionsDialogPins();
    if (!loaded.has_value())
    {
        ADD_FAILURE() << loaded.error().toString();
        return kEmpty;
    }
    return *loaded;
}

/// The design @p name of the table, or null after a test failure.
[[nodiscard]] const ExtensionTabDesignPin* pinnedDesign(std::string_view name)
{
    const ExtensionTabDesignPin* const design = pins().design(name);
    if (design == nullptr)
    {
        ADD_FAILURE() << "the table has no design " << name;
    }
    return design;
}

/// @p differences, one per line; "" when there are none.
[[nodiscard]] std::string joined(const ExtensionTabDifferences& differences)
{
    std::string text;
    for (const std::string& difference : differences)
    {
        text += difference + "\n";
    }
    return text;
}

/// @p differences, each line after @p prefix; "" when there are none.
[[nodiscard]] std::string prefixed(std::string_view               prefix,
                                   const ExtensionTabDifferences& differences)
{
    std::string text;
    for (const std::string& difference : differences)
    {
        text += std::format("{}: {}\n", prefix, difference);
    }
    return text;
}

/// The configurator a row's Configure opens: compared with @p pin, then closed with Escape as
/// OpenRocket's closes with it (pin.escape: GUIUtil.installEscapeCloseOperation()), else with
/// Close.
class CompareAndClose
{
public:
    CompareAndClose(const ExtensionTabConfiguratorPin& pin, std::string& problems) noexcept
      : m_pin(&pin), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += std::format("row {}: not a configurator\n", m_pin->row);
            shown.close();
            return;
        }
        *m_problems += prefixed(std::format("row {}'s configurator", m_pin->row),
                                Gui::Test::configuratorDifferences(*dialog, *m_pin));
        *m_problems += m_pin->escape
                           ? escapeToClose(*dialog)
                           : Gui::Test::closeWithClick(*dialog, dialog->closeButton(), "Close");
    }

private:
    /// Escape pressed in @p dialog, which must close it; what went wrong, or "" (a dialog Escape
    /// leaves open is closed with reject(), so that its event loop ends and the test goes on to
    /// fail).
    [[nodiscard]] std::string escapeToClose(QDialog& dialog) const
    {
        const QPointer<QDialog> alive(&dialog);
        QTest::keyClick(&dialog, Qt::Key_Escape);
        // Through a raw pointer: GCC's -Wnull-dereference flags QPointer's operator->.
        if (QDialog* const stillOpen = alive.data(); stillOpen != nullptr && stillOpen->isVisible())
        {
            stillOpen->reject();
            return std::format("row {}'s configurator stays open after Escape\n", m_pin->row);
        }
        return {};
    }

    const ExtensionTabConfiguratorPin* m_pin;
    std::string*                       m_problems;
};

/// The configurator a step's Configure opens: the step's text typed into its field (in its unit),
/// the dialog then compared with the step's walk, then Close.
class TypeIntoTheConfigurator
{
public:
    TypeIntoTheConfigurator(const ExtensionTabStepPin& step, std::string& problems) noexcept
      : m_step(&step), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += "not a configurator\n";
            shown.close();
            return;
        }
        if (QtStrings::toUtf8(dialog->windowTitle()) != m_step->dialog)
        {
            *m_problems +=
                std::format("the configurator \"{}\"\n", QtStrings::toUtf8(dialog->windowTitle()));
        }
        const ConfigFields::NumberWidgets row =
            Gui::Test::numberRowOf(*dialog, QtStrings::fromUtf8(m_step->field));
        if (row.spinBox != nullptr)
        {
            *m_problems += Input::typeValue(*row.spinBox, row.unitSelector, m_step->unit,
                                            m_step->text, m_step->field);
        }
        *m_problems += prefixed("the configurator after the typing",
                                Gui::Test::configuratorWalkDifferences(*dialog, m_step->walk));
        *m_problems += Gui::Test::closeWithClick(*dialog, dialog->closeButton(), "Close");
    }

private:
    const ExtensionTabStepPin* m_step;
    std::string*               m_problems;
};

/// A configurator that opens and is closed with Close: its title into @p title.
class CloseTheConfigurator
{
public:
    CloseTheConfigurator(std::string& title, std::string& problems) noexcept
      : m_title(&title), m_problems(&problems)
    {
    }

    void operator()(QWidget& shown) const
    {
        auto* const dialog = qobject_cast<SimulationExtensionConfiguratorDialog*>(&shown);
        if (dialog == nullptr)
        {
            *m_problems += "not a configurator\n";
            shown.close();
            return;
        }
        *m_title = QtStrings::toUtf8(dialog->windowTitle());
        *m_problems += Gui::Test::closeWithClick(*dialog, dialog->closeButton(), "Close");
    }

private:
    std::string* m_title;
    std::string* m_problems;
};

/// @p texts joined by " > ".
[[nodiscard]] std::string menuPath(const std::vector<std::string>& texts)
{
    std::string path;
    for (const std::string& text : texts)
    {
        path += (path.empty() ? "" : " > ") + text;
    }
    return path;
}

/// The step @p step made in @p panel (Configure, a "Copy extension" item, Delete); what went
/// wrong, or "".
[[nodiscard]] std::string makeTheStep(const SimulationOptionsPanel& panel,
                                      const ExtensionTabStepPin&    step)
{
    const SimulationExtensionList& list = panel.extensionList();
    if (step.action != ExtensionTabAction::COPY && step.row >= list.extensionCount())
    {
        return std::format("no row {}\n", step.row);
    }
    std::string problems;
    if (step.action == ExtensionTabAction::CONFIGURE)
    {
        QPushButton* const configure = list.configureButton(step.row);
        if (configure == nullptr)
        {
            return std::format("the row {} has no Configure\n", step.row);
        }
        const Gui::Test::NextModalDialog dialog{TypeIntoTheConfigurator(step, problems)};
        problems += Input::click(*configure, "Configure");
        if (!dialog.acted())
        {
            problems += "Configure opened no configurator\n";
        }
    }
    else if (step.action == ExtensionTabAction::COPY)
    {
        std::string title;
        std::string answered;
        problems += Gui::Test::chooseExtensionMenuItem(panel, menuPath(step.path),
                                                       CloseTheConfigurator(title, answered));
        problems += answered;
        if (title != step.dialog)
        {
            problems += std::format("the copy's configurator is \"{}\"\n", title);
        }
    }
    else
    {
        problems += Input::click(list.deleteButton(step.row), "Delete");
    }
    Input::settle();
    return problems;
}

/// What differs between @p document's simulations and @p simulations: their extensions and, with
/// @p statuses, their statuses.
[[nodiscard]] std::string simulationsProblems(
    const OpenRocketDocument& document, std::span<const ExtensionTabSimulationPin> simulations,
    bool statuses)
{
    if (document.getSimulationCount() != simulations.size())
    {
        return std::format("{} simulations\n", document.getSimulationCount());
    }
    std::string problems;
    for (const ExtensionTabSimulationPin& pin : simulations)
    {
        const std::shared_ptr<Simulation> simulation = document.getSimulation(pin.index);
        problems += joined(Gui::Test::simulationExtensionsDifferences(*simulation, pin.extensions));
        if (statuses && name(simulation->getStatus()) != pin.status)
        {
            problems += std::format("{} is {}, not {}\n", simulation->getName(),
                                    name(simulation->getStatus()), pin.status);
        }
    }
    return problems;
}

/// What differs in @p panel, the tab of the edited simulation, after @p step: the rows and the
/// "Copy extension" submenu.
[[nodiscard]] std::string tabAfterTheStepProblems(const SimulationOptionsPanel& panel,
                                                  const ExtensionTabStepPin&    step)
{
    const ExtensionTabSimulationPin& edited   = step.simulations.at(step.simulation);
    std::string                      problems = joined(Gui::Test::extensionRowsDifferences(
        panel, step.rows, edited.extensions, step.empty.value_or(std::string())));
    problems += joined(Gui::Test::copyMenuDifferences(panel, step.copyMenu));
    return problems;
}

/// The "Add extension" menu OpenRocket shows over the simulation @p index of the design @p design,
/// whose "Copy extension" submenu is @p copyMenu, without its Scripts submenu (U-M7-1, O-M7-9):
/// the probe extension-menu's pins of the four simulations it walked; for the others, its items
/// (the menu of "A simple model rocket", whose simulations hold no extension) and @p copyMenu.
[[nodiscard]] std::vector<std::string> expectedMenu(std::string_view design, std::size_t index,
                                                    std::span<const std::string> copyMenu)
{
    if (design == kExtensionsExample && index == 0)
    {
        return Gui::Test::withoutScriptsSubmenu(MenuPins::kMenuNoControlling);
    }
    if (design == kExtensionsExample && index == 1)
    {
        return Gui::Test::withoutScriptsSubmenu(MenuPins::kMenuActiveRollControl);
    }
    if (design == kExtensionsExample && index == 2)
    {
        return Gui::Test::withoutScriptsSubmenu(MenuPins::kMenuRollControlAndAirStart);
    }
    if (design == kScriptingExample && index == 0)
    {
        return Gui::Test::withoutScriptsSubmenu(MenuPins::kMenuScripting);
    }
    std::vector<std::string> lines =
        Gui::Test::withoutScriptsSubmenu(MenuPins::kMenuSimpleModelRocket);
    lines.insert(lines.end(), copyMenu.begin(), copyMenu.end());
    return lines;
}

/// The checks of the tab over the simulation @p pin of the design @p design (see the top of the
/// file), made in its settings dialog's Simulation options tab @p panel; what differs, or "".
class CheckTheTab
{
public:
    CheckTheTab(std::string_view design, const ExtensionTabSimulationPin& pin) noexcept
      : m_design(design), m_pin(&pin)
    {
    }

    std::string operator()(const SimulationOptionsPanel& panel) const
    {
        std::string problems = joined(Gui::Test::extensionRowsDifferences(
            panel, m_pin->rows, m_pin->extensions, m_pin->empty.value_or(std::string())));
        problems += joined(Gui::Test::copyMenuDifferences(panel, m_pin->copyMenu));
        if (Gui::Test::menuWalk(panel.extensionMenu()) !=
            expectedMenu(m_design, m_pin->index, m_pin->copyMenu))
        {
            problems += "the Add extension menu is not OpenRocket's\n";
        }
        const SimulationExtensionList& list = panel.extensionList();
        for (const ExtensionTabConfiguratorPin& configurator : m_pin->configurators)
        {
            QPushButton* const configure = configurator.row < list.extensionCount()
                                               ? list.configureButton(configurator.row)
                                               : nullptr;
            if (configure == nullptr)
            {
                problems += std::format("the row {} has no Configure\n", configurator.row);
                continue;
            }
            const Gui::Test::NextModalDialog dialog{CompareAndClose(configurator, problems)};
            problems += Input::click(*configure, "Configure");
            if (!dialog.acted())
            {
                problems +=
                    std::format("the row {}'s Configure opened nothing\n", configurator.row);
            }
            Input::settle();
        }
        // Escape changed no configuration.
        problems += joined(
            Gui::Test::simulationExtensionsDifferences(*list.simulation(), m_pin->extensions));
        return problems;
    }

private:
    std::string_view                 m_design;
    const ExtensionTabSimulationPin* m_pin;
};

/// The simulations of the edited design after each session of the edits: before the first (the
/// design's), then after each.
[[nodiscard]] std::vector<std::span<const ExtensionTabSimulationPin>> sessionStates(
    const ExtensionTabDesignPin& design)
{
    std::vector<std::span<const ExtensionTabSimulationPin>> states{design.simulations};
    const auto&                                             steps = pins().steps;
    for (std::size_t i = 0; i < steps.size(); ++i)
    {
        if (i + 1 == steps.size() || steps.at(i + 1).session != steps.at(i).session)
        {
            states.emplace_back(steps.at(i).simulations);
        }
    }
    return states;
}

/// The "Add extension" items of the flight: Launch conditions > Air-start (its configurator
/// closed), Simulation Conditions > Stop Simulation (its Stop Time typed as 1 s), then Reports >
/// CSV Save (no configurator: no dialog opens); the list then shows the three.
class AddTheFlightsExtensions
{
public:
    std::string operator()(const SimulationOptionsPanel& panel) const
    {
        std::string title;
        std::string answered;
        std::string problems = Gui::Test::chooseExtensionMenuItem(
            panel, "Launch conditions > Air-start", CloseTheConfigurator(title, answered));
        // The probe extension-menu: "dialog=[Air-start (100 m, 50 m/s)]".
        if (title != "Air-start (100 m, 50 m/s)")
        {
            problems += std::format("the Air-start's configurator is \"{}\"\n", title);
        }
        problems +=
            Gui::Test::chooseExtensionMenuItem(panel, "Simulation Conditions > Stop Simulation",
                                               Gui::Test::TypeTheStopTime("1", answered));
        problems += Gui::Test::chooseExtensionMenuItem(panel, "Reports > CSV Save", {});
        problems += answered;
        // An extension's name is its class's simple name unless it has one of its own (Java's
        // AbstractSimulationExtension): CSV Save's is "CSVSave".
        const SimulationExtensionList& list = panel.extensionList();
        if (list.extensionCount() != 3 ||
            list.nameLabel(0).text() != QStringLiteral("Air-start (100 m, 50 m/s)") ||
            list.nameLabel(1).text() != QStringLiteral("Stop Simulation") ||
            list.nameLabel(2).text() != QStringLiteral("CSVSave"))
        {
            problems +=
                "the list does not show the Air-start, the Stop Simulation and the CSV Save\n";
        }
        return problems;
    }
};

/// Whether @p warnings hold OpenRocket's warning that listeners modified the flight.
[[nodiscard]] bool holdsTheListenersWarning(const WarningSet& warnings)
{
    const std::string wanted = Warning::kListenersAffected.toString();
    for (const std::vector<const Warning*>& list :
         {warnings.criticalWarnings(), warnings.normalWarnings(), warnings.informationalWarnings()})
    {
        for (const Warning* const warning : list)
        {
            if (warning->toString() == wanted)
            {
                return true;
            }
        }
    }
    return false;
}

/// The time by which an air start's liftoff and launch rod clearance come: the rocket starts at
/// 50 m/s.
constexpr double kAirStartEvents = 0.5;

/// How much longer than the options' time step a step of the RK steppers can be: one twentieth,
/// when the step is drawn out to a scheduled event that close
/// (AbstractRkSimulationStepper::computeTimeStep(), Java's AbstractRKSimulationStepper: every
/// other limit only shortens it).
constexpr double kLongestStep = 1.0 + (1.0 / 20.0);

/// What is wrong with the flight of @p simulation, an Air-start and a Stop Simulation at 1 s of
/// "A simple model rocket" #1, or "": up to date, one branch, its first row at the air start's
/// 100 m and 50 m/s with OpenRocket's warning that listeners modified the flight, its liftoff and
/// launch rod clearance within the first half second, and its end at the first step at or after
/// 1 s (Stop Simulation ends the flight after the step that reaches its time: no later than one
/// step, kLongestStep times the options' time step, after 1 s), before the apogee and without a
/// ground hit. Structure only: no value of the fresh flight but what the extensions set.
[[nodiscard]] std::string airStartAndStopProblems(Simulation& simulation)
{
    if (simulation.getStatus() != Simulation::Status::UPTODATE)
    {
        return std::format("the simulation is {}\n", name(simulation.getStatus()));
    }
    const std::shared_ptr<FlightData>& data = simulation.getSimulatedData();
    if (data == nullptr || data->getBranchCount() != 1 || data->getBranch(0).getLength() == 0)
    {
        return "the run left no flight of one branch\n";
    }
    const FlightDataBranch& branch = data->getBranch(0);
    std::string             problems;
    const double            altitude =
        branch.getByIndex(FlightDataType::builtin(FlightDataTypeId::TYPE_ALTITUDE), 0)
            .value_or(std::nan(""));
    const double velocity =
        branch.getByIndex(FlightDataType::builtin(FlightDataTypeId::TYPE_VELOCITY_TOTAL), 0)
            .value_or(std::nan(""));
    if (!(std::abs(altitude - 100.0) < 1e-9) || !(std::abs(velocity - 50.0) < 1e-9))
    {
        problems += std::format("the flight starts at {} m and {} m/s\n", altitude, velocity);
    }
    if (!holdsTheListenersWarning(data->getWarningSet()))
    {
        problems += "no warning that listeners modified the flight\n";
    }
    // Started in the air at 50 m/s, the rocket lifts off and clears its rod at once.
    const FlightEvent* const liftoff = branch.getFirstEvent(FlightEvent::Type::LIFTOFF);
    const FlightEvent* const rod     = branch.getFirstEvent(FlightEvent::Type::LAUNCHROD);
    if (liftoff == nullptr || rod == nullptr || liftoff->getTime() > kAirStartEvents ||
        rod->getTime() > kAirStartEvents)
    {
        problems += "no liftoff and launch rod clearance within the first half second\n";
    }
    const FlightEvent* const end    = branch.getLastEvent(FlightEvent::Type::SIMULATION_END);
    const double             latest = 1.0 + (kLongestStep * simulation.getOptions().getTimeStep());
    if (end == nullptr || end->getTime() < 1.0 || end->getTime() > latest + 1e-9)
    {
        problems += std::format("no end between 1 and {} s\n", latest);
    }
    if (branch.getLastEvent(FlightEvent::Type::APOGEE) != nullptr ||
        branch.getLastEvent(FlightEvent::Type::GROUND_HIT) != nullptr)
    {
        problems += "an apogee or a ground hit\n";
    }
    return problems;
}

/// What is wrong with the lines @p lines Stop Simulation reported, or "": it started and it
/// stopped.
[[nodiscard]] std::string stopReportProblems(const std::vector<std::string>& lines)
{
    bool started = false;
    bool stopped = false;
    for (const std::string& line : lines)
    {
        started = started || line == "Simulation starting.";
        stopped = stopped || line.starts_with("Stopping simulation, step=");
    }
    std::string problem;
    if (!started || !stopped)
    {
        problem = "Stop Simulation's reports are not in the output\n";
    }
    return problem;
}

/// The names of the files of @p directory that CSV Save would create there ("simulation-NNN.csv",
/// CSVSave::fileName()), sorted.
[[nodiscard]] std::vector<std::string> csvFilesIn(const std::filesystem::path& directory)
{
    std::vector<std::string> names;
    std::error_code          error;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, error))
    {
        const std::string file = pathToUtf8(entry.path().filename());
        if (file.starts_with("simulation-") && file.ends_with(".csv"))
        {
            names.push_back(file);
        }
    }
    std::ranges::sort(names);
    return names;
}

/// What is wrong with what CSV Save wrote into the windows' CSV directory @p directory, or "": its
/// one file, "simulation-001.csv", beginning with its header line and holding rows after it.
[[nodiscard]] std::string csvSaveProblems(const std::filesystem::path& directory)
{
    std::string problem;
    if (csvFilesIn(directory) != std::vector<std::string>{CSVSave::fileName(1)})
    {
        problem = "CSV Save did not write its one file into the CSV directory\n";
        return problem;
    }
    const Result<std::string> text = readTextFile(directory / CSVSave::fileName(1));
    const std::string         header(CSVSave::kHeader);
    if (!text.has_value() || !text->starts_with(header + "\n") || text->size() <= header.size() + 1)
    {
        problem = "CSV Save's file is not its header and rows\n";
    }
    return problem;
}

/// The fixture: the windows of the application over AnalysisExitServices (CSV Save's files in a
/// directory of the test's own), a design opened through
/// File > Open of a New design's window (open()).
class SimulationExtensionsExitGolden : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The windows (with the documents) go before the services.
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens @p file through File > Open of a New design's window and returns the window it opened
    /// in; null (with a test failure) when none opened.
    MainWindow* open(const std::filesystem::path& file)
    {
        m_services = std::make_unique<Gui::Test::AnalysisExitServices>(
            Gui::Test::AnalysisExitOptions{.csvDirectory = m_csvDirectory.path()});
        m_windows = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        return m_windows->openThroughFileOpen(file, m_services->prompts());
    }

    /// The tab over every simulation of the design @p name (see the top of the file); what
    /// differs, or "".
    [[nodiscard]] std::string tabProblems(std::string_view name)
    {
        const ExtensionTabDesignPin* const design = pinnedDesign(name);
        if (design == nullptr)
        {
            return "no design";
        }
        const MainWindow* const window = open(design->path());
        if (window == nullptr)
        {
            return "the design did not open";
        }
        std::string problems;
        for (const ExtensionTabSimulationPin& pin : design->simulations)
        {
            const std::shared_ptr<Simulation> simulation =
                window->document().getSimulation(pin.index);
            if (const std::string tab =
                    Gui::Test::settingsSession(*window, simulation, CheckTheTab(name, pin),
                                               Gui::Test::SettingsSessionEnd::CANCEL);
                !tab.empty())
            {
                problems += std::format("{}: {}", pin.name, tab);
            }
        }
        // Nothing changed: no question, no run, the statuses OpenRocket's.
        if (!window->document().isSaved() || window->isWindowModified())
        {
            problems += "the design is modified\n";
        }
        if (!prompts().runSimulationsQuestions().empty())
        {
            problems += "a run was asked for\n";
        }
        problems += simulationsProblems(window->document(), design->simulations, true);
        return problems;
    }

    /// The edits of the table (see the top of the file) on @p window, the design of the edits;
    /// what went wrong, or "". Each session's OK asks to run its simulation (OUTDATED: OpenRocket
    /// bug 136), which the test cancels.
    [[nodiscard]] std::string editProblems(const MainWindow& window)
    {
        std::string problems;
        const auto& steps = pins().steps;
        std::size_t next  = 0;
        while (next < steps.size())
        {
            const std::size_t first = next;
            while (next < steps.size() && steps.at(next).session == steps.at(first).session)
            {
                ++next;
            }
            const std::span<const ExtensionTabStepPin> sessionSteps(
                std::next(steps.begin(), static_cast<std::ptrdiff_t>(first)),
                std::next(steps.begin(), static_cast<std::ptrdiff_t>(next)));
            const std::shared_ptr<Simulation> simulation =
                window.document().getSimulation(sessionSteps.front().simulation);
            const std::size_t asked = prompts().runSimulationsQuestions().size();
            prompts().answerRunSimulations(
                UserPrompts::RunSimulationsAnswer{.cancelled = true, .allSuccessful = false});
            problems +=
                Gui::Test::settingsSession(window, simulation, SessionOfSteps(window, sessionSteps),
                                           Gui::Test::SettingsSessionEnd::OK);
            problems += sessionEndProblems(window, *simulation, sessionSteps.back(), asked);
        }
        return problems;
    }

    /// The steps of one session, each followed by its checks.
    class SessionOfSteps
    {
    public:
        SessionOfSteps(const MainWindow&                    window,
                       std::span<const ExtensionTabStepPin> steps) noexcept
          : m_window(&window), m_steps(steps)
        {
        }

        std::string operator()(const SimulationOptionsPanel& panel) const
        {
            std::string problems;
            for (const ExtensionTabStepPin& step : m_steps)
            {
                std::string stepProblems = makeTheStep(panel, step);
                stepProblems += tabAfterTheStepProblems(panel, step);
                stepProblems += simulationsProblems(m_window->document(), step.simulations, false);
                if (!stepProblems.empty())
                {
                    problems += std::format("the step {}: {}", step.step, stepProblems);
                }
            }
            return problems;
        }

    private:
        const MainWindow*                    m_window;
        std::span<const ExtensionTabStepPin> m_steps;
    };

    /// What is wrong after a session whose last step is @p last, on @p simulation of @p window,
    /// @p asked run questions before it: the statuses are the step's, and OK asked to run the
    /// simulation alone (it is OUTDATED: OpenRocket bug 136).
    [[nodiscard]] std::string sessionEndProblems(const MainWindow&          window,
                                                 const Simulation&          simulation,
                                                 const ExtensionTabStepPin& last,
                                                 std::size_t                asked) const
    {
        std::string problems  = simulationsProblems(window.document(), last.simulations, true);
        const auto& questions = prompts().runSimulationsQuestions();
        if (questions.size() != asked + 1 ||
            questions.back().simulationNames !=
                QStringList{QtStrings::fromUtf8(simulation.getName())})
        {
            problems +=
                std::format("OK of the session of the step {} did not ask to run {} alone\n",
                            last.step, simulation.getName());
        }
        if (window.document().isSaved() || !window.isWindowModified())
        {
            problems +=
                std::format("the session of the step {} left the design unmodified\n", last.step);
        }
        return problems;
    }

    /// What follows the edits (editsThen()).
    enum class AfterTheEdits
    {
        UNDO_AND_REDO,
        SAVE_AND_REOPEN,
    };

    /// The design of the edits opened, the edits made (editProblems()), then undone and redone
    /// (undoRedoProblems()) or saved and opened again (saveAndReopenProblems()), as @p after says;
    /// what went wrong, or "".
    [[nodiscard]] std::string editsThen(AfterTheEdits after)
    {
        const ExtensionTabDesignPin* const design = pinnedDesign(pins().editedDesign);
        if (design == nullptr)
        {
            return "no design";
        }
        const MainWindow* const window = open(design->path());
        if (window == nullptr)
        {
            return "the design did not open";
        }
        std::string problems = editProblems(*window);
        problems += after == AfterTheEdits::UNDO_AND_REDO ? undoRedoProblems(*window, *design)
                                                          : saveAndReopenProblems(*window);
        return problems;
    }

    /// Edit > Undo once per session of the edits on @p window, then Edit > Redo as often, each
    /// giving the extensions and statuses of a session's end (@p design: the edited design); what
    /// went wrong, or "".
    [[nodiscard]] static std::string undoRedoProblems(const MainWindow&            window,
                                                      const ExtensionTabDesignPin& design)
    {
        const std::vector<std::span<const ExtensionTabSimulationPin>> states =
            sessionStates(design);
        std::string problems;
        for (std::size_t k = states.size() - 1; k-- > 0;)
        {
            problems += Input::triggerAction(window.menus().undoAction(), "Edit > Undo");
            Input::settleAndDelete();
            if (const std::string state =
                    simulationsProblems(window.document(), states.at(k), true);
                !state.empty())
            {
                problems += std::format("after the undo back to the session {}: {}", k, state);
            }
        }
        for (std::size_t k = 1; k < states.size(); ++k)
        {
            problems += Input::triggerAction(window.menus().redoAction(), "Edit > Redo");
            Input::settleAndDelete();
            if (const std::string state =
                    simulationsProblems(window.document(), states.at(k), true);
                !state.empty())
            {
                problems += std::format("after the redo of the session {}: {}", k, state);
            }
        }
        return problems;
    }

    /// Save as of @p window with its flights (the storage option the chooser offers), then the
    /// save opened again through File > Open in windows of their own: the same extensions,
    /// configurations and statuses as the edits left (the last step's); what differs, or "".
    [[nodiscard]] std::string saveAndReopenProblems(const MainWindow& window) const
    {
        const std::filesystem::path saved = directory().resolve("saved.ork");
        prompts().answerDesignInformation();
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = saved, .directory = saved.parent_path(), .saveSimulationData = true});
        std::string problems =
            Input::triggerAction(window.menus().saveAsAction(), "File > Save as");
        Input::settleAndDelete();
        if (!window.document().isSaved())
        {
            problems += "Save as left the design modified\n";
        }
        Gui::Test::OpenDesignWindows reopened(services().services());
        const MainWindow* const      again = reopened.openThroughFileOpen(saved, prompts());
        if (again == nullptr)
        {
            return problems + "the save did not open\n";
        }
        if (const std::string state =
                simulationsProblems(again->document(), pins().steps.back().simulations, true);
            !state.empty())
        {
            problems += "the save opened again: " + state;
        }
        return problems;
    }

    /// The flight of "A simple model rocket" #1 with an Air-start and a Stop Simulation (see the
    /// top of the file); what went wrong, or "".
    [[nodiscard]] std::string flightProblems()
    {
        const MainWindow* const window =
            open(QtRocket::Test::dataDir() / "examples" / "A simple model rocket.ork");
        if (window == nullptr)
        {
            return "the design did not open";
        }
        const std::shared_ptr<Simulation> simulation = window->document().getSimulation(0);
        // OK asks to run the changed simulation: cancelled, the Run button runs it.
        prompts().answerRunSimulations(
            UserPrompts::RunSimulationsAnswer{.cancelled = true, .allSuccessful = false});
        std::string problems = Gui::Test::settingsSession(
            *window, simulation, AddTheFlightsExtensions(), Gui::Test::SettingsSessionEnd::OK);
        const auto& extensions = simulation->getSimulationExtensions();
        if (extensions.size() != 3 ||
            extensions.at(1)->getConfig().getInt("stopTime") != std::optional<std::int32_t>(1) ||
            extensions.at(2)->getId() != CSVSave::kId)
        {
            return problems +
                   "the simulation does not hold the Air-start, the Stop at 1 s and the CSV Save\n";
        }
        prompts().answerRunSimulationsWith(Gui::Test::RunDialogWithSafetyNet(prompts()));
        const std::vector<std::string> before = csvFilesIn(std::filesystem::current_path());
        testing::internal::CaptureStdout();
        problems +=
            Gui::Test::clickForSimulation(*window, simulation, &SimulationPanel::runButton, "Run");
        // The Run button's job alone ran: OK's run was cancelled before anything was submitted.
        if (services().executor().submittedJobs().size() != 1 ||
            !services().executor().waitingJobs().empty())
        {
            problems += std::format("{} jobs submitted, {} waiting\n",
                                    services().executor().submittedJobs().size(),
                                    services().executor().waitingJobs().size());
        }
        if (const std::string printed = testing::internal::GetCapturedStdout(); !printed.empty())
        {
            problems += "the run printed to the standard output\n";
        }
        if (csvFilesIn(std::filesystem::current_path()) != before)
        {
            problems += "the run wrote CSV Save's file into the current directory\n";
        }
        problems += csvSaveProblems(csvDirectory().path());
        problems += airStartAndStopProblems(*simulation);
        problems += stopReportProblems(services().extensionOutput().lines());
        return problems;
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] const Gui::Test::AnalysisExitServices& services() const { return *m_services; }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }
    [[nodiscard]] const QtRocket::Test::TempDir& csvDirectory() const noexcept
    {
        return m_csvDirectory;
    }

private:
    QtRocket::Test::TempDir                          m_directory;
    QtRocket::Test::TempDir                          m_csvDirectory;
    std::unique_ptr<Gui::Test::AnalysisExitServices> m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows>    m_windows;
};

// ------------------------------------------------------------------------------------- the tabs

TEST_F(SimulationExtensionsExitGolden, TheTabOverEachSimulationOfSimulationExtensionsIsOpenRockets)
{
    EXPECT_EQ(tabProblems(kExtensionsExample), "");
}

TEST_F(SimulationExtensionsExitGolden, TheTabOverEachSimulationOfSimulationScriptingIsOpenRockets)
{
    // The scripts' rows without Configure (U-M7-1, O-M7-9).
    EXPECT_EQ(tabProblems(kScriptingExample), "");
}

// ------------------------------------------------------------------------------------ the edits

// The edits are OpenRocket's (the table's steps, with QtRocket's fix of OpenRocket bug 136); their
// undo and redo follow QtRocket's own rule, not OpenRocket's (whose undo history does not hold a
// simulation's extensions): the simulations' edits are undoable (Milestone 4's
// simulation/SimulationEditing), each Edit > Undo and Edit > Redo giving back the state a settings
// session ended with.
TEST_F(SimulationExtensionsExitGolden, TheEditsAreOpenRocketsAndEachUndoAndRedoRestoresASession)
{
    EXPECT_EQ(editsThen(AfterTheEdits::UNDO_AND_REDO), "");
}

TEST_F(SimulationExtensionsExitGolden, TheEditsAreSavedAndOpenAgain)
{
    EXPECT_EQ(editsThen(AfterTheEdits::SAVE_AND_REOPEN), "");
}

// ----------------------------------------------------------------------------------- the flight

TEST_F(SimulationExtensionsExitGolden,
       AnAirStartAStopSimulationAndACsvSaveAddedThroughTheMenuFlyQuietly)
{
    EXPECT_EQ(flightProblems(), "");
}

}  // namespace

}  // namespace QtRocket::Gui
