// The print tree of the 16 example designs against OpenRocket's (the pins of the family
// print-dialog, tests/data/goldens/gui/print-dialog/print-dialog.json): the rows, their ticks and
// what they choose, of the unstaged tree and, for a design of more than one stage, of the staged
// one; and the ticks after clicks on the boxes. Exactly, against the pins' fixed form: OpenRocket's
// with QtRocket's fixes of its bugs 246, 247 and 248 (PrintTreeModel.h).

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "dialogs/print/PrintDialogPins.h"
#include "goldens/GoldenExamples.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::PrintDialogCasePin;
using Gui::Test::PrintDialogDesignPin;
using Gui::Test::PrintDialogPins;
using Gui::Test::printDialogPinsOrFail;
using Gui::Test::printSelectionLines;
using Gui::Test::PrintTreePin;
using Gui::Test::printTreeRowLines;
using Gui::Test::PrintTreeRowPin;
using Gui::Test::PrintTreeStepPin;
using Gui::Test::PrintTreeStepsPin;
using QtRocket::Test::GoldenExample;

using Shape = PrintTreeModel::Shape;

/// The rows of @p model below @p parent, every one at the depth @p depth and below, in the pins'
/// form.
void collectRows(const PrintTreeModel& model, const QModelIndex& parent, std::size_t depth,
                 std::vector<PrintTreeRowPin>& rows, std::vector<QModelIndex>& indexes)
{
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QModelIndex index = model.index(row, 0, parent);
        rows.push_back(
            {.depth  = depth,
             .text   = QtStrings::toUtf8(index.data(Qt::DisplayRole).toString()),
             .kind   = model.kindOf(index),
             .stage  = model.stageOf(index),
             .ticked = index.data(Qt::CheckStateRole).toInt() == static_cast<int>(Qt::Checked)});
        indexes.push_back(index);
        collectRows(model, index, depth + 1, rows, indexes);
    }
}

/// The rows of a model, and where they are.
struct TreeRows
{
    std::vector<PrintTreeRowPin> rows;
    std::vector<QModelIndex>     indexes;
};

[[nodiscard]] TreeRows rowsOf(const PrintTreeModel& model)
{
    TreeRows tree;
    collectRows(model, {}, 0, tree.rows, tree.indexes);
    return tree;
}

/// @p model as it is, against @p pin.
void expectTree(const PrintTreeModel& model, const PrintTreePin& pin)
{
    const std::vector<PrintTreeRowPin> rows = rowsOf(model).rows;
    EXPECT_EQ(printTreeRowLines(rows), printTreeRowLines(pin.rows));
    EXPECT_TRUE(rows == pin.rows);
    EXPECT_EQ(printSelectionLines(model.selection()), printSelectionLines(pin.selection));
}

/// Every row's tick.
[[nodiscard]] std::vector<bool> ticksOf(const PrintTreeModel& model)
{
    const std::vector<PrintTreeRowPin> rows = rowsOf(model).rows;
    std::vector<bool>                  ticks;
    ticks.reserve(rows.size());
    std::ranges::transform(rows, std::back_inserter(ticks), &PrintTreeRowPin::ticked);
    return ticks;
}

/// The click @p step on @p model.
void expectStep(PrintTreeModel& model, const PrintTreeStepPin& step)
{
    const std::vector<QModelIndex> indexes = rowsOf(model).indexes;
    ASSERT_LT(step.row, indexes.size());
    ASSERT_NE(model.isTicked(indexes.at(step.row)), step.ticks);
    ASSERT_TRUE(model.setData(indexes.at(step.row),
                              static_cast<int>(step.ticks ? Qt::Checked : Qt::Unchecked),
                              Qt::CheckStateRole));
    EXPECT_EQ(ticksOf(model), step.ticksAfter);
    EXPECT_EQ(printSelectionLines(model.selection()), printSelectionLines(step.selection));
    // OpenRocket bug 246: what it answers before the tree is painted again is something else.
    EXPECT_FALSE(step.unpainted == model.selection());
}

