#pragma once

#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QSortFilterProxyModel>

#include "QtRocket/gui/util/TableSortKeys.h"

class QHeaderView;

namespace QtRocket::Gui
{

class LandingDispersionRunTableModel;

/// The row order of the Monte Carlo results dialog's "Trajectory outcomes" table: the
/// TableRowSorter its JTable makes (LandingDispersionResultsDialog.java:214,
/// setAutoCreateRowSorter(true)), as a proxy of the dialog's LandingDispersionRunTableModel. The
/// sort keys are TableSortKeys: none at first (the model's order: the nominal trajectory, then the
/// runs), a click on a header of the view connectHeader() was given toggles them
/// (toggleSortOrder()), and the primary key's column shows the sort arrow. Equal rows keep the
/// model's order. Nothing is filtered out. The keys stay when the model is reset (a body chosen:
/// Java's sorter sorts the new rows by the same keys).
///
/// The columns' comparators, as TableRowSorter's for the model's column classes, but for the
/// numbers:
/// - the run (Java's Integer column): by the run's number, the nominal trajectory's 0 first;
/// - the status (a String column): its text by JavaCollator::compare() (Collator.getInstance(),
///   tertiary);
/// - the numbers (LandingDispersionRunTableModel::kSortValueRole): by value, as Java's
///   Double.compare() (MathUtil::javaDoubleCompare()); an empty cell before every number
///   (TableSortKeys::compareMissingFirst()), where OpenRocket's empty text sorts too. OpenRocket
///   bug 157: OpenRocket's columns hold the formatted texts and sort them as text, so that "10.5"
///   comes before "9.2"; QtRocket's sort the values.
///
/// The view must not sort itself (QTableView::setSortingEnabled() stays off): the keys decide
/// the whole order (lessThan()), Qt's sort column is only its trigger.
class LandingDispersionRunTableSorter final : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    /// The rows of @p source, which must outlive this model, in the model's order.
    LandingDispersionRunTableSorter(LandingDispersionRunTableModel& source, QObject* parent);
    ~LandingDispersionRunTableSorter() override;
    LandingDispersionRunTableSorter(const LandingDispersionRunTableSorter&)            = delete;
    LandingDispersionRunTableSorter& operator=(const LandingDispersionRunTableSorter&) = delete;
    LandingDispersionRunTableSorter(LandingDispersionRunTableSorter&&)                 = delete;
    LandingDispersionRunTableSorter& operator=(LandingDispersionRunTableSorter&&)      = delete;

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

protected:
    [[nodiscard]] bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    /// Shows the primary key's sort arrow on the header.
    void updateSortIndicator();

    TableSortKeys         m_sortKeys;
    QPointer<QHeaderView> m_header;
};

}  // namespace QtRocket::Gui
