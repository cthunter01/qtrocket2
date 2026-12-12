#pragma once

// The optimizer pins: what OpenRocket's optimization services give and what its Rocket
// optimization dialog (GeneralOptimizationDialog) shows of them, which the gui-pins family
// "optimizer" (tools/openrocket-gui-pins/optimizer, OptimizerModifiersProbe and
// OptimizerDialogProbe; README.md, "optimizer") writes into
// tests/data/goldens/gui/optimizer/optimizer.json. Test-only, Qt-free: QtRocket_test_support, for
// the core's services (Milestone 7, run 2, part O4), the dialog of run 3 and the exit
// OptimizerExitGolden of run 4.
//
// The table holds:
// - "designs": the simulation modifiers of each of the 16 example designs, loaded and settled as
//   the goldens load them (GoldenExamples.h), the modifiers of its copy
//   (OpenRocketDocument::copy(), as the dialog asks for them), in the services' order
//   (OptimizerModifierPin);
// - "parameters": the nine optimizable parameters in the services' order, their names with the
//   default units (DefaultUnitsGuard: "Stability (cm)");
// - "dialogs": the dialog over three examples ("A simple model rocket", "Two stage high power
//   rocket", "Pods--airframes and winglets"): its walk (SwingEntryPin) and its modifier tree
//   (OptimizerTreeNodePin, every node of the tree's model in pre-order, shown or not), then the
//   same after the first, the second and the last modifier of the tree were selected and added
//   with the button "Add" and the table's first row selected, with the table's rows.
//
// QtRocket fixes OpenRocket bug 167 (a negative value's default range): a modifier whose range the
// fix changes holds QtRocket's minimum and maximum, with OpenRocket's in javaMin and javaMax, and
// "toolFixes" names the changed values (the generator applies the fix).

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Test
{

/// A simulation modifier of an example design.
struct OptimizerModifierPin
{
    /// The child indices from the rocket down to the component (empty for the rocket).
    std::vector<int> path;
    /// The component's name and Java class ("NoseCone": className() of its ComponentKind).
    std::string component;
    std::string className;
    /// The translation keys of the name and the description (the key followed by ".desc").
    std::string key;
    std::string descriptionKey;
    /// The English name and description.
    std::string name;
    std::string description;
    /// The unit group, and its name in the table (Java's UnitGroup field without "UNITS_").
    UnitGroupId unitGroup{UnitGroupId::NONE};
    std::string unitGroupName;
    /// QtRocket's range: OpenRocket's but where the fix of bug 167 changes it (javaMin, javaMax).
    double min{};
    double max{};
    /// OpenRocket's minimum and maximum where the fix of bug 167 changes them.
    std::optional<double> javaMin;
    std::optional<double> javaMax;
    /// The current value in a new simulation of the copy's rocket, which the default range is
    /// made from (Java's new Simulation(document, rocket) of the service: the rocket's selected
    /// flight configuration).
    double rangeBase{};
    /// The current value in the copy's first simulation (nullopt for a design without one).
    std::optional<double> current;
};

/// An example design's modifiers.
struct OptimizerDesignPin
{
    /// The file name in data/examples ("A simple model rocket.ork").
    std::string                       file;
    int                               simulations{};
    std::vector<OptimizerModifierPin> modifiers;
};

/// An optimizable parameter of the services.
struct OptimizerParameterPin
{
    /// The Java class ("MaximumAltitudeParameter"), the key of its name ("<class>.name") and its
    /// name with the default units ("Apogee altitude", "Stability (cal)", "Stability (cm)").
    std::string className;
    std::string key;
    std::string name;
    UnitGroupId unitGroup{UnitGroupId::NONE};
};

/// A node of the dialog's modifier tree as its renderer shows it.
struct OptimizerTreeNodePin
{
    /// The rocket is 0.
    int depth{};
    /// "component", "group" (the "Optimization Parameters" node of a component with children) or
    /// "modifier".
    std::string kind;
    std::string text;
    /// A component's comment ("<html>" with "<br>" line breaks) or a modifier's description.
    std::optional<std::string> tip;
    /// A component's Java class; empty for the others.
    std::string className;
    /// "italic" (a component), "plain" (a group, a chosen modifier) or "bold" (a modifier).
    std::string style;
    bool        visible{};
    bool        expanded{};
    bool        selected{};
    /// A modifier among the ones the table holds (nullopt for the others).
    std::optional<bool> chosen;
};

/// A row of the dialog's table of chosen modifiers.
struct OptimizerTableRowPin
{
    /// The four cells as the renderers show them ("Nose cone: Length", "10 cm", "5 cm", "20 cm")
    /// and the model's values ("Nose cone: Length", "10.0", "5.0", "20.0": Java's text of a double
    /// in the modifier's unit).
    std::vector<std::string> texts;
    std::vector<std::string> values;
};

/// The dialog at one stage.
struct OptimizerDialogStagePin
{
    std::vector<SwingEntryPin> walk;
    bool                       rootVisible{};
    /// The rows the tree shows.
    int                               treeRows{};
    std::vector<OptimizerTreeNodePin> tree;
    /// After the modifiers were added: their "component: name", the table's selected row and its
    /// rows (empty before).
    std::vector<std::string>          added;
    std::optional<int>                selectedRow;
    std::vector<OptimizerTableRowPin> rows;
};

/// The dialog over an example.
struct OptimizerDialogPin
{
    std::string             file;
    std::string             title;
    bool                    modal{};
    OptimizerDialogStagePin before;
    OptimizerDialogStagePin after;
};

/// A fix the generator applied: the bug and the JSON pointers of the values it changed.
struct OptimizerToolFixPin
{
    int                      bug{};
    std::vector<std::string> entries;
};

/// The whole table.
struct OptimizerPins
{
    /// The OpenRocket commit the probes ran against.
    std::string commit;
    /// The default length unit the parameters' names show ("cm").
    std::string                        lengthUnit;
    std::vector<OptimizerParameterPin> parameters;
    std::vector<OptimizerDesignPin>    designs;
    std::vector<OptimizerDialogPin>    dialogs;
    std::vector<OptimizerToolFixPin>   toolFixes;

    /// The design or dialog of the file @p file, or null.
    [[nodiscard]] const OptimizerDesignPin* design(std::string_view file) const;
    [[nodiscard]] const OptimizerDialogPin* dialog(std::string_view file) const;
};

/// The unit group whose Java field is UNITS_ followed by @p name ("LENGTH", "STABILITY_CALIBERS"),
/// or nullopt.
[[nodiscard]] std::optional<UnitGroupId> unitGroupIdOfJavaName(std::string_view name);

/// Interprets parsed optimizer.json (ErrorCode::PARSE, with the place, when a member is missing,
/// unknown or of the wrong type, a unit group is unknown or the schema is another).
[[nodiscard]] Result<OptimizerPins> parseOptimizerPins(const nlohmann::json& document);

/// parseOptimizerPins() of the JSON text @p text (ErrorCode::PARSE also when it is not JSON).
[[nodiscard]] Result<OptimizerPins> parseOptimizerPinsText(std::string_view text);

/// tests/data/goldens/gui/optimizer/optimizer.json, the file.
[[nodiscard]] std::filesystem::path optimizerPinsPath();

/// tests/data/goldens/gui/optimizer/optimizer.json, read and interpreted once per test process.
[[nodiscard]] const Result<OptimizerPins>& optimizerPins();

}  // namespace QtRocket::Test
