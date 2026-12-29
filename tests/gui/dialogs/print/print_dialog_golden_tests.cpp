// The "Print or export" dialog (dialogs/print/PrintDialog) against OpenRocket's own over three
// example designs, as the gui-pins family print-dialog walked it (PrintDialogPins.h, its dialogs):
// one of one stage, one of three stages and one with a parallel stage, each settled. Compared: the
// title, the modality, that it can be resized, the default button, every widget with its text, its
// state and its place among the others; then, as it opens, after every tick of the shown tree is
// taken away and after two clicks on "Show by stage", which tree shows, its rows, ticks and
// highlighted row, both check boxes and the three buttons. PrintDialogTests.cpp holds what the
// table does not: the requests and how the dialog closes.
//
// The states are compared with the table's fixed form. OpenRocket's differs, by the bugs fixed
// here, in two things (OpenRocketsStatesDifferByTheFixedBugsAlone):
// - bug 251: Preview and Save stay disabled after a switch from a tree without a tick to one with
//   some (the state "byStageClicked" of the two designs of several stages).
// - bug 248: Parallel booster staging's tree by stage has neither the rocket's row nor the parallel
//   stage's, and its last row is highlighted, not the first (its three states with that tree).

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QCheckBox>
#include <QLayout>
#include <QLayoutItem>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QStackedWidget>
#include <QString>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/print/PrintTreeView.h"
#include "QtRocket/gui/util/MenuText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/util/Error.h"
#include "TestGuiServices.h"
#include "dialogs/print/PrintDialogPins.h"
#include "dialogs/simulation/SimulationDialogWalk.h"
#include "goldens/GoldenExamples.h"
#include "goldens/SwingEntryPin.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::dialogWalk;
using Gui::Test::expectSameLines;
using Gui::Test::PrintDialogBoxPin;
using Gui::Test::PrintDialogCasePin;
using Gui::Test::PrintDialogFactsPin;
using Gui::Test::PrintDialogPins;
using Gui::Test::printDialogPinsOrFail;
using Gui::Test::PrintDialogStatePin;
using Gui::Test::PrintDialogTreePin;
using Gui::Test::printTreeRowLines;
using Gui::Test::PrintTreeRows;
using Gui::Test::printTreeRowsOf;
using Gui::Test::TestGuiServices;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::SwingEntryKind;
using QtRocket::Test::swingEntryKindName;
using QtRocket::Test::SwingEntryPin;

using Lines = std::vector<std::string>;

using PrintDialogGolden = Gui::Test::GuiTest;

// ------------------------------------------------------------------------------------ the walk

/// @p text as a button of Qt's must hold it to show it as it is.
[[nodiscard]] std::string escaped(std::string_view text)
{
    return QtStrings::toUtf8(MenuText::escaped(QtStrings::fromUtf8(text)));
}

/// The entry @p entry in the form of walkOf().
[[nodiscard]] std::string walkLine(const SwingEntryPin& entry)
{
    std::string line(swingEntryKindName(entry.kind));
    switch (entry.kind)
    {
        case SwingEntryKind::LABEL:
            line += ' ';
            line += entry.textOrEmpty();
            break;
        case SwingEntryKind::BUTTON:
            line += " " + escaped(entry.textOrEmpty());
            break;
        case SwingEntryKind::CHECK:
            line += " " + escaped(entry.textOrEmpty());
            line += entry.selected ? " selected=true" : " selected=false";
            break;
        default:
            // The tree, whose rows are the states'; else a kind the dialog has not.
            break;
    }
    line += entry.enabled ? "" : " disabled";
    return line;
}

/// The widgets of @p dialog in the order of its layout, as dialogWalk() writes them, the trees'
/// stack as "TREE".
[[nodiscard]] Lines walkOf(const PrintDialog& dialog)
{
    Lines                lines;
    const QLayout&       layout = *dialog.layout();
    const QWidget* const trees  = dialog.stagedTree().parentWidget();
    for (int index = 0; index < layout.count(); ++index)
    {
        const QWidget* const widget = layout.itemAt(index)->widget();
        if (widget == trees)
        {
            lines.emplace_back("TREE");
        }
        else if (widget != nullptr)
        {
            std::ranges::copy(dialogWalk(*widget), std::back_inserter(lines));
        }
    }
    return lines;
}

