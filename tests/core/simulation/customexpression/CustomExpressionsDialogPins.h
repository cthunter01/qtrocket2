#pragma once

// The custom expressions pins: what OpenRocket's Custom Expressions dialog (CustomExpressionDialog
// over CustomExpressionPanel, with the Expression Builder of each row) shows over three designs
// with custom expressions that OpenRocket made and saved itself, and the types a run of one adds to
// the simulation dialog's plot and export tabs, which the gui-pins family "custom-expressions"
// (tools/openrocket-gui-pins/custom-expressions, CustomExpressionsDialogProbe; README.md,
// "custom-expressions") writes into tests/data/goldens/gui/custom-expressions/: the table
// custom-expressions.json and, beside it, the designs as OpenRocket saved them (the document of
// each archive as a plain .ork file, the decal images it names in decals/). Test-only, Qt-free:
// QtRocket_test_support, for the exit CustomExpressionsExitGolden (Milestone 7, run 4, part T2;
// tests/gui/exit/custom_expressions_exit_tests.cpp) and the core's
// CustomExpressionsDialogPinsGolden.
//
// The table holds, as Swing's widgets show it (texts, states; no number of its own):
// - "dialog": what every design's dialog shows alike (CEDialogFactsPin): the title, the modality,
//   the close operation, the rows panel's tool tip and the buttons New expression, Import and
//   Close with their tool tips;
// - per design (CEDialogDesignPin: "builder-probe", the design of the probe expression-builder;
//   "simple-model-rocket", the example "A simple model rocket" with five expressions, an index, a
//   range and another expression's symbol among them; "unparsable", an expression that does not
//   parse), its file, the archive's entries, the rocket's name, the number of simulations, its
//   expressions as OpenRocket loaded them (CEDialogExpressionPin), the dialog's rows
//   (CEDialogRowPin: the labels' texts, the unit selector's text and its group's units, the Up,
//   Down, Edit and Delete buttons' tool tips and whether they are shown) and the Expression Builder
//   of each row (CEDialogBuilderPin: its labels, fields, LEDs, LED tool tips and buttons);
// - for "simple-model-rocket", the run of its first simulation (CEDialogRunPin; a fresh flight
//   of OpenRocket's: only its types, never a value): the flight's types in
//   FlightDataBranch.getTypes()' order (name, symbol, default unit, units, group), the plot tab's
//   X axis box (its model's order, which is Java's HashSet's, and its popup's groups) and the
//   first Y row's box, and the export tab's rows (name, tick, unit).

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// A button of the dialog: its text and tool tip (nullopt: none).
struct CEDialogButtonPin
{
    std::string                text;
    std::optional<std::string> tip;
};

/// What every design's dialog shows alike ("dialog").
struct CEDialogFactsPin
{
    std::string title;
    /// Java's Dialog.ModalityType ("MODELESS").
    std::string modality;
    /// Java's default close operation (2: DISPOSE_ON_CLOSE).
    int defaultClose{0};
    /// The rows panel's tool tip.
    std::string rowsTip;
    /// New expression, Import and Close.
    std::vector<CEDialogButtonPin> buttons;
};

/// A custom expression as OpenRocket loaded it from the design's file.
struct CEDialogExpressionPin
{
    std::string name;
    std::string symbol;
    std::string unit;
    std::string expression;
};

/// One of a row's icon buttons: its tool tip and whether it is shown.
struct CEDialogRowButtonPin
{
    std::optional<std::string> tip;
    bool                       visible{false};
};

/// A row of the dialog (Java's SingleExpression).
struct CEDialogRowPin
{
    /// The labels' texts as shown: "Name :", " <name> ", "Symbol :", " <symbol> ", "Units :".
    std::string nameLabel;
    std::string name;
    std::string symbolLabel;
    std::string symbol;
    std::string unitLabel;
    /// The unit selector's text and the units of its group, in their order.
    std::string              unit;
    std::vector<std::string> units;
    CEDialogRowButtonPin     up;
    CEDialogRowButtonPin     down;
    CEDialogRowButtonPin     edit;
    CEDialogRowButtonPin     remove;
};

