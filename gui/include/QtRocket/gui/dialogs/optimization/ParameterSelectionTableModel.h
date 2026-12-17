#pragma once

#include <functional>
#include <memory>
#include <span>
#include <vector>

#include <QAbstractTableModel>
#include <QModelIndex>
#include <QObject>
#include <QString>
#include <QVariant>
#include <Qt>

#include "QtRocket/util/Signal.h"

namespace QtRocket
{
class Simulation;
class SimulationModifier;
class Unit;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class DoubleBinding;

/// The model of the Rocket optimization dialog's table of the parameters to optimize
/// (GeneralOptimizationDialog's ParameterSelectionTableModel, GeneralOptimizationDialog.java:
/// 1324-1435, over the dialog's selectedModifiers list, with its DoubleCellRenderer and
/// DoubleCellEditor): the chosen simulation modifiers, one row each, in the order they were added,
/// with the columns "Parameter", "Current", "Minimum" and "Maximum"
/// (GeneralOptimizationDialog.table.col.*).
///
/// What a row shows, each value in its modifier's unit (Java's getModifierUnit(): the default
/// unit of the modifier's unit group at the time it is shown):
/// - Parameter: the modifier's component's toString() (looked up by id in the rocket of the
///   simulation the provider gives), ": " and the modifier's name (OptimizationText::
///   modifierName()): "Nose cone: Length";
/// - Current: the modifier's current value in the provider's simulation (Java: getCurrentSIValue()
///   of the dialog's selected simulation, getSelectedSimulation());
/// - Minimum and Maximum: the modifier's range.
/// Qt::DisplayRole is the text Java's DoubleCellRenderer draws (Unit::toStringUnit(): "10 cm",
/// "N/A" for NaN); Qt::EditRole is Java's getValueAt(): the number in the unit (a double), the
/// Parameter's text.
///
/// Editing: Minimum and Maximum are editable (Java's isCellEditable()). The view edits them with a
/// DoubleCellDelegate over cellBinding() (Java's DoubleCellEditor, a spinner of the number in the
/// unit; K4's recipe): a DoubleBinding over the modifier's minimum or maximum
/// (ObjectSelection::make<SimulationModifier>(), PropertySource::ofObject()) in its unit group,
/// shown in its unit, which writes the modifier (setMinValue(), setMaxValue(): Java's setValueAt(),
/// the number converted from the unit). setData() with a number in the unit does the same. The
/// modifier's range coupling is the core's (AbstractSimulationModifier: a new minimum above the
/// maximum raises the maximum, ...).
///
/// The table follows its modifiers: a change of a modifier's minimum or maximum, whatever made it
/// (the table, the dialog's Reset, a test), shows at once (dataChanged() of its row, Java's
/// fireTableRowsUpdated()) and is told by rangeChanged(), which the dialog answers by clearing its
/// history (OpenRocket bug 164, run 3's P4). A change of the current values (an optimization step,
/// another selected simulation) is shown by refreshValues().
///
/// The rows change as Java's fireTableDataChanged() changes them, with a model reset (the view
/// loses its selection and an open editor, as Java's table does): addModifiers() (the dialog's
/// "Add"), removeModifiers() ("Delete"), removeAll() ("Delete all") and setModifiers() (Reset).
/// A modifier's identity is SimulationModifier::equals() (Java's List.contains() and remove()).
///
/// Deviations from OpenRocket:
/// - A current value that cannot be read (the modifier's component is not in the simulation's
///   rocket) shows as NaN ("N/A"); Java throws a BugException from the table's getValueAt().
///   Without a simulation (the provider gives none) the current values are NaN and the
///   Parameter column shows the modifier's name alone.
/// - The editor's spin box steps by the unit's steps; Java's DoubleCellEditor is a spinner of a
///   plain number (DoubleModel(0), UNITS_NONE), whose steps are a unitless number's.
/// - The unused UnitCellEditor that Java registers for a Unit class no column has is not ported
///   (O-M7-14).
class ParameterSelectionTableModel final : public QAbstractTableModel
{
    Q_OBJECT

public:
    /// The columns (Java's PARAMETER, CURRENT, MIN and MAX).
    static constexpr int kParameterColumn = 0;
    static constexpr int kCurrentColumn   = 1;
    static constexpr int kMinColumn       = 2;
    static constexpr int kMaxColumn       = 3;
    static constexpr int kColumnCount     = 4;

    /// The simulation whose current values and rocket the table shows (the dialog's selected
    /// simulation of its working copy), or null.
    using SimulationProvider = std::function<const Simulation*()>;

