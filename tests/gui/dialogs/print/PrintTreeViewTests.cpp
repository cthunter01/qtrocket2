#include "QtRocket/gui/dialogs/print/PrintTreeView.h"

#include <vector>

#include <QAbstractItemView>
#include <QDialog>
#include <QModelIndex>
#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QSignalSpy>
#include <QString>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTest>
#include <QVBoxLayout>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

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

    void click(const QPoint& place) const
    {
        QTest::mouseClick(m_view->viewport(), Qt::LeftButton, Qt::NoModifier, place);
    }
    void press(Qt::Key key) const { QTest::keyClick(m_view, key); }

private:
    PrintTreeModel m_model;
    QDialog        m_dialog;
    PrintTreeView* m_view;
    QPushButton*   m_button;
};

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
    EXPECT_EQ(tree.view().currentIndex(), monteCarlo);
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
}

TEST_F(PrintTreeViewTest, AClickOnATextOnlyHighlightsItsRow)
{
    ShownTree tree;
    ASSERT_TRUE(tree.waitUntilShown());
    const QSignalSpy ticks(&tree.model(), &PrintTreeModel::ticksChanged);
    tree.click(textPlace(tree.view(), tree.below(2)));
    EXPECT_EQ(tree.view().currentIndex(), tree.below(2));
    // Not with Ctrl either (OpenRocket's accident, not ported).
    QTest::mouseClick(tree.view().viewport(), Qt::LeftButton, Qt::ControlModifier,
                      textPlace(tree.view(), tree.below(3)));
    EXPECT_EQ(tree.view().currentIndex(), tree.below(3));
    EXPECT_EQ(ticks.count(), 0);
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
