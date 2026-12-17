#pragma once

#include <memory>
#include <vector>

#include <QAbstractItemModel>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QVariant>
#include <Qt>

#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class RocketComponent;
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ParameterSelectionTableModel;

/// The model of the Rocket optimization dialog's tree of available parameters (OpenRocket's
/// SimulationModifierTree, swing gui/dialogs/optimization/: the DefaultTreeModel its
/// populateTree() builds, with what its ComponentModifierTreeRenderer shows of each node; and the
/// dialog's loadSimulationModifiers(), which groups and sorts the modifiers it shows).
///
/// populate() builds the tree of a rocket (the dialog's working copy's, OpenRocketDocument::copy())
/// and its simulation modifiers (DefaultSimulationModifierService::getModifiers() of that copy),
/// as Java's populateTree() does: the rocket is the one top-level row (Java's root, shown), and
/// each component's node holds, in this order,
/// - its modifiers, sorted by the name they show (OptimizationText::modifierName(), Java's
///   getName(); a stable sort, Java's String.compareTo(), QString's comparison of UTF-16 code
///   units): under a node "Optimization Parameters" (SimulationModifierTree.
///   OptimizationParameters, a group) when the component has children, else directly;
/// - then the nodes of its children, in their order.
/// A modifier belongs to the component of its getRelatedComponent()'s id (Java groups by the
/// related object); one whose component is not in the rocket is not shown.
///
/// What a node shows (the roles):
/// - a component: its toString() (Qt::DisplayRole), the small icon of its kind (Qt::DecorationRole,
///   ComponentIcons::smallIcon() by kind: Java's getSmallIcon(Class), so a mass component shows
///   its kind's icon, not its type's), italic (Qt::FontRole), in OR.colors.text.dim
///   (Qt::ForegroundRole, ThemeColors::TEXT_DIM, read when asked), and as its tool tip its comment,
///   trimmed (Java's String.trim()), XML-escaped (Strings::escapeXml()) with each line break as
///   "<br>", after "<html>"; none for an empty comment;
/// - a group: "Optimization Parameters", plain, in OR.colors.text.dim, without a tool tip (Java's
///   renderer leaves the tool tip of the node it drew before: QtRocket shows none);
/// - a modifier: its name (OptimizationText::modifierName()), with its description as its tool tip
///   (OptimizationText::modifierDescription()), bold in OR.colors.text; a modifier the table of
///   chosen modifiers holds (ParameterSelectionTableModel::contains(): Java's
///   selectedModifiers.contains(), SimulationModifier::equals()) plain in OR.colors.text.disabled
///   ("chosen"). The tree follows the table: every change of the table's rows updates the chosen
///   modifiers (Java repaints the tree after each).
/// The fonts are a QFont with only its weight and style set (bold, italic), which a delegate
/// resolves against the view's font. Groups and modifiers have no icon. Every node is enabled and
/// selectable (JTree's); none is editable, dragged or dropped.
///
/// A modifier's identity is SimulationModifier::equals(): its class, name, description, unit group
/// and related component (its kind and id), so the modifier of a component of another copy of the
/// rocket with the same id (Java's resetDesign() maps the chosen ones with indexOf()) is found
/// with indexOf() and findModifier(). The model holds the modifiers (shared with the table) and
/// the values it shows of each component (its id, kind, text and tool tip, taken by populate()),
/// never a component.
///
/// Deviations from OpenRocket:
/// - A node's text and tool tip are those of populate()'s time (Java's renderer reads the
///   component of the working copy and translates the modifier's texts at every paint; nothing
///   changes them during the dialog).
/// - A group has no tool tip (see above).
class SimulationModifierTreeModel final : public QAbstractItemModel
{
    Q_OBJECT

public:
    /// What a node stands for.
    enum class NodeKind
    {
        /// A component of the rocket (the rocket itself at the top).
        COMPONENT,
        /// A component's "Optimization Parameters" node, which holds its modifiers when it has
        /// children.
        GROUP,
        /// A simulation modifier.
        MODIFIER,
    };

