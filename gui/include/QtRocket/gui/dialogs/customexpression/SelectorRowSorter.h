#pragma once

#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QSortFilterProxyModel>

#include "QtRocket/gui/util/TableSortKeys.h"

class QAbstractItemModel;
class QHeaderView;

namespace QtRocket::Gui
{

/// The row order of the Operator Selector's and the Variable Selector's tables: the
/// TableRowSorter that their JTables make (OperatorSelector.java:64 and VariableSelector.java:68,
/// setAutoCreateRowSorter(true)), as a proxy of the selector's table model (OperatorTableModel,
/// VariableTableModel). Every column of both models is of Java's class Object, whose
/// TableRowSorter compares the cells' texts (toString()) with Collator.getInstance(): here the
/// display role's texts by JavaCollator::compare() (tertiary). The sort keys are TableSortKeys:
/// none at first (the model's order, as Java's sorter sorts nothing until a header is clicked);
/// a click on a header of the view connectHeader() was given toggles them (toggleSortOrder()),
/// and the primary key's column shows the sort arrow. Equal rows keep the model's order. Nothing
/// is filtered out.
///
/// The view must not sort itself (QTableView::setSortingEnabled() stays off): the keys decide
/// the whole order (lessThan()), Qt's sort column is only its trigger.
class SelectorRowSorter final : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    /// The rows of @p source, which must outlive this model, in the model's order.
    SelectorRowSorter(QAbstractItemModel& source, QObject* parent);
    ~SelectorRowSorter() override;
    SelectorRowSorter(const SelectorRowSorter&)            = delete;
    SelectorRowSorter& operator=(const SelectorRowSorter&) = delete;
    SelectorRowSorter(SelectorRowSorter&&)                 = delete;
    SelectorRowSorter& operator=(SelectorRowSorter&&)      = delete;

    /// The sort keys, the primary key first (TableRowSorter.getSortKeys()).
    [[nodiscard]] const TableSortKeys& sortKeys() const noexcept { return m_sortKeys; }

    /// A click on the header of the column @p column (toggleSortOrder()): its key toggles
    /// (TableSortKeys::toggle()) and the rows are sorted again; the views' indexes, their
    /// selections too, stay on their rows.
    /// @throws BugError for a column outside the model
    void toggleSortOrder(int column);

    /// Makes @p header, the horizontal header of a view of this model, the table's header: a
    /// click on a section is toggleSortOrder(), and the primary key's column shows the sort arrow.
    /// The model follows only the last header given.
    void connectHeader(QHeaderView& header);

    /// The model row of the view row @p row (convertRowIndexToModel()), -1 for none.
    [[nodiscard]] int modelRow(int row) const;

Q_SIGNALS:
    /// The sort keys changed (toggleSortOrder()).
    void sortKeysChanged();

protected:
    [[nodiscard]] bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    /// Shows the primary key's sort arrow on the header.
    void updateSortIndicator();

    TableSortKeys         m_sortKeys;
    QPointer<QHeaderView> m_header;
};

}  // namespace QtRocket::Gui
