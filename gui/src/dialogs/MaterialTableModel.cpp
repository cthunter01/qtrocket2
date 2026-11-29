#include "QtRocket/gui/dialogs/MaterialTableModel.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QBrush>
#include <QColor>
#include <QHeaderView>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/util/EnumText.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/unit/Value.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/JavaCollator.h"

namespace QtRocket::Gui
{

namespace
{

/// The types in the snapshot's order (MaterialEditPanel.refreshMaterials()).
constexpr std::array<Material::Type, 3> kSnapshotTypes{
    Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE};

/// Java's Color.GRAY, the foreground of a dimmed row (MaterialCellRenderer).
constexpr int kGrayLevel = 128;

/// A BugError unless @p column is a column of the table.
void checkColumn(int column)
{
    if (column < 0 || column >= MaterialTableModel::kColumnCount)
    {
        bug("MaterialTableModel: the column " + std::to_string(column) +
            " is not one of the table's");
    }
}

/// The density of @p material as Java's Density column makes it: a Value in the default unit of
/// the type's unit group.
/// @throws BugError for a CUSTOM material
[[nodiscard]] Value densityValue(const Material& material)
{
    if (material.getType() == Material::Type::CUSTOM)
    {
        // Java: IllegalStateException("Material type CUSTOM").
        bug("MaterialTableModel: a CUSTOM material has no density column");
    }
    return unitGroup(unitGroupId(material.getType())).toValue(material.getDensity());
}

/// The Shear Modulus column's text of @p material (MaterialEditPanel.java:115-143).
[[nodiscard]] QString shearModulusText(const Material& material)
{
    const double shearModulus = material.getInPlaneShearModulus();
    // Only shown for bulk materials, in GPa whatever the default unit.
    if (material.getType() != Material::Type::BULK || !(shearModulus > 0))
    {
        return {};
    }
    const UnitGroup& group = unitGroup(UnitGroupId::SHEAR_MODULUS);
    if (const Unit* const gpa = group.getUnit("GPa"); gpa != nullptr)
    {
        return QtStrings::unitTextWithUnit(*gpa, shearModulus);
    }
    // Java's fallback when the group has no GPa: its default unit.
    return QtStrings::fromUtf8(group.toStringUnit(shearModulus));
}

/// What the sort keys compare of the rows: each row's texts, as UTF-8 for the collator, and its
/// density, all made when the rows are sorted.
class SortCells
{
public:
    explicit SortCells(const std::vector<Material>& snapshot)
    {
        m_texts.reserve(snapshot.size());
        m_densities.reserve(snapshot.size());
        for (const Material& material : snapshot)
        {
            std::array<std::string, MaterialTableModel::kColumnCount> texts;
            for (int column = 0; column < MaterialTableModel::kColumnCount; ++column)
            {
                if (column != MaterialTableModel::kDensityColumn)
                {
                    texts.at(static_cast<std::size_t>(column)) =
                        QtStrings::toUtf8(MaterialTableModel::cellText(material, column));
                }
            }
            m_texts.push_back(std::move(texts));
            m_densities.push_back(densityValue(material));
        }
    }

    /// How @p column orders the snapshot rows @p a and @p b, ascending (see the class comment of
    /// MaterialTableModel).
    [[nodiscard]] int compare(int column, int a, int b) const
    {
        const auto rowA = static_cast<std::size_t>(a);
        const auto rowB = static_cast<std::size_t>(b);
        if (column == MaterialTableModel::kDensityColumn)
        {
            return m_densities.at(rowA).compareTo(m_densities.at(rowB));
        }
        const auto cell = static_cast<std::size_t>(column);
        return JavaCollator::compare(m_texts.at(rowA).at(cell), m_texts.at(rowB).at(cell));
    }

private:
    std::vector<std::array<std::string, MaterialTableModel::kColumnCount>> m_texts;
    std::vector<Value>                                                     m_densities;
};

}  // namespace

MaterialTableModel::MaterialTableModel(const MaterialStorage& application,
                                       const MaterialStorage& document, QObject* parent)
  : QAbstractTableModel(parent),
    m_application(&application),
    m_document(&document),
    m_snapshot(readSnapshot()),
    m_order(sortedOrder())
{
}

MaterialTableModel::~MaterialTableModel() = default;

int MaterialTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_order.size());
}

int MaterialTableModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : kColumnCount;
}

QVariant MaterialTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.parent().isValid() || index.row() >= rowCount() ||
        index.column() >= kColumnCount)
    {
        return {};
    }
    switch (role)
    {
        case Qt::DisplayRole:
            return cellText(index.row(), index.column());
        case Qt::ForegroundRole:
            return isDimmed(index.row())
                       ? QVariant(QBrush(QColor(kGrayLevel, kGrayLevel, kGrayLevel)))
                       : QVariant();
        case kDimmedRole:
            return isDimmed(index.row());
        default:
            return {};
    }
}

QVariant MaterialTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole || section < 0 ||
        section >= kColumnCount)
    {
        return {};
    }
    return columnName(section);
}

