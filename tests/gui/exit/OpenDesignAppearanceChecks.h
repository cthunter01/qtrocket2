#pragma once

// Two of Milestone 5's checks of the exit suite OpenDesignsExitGolden (open_designs_exit_tests.cpp,
// plan 12.6's E2) over a design opened in a window as the suite opens it (OpenDesignWindows.h):
// - the Appearance tab of every configuration dialog the appearance-panel pins hold of the design
//   (goldens/AppearancePanelPins.h: one per massive component and the design's mixed
//   multi-component edit), each opened as the user opens it (its components selected in the
//   component tree, Edit), against OpenRocket's (configdialog/AppearancePanelPinChecks.h, with
//   QtRocket's differences by design), and whether opening it changed the rocket;
// - the selection Edit > Select > Components of same color leaves for each component selected
//   alone, against OpenRocket's (OpenDesignsSameColorPins.h, from the probe
//   tools/openrocket-probes/same-color-selection).

#include <string>
#include <string_view>
#include <vector>

namespace QtRocket::Test
{
struct AppearancePanelDesignPin;
struct AppearancePanelPins;
}  // namespace QtRocket::Test

namespace QtRocket::Gui
{
class MainWindow;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The differences of the configuration dialogs of @p design (a design of the appearance-panel
/// pins @p pins) in @p window from OpenRocket's, empty when there are none: first the design's
/// components (their number, Java's class names, names and massive flags in tree order), then for
/// each dialog of the pins, in their order, opened as OpenRocket's probe opened it (with
/// rememberPreviousTab false: ComponentConfigDialog::forgetPreviousDialogs() first, so the first
/// tab is selected, and tab 1 for a mixed multi-component edit) through the window as the user
/// opens it (its component, then the others of a multi-component edit, selected in the tree, then
/// Edit), the dialog's main and other components, and appearanceDialogDifferences() with the
/// design's expectations (the refused decals of kAppearanceRefusedDecalDesigns and QtRocket's
/// texture items: "<none>" and the design's decal list) and whether opening it changed the
/// rocket's modification id; the dialog is then cancelled, which must close it.
[[nodiscard]] std::string appearanceTabDifferences(
    const MainWindow& window, const QtRocket::Test::AppearancePanelPins& pins,
    const QtRocket::Test::AppearancePanelDesignPin& design);

/// The same-colour selections of @p window's design, one line per component in tree order (the
/// Rocket at 0): the component selected alone in the component tree, "<index>: disabled" when the
/// Edit menu's Components of same color is disabled then, else "<index>:" followed by the tree
/// indices of the components the action selects, in the order of the selection.
[[nodiscard]] std::vector<std::string> sameColorSelectionLines(const MainWindow& window);

/// The lines of sameColorSelectionLines() OpenRocket gives for @p design, a design of the
/// appearance-panel pins (its components in tree order with OpenRocket's massive flags), whose
/// same-colour groups are @p groups (a SameColorGroupsPin's: tree indices separated by spaces,
/// groups by " | "): a component OpenRocket does not count as massive disables the action
/// (RocketActions.SelectSameColorAction: enabled for one massive component); a massive one selects
/// itself, then the rest of its group in tree order. A massive component in no group, or an index
/// of no component, gives a line saying so.
[[nodiscard]] std::vector<std::string> expectedSameColorSelectionLines(
    const QtRocket::Test::AppearancePanelDesignPin& design, std::string_view groups);

}  // namespace QtRocket::Gui::Test
