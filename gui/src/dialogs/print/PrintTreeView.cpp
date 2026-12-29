#include "QtRocket/gui/dialogs/print/PrintTreeView.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QEvent>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QMouseEvent>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QSize>
#include <QTreeView>
#include <QWidget>
#include <Qt>

#include "PressedIndex.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

PrintTreeView::PrintTreeView(PrintTreeModel& model, QWidget* parent)
  : QTreeView(parent), m_model(&model)
{
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setItemsExpandable(false);
    setExpandsOnDoubleClick(false);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    QTreeView::setModel(&model);
    // The rows never change: the tree stays expanded.
    expandAll();
    setCurrentIndex(model.index(0, 0));
}

PrintTreeView::~PrintTreeView() = default;

void PrintTreeView::setModel(QAbstractItemModel* /*model*/)
{
    bug("The print tree shows its own model only");
}

QSize PrintTreeView::sizeHint() const
{
    return kPreferredSize;
}

void PrintTreeView::drawBranches(QPainter* /*painter*/, const QRect& /*rect*/,
                                 const QModelIndex& /*index*/) const
{
}

void PrintTreeView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
    {
        const QModelIndex pressed = indexAt(event->position().toPoint());
        if (pressed.isValid())
        {
            makePressedIndexCurrent(*this, pressed);
        }
    }
    QTreeView::mousePressEvent(event);
}

QItemSelectionModel::SelectionFlags PrintTreeView::selectionCommand(const QModelIndex& index,
                                                                    const QEvent* /*event*/) const
{
    return index.isValid() ? QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows
                           : QItemSelectionModel::SelectionFlags(QItemSelectionModel::NoUpdate);
}

}  // namespace QtRocket::Gui
