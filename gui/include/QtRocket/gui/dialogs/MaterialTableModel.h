#pragma once

#include <cstddef>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/material/Material.h"

class QHeaderView;

namespace QtRocket
{
class MaterialStorage;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The table of the preferences dialog's Materials page (OpenRocket: MaterialEditPanel's
/// ColumnTableModel with its six Columns, its row snapshot and the JTable's TableRowSorter, swing
/// gui/dialogs/preferences/MaterialEditPanel.java:59-178, 381-401, 543-577).
///
/// The rows: one snapshot of the materials (snapshot(), Java's materialRows, the model rows of
/// Java's table), in this order: the application's bulk materials, the document's bulk materials,
/// the application's surface materials, the document's, the application's line materials, the
/// document's, each in its database's order (MaterialDatabase: Material::compareTo). The model
/// reads the two storages when it is made and in refresh(), never else: it does not listen to
/// them (MaterialEditPanelTest.materialRowsRemainReadableWhileDatabaseChanges pins that a material
/// removed meanwhile stays a readable row until the page refreshes the table), so a row holds a
/// copy of its material.
///
/// The model sorts itself and is no QSortFilterProxyModel (Qt's sorts by one column, Java's
/// TableRowSorter by up to three keys with the model order last: TableSortKeys): its rows are the
/// view's rows, the snapshot sorted by the sort keys, equal rows in the snapshot's order
/// (snapshotRow() is Java's convertRowIndexToModel(), rowOfSnapshot() its convertRowIndexToView()).
/// A new model has no sort keys (Java's setAutoCreateRowSorter(true) sorts nothing at first); a
/// header click (toggleSortOrder(), connectHeader()) toggles them as DefaultRowSorter does. A new
/// order moves the indexes the views keep with their snapshot rows (a layout change), so that a
/// selection stays on its materials, as JTable keeps it by model row across a new sort order.
/// refresh() takes a new snapshot as a model reset: the views clear their selections (Java's
/// fireTableDataChanged()) and the sort keys stay.
///
/// The columns (columnName(), cellText()):
/// - "Material" (matedtpan.col.Material): the material's name;
/// - "Type" (matedtpan.col.Type): the type's name (Material.Type.toString(): "Bulk", "Surface",
///   "Line");
/// - "Density" (matedtpan.col.Density): the density as a Value in the default unit of the type's
///   unit group ("2.7 g/cm^3", "67 g/m^2", "1.8 g/m": UnitGroup::toValue());
/// - "Shear Modulus (G)" (matedtpan.col.ShearModulus): for a bulk material with a shear modulus
///   above 0, the shear modulus in the unit GPa, whatever the default unit ("0.875 GPa"); else
///   nothing;
/// - "Group" (matedtpan.col.Group): the group's name ("Paper Products");
/// - "Scope" (matedtpan.col.Scope): "Document" (matedtpan.col.Scope.Document) for a document
///   material, else "Application" (matedtpan.col.Scope.Application).
/// The texts are made when they are asked for, in the default units of that moment, as Java's
/// columns make their values whenever the table paints them (a unit chosen on the Units page shows
/// when the Materials page is shown again); a row's order changes only with the sort keys and
/// refresh(), as Java's row sorter sorts only then. Every cell is left-aligned, none editable.
///
/// The comparators of the sort keys (Java's TableRowSorter, by the columns' classes): the Density
/// column, whose class is Value, by Value::compareTo() (the unit's name first, by
/// String.compareTo(), then the value in the unit: every density in g/cm^3 before those in
/// g/m, then those in g/m^2); every other column, of the class Object, by the tertiary Java
/// collator on the cell's text (JavaCollator::compare(), Collator.getInstance() on toString()), so
/// that the Shear Modulus column sorts as text ("10 GPa" before "2 GPa"), as in OpenRocket. The
/// values are made when the rows are sorted, in the default units of then.
///
/// A row whose material is not user-defined (a built-in material) is dimmed (isDimmed(),
/// kDimmedRole; the foreground role gives it Java's Color.GRAY, 128, 128, 128), selected or not.
///
/// Deviation from OpenRocket (bug 77): Java's MaterialCellRenderer reads the material of the
/// VIEW row's index as a model row (MaterialEditPanel.java:560, getMaterial(row) without
/// convertRowIndexToModel()), so that once the table is sorted it greys rows of user-defined
/// materials and draws built-in ones normally. Here a row is dimmed by its own material.
///
/// The storages must outlive the model. Not copyable.
class MaterialTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in Java's order.
    static constexpr int kMaterialColumn     = 0;
    static constexpr int kTypeColumn         = 1;
    static constexpr int kDensityColumn      = 2;
    static constexpr int kShearModulusColumn = 3;
    static constexpr int kGroupColumn        = 4;
    static constexpr int kScopeColumn        = 5;
    static constexpr int kColumnCount        = 6;

    /// The role of whether a row is dimmed (isDimmed()), a bool, in every column.
    static constexpr int kDimmedRole = Qt::UserRole + 1;

