#include "QtRocket/gui/widgets/NumberSpinBox.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <QAbstractSpinBox>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLatin1Char>
#include <QLineEdit>
#include <QPointer>
#include <QScopedValueRollback>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyleOptionSpinBox>
#include <QValidator>
#include <QWheelEvent>
#include <QWidget>

#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/SpinBoxEditing.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/DecimalFormat.h"
#include "QtRocket/util/MathUtil.h"
#include "QtRocket/util/Strings.h"

namespace QtRocket::Gui
{

namespace
{

/// The digits of a grouping (Java's "#,##0.###": groups of three).
constexpr std::size_t kGroupingSize = 3;
/// The pixels QAbstractSpinBox adds to its texts' width for the cursor.
constexpr int kCursorWidth = 2;
/// The most exponent digits DecimalFormat's parse takes (a long: DigitList.fitsIntoLong()).
constexpr std::size_t kMaximumExponentDigits = 18;

/// Java's SpinnerNumberModel constructor's check, and QtRocket's of the bounds and the step.
void checkModel(double value, double minimum, double maximum, double stepSize)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum))
    {
        bug("A number spin box's bounds must be finite");
    }
    if (!std::isfinite(stepSize) || stepSize <= 0.0)
    {
        bug("A spinner step size must be finite and positive");
    }
    // minimum.compareTo(value) <= 0 && maximum.compareTo(value) >= 0 (a NaN value fails).
    if (MathUtil::javaDoubleCompare(minimum, value) > 0 ||
        MathUtil::javaDoubleCompare(maximum, value) < 0 || std::isnan(value))
    {
        bug("(minimum <= value <= maximum) is false");
    }
}

/// Whether @p c is an ASCII digit.
[[nodiscard]] bool isDigit(char c) noexcept
{
    return c >= '0' && c <= '9';
}

/// @p text with the digits before its decimal point grouped by commas in threes.
[[nodiscard]] std::string grouped(std::string text)
{
    const std::size_t first = text.find_first_of("0123456789");
    if (first == std::string::npos)
    {
        return text;  // an infinity or NaN
    }
    std::size_t end = first;
    while (end < text.size() && isDigit(text[end]))
    {
        ++end;
    }
    for (std::size_t at = end; at > first + kGroupingSize; at -= kGroupingSize)
    {
        text.insert(at - kGroupingSize, 1, ',');
    }
    return text;
}

/// What DecimalFormat's subparse reads of an exponent after its "E": the text of the exponent
/// ("-12") and the position after it.
struct ParsedExponent
{
    std::string text;
    std::size_t end;
};

/// DecimalFormat's subparse of an exponent's digits from @p at (after "E"): an optional '-' and
/// at least one digit, the value fitting a long (DigitList.fitsIntoLong(): here at most
/// kMaximumExponentDigits digits after the leading zeros); nullopt otherwise, when the parse
/// takes no exponent.
[[nodiscard]] std::optional<ParsedExponent> parseExponent(std::string_view text, std::size_t at)
{
    ParsedExponent exponent{.text = {}, .end = at};
    if (exponent.end < text.size() && text[exponent.end] == '-')
    {
        exponent.text.push_back('-');
        ++exponent.end;
    }
    std::size_t digits      = 0;
    std::size_t significant = 0;
    while (exponent.end < text.size() && isDigit(text[exponent.end]))
    {
        if (significant > 0 || text[exponent.end] != '0')
        {
            ++significant;
        }
        exponent.text.push_back(text[exponent.end]);
        ++exponent.end;
        ++digits;
    }
    if (digits == 0 || significant > kMaximumExponentDigits)
    {
        return std::nullopt;
    }
    return exponent;
}

}  // namespace

NumberSpinBox::NumberSpinBox(double value, double minimum, double maximum, double stepSize,
                             QWidget* parent)
  : QAbstractSpinBox(parent),
    m_value(value),
    m_minimum(minimum),
    m_maximum(maximum),
    m_stepSize(stepSize)
{
    checkModel(value, minimum, maximum, stepSize);
    SpinBoxEditing::setUp(*this);
    refresh();
}

NumberSpinBox::~NumberSpinBox() = default;

