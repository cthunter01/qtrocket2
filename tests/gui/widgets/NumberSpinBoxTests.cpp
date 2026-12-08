// The spin box of a plain number (Java: a JSpinner over a SpinnerNumberModel of Doubles with its
// NumberEditor, the Graphics page's "3D drag sensitivity"): the model's rules (its constructor's
// check, getNextValue() and getPreviousValue(), setValue()'s change events), the editor's text
// (DecimalFormat "#,##0.###" of Locale.US) and its formatter's parse, and the editing rules of
// UnitSpinBox. OpenRocket's own steps of the drag sensitivity are pinned in
// tests/gui/dialogs/GraphicsPreferencesPanelTests.cpp (kGraphicsPage3DSteps).

#include "QtRocket/gui/widgets/NumberSpinBox.h"

#include <initializer_list>
#include <limits>
#include <optional>
#include <string_view>

#include <QAbstractSpinBox>
#include <QDialog>
#include <QLineEdit>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/SelectionKeyFilter.h"
#include "QtRocket/util/BugError.h"
#include "WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using NumberSpinBoxTest = Test::GuiTest;
using Test::editorOf;
using Test::showActiveWith;
using Test::typeInto;

/// The Graphics page's model: SpinnerNumberModel(value, 0.05, 5.0, 0.1).
constexpr double kMinimum = 0.05;
constexpr double kMaximum = 5.0;
constexpr double kStep    = 0.1;

/// A spin box whose arrows' state can be asked.
class ExposedSpinBox final : public NumberSpinBox
{
public:
    using NumberSpinBox::NumberSpinBox;
    using NumberSpinBox::stepEnabled;
};

/// A shown, active dialog holding a spin box of the Graphics page's model at @p value and a line
/// edit to take the focus.
class Dialog
{
public:
    explicit Dialog(double value)
      : m_spin(makeChild<ExposedSpinBox>(&m_dialog, value, kMinimum, kMaximum, kStep)),
        m_other(makeChild<QLineEdit>(&m_dialog)),
        m_active(showActiveWith(m_dialog, {m_spin, m_other}))
    {
    }

    [[nodiscard]] bool            isActive() const noexcept { return m_active; }
    [[nodiscard]] bool            isOpen() const { return m_dialog.isVisible(); }
    [[nodiscard]] ExposedSpinBox& spin() const noexcept { return *m_spin; }
    [[nodiscard]] QLineEdit&      other() const noexcept { return *m_other; }
    [[nodiscard]] QLineEdit&      editor() const { return *editorOf(*m_spin); }

private:
    QDialog         m_dialog;
    ExposedSpinBox* m_spin{nullptr};
    QLineEdit*      m_other{nullptr};
    bool            m_active{false};
};

/// parseText() of @p text, NaN for nothing (EXPECT_EQ of optionals prints nothing useful).
[[nodiscard]] double parsed(std::string_view text)
{
    return NumberSpinBox::parseText(text).value_or(std::numeric_limits<double>::quiet_NaN());
}

/// Expects parseText() to find no number at the start of each of @p texts.
void expectNoNumber(std::initializer_list<std::string_view> texts)
{
    for (const std::string_view text : texts)
    {
        EXPECT_FALSE(NumberSpinBox::parseText(text).has_value()) << text;
    }
}

/// Expects @p text typed into @p dialog's spin box and Enter to leave its value at 2.5, its text
/// put back.
void expectTypedTextRefused(const Dialog& dialog, const QString& text)
{
    typeInto(dialog.spin(), text);
    QTest::keyClick(&dialog.spin(), Qt::Key_Return);
    EXPECT_EQ(dialog.spin().value(), 2.5) << QtStrings::toUtf8(text);
    EXPECT_EQ(dialog.spin().text(), QStringLiteral("2.5")) << QtStrings::toUtf8(text);
}