Qt::ItemFlags MaterialTableModel::flags(const QModelIndex& index) const
{
    if (!index.isValid())
    {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QString MaterialTableModel::columnName(int column)
{
    checkColumn(column);
    switch (column)
    {
        case kMaterialColumn:
            //: matedtpan.col.Material
            return tr("Material");
        case kTypeColumn:
            //: matedtpan.col.Type
            return tr("Type");
        case kDensityColumn:
            //: matedtpan.col.Density
            return tr("Density");
        case kShearModulusColumn:
            //: matedtpan.col.ShearModulus
            return tr("Shear Modulus (G)");
        case kGroupColumn:
            //: matedtpan.col.Group
            return tr("Group");
        default:
            //: matedtpan.col.Scope
            return tr("Scope");
    }
}

QString MaterialTableModel::cellText(const Material& material, int column)
{
    checkColumn(column);
    switch (column)
    {
        case kMaterialColumn:
            return QtStrings::fromUtf8(material.getName());
        case kTypeColumn:
            return enumText(material.getType());
        case kDensityColumn:
            return QtStrings::fromUtf8(densityValue(material).toString());
        case kShearModulusColumn:
            return shearModulusText(material);
        case kGroupColumn:
            return enumText(material.getGroup());
        default:
            return material.isDocumentMaterial()
                       //: matedtpan.col.Scope.Document
                       ? tr("Document")
                       //: matedtpan.col.Scope.Application
                       : tr("Application");
    }
}

// ------------------------------------------------------------------------------------ the rows

std::size_t MaterialTableModel::snapshotRow(int row) const
{
    checkRow(row);
    return m_order.at(static_cast<std::size_t>(row));
}

int MaterialTableModel::rowOfSnapshot(std::size_t snapshotIndex) const
{
    if (snapshotIndex >= m_snapshot.size())
    {
        bug("MaterialTableModel: the snapshot has no material " + std::to_string(snapshotIndex));
    }
    for (std::size_t row = 0; row < m_order.size(); ++row)
    {
        if (m_order[row] == snapshotIndex)
        {
            return static_cast<int>(row);
        }
    }
    QTROCKET_UNREACHABLE();
}

const Material& MaterialTableModel::material(int row) const
{
    return m_snapshot.at(snapshotRow(row));
}

QString MaterialTableModel::cellText(int row, int column) const
{
    return cellText(material(row), column);
}

bool MaterialTableModel::isDimmed(int row) const
{
    // OpenRocket bug 77: the row's own material, not the snapshot's material at the row's index.
    return !material(row).isUserDefined();
}

void MaterialTableModel::checkRow(int row) const
{
    if (row < 0 || row >= rowCount())
    {
        bug("MaterialTableModel: the row " + std::to_string(row) + " is not one of the table's");
    }
}

// ------------------------------------------------------------------------------------ the order

void MaterialTableModel::toggleSortOrder(int column)
{
    m_sortKeys.toggle(column);
    resort();
    updateSortIndicator();
    Q_EMIT sortKeysChanged();
}

void MaterialTableModel::setSortKeys(std::vector<TableSortKeys::SortKey> keys)
{
    m_sortKeys.setKeys(std::move(keys));
    resort();
    updateSortIndicator();
    Q_EMIT sortKeysChanged();
}

void MaterialTableModel::connectHeader(QHeaderView& header)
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
                    QStringLiteral("Materials table header")));
    updateSortIndicator();
}

void MaterialTableModel::updateSortIndicator()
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

std::vector<std::size_t> MaterialTableModel::sortedOrder() const
{
    std::vector<int> rows(m_snapshot.size());
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        rows[row] = static_cast<int>(row);
    }
    if (!m_sortKeys.keys().empty())
    {
        const SortCells cells(m_snapshot);
        m_sortKeys.sortRows(
            rows, [&cells](int column, int a, int b) { return cells.compare(column, a, b); });
    }
    std::vector<std::size_t> order;
    order.reserve(rows.size());
    for (const int row : rows)
    {
        order.push_back(static_cast<std::size_t>(row));
    }
    return order;
}

void MaterialTableModel::resort()
{
    std::vector<std::size_t> order = sortedOrder();
    if (order == m_order)
    {
        return;
    }
    // The same rows in another order: the indexes the views keep go with their materials.
    Q_EMIT layoutAboutToBeChanged({}, QAbstractItemModel::VerticalSortHint);
    const std::vector<std::size_t> before = std::exchange(m_order, std::move(order));
    const QModelIndexList          from   = persistentIndexList();
    QModelIndexList                to;
    to.reserve(from.size());
    for (const QModelIndex& old : from)
    {
        if (!old.isValid() || old.row() >= static_cast<int>(before.size()))
        {
            to.append(QModelIndex());
            continue;
        }
        const std::size_t snapshotIndex = before.at(static_cast<std::size_t>(old.row()));
        to.append(index(rowOfSnapshot(snapshotIndex), old.column()));
    }
    changePersistentIndexList(from, to);
    Q_EMIT layoutChanged({}, QAbstractItemModel::VerticalSortHint);
}

// ------------------------------------------------------------------------------------ reading

void MaterialTableModel::refresh()
{
    beginResetModel();
    m_snapshot = readSnapshot();
    m_order    = sortedOrder();
    endResetModel();
    Q_EMIT refreshed();
}

std::vector<Material> MaterialTableModel::readSnapshot() const
{
    std::vector<Material> snapshot;
    snapshot.reserve(m_application->totalMaterialCount() + m_document->totalMaterialCount());
    for (const Material::Type type : kSnapshotTypes)
    {
        for (const MaterialStorage* const storage : {m_application, m_document})
        {
            for (const Material& material : storage->database(type))
            {
                snapshot.push_back(material);
            }
        }
    }
    return snapshot;
}

}  // namespace QtRocket::Gui
