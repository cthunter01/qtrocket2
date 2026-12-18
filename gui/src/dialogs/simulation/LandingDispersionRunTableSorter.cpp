#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableSorter.h"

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

#include "QtRocket/gui/dialogs/simulation/LandingDispersionRunTableModel.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/util/JavaCollator.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

/// The value the cell @p index sorts by (kSortValueRole); nullopt for an empty cell.
[[nodiscard]] std::optional<double> sortValueAt(const QModelIndex& index)
{
    const QVariant value = index.data(LandingDispersionRunTableModel::kSortValueRole);
    if (!value.isValid())
    {
        return std::nullopt;
    }
    return value.toDouble();
}

}  // namespace

LandingDispersionRunTableSorter::LandingDispersionRunTableSorter(
    LandingDispersionRunTableModel& source, QObject* parent)
  : QSortFilterProxyModel(parent), m_sortKeys(source.columnCount())
{
    setSourceModel(&source);
    // The keys decide the whole order (lessThan()); Qt's sort column is only its trigger.
    sort(0, Qt::AscendingOrder);
}

LandingDispersionRunTableSorter::~LandingDispersionRunTableSorter() = default;

void LandingDispersionRunTableSorter::toggleSortOrder(int column)
{
    m_sortKeys.toggle(column);
    invalidate();
    updateSortIndicator();
}

void LandingDispersionRunTableSorter::connectHeader(QHeaderView& header)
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
                    QStringLiteral("Trajectory outcomes header")));
    updateSortIndicator();
}

int LandingDispersionRunTableSorter::modelRow(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        return -1;
    }
    return mapToSource(index(row, 0)).row();
}

bool LandingDispersionRunTableSorter::lessThan(const QModelIndex& left,
                                               const QModelIndex& right) const
{
    const QAbstractItemModel* const source = sourceModel();
    const auto compare = [source](int column, int rowA, int rowB) -> std::weak_ordering {
        const QModelIndex a = source->index(rowA, column);
        const QModelIndex b = source->index(rowB, column);
        if (LandingDispersionRunTableModel::sortsAsText(column))
        {
            // TableRowSorter's comparator of a String column: Collator.getInstance().
            return JavaCollator::compare(QtStrings::toUtf8(a.data(Qt::DisplayRole).toString()),
                                         QtStrings::toUtf8(b.data(Qt::DisplayRole).toString())) <=>
                   0;
        }
        // OpenRocket bug 157: the run's number (an Integer column) and the numbers by value, an
        // empty cell first, where OpenRocket compares the numbers' texts.
        return TableSortKeys::compareMissingFirst(
            sortValueAt(a), sortValueAt(b),
            [](double x, double y) { return MathUtil::javaDoubleCompare(x, y); });
    };
    return std::is_lt(m_sortKeys.compareRows(left.row(), right.row(), compare));
}

void LandingDispersionRunTableSorter::updateSortIndicator()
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