TEST_F(NumberSpinBoxTest, ChecksItsModelAsJavasConstructorDoes)
{
    // SpinnerNumberModel's "(minimum <= value <= maximum) is false"; QtRocket also wants finite
    // bounds and a finite, positive step.
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    constexpr double kInf = std::numeric_limits<double>::infinity();
    EXPECT_THROW(static_cast<void>(NumberSpinBox(9.0, kMinimum, kMaximum, kStep, nullptr)),
                 BugError);
    EXPECT_THROW(static_cast<void>(NumberSpinBox(0.01, kMinimum, kMaximum, kStep, nullptr)),
                 BugError);
    EXPECT_THROW(static_cast<void>(NumberSpinBox(kNaN, kMinimum, kMaximum, kStep, nullptr)),
                 BugError);
    EXPECT_THROW(static_cast<void>(NumberSpinBox(1.0, kMinimum, kInf, kStep, nullptr)), BugError);
    EXPECT_THROW(static_cast<void>(NumberSpinBox(1.0, kMinimum, kMaximum, 0.0, nullptr)), BugError);
    EXPECT_THROW(static_cast<void>(NumberSpinBox(1.0, kMinimum, kMaximum, kNaN, nullptr)),
                 BugError);
    const NumberSpinBox atBound(kMaximum, kMinimum, kMaximum, kStep, nullptr);
    EXPECT_EQ(atBound.value(), kMaximum);
    EXPECT_EQ(atBound.minimum(), kMinimum);
    EXPECT_EQ(atBound.maximum(), kMaximum);
    EXPECT_EQ(atBound.stepSize(), kStep);
}

TEST_F(NumberSpinBoxTest, FollowsTheEditingRulesOfOpenRocketsSpinners)
{
    const NumberSpinBox spin(1.0, kMinimum, kMaximum, kStep, nullptr);
    EXPECT_EQ(spin.focusPolicy(), Qt::StrongFocus);
    EXPECT_FALSE(spin.keyboardTracking());
    EXPECT_FALSE(spin.isAccelerated());
    EXPECT_NE(spin.findChild<SelectionKeyFilter*>(), nullptr);
    EXPECT_EQ(spin.text(), QStringLiteral("1"));
}

TEST_F(NumberSpinBoxTest, ShowsItsValueAsJavasNumberEditor)
{
    // DecimalFormat "#,##0.###": at most three decimals, half to even, no trailing zeros,
    // grouped thousands.
    EXPECT_EQ(NumberSpinBox::valueText(1.0), QStringLiteral("1"));
    EXPECT_EQ(NumberSpinBox::valueText(1.2000000000000002), QStringLiteral("1.2"));
    EXPECT_EQ(NumberSpinBox::valueText(0.05000000074505806), QStringLiteral("0.05"));
    EXPECT_EQ(NumberSpinBox::valueText(4.949999809265137), QStringLiteral("4.95"));
    EXPECT_EQ(NumberSpinBox::valueText(0.0004), QStringLiteral("0"));
    EXPECT_EQ(NumberSpinBox::valueText(0.0625), QStringLiteral("0.062"));
    EXPECT_EQ(NumberSpinBox::valueText(1234.5), QStringLiteral("1,234.5"));
    EXPECT_EQ(NumberSpinBox::valueText(-1234567.0), QStringLiteral("-1,234,567"));
    EXPECT_EQ(NumberSpinBox::valueText(123.0), QStringLiteral("123"));
}

TEST_F(NumberSpinBoxTest, ReadsATextAsJavasNumberFormatter)
{
    // DecimalFormat.parse(): the number the text starts with.
    EXPECT_EQ(parsed("2.5"), 2.5);
    EXPECT_EQ(parsed("5"), 5.0);
    EXPECT_EQ(parsed("4.95"), 4.95);
    EXPECT_EQ(parsed("2.5x"), 2.5);
    EXPECT_EQ(parsed("1.2.3"), 1.2);
    EXPECT_EQ(parsed(".5"), 0.5);
    EXPECT_EQ(parsed("5."), 5.0);
    EXPECT_EQ(parsed("-0.5"), -0.5);
    // Grouping commas before the point, ignored; after it the parse stops.
    EXPECT_EQ(parsed("1,234.5"), 1234.5);
    EXPECT_EQ(parsed("1,,2"), 12.0);
    EXPECT_EQ(parsed(",5"), 5.0);
    EXPECT_EQ(parsed("1,.5"), 1.5);
    EXPECT_EQ(parsed("1.5,3"), 1.5);
    // An exponent when its digits follow.
    EXPECT_EQ(parsed("1E2"), 100.0);
    EXPECT_EQ(parsed("25E-1"), 2.5);
    EXPECT_EQ(parsed("1E"), 1.0);
    EXPECT_EQ(parsed("1E+2"), 1.0);
    EXPECT_EQ(parsed("1e2"), 1.0);
    // No number at the start.
    expectNoNumber({"", "abc", " 2", "+2", "-", ".", "-.", "NaN"});
}

