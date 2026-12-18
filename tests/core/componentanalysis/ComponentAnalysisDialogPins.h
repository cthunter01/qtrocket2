#pragma once

// The component analysis pins: what OpenRocket's component analysis dialog (ComponentAnalysisDialog
// with its General and Plot / Export tabs) shows over each of the 16 example designs, which the
// gui-pins family "component-analysis" (tools/openrocket-gui-pins/component-analysis,
// ComponentAnalysisDialogProbe; README.md, "component-analysis") writes into
// tests/data/goldens/gui/component-analysis/component-analysis.json. Test-only, Qt-free:
// QtRocket_test_support, for the exit ComponentAnalysisExitGolden (Milestone 7, run 4, part T1;
// tests/gui/exit/component_analysis_exit_tests.cpp).
//
// The table holds, as Swing's widgets show it (texts, units, states; no number of its own):
// - "dialog": what every design's dialog shows alike (CADialogFactsPin): the title, the tabs, the
//   buttons, the General tab's labels, the tables' tabs with their tool tips and the tables'
//   headers with their tool tips;
// - per design (CADialogDesignPin, by the exit's name: "example_a_simple_model_rocket"), the
//   General tab at the three sets of conditions of the core's component analysis goldens
//   (GoldenComponentAnalysis.h: "worst", the dialog as it opens with Worst on, at the worst wind
//   direction OpenRocket found; "fixed", 30, 5, 0.8 and 60 typed into the spinners in their default
//   units; "supersonic", 45, 10, 1.5 and 120), each its four condition rows, Worst, the warnings,
//   the stages, the configuration, the reference length and area (CADialogGeneralPin) and its three
//   tables' rows (CADialogRowPin): the cells' texts, the Component cell's hierarchy depth and icon,
//   the cells in bold and striped, the drag table's backgrounds, and the texts a cell may show
//   instead of its own where its number lies within the goldens' tolerance of another text
//   (alternatives); then the Plot / Export tab as it opens (CADialogPlotExportPin).
//
// The numbers behind the texts are the core goldens': the generator checks every number the
// dialog showed against tests/data/goldens/analysis/component-analysis/ bit for bit.

#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json_fwd.hpp>

#include "QtRocket/util/Error.h"

namespace QtRocket::Test
{

/// The three tables of the General tab, in their tabs' order.
enum class CADialogTable
{
    STABILITY,
    DRAG,
    ROLL,
};

/// The number of the General tab's tables.
inline constexpr std::size_t kCADialogTableCount = 3;

/// The name of @p table in the pins: "stability", "drag" or "roll".
[[nodiscard]] std::string_view caDialogTableName(CADialogTable table) noexcept;

/// A table's headers: their texts (Java's, HTML included) and their tool tips (nullopt: none).
struct CADialogHeaderPin
{
    std::vector<std::string>                headers;
    std::vector<std::optional<std::string>> headerTips;
};

/// What every design's dialog shows alike ("dialog").
struct CADialogFactsPin
{
    std::string              title;
    std::vector<std::string> tabs;
    /// The buttons: Close, and the Plot / Export tab's OK ("Plot"), hidden on the General tab.
    std::string close;
    std::string ok;
    bool        okVisible{false};
    /// The General tab's labels, in their order.
    std::vector<std::string> labels;
    /// The tables' tabs and their tool tips.
    std::vector<std::string> analysisTabs;
    std::vector<std::string> analysisTips;
    /// The headers of the Stability, Drag characteristics and Roll dynamics tables.
    std::array<CADialogHeaderPin, kCADialogTableCount> tables;
};

/// A condition row of the General tab: its DoubleModel's property ("Theta", "AOA", "Mach",
/// "RollRate"), its spinner's text and its unit selector's text.
struct CADialogConditionPin
{
    std::string name;
    std::string text;
    std::string unit;
};

/// A button of "Active stages:".
struct CADialogStagePin
{
    std::string text;
    bool        selected{false};
    bool        enabled{false};
};

/// The General tab apart from its tables at one set of conditions.
struct CADialogGeneralPin
{
    /// Wind direction, angle of attack, Mach number, roll rate.
    std::vector<CADialogConditionPin> rows;
    bool                              worst{false};
    /// The warning list's items as Java holds them (the "No warnings." item is HTML).
    std::vector<std::string>      warnings;
    std::vector<CADialogStagePin> stages;
    /// The configuration box's text.
    std::string configuration;
    /// The values of "Reference length:" and "Reference area:" with their units.
    std::string referenceLength;
    std::string referenceArea;
    /// The selected table's tab.
    int analysisTab{0};
};

/// The red, green and blue of a cell's background.
using CADialogColor = std::array<int, 3>;

/// A row of a table as its cells' renderers show it.
struct CADialogRowPin
{
    /// The cells' texts (the Component cell first).
    std::vector<std::string> texts;
    /// The Component cell's hierarchy depth (its indent) and whether it has an icon.
    int  depth{0};
    bool icon{false};
    /// The columns drawn in bold, and drawn striped.
    std::vector<int> bold;
    std::vector<int> striped;
    /// The drag table's: each cell's background, nullopt where it is the table's own (empty for
    /// the other tables).
    std::vector<std::optional<CADialogColor>> background;
    /// By column: the texts the cell may show (its own among them) where its number lies within
    /// the goldens' tolerance of a rounding boundary.
    std::map<int, std::vector<std::string>> alternatives;
};

/// The General tab at one set of conditions.
struct CADialogSetPin
{
    /// "worst", "fixed" or "supersonic".
    std::string                                                  set;
    CADialogGeneralPin                                           general;
    std::array<std::vector<CADialogRowPin>, kCADialogTableCount> tables;

