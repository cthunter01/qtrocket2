#include "QtRocket/gui/dialogs/print/PrintTreeView.h"

#include <vector>

#include <QAbstractItemView>
#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QEvent>
#include <QItemSelectionModel>
#include <QLayout>
#include <QModelIndex>
#include <QModelIndexList>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QScrollBar>
#include <QSignalSpy>
#include <QString>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>
#include <Qt>
#include <QtCore/qtestsupport_core.h>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"
#include "dialogs/print/PrintDialogPins.h"
#include "figure/FigureMouse.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::clickAt;
using Gui::Test::printTreeRowsOf;
using Gui::Test::secondClickAt;
using Gui::Test::sendMouse;

using PrintTreeViewTest = Gui::Test::GuiTest;

/// Where @p view draws the row @p index and, in it, its check box: the delegate's
/// SE_ItemViewItemCheckIndicator.
[[nodiscard]] QStyleOptionViewItem optionOf(const PrintTreeView& view, const QModelIndex& index)
{
    QStyleOptionViewItem option;
    option.initFrom(view.viewport());
    option.rect       = view.visualRect(index);
    option.features   = QStyleOptionViewItem::HasCheckIndicator | QStyleOptionViewItem::HasDisplay;
    option.checkState = view.printModel().isTicked(index) ? Qt::Checked : Qt::Unchecked;
    option.text       = index.data(Qt::DisplayRole).toString();
    option.displayAlignment = Qt::AlignLeft | Qt::AlignVCenter;
    option.widget           = &view;
    return option;
}

[[nodiscard]] QPoint boxCentre(const PrintTreeView& view, const QModelIndex& index)
{
    const QStyleOptionViewItem option = optionOf(view, index);
    return view.style()
        ->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, &view)
        .center();
}

/// A place on the row's text, right of its box.
[[nodiscard]] QPoint textPlace(const PrintTreeView& view, const QModelIndex& index)
{
    const QStyleOptionViewItem option = optionOf(view, index);
    const QRect text = view.style()->subElementRect(QStyle::SE_ItemViewItemText, &option, &view);
    return {text.left() + 10, text.center().y()};
}

/// A tree of two stages in a dialog with a default button, shown.
class ShownTree
{
public:
    ShownTree()
      : m_model(PrintTreeModel::Shape::STAGED, QStringLiteral("My rocket"),
                {{.number = 0, .name = QStringLiteral("Sustainer")},
                 {.number = 1, .name = QStringLiteral("Booster")}}),
        m_view(makeChild<PrintTreeView>(&m_dialog, m_model)),
        m_button(makeChild<QPushButton>(&m_dialog, QStringLiteral("Preview")))
    {
        auto* const layout = makeChild<QVBoxLayout>(&m_dialog);
        layout->addWidget(m_view);
        layout->addWidget(m_button);
        m_button->setDefault(true);
        layout->activate();
        m_dialog.resize(420, 420);
        m_dialog.show();
        m_view->setFocus();
    }

    [[nodiscard]] bool waitUntilShown()
    {
        return QTest::qWaitForWindowExposed(&m_dialog) && QTest::qWaitForWindowActive(&m_dialog);
    }

    [[nodiscard]] PrintTreeModel& model() noexcept { return m_model; }
    [[nodiscard]] PrintTreeView&  view() const noexcept { return *m_view; }
    [[nodiscard]] QPushButton&    button() const noexcept { return *m_button; }

    /// The rocket's row, and the one numbered @p row below it.
    [[nodiscard]] QModelIndex rocket() const { return m_model.index(0, 0); }
    [[nodiscard]] QModelIndex below(int row) const { return m_model.index(row, 0, rocket()); }

    void click(const QPoint& place, Qt::KeyboardModifiers modifiers = {}) const
    {
        QTest::mouseClick(m_view->viewport(), Qt::LeftButton, modifiers, place);
    }
    void press(Qt::Key key) const { QTest::keyClick(m_view, key); }

