#include "QtRocket/gui/dialogs/optimization/SimulationModifierTreeModel.h"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QFont>
#include <QIcon>
#include <QLatin1Char>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/gui/dialogs/optimization/ParameterSelectionTableModel.h"
#include "QtRocket/gui/util/ComponentIcons.h"
#include "QtRocket/gui/util/OptimizationText.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/optimization/SimulationModifier.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Strings.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

/// A node of the tree: what it stands for and the values it shows.
struct SimulationModifierTreeModel::Node
{
    NodeKind                           kind{NodeKind::COMPONENT};
    Node*                              parent{nullptr};
    int                                row{0};
    std::vector<std::unique_ptr<Node>> children;
    /// The component the node is, or belongs to (a group, a modifier).
    Uuid          componentId;
    ComponentKind componentKind{ComponentKind::ROCKET};
    /// The text and the tool tip of a component or a modifier, taken by populate().
    QString text;
    QString toolTip;
    /// A modifier node's modifier, and whether the table of chosen modifiers holds it.
    std::shared_ptr<SimulationModifier> modifier;
    bool                                chosen{false};

    /// A new child of @p kind, appended.
    Node& append(NodeKind childKind)
    {
        auto child           = std::make_unique<Node>();
        child->kind          = childKind;
        child->parent        = this;
        child->row           = static_cast<int>(children.size());
        child->componentId   = componentId;
        child->componentKind = componentKind;
        children.push_back(std::move(child));
        return *children.back();
    }
};

namespace
{

/// The tool tip of a component with the comment @p comment (SimulationModifierTree's renderer):
/// "<html>" and the trimmed comment, XML-escaped, each line break as "<br>"; empty for an empty
/// comment.
[[nodiscard]] QString commentToolTip(const std::string& comment)
{
    const std::string_view trimmed = Strings::trim(comment);
    if (trimmed.empty())
    {
        return {};
    }
    QString escaped = QtStrings::fromUtf8(Strings::escapeXml(trimmed));
    escaped.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
    return QStringLiteral("<html>") + escaped;
}

/// Calls @p visit on @p node and every node below it, in pre-order (a const node gives const
/// children).
template <class NodeType, class Visit>
void visitNodes(NodeType& node, const Visit& visit)
{
    visit(node);
    for (const auto& child : node.children)
    {
        NodeType& next = *child;
        visitNodes(next, visit);
    }
}

/// A font with only its style set: italic, bold, or neither (the view's own).
[[nodiscard]] QFont styledFont(bool italic, bool bold)
{
    QFont font;
    font.setItalic(italic);
    font.setBold(bold);
    return font;
}

}  // namespace

SimulationModifierTreeModel::SimulationModifierTreeModel(const ParameterSelectionTableModel& chosen,
                                                         QObject*                            parent)
  : QAbstractItemModel(parent), m_chosen(&chosen)
{
    // Java's tree reads the dialog's selectedModifiers list at every paint; the dialog repaints
    // the tree after each change of the list.
    const auto follow = [this] { followChosen(); };
    connect(&chosen, &QAbstractItemModel::modelReset, this, follow);
    connect(&chosen, &QAbstractItemModel::rowsInserted, this, follow);
    connect(&chosen, &QAbstractItemModel::rowsRemoved, this, follow);
    connect(&chosen, &QAbstractItemModel::layoutChanged, this, follow);
}

SimulationModifierTreeModel::~SimulationModifierTreeModel() = default;

void SimulationModifierTreeModel::populate(
    const RocketComponent& rocket, std::vector<std::shared_ptr<SimulationModifier>> modifiers)
{
    beginResetModel();
    m_modifiers = std::move(modifiers);
    m_root      = std::make_unique<Node>();
    appendComponent(*m_root, rocket);
    endResetModel();
    followChosen();
}

void SimulationModifierTreeModel::clear()
{
    beginResetModel();
    m_root.reset();
    m_modifiers.clear();
    endResetModel();
}

void SimulationModifierTreeModel::appendComponent(Node& node, const RocketComponent& component)
{
    node.kind          = NodeKind::COMPONENT;
    node.componentId   = component.getId();
    node.componentKind = component.kind();
    node.text          = QtStrings::fromUtf8(component.toString());
    node.toolTip       = commentToolTip(component.getComment());

    // Add modifiers (if any): under an "Optimization Parameters" node when the component has
    // children, else directly.
    if (const std::vector<std::shared_ptr<SimulationModifier>> own = modifiersOf(component.getId());
        !own.empty())
    {
        Node& holder = component.getChildCount() > 0 ? node.append(NodeKind::GROUP) : node;
        for (const std::shared_ptr<SimulationModifier>& modifier : own)
        {
            Node& shown    = holder.append(NodeKind::MODIFIER);
            shown.modifier = modifier;
            shown.text     = OptimizationText::modifierName(*modifier);
            shown.toolTip  = OptimizationText::modifierDescription(*modifier);
        }
    }

    // Add child components.
    for (const RocketComponent* const child : component.getChildren())
    {
        appendComponent(node.append(NodeKind::COMPONENT), *child);
    }
}

