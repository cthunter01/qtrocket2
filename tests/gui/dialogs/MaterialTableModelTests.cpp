// The table of the preferences dialog's Materials page (MaterialTableModel: OpenRocket's
// MaterialEditPanel's ColumnTableModel, row snapshot and TableRowSorter, swing gui/dialogs/
// preferences/MaterialEditPanel.java). OpenRocket's own table over two designs (its rows, texts,
// buttons, sort sequences and the wrong colours of bug 77) is compared by
// material_edit_panel_golden_tests.cpp against the materials pins.

#include "QtRocket/gui/dialogs/MaterialTableModel.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <QAbstractItemModelTester>
#include <QAbstractItemView>
#include <QBrush>
#include <QColor>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TableSortKeys.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/JavaCollator.h"
#include "unit/DefaultUnitsGuard.h"

namespace QtRocket::Gui
{

namespace
{

using MaterialTableModelTest = Gui::Test::GuiTest;
using SortKey                = TableSortKeys::SortKey;
using SortOrder              = TableSortKeys::SortOrder;

/// A user-defined material of the given fields, a document material when @p document.
[[nodiscard]] Material userMaterial(Material::Type type, std::string name, double density,
                                    double shearModulus, MaterialGroup group, bool document)
{
    return Material::newMaterial(type, std::move(name), density, shearModulus, group, true,
                                 document);
}

/// The application's materials (the built-in ones and two user materials) and a design's (one of
/// each type), as a table reads them.
struct TableStorages
{
    MaterialStorage application;
    MaterialStorage document;

    TableStorages()
    {
        addBuiltinMaterials(application);
        application.addMaterial(
            userMaterial(Material::Type::BULK, "Aaa user", 100, 0, MaterialGroup::CUSTOM, false));
        application.addMaterial(
            userMaterial(Material::Type::LINE, "Cord user", 0.002, 0, MaterialGroup::OTHER, false));
        document.addMaterial(
            userMaterial(Material::Type::BULK, "Doc bulk", 640, 2e9, MaterialGroup::CUSTOM, true));
        document.addMaterial(userMaterial(Material::Type::SURFACE, "Doc surface", 0.03, 0,
                                          MaterialGroup::PLASTICS, true));
        document.addMaterial(userMaterial(Material::Type::LINE, "Aab doc line", 0.001, 0,
                                          MaterialGroup::CUSTOM, true));
    }
};

/// The materials of @p application and @p document in the page's order: each type's application
/// materials, then the design's.
[[nodiscard]] std::vector<Material> pageOrder(const MaterialStorage& application,
                                              const MaterialStorage& document)
{
    std::vector<Material> materials;
    for (const Material::Type type :
         {Material::Type::BULK, Material::Type::SURFACE, Material::Type::LINE})
    {
        for (const MaterialStorage* storage : {&application, &document})
        {
            for (const Material& material : storage->database(type))
            {
                materials.push_back(material);
            }
        }
    }
    return materials;
}

/// The row of the material named @p name, -1 for none.
[[nodiscard]] int rowNamed(const MaterialTableModel& model, const std::string& name)
{
    for (int row = 0; row < model.rowCount(); ++row)
    {
        if (model.material(row).getName() == name)
        {
            return row;
        }
    }
    return -1;
}

/// The texts of the row of the material named @p name, as UTF-8.
[[nodiscard]] std::vector<std::string> textsOf(const MaterialTableModel& model,
                                               const std::string&        name)
{
    std::vector<std::string> texts;
    const int                row = rowNamed(model, name);
    if (row < 0)
    {
        ADD_FAILURE() << "no row " << name;
        return texts;
    }
    for (int column = 0; column < MaterialTableModel::kColumnCount; ++column)
    {
        texts.push_back(QtStrings::toUtf8(model.cellText(row, column)));
    }
    return texts;
}

/// The names of the rows, in the rows' order.
[[nodiscard]] std::vector<std::string> rowNames(const MaterialTableModel& model)
{
    std::vector<std::string> names;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        names.push_back(model.material(row).getName());
    }
    return names;
}

/// Expects the rows to be in the Java collator's order of their texts in @p column, ascending
/// unless @p descending.
void expectSortedByText(const MaterialTableModel& model, int column, bool descending)
{
    for (int row = 1; row < model.rowCount(); ++row)
    {
        const int order = JavaCollator::compare(QtStrings::toUtf8(model.cellText(row - 1, column)),
                                                QtStrings::toUtf8(model.cellText(row, column)));
        EXPECT_TRUE(descending ? order >= 0 : order <= 0)
            << "rows " << row - 1 << " and " << row << " of column " << column;
    }
}

/// The rows of @p model that are not dimmed exactly when their own material is built-in
/// (OpenRocket bug 77), by the model's function and its roles (the foreground Java's Color.GRAY),
/// each by its material's name; none is right.
[[nodiscard]] std::vector<std::string> wronglyDimmed(const MaterialTableModel& model)
{
    std::vector<std::string> wrong;
    for (int row = 0; row < model.rowCount(); ++row)
    {
        const bool     builtin    = !model.material(row).isUserDefined();
        const QVariant foreground = model.data(model.index(row, 0), Qt::ForegroundRole);
        const bool     gray =
            foreground.isValid() && foreground.value<QBrush>().color() == QColor(128, 128, 128);
        if (model.isDimmed(row) != builtin ||
            model.data(model.index(row, 3), MaterialTableModel::kDimmedRole).toBool() != builtin ||
            foreground.isValid() != builtin || gray != builtin)
        {
            wrong.push_back(model.material(row).getName());
        }
    }
    return wrong;
}

/// The rows of @p model, unsorted, that are not @p expected's material at their index in the
/// snapshot's order (its fields and flags) or whose index in the snapshot is not theirs, each as
/// "row <row>"; none is right.
[[nodiscard]] std::vector<std::string> snapshotMismatches(const MaterialTableModel&    model,
                                                          const std::vector<Material>& expected)
{
    std::vector<std::string> mismatches;
    if (model.snapshot().size() != expected.size())
    {
        mismatches.emplace_back("the number of rows");
        return mismatches;
    }
    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        const Material& material = model.snapshot()[index];
        if (!(material == expected[index]) ||
            material.isDocumentMaterial() != expected[index].isDocumentMaterial() ||
            model.snapshotRow(static_cast<int>(index)) != index ||
            model.rowOfSnapshot(index) != static_cast<int>(index))
        {
            mismatches.push_back("row " + std::to_string(index));
        }
    }
    return mismatches;
}