    /// Makes the tree so low that @p rows rows show whole and three quarters of the next one.
    void cutOffAfter(int rows) const
    {
        const int row   = m_view->visualRect(rocket()).height();
        const int frame = m_view->height() - m_view->viewport()->height();
        m_view->setFixedHeight((rows * row) + (row * 3 / 4) + frame);
        m_dialog.layout()->activate();
    }

private:
    PrintTreeModel m_model;
    QDialog        m_dialog;
    PrintTreeView* m_view;
    QPushButton*   m_button;
};

/// Whether @p row, and it alone, is highlighted: the current row, and the one selected.
[[nodiscard]] testing::AssertionResult onlyHighlights(const PrintTreeView& view,
                                                      const QModelIndex&   row)
{
    if (view.currentIndex() != row)
    {
        return testing::AssertionFailure()
               << "the current row is " << view.currentIndex().data().toString().toStdString();
    }
    const QModelIndexList selected = view.selectionModel()->selectedRows();
    if (selected != QModelIndexList{row})
    {
        return testing::AssertionFailure() << selected.size() << " rows are selected";
    }
    return testing::AssertionSuccess();
}

/// The ticked rows of @p model, from the top.
[[nodiscard]] QModelIndexList tickedRowsOf(const PrintTreeModel& model)
{
    QModelIndexList ticked;
    for (const QModelIndex& row : printTreeRowsOf(model).indexes)
    {
        if (model.isTicked(row))
        {
            ticked.push_back(row);
        }
    }
    return ticked;
}

/// Whether the row @p row of @p view shows in part, but the middle of its box does show.
[[nodiscard]] bool isCutOffBesideItsBox(const PrintTreeView& view, const QModelIndex& row)
{
    const QRect viewport = view.viewport()->rect();
    return !viewport.contains(view.visualRect(row)) && viewport.contains(boxCentre(view, row));
}

/// Whether a click left @p view with @p row alone highlighted and where it was, @p place, and with
/// the rows @p ticked ticked.
[[nodiscard]] testing::AssertionResult isLeftWith(const PrintTreeView& view, const QModelIndex& row,
                                                  const QRect& place, const QModelIndexList& ticked)
{
    if (view.visualRect(row) != place)
    {
        return testing::AssertionFailure()
               << "the row is at " << view.visualRect(row).top() << ", not at " << place.top();
    }
    if (tickedRowsOf(view.printModel()) != ticked)
    {
        return testing::AssertionFailure()
               << tickedRowsOf(view.printModel()).size() << " rows are ticked, not the "
               << ticked.size() << " expected";
    }
    return onlyHighlights(view, row);
}

/// Clicks on the text and then on the box of the row @p row of @p tree, which shows in part, with
/// a click on the text of @p elsewhere, a row that shows, between them: none scrolls the tree, both
/// highlight that row, and the second unticks @p unticked, it and what goes with it, and nothing
/// else.
void expectClicksOnACutOffRow(ShownTree& tree, const QModelIndex& row, const QModelIndex& elsewhere,
                              const QModelIndexList& unticked)
{
    const PrintTreeView& view = tree.view();
    ASSERT_TRUE(isCutOffBesideItsBox(view, row));
    const QRect           place  = view.visualRect(row);
    const QModelIndexList before = tickedRowsOf(tree.model());
    QModelIndexList       after  = before;
    after.removeIf([&unticked](const QModelIndex& ticked) { return unticked.contains(ticked); });
    ASSERT_EQ(after.size() + unticked.size(), before.size());
    tree.click(textPlace(view, row));
    EXPECT_TRUE(isLeftWith(view, row, place, before));
    tree.click(textPlace(view, elsewhere));
    ASSERT_TRUE(onlyHighlights(view, elsewhere));
    tree.click(boxCentre(view, row));
    EXPECT_TRUE(isLeftWith(view, row, place, after));
}

}  // namespace