/// A button of the Expression Builder: its text and whether it is enabled.
struct CEDialogBuilderButtonPin
{
    std::string text;
    bool        enabled{false};
};

/// The Expression Builder of a row's expression, as the row's Edit opens it.
struct CEDialogBuilderPin
{
    std::size_t row{0};
    std::string title;
    /// Java's Dialog.ModalityType ("DOCUMENT_MODAL").
    std::string modality;
    /// The labels' texts (Name, Symbol, Units, Expression) and the fields' texts in that order.
    std::vector<std::string> labels;
    std::vector<std::string> fields;
    /// The LEDs: true for green ("OK"), false for red ("Bad").
    bool nameLed{false};
    bool unitLed{false};
    bool expressionLed{false};
    /// The LEDs' tool tips: the name's, the symbol and unit's, the expression's.
    std::vector<std::string> ledTips;
    /// Insert Operator, Insert Variable, Cancel and OK.
    std::vector<CEDialogBuilderButtonPin> buttons;
};

/// A type of the run's flight.
struct CEDialogTypePin
{
    std::string              name;
    std::string              symbol;
    std::string              unit;
    std::vector<std::string> units;
    /// The group's name ("Custom").
    std::string group;
};

/// A group of the X axis box's popup, with its items in their order.
struct CEDialogPlotGroupPin
{
    std::string              group;
    std::vector<std::string> items;
};

/// A row of the export tab.
struct CEDialogExportRowPin
{
    std::string name;
    bool        selected{false};
    std::string unit;
};

/// The run of a design's first simulation and its types as the simulation dialog lists them.
struct CEDialogRunPin
{
    std::string simulation;
    std::size_t branches{0};
    /// The first branch's types, in FlightDataBranch.getTypes()' order.
    std::vector<CEDialogTypePin> types;
    /// The plot tab's X axis box: its items in its model's order, and its popup's groups.
    std::vector<std::string>          domain;
    std::vector<CEDialogPlotGroupPin> domainGroups;
    /// The first Y row's type box's items.
    std::vector<std::string> rowTypes;
    /// The export tab's rows.
    std::vector<CEDialogExportRowPin> exportRows;
};

/// A design of the table.
struct CEDialogDesignPin
{
    /// "builder-probe", "simple-model-rocket" or "unparsable".
    std::string name;
    /// The design's file, beside the table.
    std::string file;
    /// The entries of the archive OpenRocket saved, the design's file its "rocket.ork".
    std::vector<std::string>           entries;
    std::string                        rocket;
    std::size_t                        simulations{0};
    std::vector<CEDialogExpressionPin> expressions;
    std::vector<CEDialogRowPin>        rows;
    std::vector<CEDialogBuilderPin>    builders;
    /// The run, for "simple-model-rocket" alone.
    std::optional<CEDialogRunPin> run;

    /// The design's file in the table's directory.
    [[nodiscard]] std::filesystem::path path() const;
};

/// The table.
struct CustomExpressionsDialogPins
{
    int                            schemaVersion{0};
    std::string                    openrocketCommit;
    CEDialogFactsPin               dialog;
    std::vector<CEDialogDesignPin> designs;

    /// The design named @p name, or null.
    [[nodiscard]] const CEDialogDesignPin* design(std::string_view name) const;
};

/// The directory of the table and the designs: tests/data/goldens/gui/custom-expressions.
[[nodiscard]] std::filesystem::path customExpressionsDialogPinsDirectory();

/// The table, read once per process (an error when it is missing or malformed).
[[nodiscard]] const Result<CustomExpressionsDialogPins>& customExpressionsDialogPins();

/// The table of @p document (custom-expressions.json's contents).
[[nodiscard]] Result<CustomExpressionsDialogPins> parseCustomExpressionsDialogPins(
    const nlohmann::json& document);

}  // namespace QtRocket::Test