    /// An empty table showing the current values of @p simulation's simulation.
    explicit ParameterSelectionTableModel(SimulationProvider simulation, QObject* parent = nullptr);
    ~ParameterSelectionTableModel() override;
    ParameterSelectionTableModel(const ParameterSelectionTableModel&)            = delete;
    ParameterSelectionTableModel& operator=(const ParameterSelectionTableModel&) = delete;
    ParameterSelectionTableModel(ParameterSelectionTableModel&&)                 = delete;
    ParameterSelectionTableModel& operator=(ParameterSelectionTableModel&&)      = delete;

    // ---------------------------------------------------------------------------- the rows

    /// The chosen modifiers, one per row, in order (Java's selectedModifiers).
    [[nodiscard]] const std::vector<std::shared_ptr<SimulationModifier>>& modifiers() const noexcept
    {
        return m_modifiers;
    }

    /// The modifier of @p row, or null for a row the table does not have.
    [[nodiscard]] std::shared_ptr<SimulationModifier> modifierAt(int row) const;

    /// The row of the modifier equal to @p modifier (SimulationModifier::equals()), or -1.
    [[nodiscard]] int rowOf(const SimulationModifier& modifier) const;

    /// Whether the table holds a modifier equal to @p modifier.
    [[nodiscard]] bool contains(const SimulationModifier& modifier) const;

    /// Whether the table holds a modifier equal to each of @p modifiers (Java's
    /// containsAll(), which the dialog's "Add" button is enabled by).
    [[nodiscard]] bool containsAll(
        std::span<const std::shared_ptr<SimulationModifier>> modifiers) const;

    /// Java's addModifiers(): appends each of @p modifiers that the table does not hold yet
    /// (null ones are skipped), in order; a model reset when any was added. Whether any was.
    bool addModifiers(std::span<const std::shared_ptr<SimulationModifier>> modifiers);

    /// Java's removeModifiers(): removes the modifiers equal to each of @p modifiers; a model reset
    /// when any was removed. Whether any was.
    bool removeModifiers(std::span<const std::shared_ptr<SimulationModifier>> modifiers);

    /// "Delete all": removes every row (a model reset when there was one).
    void removeAll();

    /// The table of @p modifiers, in order (Java's resetDesign(): the chosen modifiers replaced by
    /// those of the new copy); a model reset. Null modifiers are a BugError.
    void setModifiers(std::vector<std::shared_ptr<SimulationModifier>> modifiers);

    /// Shows the current values again, after the provider's simulation or its values changed.
    void refreshValues();

    /// The unit the modifier of @p row shows its values in (Java's getModifierUnit(row): the
    /// default unit of its unit group).
    /// @throws BugError for a row the table does not have
    [[nodiscard]] const Unit& unitOf(int row) const;

    /// The binding a DoubleCellDelegate edits the cell at @p index through: for the Minimum and the
    /// Maximum, a new DoubleBinding over that value of the row's modifier, in its unit group and
    /// unit (see the class comment); null for the other columns and an index not of this table.
    [[nodiscard]] std::shared_ptr<DoubleBinding> cellBinding(const QModelIndex& index) const;

    // -------------------------------------------------------------- QAbstractTableModel

    [[nodiscard]] int      rowCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] int      columnCount(const QModelIndex& parent = QModelIndex()) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;
    [[nodiscard]] Qt::ItemFlags flags(const QModelIndex& index) const override;
    /// Java's setValueAt(): a number in the row's unit (any value QVariant::toDouble() reads) as
    /// the Minimum or the Maximum; false for another cell or role, or a value that is no number.
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;

Q_SIGNALS:
    /// The minimum or the maximum of the modifier of @p row changed.
    void rangeChanged(int row);

private:
    /// The modifiers' changed() connections, made again for every new list.
    void connectModifiers();
    /// A modifier's minimum or maximum changed.
    void modifierChanged(const SimulationModifier& modifier);
    /// The Parameter column's text of @p modifier.
    [[nodiscard]] QString parameterText(const SimulationModifier& modifier) const;
    /// The SI value of the cell of @p modifier in @p column (Current, Minimum, Maximum).
    [[nodiscard]] double siValue(const SimulationModifier& modifier, int column) const;

    SimulationProvider                               m_simulation;
    std::vector<std::shared_ptr<SimulationModifier>> m_modifiers;
    std::vector<Signal<>::ScopedConnection>          m_connections;
};

}  // namespace QtRocket::Gui
