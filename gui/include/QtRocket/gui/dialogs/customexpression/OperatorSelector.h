#pragma once

#include <optional>

#include <QObject>
#include <QString>

#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"

class QWidget;

namespace QtRocket::Gui
{

class OperatorTableModel;

/// The expression builder's Operator Selector (OpenRocket's OperatorSelector, swing
/// gui/customexpression/): "Operator Selector" (CustomOperatorSelector.title), the table of the
/// 37 operators and functions (OperatorTableModel, "tableModel"; Operator at 10 % of the table's
/// first width, Description at the rest, Java's 0.1 and 0.9 shares), its Description cells' tool
/// tips the wrapped descriptions, and the buttons "Cancel" and "Insert Operator"
/// (ExpressionBuilderDialog.InsertOperator). A row inserts its operator ("mean([:])"); the rest,
/// OpenRocket bug 155 and the deviations are ExpressionSelectorDialog's.
class OperatorSelector final : public ExpressionSelectorDialog
{
    Q_OBJECT

public:
    /// Java's share of the table's width of the Operator column (the Description column takes the
    /// rest).
    static constexpr double kOperatorShare = 0.1;

    /// The selector, modal to @p parent's window once shown (the builder).
    explicit OperatorSelector(QWidget* parent);
    ~OperatorSelector() override;
    OperatorSelector(const OperatorSelector&)            = delete;
    OperatorSelector& operator=(const OperatorSelector&) = delete;
    OperatorSelector(OperatorSelector&&)                 = delete;
    OperatorSelector& operator=(OperatorSelector&&)      = delete;

    /// Shows a selector over @p parent (ModalDialog: it may go with its parent while it is open)
    /// and returns when it closes: the operator inserted, nullopt when it was not.
    [[nodiscard]] static std::optional<QString> choose(QWidget* parent);

    [[nodiscard]] OperatorTableModel& tableModel() const noexcept { return *m_tableModel; }

private:
    OperatorTableModel* m_tableModel{nullptr};
};

}  // namespace QtRocket::Gui
