#pragma once

// The pins of OpenRocket's "Print or export" dialog (swing gui/dialogs/PrintDialog with its tree,
// gui/print/components/RocketPrintTree and CheckTreeManager) and of its "Print settings" dialog
// (gui/dialogs/PrintSettingsDialog): tests/data/goldens/gui/print-dialog/print-dialog.json, which
// tools/openrocket-gui-pins/generate.sh writes from its PrintDialogProbe (family print-dialog; its
// README.md and the probe's class comment say what each value is). For each of the 16 example
// designs, settled, its stages and the tree of what can be printed, unstaged and staged; the ticks
// after some clicks on three of the trees; the real print dialog over those three designs, its
// walk and four states; and the settings dialog, as it opens and after Reset. Where QtRocket fixes
// a bug of OpenRocket's (246 to 249 and 251), both are there: "openrocket" as OpenRocket has it and
// "fixed" as QtRocket must have it. Read once per test process.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QModelIndex>

#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/util/Error.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{
class PrintTreeModel;
}  // namespace QtRocket::Gui

namespace QtRocket::Gui::Test
{

/// The schema version of the table (gen_print_dialog_pins.py's SCHEMA_VERSION).
inline constexpr int kPrintDialogPinsSchemaVersion = 1;

/// A bug of OpenRocket whose fix the "fixed" values hold.
struct PrintDialogFixPin
{
    int         bug{0};
    std::string title;
};

/// A row of a tree. Every row is shown: the trees are expanded.
struct PrintTreeRowPin
{
    /// 0 at the first level.
    std::size_t depth{0};
    std::string text;
    /// nullopt for the rocket's and a stage's row.
    std::optional<PrintableKind> kind;
    /// In a staged tree the number of a stage's row and of the rows below it.
    std::optional<int> stage;
    bool               ticked{false};

    [[nodiscard]] bool operator==(const PrintTreeRowPin&) const = default;
};

/// A tree as it opens, and what its ticks choose to print.
struct PrintTreePin
{
    std::vector<PrintTreeRowPin> rows;
    PrintSelection               selection;
};

/// A tree as OpenRocket has it and as QtRocket must.
struct PrintTreeFormsPin
{
    PrintTreePin openrocket;
    PrintTreePin fixed;
};

/// A stage of Rocket.getStageList().
struct PrintDialogStagePin
{
    int         number{0};
    std::string name;
    /// The Java class (Class.getName()): an AxialStage or a ParallelStage.
    std::string javaClass;
};

/// An example design.
struct PrintDialogDesignPin
{
    /// The file in data/examples.
    std::string                      file;
    std::string                      rocketName;
    std::size_t                      stageCount{0};
    std::vector<PrintDialogStagePin> stages;
    PrintTreeFormsPin                unstaged;
    /// For a design of more than one stage alone.
    std::optional<PrintTreeFormsPin> staged;
};

/// A click on the box of a row.
struct PrintTreeStepPin
{
    /// The row, by its place in the tree from the top.
    std::size_t row{0};
    /// Whether the click ticked it, or unticked it.
    bool ticks{false};
    /// Every row's tick after it.
    std::vector<bool> ticksAfter;
    /// What the ticks then choose.
    PrintSelection selection;
    /// What OpenRocket still answers before it has painted the tree again (bug 246): for one step
    /// alone.
    std::optional<PrintSelection> unpainted;
};

/// Clicks on the fixed tree of a design, one after the other, from the state it opens in.
struct PrintTreeStepsPin
{
    std::string file;
    /// Which of the design's trees.
    bool                          staged{false};
    std::vector<PrintTreeStepPin> steps;
};

/// A dialog, made and never shown.
struct PrintDialogFactsPin
{
    std::string title;
    /// java.awt.Dialog.ModalityType's name.
    std::string modality;
    bool        resizable{false};
    /// The text of the default button, or nullopt for none.
    std::optional<std::string> defaultButton;
    /// Whether the root pane binds Escape.
    bool escape{false};
};

/// Whether Preview or Save is enabled.
struct PrintDialogOutputPin
{
    bool openrocket{false};
    /// Exactly while the shown tree has a tick (bug 251).
    bool fixed{false};
};

/// A check box of the dialog.
struct PrintDialogBoxPin
{
    bool enabled{false};
    bool selected{false};
};

/// The tree the dialog shows.
struct PrintDialogTreePin
{
    std::vector<PrintTreeRowPin> rows;
    /// The highlighted rows, by their place from the top.
    std::vector<std::size_t> highlighted;
};

/// The dialog at a moment.
struct PrintDialogStatePin
{
    /// "opened", "nothingTicked" (everything unticked in the shown tree), "byStageClicked" ("Show
    /// by stage" clicked) or "byStageClickedAgain".
    std::string when;
    /// Whether the staged tree shows, else the unstaged one.
    bool                 staged{false};
    bool                 settingsEnabled{false};
    PrintDialogOutputPin preview;
    PrintDialogOutputPin save;
    PrintDialogBoxPin    updateSimulations;
    PrintDialogBoxPin    showByStage;
    PrintDialogTreePin   openrocket;
    PrintDialogTreePin   fixed;
};

/// OpenRocket's PrintDialog over a design.
struct PrintDialogCasePin
{
    std::string         file;
    PrintDialogFactsPin dialog;
    /// The dialog's widgets as it opens.
    std::vector<QtRocket::Test::SwingEntryPin> walk;
    std::vector<PrintDialogStatePin>           states;
};

/// PrintSettingsDialog over settings unlike the defaults: red, blue, Legal, landscape.
struct PrintSettingsDialogPin
{
    PrintDialogFactsPin dialog;
    /// The combo boxes' items in order, with the texts they show.
    std::vector<PaperSize>        paperSizes;
    std::vector<std::string>      paperSizeTexts;
    std::vector<PaperOrientation> orientations;
    std::vector<std::string>      orientationTexts;
    /// As it opens.
    PrintSettings                              opened{PaperSize::A4};
    std::vector<QtRocket::Test::SwingEntryPin> openedWalk;
    /// After Reset: the defaults, with A4 (the probe's PAPERSIZE).
    PrintSettings                              reset{PaperSize::A4};
    std::vector<QtRocket::Test::SwingEntryPin> resetWalkOfOpenRocket;
    /// All four controls showing the settings (bug 249).
    std::vector<QtRocket::Test::SwingEntryPin> resetWalkFixed;
};

/// The table.
struct PrintDialogPins
{
    std::string                    openrocketCommit;
    std::vector<PrintDialogFixPin> fixes;
    /// The 16 examples, by file name.
    std::vector<PrintDialogDesignPin> designs;
    std::vector<PrintTreeStepsPin>    steps;
    std::vector<PrintDialogCasePin>   dialogs;
    PrintSettingsDialogPin            settings;