    /// An empty tree whose chosen modifiers are the ones @p chosen holds (the dialog's table of
    /// chosen modifiers, Java's selectedModifiers list), which it follows while it lives.
    explicit SimulationModifierTreeModel(const ParameterSelectionTableModel& chosen,
                                         QObject*                            parent = nullptr);
    ~SimulationModifierTreeModel() override;
    SimulationModifierTreeModel(const SimulationModifierTreeModel&)            = delete;
    SimulationModifierTreeModel& operator=(const SimulationModifierTreeModel&) = delete;
    SimulationModifierTreeModel(SimulationModifierTreeModel&&)                 = delete;
    SimulationModifierTreeModel& operator=(SimulationModifierTreeModel&&)      = delete;

    /// The tree of @p rocket with @p modifiers (see the class comment), a model reset (Java:
    /// populateTree() sets a new model). The model holds the modifiers, in the order given
    /// (modifiers()), and nothing of the rocket.
    void populate(const RocketComponent&                           rocket,
                  std::vector<std::shared_ptr<SimulationModifier>> modifiers);

    /// No tree: a model reset to no rows, holding no modifier.
    void clear();

    /// The modifiers of the last populate(), in the order given.
    [[nodiscard]] const std::vector<std::shared_ptr<SimulationModifier>>& modifiers() const noexcept
    {
        return m_modifiers;
    }

    // ------------------------------------------------------------------- QAbstractItemModel

    [[nodiscard]] QModelIndex index(int row, int column,
                                    const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QModelIndex parent(const QModelIndex& child) const override;
    [[nodiscard]] int         rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int         columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant    data(const QModelIndex& index, int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

    // ------------------------------------------------------------------------- the nodes

    /// The kind of the node at @p index.
    /// @throws BugError for an index that is not one of this model's
    [[nodiscard]] NodeKind nodeKind(const QModelIndex& index) const;

    /// The modifier at @p index; null for a component, a group or an index not of this model.
    [[nodiscard]] std::shared_ptr<SimulationModifier> modifierAt(const QModelIndex& index) const;

    /// The id of the component at @p index, or of the component a group or a modifier node belongs
    /// to; the nil id for an index not of this model.
    [[nodiscard]] Uuid componentIdAt(const QModelIndex& index) const;

    /// Whether the node at @p index is a modifier that the table of chosen modifiers holds.
    [[nodiscard]] bool isChosen(const QModelIndex& index) const;

    /// The node of the modifier equal to @p like (SimulationModifier::equals()); invalid when the
    /// tree has none.
    [[nodiscard]] QModelIndex indexOf(const SimulationModifier& like) const;

    /// The modifier of the tree equal to @p like (Java's resetDesign(): indexOf() in the
    /// component's list), or null.
    [[nodiscard]] std::shared_ptr<SimulationModifier> findModifier(
        const SimulationModifier& like) const;

    /// The node of the component with the id @p id; invalid when the tree has none.
    [[nodiscard]] QModelIndex indexOfComponent(const Uuid& id) const;

    /// The nodes of every component, in pre-order (the rocket first): what Java's
    /// expandComponents() makes visible.
    [[nodiscard]] std::vector<QModelIndex> componentIndexes() const;

    /// Every modifier node, in pre-order.
    [[nodiscard]] std::vector<QModelIndex> modifierIndexes() const;

private:
    struct Node;

    /// Builds the node of @p component and, below it, its modifiers and its children's nodes.
    void appendComponent(Node& node, const RocketComponent& component);
    /// The modifiers of the component with the id @p id, sorted by the name they show.
    [[nodiscard]] std::vector<std::shared_ptr<SimulationModifier>> modifiersOf(
        const Uuid& id) const;
    /// Updates whether each modifier node is chosen, telling the view of those that changed.
    void followChosen();

    [[nodiscard]] static const Node& nodeOf(const QModelIndex& index);
    [[nodiscard]] bool               owns(const QModelIndex& index) const noexcept;
    [[nodiscard]] QModelIndex        indexOfNode(const Node& node) const;
    [[nodiscard]] static QVariant    componentData(const Node& node, int role);
    [[nodiscard]] static QVariant    groupData(const Node& node, int role);
    [[nodiscard]] static QVariant    modifierData(const Node& node, int role);

    QPointer<const ParameterSelectionTableModel>     m_chosen;
    std::vector<std::shared_ptr<SimulationModifier>> m_modifiers;
    std::unique_ptr<Node>                            m_root;
};

}  // namespace QtRocket::Gui