TEST_F(PrintTreeViewTest, IsMadeAsJavasTree)
{
    PrintTreeModel      model(PrintTreeModel::Shape::UNSTAGED, QStringLiteral("My rocket"), {});
    const PrintTreeView view(model);
    EXPECT_EQ(&view.printModel(), &model);
    EXPECT_EQ(view.sizeHint(), PrintTreeView::kPreferredSize);
    EXPECT_TRUE(view.isHeaderHidden());
    EXPECT_FALSE(view.rootIsDecorated());
    EXPECT_FALSE(view.itemsExpandable());
    EXPECT_FALSE(view.expandsOnDoubleClick());
    EXPECT_EQ(view.selectionMode(), QAbstractItemView::SingleSelection);
    EXPECT_EQ(view.editTriggers(), QAbstractItemView::NoEditTriggers);
    EXPECT_TRUE(view.isExpanded(model.index(0, 0)));
    EXPECT_EQ(view.currentIndex(), model.index(0, 0));
}

TEST_F(PrintTreeViewTest, ShowsItsOwnModelOnly)
{
    PrintTreeModel model(PrintTreeModel::Shape::UNSTAGED, QStringLiteral("My rocket"), {});
    PrintTreeModel other(PrintTreeModel::Shape::STAGED, QStringLiteral("My rocket"), {});
    PrintTreeView  view(model);
    EXPECT_THROW(view.setModel(&other), BugError);
    EXPECT_EQ(view.model(), &model);
}

TEST_F(PrintTreeViewTest, AClickOnABoxTogglesItAndHighlightsItsRow)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const QModelIndex monteCarlo = tree.below(3);
    ASSERT_FALSE(tree.model().isTicked(monteCarlo));
    const QSignalSpy ticks(&tree.model(), &PrintTreeModel::ticksChanged);
    tree.click(boxCentre(tree.view(), monteCarlo));
    EXPECT_TRUE(tree.model().isTicked(monteCarlo));
    EXPECT_TRUE(tree.model().isTicked(tree.rocket()));
    EXPECT_EQ(ticks.count(), 1);
    // Java highlights the row whose box is clicked too: Space goes on with it.
    EXPECT_TRUE(onlyHighlights(tree.view(), monteCarlo));
    tree.press(Qt::Key_Space);
    EXPECT_FALSE(tree.model().isTicked(monteCarlo));
    EXPECT_EQ(ticks.count(), 2);

    // A stage's box: everything below it.
    tree.click(boxCentre(tree.view(), tree.below(1)));
    EXPECT_FALSE(tree.model().isTicked(tree.below(1)));
    EXPECT_FALSE(tree.model().isTicked(tree.model().index(0, 0, tree.below(1))));
    EXPECT_FALSE(tree.model().isTicked(tree.model().index(1, 0, tree.below(1))));
    EXPECT_TRUE(tree.model().isTicked(tree.below(0)));
    EXPECT_EQ(ticks.count(), 3);

    // With Ctrl as without.
    tree.click(boxCentre(tree.view(), monteCarlo), Qt::ControlModifier);
    EXPECT_TRUE(tree.model().isTicked(monteCarlo));
    EXPECT_TRUE(onlyHighlights(tree.view(), monteCarlo));
    EXPECT_EQ(ticks.count(), 4);
}

TEST_F(PrintTreeViewTest, ADoubleClickOnABoxTogglesItTwice)
{
    // As in Java, which hears each of the two clicks.
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const QModelIndex monteCarlo = tree.below(3);
    const QSignalSpy  ticks(&tree.model(), &PrintTreeModel::ticksChanged);
    const QPoint      box = boxCentre(tree.view(), monteCarlo);
    clickAt(*tree.view().viewport(), box);
    EXPECT_TRUE(tree.model().isTicked(monteCarlo));
    secondClickAt(*tree.view().viewport(), box);
    EXPECT_FALSE(tree.model().isTicked(monteCarlo));
    EXPECT_EQ(ticks.count(), 2);
}

