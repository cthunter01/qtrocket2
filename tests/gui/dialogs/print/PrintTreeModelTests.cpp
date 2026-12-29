#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemModelTester>
#include <QList>
#include <QModelIndex>
#include <QObject>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QString>
#include <QVariant>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/ParallelStage.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "dialogs/print/PrintDialogPins.h"

namespace QtRocket::Gui
{

namespace
{

using PrintTreeModelTest = Gui::Test::GuiTest;

using Gui::Test::printSelectionLines;

using Shape  = PrintTreeModel::Shape;
using Stage  = PrintTreeModel::Stage;
using Stages = std::vector<Stage>;

[[nodiscard]] Stages oneStage()
{
    return {{.number = 0, .name = QStringLiteral("Sustainer")}};
}

[[nodiscard]] Stages twoStages()
{
    return {{.number = 0, .name = QStringLiteral("Sustainer")},
            {.number = 1, .name = QStringLiteral("Booster")}};
}

/// The stages' numbers and names.
[[nodiscard]] std::vector<std::string> linesOf(const Stages& stages)
{
    std::vector<std::string> lines;
    for (const Stage& stage : stages)
    {
        lines.push_back(std::to_string(stage.number) + " " + stage.name.toStdString());
    }
    return lines;
}

/// Every row of @p model at and below the rows of @p parent, in pre-order.
void collectRows(const PrintTreeModel& model, const QModelIndex& parent, QList<QModelIndex>& rows)
{
    for (int row = 0; row < model.rowCount(parent); ++row)
    {
        const QModelIndex index = model.index(row, 0, parent);
        rows.push_back(index);
        collectRows(model, index, rows);
    }
}

[[nodiscard]] QList<QModelIndex> rowsOf(const PrintTreeModel& model)
{
    QList<QModelIndex> rows;
    collectRows(model, {}, rows);
    return rows;
}

/// Every row's text, in pre-order, a level of depth as two spaces.
[[nodiscard]] std::vector<std::string> textsOf(const PrintTreeModel& model)
{
    std::vector<std::string> texts;
    for (const QModelIndex& index : rowsOf(model))
    {
        std::string text;
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent())
        {
            text += "  ";
        }
        texts.push_back(text + index.data(Qt::DisplayRole).toString().toStdString());
    }
    return texts;
}

/// Every row's shown tick, in pre-order, 'x' for a tick and '.' for none.
[[nodiscard]] std::string ticksOf(const PrintTreeModel& model)
{
    std::string ticks;
    for (const QModelIndex& index : rowsOf(model))
    {
        ticks +=
            index.data(Qt::CheckStateRole).toInt() == static_cast<int>(Qt::Checked) ? 'x' : '.';
    }
    return ticks;
}

/// The kinds of the rows that have one, in pre-order.
[[nodiscard]] std::vector<PrintableKind> kindsOf(const PrintTreeModel& model)
{
    std::vector<PrintableKind> kinds;
    for (const QModelIndex& row : rowsOf(model))
    {
        if (const std::optional<PrintableKind> kind = model.kindOf(row); kind.has_value())
        {
            kinds.push_back(*kind);
        }
    }
    return kinds;
}

/// Ticks or unticks the row at @p place of @p model in pre-order, as the view does.
[[nodiscard]] bool setTick(PrintTreeModel& model, int place, bool ticked)
{
    return model.setData(rowsOf(model).at(place),
                         static_cast<int>(ticked ? Qt::Checked : Qt::Unchecked),
                         Qt::CheckStateRole);
}

/// The rows named by the dataChanged() signals @p spy heard, by their place in pre-order.
[[nodiscard]] std::string changedRows(const PrintTreeModel& model, const QSignalSpy& spy)
{
    const QList<QModelIndex> rows = rowsOf(model);
    std::string              changed;
    for (const QList<QVariant>& arguments : spy)
    {
        const auto first = arguments.at(0).value<QModelIndex>();
        if (first != arguments.at(1).value<QModelIndex>() ||
            arguments.at(2).value<QList<int>>() != QList<int>{Qt::CheckStateRole})
        {
            ADD_FAILURE() << "a dataChanged() of more than one row's tick";
        }
        changed += std::to_string(rows.indexOf(first)) + " ";
    }
    return changed;
}

/// A staged model of two stages and what it tells when its ticks change.
class HeardModel
{
public:
    HeardModel()
      : m_model(Shape::STAGED, QStringLiteral("My rocket"), twoStages()),
        m_changed(&m_model, &QAbstractItemModel::dataChanged)
    {
        // The ticks are the new ones when a listener hears of them, and the rows were told before.
        QObject::connect(&m_model, &PrintTreeModel::ticksChanged, &m_model, [this] {
            m_heard += changedRows(m_model, m_changed) + "| " + ticksOf(m_model);
        });
    }