/// The horizontal header's texts of @p model, each the column's columnName().
[[nodiscard]] QStringList headerTexts(const MaterialTableModel& model)
{
    QStringList headers;
    for (int column = 0; column < MaterialTableModel::kColumnCount; ++column)
    {
        headers.append(model.headerData(column, Qt::Horizontal, Qt::DisplayRole).toString());
        EXPECT_EQ(headers.back(), MaterialTableModel::columnName(column));
    }
    return headers;
}

/// The type of the row @p row of a table of @p storages sorted by density: the bulk materials
/// (g/cm3) first, then the line materials (g/m), then the surface materials (g/m2).
[[nodiscard]] Material::Type typeSortedByDensity(const TableStorages& storages, int row)
{
    const std::size_t bulk =
        storages.application.bulkMaterials().size() + storages.document.bulkMaterials().size();
    const std::size_t line =
        storages.application.lineMaterials().size() + storages.document.lineMaterials().size();
    const auto index = static_cast<std::size_t>(row);
    if (index < bulk)
    {
        return Material::Type::BULK;
    }
    return index < bulk + line ? Material::Type::LINE : Material::Type::SURFACE;
}

/// Expects @p model, a table of @p storages, sorted by its density (Value.compareTo(): the unit's
/// name, then the value in it), its density the primary sort key.
void expectSortedByDensity(const MaterialTableModel& model, const TableStorages& storages)
{
    ASSERT_EQ(static_cast<std::size_t>(model.rowCount()),
              storages.application.totalMaterialCount() + storages.document.totalMaterialCount());
    for (int row = 0; row < model.rowCount(); ++row)
    {
        EXPECT_EQ(model.material(row).getType(), typeSortedByDensity(storages, row)) << row;
        if (row > 0 && model.material(row - 1).getType() == model.material(row).getType())
        {
            EXPECT_LE(model.material(row - 1).getDensity(), model.material(row).getDensity());
        }
    }
}

