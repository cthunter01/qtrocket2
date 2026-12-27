#pragma once

// The pins of OpenRocket's SVG Export Options dialog (swing gui/export/SvgOptionsDialog with its
// options, gui/components/SVGOptionPanel, and its tree, gui/main/componenttree/
// SelectableComponentTree): tests/data/goldens/gui/svg-options-dialog/svg-options-dialog.json,
// which tools/openrocket-gui-pins/generate.sh writes from its SvgOptionsDialogProbe (family
// svg-options-dialog; its README.md and the probe's class comment say what each value is). The
// dialog over the example "A simple model rocket", settled, made as File > Export as > SVG makes it
// with the first stage and with nothing selected, with the SVG preferences at their defaults and
// with the option set "crosshair" of the SVG export goldens stored, and with nothing selected with
// the three numbers stored above and below the bounds of their fields: six cases, each with the
// dialog's own values, the walk of its widgets, the options and the components OK would answer,
// and the components selected after "Select All" and after "Select None"; and once, the texts of
// the message of OK with nothing selected. Read once per test process.

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui::Test
{

/// The schema version of the table (gen_svg_options_dialog_pins.py's SCHEMA_VERSION).
inline constexpr int kSvgOptionsDialogPinsSchemaVersion = 1;

/// The dialog itself, made and never shown. Its sizes are pixels of FlatLaf on xvfb's fonts: a test
/// compares the rules behind them (at least 600 wide, the divider at 300), never the numbers.
struct SvgOptionsDialogFactsPin
{
    std::string title;
    /// java.awt.Dialog.ModalityType's name.
    std::string modality;
    bool        resizable{false};
    /// The text of the default button, or nullopt for none.
    std::optional<std::string> defaultButton;
    /// Whether the root pane binds Escape.
    bool   escape{false};
    int    width{0};
    int    height{0};
    int    dividerLocation{0};
    double resizeWeight{0.0};
};

/// A row of the tree: every component of the design has one (the tree is expanded).
struct SvgOptionsTreeRowPin
{
    /// The golden path ("/" the rocket, "/0/1/3" the child indices from it down).
    std::string path;
    std::size_t depth{0};
    std::string name;
    /// The component's Java class (Class.getName()).
    std::string javaClass;
    /// Whether the dialog offers it: drawn enabled, and selectable.
    bool offered{false};
};

/// The tree's rows, and the components selected in it, by golden path in the order OK would
/// answer them.
struct SvgOptionsTreePin
{
    std::vector<SvgOptionsTreeRowPin> rows;
    /// As the dialog opens.
    std::vector<std::string> opened;
    /// After "Select All".
    std::vector<std::string> selectAll;
    /// After "Select None".
    std::vector<std::string> selectNone;
};

/// A dialog.
struct SvgOptionsDialogCasePin
{
    /// "defaults-stage-selected", "crosshair-nothing-selected", ...
    std::string name;
    /// What the store holds: "defaults", "crosshair", "above-bounds" or "below-bounds" (the stroke
    /// width, the crosshair's size and the part spacing outside the bounds of their fields).
    std::string preferences;
    /// The components the dialog was made with, by golden path.
    std::vector<std::string> selection;
    /// The eight SVG preferences as the store answers them.
    SvgExportOptions         stored;
    SvgOptionsDialogFactsPin dialog;
    /// The dialog's widgets: the options' rows, the tabs, the tree and the buttons.
    std::vector<QtRocket::Test::SwingEntryPin> walk;
    /// What OK would answer for the fields as they open (getExportOptions()).
    SvgExportOptions  options;
    SvgOptionsTreePin tree;
};

/// The table.
struct SvgOptionsDialogPins
{
    std::string openrocketCommit;
    /// The example's file in data/examples, its rocket's name and the number of its components.
    std::string designFile;
    std::string rocketName;
    std::size_t componentCount{0};
    /// The message of OK with no component selected.
    std::string noSelectionTitle;
    std::string noSelectionMessage;
    /// In the probe's order.
    std::vector<SvgOptionsDialogCasePin> cases;
};

/// The table, read and parsed at the first call. Fails with ErrorCode::PARSE when it is not the
/// table of this schema version, else as loadGoldenJson() fails.
[[nodiscard]] const Result<SvgOptionsDialogPins>& svgOptionsDialogPins();

/// The table, or nullptr after a test failure (ADD_FAILURE()).
[[nodiscard]] const SvgOptionsDialogPins* svgOptionsDialogPinsOrFail();

}  // namespace QtRocket::Gui::Test
