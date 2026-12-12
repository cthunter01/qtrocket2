#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableDelegate.h"

#include <QApplication>
#include <QColor>
#include <QModelIndex>
#include <QObject>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRect>
#include <QSize>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QWidget>

#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"

namespace QtRocket::Gui
{

namespace
{

/// The style of @p option's widget, the application's without one.
[[nodiscard]] QStyle* styleOf(const QStyleOptionViewItem& option)
{
    return option.widget != nullptr ? option.widget->style() : QApplication::style();
}

}  // namespace

ComponentAnalysisTableDelegate::ComponentAnalysisTableDelegate(QObject* parent)
  : QStyledItemDelegate(parent)
{
}

ComponentAnalysisTableDelegate::~ComponentAnalysisTableDelegate() = default;

int ComponentAnalysisTableDelegate::indentOf(const QModelIndex& index)
{
    if (index.column() != 0)
    {
        return 0;
    }
    return index.data(ComponentAnalysisTableModel::kHierarchyDepthRole).toInt() *
           ComponentAnalysisTableModel::kComponentHierarchyIndent;
}

void ComponentAnalysisTableDelegate::paintBackground(QPainter*                   painter,
                                                     const QStyleOptionViewItem& option,
                                                     const QModelIndex&          index) const
{
    QStyleOptionViewItem whole = option;
    initStyleOption(&whole, index);
    styleOf(option)->drawPrimitive(QStyle::PE_PanelItemViewItem, &whole, painter, whole.widget);
}

void ComponentAnalysisTableDelegate::paintStripes(QPainter*                   painter,
                                                  const QStyleOptionViewItem& option,
                                                  const QModelIndex&          index) const
{
    paintBackground(painter, option, index);
    const bool   selected = (option.state & QStyle::State_Selected) != 0;
    const QColor color =
        option.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
    const QRect& cell   = option.rect;
    const int    height = cell.height();
    painter->save();
    painter->setClipRect(cell);
    painter->setPen(QPen(color, kStripeWidth));
    // StripedLabelUI.paint(): from (x, height) up to (x + height, 0), x from -height.
    for (int x = -height; x < cell.width(); x += kStripeWidth + kStripeSpacing)
    {
        painter->drawLine(cell.left() + x, cell.top() + height, cell.left() + x + height,
                          cell.top());
    }
    painter->restore();
}

void ComponentAnalysisTableDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                           const QModelIndex& index) const
{
    if (index.data(ComponentAnalysisTableModel::kStripedRole).toBool())
    {
        paintStripes(painter, option, index);
        return;
    }
    const int indent = indentOf(index);
    if (indent <= 0)
    {
        QStyledItemDelegate::paint(painter, option, index);
        return;
    }
    // The background over the whole cell, the content indented (Java: an empty border inside the
    // label, whose background is painted under it).
    paintBackground(painter, option, index);
    QStyleOptionViewItem content = option;
    content.rect.setLeft(content.rect.left() + indent);
    QStyledItemDelegate::paint(painter, content, index);
}

QSize ComponentAnalysisTableDelegate::sizeHint(const QStyleOptionViewItem& option,
                                               const QModelIndex&          index) const
{
    return QStyledItemDelegate::sizeHint(option, index) + QSize(indentOf(index), 0);
}

}  // namespace QtRocket::Gui