    /// Ticks or unticks the row at @p place: the rows told of by dataChanged() and the ticks at
    /// ticksChanged(), once; an empty text when it told nothing.
    [[nodiscard]] std::string afterTick(int place, bool ticked)
    {
        m_changed.clear();
        m_heard.clear();
        EXPECT_TRUE(setTick(m_model, place, ticked));
        EXPECT_EQ(m_heard.empty(), m_changed.isEmpty());
        return m_heard;
    }

private:
    PrintTreeModel m_model;
    QSignalSpy     m_changed;
    std::string    m_heard;
};

/// @p index is answered as no row of @p model.
void expectNoRow(PrintTreeModel& model, const QModelIndex& index)
{
    EXPECT_FALSE(model.kindOf(index).has_value() || model.stageOf(index).has_value() ||
                 model.isTicked(index));
    EXPECT_FALSE(model.data(index, Qt::DisplayRole).isValid());
    EXPECT_EQ(model.flags(index), Qt::NoItemFlags);
    EXPECT_FALSE(model.parent(index).isValid());
    EXPECT_FALSE(model.setData(index, static_cast<int>(Qt::Unchecked), Qt::CheckStateRole));
}

/// Ticks and unticks the first row of a model under a QAbstractItemModelTester.
void tickUnderATester(Shape shape, const Stages& stages)
{
    PrintTreeModel                 model(shape, QStringLiteral("My rocket"), stages);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    EXPECT_TRUE(setTick(model, 0, true));
    EXPECT_TRUE(setTick(model, 0, false));
    EXPECT_FALSE(model.isTicked(model.index(0, 0)));
}

/// Adds @p child, named @p name, to @p parent.
void addNamed(RocketComponent& parent, std::unique_ptr<RocketComponent> child,
              const std::string& name)
{
    child->setName(name);
    parent.addChild(std::move(child));
}

/// A rocket of two stages, the second with a parallel stage of the name @p parallelName on its
/// body tube.
[[nodiscard]] std::unique_ptr<Rocket> rocketWithAParallelStage(const std::string& parallelName)
{
    auto rocket = std::make_unique<Rocket>();
    rocket->setName("Stages");
    addNamed(*rocket, std::make_unique<AxialStage>(), "Sustainer");
    addNamed(*rocket, std::make_unique<AxialStage>(), "Booster");
    addNamed(rocket->getChild(1), std::make_unique<BodyTube>(), "Tube");
    addNamed(rocket->getChild(1).getChild(0), std::make_unique<ParallelStage>(), parallelName);
    return rocket;
}

}  // namespace

// Port of RocketPrintTreeTest.checkboxModelPreservesTheInitialPrintableSelections
// (swing/src/test/java/info/openrocket/swing/gui/print/components/RocketPrintTreeTest.java).
TEST_F(PrintTreeModelTest, CheckboxModelPreservesTheInitialPrintableSelections)
{
    const PrintTreeModel model(Shape::UNSTAGED, QStringLiteral("Rocket"), {});
    const PrintSelection selected = model.selection();
    EXPECT_TRUE(selected.contains(PrintableKind::DESIGN_REPORT));
    EXPECT_FALSE(selected.contains(PrintableKind::MONTE_CARLO_REPORT));
}