    /// The design of the file @p file, or null.
    [[nodiscard]] const PrintDialogDesignPin* design(std::string_view file) const;
    /// The dialog over the design of the file @p file, or null.
    [[nodiscard]] const PrintDialogCasePin* dialog(std::string_view file) const;
};

/// The table, read and parsed at the first call. Fails with ErrorCode::PARSE when it is not the
/// table of this schema version, else as loadGoldenJson() fails.
[[nodiscard]] const Result<PrintDialogPins>& printDialogPins();

/// The table, or nullptr after a test failure (ADD_FAILURE()).
[[nodiscard]] const PrintDialogPins* printDialogPinsOrFail();

/// A tree of QtRocket's in the table's form, from the top (every row, as the tree is expanded), and
/// where each row is.
struct PrintTreeRows
{
    std::vector<PrintTreeRowPin> rows;
    std::vector<QModelIndex>     indexes;
};

/// The rows of @p model as it is.
[[nodiscard]] PrintTreeRows printTreeRowsOf(const PrintTreeModel& model);

/// A row as a line of text ("  [x] Parts detail (PARTS_DETAIL) of stage 0"), for a failure's
/// message.
[[nodiscard]] std::string printTreeRowLine(const PrintTreeRowPin& row);

/// printTreeRowLine() of every row.
[[nodiscard]] std::vector<std::string> printTreeRowLines(const std::vector<PrintTreeRowPin>& rows);

/// A selection's entries as lines of text ("PARTS_DETAIL of 0 1", "DESIGN_REPORT"), equal exactly
/// for equal selections: PrintSelection prints as bytes in a failure's message.
[[nodiscard]] std::vector<std::string> printSelectionLines(const PrintSelection& selection);

/// The print settings as a line of text ("fill 192,192,192,255 border 64,64,64,255 A4 PORTRAIT",
/// the colours' red, green, blue and alpha), equal exactly for equal settings, for a failure's
/// message.
[[nodiscard]] std::string printSettingsLine(const PrintSettings& settings);

}  // namespace QtRocket::Gui::Test