TEST_F(PrintTreeViewTest, AClickOnATextOnlyHighlightsItsRow)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const QSignalSpy ticks(&tree.model(), &PrintTreeModel::ticksChanged);
    tree.click(textPlace(tree.view(), tree.below(2)));
    EXPECT_TRUE(onlyHighlights(tree.view(), tree.below(2)));
    // Not with Ctrl either (OpenRocket's accident, not ported), on another row and on the same.
    for (int time = 0; time < 2; ++time)
    {
        tree.click(textPlace(tree.view(), tree.below(3)), Qt::ControlModifier);
        EXPECT_TRUE(onlyHighlights(tree.view(), tree.below(3)));
    }
    tree.click(textPlace(tree.view(), tree.below(4)), Qt::ShiftModifier);
    EXPECT_TRUE(onlyHighlights(tree.view(), tree.below(4)));
    // One below the rows takes nothing away.
    const QWidget& viewport = *tree.view().viewport();
    const QPoint   nothing(viewport.width() / 2, viewport.height() - 3);
    ASSERT_FALSE(tree.view().indexAt(nothing).isValid());
    tree.click(nothing);
    tree.click(nothing, Qt::ControlModifier);
    EXPECT_TRUE(onlyHighlights(tree.view(), tree.below(4)));
    EXPECT_EQ(ticks.count(), 0);
}

// The dialog opens with a tree whose last row is cut off, for most designs of several stages.
TEST_F(PrintTreeViewTest, AClickOnARowCutOffAtTheBottomIsThatRows)
{
    // macOS scrolls by pixels.
    for (const QAbstractItemView::ScrollMode mode :
         {QAbstractItemView::ScrollPerItem, QAbstractItemView::ScrollPerPixel})
    {
        SCOPED_TRACE(static_cast<int>(mode));
        ShownTree tree;
        tree.view().setVerticalScrollMode(mode);
        ASSERT_TRUE(tree.waitUntilShown());
        // Above it the rocket, and two stages with two rows each.
        tree.cutOffAfter(7);
        expectClicksOnACutOffRow(tree, tree.below(2), tree.below(0), {tree.below(2)});
    }
}

TEST_F(PrintTreeViewTest, AClickOnARowCutOffAtTheTopIsThatRows)
{
    ShownTree tree;
    tree.view().setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    ASSERT_TRUE(tree.waitUntilShown());
    tree.cutOffAfter(4);
    const QModelIndex booster = tree.below(1);
    const int         row     = tree.view().visualRect(booster).height();
    // The rocket and the first stage with its two rows, and a quarter of the second stage's.
    tree.view().verticalScrollBar()->setValue((4 * row) + (row / 4));
    const QModelIndex partsDetail = tree.model().index(0, 0, booster);
    expectClicksOnACutOffRow(tree, booster, partsDetail,
                             {booster, partsDetail, tree.model().index(1, 0, booster)});
}

TEST_F(PrintTreeViewTest, AClickThatIsHeldAndMovesALittleIsAClick)
{
    for (const QAbstractItemView::ScrollMode mode :
         {QAbstractItemView::ScrollPerItem, QAbstractItemView::ScrollPerPixel})
    {
        SCOPED_TRACE(static_cast<int>(mode));
        ShownTree tree;
        tree.view().setVerticalScrollMode(mode);
        ASSERT_TRUE(tree.waitUntilShown());
        tree.cutOffAfter(7);
        // The scroll bar that this shows takes its width from the rows.
        QCoreApplication::processEvents();
        const QModelIndex row = tree.below(2);
        ASSERT_TRUE(isCutOffBesideItsBox(tree.view(), row));
        const QRect     place = tree.view().visualRect(row);
        QModelIndexList after = tickedRowsOf(tree.model());
        after.removeOne(row);
        QWidget&     viewport = *tree.view().viewport();
        const QPoint box      = boxCentre(tree.view(), row);
        sendMouse(viewport, QEvent::MouseButtonPress, box, Qt::LeftButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseMove, box + QPoint(1, 0), Qt::NoButton, Qt::LeftButton);
        // Longer than Qt's timer for scrolling at an edge (150 ms).
        QTest::qWait(250);
        sendMouse(viewport, QEvent::MouseButtonRelease, box + QPoint(1, 0), Qt::LeftButton,
                  Qt::NoButton);
        EXPECT_TRUE(isLeftWith(tree.view(), row, place, after));
    }
}