std::vector<std::shared_ptr<SimulationModifier>> SimulationModifierTreeModel::modifiersOf(
    const Uuid& id) const
{
    struct Named
    {
        QString                             name;
        std::shared_ptr<SimulationModifier> modifier;
    };
    std::vector<Named> own;
    for (const std::shared_ptr<SimulationModifier>& modifier : m_modifiers)
    {
        if (modifier != nullptr && modifier->getRelatedComponent().id == id)
        {
            own.push_back(
                {.name = OptimizationText::modifierName(*modifier), .modifier = modifier});
        }
    }
    // The dialog's loadSimulationModifiers(): list.sort(Comparator.comparing(getName)), a stable
    // sort by String.compareTo(), which compares UTF-16 code units as QString::compare() does.
    std::ranges::stable_sort(own, [](const Named& a, const Named& b) {
        return QString::compare(a.name, b.name, Qt::CaseSensitive) < 0;
    });
    std::vector<std::shared_ptr<SimulationModifier>> sorted;
    sorted.reserve(own.size());
    for (Named& named : own)
    {
        sorted.push_back(std::move(named.modifier));
    }
    return sorted;
}

void SimulationModifierTreeModel::followChosen()
{
    if (m_root == nullptr)
    {
        return;
    }
    const ParameterSelectionTableModel* const table = m_chosen.data();
    std::vector<const Node*>                  changed;
    Node&                                     root = *m_root;
    visitNodes(root, [table, &changed](Node& node) {
        if (node.kind != NodeKind::MODIFIER)
        {
            return;
        }
        const bool chosen = table != nullptr && table->contains(*node.modifier);
        if (chosen != node.chosen)
        {
            node.chosen = chosen;
            changed.push_back(&node);
        }
    });
    for (const Node* const node : changed)
    {
        const QModelIndex index = indexOfNode(*node);
        Q_EMIT dataChanged(index, index, {Qt::FontRole, Qt::ForegroundRole});
    }
}

// ----------------------------------------------------------------------- QAbstractItemModel

QModelIndex SimulationModifierTreeModel::index(int row, int column, const QModelIndex& parent) const
{
    if (row < 0 || column != 0)
    {
        return {};
    }
    if (!parent.isValid())
    {
        return row == 0 && m_root != nullptr ? createIndex(0, 0, m_root.get()) : QModelIndex();
    }
    if (!owns(parent) || parent.column() != 0)
    {
        return {};
    }
    const Node& node = nodeOf(parent);
    if (static_cast<std::size_t>(row) >= node.children.size())
    {
        return {};
    }
    return createIndex(row, 0, node.children[static_cast<std::size_t>(row)].get());
}

QModelIndex SimulationModifierTreeModel::parent(const QModelIndex& child) const
{
    if (!owns(child))
    {
        return {};
    }
    const Node* const parentNode = nodeOf(child).parent;
    return parentNode == nullptr ? QModelIndex() : indexOfNode(*parentNode);
}

int SimulationModifierTreeModel::rowCount(const QModelIndex& parent) const
{
    if (!parent.isValid())
    {
        return m_root != nullptr ? 1 : 0;
    }
    if (!owns(parent) || parent.column() != 0)
    {
        return 0;
    }
    return static_cast<int>(nodeOf(parent).children.size());
}

int SimulationModifierTreeModel::columnCount(const QModelIndex& /*parent*/) const
{
    return 1;
}

QVariant SimulationModifierTreeModel::data(const QModelIndex& index, int role) const
{
    if (!owns(index))
    {
        return {};
    }
    const Node& node = nodeOf(index);
    switch (node.kind)
    {
        case NodeKind::COMPONENT:
            return componentData(node, role);
        case NodeKind::GROUP:
            return groupData(node, role);
        case NodeKind::MODIFIER:
            return modifierData(node, role);
    }
    return {};
}

Qt::ItemFlags SimulationModifierTreeModel::flags(const QModelIndex& index) const
{
    if (!owns(index))
    {
        return Qt::NoItemFlags;
    }
    // A leaf of Qt's views is a node without children: the modifiers, and a component without
    // modifiers or children.
    Qt::ItemFlags itemFlags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (nodeOf(index).children.empty())
    {
        itemFlags |= Qt::ItemNeverHasChildren;
    }
    return itemFlags;
}

QVariant SimulationModifierTreeModel::componentData(const Node& node, int role)
{
    switch (role)
    {
        case Qt::DisplayRole:
            return node.text;
        case Qt::DecorationRole:
        {
            // ComponentIcons.getSmallIcon(object.getClass()): the kind's icon (none for the
            // rocket), in the palette's theme of now.
            const QIcon icon = ComponentIcons::smallIcon(node.componentKind);
            return icon.isNull() ? QVariant() : QVariant::fromValue(icon);
        }
        case Qt::ToolTipRole:
            return node.toolTip.isEmpty() ? QVariant() : QVariant(node.toolTip);
        case Qt::FontRole:
            return styledFont(true, false);
        case Qt::ForegroundRole:
            return ThemeColors::color(ThemeColors::Key::TEXT_DIM);
        default:
            return {};
    }
}

