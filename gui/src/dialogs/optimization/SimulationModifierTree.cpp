#include "QtRocket/gui/dialogs/optimization/SimulationModifierTree.h"

#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QModelIndex>
#include <QMouseEvent>
#include <QObject>
#include <QString>
#include <QTreeView>
#include <QWidget>

#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

SimulationModifierTree::SimulationModifierTree(SimulationModifierTreeModel& model, QWidget* parent)
  : QTreeView(parent), m_model(&model)
{
    setObjectName(QStringLiteral("availableModifierTree"));
    // BasicTree's options: no handle on the root (showsRootHandles false), its indentation, and a
    // double-click that toggles nothing (setToggleClickCount(0)).
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setIndentation(ComponentTreeView::kIndentation);
    setExpandsOnDoubleClick(false);
    // JTree's DISCONTIGUOUS_TREE_SELECTION.
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setDragEnabled(false);
    setAcceptDrops(false);
    setDragDropMode(QAbstractItemView::NoDragDrop);
    QTreeView::setModel(&model);
    // After the view's own reset (connected by setModel()), which collapses every row.
    connect(&model, &QAbstractItemModel::modelReset, this, [this] { expandComponents(); });
    expandComponents();
}

SimulationModifierTree::~SimulationModifierTree() = default;

void SimulationModifierTree::setModel(QAbstractItemModel* /*model*/)
{
    bug("The tree of available parameters shows its own model only");
}

void SimulationModifierTree::expandComponents()
{
    // Java: makeVisible() of every component's path, which expands the path's ancestors.
    for (const QModelIndex& component : m_model->componentIndexes())
    {
        for (QModelIndex ancestor = component.parent(); ancestor.isValid();
             ancestor             = ancestor.parent())
        {
            if (!isExpanded(ancestor))
            {
                expand(ancestor);
            }
        }
    }
}

std::vector<std::shared_ptr<SimulationModifier>> SimulationModifierTree::selectedModifiers() const
{
    std::vector<std::shared_ptr<SimulationModifier>> modifiers;
    for (const QModelIndex& index : selectionModel()->selectedIndexes())
    {
        if (std::shared_ptr<SimulationModifier> modifier = m_model->modifierAt(index);
            modifier != nullptr)
        {
            modifiers.push_back(std::move(modifier));
        }
    }
    return modifiers;
}

void SimulationModifierTree::selectModifiers(
    std::span<const std::shared_ptr<SimulationModifier>> modifiers)
{
    QItemSelection selection;
    QModelIndex    last;
    for (const std::shared_ptr<SimulationModifier>& modifier : modifiers)
    {
        const QModelIndex index = modifier == nullptr ? QModelIndex() : m_model->indexOf(*modifier);
        if (!index.isValid())
        {
            continue;
        }
        // JTree's expandsSelectedPaths: the selected row is made visible.
        for (QModelIndex ancestor = index.parent(); ancestor.isValid();
             ancestor             = ancestor.parent())
        {
            expand(ancestor);
        }
        selection.select(index, index);
        last = index;
    }
    selectionModel()->select(selection,
                             QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    if (last.isValid())
    {
        selectionModel()->setCurrentIndex(last, QItemSelectionModel::NoUpdate);
        scrollTo(last);
    }
}

void SimulationModifierTree::mouseDoubleClickEvent(QMouseEvent* event)
{
    QTreeView::mouseDoubleClickEvent(event);
    // GeneralOptimizationDialog's mouse listener: a second press adds the one modifier selected.
    std::vector<std::shared_ptr<SimulationModifier>> modifiers = selectedModifiers();
    if (modifiers.size() == 1)
    {
        Q_EMIT addRequested(std::move(modifiers));
    }
}

}  // namespace QtRocket::Gui
