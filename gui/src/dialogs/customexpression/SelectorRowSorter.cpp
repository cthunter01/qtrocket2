#include "QtRocket/gui/dialogs/customexpression/SelectorRowSorter.h"

#include <compare>
#include <optional>

#include <QAbstractItemModel>
#include <QHeaderView>
#include <QModelIndex>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/util/JavaCollator.h"

namespace QtRocket::Gui
{

SelectorRowSorter::SelectorRowSorter(QAbstractItemModel& source, QObject* parent)
  : QSortFilterProxyModel(parent), m_sortKeys(source.columnCount())
{
    setSourceModel(&source);
    // The keys decide the whole order (lessThan()); Qt's sort column is only its trigger.
    sort(0, Qt::AscendingOrder);
}

SelectorRowSorter::~SelectorRowSorter() = default;

void SelectorRowSorter::toggleSortOrder(int column)
{
    m_sortKeys.toggle(column);
    invalidate();
    updateSortIndicator();
    Q_EMIT sortKeysChanged();
}

void SelectorRowSorter::connectHeader(QHeaderView& header)
{
    if (!m_header.isNull())
    {
        QObject::disconnect(m_header, nullptr, this, nullptr);
    }
    m_header = &header;
    header.setSectionsClickable(true);
    header.setSortIndicatorShown(true);
    connect(&header, &QHeaderView::sectionClicked, this,
            guarded([this](int section) { toggleSortOrder(section); },
                    QStringLiteral("Selector table header")));
    updateSortIndicator();
}

int SelectorRowSorter::modelRow(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        return -1;
    }
    return mapToSource(index(row, 0)).row();
}

bool SelectorRowSorter::lessThan(const QModelIndex& left, const QModelIndex& right) const
{
    const QAbstractItemModel* const source = sourceModel();
    return std::is_lt(
        m_sortKeys.compareRows(left.row(), right.row(), [source](int column, int rowA, int rowB) {
            // TableRowSorter's comparator of a column of the class Object: Collator.getInstance()
            // on the cells' toString().
            const QString a = source->index(rowA, column).data(Qt::DisplayRole).toString();
            const QString b = source->index(rowB, column).data(Qt::DisplayRole).toString();
            return JavaCollator::compare(QtStrings::toUtf8(a), QtStrings::toUtf8(b));
        }));
}

void SelectorRowSorter::updateSortIndicator()
{
    if (m_header.isNull())
    {
        return;
    }
    const std::optional<TableSortKeys::SortKey> primary = m_sortKeys.primaryKey();
    if (!primary.has_value())
    {
        m_header->setSortIndicator(-1, Qt::AscendingOrder);
        return;
    }
    m_header->setSortIndicator(primary->column,
                               primary->order == TableSortKeys::SortOrder::ASCENDING
                                   ? Qt::AscendingOrder
                                   : Qt::DescendingOrder);
}

}  // namespace QtRocket::Gui