/// The texts of @p dialog's default buttons.
[[nodiscard]] Lines defaultButtonsOf(const PrintDialog& dialog)
{
    Lines texts;
    for (const QPushButton* const button : dialog.findChildren<QPushButton*>())
    {
        if (button->isDefault() || button->autoDefault())
        {
            texts.push_back(QtStrings::toUtf8(button->text()));
        }
    }
    return texts;
}

/// What @p dialog is as a window, against @p pin.
void expectFacts(const PrintDialog& dialog, const PrintDialogFactsPin& pin)
{
    EXPECT_EQ(QtStrings::toUtf8(dialog.windowTitle()), pin.title);
    EXPECT_EQ(dialog.windowModality() == Qt::ApplicationModal, pin.modality == "APPLICATION_MODAL");
    EXPECT_EQ(dialog.minimumSize() != dialog.maximumSize(), pin.resizable);
    EXPECT_EQ(defaultButtonsOf(dialog), Lines{escaped(pin.defaultButton.value_or(""))});
    // Escape closes both: PrintDialogTest.CancelEscapeAndTheCloseButtonAskForNothing.
    EXPECT_TRUE(pin.escape);
}

/// The widgets of @p dialog as it opens, against @p walk.
void expectWidgets(const PrintDialog& dialog, const std::vector<SwingEntryPin>& walk)
{
    Lines expected;
    std::ranges::transform(walk, std::back_inserter(expected), walkLine);
    expectSameLines(walkOf(dialog), expected);
}

// ---------------------------------------------------------------------------------- the states

/// The tree that shows of @p dialog, by what the stack shows.
[[nodiscard]] const PrintTreeView* shownTreeOf(const PrintDialog& dialog)
{
    const auto* const trees = dialog.findChild<QStackedWidget*>();
    return trees == nullptr ? nullptr : qobject_cast<const PrintTreeView*>(trees->currentWidget());
}

/// The highlighted rows of @p tree, by their place from the top.
[[nodiscard]] std::vector<std::size_t> highlightedOf(const PrintTreeView& tree,
                                                     const PrintTreeRows& rows)
{
    std::vector<std::size_t> highlighted;
    for (const QModelIndex& index : tree.selectionModel()->selectedIndexes())
    {
        const auto found = std::ranges::find(rows.indexes, index);
        highlighted.push_back(
            static_cast<std::size_t>(std::ranges::distance(rows.indexes.begin(), found)));
    }
    return highlighted;
}

/// A state of the dialog in the table's fixed form, or QtRocket's in that form.
struct DialogState
{
    /// The buttons, enabled or not.
    bool preview{false};
    bool save{false};
    bool settings{false};
    /// The check boxes.
    PrintDialogBoxPin updateSimulations;
    PrintDialogBoxPin showByStage;
    /// The tree that shows.
    bool               staged{false};
    PrintDialogTreePin tree;
};

[[nodiscard]] PrintDialogBoxPin boxOf(const QCheckBox& box)
{
    return {.enabled = box.isEnabled(), .selected = box.isChecked()};
}

/// "<name> enabled" or "<name> disabled".
[[nodiscard]] std::string enabledLine(std::string_view name, bool enabled)
{
    return std::format("{} {}", name, enabled ? "enabled" : "disabled");
}

/// enabledLine(), then " ticked" or " unticked".
[[nodiscard]] std::string boxLine(std::string_view name, const PrintDialogBoxPin& box)
{
    return enabledLine(name, box.enabled) + (box.selected ? " ticked" : " unticked");
}

/// @p state as lines of text.
[[nodiscard]] Lines linesOf(const DialogState& state)
{
    Lines lines{enabledLine("Preview", state.preview),
                enabledLine("Save", state.save),
                enabledLine("Settings", state.settings),
                boxLine("Update simulation data", state.updateSimulations),
                boxLine("Show by stage", state.showByStage),
                state.staged ? "the tree by stage" : "the unstaged tree"};
    std::ranges::copy(printTreeRowLines(state.tree.rows), std::back_inserter(lines));
    for (const std::size_t row : state.tree.highlighted)
    {
        lines.push_back(std::format("highlighted: {}", row));
    }
    return lines;
}

/// The fixed form of @p pin.
[[nodiscard]] DialogState stateOf(const PrintDialogStatePin& pin)
{
    return {.preview           = pin.preview.fixed,
            .save              = pin.save.fixed,
            .settings          = pin.settingsEnabled,
            .updateSimulations = pin.updateSimulations,
            .showByStage       = pin.showByStage,
            .staged            = pin.staged,
            .tree              = pin.fixed};
}

