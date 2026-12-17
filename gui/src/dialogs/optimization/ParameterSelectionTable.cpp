#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTable.h"

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

#include <QAbstractItemDelegate>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QPointer>
#include <QString>
#include <QTableView>
#include <QWidget>

#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/widgets/DoubleCellDelegate.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

using Model = ParameterSelectionTableModel;

}  // namespace

ParameterSelectionTable::ParameterSelectionTable(ParameterSelectionTableModel& model,
                                                 QWidget*                      parent)
  : QTableView(parent), m_model(&model)
{
    setObjectName(QStringLiteral("selectedModifierTable"));
    QTableView::setModel(&model);
    // The Minimum and Maximum cells: Java's DoubleCellEditor, a spinner of the number in the unit,
    // committed into the modifier (setValueAt()).
    setItemDelegate(makeChild<DoubleCellDelegate>(
        this, DoubleCellDelegate::BindingProvider([table = &model](const QModelIndex& index) {
            return table->cellBinding(index);
        }),
        DoubleCellDelegate::Opened(), QStringLiteral("Parameters to optimize")));
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed |
                    QAbstractItemView::AnyKeyPressed);
    setWordWrap(false);
    verticalHeader()->hide();
    QHeaderView* const header = horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setSectionResizeMode(Model::kParameterColumn, QHeaderView::Stretch);
    header->setStretchLastSection(false);
}

ParameterSelectionTable::~ParameterSelectionTable() = default;

void ParameterSelectionTable::setModel(QAbstractItemModel* /*model*/)
{
    bug("The table of the parameters to optimize shows its own model only");
}

std::vector<std::shared_ptr<SimulationModifier>> ParameterSelectionTable::selectedModifiers() const
{
    std::vector<int> rows;
    for (const QModelIndex& index : selectionModel()->selectedRows())
    {
        rows.push_back(index.row());
    }
    std::ranges::sort(rows);
    std::vector<std::shared_ptr<SimulationModifier>> modifiers;
    for (const int row : rows)
    {
        if (std::shared_ptr<SimulationModifier> modifier = m_model->modifierAt(row);
            modifier != nullptr)
        {
            modifiers.push_back(std::move(modifier));
        }
    }
    return modifiers;
}

void ParameterSelectionTable::commitEdit()
{
    QPointer<QWidget> editor;
    for (int row = 0; row < m_model->rowCount() && editor.isNull(); ++row)
    {
        for (const int column : {Model::kMinColumn, Model::kMaxColumn})
        {
            if (QWidget* const open = indexWidget(m_model->index(row, column)); open != nullptr)
            {
                editor = open;
            }
        }
    }
    if (editor.isNull())
    {
        return;
    }
    // What the delegate does when the editor loses the focus: the text committed, the editor
    // closed.
    QAbstractItemDelegate& delegate = *itemDelegate();
    Q_EMIT delegate.commitData(editor.data());
    if (!editor.isNull())
    {
        Q_EMIT delegate.closeEditor(editor.data(), QAbstractItemDelegate::NoHint);
    }
}

}  // namespace QtRocket::Gui
