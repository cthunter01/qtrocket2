#pragma once

#include <optional>
#include <vector>

#include <QDialog>
#include <QObject>
#include <QString>

#include "QtRocket/gui/util/Icons.h"
#include "QtRocket/simulation/customexpression/CustomExpression.h"

class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

namespace QtRocket
{
class FlightDataType;
class OpenRocketDocument;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// The Expression Builder (OpenRocket's ExpressionBuilderDialog, swing gui/customexpression/):
/// the dialog that makes a new custom expression of a document or edits one, "Expression Builder"
/// (ExpressionBuilderDialog.title), modal to its window (Java: DOCUMENT_MODAL).
///
/// Its rows, in Java's grid of three columns: "Name" (customExpression.Name, "nameLabel") with the
/// name's field ("nameField", 20 columns wide) and its LED ("nameCheck", tool tip
/// ExpressionBuilderDialog.led.ttip.Name); "Symbol" ("symbolLabel") with, in the second column,
/// the symbol's field ("symbolField", 5 columns), "Units" ("unitLabel") and the unit's field
/// ("unitField", 5 columns), and the LED of both ("unitCheck", tool tip
/// ExpressionBuilderDialog.led.ttip.Symbol); "Expression" ("expressionLabel") with the
/// expression's field ("expressionField", 20 columns) and its LED ("expressionCheck", tool tip
/// ExpressionBuilderDialog.led.ttip.Expression); the buttons "Insert Operator"
/// ("insertOperatorButton") and "Insert Variable" ("insertVariableButton") at the right of the
/// first two columns; "Cancel" ("cancelButton") at the right of the first two columns and "OK"
/// ("okButton") in the third, each at most 100 pixels wide. A LED is Icons::ledPixmap(): green
/// while its check passes, red while it fails (Java's updateOK()): the Name LED shows
/// CustomExpression::checkName(), the Symbol LED checkUnit() and checkSymbol(), the Expression
/// LED checkExpression(); OK is enabled while all four pass (checkAll()).
///
/// The dialog edits a copy of the expression (expression()): a new one, of four empty texts, or
/// a copy of one of the document's expressions. The checks compare it with the document's
/// flight data types as they are when the dialog is made: all of them for a new expression, the
/// others for an edited copy (CustomExpression::otherTypes(): the edited expression's own type
/// left out, as Java's checks of the document's own object leave it out). Every change of a
/// field's text, the user's or pasteIntoExpression()'s, goes into the copy at once and updates
/// the LEDs and OK.
///
/// OK closes the dialog accepted, with the copy as the result (Java: addToDocument()): the
/// caller (the custom expressions dialog) appends a new expression or puts an edited one in the
/// place of its original, through the document's entry points
/// (OpenRocketDocument::importCustomExpressions(), setCustomExpressions()). Cancel, the window's
/// close button and Escape close it rejected: nothing of the edit is kept. The document is only
/// read, never changed.
///
/// Insert Operator and Insert Variable open the Operator Selector and the Variable Selector
/// (OperatorSelector, VariableSelector) over the dialog; the text a selector inserts is pasted
/// into the expression at its cursor (pasteIntoExpression()).
///
/// The Enter key in a field moves the focus to the next field or button (Java:
/// transferFocus()); no button is the default one, so Enter never accepts the dialog.
///
/// OpenRocket bugs fixed by editing a copy:
/// - 148: an operator or a variable inserted and then OK is kept. Java's pasteIntoExpression()
///   changes only the field, and only the field's key release puts the field's text into the
///   expression, so OK saves the expression as it was before the insertion (probe
///   expression-builder and the scout's: the field "h * ", the saved expression "h"), and OK
///   stays enabled for that expression even when the field's text fails the checks.
/// - 149: the window's close button keeps no edit of an existing expression, also none the
///   checks refuse. Java's dialog edits the document's own expression (its name, symbol and unit
///   at each focus loss, its expression at each key) and hides itself on the close button
///   (HIDE_ON_CLOSE) without restoring it, so an emptied name or an expression "h)(" stays in the
///   document and fails its runs.
/// - 150, its GUI path (the core part is CustomExpression's): Cancel after an edit of an
///   expression with an index or a range leaves the expression working. Java's Cancel restores
///   the fields from a shallow clone, which shares the list of sub-expressions that the edit's
///   setExpression() cleared, so the restored expression evaluates NaN until the design is
///   opened again.
///
/// Deviations from OpenRocket:
/// - The LEDs and OK follow every edit of every field; Java takes the name, the symbol and the
///   unit when their field loses the focus (or Enter moves it), and the expression at each key
///   release.
/// - Escape closes the dialog as Cancel does; Java's builder has no key for it.
/// - Modal to its window (Qt::WindowModal), placed by Qt over its parent (Java:
///   setLocationByPlatform()).
class ExpressionBuilderDialog final : public QDialog
{
    Q_OBJECT

public:
    /// The width of a field, in the widths of the letter 'm' (JTextField's columns): the name's
    /// and the expression's, the symbol's and the unit's.
    static constexpr int kWideFieldColumns   = 20;
    static constexpr int kNarrowFieldColumns = 5;

