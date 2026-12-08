#pragma once

#include <optional>
#include <string_view>

#include <QAbstractSpinBox>
#include <QObject>
#include <QSize>
#include <QString>
#include <QValidator>

class QFocusEvent;
class QKeyEvent;
class QWheelEvent;
class QWidget;

namespace QtRocket::Gui
{

/// The spin box of a plain number (OpenRocket: a JSpinner over a SpinnerNumberModel of Doubles,
/// with the editor Swing gives it, JSpinner.NumberEditor): the Graphics page's "3D drag
/// sensitivity". It holds its value itself, as Java's model does, exactly (the arrows' sums are
/// kept as they are: 1.0 stepped up twice by 0.1 is 1.2000000000000002, which shows "1.2"):
/// - Its text is the value as the NumberEditor's DecimalFormat "#,##0.###" of Locale.US writes
///   it (valueText(): at most three decimals, rounded half to even, no trailing zeros, the
///   thousands grouped by commas): 1.0 shows "1", 0.05000000074505806 "0.05".
/// - The arrows, the Up and Down keys, PageUp and PageDown (ten steps) and the wheel step by the
///   model's rule (SpinnerNumberModel.getNextValue(), getPreviousValue(): the value plus or minus
///   the step in double, nothing when that passes either bound, nextValue(), previousValue()): at
///   4.95 with a maximum of 5 and a step of 0.1 the up arrow does nothing (Qt's spin boxes would
///   stop at 5). An arrow is disabled where its step would pass a bound, not only at the bound
///   (on the Graphics page's model the up arrow at 4.95, the down arrow at 0.1 and at 0.15, whose
///   step gives 0.04999999999999999; Java's arrow is enabled and does nothing).
/// - A typed text is read when it is committed (Enter, the focus leaving with an edit, the arrows
///   before they step, commitEdit()), as the editor's NumberFormatter reads it (parseText()):
///   DecimalFormat's parse of Locale.US, which takes the number the text starts with (an
///   optional '-', digits with or without grouping commas, an optional fraction, an optional
///   exponent "E"), ignores what follows it ("2.5x" is 2.5) and refuses a text that starts with
///   no number ("abc", " 2", "+2"); a number outside the bounds is refused too (the formatter's
///   minimum and maximum). A refused text is put back to the value's (Java's COMMIT_OR_REVERT); a
///   number taken becomes the value (valueChanged() when it differs from it, by Double.equals()),
///   and the text is the value's again.
/// - setValue() sets any number, as SpinnerNumberModel.setValue() does (no bounds check), and
///   emits valueChanged() when it differs (Double.equals(): Java's stateChanged()).
/// Every keystroke is accepted (validate() is always Acceptable, as Java's formatter allows any
/// text while it is edited); the editing rules are SpinBoxEditing's (as UnitSpinBox's).
///
/// Its width is the editor's: as many columns as the longer of the bounds' texts (Java's
/// NumberEditor sets its field's columns so), a column the width of 'm' (JTextField's
/// columnWidth), with the arrows.
///
/// Deviations from OpenRocket (besides the arrows' enabled state above):
/// - Enter keeps the focus and selects all; PageUp and PageDown step ten times; the wheel steps a
///   focused spin box (SpinBoxEditing).
/// - Java's DecimalFormat also reads its symbols for an infinity (U+221E) and NaN ("NaN"); both
///   are outside any bounds (refused) there as here, where they are no number. It reads the digits
///   of every script (Character.digit()); QtRocket reads ASCII digits only.
class NumberSpinBox : public QAbstractSpinBox
{
    Q_OBJECT

public:
    /// Java's new SpinnerNumberModel(value, minimum, maximum, stepSize) of Doubles in its editor.
    /// @throws BugError unless @p minimum <= @p value <= @p maximum (Java:
    ///         IllegalArgumentException "(minimum <= value <= maximum) is false"), the bounds are
    ///         finite and @p stepSize is finite and positive (QtRocket's: Java takes any step)
    NumberSpinBox(double value, double minimum, double maximum, double stepSize, QWidget* parent);
    ~NumberSpinBox() override;
    NumberSpinBox(const NumberSpinBox&)            = delete;
    NumberSpinBox& operator=(const NumberSpinBox&) = delete;
    NumberSpinBox(NumberSpinBox&&)                 = delete;
    NumberSpinBox& operator=(NumberSpinBox&&)      = delete;

    /// The model's value (getValue()).
    [[nodiscard]] double value() const noexcept { return m_value; }
    /// setValue(value): see the class comment; the text shows it.
    void setValue(double value);
    /// The model's bounds and step (getMinimum(), getMaximum(), getStepSize()).
    [[nodiscard]] double minimum() const noexcept { return m_minimum; }
    [[nodiscard]] double maximum() const noexcept { return m_maximum; }
    [[nodiscard]] double stepSize() const noexcept { return m_stepSize; }
    /// getNextValue(): the value plus the step, nullopt above the maximum or below the minimum
    /// (a value set below it).
    [[nodiscard]] std::optional<double> nextValue() const noexcept;
    /// getPreviousValue(): the value minus the step, nullopt below the minimum or above the
    /// maximum (a value set above it).
    [[nodiscard]] std::optional<double> previousValue() const noexcept;

    /// The text of @p value in the editor: DecimalFormat "#,##0.###" of Locale.US.
    [[nodiscard]] static QString valueText(double value);
    /// The number @p text gives to the editor's formatter (its DecimalFormat's parse of the
    /// number the text starts with, see the class comment), bounds aside; nullopt when the text
    /// starts with no number.
    [[nodiscard]] static std::optional<double> parseText(std::string_view text);

    /// Commits the text when it has been edited since the value's text was shown: true when it
    /// was taken (a number within the bounds, the value then, whether it changed or not), false
    /// when nothing was edited or the text was refused; the value's text is shown again either
    /// way.
    bool commitEdit();

    /// Commits an edited text, then steps @p steps times up (positive) or down, stopping where
    /// the next step passes a bound.
    void stepBy(int steps) override;

    /// Acceptable, whatever the text: it is read when it is committed.
    QValidator::State validate(QString& input, int& pos) const override;

    /// The editor's width (see the class comment).
    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    /// The value changed (Java's ChangeEvent of the model): by setValue(), a step or a commit.
    void valueChanged(double value);

protected:
    [[nodiscard]] StepEnabled stepEnabled() const override;
    void                      keyPressEvent(QKeyEvent* event) override;
    void                      focusInEvent(QFocusEvent* event) override;
    void                      focusOutEvent(QFocusEvent* event) override;
    void                      wheelEvent(QWheelEvent* event) override;

private:
    /// Shows the value's text (not modified).
    void refresh();
    /// SpinnerNumberModel.incrValue(@p direction): the value plus the step times @p direction (1
    /// or -1), nullopt outside the bounds.
    [[nodiscard]] std::optional<double> incrementedValue(double direction) const noexcept;

    double m_value;
    double m_minimum;
    double m_maximum;
    double m_stepSize;
    /// Set while refresh() shows the value's text: a focus loss it causes commits nothing.
    bool m_refreshing{false};
};

}  // namespace QtRocket::Gui
