#pragma once

#include <memory>
#include <vector>

#include <QObject>
#include <QTableView>

class QAbstractItemModel;
class QWidget;

namespace QtRocket
{
class SimulationModifier;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class ParameterSelectionTableModel;

/// The Rocket optimization dialog's table of the parameters to optimize
/// (GeneralOptimizationDialog's selectedModifierTable, whose object name it takes): a QTableView of
/// a ParameterSelectionTableModel whose Minimum and Maximum cells are edited in a
/// DoubleCellDelegate over the model's cellBinding() (Java's DoubleCellEditor; an open editor
/// commits when it loses the focus, Java's terminateEditOnFocusLost). Rows are selected whole,
/// several at once (Java's MULTIPLE_INTERVAL_SELECTION); a cell is edited on a double-click, a
/// typed key or F2 (JTable's); no row header; the Parameter column takes the width the others leave
/// (Java's preferred widths 150, 40, 40 and 40 share the table's width).
///
/// The model must outlive the view; the view shows no other (setModel() is a BugError).
class ParameterSelectionTable final : public QTableView
{
    Q_OBJECT

public:
    /// The view of @p model, which must outlive it.
    explicit ParameterSelectionTable(ParameterSelectionTableModel& model,
                                     QWidget*                      parent = nullptr);
    ~ParameterSelectionTable() override;
    ParameterSelectionTable(const ParameterSelectionTable&)            = delete;
    ParameterSelectionTable& operator=(const ParameterSelectionTable&) = delete;
    ParameterSelectionTable(ParameterSelectionTable&&)                 = delete;
    ParameterSelectionTable& operator=(ParameterSelectionTable&&)      = delete;

    /// The model, set at construction.
    [[nodiscard]] ParameterSelectionTableModel& parameterModel() const noexcept { return *m_model; }

    /// A BugError: the view shows its own model only.
    void setModel(QAbstractItemModel* model) override;

    /// The modifiers of the selected rows, in the order of the rows (Java's getSelectedModifiers():
    /// getSelectedRows(), which JTable gives in ascending order).
    [[nodiscard]] std::vector<std::shared_ptr<SimulationModifier>> selectedModifiers() const;

    /// Commits the open editor's text, if any (Java: getCellEditor().stopCellEditing(), which the
    /// dialog calls before Add and Delete).
    void commitEdit();

private:
    ParameterSelectionTableModel* m_model;
};

}  // namespace QtRocket::Gui
