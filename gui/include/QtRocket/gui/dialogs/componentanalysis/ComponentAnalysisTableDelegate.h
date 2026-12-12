#pragma once

#include <QObject>
#include <QSize>
#include <QStyledItemDelegate>

class QModelIndex;
class QPainter;
class QStyleOptionViewItem;

namespace QtRocket::Gui
{

/// How the cells of the component analysis' General tab tables are drawn beyond what Qt's
/// delegate draws from their model's roles (ComponentAnalysisTableModel; Java's
/// CustomCellRenderer and DragCellRenderer):
/// - the Component column's content (icon and text) indented by
///   ComponentAnalysisTableModel::kComponentHierarchyIndent pixels per hierarchy level (the
///   model's kHierarchyDepthRole: Java's empty border inside the label), its background and
///   selection over the whole cell, and its size hint wider by the indent;
/// - a striped cell (kStripedRole: the drag table's per-instance CD of the rocket): its
///   background, then thin lines rising to the right every 13 pixels (Java's StripedLabelUI with
///   lines 1 pixel wide, 12 apart) in the text colour (the highlighted text's when selected), and
///   no text.
/// Every other cell is QStyledItemDelegate's.
class ComponentAnalysisTableDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

public:
    /// The width of a stripe's line and the space between two (StripedLabelUI(1, 12)).
    static constexpr int kStripeWidth   = 1;
    static constexpr int kStripeSpacing = 12;

    explicit ComponentAnalysisTableDelegate(QObject* parent = nullptr);
    ~ComponentAnalysisTableDelegate() override;
    ComponentAnalysisTableDelegate(const ComponentAnalysisTableDelegate&)            = delete;
    ComponentAnalysisTableDelegate& operator=(const ComponentAnalysisTableDelegate&) = delete;
    ComponentAnalysisTableDelegate(ComponentAnalysisTableDelegate&&)                 = delete;
    ComponentAnalysisTableDelegate& operator=(ComponentAnalysisTableDelegate&&)      = delete;

    /// The indent of @p index's content in pixels: its hierarchy depth times the indent of a
    /// level in the Component column, 0 elsewhere.
    [[nodiscard]] static int indentOf(const QModelIndex& index);

    void                paint(QPainter* painter, const QStyleOptionViewItem& option,
                              const QModelIndex& index) const override;
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option,
                                 const QModelIndex&          index) const override;

private:
    /// Draws the cell's background (and selection) over its whole rectangle.
    void paintBackground(QPainter* painter, const QStyleOptionViewItem& option,
                         const QModelIndex& index) const;
    /// Draws a striped cell.
    void paintStripes(QPainter* painter, const QStyleOptionViewItem& option,
                      const QModelIndex& index) const;
};

}  // namespace QtRocket::Gui
