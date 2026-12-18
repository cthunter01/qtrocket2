#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionDelegate.h"

#include <optional>

#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QEvent>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTableView>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/simulation/LandingDispersionParameterModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloDistributionComboBox.h"
#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

// The "Distribution" column's editor of OpenRocket's Monte Carlo setup dialog
// (DistributionCellEditor): the combo box of the row's parameter, its choice committed at once.

namespace QtRocket::Gui
{

namespace
{

using MonteCarloDistributionDelegateTest = Gui::Test::GuiTest;
using Model                              = LandingDispersionParameterModel;

/// A table of the parameter model whose distribution column the delegate edits.
struct DistributionTable
{
    DistributionTable()
    {
        table.setModel(&model);
        table.setItemDelegateForColumn(Model::kDistributionColumn, &delegate);
    }

    Model                          model;
    MonteCarloDistributionDelegate delegate;
    QTableView                     table;
};

/// Opens the editor of @p row's distribution in @p scene's table; null, with a failure, when it
/// is no MonteCarloDistributionComboBox.
[[nodiscard]] MonteCarloDistributionComboBox* openDistributionEditor(DistributionTable& scene,
                                                                     int                row)
{
    const QModelIndex index = scene.model.index(row, Model::kDistributionColumn);
    scene.table.setCurrentIndex(index);
    scene.table.edit(index);
    auto* const editor =
        qobject_cast<MonteCarloDistributionComboBox*>(scene.table.indexWidget(index));
    if (editor == nullptr)
    {
        ADD_FAILURE() << "no distribution editor in row " << row;
    }
    return editor;
}

/// Whether the editor of @p row in @p scene's table is a combo box named "distributionEditor"
/// of @p parameter, without the log-normal distribution when @p parameter is not relative, showing
/// @p shown.
[[nodiscard]] testing::AssertionResult editorShows(DistributionTable& scene, int row,
                                                   MonteCarloParameter    parameter,
                                                   MonteCarloDistribution shown)
{
    const MonteCarloDistributionComboBox* const editor = openDistributionEditor(scene, row);
    if (editor == nullptr)
    {
        return testing::AssertionFailure() << "no editor";
    }
    if (editor->objectName() != QStringLiteral("distributionEditor") ||
        editor->parameter() != std::optional(parameter) ||
        editor->isAvailable(MonteCarloDistribution::LOG_NORMAL) != isRelative(parameter) ||
        editor->selectedDistribution() != shown)
    {
        return testing::AssertionFailure()
               << "editor " << editor->objectName().toStdString() << " of "
               << (editor->parameter().has_value() ? monteCarloParameterName(*editor->parameter())
                                                   : "none")
               << " showing " << monteCarloDistributionName(editor->selectedDistribution());
    }
    return testing::AssertionSuccess();
}

/// Chooses @p distribution in the editor of @p row in @p scene's table, as the user does (the
/// selection, then the combo box's action); the editor, null when there was none.
QPointer<MonteCarloDistributionComboBox> chooseInEditor(DistributionTable& scene, int row,
                                                        MonteCarloDistribution distribution)
{
    MonteCarloDistributionComboBox* const editor = openDistributionEditor(scene, row);
    if (editor == nullptr)
    {
        return nullptr;
    }
    const QPointer<MonteCarloDistributionComboBox> kept(editor);
    editor->setCurrentIndex(MonteCarloDistributionComboBox::indexOf(distribution));
    Q_EMIT editor->activated(editor->currentIndex());
    return kept;
}

TEST_F(MonteCarloDistributionDelegateTest, TheEditorKnowsTheRowsParameter)
{
    DistributionTable scene;
    EXPECT_TRUE(
        editorShows(scene, 1, MonteCarloParameter::WIND_DIRECTION, MonteCarloDistribution::NORMAL));
}

TEST_F(MonteCarloDistributionDelegateTest, TheEditorShowsTheCellsDistribution)
{
    DistributionTable scene;
    ASSERT_TRUE(scene.model.setDistribution(11, MonteCarloDistribution::UNIFORM));
    EXPECT_TRUE(editorShows(scene, 11, MonteCarloParameter::RECOVERY_DRAG,
                            MonteCarloDistribution::UNIFORM));
}

TEST_F(MonteCarloDistributionDelegateTest, AChoiceIsCommittedAndClosesTheEditor)
{
    DistributionTable                              scene;
    const QPointer<MonteCarloDistributionComboBox> editor =
        chooseInEditor(scene, 11, MonteCarloDistribution::LOG_NORMAL);
    EXPECT_FALSE(editor.isNull());
    EXPECT_EQ(scene.model.row(11).distribution, MonteCarloDistribution::LOG_NORMAL);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(editor.isNull());
    EXPECT_EQ(scene.table.indexWidget(scene.model.index(11, Model::kDistributionColumn)), nullptr);
}

TEST_F(MonteCarloDistributionDelegateTest, AnUnavailableChoiceCommitsNothing)
{
    DistributionTable scene;
    static_cast<void>(chooseInEditor(scene, 0, MonteCarloDistribution::LOG_NORMAL));
    EXPECT_EQ(scene.model.row(0).distribution, MonteCarloDistribution::NORMAL);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

}  // namespace

}  // namespace QtRocket::Gui
