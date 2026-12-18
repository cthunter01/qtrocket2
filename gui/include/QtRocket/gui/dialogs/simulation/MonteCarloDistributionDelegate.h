#pragma once

#include <QObject>
#include <QStyledItemDelegate>

class QAbstractItemModel;
class QModelIndex;
class QStyleOptionViewItem;
class QWidget;

namespace QtRocket::Gui
{

/// The editor of the "Distribution" column of OpenRocket's Monte Carlo setup dialog (swing
/// gui/simulation/LandingDispersionDialog.java's DistributionCellEditor, a DefaultCellEditor of a
/// DistributionComboBox): a MonteCarloDistributionComboBox (object name "distributionEditor") told
/// the row's parameter (the model's LandingDispersionParameterModel::kParameterRole) before it
/// shows the cell's distribution (its Qt::EditRole, an int), so that it offers every distribution
/// and refuses those the row cannot take. Choosing an item commits it into the model (Qt::EditRole,
/// the distribution as an int) and closes the editor, as the combo box's action stops Java's
/// editing; a focus loss commits too (Qt's delegate). A defect while committing (a BugError: no
/// distribution selected, a row the model does not have) is reported through Guard ("Distribution")
/// and commits nothing; the editor still closes.
class MonteCarloDistributionDelegate final : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit MonteCarloDistributionDelegate(QObject* parent = nullptr);
    ~MonteCarloDistributionDelegate() override;
    MonteCarloDistributionDelegate(const MonteCarloDistributionDelegate&)            = delete;
    MonteCarloDistributionDelegate& operator=(const MonteCarloDistributionDelegate&) = delete;
    MonteCarloDistributionDelegate(MonteCarloDistributionDelegate&&)                 = delete;
    MonteCarloDistributionDelegate& operator=(MonteCarloDistributionDelegate&&)      = delete;

    /// A MonteCarloDistributionComboBox of the cell's row's parameter.
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;
    /// Selects the cell's distribution (none the row cannot take).
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    /// The distribution selected, into the model.
    void setModelData(QWidget* editor, QAbstractItemModel* model,
                      const QModelIndex& index) const override;

private:
    /// The user chose an item of the editor that sent it: committed, then closed.
    void commitAndCloseEditor();
};

}  // namespace QtRocket::Gui