    /// The widest Cancel and OK get (Java: "width :50:100").
    static constexpr int kButtonMaximumWidth = 100;

    /// A builder of a new expression of @p document (Java: ExpressionBuilderDialog(parent, doc)),
    /// which must outlive it (or take it with it, as a window does).
    ExpressionBuilderDialog(const OpenRocketDocument& document, QWidget* parent);

    /// A builder of an edited copy of @p edited, one of @p document's expressions (Java:
    /// ExpressionBuilderDialog(parent, doc, previousExpression)); @p document must outlive it (or
    /// take it with it).
    ExpressionBuilderDialog(const OpenRocketDocument& document, const CustomExpression& edited,
                            QWidget* parent);

    ~ExpressionBuilderDialog() override;
    ExpressionBuilderDialog(const ExpressionBuilderDialog&)            = delete;
    ExpressionBuilderDialog& operator=(const ExpressionBuilderDialog&) = delete;
    ExpressionBuilderDialog(ExpressionBuilderDialog&&)                 = delete;
    ExpressionBuilderDialog& operator=(ExpressionBuilderDialog&&)      = delete;

    /// Shows a builder of a new expression of @p document over @p parent (ModalDialog: it may go
    /// with its parent while it is open) and returns when it closes: the expression OK accepted,
    /// nullopt for Cancel, the close button, Escape or a dialog destroyed.
    [[nodiscard]] static std::optional<CustomExpression> createExpression(
        QWidget* parent, const OpenRocketDocument& document);

    /// Shows a builder of an edited copy of @p edited, one of @p document's expressions, over
    /// @p parent and returns when it closes: the edited expression OK accepted (to put in the
    /// place of @p edited), nullopt for Cancel, the close button, Escape or a dialog destroyed.
    [[nodiscard]] static std::optional<CustomExpression> editExpression(
        QWidget* parent, const OpenRocketDocument& document, const CustomExpression& edited);

    /// The expression as the fields give it now (the copy the dialog edits).
    [[nodiscard]] const CustomExpression& expression() const noexcept { return m_expression; }

    /// Whether the dialog edits a copy of one of the document's expressions (else a new one).
    [[nodiscard]] bool isEditing() const noexcept { return m_editing; }

    /// The flight data types the checks compare the expression with (see the class comment).
    [[nodiscard]] const std::vector<const FlightDataType*>& checkedTypes() const noexcept
    {
        return m_checkedTypes;
    }

    /// Java's pasteIntoExpression(@p text): the expression field's text becomes the text before
    /// its cursor, a space, @p text, a space and the text after the cursor; the field gets the
    /// focus, and its cursor goes after the first '(' of @p text, else after the space that
    /// follows @p text. The expression, the LEDs and OK follow (OpenRocket bug 148). Positions
    /// count UTF-16 chars, as Java's do.
    void pasteIntoExpression(const QString& text);

