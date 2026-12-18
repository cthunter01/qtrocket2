#pragma once

// The custom expressions dialog (dialogs/customexpression/: CustomExpressionDialog over
// CustomExpressionPanel, ExpressionBuilderDialog) and the types a run with custom expressions adds
// to the simulation dialog's plot and export tabs (dialogs/plot/SimulationPlotPanel,
// dialogs/simulation/SimulationExportPanel) against the pins of the gui-pins family
// custom-expressions (QtRocket::Test::CustomExpressionsDialogPins,
// simulation/customexpression/CustomExpressionsDialogPins.h): what OpenRocket's widgets show over
// the same design. Each function gives the differences, one text each, empty when QtRocket's
// widgets show what OpenRocket's do. For the exit CustomExpressionsExitGolden
// (custom_expressions_exit_tests.cpp).
//
// What is compared, and how QtRocket's widgets give it:
// - the dialog: its title, its modality (Java's MODELESS: not modal), its close operation (Java's
//   DISPOSE_ON_CLOSE: Qt::WA_DeleteOnClose), the rows panel's tool tip, and the buttons New
//   expression, Import and Close, their texts and tool tips (none: an empty tool tip);
// - each row: the labels' texts as shown (the name and the symbol with their spaces), the unit
//   selector's text and its group's units (a FixedUnitGroup's one unit), the Up, Down, Edit and
//   Delete buttons' tool tips and whether they are shown (a hidden one keeps its room, as Swing's);
// - the Expression Builder of a row: its title, its modality (Java's DOCUMENT_MODAL:
//   Qt::WindowModal), the labels' and the fields' texts, the LEDs (green for "OK"), their tool
//   tips, and Insert Operator, Insert Variable, Cancel and OK, their texts and whether they are
//   enabled;
// - the plot tab: the X axis box's items in their order (the order of Java's model, a HashSet's,
//   which DataTypeComboBox reproduces), its popup's groups with their items (the visible submenus
//   of the popup, which the check opens, as a click does, and closes) and the first Y row's box's
//   items;
// - the export tab: each row's name, tick and unit.

#include <string>
#include <vector>

namespace QtRocket::Test
{
struct CEDialogBuilderPin;
struct CEDialogDesignPin;
struct CEDialogFactsPin;
struct CEDialogRunPin;
}  // namespace QtRocket::Test

namespace QtRocket::Gui
{
class CustomExpressionDialog;
class CustomExpressionPanel;
class ExpressionBuilderDialog;
class SimulationExportPanel;
class SimulationPlotPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The differences found, one text each.
using CEDialogDifferences = std::vector<std::string>;

/// @p dialog's own widgets against @p pin.
[[nodiscard]] CEDialogDifferences ceDialogFactsDifferences(
    const CustomExpressionDialog& dialog, const QtRocket::Test::CEDialogFactsPin& pin);

/// The rows of @p panel against the rows of the design @p pin.
[[nodiscard]] CEDialogDifferences ceRowsDifferences(const CustomExpressionPanel&             panel,
                                                    const QtRocket::Test::CEDialogDesignPin& pin);

/// The Expression Builder @p builder of a row's expression against @p pin.
[[nodiscard]] CEDialogDifferences ceBuilderDifferences(
    const ExpressionBuilderDialog& builder, const QtRocket::Test::CEDialogBuilderPin& pin);

/// The plot tab @p panel of the run's simulation against the run @p pin.
[[nodiscard]] CEDialogDifferences cePlotTypesDifferences(const SimulationPlotPanel& panel,
                                                         const QtRocket::Test::CEDialogRunPin& pin);

/// The export tab @p panel of the run's simulation against the run @p pin.
[[nodiscard]] CEDialogDifferences ceExportRowsDifferences(
    const SimulationExportPanel& panel, const QtRocket::Test::CEDialogRunPin& pin);

}  // namespace QtRocket::Gui::Test
