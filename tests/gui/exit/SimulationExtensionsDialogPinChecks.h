#pragma once

// QtRocket's simulation options tab (its list of a simulation's extensions and its "Add
// extension" menu) and its extension configurators against the gui-pins family
// simulation-extensions (SimulationExtensionsDialogPins.h), for the exit
// SimulationExtensionsExitGolden (Milestone 7, run 4, part T3): each check gives the differences
// as lines, none when QtRocket shows what OpenRocket shows. Where QtRocket differs on purpose:
// - a script's row (the scripting and Java code extensions) has no Configure (QtRocket keeps and
//   saves them but never runs them, and has no configurator of them: the user's decision U-M7-1,
//   O-M7-9);
// - the table holds QtRocket's statuses and Roll Control slider positions (OpenRocket bugs 136,
//   139 and 140, fixed by the generator), which are compared as they are.

#include <span>
#include <string>
#include <vector>

namespace QtRocket
{
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Test
{
struct ExtensionTabConfiguratorPin;
struct ExtensionTabExtensionPin;
struct ExtensionTabRowPin;
struct ExtensionTabWidgetPin;
}  // namespace QtRocket::Test

namespace QtRocket::Gui
{
class SimulationExtensionConfiguratorDialog;
class SimulationOptionsPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// What differs, one line each.
using ExtensionTabDifferences = std::vector<std::string>;

/// The lines dialogWalk() (dialogs/simulation/SimulationDialogWalk.h) gives of a configurator's
/// configuration panel showing @p walk's widgets: "LABEL <text>", "SPINNER <text>", a unit as
/// "LABEL <unit>", "SLIDER <min>..<max> at <position>", a text field as "FIELD <text>"; the buttons
/// (Close, below the panel) left out.
[[nodiscard]] std::vector<std::string> extensionTabPanelLines(
    std::span<const QtRocket::Test::ExtensionTabWidgetPin> walk);

/// What differs between the widgets of @p dialog (its configuration panel, then its Close) and
/// @p walk.
[[nodiscard]] ExtensionTabDifferences configuratorWalkDifferences(
    const SimulationExtensionConfiguratorDialog&           dialog,
    std::span<const QtRocket::Test::ExtensionTabWidgetPin> walk);

/// What differs between @p dialog, as its Configure opened it, and @p pin: its title, modality
/// (application-modal), default button (Close), whether it is resizable, and its widgets.
[[nodiscard]] ExtensionTabDifferences configuratorDifferences(
    const SimulationExtensionConfiguratorDialog&       dialog,
    const QtRocket::Test::ExtensionTabConfiguratorPin& pin);

/// What differs between the list of @p panel and the pinned @p rows of the extensions
/// @p extensions (each row's name and buttons, a script's without Configure) and the line it shows
/// without extensions, @p empty ("" with extensions).
[[nodiscard]] ExtensionTabDifferences extensionRowsDifferences(
    const SimulationOptionsPanel& panel, std::span<const QtRocket::Test::ExtensionTabRowPin> rows,
    std::span<const QtRocket::Test::ExtensionTabExtensionPin> extensions, const std::string& empty);

/// What differs between the "Copy extension" submenu of @p panel's "Add extension" menu, walked
/// (menuWalk(), dialogs/simulation/SimulationExtensionMenuTestSupport.h: from its line "  MENU
/// [Copy extension] ..." to the end of the menu), and @p copyMenu (empty: the menu has none).
[[nodiscard]] ExtensionTabDifferences copyMenuDifferences(const SimulationOptionsPanel& panel,
                                                          std::span<const std::string>  copyMenu);

/// What differs between @p simulation's extensions and @p extensions: their number, and each one's
/// id, name and configuration (its keys in order, each value of the same type and value).
[[nodiscard]] ExtensionTabDifferences simulationExtensionsDifferences(
    const Simulation&                                         simulation,
    std::span<const QtRocket::Test::ExtensionTabExtensionPin> extensions);

}  // namespace QtRocket::Gui::Test
