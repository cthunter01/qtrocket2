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
#include <QScopeGuard>
#include <QSize>
#include <QTreeView>
#include <QWidget>
#include <Qt>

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
    // Neither setCurrentIndex() nor, half a second after the press, the view may scroll a row that
    // shows in part.
    const bool autoScroll = hasAutoScroll();
    setAutoScroll(false);
    const auto restore = qScopeGuard([this, autoScroll] { setAutoScroll(autoScroll); });
    if (event->button() == Qt::LeftButton)
    {
        const QModelIndex pressed = indexAt(event->position().toPoint());
        if (pressed.isValid())
        {
            setCurrentIndex(pressed);
        }
    }
    QTreeView::mousePressEvent(event);
}

void PrintTreeView::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() == Qt::NoButton)
    {
        QTreeView::mouseMoveEvent(event);
    }
}

QItemSelectionModel::SelectionFlags PrintTreeView::selectionCommand(const QModelIndex& index,
                                                                    const QEvent*      event) const
{
    // The release of a press below the rows would select the row it is on.
    const bool released = event != nullptr && event->type() == QEvent::MouseButtonRelease;
    return index.isValid() && !released
               ? QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows
               : QItemSelectionModel::SelectionFlags(QItemSelectionModel::NoUpdate);
}

}  // namespace QtRocket::Gui