TEST_F(MaterialTableModelTest, TheRowsAreASnapshotInJavasOrder)
{
    // MaterialEditPanel.refreshMaterials(): the application's bulk materials, the design's, then
    // the surface and the line materials alike, each in its database's order.
    const TableStorages         storages;
    const MaterialTableModel    model(storages.application, storages.document, nullptr);
    const std::vector<Material> expected = pageOrder(storages.application, storages.document);
    ASSERT_EQ(model.snapshot().size(), expected.size());
    EXPECT_EQ(model.rowCount(), static_cast<int>(expected.size()));
    EXPECT_EQ(model.columnCount(), MaterialTableModel::kColumnCount);
    EXPECT_TRUE(model.sortKeys().keys().empty());
    EXPECT_EQ(snapshotMismatches(model, expected), std::vector<std::string>());
    // The design's bulk material follows the application's bulk materials.
    EXPECT_EQ(model.snapshot().at(storages.application.bulkMaterials().size()).getName(),
              "Doc bulk");
    EXPECT_EQ(model.snapshot().back().getName(), "Aab doc line");
}

TEST_F(MaterialTableModelTest, TheCellsShowOpenRocketsTextsInTheDefaultUnits)
{
    // The fixture's DefaultUnitsGuard puts the default units in place: g/cm3, g/m2, g/m.
    const TableStorages      storages;
    const MaterialTableModel model(storages.application, storages.document, nullptr);
    EXPECT_EQ(textsOf(model, "Aluminum"),
              (std::vector<std::string>{"Aluminum", "Bulk", "2.7 g/cm\u00b3", "26 GPa", "Metals",
                                        "Application"}));
    EXPECT_EQ(textsOf(model, "Doc bulk"),
              (std::vector<std::string>{"Doc bulk", "Bulk", "0.64 g/cm\u00b3", "2 GPa", "Custom",
                                        "Document"}));
    // No shear modulus: an empty cell; and none for a surface or a line material.
    EXPECT_EQ(textsOf(model, "Aaa user"),
              (std::vector<std::string>{"Aaa user", "Bulk", "0.1 g/cm\u00b3", "", "Custom",
                                        "Application"}));
    EXPECT_EQ(textsOf(model, "Doc surface"),
              (std::vector<std::string>{"Doc surface", "Surface", "30 g/m\u00b2", "", "Plastics",
                                        "Document"}));
    EXPECT_EQ(textsOf(model, "Cord user"),
              (std::vector<std::string>{"Cord user", "Line", "2 g/m", "", "Other", "Application"}));
    // The display role is the text.
    const int row = rowNamed(model, "Aluminum");
    EXPECT_EQ(model.data(model.index(row, MaterialTableModel::kDensityColumn), Qt::DisplayRole),
              QVariant(QStringLiteral("2.7 g/cm\u00b3")));
}

TEST_F(MaterialTableModelTest, TheDensityFollowsTheDefaultUnitAndTheShearModulusStaysInGpa)
{
    // Java makes the values whenever the table paints them: the default unit of then for the
    // density, GPa always for the shear modulus.
    const QtRocket::Test::DefaultUnitsGuard units;
    const TableStorages                     storages;
    const MaterialTableModel                model(storages.application, storages.document, nullptr);
    unitGroup(UnitGroupId::DENSITY_BULK).setDefaultUnit(3);  // kg/m3
    ASSERT_TRUE(unitGroup(UnitGroupId::SHEAR_MODULUS).setDefaultUnit("ksi"));
    const int row = rowNamed(model, "Aluminum");
    EXPECT_EQ(QtStrings::toUtf8(model.cellText(row, MaterialTableModel::kDensityColumn)),
              "2700 kg/m\u00b3");
    EXPECT_EQ(QtStrings::toUtf8(model.cellText(row, MaterialTableModel::kShearModulusColumn)),
              "26 GPa");
}

