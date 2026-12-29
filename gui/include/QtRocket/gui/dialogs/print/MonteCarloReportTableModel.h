#pragma once

#include <memory>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QVariant>
#include <Qt>

namespace QtRocket
{
class Preferences;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class LandingDispersionAnalysisCache;

/// The table of OpenRocket's choice of the simulations of a Monte Carlo report (swing
/// gui/dialogs/MonteCarloReportOptionsPanel.java:96-207, its inner SimulationTableModel, a name the
/// area simulation has taken): one row per simulation, in the order given (the document's), with
/// - "Include": the row's tick (Qt::CheckStateRole), the only cell the user changes;
/// - "Simulation": its name;
/// - "Flight configuration": the name of the configuration it flies;
/// - "Runs": the run count of its landing-dispersion settings, without grouping ("1500") and at the
///   right (JTable's renderer of an Integer), or nothing without settings;
/// - "Result status": "Not configured" without settings, else "Cached" when the window's cache has
///   a valid result of them (LandingDispersionAnalysisCache::get()), else "Must be run".
///
/// A row keeps two things: its tick, and whether the simulation had settings when the row was last
/// looked at. Both start as true exactly when Simulation::getLandingDispersionSettings() holds
/// settings. Everything else is read from the simulation, the cache and the preferences each time a
/// view asks: what a setup dialog did to other rows (a tick changes nothing in the design) shows
/// without a word to the model as soon as the cell is painted again.
///
/// A row cannot be ticked while its simulation has no settings: ticking it asks for them instead
/// (configurationRequested()), and whoever answers says configurationChanged() afterwards.
///
/// Kept as in OpenRocket:
/// - a row the user unticked stays unticked when its simulation is configured anew: only a
///   simulation without settings before is ticked by its new ones (:187-199);
/// - the tick of a row whose settings went stays, but does not count (selectedSimulations(),
///   :172-177).
class MonteCarloReportTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in their order (Java's COLUMN_KEYS).
    static constexpr int kIncludeColumn       = 0;
    static constexpr int kSimulationColumn    = 1;
    static constexpr int kConfigurationColumn = 2;
    static constexpr int kRunsColumn          = 3;
    static constexpr int kStatusColumn        = 4;
    static constexpr int kColumnCount         = 5;

    /// The rows of @p simulations (none null, else a BugError). @p cache is the design's window's
    /// and @p preferences say how a flight configuration is named; both outlive the model.
    MonteCarloReportTableModel(std::vector<std::shared_ptr<Simulation>> simulations,
                               LandingDispersionAnalysisCache&          cache,
                               const Preferences& preferences, QObject* parent = nullptr);
    ~MonteCarloReportTableModel() override;
    MonteCarloReportTableModel(const MonteCarloReportTableModel&)            = delete;
    MonteCarloReportTableModel& operator=(const MonteCarloReportTableModel&) = delete;
    MonteCarloReportTableModel(MonteCarloReportTableModel&&)                 = delete;
    MonteCarloReportTableModel& operator=(MonteCarloReportTableModel&&)      = delete;

    /// The simulations the report is to hold: those ticked that have settings, in their order.
    [[nodiscard]] std::vector<std::shared_ptr<Simulation>> selectedSimulations() const;
    /// The simulation of the row @p row.
    /// @throws BugError when @p row is not a row
    [[nodiscard]] const std::shared_ptr<Simulation>& simulationAt(int row) const;

    /// Java's configurationChanged(), after the setup dialog of @p simulation was closed: ticks the
    /// row when the simulation has settings and had none, and tells the views that the row changed.
    /// Nothing for a simulation without a row.
    void configurationChanged(const Simulation& simulation);
    /// Tells the views that every row changed. Java's fireTableDataChanged() also takes the
    /// table's selection away; here it stays.
    void refresh();

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int                role = Qt::DisplayRole) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role = Qt::DisplayRole) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
    /// Ticks or unticks a row: the Qt::CheckStateRole of its Include cell. False for anything else,
    /// and for a tick on a simulation without settings, which changes nothing and emits
    /// configurationRequested().
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

Q_SIGNALS:
    /// The user wants the row @p row in the report, but its simulation has no settings yet. Emitted
    /// from inside setData(), which a view's event handler calls: show no dialog in its slot.
    void configurationRequested(int row);

private:
    /// One row (Java's Row).
    struct Row
    {
        std::shared_ptr<Simulation> simulation;
        /// Java's selected.
        bool ticked{false};
        bool wasConfigured{false};
    };

    /// The row of @p index, or null when it is no cell of this table.
    [[nodiscard]] const Row* rowOf(const QModelIndex& index) const;

    std::vector<Row>                m_rows;
    LandingDispersionAnalysisCache* m_cache;
    const Preferences*              m_preferences;
};

}  // namespace QtRocket::Gui