TEST_F(PrintTreeModelTest, TheUnstagedTreeHasTheEightKindsBelowTheRocket)
{
    const PrintTreeModel model(Shape::UNSTAGED, QStringLiteral("My rocket"), twoStages());
    EXPECT_EQ(model.shape(), Shape::UNSTAGED);
    EXPECT_EQ(textsOf(model),
              (std::vector<std::string>{
                  "My rocket", "  Design Report", "  Monte Carlo analysis report", "  Parts detail",
                  "  Nose Cone templates", "  Transition templates", "  Centering Ring templates",
                  "  Fin templates", "  Fin marking guide"}));
    EXPECT_EQ(ticksOf(model), ".x.xxxxxx");
    EXPECT_EQ(model.kindOf(model.index(0, 0)), std::nullopt);
    const std::vector<PrintableKind> kinds = kindsOf(model);
    EXPECT_TRUE(std::ranges::equal(kinds, kAllPrintableKinds));
    EXPECT_TRUE(std::ranges::none_of(rowsOf(model), [&model](const QModelIndex& row) {
        return model.stageOf(row).has_value();
    }));
}

TEST_F(PrintTreeModelTest, TheStagedTreeHasARowPerStageAndTheOtherKindsBesideThem)
{
    const PrintTreeModel model(Shape::STAGED, QStringLiteral("My rocket"), twoStages());
    EXPECT_EQ(model.shape(), Shape::STAGED);
    EXPECT_EQ(textsOf(model),
              (std::vector<std::string>{
                  "My rocket", "  Sustainer", "    Parts detail", "    Fin templates", "  Booster",
                  "    Parts detail", "    Fin templates", "  Design Report",
                  "  Monte Carlo analysis report", "  Nose Cone templates",
                  "  Transition templates", "  Centering Ring templates", "  Fin marking guide"}));
    EXPECT_EQ(ticksOf(model), ".xxxxxxx.xxxx");
    const QList<QModelIndex> rows = rowsOf(model);
    EXPECT_EQ(model.stageOf(rows.at(0)), std::nullopt);
    EXPECT_EQ(model.stageOf(rows.at(1)), 0);
    EXPECT_EQ(model.kindOf(rows.at(1)), std::nullopt);
    EXPECT_EQ(model.stageOf(rows.at(3)), 0);
    EXPECT_EQ(model.stageOf(rows.at(4)), 1);
    EXPECT_EQ(model.stageOf(rows.at(5)), 1);
    EXPECT_EQ(model.kindOf(rows.at(5)), PrintableKind::PARTS_DETAIL);
    EXPECT_EQ(model.kindOf(rows.at(6)), PrintableKind::FIN_TEMPLATE);
    EXPECT_EQ(model.stageOf(rows.at(7)), std::nullopt);
    EXPECT_EQ(model.kindOf(rows.at(7)), PrintableKind::DESIGN_REPORT);
}

TEST_F(PrintTreeModelTest, ARocketsAndAStagesNameAreShownAsTheyAre)
{
    // An empty name is an empty text (Java's node of an empty text), HTML is no markup.
    const PrintTreeModel unnamed(Shape::UNSTAGED, QString(), {});
    EXPECT_EQ(unnamed.index(0, 0).data(Qt::DisplayRole).toString(), QString());
    EXPECT_EQ(unnamed.rowCount(), 1);
    EXPECT_EQ(unnamed.rowCount(unnamed.index(0, 0)), 8);
    const PrintTreeModel tagged(
        Shape::STAGED, QStringLiteral("<b>Rocket</b>"),
        {{.number = 0, .name = QStringLiteral("A & B")}, {.number = 1, .name = QString()}});
    EXPECT_EQ(tagged.index(0, 0).data(Qt::DisplayRole).toString(), QStringLiteral("<b>Rocket</b>"));
    EXPECT_EQ(tagged.index(0, 0, tagged.index(0, 0)).data(Qt::DisplayRole).toString(),
              QStringLiteral("A & B"));
    EXPECT_EQ(tagged.index(1, 0, tagged.index(0, 0)).data(Qt::DisplayRole).toString(), QString());
}

