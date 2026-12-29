#pragma once

#include <QItemSelectionModel>
#include <QObject>
#include <QSize>
#include <QTreeView>

class QAbstractItemModel;
class QEvent;
class QModelIndex;
class QMouseEvent;
class QPainter;
class QRect;
class QWidget;

namespace QtRocket::Gui
{

class PrintTreeModel;

/// The print dialog's tree of what can be printed (OpenRocket's RocketPrintTree, a JTree, with its
/// CheckTreeManager, swing gui/print/components/): a QTreeView of a PrintTreeModel.
///
/// - No header, no expand handle and no branch line (Java removes the two icons, and setShowsRoot-
///   Handles(false)); the tree is always expanded: no row collapses, by a double-click or a key
///   (Java's TreeWillExpandListener vetoes it).
/// - One row is highlighted, the current one: the first when the view is made (Java's manager
///   highlights the last row it shows before the dialog expands the tree: the rocket's).
/// - A click of the left button on a row's box ticks or unticks it and highlights the row; one on
///   its text only highlights it. A row that shows in part stays where it is. A drag selects and
///   scrolls nothing. Return is left to the dialog's default button.
/// - The preferred size is the dialog's (PrintDialog.java:135: 400 by 200).
///
/// OpenRocket bug fixed here: bug 253, "The print tree's boxes cannot be toggled from the
/// keyboard" (CheckTreeManager listens to the mouse only): Space ticks or unticks the current row.
///
/// Not ported:
/// - a Ctrl+click on a row's text ticks it in OpenRocket, an accident (JTree gives the clicked path
///   to addSelectionPath(), which RocketPrintTree.java:154-156 overrides for the ticks); here it
///   does what a click does;
/// - several highlighted rows (Shift with a click), which have no use;
/// - what CheckTreeManager.mouseClicked() takes for a click on a box: one of any button, the right
///   one too (which highlights nothing), and anywhere in the strip as wide as a check box at the
///   row's start, over the row's whole height; here the left button's, on the box itself.
///
/// The model must outlive the view; the view shows no other (setModel() is a BugError).
class PrintTreeView final : public QTreeView
{
    Q_OBJECT

public:
    /// What sizeHint() answers.
    static constexpr QSize kPreferredSize{400, 200};

    /// The view of @p model, which must outlive it.
    explicit PrintTreeView(PrintTreeModel& model, QWidget* parent = nullptr);
    ~PrintTreeView() override;
    PrintTreeView(const PrintTreeView&)            = delete;
    PrintTreeView& operator=(const PrintTreeView&) = delete;
    PrintTreeView(PrintTreeView&&)                 = delete;
    PrintTreeView& operator=(PrintTreeView&&)      = delete;

    /// The model, set at construction.
    [[nodiscard]] PrintTreeModel& printModel() const noexcept { return *m_model; }

    /// A BugError: the view shows its own model only.
    void setModel(QAbstractItemModel* model) override;

    [[nodiscard]] QSize sizeHint() const override;

protected:
    /// Nothing: no branch line, no handle.
    void drawBranches(QPainter* painter, const QRect& rect,
                      const QModelIndex& index) const override;
    /// Makes the pressed row current first: Qt's delegate takes a press on a check box, which
    /// would leave the current row, and so what Space toggles next, where it was.
    void mousePressEvent(QMouseEvent* event) override;
    /// Nothing while a button is held (a JTree selects nothing on a drag): Qt's view would select
    /// the rows it passes and, near an edge, scroll the pressed row away from under the mouse.
    void mouseMoveEvent(QMouseEvent* event) override;
    /// The row @p index alone, whatever the keys held (Qt's single selection takes a selected row
    /// out at a Ctrl+click, which would leave no row highlighted), and no change for no row.
    [[nodiscard]] QItemSelectionModel::SelectionFlags selectionCommand(
        const QModelIndex& index, const QEvent* event) const override;

private:
    PrintTreeModel* m_model;
};

}  // namespace QtRocket::Gui
