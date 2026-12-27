#pragma once

// The SVG Export Options dialog (dialogs/SvgOptionsDialog) and its options (dialogs/
// SvgOptionPanel) as text, widget by widget in Java's order, for the tests that compare them with
// OpenRocket's dialog: line by line with the Java source (SvgOptionsDialogTests.cpp,
// SvgOptionPanelTests.cpp) and with the walk of OpenRocket's own dialog in the gui-pins family
// svg-options-dialog (SvgOptionsDialogPins.h; svg_options_dialog_golden_tests.cpp).

#include <string>
#include <vector>

namespace QtRocket::Gui
{
class SvgOptionPanel;
class SvgOptionsDialog;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The widgets of @p panel in the order Java's SVGOptionPanel adds them, a line each:
/// - a label as "LABEL <text>";
/// - a colour button as "COLOR <red>,<green>,<blue>,<alpha>", the colour it shows;
/// - a spin box as "SPINNER <text>", the value in its unit as the field shows it;
/// - a unit selector as "UNIT <symbol>", the unit selected;
/// - a check box as "CHECK <text> selected=<true|false>".
/// Each line ends with " disabled" when the widget is disabled and " tip=<tool tip>" when it has
/// a tool tip, as dialogs/simulation/SimulationDialogWalk.h's lines do.
[[nodiscard]] std::vector<std::string> svgOptionPanelLines(const SvgOptionPanel& panel);

/// The rows of @p dialog's component tree, from the Rocket down in the tree's order, a line each:
/// "TREE <two spaces per level below the Rocket><name>", then " disabled" for a component the
/// dialog does not offer and " selected" for a selected one.
[[nodiscard]] std::vector<std::string> svgOptionsTreeLines(const SvgOptionsDialog& dialog);

/// The names of the components selected in @p dialog's tree, in the order they were selected
/// (what OK answers): "SELECTED <name> | <name>...", "SELECTED" alone for none.
[[nodiscard]] std::string svgOptionsSelectionLine(const SvgOptionsDialog& dialog);

/// @p dialog from the top, a line each:
/// - "TITLE <the window title>" and "MODAL <true|false>" (modal to the application or not);
/// - svgOptionPanelLines() of its options;
/// - "TABS [<title>]... selected=<index>" of its tabs;
/// - svgOptionsTreeLines();
/// - "BUTTON <text>" for Select All, Select None, Cancel and OK, in that order, each with
///   " disabled" when it is;
/// - "DEFAULT <text>" for each push button of the dialog that Return would press (a default or
///   auto-default button; a colour button, which has no text, by its objectName), "DEFAULT none"
///   without one;
/// - "WIDTH >=600" when the dialog is at least SvgOptionsDialog::kMinimumWidth pixels wide, else
///   "WIDTH <600" (a dialog's size in pixels is the fonts': only the rule is compared);
/// - svgOptionsSelectionLine().
[[nodiscard]] std::vector<std::string> svgOptionsDialogLines(const SvgOptionsDialog& dialog);

}  // namespace QtRocket::Gui::Test
