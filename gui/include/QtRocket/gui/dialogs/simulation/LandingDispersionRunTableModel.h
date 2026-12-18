#pragma once

#include <memory>
#include <optional>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/simulation/montecarlo/LandingBody.h"

namespace QtRocket
{
class MonteCarloResult;
class MonteCarloRunResult;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The "Trajectory outcomes" table of OpenRocket's Monte Carlo results dialog (swing
/// gui/simulation/LandingDispersionResultsDialog.java, its RunTableModel and RunNumberRenderer):
/// one row per trajectory of a landing-dispersion result, the nominal trajectory first and then
/// the runs 1 to n, each as it went for the landing body the dialog shows (setBody(); none, Java's
/// null body, until it is given one). Its columns (kRunColumn to kFlightTimeColumn), with their
/// header texts in the distance unit given (Java: UNITS_DISTANCE's default unit) and their tool
/// tips (columnToolTip(), the provider of the dialog's HeaderToolTipTable):
/// - "Run": "Nominal" for the nominal trajectory (RunNumberRenderer), the run's number for the
///   others;
/// - "Status": "Failed: <message>" when the trajectory, or the body in it, failed (the run's
///   failure for no body), "No landing for body" when the body has no landing point there,
///   "Success" otherwise;
/// - "East (<unit>)", "North (<unit>)", "Range (<unit>)": the body's landing point, its distance
///   from the pad (LandingPoint::rangeFromPad()), empty without one;
/// - "Max altitude (<unit>)", "Flight time (s)": the trajectory's, empty when not finite.
/// The numbers are DecimalFormat "0.##" of the value in the unit (Java's format()).
///
/// Sorting (LandingDispersionRunTableSorter, the JTable's TableRowSorter): kSortValueRole holds
/// what a column sorts by: the run's number (Java's Integer column: 0 for the nominal trajectory,
/// so it sorts first), nothing for the status (sorted as text, Java's String column), and for the
/// numeric columns the shown value in the unit (a double, rounded no further), or nothing for an
/// empty cell (sorted as Java sorts its empty text: before every number). OpenRocket bug 157:
/// OpenRocket's numeric columns hold their formatted text and sort as text ("10.5" before "9.2");
/// QtRocket's sort by value. sortsAsText() tells the columns that sort by their text.
///
/// A model of the dialog's result (shared, never changed); the texts are made when asked.
class LandingDispersionRunTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in their order (RunTableModel.COLUMN_KEYS: run, status, east, north, range,
    /// maxAltitude, flightTime).
    static constexpr int kRunColumn         = 0;
    static constexpr int kStatusColumn      = 1;
    static constexpr int kEastColumn        = 2;
    static constexpr int kNorthColumn       = 3;
    static constexpr int kRangeColumn       = 4;
    static constexpr int kMaxAltitudeColumn = 5;
    static constexpr int kFlightTimeColumn  = 6;
    static constexpr int kColumnCount       = 7;

    /// The role of the value a cell sorts by (see the class comment): an int for the run, a double
    /// for a number, an invalid QVariant for none.
    static constexpr int kSortValueRole = Qt::UserRole;

    /// The table of @p result (which must not be null) in @p distanceUnit (which must outlive the
    /// model), without a body.
    LandingDispersionRunTableModel(std::shared_ptr<const MonteCarloResult> result,
                                   const Unit& distanceUnit, QObject* parent = nullptr);
    ~LandingDispersionRunTableModel() override;
    LandingDispersionRunTableModel(const LandingDispersionRunTableModel&)            = delete;
    LandingDispersionRunTableModel& operator=(const LandingDispersionRunTableModel&) = delete;
    LandingDispersionRunTableModel(LandingDispersionRunTableModel&&)                 = delete;
    LandingDispersionRunTableModel& operator=(LandingDispersionRunTableModel&&)      = delete;

    /// Shows the trajectories as they went for @p body (nullopt: none), every row anew
    /// (fireTableDataChanged(): a model reset).
    void setBody(std::optional<LandingBody> body);
    /// The body shown; nullopt for none.
    [[nodiscard]] const std::optional<LandingBody>& body() const noexcept { return m_body; }

    /// The trajectory of @p row: the nominal one for 0, the run @p row for the others.
    /// @throws BugError for a row outside the table
    [[nodiscard]] const MonteCarloRunResult& run(int row) const;

    /// The tool tip of the column @p column's header (getColumnToolTip()); empty for a column
    /// outside the table.
    [[nodiscard]] static QString columnToolTip(int column);

    /// Whether the column @p column sorts by its text (the status) rather than by kSortValueRole.
    [[nodiscard]] static bool sortsAsText(int column) noexcept { return column == kStatusColumn; }

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int                role = Qt::DisplayRole) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role = Qt::DisplayRole) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;

private:
    /// The text of the column @p column for the trajectory @p run (getValueAt() and the run's
    /// renderer).
    [[nodiscard]] QString textOf(const MonteCarloRunResult& run, int column) const;
    /// The value the column @p column sorts @p run by (kSortValueRole).
    [[nodiscard]] QVariant sortValueOf(const MonteCarloRunResult& run, int column) const;
    /// The number the numeric column @p column shows for @p run, in the unit; nullopt for an
    /// empty cell.
    [[nodiscard]] std::optional<double> numberOf(const MonteCarloRunResult& run, int column) const;
    /// The header text of @p column.
    [[nodiscard]] QString columnName(int column) const;

    std::shared_ptr<const MonteCarloResult> m_result;
    const Unit*                             m_distanceUnit;
    std::optional<LandingBody>              m_body;
};

}  // namespace QtRocket::Gui