TEST_F(MaterialTableModelTest, TheHeaderAndTheFlagsAreJavasTable)
{
    const TableStorages      storages;
    const MaterialTableModel model(storages.application, storages.document, nullptr);
    EXPECT_EQ(headerTexts(model),
              (QStringList{QStringLiteral("Material"), QStringLiteral("Type"),
                           QStringLiteral("Density"), QStringLiteral("Shear Modulus (G)"),
                           QStringLiteral("Group"), QStringLiteral("Scope")}));
    // No row header, nothing editable.
    EXPECT_FALSE(model.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
    EXPECT_EQ(model.flags(model.index(0, 0)), Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    EXPECT_EQ(model.flags(QModelIndex()), Qt::NoItemFlags);
}

TEST_F(MaterialTableModelTest, BuiltinRowsAreDimmedByTheirOwnMaterial)
{
    // OpenRocket bug 77: Java's renderer greys the material of the view row's index, so that a
    // sorted table greys user materials and draws built-in ones normally.
    const TableStorages storages;
    MaterialTableModel  model(storages.application, storages.document, nullptr);
    EXPECT_EQ(wronglyDimmed(model), std::vector<std::string>());
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    // "Aaa user" and "Aab doc line" sort before the built-in "ABS - 100% infill".
    EXPECT_EQ(model.material(0).getName(), "Aaa user");
    EXPECT_FALSE(model.isDimmed(0));
    EXPECT_EQ(wronglyDimmed(model), std::vector<std::string>());
    model.toggleSortOrder(MaterialTableModel::kDensityColumn);
    EXPECT_EQ(wronglyDimmed(model), std::vector<std::string>());
}

TEST_F(MaterialTableModelTest, TheTextColumnsSortByTheCollatorAndTheDensityByItsValue)
{
    const TableStorages storages;
    MaterialTableModel  model(storages.application, storages.document, nullptr);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    EXPECT_EQ(model.sortKeys().keys(),
              (std::vector<SortKey>{{.column = 0, .order = SortOrder::ASCENDING}}));
    expectSortedByText(model, MaterialTableModel::kMaterialColumn, false);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    EXPECT_EQ(model.sortKeys().keys(),
              (std::vector<SortKey>{{.column = 0, .order = SortOrder::DESCENDING}}));
    expectSortedByText(model, MaterialTableModel::kMaterialColumn, true);
    // The shear modulus sorts as text: "10 GPa" before "2 GPa".
    model.toggleSortOrder(MaterialTableModel::kShearModulusColumn);
    expectSortedByText(model, MaterialTableModel::kShearModulusColumn, false);

    // The density by Value.compareTo(): the unit's name first (g/cm3, then g/m, then g/m2), then
    // the value in it.
    model.toggleSortOrder(MaterialTableModel::kDensityColumn);
    EXPECT_EQ(model.sortKeys().keys(),
              (std::vector<SortKey>{{.column = 2, .order = SortOrder::ASCENDING},
                                    {.column = 3, .order = SortOrder::ASCENDING},
                                    {.column = 0, .order = SortOrder::DESCENDING}}));
    expectSortedByDensity(model, storages);
    // A fourth key cuts the keys to three; no keys is the snapshot's order again.
    model.toggleSortOrder(MaterialTableModel::kGroupColumn);
    EXPECT_EQ(model.sortKeys().keys().size(), 3U);
    model.setSortKeys({});
    EXPECT_EQ(snapshotMismatches(model, pageOrder(storages.application, storages.document)),
              std::vector<std::string>());
}

TEST_F(MaterialTableModelTest, AHeaderClickTogglesTheSortKeyAndShowsTheArrow)
{
    const TableStorages storages;
    MaterialTableModel  model(storages.application, storages.document, nullptr);
    QTableView          view;
    view.setModel(&model);
    QHeaderView& header = *view.horizontalHeader();
    model.connectHeader(header);
    EXPECT_TRUE(header.sectionsClickable());
    EXPECT_TRUE(header.isSortIndicatorShown());
    EXPECT_EQ(header.sortIndicatorSection(), -1);
    const QSignalSpy keysChanged(&model, &MaterialTableModel::sortKeysChanged);

    Q_EMIT header.sectionClicked(MaterialTableModel::kTypeColumn);
    EXPECT_EQ(model.sortKeys().keys(),
              (std::vector<SortKey>{{.column = 1, .order = SortOrder::ASCENDING}}));
    EXPECT_EQ(header.sortIndicatorSection(), MaterialTableModel::kTypeColumn);
    EXPECT_EQ(header.sortIndicatorOrder(), Qt::AscendingOrder);
    Q_EMIT header.sectionClicked(MaterialTableModel::kTypeColumn);
    EXPECT_EQ(header.sortIndicatorOrder(), Qt::DescendingOrder);
    EXPECT_EQ(keysChanged.count(), 2);
    model.setSortKeys({});
    EXPECT_EQ(header.sortIndicatorSection(), -1);
}

TEST_F(MaterialTableModelTest, TheSelectionStaysOnItsMaterialsAcrossANewOrder)
{
    // JTable keeps the selection by model row when its row sorter sorts again.
    const TableStorages storages;
    MaterialTableModel  model(storages.application, storages.document, nullptr);
    QTableView          view;
    view.setSelectionBehavior(QAbstractItemView::SelectRows);
    view.setModel(&model);
    const int aluminum = rowNamed(model, "Aluminum");
    view.selectRow(aluminum);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    const QModelIndexList selected = view.selectionModel()->selectedRows();
    ASSERT_EQ(selected.size(), 1);
    EXPECT_EQ(model.material(selected.front().row()).getName(), "Aluminum");
    EXPECT_NE(selected.front().row(), aluminum);
}

TEST_F(MaterialTableModelTest, OnlyARefreshReadsTheStoragesAgainAndClearsTheSelection)
{
    // The model does not listen to the storages (MaterialEditPanelTest.
    // materialRowsRemainReadableWhileDatabaseChanges); refresh() is Java's refreshMaterials()
    // and fireTableDataChanged(): a new snapshot, the selection cleared, the sort keys kept.
    TableStorages      storages;
    MaterialTableModel model(storages.application, storages.document, nullptr);
    QTableView         view;
    view.setSelectionBehavior(QAbstractItemView::SelectRows);
    view.setModel(&model);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    view.selectRow(5);
    const int rows = model.rowCount();
    storages.application.addMaterial(
        userMaterial(Material::Type::BULK, "Zz late", 300, 0, MaterialGroup::CUSTOM, false));
    ASSERT_TRUE(storages.document.removeMaterial(
        userMaterial(Material::Type::LINE, "Aab doc line", 0.001, 0, MaterialGroup::CUSTOM, true)));
    EXPECT_EQ(model.rowCount(), rows);
    EXPECT_GE(rowNamed(model, "Aab doc line"), 0);
    EXPECT_EQ(rowNamed(model, "Zz late"), -1);

    const QSignalSpy refreshed(&model, &MaterialTableModel::refreshed);
    model.refresh();
    EXPECT_EQ(refreshed.count(), 1);
    EXPECT_EQ(model.rowCount(), rows);
    EXPECT_EQ(rowNamed(model, "Aab doc line"), -1);
    // Descending by name: "Zz late" first.
    EXPECT_EQ(rowNamed(model, "Zz late"), 0);
    EXPECT_EQ(model.sortKeys().keys(),
              (std::vector<SortKey>{{.column = 0, .order = SortOrder::DESCENDING}}));
    EXPECT_FALSE(view.selectionModel()->hasSelection());
    expectSortedByText(model, MaterialTableModel::kMaterialColumn, true);
}

TEST_F(MaterialTableModelTest, TheModelPassesQAbstractItemModelTester)
{
    TableStorages                  storages;
    MaterialTableModel             model(storages.application, storages.document, nullptr);
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    QTableView                     view;
    view.setModel(&model);
    view.selectRow(3);
    model.toggleSortOrder(MaterialTableModel::kMaterialColumn);
    model.toggleSortOrder(MaterialTableModel::kDensityColumn);
    storages.application.addMaterial(
        userMaterial(Material::Type::SURFACE, "Tester", 0.2, 0, MaterialGroup::FABRICS, false));
    model.refresh();
    model.setSortKeys({{.column = 4, .order = SortOrder::DESCENDING}});
    EXPECT_EQ(rowNames(model).size(), static_cast<std::size_t>(model.rowCount()));
}

TEST_F(MaterialTableModelTest, ARowOrColumnOutsideTheTableIsABug)
{
    const TableStorages storages;
    MaterialTableModel  model(storages.application, storages.document, nullptr);
    EXPECT_THROW(static_cast<void>(model.snapshotRow(-1)), BugError);
    EXPECT_THROW(static_cast<void>(model.snapshotRow(model.rowCount())), BugError);
    EXPECT_THROW(static_cast<void>(model.rowOfSnapshot(model.snapshot().size())), BugError);
    EXPECT_THROW(static_cast<void>(model.material(model.rowCount())), BugError);
    EXPECT_THROW(static_cast<void>(model.cellText(0, MaterialTableModel::kColumnCount)), BugError);
    EXPECT_THROW(static_cast<void>(MaterialTableModel::columnName(-1)), BugError);
    EXPECT_THROW(model.toggleSortOrder(MaterialTableModel::kColumnCount), BugError);
    EXPECT_THROW(static_cast<void>(MaterialTableModel::cellText(
                     Material::newMaterial(Material::Type::CUSTOM, "Custom", 1, true),
                     MaterialTableModel::kDensityColumn)),
                 BugError);
    // Outside the table, the roles give nothing.
    EXPECT_FALSE(model.data(model.index(model.rowCount(), 0), Qt::DisplayRole).isValid());
    EXPECT_FALSE(model.headerData(MaterialTableModel::kColumnCount, Qt::Horizontal, Qt::DisplayRole)
                     .isValid());
}

}  // namespace

}  // namespace QtRocket::Gui
