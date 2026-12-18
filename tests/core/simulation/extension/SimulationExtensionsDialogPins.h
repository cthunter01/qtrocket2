#pragma once

// The simulation extensions pins: what OpenRocket's simulation options tab (SimulationOptionsPanel:
// the list of a simulation's extensions with their Configure, Help and Delete buttons, and the
// "Copy extension" submenu of its "Add extension" menu) and its extension configurators show over
// the simulations of the example designs that hold extensions ("Simulation extensions" and
// "Simulation scripting"), and what the edits of the exit leave, which the gui-pins family
// "simulation-extensions" (tools/openrocket-gui-pins/simulation-extensions,
// SimulationExtensionsProbe; README.md, "simulation-extensions") writes into
// tests/data/goldens/gui/simulation-extensions/simulation-extensions.json. Test-only, Qt-free:
// QtRocket_test_support, for the exit SimulationExtensionsExitGolden (Milestone 7, run 4, part T3;
// tests/gui/exit/simulation_extensions_exit_tests.cpp) and the core's
// SimulationExtensionsDialogPinsGolden.
//
// The table holds, as Swing's widgets show it (texts, states, slider positions):
// - per design (ExtensionTabDesignPin) and simulation (ExtensionTabSimulationPin): the status, the
//   extensions (id, name, the configuration's entries in order: ExtensionTabExtensionPin), the
//   list's rows (the name and the buttons), the line shown without extensions, the "Copy
//   extension" submenu walked as the probe extension-menu walks a menu, and the dialog of each
//   row's Configure but a script's (ExtensionTabConfiguratorPin: its facts, its widgets in order,
//   the configuration after Close);
// - the edits of the exit on "Simulation extensions" (ExtensionTabStepPin): in three sessions, the
//   third simulation's Air-start and Roll Control configured, the first simulation's copy of the
//   third's Air-start, the second simulation's Roll Control deleted; after each, every
//   simulation's status and extensions and the edited simulation's rows and submenu.
// QtRocket's fixes are applied by the generator, with OpenRocket's values beside: the statuses of
// OpenRocket bug 136 (a simulation whose extensions are no longer the loaded design's is OUTDATED;
// javaStatus), the Roll Control slider positions of bugs 139 and 140 (javaPosition); "toolFixes"
// (ExtensionTabToolFixPin) lists the JSON pointers of those values by bug.

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Config.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// An entry of an extension's configuration: its key, its value's Java type ("String", "Double",
/// "Integer", "Long", "Boolean") and Java's text of the value.
struct ExtensionTabEntryPin
{
    std::string key;
    std::string type;
    std::string value;
};

/// An extension of a simulation.
struct ExtensionTabExtensionPin
{
    std::string                       id;
    std::string                       name;
    std::vector<ExtensionTabEntryPin> config;
};

/// The configuration @p entries as QtRocket's Config holds it (each value of its Java type), or an
/// error for a type or a text QtRocket's reader would not make.
[[nodiscard]] Result<Config> extensionTabConfig(const std::vector<ExtensionTabEntryPin>& entries);

/// A row of the list: the extension's name and which buttons it has.
struct ExtensionTabRowPin
{
    std::string name;
    bool        configure{false};
    bool        help{false};
    bool        remove{false};
};

/// A widget of a configurator's dialog, in its walk's order.
struct ExtensionTabWidgetPin
{
    /// "LABEL", "SPINNER", "UNIT", "SLIDER", "TEXT" or "BUTTON".
    std::string kind;
    /// The text of a label, unit selector, text field or button; a spinner's editor's text.
    std::string text;
    /// A spinner's model's value (Java's toString()).
    std::string value;
    /// A slider's range and position (QtRocket's, OpenRocket bug 139 fixed).
    int minimum{0};
    int maximum{0};
    int position{0};
    /// OpenRocket's position, where QtRocket's fix changes it.
    std::optional<int> javaPosition;
};

/// The dialog of a row's Configure.
struct ExtensionTabConfiguratorPin
{
    std::size_t row{0};
    std::string title;
    /// Java's Dialog.ModalityType ("APPLICATION_MODAL").
    std::string modality;
    /// The default button's text (nullopt: none).
    std::optional<std::string>         defaultButton;
    bool                               escape{false};
    bool                               resizable{false};
    std::vector<ExtensionTabWidgetPin> walk;
    std::vector<ExtensionTabEntryPin>  configAfterClose;
};