void NumberSpinBox::setValue(double value)
{
    // SpinnerNumberModel.setValue(): a change event only for another value (Double.equals()).
    const bool changed = MathUtil::javaDoubleCompare(value, m_value) != 0;
    m_value            = value;
    refresh();
    if (changed)
    {
        Q_EMIT valueChanged(value);
    }
}

std::optional<double> NumberSpinBox::incrementedValue(double direction) const noexcept
{
    // SpinnerNumberModel.incrValue(dir): value + (stepSize * (double) dir), null above the
    // maximum (maximum.compareTo(newValue) < 0) or below the minimum (minimum.compareTo(newValue)
    // > 0), whichever the direction (a value set outside the bounds has no step back into them).
    const double incremented = m_value + (m_stepSize * direction);
    if (MathUtil::javaDoubleCompare(m_maximum, incremented) < 0 ||
        MathUtil::javaDoubleCompare(m_minimum, incremented) > 0)
    {
        return std::nullopt;
    }
    return incremented;
}

std::optional<double> NumberSpinBox::nextValue() const noexcept
{
    return incrementedValue(1.0);
}

std::optional<double> NumberSpinBox::previousValue() const noexcept
{
    return incrementedValue(-1.0);
}

QString NumberSpinBox::valueText(double value)
{
    // JSpinner.NumberEditor's default pattern of Locale.US, "#,##0.###", through Swing's
    // NumberFormatter, which formats a Double as an Object: Java's general path, FloatingDecimal's
    // digits (5e-4 is "0"). The core's DecimalFormat("#,##0.###") takes the exact path of
    // DecimalFormat.format(double) (5e-4 is "0.001": DecimalFormat.h), so the digits come from
    // "0.###", which never takes it, and the grouping is added here.
    static const DecimalFormat kFormat("0.###");
    return QtStrings::fromUtf8(grouped(kFormat.format(value)));
}

std::optional<double> NumberSpinBox::parseText(std::string_view text)
{
    // DecimalFormat.parse() of Locale.US's "#,##0.###" (subparse(), subparseNumber()): the
    // negative prefix "-", then digits, grouping commas (ignored) before the decimal point, one
    // decimal point, and an exponent "E" when its digits follow (Java then truncates it to an
    // int, which only an absurd exponent meets); the parse stops at anything else. No digit at
    // all: nothing.
    std::size_t at       = 0;
    const bool  negative = !text.empty() && text.front() == '-';
    if (negative)
    {
        ++at;
    }
    std::string number = negative ? "-" : "";
    bool        digits = false;
    bool        point  = false;
    for (; at < text.size(); ++at)
    {
        const char c = text[at];
        if (isDigit(c))
        {
            number.push_back(c);
            digits = true;
        }
        else if (c == '.' && !point)
        {
            number.push_back('.');
            point = true;
        }
        else if (c != ',' || point)
        {
            // Not a grouping comma before the point (which the parse ignores: its position goes
            // back before one that no digit follows, which leaves the number as it is).
            if (c == 'E')
            {
                if (const std::optional<ParsedExponent> exponent = parseExponent(text, at + 1))
                {
                    number += 'E' + exponent->text;
                }
            }
            break;
        }
    }
    if (!digits)
    {
        return std::nullopt;
    }
    // DigitList.getDouble(): Double.parseDouble() of the digits read (".5", "5." and "5.E3" are
    // numbers to it).
    return Strings::javaParseDouble(number);
}

bool NumberSpinBox::commitEdit()
{
    if (m_refreshing || !lineEdit()->isModified())
    {
        return false;
    }
    // The formatter's stringToValue(): a number within the bounds, else a ParseException, and the
    // focus loss's COMMIT_OR_REVERT puts the value's text back.
    const std::optional<double> number = parseText(QtStrings::toUtf8(lineEdit()->text()));
    const bool taken = number.has_value() && MathUtil::javaDoubleCompare(m_minimum, *number) <= 0 &&
                       MathUtil::javaDoubleCompare(m_maximum, *number) >= 0;
    if (!taken)
    {
        refresh();
        return false;
    }
    setValue(*number);
    return true;
}

