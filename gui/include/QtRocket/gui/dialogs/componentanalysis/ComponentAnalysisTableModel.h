#pragma once

#include <optional>
#include <vector>

#include <QAbstractTableModel>
#include <QColor>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/componentanalysis/ComponentAnalysisTables.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket
{
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The model of one of the three tables of the component analysis' General tab
/// (ComponentAnalysisGeneralPanel.java's CAColumnTableModels and the renderers that draw them:
/// CustomCellRenderer, StabilityCellRenderer, DragCellRenderer, RollDynamicsCellRenderer), over
/// the core's ComponentAnalysisTables: the rows and texts the table shows, by what the cells
/// show and how (Qt's item roles), for a QTableView with a ComponentAnalysisTableDelegate and a
/// RichTextHeaderView.
///
/// The columns (headers in Qt::DisplayRole, the HTML ones as Java writes them):
/// - STABILITY: "Component", "Instance Mass (<unit>)", "Aggregate Mass (<unit>)", "Aggregate CG
///   Location (<unit>)", "CP (<unit>)" and "<html>C<sub>N<sub>&alpha;</sub></sub>", each with
///   its tool tip (Qt::ToolTipRole header data: the ColumnTable's header tool tips); the masses
///   in the default mass unit and the lengths in the default length unit when the model is made
///   (Java fixes them when the dialog is made), the CNa without a unit;
/// - DRAG: "Component", "<html>Pressure C<sub>D</sub>", "<html>Base C<sub>D</sub>",
///   "<html>Friction C<sub>D</sub>", "<html>Per instance C<sub>D</sub>" and "<html>Total
///   C<sub>D</sub>" (no header tool tips: a plain JTable);
/// - ROLL: "Component", "Roll forcing coefficient", "Roll damping coefficient" and "<html>Total
///   C<sub>l</sub>".
///
/// The cells (setTables() takes the rows of one computation):
/// - the Component column: the row's name ("Total (Rocket)", translated, for the rocket's rows;
///   a motor's designation), its full text as the tool tip (getComponentCellToolTip():
///   componentCellToolTip(), the Component column only), the small icon of its component
///   (ComponentIcons: a mass component's type's; none for the rocket and a motor) and its
///   hierarchy depth (kHierarchyDepthRole: the delegate indents the cell by
///   kComponentHierarchyIndent pixels per level);
/// - the numbers: DecimalFormat "0.###" (Java's formatDouble(), HALF_EVEN, "NaN"); a CP and CNa
///   the force analysis could not give are empty (OpenRocket bug 135: ComponentAnalysisTables);
/// - the drag table's CDs: "<0.###>  (<%.0f>%)", the value and its share of the rocket's CD
///   (ComponentAnalysisTables::dragShare(), rounded half up: Strings::formatFixed()), on the heat
///   map's colour (dragHeatColor(), Qt::BackgroundRole) in black (Qt::ForegroundRole); the
///   per-instance CD alone, and nothing on the rocket's row, whose cell is striped
///   (kStripedRole, drawn by the delegate) on the table's own background;
/// - bold (Qt::FontRole): the Stability table's first row (the rocket's), and the drag table's
///   rocket row and its Total CD column.
/// kComponentIdRole gives a row's component id (a QString, empty for a motor's row), and
/// componentIdAt() the id itself: a click on a row selects its component in the design window
/// (CAListSelectionListener), by id, as the rows keep no component pointer.
///
/// setTables() keeps the rows where they are: the rows both computations have change their data
/// (dataChanged()), the others are inserted at or removed from the end, so that a view keeps its
/// scroll position and column widths, as a JTable does over fireTableDataChanged(). A view's
/// selection of a kept row is left to the view's owner, which clears it as Java's JTable does over
/// fireTableDataChanged() (ComponentAnalysisGeneralPanel); that of a removed row goes with it.
///
/// Deviations from OpenRocket:
/// - The heat map's colour is Qt's conversion of Java's hue, saturation and brightness
///   (QColor::fromHsvF()), which may differ by one in a channel from Java's Color.getHSBColor();
///   a CD that is not finite (or too large for a float) has no heat colour (the table's
///   background; Java's turns NaN and an infinity red, a negative infinity green).
/// - The stripes are those of the delegate (ComponentAnalysisTableDelegate).
/// - The CNa column's header, a literal Java does not translate, goes through tr().
class ComponentAnalysisTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The table a model is of.
    enum class Table
    {
        STABILITY,
        DRAG,
        ROLL,
    };

    /// A row's component id, a QString (Uuid::toString()), empty for a motor's row.
    static constexpr int kComponentIdRole = Qt::UserRole;
    /// The number of ancestors of a row's component (an int), in the Component column.
    static constexpr int kHierarchyDepthRole = Qt::UserRole + 1;
    /// Whether a cell is striped (a bool): the drag table's per-instance CD of the rocket.
    static constexpr int kStripedRole = Qt::UserRole + 2;
    /// The indent of a hierarchy level, in pixels (COMPONENT_HIERARCHY_INDENT).
    static constexpr int kComponentHierarchyIndent = 12;
    /// The number of decimal places of the cells (the renderers' decimalPlaces).
    static constexpr int kDecimalPlaces = 3;

    /// The empty model of @p table, its units the default units now.
    explicit ComponentAnalysisTableModel(Table table, QObject* parent = nullptr);
    ~ComponentAnalysisTableModel() override;
    ComponentAnalysisTableModel(const ComponentAnalysisTableModel&)            = delete;
    ComponentAnalysisTableModel& operator=(const ComponentAnalysisTableModel&) = delete;
    ComponentAnalysisTableModel(ComponentAnalysisTableModel&&)                 = delete;
    ComponentAnalysisTableModel& operator=(ComponentAnalysisTableModel&&)      = delete;

    [[nodiscard]] Table table() const noexcept { return m_table; }

    /// Shows the rows of the model's table of @p tables (see the class comment).
    void setTables(const ComponentAnalysisTables& tables);

    /// The component of @p row; nullopt for a motor's row and a row that is not there (Java's
    /// getComponentForRow(): null).
    [[nodiscard]] std::optional<Uuid> componentIdAt(int row) const;

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;

    /// The tool tip of a cell of @p column showing @p value (getComponentCellToolTip()): the
    /// value's text in the Component column (column 0), none (a null QString) elsewhere and for
    /// no value (Java's null).
    [[nodiscard]] static QString componentCellToolTip(const QVariant& value, int column);

    /// The text of @p value in the cells ("0.###", DecimalFormat's: "NaN", "-0" for a negative
    /// value that rounds to zero).
    [[nodiscard]] static QString numberText(double value);

    /// The background of a drag cell of @p cd (DragCellRenderer): r = cd / 1.5 in float, the hue
    /// 0.3333 (1 - 2r) clamped to [0, 0.3333], the saturation 0.8r + 0.1(1 - r) clamped to
    /// [0, 1] and the brightness 1; nullopt for a CD that is not finite, or whose r is no finite
    /// float (see the class comment).
    [[nodiscard]] static std::optional<QColor> dragHeatColor(double cd);

private:
    /// A row as the table shows it.
    struct Row
    {
        ComponentAnalysisTables::RowComponent component;
        /// The texts of the columns after the Component column.
        QStringList texts;
        /// The heat colours of those columns (the drag table's), nullopt for none.
        std::vector<std::optional<QColor>> heat;
    };

    /// The rows of the model's table of @p tables.
    [[nodiscard]] std::vector<Row> rowsOf(const ComponentAnalysisTables& tables) const;
    [[nodiscard]] std::vector<Row> stabilityRowsOf(const ComponentAnalysisTables& tables) const;
    [[nodiscard]] static std::vector<Row> dragRowsOf(const ComponentAnalysisTables& tables);
    [[nodiscard]] static std::vector<Row> rollRowsOf(const ComponentAnalysisTables& tables);

    /// The name of @p row's component as the Component column shows it.
    [[nodiscard]] static QString componentText(const Row& row);
    /// The Component column's data of @p row for @p role.
    [[nodiscard]] static QVariant componentData(const Row& row, int role);
    /// Whether the cell (@p row, @p column) is bold.
    [[nodiscard]] bool isBold(int row, int column) const;

    Table m_table;
    /// The units of the Stability table's masses and lengths (the default units when made).
    const Unit*      m_massUnit;
    const Unit*      m_lengthUnit;
    QStringList      m_headers;
    QStringList      m_headerToolTips;
    std::vector<Row> m_rows;
};

}  // namespace QtRocket::Gui
