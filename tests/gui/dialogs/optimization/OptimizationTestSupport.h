#pragma once

// What the tests of the rocket optimizer's dialogs share (dialogs/optimization/): an example design
// as the Rocket optimization dialog sees it, its working copy and the copy's simulation modifiers;
// an example design to open the dialog over; the dialog's widgets as text, in the form of the walk
// of OpenRocket's dialog that the optimizer pins hold (OptimizerPins.h), and that walk as text.

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "goldens/SwingEntryPin.h"

class QWidget;

namespace QtRocket
{
class RocketComponent;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// An example design as the Rocket optimization dialog sees it, as the optimizer pins took it
/// (OptimizerPins.h): loaded and settled as the core's goldens load it
/// (QtRocket::Test::loadSettledGoldenExample()), its working copy (OpenRocketDocument::copy(),
/// settled) and the copy's simulation modifiers (DefaultSimulationModifierService::
/// getModifiers()). The copy goes before the loaded design, whose simulations' preferences its
/// own share.
struct OptimizationExample
{
    LoadedDocument                                   loaded;
    std::unique_ptr<OpenRocketDocument>              copy;
    std::vector<std::shared_ptr<SimulationModifier>> modifiers;

    /// The copy's first simulation (the dialog's simulation at first), or null.
    [[nodiscard]] const Simulation* firstSimulation() const;
    /// The copy's rocket.
    [[nodiscard]] const RocketComponent& rocket() const;
};

/// The example @p file of data/examples ("A simple model rocket.ork") as OptimizationExample;
/// nullopt, and a test failure, when it cannot be loaded or settled.
[[nodiscard]] std::optional<OptimizationExample> loadOptimizationExample(std::string_view file);

/// The modifier of @p modifiers of the component @p component whose English name is @p name
/// ("Length"); null, and a test failure, when there is none.
[[nodiscard]] std::shared_ptr<SimulationModifier> optimizationModifierOf(
    const std::vector<std::shared_ptr<SimulationModifier>>& modifiers,
    const RocketComponent& component, std::string_view name);

/// The design of the example @p file of data/examples ("A simple model rocket.ork"), loaded and
/// settled as the core's goldens load it (QtRocket::Test::loadSettledGoldenExample()), for the
/// Rocket optimization dialog (which makes its own working copy); null, and a test failure, when it
/// cannot be loaded or settled.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> loadOptimizationDesign(std::string_view file);

/// The widgets of the Rocket optimization dialog @p root (GeneralOptimizationDialog), in the order
/// of its layouts, one line each in the form of optimizationPinWalk()'s (the walk's kinds of
/// SwingEntryPin, Java's widgets: OpenRocket's walk leaves out the figure, here a widget with no
/// line):
/// - "LABEL <text>" (a QLabel), "BUTTON <text>" (a QPushButton), "TOGGLE <text>" (a checkable
///   QPushButton, with " selected" when it is checked), "CHECK <text>" (a QCheckBox, " selected"),
///   "COMBO <shown text> items=<item>|<item>... selected=<index>" (a QComboBox), "SPINNER <text>
///   value=<the binding's SI value, Java's Double.toString()> unit=<unit>" (a UnitSpinBox), "UNIT
///   <unit>" (a UnitSelector), "TABLE columns=<header>|<header>... rows=<count>" (a QTableView),
///   "TREE" (a QTreeView), "DESCRIPTION" (a DescriptionArea);
/// - a titled QGroupBox as "BORDER <title>" with the lines of its widgets indented by two spaces;
///   a QScrollArea's widget in its place;
/// - each line but BORDER's followed by " disabled" when the widget is disabled, " hidden" when it
///   would not be shown with @p root (QWidget::isVisibleTo(); OpenRocket's walk holds its hidden
///   widgets too) and " tip=<tool tip>" when it has one.
[[nodiscard]] std::vector<std::string> optimizationDialogWalk(const QWidget& root);

/// The walk of OpenRocket's dialog that the optimizer pins hold (OptimizerDialogStagePin::walk),
/// one line per entry in the form of optimizationDialogWalk()'s, an entry inside a BORDER indented
/// by two spaces per level.
[[nodiscard]] std::vector<std::string> optimizationPinWalk(
    const std::vector<QtRocket::Test::SwingEntryPin>& walk);

}  // namespace QtRocket::Gui::Test
