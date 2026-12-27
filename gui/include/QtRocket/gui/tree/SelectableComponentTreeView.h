#pragma once

#include <memory>
#include <unordered_set>
#include <vector>

#include <QModelIndex>
#include <QObject>
#include <QTreeView>

#include "QtRocket/util/Uuid.h"

class QAbstractItemModel;
class QAbstractProxyModel;
class QMouseEvent;
class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ComponentTreeModel;

/// A component tree to pick components from (OpenRocket's SelectableComponentTree with its
/// SelectableComponentTreeRenderer and ToggleTreeSelectionModel, swing
/// gui/main/componenttree/): the component analysis' "Select Components" dialog, and Milestone 8's
/// SVG export. It shows a document's rocket as the design window's tree does (a ComponentTreeModel
/// of its own, drawn by a ComponentTreeDelegate, BasicTree's look: no handle on the Rocket, 26
/// pixels of indentation, no header, the whole tree expanded), and offers some of its
/// components, given by id:
///
/// - A component not offered cannot be selected and is drawn disabled: in italics, in
///   TEXT_DISABLED, its icon greyed (ToggleTreeSelectionModel's disabled paths, the renderer's
///   disabled look); an offered one is drawn in the tree's plain font, also in an inactive stage
///   (the renderer's regular font), in the muted colour of a hidden component or one in an
///   inactive stage as in the design window's tree.
/// - A click on an offered row toggles it in and out of the selection, Ctrl held or not, and
///   leaves the other rows selected (ToggleTreeSelectionModel.setSelectionPath(): a selection of
///   several rows, DISCONTIGUOUS_TREE_SELECTION); a double-click toggles it twice (Java takes each
///   press of it), so that it stays as it was. Ctrl+A (Cmd+A) selects every row but the Rocket's
///   in place of the selection (ComponentTree's key listener). Space toggles the current row.
/// - The initial selection is the given ids that are offered, in their order.
/// - The selection is read by id (selectedComponentIds()), in the order the rows were selected
///   (Java's getSelectionPaths()), and set by id (setSelectedComponentIds(): the SVG options
///   dialog's "Select All" and "Select None").
/// - The tooltips are the design window's tree's (ComponentTreeRenderer's).
///
/// The view keeps ids only: across a model reset (a change of the rocket's tree, an undo) it
/// expands the whole tree again and selects the ids it had that are still there, in their order.
///
/// NO DRAG AND DROP (OpenRocket bug 134): Java's SelectableComponentTree is a ComponentTree, which
/// enables the design tree's drag and drop (setDragEnabled(true), a ComponentTreeTransferHandler
/// over the document), so that a drag in the chooser moved the design's components. Here the view
/// starts no drag and takes no drop, and its model (a proxy over the ComponentTreeModel) refuses
/// every drag and drop the tree's model would take. A left-button drag selects nothing either
/// (Java's JTree without drag and drop has no drag selection; Qt's multi-selection would toggle
/// the rows swept).
///
/// Deviations from OpenRocket:
/// - Shift and a click toggles the row as a plain click does; Java selects the range from the last
///   row clicked in place of the selection, rows not offered too (which the component analysis
///   then drops).
/// - The arrow keys move the current row without selecting it, and Space toggles it (Qt's
///   multi-selection); Java's arrow keys select the row they reach in place of the selection,
///   one not offered too.
/// - Ctrl+A selects the offered rows only (Qt's selection takes no disabled item); Java's selects
///   every row but the Rocket's, which the component analysis then drops.
/// - As in the design window's tree, a click anywhere in a row is a click on the row (Java counts
///   only its label).
class SelectableComponentTreeView final : public QTreeView
{
    Q_OBJECT

public:
    /// A tree of @p document's rocket (the document and @p preferences, for the tooltips, must
    /// outlive the view) offering the components with the ids @p offered, with those of
    /// @p initialSelection that are offered selected, in their order.
    SelectableComponentTreeView(OpenRocketDocument& document, const Preferences& preferences,
                                const std::vector<Uuid>& offered,
                                const std::vector<Uuid>& initialSelection,
                                QWidget*                 parent = nullptr);
    ~SelectableComponentTreeView() override;

    SelectableComponentTreeView(const SelectableComponentTreeView&)            = delete;
    SelectableComponentTreeView& operator=(const SelectableComponentTreeView&) = delete;
    SelectableComponentTreeView(SelectableComponentTreeView&&)                 = delete;
    SelectableComponentTreeView& operator=(SelectableComponentTreeView&&)      = delete;

    /// The tree's own model of the rocket (the view shows it through a proxy model).
    [[nodiscard]] ComponentTreeModel& componentModel() const noexcept { return *m_tree; }

    /// A BugError: the view shows the model it made, and only that one.
    void setModel(QAbstractItemModel* model) override;

    /// Whether the component with the id @p id is offered (Java: !isPathEnabled()'s opposite).
    [[nodiscard]] bool isOffered(const Uuid& id) const;

    /// The view's row of the component with the id @p id, or an invalid index.
    [[nodiscard]] QModelIndex rowOf(const Uuid& id) const;

    /// The ids of the selected components, in the order they were selected (Java:
    /// getSelectionPaths()); empty when none is.
    [[nodiscard]] std::vector<Uuid> selectedComponentIds() const;

    /// Selects the offered rows of @p ids, in their order, in place of the selection: an id that
    /// is not offered, or not in the tree, is left out, and one given twice counts once; no id
    /// leaves nothing selected (Java: getSelectionModel().setSelectionPaths() and
    /// clearSelection(), SvgOptionsDialog's "Select All" and "Select None"; the Rocket's row is
    /// selected too when it is offered and given, unlike selectAll()).
    void setSelectedComponentIds(const std::vector<Uuid>& ids);

    /// Selects every visible row but the Rocket's, in tree order, in place of the selection
    /// (Ctrl+A; ComponentTree's key listener: setSelectionInterval(1, getRowCount())); a row not
    /// offered stays unselected.
    void selectAll() override;

protected:
    /// Nothing with the left button held: no drag, no drag selection (see the class comment).
    void mouseMoveEvent(QMouseEvent* event) override;
    /// The double-click's second press toggles the row again, as Java's press does.
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    /// modelAboutToBeReset: keeps the selected ids.
    void saveSelection();
    /// modelReset: expands the tree and selects the kept ids that are still there.
    void restoreSelection();
    /// Selects the offered rows of @p ids, in their order, adding them to the selection.
    void selectIds(const std::vector<Uuid>& ids);

    ComponentTreeModel*                             m_tree;
    std::shared_ptr<const std::unordered_set<Uuid>> m_offered;
    QAbstractProxyModel*                            m_proxy{nullptr};
    std::vector<Uuid>                               m_savedSelection;
};

}  // namespace QtRocket::Gui