    /// The table of the materials of @p application and @p document (the application's materials
    /// and those of the page's design, getDocumentMaterials()), read now, without sort keys. Both
    /// must outlive the model.
    MaterialTableModel(const MaterialStorage& application, const MaterialStorage& document,
                       QObject* parent);
    ~MaterialTableModel() override;
    MaterialTableModel(const MaterialTableModel&)            = delete;
    MaterialTableModel& operator=(const MaterialTableModel&) = delete;
    MaterialTableModel(MaterialTableModel&&)                 = delete;
    MaterialTableModel& operator=(MaterialTableModel&&)      = delete;

    [[nodiscard]] int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    /// cellText() for the display role; Java's Color.GRAY for the foreground role of a dimmed
    /// row; isDimmed() for kDimmedRole; nothing else.
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    /// columnName() for the display role of a horizontal section; nothing for the vertical
    /// header (Java's table has no row header).
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;
    /// Enabled and selectable, never editable.
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    /// The header of @p column (see the class comment).
    /// @throws BugError for a column outside the table
    [[nodiscard]] static QString columnName(int column);

    /// The text @p material shows in @p column, in the default units of now (see the class
    /// comment).
    /// @throws BugError for a column outside the table, or the density of a CUSTOM material
    ///         (Java: IllegalStateException; no storage holds one)
    [[nodiscard]] static QString cellText(const Material& material, int column);

    // ---- the rows

    /// The snapshot, in its order (Java's materialRows: the model rows).
    [[nodiscard]] const std::vector<Material>& snapshot() const noexcept { return m_snapshot; }

    /// The index in snapshot() of the row @p row (Java's convertRowIndexToModel()).
    /// @throws BugError when @p row is not a row of the table
    [[nodiscard]] std::size_t snapshotRow(int row) const;

    /// The row of the snapshot's material @p snapshotIndex (Java's convertRowIndexToView()).
    /// @throws BugError when @p snapshotIndex is outside the snapshot
    [[nodiscard]] int rowOfSnapshot(std::size_t snapshotIndex) const;

    /// The material of the row @p row (a copy the snapshot took).
    /// @throws BugError when @p row is not a row of the table
    [[nodiscard]] const Material& material(int row) const;

    /// The text the row @p row shows in @p column (cellText() of its material).
    /// @throws BugError when @p row or @p column is outside the table
    [[nodiscard]] QString cellText(int row, int column) const;

    /// Whether the row @p row is dimmed: its material is not user-defined (see the class
    /// comment, OpenRocket bug 77).
    /// @throws BugError when @p row is not a row of the table
    [[nodiscard]] bool isDimmed(int row) const;

    // ---- the order

    /// The sort keys, the primary key first (TableRowSorter.getSortKeys()).
    [[nodiscard]] const TableSortKeys& sortKeys() const noexcept { return m_sortKeys; }

    /// A click on the header of @p column: its sort key toggles (TableSortKeys::toggle()), and
    /// the rows are sorted again (the views' indexes stay on their materials).
    /// @throws BugError for a column outside the table
    void toggleSortOrder(int column);

    /// Replaces the sort keys (setSortKeys(); none for the snapshot's order) and sorts the rows
    /// again.
    /// @throws BugError for a column outside the table or one named twice
    void setSortKeys(std::vector<TableSortKeys::SortKey> keys);

    /// Makes @p header, the horizontal header of a view of this model, the table's header: a click
    /// on a section is toggleSortOrder(), and the primary key's column shows the sort arrow. The
    /// view must not sort itself (QTableView::setSortingEnabled() stays off). The model follows
    /// only the last header given.
    void connectHeader(QHeaderView& header);

    // ---- reading

    /// Takes a new snapshot of the two storages and sorts it by the sort keys, as a model reset
    /// (Java's refreshMaterials() and fireTableDataChanged(): the views' selections are cleared,
    /// the sort keys stay), then refreshed().
    void refresh();

Q_SIGNALS:
    /// The sort keys changed (toggleSortOrder(), setSortKeys()).
    void sortKeysChanged();

    /// refresh() took a new snapshot and the views were told.
    void refreshed();

private:
    /// The snapshot of the two storages now (see the class comment).
    [[nodiscard]] std::vector<Material> readSnapshot() const;
    /// The snapshot's indices in the order of the sort keys.
    [[nodiscard]] std::vector<std::size_t> sortedOrder() const;
    /// Sorts the rows again by the keys, moving the views' indexes with their materials.
    void resort();
    /// Shows the primary key's sort arrow on the header.
    void updateSortIndicator();
    /// A BugError unless @p row is a row of the table.
    void checkRow(int row) const;

    const MaterialStorage* m_application;
    const MaterialStorage* m_document;
    /// Declared before the rows, which the constructor sorts by them.
    TableSortKeys         m_sortKeys{kColumnCount};
    std::vector<Material> m_snapshot;
    /// The snapshot index of each row, in the rows' order.
    std::vector<std::size_t> m_order;
    QPointer<QHeaderView>    m_header;
};

}  // namespace QtRocket::Gui