QVariant SimulationModifierTreeModel::groupData(const Node& /*node*/, int role)
{
    switch (role)
    {
        case Qt::DisplayRole:
            //: SimulationModifierTree.OptimizationParameters
            return tr("Optimization Parameters");
        case Qt::FontRole:
            return styledFont(false, false);
        case Qt::ForegroundRole:
            return ThemeColors::color(ThemeColors::Key::TEXT_DIM);
        default:
            return {};
    }
}

QVariant SimulationModifierTreeModel::modifierData(const Node& node, int role)
{
    switch (role)
    {
        case Qt::DisplayRole:
            return node.text;
        case Qt::ToolTipRole:
            return node.toolTip;
        case Qt::FontRole:
            // A chosen modifier in the plain font, the others bold.
            return styledFont(false, !node.chosen);
        case Qt::ForegroundRole:
            return ThemeColors::color(node.chosen ? ThemeColors::Key::TEXT_DISABLED
                                                  : ThemeColors::Key::TEXT);
        default:
            return {};
    }
}

// --------------------------------------------------------------------------------- the nodes

SimulationModifierTreeModel::NodeKind SimulationModifierTreeModel::nodeKind(
    const QModelIndex& index) const
{
    if (!owns(index))
    {
        bug("The index is no node of the tree of available parameters");
    }
    return nodeOf(index).kind;
}

std::shared_ptr<SimulationModifier> SimulationModifierTreeModel::modifierAt(
    const QModelIndex& index) const
{
    return owns(index) ? nodeOf(index).modifier : nullptr;
}

Uuid SimulationModifierTreeModel::componentIdAt(const QModelIndex& index) const
{
    return owns(index) ? nodeOf(index).componentId : Uuid::nil();
}

bool SimulationModifierTreeModel::isChosen(const QModelIndex& index) const
{
    return owns(index) && nodeOf(index).kind == NodeKind::MODIFIER && nodeOf(index).chosen;
}

QModelIndex SimulationModifierTreeModel::indexOf(const SimulationModifier& like) const
{
    if (m_root == nullptr)
    {
        return {};
    }
    const Node* found = nullptr;
    visitNodes(std::as_const(*m_root), [&like, &found](const Node& node) {
        if (found == nullptr && node.kind == NodeKind::MODIFIER && node.modifier->equals(like))
        {
            found = &node;
        }
    });
    return found == nullptr ? QModelIndex() : indexOfNode(*found);
}

std::shared_ptr<SimulationModifier> SimulationModifierTreeModel::findModifier(
    const SimulationModifier& like) const
{
    return modifierAt(indexOf(like));
}

QModelIndex SimulationModifierTreeModel::indexOfComponent(const Uuid& id) const
{
    if (m_root == nullptr)
    {
        return {};
    }
    const Node* found = nullptr;
    visitNodes(std::as_const(*m_root), [&id, &found](const Node& node) {
        if (found == nullptr && node.kind == NodeKind::COMPONENT && node.componentId == id)
        {
            found = &node;
        }
    });
    return found == nullptr ? QModelIndex() : indexOfNode(*found);
}

std::vector<QModelIndex> SimulationModifierTreeModel::componentIndexes() const
{
    std::vector<QModelIndex> indexes;
    if (m_root != nullptr)
    {
        visitNodes(std::as_const(*m_root), [this, &indexes](const Node& node) {
            if (node.kind == NodeKind::COMPONENT)
            {
                indexes.push_back(indexOfNode(node));
            }
        });
    }
    return indexes;
}

std::vector<QModelIndex> SimulationModifierTreeModel::modifierIndexes() const
{
    std::vector<QModelIndex> indexes;
    if (m_root != nullptr)
    {
        visitNodes(std::as_const(*m_root), [this, &indexes](const Node& node) {
            if (node.kind == NodeKind::MODIFIER)
            {
                indexes.push_back(indexOfNode(node));
            }
        });
    }
    return indexes;
}

// -------------------------------------------------------------------------------- private

const SimulationModifierTreeModel::Node& SimulationModifierTreeModel::nodeOf(
    const QModelIndex& index)
{
    return *static_cast<const Node*>(index.constInternalPointer());
}

bool SimulationModifierTreeModel::owns(const QModelIndex& index) const noexcept
{
    return index.isValid() && index.model() == this && index.constInternalPointer() != nullptr;
}

QModelIndex SimulationModifierTreeModel::indexOfNode(const Node& node) const
{
    return createIndex(node.row, 0, &node);
}

}  // namespace QtRocket::Gui