    [[nodiscard]] const std::vector<CADialogRowPin>& rows(CADialogTable table) const noexcept;
};

/// A spinner of the X axis box: its text, its unit selector's text and its tool tip.
struct CADialogRangePin
{
    std::string text;
    std::string unit;
    std::string tip;
};

/// A row of the plot tab: its type as its box shows it, the unit, the axis and the components.
struct CADialogPlotRowPin
{
    std::string type;
    std::string unit;
    std::string axis;
    std::string components;
};

/// A variable of the export tab: its name (Java's, HTML included), whether it is ticked, its unit
/// and its components.
struct CADialogExportRowPin
{
    std::string name;
    bool        selected{false};
    std::string unit;
    std::string components;
};

/// The Plot / Export tab as it opens.
struct CADialogPlotExportPin
{
    std::vector<std::string> xAxisItems;
    int                      xAxisSelected{0};
    std::string              xAxisTip;
    /// Minimum, Maximum and Step size.
    std::vector<CADialogRangePin> range;
    /// The inner tabs and the selected one.
    std::vector<std::string> tabs;
    int                      tab{0};
    /// The plot tab's presets as their box shows them (HTML included), and the selected one.
    std::vector<std::string>          presets;
    int                               preset{0};
    std::vector<CADialogPlotRowPin>   plotRows;
    std::vector<CADialogExportRowPin> exportRows;
    /// The export's count label.
    std::string exportCount;
};

/// A design's dialog.
struct CADialogDesignPin
{
    /// The exit's name of the design ("example_a_simple_model_rocket"), its file, its component
    /// analysis golden input and its rocket's name.
    std::string                 name;
    std::string                 file;
    std::string                 goldenInput;
    std::string                 rocket;
    std::vector<CADialogSetPin> sets;
    CADialogPlotExportPin       plotExport;

    /// The set named @p setName, or null.
    [[nodiscard]] const CADialogSetPin* set(std::string_view setName) const;
};

/// component-analysis.json.
struct ComponentAnalysisDialogPins
{
    int                            schemaVersion{0};
    std::string                    openrocketCommit;
    CADialogFactsPin               dialog;
    std::vector<CADialogDesignPin> designs;

    /// The design named @p name, or null.
    [[nodiscard]] const CADialogDesignPin* design(std::string_view name) const;
};

/// Interprets parsed component-analysis.json (ErrorCode::PARSE, with the place, when a member is
/// missing or of the wrong type, or the schema version is not the reader's).
[[nodiscard]] Result<ComponentAnalysisDialogPins> parseComponentAnalysisDialogPins(
    const nlohmann::json& document);

/// tests/data/goldens/gui/component-analysis/component-analysis.json, the file.
[[nodiscard]] std::filesystem::path componentAnalysisDialogPinsPath();

/// The file, read and interpreted once per test process.
[[nodiscard]] const Result<ComponentAnalysisDialogPins>& componentAnalysisDialogPins();

}  // namespace QtRocket::Test