/// @p dialog as it is.
[[nodiscard]] DialogState stateOf(const PrintDialog& dialog)
{
    DialogState                state{.preview           = dialog.previewButton().isEnabled(),
                                     .save              = dialog.saveAsPdfButton().isEnabled(),
                                     .settings          = dialog.settingsButton().isEnabled(),
                                     .updateSimulations = boxOf(dialog.updateSimulationsCheckBox()),
                                     .showByStage       = boxOf(dialog.showByStageCheckBox()),
                                     .staged            = false,
                                     .tree              = {}};
    const PrintTreeView* const tree = shownTreeOf(dialog);
    if (tree == nullptr)
    {
        ADD_FAILURE() << "no tree shows";
        return state;
    }
    EXPECT_EQ(&tree->printModel(), &dialog.shownModel());
    const PrintTreeRows rows = printTreeRowsOf(tree->printModel());
    state.staged             = tree->printModel().shape() == PrintTreeModel::Shape::STAGED;
    state.tree               = {.rows = rows.rows, .highlighted = highlightedOf(*tree, rows)};
    return state;
}

/// Clicks each ticked box of the shown tree, from the top down, as the probe does.
void untickEverything(const PrintDialog& dialog)
{
    PrintTreeModel& model = dialog.shownModel();
    for (const QModelIndex& index : printTreeRowsOf(model).indexes)
    {
        if (model.isTicked(index))
        {
            EXPECT_TRUE(model.setData(index, static_cast<int>(Qt::Unchecked), Qt::CheckStateRole));
        }
    }
}

/// Does what leads to the state @p when.
void bringTo(const PrintDialog& dialog, std::string_view when)
{
    if (when == "nothingTicked")
    {
        untickEverything(dialog);
    }
    else if (when != "opened")
    {
        // "byStageClicked" and "byStageClickedAgain"; a disabled box takes no click.
        dialog.showByStageCheckBox().click();
    }
}

TEST_F(PrintDialogGolden, HasOpenRocketsWidgetsAndStates)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    ASSERT_EQ(pins->dialogs.size(), 3U);
    for (const PrintDialogCasePin& pin : pins->dialogs)
    {
        SCOPED_TRACE(pin.file);
        const GoldenExample* const example = QtRocket::Test::findGoldenExample(pin.file);
        ASSERT_NE(example, nullptr);
        const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(*example);
        ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
        const TestGuiServices services;
        const PrintDialog     dialog(
            loaded->document->getRocket(), services.services(), PaperSize::A4,
            [](PrintDialog& /*dialog*/, const PrintDialog::Request& /*request*/) { return false; });
        expectFacts(dialog, pin.dialog);
        expectWidgets(dialog, pin.walk);
        for (const PrintDialogStatePin& state : pin.states)
        {
            SCOPED_TRACE(state.when);
            bringTo(dialog, state.when);
            expectSameLines(linesOf(stateOf(dialog)), linesOf(stateOf(state)));
        }
    }
}

/// Where the two forms of @p state differ.
[[nodiscard]] std::string differencesOf(const PrintDialogStatePin& state)
{
    std::string differences = state.preview.openrocket == state.preview.fixed ? "" : " preview";
    differences += state.save.openrocket == state.save.fixed ? "" : " save";
    differences += state.openrocket.rows == state.fixed.rows ? "" : " rows";
    differences += state.openrocket.highlighted == state.fixed.highlighted ? "" : " highlighted";
    return differences;
}

TEST_F(PrintDialogGolden, OpenRocketsStatesDifferByTheFixedBugsAlone)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    Lines differences;
    for (const PrintDialogCasePin& pin : pins->dialogs)
    {
        for (const PrintDialogStatePin& state : pin.states)
        {
            const std::string found = differencesOf(state);
            if (!found.empty())
            {
                differences.push_back(pin.file + ", " + state.when + ":" + found);
            }
        }
    }
    const Lines expected{"Three stage low power rocket.ork, byStageClicked: preview save",
                         "Parallel booster staging.ork, opened: rows highlighted",
                         "Parallel booster staging.ork, nothingTicked: rows highlighted",
                         "Parallel booster staging.ork, byStageClicked: preview save",
                         "Parallel booster staging.ork, byStageClickedAgain: rows highlighted"};
    EXPECT_EQ(differences, expected);
}

}  // namespace

}  // namespace QtRocket::Gui