// OpenRocket bug 247: a staged tree of one stage has no rocket's row, and there OpenRocket starts
// with rows 0 to 2 ticked alone.
TEST_F(PrintTreeModelTest, AStagedTreeOfOneStageStartsWithTheDefaultsOfTheKinds)
{
    const PrintTreeModel model(Shape::STAGED, QStringLiteral("My rocket"), oneStage());
    EXPECT_EQ(textsOf(model),
              (std::vector<std::string>{"Sustainer", "  Parts detail", "  Fin templates",
                                        "Design Report", "Monte Carlo analysis report",
                                        "Nose Cone templates", "Transition templates",
                                        "Centering Ring templates", "Fin marking guide"}));
    EXPECT_EQ(ticksOf(model), "xxxx.xxxx");
}

TEST_F(PrintTreeModelTest, AParentIsTickedExactlyWhileEverythingBelowItIs)
{
    PrintTreeModel model(Shape::STAGED, QStringLiteral("My rocket"), twoStages());
    // The Monte Carlo report was all that kept the rocket's row unticked.
    EXPECT_TRUE(setTick(model, 8, true));
    EXPECT_EQ(ticksOf(model), "xxxxxxxxxxxxx");
    // A kind below a stage takes the ticks of the stage and of the rocket with it.
    EXPECT_TRUE(setTick(model, 6, false));
    EXPECT_EQ(ticksOf(model), ".xxx.x.xxxxxx");
    // The stage gives it its tick back, and so the rocket's.
    EXPECT_TRUE(setTick(model, 4, true));
    EXPECT_EQ(ticksOf(model), "xxxxxxxxxxxxx");
    // The other direction: a stage unticks what is below it, the rocket everything.
    EXPECT_TRUE(setTick(model, 1, false));
    EXPECT_EQ(ticksOf(model), "....xxxxxxxxx");
    EXPECT_TRUE(model.anyTicked());
    // An unticked parent with ticked rows below it unticks them.
    EXPECT_TRUE(setTick(model, 0, false));
    EXPECT_EQ(ticksOf(model), ".............");
    EXPECT_FALSE(model.anyTicked());
    EXPECT_TRUE(model.selection().empty());
    // Both kinds of a stage tick the stage.
    EXPECT_TRUE(setTick(model, 2, true));
    EXPECT_EQ(ticksOf(model), "..x..........");
    EXPECT_TRUE(model.anyTicked());
    EXPECT_TRUE(setTick(model, 3, true));
    EXPECT_EQ(ticksOf(model), ".xxx.........");
    EXPECT_TRUE(setTick(model, 0, true));
    EXPECT_EQ(ticksOf(model), "xxxxxxxxxxxxx");
}

// OpenRocket bug 246: its getToBePrinted() reads the state that painting the tree updates. No view
// shows this model, and selection() is what the ticks say at once.
TEST_F(PrintTreeModelTest, TheSelectionIsReadFromTheTicks)
{
    PrintTreeModel model(Shape::STAGED, QStringLiteral("My rocket"), twoStages());
    PrintSelection expected;
    for (const int stage : {0, 1})
    {
        expected.add(stage, PrintableKind::PARTS_DETAIL);
        expected.add(stage, PrintableKind::FIN_TEMPLATE);
    }
    for (const PrintableKind kind : unstagedPrintableKinds())
    {
        if (kind != PrintableKind::MONTE_CARLO_REPORT)
        {
            expected.add(std::nullopt, kind);
        }
    }
    EXPECT_EQ(printSelectionLines(model.selection()), printSelectionLines(expected));

    EXPECT_TRUE(setTick(model, 0, false));
    EXPECT_TRUE(setTick(model, 6, true));
    EXPECT_TRUE(setTick(model, 8, true));
    PrintSelection two;
    two.add(1, PrintableKind::FIN_TEMPLATE);
    two.add(std::nullopt, PrintableKind::MONTE_CARLO_REPORT);
    EXPECT_EQ(printSelectionLines(model.selection()), printSelectionLines(two));
}

