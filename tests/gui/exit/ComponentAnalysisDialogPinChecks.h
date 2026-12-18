#pragma once

// The component analysis dialog (dialogs/componentanalysis/: ComponentAnalysisDialog, its General
// tab ComponentAnalysisGeneralPanel with its three ComponentAnalysisTableModels, its Plot / Export
// tab ComponentAnalysisPlotExportPanel) against the pins of the gui-pins family component-analysis
// (QtRocket::Test::ComponentAnalysisDialogPins, componentanalysis/ComponentAnalysisDialogPins.h):
// what OpenRocket's dialog shows over an example design. Each function gives the differences, one
// text each, empty when QtRocket's dialog shows what OpenRocket's does. For the exit
// ComponentAnalysisExitGolden (component_analysis_exit_tests.cpp).
//
// What is compared, and how QtRocket's widgets give it:
// - the dialog: its title, its tabs' texts, the Close and OK buttons' texts and whether OK is
//   shown on the General tab, the General tab's labels (its QLabels in their order), the tables'
//   tabs and their tool tips, the tables' headers (the models' header data, HTML as Java writes
//   it) and their tool tips;
// - the General tab at a set of conditions: each condition row's spin box text and unit (the
//   UnitSpinBox and UnitSelector named after the row's property), Worst, the warnings (Java's
//   "No warnings." item is HTML: compared without its tags), the stage buttons (text, checked,
//   enabled), the configuration box's text, the reference length and area, the selected table's
//   tab; and every row of the three tables: each cell's text (Qt::DisplayRole; where the pins
//   give alternatives, any of them), the Component cell's hierarchy depth
//   (kHierarchyDepthRole) and whether it has an icon (Qt::DecorationRole), the bold cells
//   (Qt::FontRole), the striped cells (kStripedRole) and the drag table's backgrounds
//   (Qt::BackgroundRole: none where Java's is the table's own, else Java's colour within one in
//   each channel, ComponentAnalysisTableModel's documented conversion of the heat map);
// - the Plot / Export tab: the X axis box's items, its selection and tool tip, the Minimum,
//   Maximum and Step size spinners' texts, units and tool tips, the inner tabs, the plot tab's
//   presets (QtRocket's box shows them without the HTML of Java's, a documented difference) and
//   its rows (type, unit, axis, components), the export's variables (name with its HTML, tick,
//   unit, components) and its count label.

#include <string>
#include <vector>

namespace QtRocket::Test
{
struct CADialogFactsPin;
struct CADialogPlotExportPin;
struct CADialogSetPin;
}  // namespace QtRocket::Test

namespace QtRocket::Gui
{
class ComponentAnalysisDialog;
class ComponentAnalysisGeneralPanel;
class ComponentAnalysisPlotExportPanel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The differences found, one text each.
using CADialogDifferences = std::vector<std::string>;

/// @p dialog's own widgets against @p pin (see the top of this file).
[[nodiscard]] CADialogDifferences caDialogFactsDifferences(
    const ComponentAnalysisDialog& dialog, const QtRocket::Test::CADialogFactsPin& pin);

/// The General tab @p panel and its tables against the set @p pin, each difference named with
/// the set.
[[nodiscard]] CADialogDifferences caGeneralDifferences(const ComponentAnalysisGeneralPanel&  panel,
                                                       const QtRocket::Test::CADialogSetPin& pin);

/// The Plot / Export tab @p panel against @p pin.
[[nodiscard]] CADialogDifferences caPlotExportDifferences(
    const ComponentAnalysisPlotExportPanel&      panel,
    const QtRocket::Test::CADialogPlotExportPin& pin);

}  // namespace QtRocket::Gui::Test
