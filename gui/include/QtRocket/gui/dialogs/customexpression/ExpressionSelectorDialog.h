#pragma once

#include <concepts>
#include <optional>
#include <span>
#include <utility>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/gui/dialogs/ModalDialog.h"

class QAbstractItemModel;
class QPushButton;
class QTableView;
class QWidget;

namespace QtRocket::Gui
{

class SelectorRowSorter;

/// What the expression builder's two selectors share (OpenRocket's OperatorSelector and
/// VariableSelector, swing gui/customexpression/, two copies of one dialog): a table of what can
/// be inserted into the expression, sorted by a click on a header (SelectorRowSorter), above the
/// buttons "Cancel" (dlg.but.cancel, "cancelButton") and "Insert ..." ("insertButton", its text
/// the subclass's), at the right. The subclasses (OperatorSelector, VariableSelector) give the
/// title, the Insert button's text, the table's model and the column whose text a row inserts.
///
/// The table ("table"): single selection of whole rows, not editable, its columns at Java's
/// shares of its first width (the width of JTable's preferred viewport, 450 by 400 pixels, which
/// its scroll pane asks for), the last one taking the rest. Insert is enabled while exactly one
/// row is selected (Java's selection listener). A double click on a row, the Enter key in the
/// table (Java: its WHEN_ANCESTOR_OF_FOCUSED_COMPONENT binding) and Insert insert the selected
/// row (insertSelectedRow(), Java's selectOperator() and selectVariable()): its text is kept
/// (insertedText()) and the dialog closes accepted, for the builder to paste it
/// (ExpressionBuilderDialog::pasteIntoExpression()). Cancel closes it rejected. Typing a letter
/// in the table selects nothing (Qt's keyboard search is off), as in Java's table, whose cells
/// are not editable.
///
/// Fixed OpenRocket bug 155: the Enter key, a double click or Insert without a selected row
/// inserts nothing and leaves the dialog open. Java reads the view row -1 (getSelectedRow()) and
/// throws (probe expression-builder: "IndexOutOfBoundsException Invalid index"), which the
/// internal error dialog shows; Enter meets it as soon as the dialog opens, as no row is selected
/// then.
///
/// Deviations from OpenRocket:
/// - Escape closes the dialog as Cancel does (QDialog's); Java's selectors have no key for it.
/// - The columns start at Java's shares of the table's width, and a change of the table's width
///   goes to the last column (QHeaderView's stretchLastSection); Java's JTable shares it among
///   all of them (the Operator Selector's AUTO_RESIZE_SUBSEQUENT_COLUMNS, the Variable
///   Selector's AUTO_RESIZE_ALL_COLUMNS).
/// - A double click inserts only on a row (Qt reports none elsewhere); Java's inserts the
///   selected row wherever the table is double-clicked.
/// - Modal to the builder (Qt::WindowModal; Java: DOCUMENT_MODAL, owned by the builder's owner,
///   which blocks the builder all the same).
/// - The columns cannot be dragged to other places (QHeaderView's sections are not movable).
///   Java's JTableHeader lets them be (reorderingAllowed), and its selectors then insert the text
///   of whatever column stands in the operator's or the symbol's place (selectOperator() and
///   selectVariable() read the view's column 0 or 1, OperatorSelector.java:161-166,
///   VariableSelector.java:143-148): a description, a name or a unit. QtRocket keeps the columns
///   fixed instead of porting that insertion, so a row always inserts its operator or symbol
///   (insertedColumn()).
class ExpressionSelectorDialog : public QDialog
{
    Q_OBJECT

public:
    /// JTable's preferred viewport size (JTable.getPreferredScrollableViewportSize()), the size
    /// the table asks for: 450 by 400 pixels.
    static constexpr int kViewportWidth  = 450;
    static constexpr int kViewportHeight = 400;

    /// The buttons' widths: at least 100 pixels, at most 200 (Java: "width :100:200").
    static constexpr int kButtonWidth        = 100;
    static constexpr int kButtonMaximumWidth = 200;

    ~ExpressionSelectorDialog() override;
    ExpressionSelectorDialog(const ExpressionSelectorDialog&)            = delete;
    ExpressionSelectorDialog& operator=(const ExpressionSelectorDialog&) = delete;
    ExpressionSelectorDialog(ExpressionSelectorDialog&&)                 = delete;
    ExpressionSelectorDialog& operator=(ExpressionSelectorDialog&&)      = delete;

    [[nodiscard]] QTableView&        table() const noexcept { return *m_table; }
    [[nodiscard]] SelectorRowSorter& rowSorter() const noexcept { return *m_rowSorter; }
    [[nodiscard]] QPushButton&       cancelButton() const noexcept { return *m_cancelButton; }
    [[nodiscard]] QPushButton&       insertButton() const noexcept { return *m_insertButton; }

    /// The model column whose text a row inserts.
    [[nodiscard]] int insertedColumn() const noexcept { return m_insertedColumn; }

    /// The text of the selected row in the inserted column, nullopt without exactly one selected
    /// row.
    [[nodiscard]] std::optional<QString> selectedText() const;

    /// Java's selectOperator() and selectVariable(): keeps the selected row's text
    /// (insertedText()) and closes the dialog accepted. Without a selected row it does nothing
    /// (OpenRocket bug 155, see the class comment). Returns whether a row was inserted.
    bool insertSelectedRow();

    /// The text insertSelectedRow() inserted, nullopt until it did.
    [[nodiscard]] const std::optional<QString>& insertedText() const noexcept
    {
        return m_insertedText;
    }

protected:
    /// A selector without its table's model (setTableModel() gives it), with @p parent.
    explicit ExpressionSelectorDialog(QWidget* parent);

    /// Shows the rows of @p model (a child of this dialog) in the table, sorted by a
    /// SelectorRowSorter, a row inserting its text in the column @p insertedColumn; the columns
    /// but the last start at @p columnShares of kViewportWidth (Java's setPreferredWidth()
    /// shares). Called once, by the subclass's constructor.
    /// @throws BugError when the table already has a model, or for a column outside @p model
    void setTableModel(QAbstractItemModel& model, int insertedColumn,
                       std::span<const double> columnShares);

    /// Shows a @p Selector made of @p args and @p parent modal (ModalDialog: it may go with its
    /// parent while it is open) and returns when it closes: the text inserted, nullopt when it
    /// was cancelled, closed or destroyed.
    template <std::derived_from<ExpressionSelectorDialog> Selector, class... Args>
    [[nodiscard]] static std::optional<QString> chooseWith(QWidget* parent, Args&&... args)
    {
        ModalDialog<Selector> dialog(parent, std::forward<Args>(args)...);
        const int             result   = dialog.exec();
        const Selector* const answered = dialog.get();
        if (result != QDialog::Accepted || answered == nullptr)
        {
            return std::nullopt;
        }
        return answered->insertedText();
    }

private:
    /// Enables Insert while exactly one row is selected.
    void updateInsertButton();

    QTableView*            m_table{nullptr};
    SelectorRowSorter*     m_rowSorter{nullptr};
    QPushButton*           m_cancelButton{nullptr};
    QPushButton*           m_insertButton{nullptr};
    int                    m_insertedColumn{0};
    std::optional<QString> m_insertedText;
};

}  // namespace QtRocket::Gui