TEST_F(NumberSpinBoxTest, StepsAsSpinnerNumberModelDoes)
{
    // getNextValue(), getPreviousValue(): the value plus or minus the step in double, nothing
    // past a bound; the arrows set them.
    ExposedSpinBox   spin(1.0, kMinimum, kMaximum, kStep, nullptr);
    const QSignalSpy changes(&spin, &NumberSpinBox::valueChanged);
    EXPECT_EQ(spin.nextValue(), 1.1);
    spin.stepBy(1);
    spin.stepBy(1);
    EXPECT_EQ(spin.value(), 1.2000000000000002);
    EXPECT_EQ(spin.text(), QStringLiteral("1.2"));
    spin.stepBy(-3);
    EXPECT_EQ(spin.value(), 0.9);
    ASSERT_EQ(changes.count(), 5);
    EXPECT_EQ(changes.at(1).at(0).toDouble(), 1.2000000000000002);

    // At 4.95 the up arrow does nothing (Qt's spin boxes would stop at 5); its arrow is disabled.
    spin.setValue(4.95);
    EXPECT_FALSE(spin.nextValue().has_value());
    EXPECT_EQ(spin.stepEnabled(), QAbstractSpinBox::StepDownEnabled);
    spin.stepBy(1);
    EXPECT_EQ(spin.value(), 4.95);
    spin.setValue(0.05);
    EXPECT_FALSE(spin.previousValue().has_value());
    EXPECT_EQ(spin.stepEnabled(), QAbstractSpinBox::StepUpEnabled);
    spin.stepBy(-1);
    EXPECT_EQ(spin.value(), 0.05);
    EXPECT_EQ(changes.count(), 7);
}

TEST_F(NumberSpinBoxTest, AValueOutsideTheBoundsHasNoStep)
{
    // SpinnerNumberModel.incrValue(dir) refuses a new value above the maximum or below the
    // minimum whichever the direction: from a value set outside the bounds (setValue() checks
    // none) no step leads back into them, and both arrows are disabled.
    ExposedSpinBox   spin(1.0, kMinimum, kMaximum, kStep, nullptr);
    const QSignalSpy changes(&spin, &NumberSpinBox::valueChanged);
    spin.setValue(9.0);
    EXPECT_FALSE(spin.nextValue().has_value());
    EXPECT_FALSE(spin.previousValue().has_value());
    EXPECT_EQ(spin.stepEnabled(), QAbstractSpinBox::StepNone);
    spin.stepBy(-1);
    EXPECT_EQ(spin.value(), 9.0);
    spin.setValue(-1.0);
    EXPECT_FALSE(spin.nextValue().has_value());
    EXPECT_FALSE(spin.previousValue().has_value());
    EXPECT_EQ(spin.stepEnabled(), QAbstractSpinBox::StepNone);
    spin.stepBy(1);
    EXPECT_EQ(spin.value(), -1.0);
    // Just outside a bound, the step that lands inside is taken (5.05 - 0.1: 4.95).
    spin.setValue(5.05);
    EXPECT_FALSE(spin.nextValue().has_value());
    EXPECT_EQ(spin.previousValue(), 5.05 - kStep);
    EXPECT_EQ(changes.count(), 3);
}

TEST_F(NumberSpinBoxTest, SetValueTellsOfAnotherValueOnly)
{
    // SpinnerNumberModel.setValue(): no bounds check, a change event when !value.equals(old).
    NumberSpinBox    spin(1.0, kMinimum, kMaximum, kStep, nullptr);
    const QSignalSpy changes(&spin, &NumberSpinBox::valueChanged);
    spin.setValue(1.0);
    EXPECT_EQ(changes.count(), 0);
    spin.setValue(9.0);
    EXPECT_EQ(spin.value(), 9.0);
    EXPECT_EQ(spin.text(), QStringLiteral("9"));
    EXPECT_EQ(changes.count(), 1);
    NumberSpinBox    zero(0.0, -1.0, 1.0, kStep, nullptr);
    const QSignalSpy zeroChanges(&zero, &NumberSpinBox::valueChanged);
    zero.setValue(-0.0);  // Double.equals(): -0.0 is another value
    EXPECT_EQ(zeroChanges.count(), 1);
}