    /// The state of a LED: green while its check passes (see the class comment).
    [[nodiscard]] Icons::Led nameLed() const noexcept { return m_nameLed; }
    [[nodiscard]] Icons::Led unitLed() const noexcept { return m_unitLed; }
    [[nodiscard]] Icons::Led expressionLed() const noexcept { return m_expressionLed; }

    [[nodiscard]] QLabel&      nameLabel() const noexcept { return *m_nameLabel; }
    [[nodiscard]] QLineEdit&   nameField() const noexcept { return *m_nameField; }
    [[nodiscard]] QLabel&      nameCheck() const noexcept { return *m_nameCheck; }
    [[nodiscard]] QLabel&      symbolLabel() const noexcept { return *m_symbolLabel; }
    [[nodiscard]] QLineEdit&   symbolField() const noexcept { return *m_symbolField; }
    [[nodiscard]] QLabel&      unitLabel() const noexcept { return *m_unitLabel; }
    [[nodiscard]] QLineEdit&   unitField() const noexcept { return *m_unitField; }
    [[nodiscard]] QLabel&      unitCheck() const noexcept { return *m_unitCheck; }
    [[nodiscard]] QLabel&      expressionLabel() const noexcept { return *m_expressionLabel; }
    [[nodiscard]] QLineEdit&   expressionField() const noexcept { return *m_expressionField; }
    [[nodiscard]] QLabel&      expressionCheck() const noexcept { return *m_expressionCheck; }
    [[nodiscard]] QPushButton& insertOperatorButton() const noexcept
    {
        return *m_insertOperatorButton;
    }
    [[nodiscard]] QPushButton& insertVariableButton() const noexcept
    {
        return *m_insertVariableButton;
    }
    [[nodiscard]] QPushButton& cancelButton() const noexcept { return *m_cancelButton; }
    [[nodiscard]] QPushButton& okButton() const noexcept { return *m_okButton; }

private:
    /// The shared part of the constructors: the widgets, their texts from m_expression, the
    /// connections, and the LEDs.
    void build();
    /// Makes the rows of the three fields in @p grid, the dialog's layout.
    void buildFields(QGridLayout& grid);
    /// Makes the insert buttons and Cancel and OK in @p grid.
    void buildButtons(QGridLayout& grid);
    /// Takes the four fields' texts into the copy (every edit of a field), then updateOK().
    void takeFields();
    /// Java's updateOK(): the LEDs and OK after the checks of the copy.
    void updateOK();
    /// Shows the green LED on @p label when @p valid, else the red one, and keeps it in @p state.
    static void showLed(QLabel& label, Icons::Led& state, bool valid);
    /// Insert Operator and Insert Variable: the selector over this dialog, and its text pasted.
    void insertOperator();
    void insertVariable();

    const OpenRocketDocument* m_document;
    CustomExpression          m_expression;
    bool                      m_editing;
    /// Declared before the widgets, which the constructors make after it.
    std::vector<const FlightDataType*> m_checkedTypes;
    Icons::Led                         m_nameLed{Icons::Led::RED};
    Icons::Led                         m_unitLed{Icons::Led::RED};
    Icons::Led                         m_expressionLed{Icons::Led::RED};

    QLabel*      m_nameLabel{nullptr};
    QLineEdit*   m_nameField{nullptr};
    QLabel*      m_nameCheck{nullptr};
    QLabel*      m_symbolLabel{nullptr};
    QLineEdit*   m_symbolField{nullptr};
    QLabel*      m_unitLabel{nullptr};
    QLineEdit*   m_unitField{nullptr};
    QLabel*      m_unitCheck{nullptr};
    QLabel*      m_expressionLabel{nullptr};
    QLineEdit*   m_expressionField{nullptr};
    QLabel*      m_expressionCheck{nullptr};
    QPushButton* m_insertOperatorButton{nullptr};
    QPushButton* m_insertVariableButton{nullptr};
    QPushButton* m_cancelButton{nullptr};
    QPushButton* m_okButton{nullptr};
};

}  // namespace QtRocket::Gui