// OpenRocket bug 248: the unstaged tree's stage specific kinds print stage 0 only.
TEST_F(PrintTreeModelTest, TheUnstagedTreesStageKindsAreOfEveryStage)
{
    PrintTreeModel model(Shape::UNSTAGED, QStringLiteral("My rocket"), twoStages());
    EXPECT_TRUE(setTick(model, 0, true));
    EXPECT_TRUE(setTick(model, 0, false));
    EXPECT_TRUE(setTick(model, 3, true));
    EXPECT_TRUE(setTick(model, 4, true));
    PrintSelection expected;
    expected.add(0, PrintableKind::PARTS_DETAIL);
    expected.add(1, PrintableKind::PARTS_DETAIL);
    expected.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
    EXPECT_EQ(printSelectionLines(model.selection()), printSelectionLines(expected));

    // A design without a stage has none to print them of.
    PrintTreeModel stageless(Shape::UNSTAGED, QStringLiteral("My rocket"), {});
    EXPECT_TRUE(setTick(stageless, 0, true));
    EXPECT_TRUE(setTick(stageless, 0, false));
    EXPECT_TRUE(setTick(stageless, 3, true));
    PrintSelection none;
    none.add(std::nullopt, PrintableKind::PARTS_DETAIL);
    EXPECT_EQ(printSelectionLines(stageless.selection()), printSelectionLines(none));
    EXPECT_TRUE(stageless.anyTicked());
}

// OpenRocket bug 248: neither of its trees holds a parallel stage.
TEST_F(PrintTreeModelTest, AParallelStageIsAStageByItsNumber)
{
    const std::unique_ptr<Rocket> rocket = rocketWithAParallelStage("Side boosters");
    const Stages                  stages = PrintTreeModel::stagesOf(*rocket);
    EXPECT_EQ(linesOf(stages),
              (std::vector<std::string>{"0 Sustainer", "1 Booster", "2 Side boosters"}));
    const PrintTreeModel     model(Shape::STAGED, QStringLiteral("Stages"), stages);
    const QList<QModelIndex> rows = rowsOf(model);
    ASSERT_EQ(rows.size(), 16);
    EXPECT_EQ(rows.at(7).data(Qt::DisplayRole).toString(), QStringLiteral("Side boosters"));
    EXPECT_EQ(model.stageOf(rows.at(7)), 2);
    EXPECT_EQ(model.selection().stagesOf(PrintableKind::FIN_TEMPLATE), (std::set<int>{0, 1, 2}));
    const PrintTreeModel unstaged(Shape::UNSTAGED, QStringLiteral("Stages"), stages);
    EXPECT_EQ(unstaged.selection().stagesOf(PrintableKind::PARTS_DETAIL), (std::set<int>{0, 1, 2}));
}

TEST_F(PrintTreeModelTest, TwoStagesOfOneNameAreKeptApart)
{
    const std::unique_ptr<Rocket> rocket = rocketWithAParallelStage("Booster");
    PrintTreeModel                model(Shape::STAGED, QStringLiteral("Stages"),
                                        PrintTreeModel::stagesOf(*rocket));
    const QList<QModelIndex>      rows = rowsOf(model);
    ASSERT_EQ(rows.size(), 16);
    EXPECT_EQ(rows.at(4).data(Qt::DisplayRole), rows.at(7).data(Qt::DisplayRole));
    EXPECT_TRUE(setTick(model, 4, false));
    EXPECT_EQ(ticksOf(model), ".xxx...xxxx.xxxx");
    EXPECT_EQ(model.selection().stagesOf(PrintableKind::PARTS_DETAIL), (std::set<int>{0, 2}));
}