void NumberSpinBox::stepBy(int steps)
{
    // BasicSpinnerUI's arrows: the edit committed first, then the model's next or previous value
    // as long as there is one.
    const QPointer<QAbstractSpinBox> self(this);
    static_cast<void>(commitEdit());
    // A step's listeners may delete the spin box: repeatSteps() stops then.
    SpinBoxEditing::repeatSteps(self, steps, [this](bool up) {
        const std::optional<double> next = up ? nextValue() : previousValue();
        if (!next.has_value())
        {
            return false;
        }
        setValue(*next);
        return true;
    });
    if (self.isNull())
    {
        return;
    }
    refresh();
    if (style()->styleHint(QStyle::SH_SpinBox_SelectOnStep, nullptr, this) != 0)
    {
        selectAll();
    }
}

QValidator::State NumberSpinBox::validate(QString& /*input*/, int& /*pos*/) const
{
    // Every keystroke is accepted (Java's formatter allows invalid text while it is edited); the
    // text is read when it is committed.
    return QValidator::Acceptable;
}

QSize NumberSpinBox::sizeHint() const
{
    // JSpinner.NumberEditor: as many columns as the longer of the bounds' texts, each the width
    // of 'm' (JTextField.getColumnWidth()), and 2 pixels for the cursor as QAbstractSpinBox has.
    ensurePolished();
    const QFontMetrics metrics = fontMetrics();
    const auto         columns = std::max(valueText(m_minimum).size(), valueText(m_maximum).size());
    const int   textWidth = metrics.horizontalAdvance(QLatin1Char('m')) * static_cast<int>(columns);
    const QSize contents(textWidth + kCursorWidth, lineEdit()->sizeHint().height());
    QStyleOptionSpinBox option;
    initStyleOption(&option);
    return style()->sizeFromContents(QStyle::CT_SpinBox, &option, contents, this);
}

QSize NumberSpinBox::minimumSizeHint() const
{
    return sizeHint();
}

QAbstractSpinBox::StepEnabled NumberSpinBox::stepEnabled() const
{
    if (isReadOnly())
    {
        return StepNone;
    }
    if (lineEdit()->isModified())
    {
        // The arrows commit the edit first, which may move the value off a bound.
        return StepUpEnabled | StepDownEnabled;
    }
    StepEnabled enabled = StepNone;
    if (nextValue().has_value())
    {
        enabled |= StepUpEnabled;
    }
    if (previousValue().has_value())
    {
        enabled |= StepDownEnabled;
    }
    return enabled;
}

void NumberSpinBox::keyPressEvent(QKeyEvent* event)
{
    switch (SpinBoxEditing::keyAction(*event, lineEdit()->isModified()))
    {
        case SpinBoxEditing::KeyAction::COMMIT:
        {
            event->accept();
            const QPointer<NumberSpinBox> self(this);
            static_cast<void>(commitEdit());
            if (!self.isNull())
            {
                selectAll();
                Q_EMIT editingFinished();
            }
            return;
        }
        case SpinBoxEditing::KeyAction::REVERT:
            event->accept();
            refresh();
            return;
        case SpinBoxEditing::KeyAction::PASS_ON:
            event->ignore();
            return;
        case SpinBoxEditing::KeyAction::EDIT:
            break;
    }
    QAbstractSpinBox::keyPressEvent(event);
}

void NumberSpinBox::focusInEvent(QFocusEvent* event)
{
    QAbstractSpinBox::focusInEvent(event);
    SpinBoxEditing::selectAllOnFocus(*this, *event);
}

void NumberSpinBox::focusOutEvent(QFocusEvent* event)
{
    const QPointer<NumberSpinBox> self(this);
    static_cast<void>(commitEdit());
    if (!self.isNull())
    {
        QAbstractSpinBox::focusOutEvent(event);
    }
}

void NumberSpinBox::wheelEvent(QWheelEvent* event)
{
    if (!SpinBoxEditing::takesWheel(*this))
    {
        event->ignore();  // on to the widgets around it: a scroll area scrolls
        return;
    }
    QAbstractSpinBox::wheelEvent(event);
}

void NumberSpinBox::refresh()
{
    const QScopedValueRollback<bool> refreshing(m_refreshing, true);
    // setText() clears isModified().
    lineEdit()->setText(valueText(m_value));
    update();  // the arrows follow stepEnabled()
}

}  // namespace QtRocket::Gui