TEST_F(PrintTreeViewTest, AClickOnATextNeverScrollsItsRow)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    tree.cutOffAfter(7);
    QCoreApplication::processEvents();
    const QModelIndex row = tree.below(2);
    ASSERT_TRUE(isCutOffBesideItsBox(tree.view(), row));
    const QRect           place  = tree.view().visualRect(row);
    const QModelIndexList ticked = tickedRowsOf(tree.model());
    tree.click(textPlace(tree.view(), row));
    // Qt's view scrolls to the pressed row 100 ms after the time for a double click.
    QTest::qWait(QApplication::doubleClickInterval() + 250);
    EXPECT_TRUE(isLeftWith(tree.view(), row, place, ticked));
}

TEST_F(PrintTreeViewTest, ADragSelectsNothing)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    QWidget&              viewport = *tree.view().viewport();
    const QModelIndexList ticked   = tickedRowsOf(tree.model());
    const QPoint          nothing(viewport.width() / 2, viewport.height() - 3);
    ASSERT_FALSE(tree.view().indexAt(nothing).isValid());
    const QPoint onARow = textPlace(tree.view(), tree.below(2));
    for (const QPoint& start : {nothing, textPlace(tree.view(), tree.rocket())})
    {
        sendMouse(viewport, QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseMove, onARow, Qt::NoButton, Qt::LeftButton);
        sendMouse(viewport, QEvent::MouseButtonRelease, onARow, Qt::LeftButton, Qt::NoButton);
        EXPECT_TRUE(onlyHighlights(tree.view(), tree.rocket()));
    }
    EXPECT_EQ(tickedRowsOf(tree.model()), ticked);
}

// OpenRocket bug 253: its boxes hear the mouse only.
TEST_F(PrintTreeViewTest, SpaceTogglesTheCurrentRow)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    ASSERT_EQ(tree.view().currentIndex(), tree.rocket());
    tree.press(Qt::Key_Space);
    EXPECT_TRUE(tree.model().isTicked(tree.rocket()));
    EXPECT_TRUE(tree.model().isTicked(tree.below(3)));
    tree.press(Qt::Key_Space);
    EXPECT_FALSE(tree.model().anyTicked());
    tree.press(Qt::Key_Down);
    EXPECT_EQ(tree.view().currentIndex(), tree.below(0));
    tree.press(Qt::Key_Space);
    EXPECT_TRUE(tree.model().isTicked(tree.below(0)));
    EXPECT_FALSE(tree.model().isTicked(tree.below(1)));
}

TEST_F(PrintTreeViewTest, ReturnPressesTheDialogsDefaultButton)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const QSignalSpy pressed(&tree.button(), &QPushButton::clicked);
    const QSignalSpy ticks(&tree.model(), &PrintTreeModel::ticksChanged);
    tree.press(Qt::Key_Return);
    EXPECT_EQ(pressed.count(), 1);
    tree.press(Qt::Key_Enter);
    EXPECT_EQ(pressed.count(), 2);
    EXPECT_EQ(ticks.count(), 0);
}

TEST_F(PrintTreeViewTest, NothingCollapsesTheTree)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const std::vector<QModelIndex> parents{tree.rocket(), tree.below(0), tree.below(1)};
    for (const QModelIndex& parent : parents)
    {
        tree.view().setCurrentIndex(parent);
        tree.press(Qt::Key_Left);
        tree.view().setCurrentIndex(parent);
        tree.press(Qt::Key_Minus);
        QTest::mouseDClick(tree.view().viewport(), Qt::LeftButton, Qt::NoModifier,
                           textPlace(tree.view(), parent));
        EXPECT_TRUE(tree.view().isExpanded(parent)) << parent.row();
    }
}

}  // namespace QtRocket::Gui