/// A simulation of a design, or of a step's state.
struct ExtensionTabSimulationPin
{
    std::size_t index{0};
    std::string name;
    /// QtRocket's status (OpenRocket bug 136 fixed): "LOADED" or "OUTDATED".
    std::string status;
    /// OpenRocket's status, where QtRocket's fix changes it.
    std::optional<std::string>            javaStatus;
    std::vector<ExtensionTabExtensionPin> extensions;
    /// The tab over the simulation (empty in a step's state: the step holds its own).
    std::vector<ExtensionTabRowPin> rows;
    /// The line shown without extensions (nullopt with some).
    std::optional<std::string> empty;
    /// The "Copy extension" submenu walked (each line indented by two spaces at least); empty
    /// without one.
    std::vector<std::string>                 copyMenu;
    std::vector<ExtensionTabConfiguratorPin> configurators;
};

/// An example design of the table.
struct ExtensionTabDesignPin
{
    /// "Simulation extensions" or "Simulation scripting".
    std::string                            name;
    std::string                            file;
    std::vector<ExtensionTabSimulationPin> simulations;

    /// The design's file: data/examples/<file>.
    [[nodiscard]] std::filesystem::path path() const;
};

/// What a step of the edits does.
enum class ExtensionTabAction
{
    /// A row's Configure, a spinner typed into, Close.
    CONFIGURE,
    /// An item of "Copy extension" (its configurator, if any, closed with Close).
    COPY,
    /// A row's Delete.
    REMOVE,
};

/// A step of the edits and the state after it.
struct ExtensionTabStepPin
{
    std::size_t        step{0};
    std::size_t        session{0};
    ExtensionTabAction action{ExtensionTabAction::CONFIGURE};
    /// The edited simulation's index.
    std::size_t simulation{0};
    /// The row of CONFIGURE and REMOVE.
    std::size_t row{0};
    /// The menu path of COPY ("Copy extension", the simulation, the extension).
    std::vector<std::string> path;
    /// CONFIGURE: the property of the spinner typed into, the text typed and its unit.
    std::string field;
    std::string text;
    std::string unit;
    /// The title of the dialog the step opened (nullopt: none).
    std::optional<std::string> dialog;
    /// CONFIGURE: the dialog after the typing.
    std::vector<ExtensionTabWidgetPin> walk;
    /// Every simulation after the step (no rows, submenu or dialogs).
    std::vector<ExtensionTabSimulationPin> simulations;
    /// The edited simulation's tab after the step.
    std::vector<ExtensionTabRowPin> rows;
    std::optional<std::string>      empty;
    std::vector<std::string>        copyMenu;
};

/// A fix the generator applied ("toolFixes"): the bug and the JSON pointers of the values it
/// changed, each of which holds OpenRocket's value beside QtRocket's ("java": javaStatus,
/// javaPosition).
struct ExtensionTabToolFixPin
{
    int                      bug{0};
    std::vector<std::string> entries;
};

/// The table.
struct SimulationExtensionsDialogPins
{
    int                                schemaVersion{0};
    std::string                        openrocketCommit;
    std::vector<ExtensionTabDesignPin> designs;
    /// The design the edits are made on.
    std::string                      editedDesign;
    std::vector<ExtensionTabStepPin> steps;
    /// The fixes of OpenRocket's bugs the generator applied, in its order (136, then 139).
    std::vector<ExtensionTabToolFixPin> toolFixes;

    /// The design named @p name, or null.
    [[nodiscard]] const ExtensionTabDesignPin* design(std::string_view name) const;
};

/// The table's file: tests/data/goldens/gui/simulation-extensions/simulation-extensions.json.
[[nodiscard]] std::filesystem::path simulationExtensionsDialogPinsPath();

/// The table, read once per process (an error when it is missing or malformed).
[[nodiscard]] const Result<SimulationExtensionsDialogPins>& simulationExtensionsDialogPins();

/// The table of @p document (simulation-extensions.json's contents).
[[nodiscard]] Result<SimulationExtensionsDialogPins> parseSimulationExtensionsDialogPins(
    const nlohmann::json& document);

}  // namespace QtRocket::Test