/// The stages of the design @p pin, as PrintTreeModel::stagesOf() gives them.
[[nodiscard]] std::vector<PrintTreeModel::Stage> stagesOf(const PrintDialogDesignPin& pin)
{
    std::vector<PrintTreeModel::Stage> stages;
    stages.reserve(pin.stages.size());
    for (const Gui::Test::PrintDialogStagePin& stage : pin.stages)
    {
        stages.push_back({.number = stage.number, .name = QtStrings::fromUtf8(stage.name)});
    }
    return stages;
}

class PrintTreeModelGolden : public Gui::Test::GuiTest,
                             public ::testing::WithParamInterface<GoldenExample>
{ };

using PrintTreeModelGoldenSteps = Gui::Test::GuiTest;

}  // namespace

TEST_P(PrintTreeModelGolden, HasOpenRocketsRowsAndSelection)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    const PrintDialogDesignPin* const pin = pins->design(GetParam().file);
    ASSERT_NE(pin, nullptr);
    const Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(GetParam());
    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const Rocket& rocket = loaded->document->getRocket();
    EXPECT_EQ(rocket.getName(), pin->rocketName);
    EXPECT_EQ(rocket.getStageCount(), pin->stageCount);
    const std::vector<PrintTreeModel::Stage> stages = PrintTreeModel::stagesOf(rocket);
    EXPECT_TRUE(stages == stagesOf(*pin));

    const QString        name = QtStrings::fromUtf8(rocket.getName());
    const PrintTreeModel unstaged(Shape::UNSTAGED, name, stages);
    expectTree(unstaged, pin->unstaged.fixed);
    ASSERT_EQ(pin->staged.has_value(), stages.size() > 1);
    if (pin->staged.has_value())
    {
        const PrintTreeModel staged(Shape::STAGED, name, stages);
        expectTree(staged, pin->staged->fixed);
    }
}

INSTANTIATE_TEST_SUITE_P(Examples, PrintTreeModelGolden,
                         ::testing::ValuesIn(QtRocket::Test::goldenExamples()),
                         QtRocket::Test::goldenExampleTestName);

TEST_F(PrintTreeModelGoldenSteps, TicksAsOpenRocketsTreesDo)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    ASSERT_EQ(pins->steps.size(), 3U);
    for (const PrintTreeStepsPin& steps : pins->steps)
    {
        SCOPED_TRACE(steps.file);
        const PrintDialogDesignPin* const pin = pins->design(steps.file);
        ASSERT_NE(pin, nullptr);
        PrintTreeModel model(steps.staged ? Shape::STAGED : Shape::UNSTAGED,
                             QtStrings::fromUtf8(pin->rocketName), stagesOf(*pin));
        EXPECT_FALSE(steps.steps.empty());
        for (const PrintTreeStepPin& step : steps.steps)
        {
            SCOPED_TRACE(step.row);
            expectStep(model, step);
        }
    }
}

TEST_F(PrintTreeModelGoldenSteps, ThePinsHoldThePartsOfTheTable)
{
    const PrintDialogPins* const pins = printDialogPinsOrFail();
    ASSERT_NE(pins, nullptr);
    EXPECT_EQ(pins->designs.size(), QtRocket::Test::goldenExamples().size());
    EXPECT_TRUE(std::ranges::equal(pins->fixes, std::array{246, 247, 248, 249, 251}, {},
                                   &Gui::Test::PrintDialogFixPin::bug));
    EXPECT_EQ(pins->dialogs.size(), 3U);
    EXPECT_TRUE(std::ranges::all_of(pins->dialogs, [pins](const PrintDialogCasePin& dialog) {
        return pins->dialog(dialog.file) == &dialog && pins->design(dialog.file) != nullptr &&
               dialog.states.size() == 4 && !dialog.walk.empty();
    }));
    EXPECT_EQ(pins->design("no such file"), nullptr);
    EXPECT_EQ(pins->dialog("no such file"), nullptr);
    EXPECT_EQ(pins->settings.paperSizes.size(), kAllPaperSizes.size());
    EXPECT_EQ(pins->settings.orientations.size(), kAllPaperOrientations.size());
}

}  // namespace QtRocket::Gui
