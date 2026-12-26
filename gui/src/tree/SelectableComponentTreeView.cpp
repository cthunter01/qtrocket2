#include "QtRocket/gui/tree/SelectableComponentTreeView.h"

#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAbstractProxyModel>
#include <QEvent>
#include <QFont>
#include <QIdentityProxyModel>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QMimeData>
#include <QModelIndex>
#include <QMouseEvent>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTreeView>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtTypes>

#include "QtRocket/gui/tree/ComponentTreeDelegate.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the view's reports (Guard).
QString context()
{
    return QStringLiteral("SelectableComponentTree");
}

/// The ids of the offered components.
using OfferedIds = std::unordered_set<Uuid>;

/// What the view shows of its ComponentTreeModel: the same rows, those not offered neither
/// enabled nor selectable (ToggleTreeSelectionModel's disabled paths), those offered in the
/// tree's plain font (Qt::FontRole, SelectableComponentTreeRenderer's regular font), and no drag
/// or drop at all (OpenRocket bug 134: the tree's model would move the design's components).
class OfferedComponentsModel final : public QIdentityProxyModel
{
public:
    OfferedComponentsModel(ComponentTreeModel& tree, std::shared_ptr<const OfferedIds> offered,
                           QObject* parent)
      : QIdentityProxyModel(parent), m_offered(std::move(offered))
    {
        setSourceModel(&tree);
    }

    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        Qt::ItemFlags flags = QIdentityProxyModel::flags(index);
        flags &= ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled);
        if (index.isValid() && !isOffered(index))
        {
            flags &= ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        }
        return flags;
    }

    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override
    {
        if (role == Qt::FontRole && index.isValid() && isOffered(index))
        {
            QFont plain;
            plain.setItalic(false);
            return QVariant::fromValue(plain);
        }
        return QIdentityProxyModel::data(index, role);
    }

    // OpenRocket bug 134: no drag and no drop, whatever the tree's model would take.
    [[nodiscard]] Qt::DropActions supportedDragActions() const override { return Qt::IgnoreAction; }
    [[nodiscard]] Qt::DropActions supportedDropActions() const override { return Qt::IgnoreAction; }
    [[nodiscard]] QStringList     mimeTypes() const override { return {}; }
    [[nodiscard]] QMimeData*      mimeData(const QModelIndexList& /*indexes*/) const override
    {
        return nullptr;
    }
    [[nodiscard]] bool canDropMimeData(const QMimeData* /*data*/, Qt::DropAction /*action*/,
                                       int /*row*/, int /*column*/,
                                       const QModelIndex& /*parent*/) const override
    {
        return false;
    }
    bool dropMimeData(const QMimeData* /*data*/, Qt::DropAction /*action*/, int /*row*/,
                      int /*column*/, const QModelIndex& /*parent*/) override
    {
        return false;
    }

    /// Whether the row at @p index (of this model) is an offered component's.
    [[nodiscard]] bool isOffered(const QModelIndex& index) const
    {
        const auto* const tree = qobject_cast<const ComponentTreeModel*>(sourceModel());
        if (tree == nullptr)
        {
            return false;
        }
        const std::optional<Uuid> id = tree->componentId(mapToSource(index));
        return id.has_value() && m_offered->contains(*id);
    }

private:
    std::shared_ptr<const OfferedIds> m_offered;
};

/// Appends the visible rows of @p view from @p index down to @p rows, in tree order.
void collectVisible(const QTreeView& view, const QModelIndex& index, QModelIndexList& rows)
{
    rows.append(index);
    if (!view.isExpanded(index))
    {
        return;
    }
    const QAbstractItemModel& model = *view.model();
    const int                 count = model.rowCount(index);
    for (int row = 0; row < count; ++row)
    {
        collectVisible(view, model.index(row, 0, index), rows);
    }
}

}  // namespace