TEST_F(PrintTreeModelTest, AnEditTellsEveryRowWhoseTickChanged)
{
    HeardModel heard;
    // A kind and the stage it is of; the rocket's row was not ticked before either.
    EXPECT_EQ(heard.afterTick(6, false), "4 6 | .xxx.x.x.xxxx");
    // A parent: itself and what was not ticked below it.
    EXPECT_EQ(heard.afterTick(4, true), "4 6 | .xxxxxxx.xxxx");
    // The last tick below the rocket's row ticks it too.
    EXPECT_EQ(heard.afterTick(8, true), "0 8 | xxxxxxxxxxxxx");
    EXPECT_EQ(heard.afterTick(1, false), "0 1 2 3 | ....xxxxxxxxx");
    // An unticked parent whose rows are partly ticked: unticking it changes them, not itself.
    EXPECT_EQ(heard.afterTick(2, true), "2 | ..x.xxxxxxxxx");
    EXPECT_EQ(heard.afterTick(1, false), "2 | ....xxxxxxxxx");
}

TEST_F(PrintTreeModelTest, AnEditThatChangesNothingIsSilent)
{
    HeardModel heard;
    EXPECT_EQ(heard.afterTick(2, true), "");
    EXPECT_EQ(heard.afterTick(1, true), "");
    EXPECT_EQ(heard.afterTick(8, false), "");
    EXPECT_EQ(heard.afterTick(8, true), "0 8 | xxxxxxxxxxxxx");
    EXPECT_EQ(heard.afterTick(0, true), "");
}

TEST_F(PrintTreeModelTest, EveryRowIsATickBoxOfTwoStates)
{
    PrintTreeModel model(Shape::STAGED, QStringLiteral("My rocket"), twoStages());
    EXPECT_TRUE(std::ranges::all_of(rowsOf(model), [&model](const QModelIndex& row) {
        return model.flags(row) ==
               (Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable);
    }));
    const QSignalSpy  changed(&model, &QAbstractItemModel::dataChanged);
    const QSignalSpy  ticks(&model, &PrintTreeModel::ticksChanged);
    const QModelIndex row = model.index(0, 0);
    EXPECT_FALSE(model.setData(row, static_cast<int>(Qt::PartiallyChecked), Qt::CheckStateRole));
    EXPECT_FALSE(model.setData(row, QVariant(), Qt::CheckStateRole));
    EXPECT_FALSE(model.setData(row, QStringLiteral("Other"), Qt::EditRole));
    EXPECT_FALSE(model.data(row, Qt::EditRole).isValid());
    EXPECT_FALSE(model.data(row, Qt::ToolTipRole).isValid());
    EXPECT_EQ(changed.count(), 0);
    EXPECT_EQ(ticks.count(), 0);
}

TEST_F(PrintTreeModelTest, AnIndexOfNoRowIsAnswered)
{
    PrintTreeModel           model(Shape::STAGED, QStringLiteral("My rocket"), twoStages());
    const QStandardItemModel other(1, 1);
    const std::string        before = ticksOf(model);
    expectNoRow(model, QModelIndex());
    expectNoRow(model, other.index(0, 0));
    EXPECT_EQ(model.rowCount(other.index(0, 0)), 0);
    EXPECT_FALSE(model.index(0, 0, other.index(0, 0)).isValid());
    EXPECT_FALSE(model.index(1, 0).isValid());
    EXPECT_FALSE(model.index(-1, 0).isValid());
    EXPECT_FALSE(model.index(0, 1).isValid());
    EXPECT_EQ(ticksOf(model), before);
}

TEST_F(PrintTreeModelTest, BothTreesPassQAbstractItemModelTester)
{
    for (const Stages& stages : {Stages{}, oneStage(), twoStages()})
    {
        tickUnderATester(Shape::UNSTAGED, stages);
        tickUnderATester(Shape::STAGED, stages);
    }
}

}  // namespace QtRocket::Gui
