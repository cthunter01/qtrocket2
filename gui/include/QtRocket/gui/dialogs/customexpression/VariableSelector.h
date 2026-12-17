#pragma once

#include <optional>

#include <QObject>
#include <QString>

#include "QtRocket/gui/dialogs/customexpression/ExpressionSelectorDialog.h"

class QWidget;

namespace QtRocket
{
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class VariableTableModel;

/// The expression builder's Variable Selector (OpenRocket's VariableSelector, swing
/// gui/customexpression/): "Variable Selector" (CustomVariableSelector.title), the table of the
/// document's flight data types (VariableTableModel, "tableModel"; Name at 70 % of the table's
/// first width, Symbol at 15 %, Units at the rest, Java's 0.7, 0.15 and 0.15 shares), and the
/// buttons "Cancel" and "Insert Variable" (ExpressionBuilderDialog.InsertVariable). A row inserts
/// its symbol; the rest, OpenRocket bug 155 and the deviations are ExpressionSelectorDialog's.
///
/// The table lists every type of the document, the custom expressions' too, also the type of an
/// expression the builder edits, as Java's does; an expression cannot read its own symbol
/// (CompiledCustomExpression), so inserting it turns the Expression LED red.
class VariableSelector final : public ExpressionSelectorDialog
{
    Q_OBJECT

public:
    /// Java's shares of the table's width of the Name and the Symbol columns (the Units column
    /// takes the rest).
    static constexpr double kNameShare   = 0.7;
    static constexpr double kSymbolShare = 0.15;

    /// The selector of the flight data types of @p document (read now: VariableTableModel),
    /// modal to @p parent's window once shown (the builder).
    VariableSelector(const OpenRocketDocument& document, QWidget* parent);
    ~VariableSelector() override;
    VariableSelector(const VariableSelector&)            = delete;
    VariableSelector& operator=(const VariableSelector&) = delete;
    VariableSelector(VariableSelector&&)                 = delete;
    VariableSelector& operator=(VariableSelector&&)      = delete;

    /// Shows a selector of @p document's types over @p parent (ModalDialog: it may go with its
    /// parent while it is open) and returns when it closes: the symbol inserted, nullopt when it
    /// was not.
    [[nodiscard]] static std::optional<QString> choose(QWidget*                  parent,
                                                       const OpenRocketDocument& document);

    [[nodiscard]] VariableTableModel& tableModel() const noexcept { return *m_tableModel; }

private:
    VariableTableModel* m_tableModel{nullptr};
};

}  // namespace QtRocket::Gui