SelectableComponentTreeView::SelectableComponentTreeView(OpenRocketDocument&      document,
                                                         const Preferences&       preferences,
                                                         const std::vector<Uuid>& offered,
                                                         const std::vector<Uuid>& initialSelection,
                                                         QWidget*                 parent)
  : QTreeView(parent),
    m_tree(makeChild<ComponentTreeModel>(this, document, preferences)),
    m_offered(std::make_shared<const OfferedIds>(offered.begin(), offered.end())),
    m_proxy(makeChild<OfferedComponentsModel>(this, *m_tree, m_offered))
{
    // Java's field in ComponentSelectionDialog.
    setObjectName(QStringLiteral("componentTree"));

    // BasicTree: no handle on the Rocket, 26 pixels of indentation, no toggle on double-click.
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setIndentation(ComponentTreeView::kIndentation);
    setExpandsOnDoubleClick(false);
    // ToggleTreeSelectionModel: DISCONTIGUOUS_TREE_SELECTION, a click toggles.
    setSelectionMode(QAbstractItemView::MultiSelection);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    // OpenRocket bug 134: no drag and drop (Java's ComponentTree enables the design tree's).
    setDragEnabled(false);
    setAcceptDrops(false);
    setDropIndicatorShown(false);
    setDragDropMode(QAbstractItemView::NoDragDrop);
    setItemDelegate(makeChild<ComponentTreeDelegate>(this));
    QTreeView::setModel(m_proxy);

    connect(m_proxy, &QAbstractItemModel::modelAboutToBeReset, this,
            guarded([this] { saveSelection(); }, context()));
    connect(m_proxy, &QAbstractItemModel::modelReset, this,
            guarded([this] { restoreSelection(); }, context()));

    // ComponentTree's expandTree(); the initial selection (SelectableComponentTree: the offered
    // paths of initialSelection added, in its order).
    expandAll();
    selectIds(initialSelection);
}

SelectableComponentTreeView::~SelectableComponentTreeView() = default;

void SelectableComponentTreeView::setModel(QAbstractItemModel* /*model*/)
{
    bug("SelectableComponentTreeView shows the model it made only");
}

bool SelectableComponentTreeView::isOffered(const Uuid& id) const
{
    return m_offered->contains(id) && m_tree->indexOf(id).isValid();
}

QModelIndex SelectableComponentTreeView::rowOf(const Uuid& id) const
{
    return m_proxy->mapFromSource(m_tree->indexOf(id));
}

std::vector<Uuid> SelectableComponentTreeView::selectedComponentIds() const
{
    std::vector<Uuid> ids;
    for (const QModelIndex& index : selectionModel()->selectedIndexes())
    {
        if (const std::optional<Uuid> id = m_tree->componentId(m_proxy->mapToSource(index)))
        {
            ids.push_back(*id);
        }
    }
    return ids;
}

void SelectableComponentTreeView::setSelectedComponentIds(const std::vector<Uuid>& ids)
{
    // DefaultTreeSelectionModel.setSelectionPaths(): the paths given, in their order, in place of
    // the selection; none of them (or clearSelection()) leaves it empty.
    selectionModel()->clearSelection();
    selectIds(ids);
}

void SelectableComponentTreeView::selectAll()
{
    // ComponentTree's key listener: setSelectionInterval(1, getRowCount()), row 0 the Rocket,
    // which replaces the selection.
    QModelIndexList   rows;
    const QModelIndex rocket = m_proxy->mapFromSource(m_tree->rocketIndex());
    if (rocket.isValid())
    {
        collectVisible(*this, rocket, rows);
    }
    QItemSelection selection;
    for (qsizetype i = 1; i < rows.size(); ++i)
    {
        if (rows.at(i).flags().testFlag(Qt::ItemIsSelectable))
        {
            selection.select(rows.at(i), rows.at(i));
        }
    }
    selectionModel()->select(selection,
                             QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
}

void SelectableComponentTreeView::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons().testFlag(Qt::LeftButton))
    {
        // No drag (bug 134) and no drag selection, as Java's JTree without drag and drop.
        event->accept();
        return;
    }
    QTreeView::mouseMoveEvent(event);
}

void SelectableComponentTreeView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton)
    {
        QTreeView::mouseDoubleClickEvent(event);
        return;
    }
    // Java's BasicTreeUI takes every press, the double-click's second too: setSelectionPath()
    // toggles the row again (toggleClickCount 0: no expansion).
    QMouseEvent press(QEvent::MouseButtonPress, event->position(), event->scenePosition(),
                      event->globalPosition(), event->button(), event->buttons(),
                      event->modifiers(), event->pointingDevice());
    QTreeView::mousePressEvent(&press);
    event->setAccepted(press.isAccepted());
}

void SelectableComponentTreeView::saveSelection()
{
    // The mirror's ids are safe to read here (ComponentTreeModel); no component may be.
    m_savedSelection = selectedComponentIds();
}

void SelectableComponentTreeView::restoreSelection()
{
    expandAll();
    const std::vector<Uuid> saved = std::exchange(m_savedSelection, {});
    selectIds(saved);
}

void SelectableComponentTreeView::selectIds(const std::vector<Uuid>& ids)
{
    for (const Uuid& id : ids)
    {
        const QModelIndex row = rowOf(id);
        if (row.isValid() && row.flags().testFlag(Qt::ItemIsSelectable) &&
            !selectionModel()->isSelected(row))
        {
            selectionModel()->select(row, QItemSelectionModel::Select | QItemSelectionModel::Rows);
        }
    }
}

}  // namespace QtRocket::Gui