TEST_F(NumberSpinBoxTest, EnterTakesANumberWithinTheBoundsAndPutsBackAnyOtherText)
{
    const Dialog dialog(1.0);
    ASSERT_TRUE(dialog.isActive());
    const QSignalSpy changes(&dialog.spin(), &NumberSpinBox::valueChanged);
    typeInto(dialog.spin(), QStringLiteral("2.50"));
    QTest::keyClick(&dialog.spin(), Qt::Key_Return);
    EXPECT_EQ(dialog.spin().value(), 2.5);
    EXPECT_EQ(dialog.spin().text(), QStringLiteral("2.5"));
    EXPECT_EQ(changes.count(), 1);
    EXPECT_TRUE(dialog.isOpen());  // Enter is the spin box's
    expectTypedTextRefused(dialog, QStringLiteral("5.1"));
    expectTypedTextRefused(dialog, QStringLiteral("0.01"));
    expectTypedTextRefused(dialog, QStringLiteral("abc"));
    EXPECT_EQ(changes.count(), 1);
    // The value typed again: taken, nothing changes.
    typeInto(dialog.spin(), QStringLiteral("2.5"));
    QTest::keyClick(&dialog.spin(), Qt::Key_Return);
    EXPECT_EQ(changes.count(), 1);
}

TEST_F(NumberSpinBoxTest, TheFocusLeavingCommitsAnEditAndEscapeRevertsIt)
{
    const Dialog dialog(1.0);
    ASSERT_TRUE(dialog.isActive());
    typeInto(dialog.spin(), QStringLiteral("3"));
    dialog.other().setFocus();
    EXPECT_EQ(dialog.spin().value(), 3.0);
    typeInto(dialog.spin(), QStringLiteral("4"));
    QTest::keyClick(&dialog.spin(), Qt::Key_Escape);
    EXPECT_EQ(dialog.spin().text(), QStringLiteral("3"));
    EXPECT_TRUE(dialog.isOpen());
    dialog.other().setFocus();
    EXPECT_EQ(dialog.spin().value(), 3.0);
}

TEST_F(NumberSpinBoxTest, TheArrowsCommitAnEditFirst)
{
    const Dialog dialog(1.0);
    ASSERT_TRUE(dialog.isActive());
    typeInto(dialog.spin(), QStringLiteral("2"));
    QTest::keyClick(&dialog.spin(), Qt::Key_Up);
    EXPECT_EQ(dialog.spin().value(), 2.1);
    QTest::keyClick(&dialog.spin(), Qt::Key_Down);
    EXPECT_EQ(dialog.spin().value(), 2.1 - 0.1);
}

TEST_F(NumberSpinBoxTest, CommitEditTakesOnlyAnEditedText)
{
    // The probe's typeDrag(): the field's text set, then committed.
    NumberSpinBox spin(1.0, kMinimum, kMaximum, kStep, nullptr);
    QLineEdit&    editor = *editorOf(spin);
    editor.setText(QStringLiteral("2.5"));
    EXPECT_FALSE(spin.commitEdit());  // not edited (setText() is no edit)
    EXPECT_EQ(spin.value(), 1.0);
    editor.setText(QStringLiteral("2.5"));
    editor.setModified(true);
    EXPECT_TRUE(spin.commitEdit());
    EXPECT_EQ(spin.value(), 2.5);
    editor.setText(QStringLiteral("5.1"));
    editor.setModified(true);
    EXPECT_FALSE(spin.commitEdit());
    EXPECT_EQ(spin.text(), QStringLiteral("2.5"));
    EXPECT_FALSE(editor.isModified());
}

TEST_F(NumberSpinBoxTest, IsAsWideAsTheLongerOfItsBoundsTexts)
{
    // JSpinner.NumberEditor's columns: the longer of the bounds' texts ("0.05": four).
    const NumberSpinBox narrow(1.0, 0.0, 5.0, kStep, nullptr);
    const NumberSpinBox wide(1.0, kMinimum, kMaximum, kStep, nullptr);
    EXPECT_GT(wide.sizeHint().width(), narrow.sizeHint().width());
    EXPECT_EQ(wide.minimumSizeHint(), wide.sizeHint());
}

}  // namespace

}  // namespace QtRocket::Gui
