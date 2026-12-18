#pragma once

#include <cstddef>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/simulation/montecarlo/MonteCarloDistribution.h"
#include "QtRocket/simulation/montecarlo/MonteCarloParameter.h"

namespace QtRocket
{
class MonteCarloSettings;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The input spreads' table of OpenRocket's Monte Carlo setup dialog (swing
/// gui/simulation/LandingDispersionDialog.java: its ParameterTableModel over the ParameterRows of
/// createParameterRows(), with the renderers of its columns): one row per uncertain parameter, in
/// the order of MonteCarloParameter (Java's rows have that order), each with the distribution and
/// the spread the user chooses. The columns (kGroupColumn to kUnitColumn):
/// - "Group": the row's group ("Weather", "Launcher", "Vehicle", "Propulsion", "Recovery"), in a
///   bold font (Qt::FontRole: Java's GroupTableRenderer);
/// - "Parameter": MonteCarloLabels::parameter();
/// - "Distribution": MonteCarloLabels::distribution() of the row's distribution (Java's
///   DistributionTableRenderer); its Qt::EditRole is the distribution as an int, which setData()
///   takes back (the dialog's MonteCarloDistributionDelegate edits it);
/// - "Spread": the spread in the row's unit, DecimalFormat "0.####" (Java's SpreadTableRenderer);
///   its Qt::EditRole is Java's Double.toString() of the spread (the text JTable's number editor
///   starts from), which setData() parses as Java's Double does (Strings::javaParseDouble());
/// - "Unit": the symbol of the row's unit.
/// Only the distribution and the spread are editable. kParameterRole gives every cell's
/// parameter (an int of MonteCarloParameter), for the distribution editor.
///
/// The units: each row's group's default unit when the model is made (Java's row(): wind speed in
/// UNITS_WINDSPEED's, the angles in UNITS_ANGLE's, the fractions in UNITS_RELATIVE's, the axial CG
/// in UNITS_MOTOR_DIMENSIONS', the delays in UNITS_SHORT_TIME's), kept for the model's life: a
/// row's spread is in its unit, Row::internalUnitsPerDisplayUnit (Unit::getMultiplier()) times it
/// in SI units. The default spreads (defaultSpread(), SI) are Java's: wind speed 1 m/s, wind
/// direction 10 degrees, air density 2 %, guide tilt 1 degree, guide azimuth 5 degrees, total mass
/// 2 %, axial CG 5 mm, axial drag 10 %, normal force 10 %, thrust 5 %, ignition timing 0.1 s,
/// recovery drag 15 % and deployment timing 0.5 s, each NORMAL; a new model has them
/// (Unit::toUnit() of each).
///
/// The spread may be anything Java's Double reads (negative, NaN, an infinity): the dialog refuses
/// it when it builds the settings ("Enter a finite, non-negative spread for ...").
///
/// Deviations from OpenRocket:
/// - setData() refuses a distribution its row cannot take (a log-normal one of a parameter that is
///   not relative: isDistributionAvailable()), which only the editor kept Java's model from
///   taking (MonteCarloSettings::Builder would throw for it), and a text that is no number
///   (Java's editor keeps it open with a red border; Qt's view closes the editor, the spread
///   unchanged).
class LandingDispersionParameterModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns, in their order (Java's columns).
    static constexpr int kGroupColumn        = 0;
    static constexpr int kParameterColumn    = 1;
    static constexpr int kDistributionColumn = 2;
    static constexpr int kSpreadColumn       = 3;
    static constexpr int kUnitColumn         = 4;
    static constexpr int kColumnCount        = 5;

    /// The role of a cell's parameter: an int of MonteCarloParameter.
    static constexpr int kParameterRole = Qt::UserRole;

    /// The number of rows: one per parameter, the row of a parameter at its ordinal().
    static constexpr std::size_t kRowCount = kMonteCarloParameterCount;

    /// One row (Java's ParameterRow).
    struct Row
    {
        /// The group's name (shown bold).
        QString group;
        /// MonteCarloLabels::parameter() of the parameter.
        QString name;
        /// The parameter's help, LandingDispersionDlg.parameter.<key>.help.
        QString             description;
        MonteCarloParameter parameter{MonteCarloParameter::WIND_SPEED};
        /// The symbol of the row's unit.
        QString unit;
        /// SI units per unit of the row (Unit::getMultiplier()).
        double internalUnitsPerDisplayUnit{1.0};
        /// The default spread, in the row's unit.
        double                 defaultSpread{0.0};
        MonteCarloDistribution distribution{MonteCarloDistribution::NORMAL};
        /// The spread, in the row's unit.
        double spread{0.0};
    };

    /// The rows with their default spreads, in the default units of now (see the class comment).
    explicit LandingDispersionParameterModel(QObject* parent = nullptr);
    ~LandingDispersionParameterModel() override;
    LandingDispersionParameterModel(const LandingDispersionParameterModel&)            = delete;
    LandingDispersionParameterModel& operator=(const LandingDispersionParameterModel&) = delete;
    LandingDispersionParameterModel(LandingDispersionParameterModel&&)                 = delete;
    LandingDispersionParameterModel& operator=(LandingDispersionParameterModel&&)      = delete;

    /// Java's default spread of @p parameter, in SI units (see the class comment).
    [[nodiscard]] static double defaultSpread(MonteCarloParameter parameter) noexcept;

    /// The rows, in their order.
    [[nodiscard]] const std::vector<Row>& rows() const noexcept { return m_rows; }
    /// The row @p row.
    /// @throws BugError when @p row is not a row
    [[nodiscard]] const Row& row(int row) const;

    /// Java's setValueAt() of a distribution: sets the row's distribution and tells the views.
    /// False, and nothing changes, when the row cannot take it (isDistributionAvailable()).
    /// @throws BugError when @p row is not a row
    bool setDistribution(int row, MonteCarloDistribution distribution);
    /// Java's setValueAt() of a spread (in the row's unit; any double): sets it and tells the
    /// views.
    /// @throws BugError when @p row is not a row
    void setSpread(int row, double spread);

    /// "All fixed" (setAllFixed()): every spread 0, the distributions kept.
    void setAllFixed();
    /// "Reset to default" (setDefaultValues()): every row's default spread, NORMAL.
    void setDefaultValues();
    /// Java's loadSettings() of the rows: each row's distribution and spread (in the row's unit) of
    /// @p settings' uncertainty of its parameter (NORMAL and 0 for a fixed one).
    void loadSettings(const MonteCarloSettings& settings);

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index,
                                int                role = Qt::DisplayRole) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role = Qt::DisplayRole) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
    /// Qt::EditRole of the distribution (an int) or the spread (a text Java's Double reads, or a
    /// number); see the class comment for what is refused.
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override;

    /// The text of the spread @p spread (DecimalFormat "0.####").
    [[nodiscard]] static QString spreadText(double spread);

private:
    /// Checks that @p row is a row.
    void checkRow(int row) const;
    /// Tells the views that every row changed (fireTableRowsUpdated(0, size - 1)).
    void allRowsChanged();

    std::vector<Row> m_rows;
};

}  // namespace QtRocket::Gui
