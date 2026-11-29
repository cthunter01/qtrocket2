// The dialog "Scale design" (OpenRocket's ScaleDialog, swing gui/dialogs/ScaleDialog.java). The
// texts are messages.properties'; the dialog of every case of the scale-dialog pins (its walk,
// its states after each step, its answer and, for a subset, the scale it leads to) is pinned by
// scale_dialog_golden_tests.cpp.

#include "QtRocket/gui/dialogs/ScaleDialog.h"

#include <cstddef>
#include <format>
#include <limits>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPoint>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/binding/SliderMapping.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/gui/widgets/ValueSlider.h"
#include "QtRocket/util/BugError.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using ScaleDialogTest = Gui::Test::GuiTest;
using ScaleChoice     = UserPrompts::ScaleChoice;
using ScaleRequest    = UserPrompts::ScaleRequest;
using ScaleScope      = UserPrompts::ScaleScope;

/// Edit > Scale... with a body tube that has children selected, in a design with a mass component.
[[nodiscard]] ScaleRequest bodyTubeRequest()
{
    return {.scopes       = {ScaleScope::ROCKET, ScaleScope::SUBSELECTION, ScaleScope::SELECTION},
            .initialScope = ScaleScope::SUBSELECTION,
            .initialSize  = 0.025,
            .scaleMassEnabled = true};
}

/// The texts of the combo box's items.
[[nodiscard]] std::vector<std::string> itemTexts(const QComboBox& combo)
{
    std::vector<std::string> texts;
    texts.reserve(static_cast<std::size_t>(combo.count()));
    for (int index = 0; index < combo.count(); ++index)
    {
        texts.push_back(QtStrings::toUtf8(combo.itemText(index)));
    }
    return texts;
}

/// Chooses @p scope in the "Scale:" combo box as a user does.
void chooseScope(const ScaleDialog& dialog, ScaleScope scope)
{
    QComboBox& combo = dialog.selectionOption();
    const int  index = combo.findText(ScaleDialog::scopeText(scope));
    ASSERT_GE(index, 0);
    combo.setCurrentIndex(index);
    Q_EMIT combo.activated(index);
}

/// The values and the spin boxes' texts, "from to multiplier | from text, to text, multiplier
/// text, slider".
[[nodiscard]] std::string valuesOf(const ScaleDialog& dialog)
{
    return std::format(
        "{} {} {} | {} {} {} {}", dialog.fromField()->value(), dialog.toField()->value(),
        dialog.multiplier()->value(), QtStrings::toUtf8(dialog.fromSpinner().text()),
        QtStrings::toUtf8(dialog.toSpinner().text()),
        QtStrings::toUtf8(dialog.multiplierSpinner().text()), dialog.multiplierSlider().value());
}

/// Types @p text over the text of @p spinBox, as a user does, without pressing Return.
void typeOver(const UnitSpinBox& spinBox, const QString& text)
{
    QLineEdit* const editor = Gui::Test::editorOf(spinBox);
    ASSERT_NE(editor, nullptr);
    editor->selectAll();
    editor->insert(text);
}

TEST_F(ScaleDialogTest, ShowsJavasTitleTextsAndTooltips)
{
    const ScaleDialog dialog(bodyTubeRequest());
    EXPECT_EQ(dialog.objectName(), QStringLiteral("ScaleDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Scale design"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.scopeLabel().text(), QStringLiteral("Scale:"));
    EXPECT_EQ(itemTexts(dialog.selectionOption()),
              (std::vector<std::string>{"Entire rocket", "Selection and all subcomponents",
                                        "Only selected component(s)"}));
    EXPECT_EQ(dialog.selectionOption().objectName(), QStringLiteral("selectionOption"));
    EXPECT_EQ(dialog.scalingLabel().text(), QStringLiteral("Scaling to apply:"));
    EXPECT_EQ(dialog.fromLabel().text(), QStringLiteral("Scale from"));
    EXPECT_EQ(dialog.toLabel().text(), QStringLiteral("to"));
    EXPECT_EQ(dialog.scaleMassValues().text(), QStringLiteral("Update explicit mass values"));
    EXPECT_EQ(dialog.scaleMassValues().objectName(), QStringLiteral("scaleMassValues"));
    EXPECT_EQ(dialog.scaleOffsets().text(), QStringLiteral("Scale component offsets"));
    EXPECT_EQ(dialog.scaleOffsets().objectName(), QStringLiteral("scaleOffsets"));
    EXPECT_EQ(dialog.multiplierUnit().objectName(), QStringLiteral("multiplierUnit"));
    EXPECT_EQ(dialog.scaleButton().text(), QStringLiteral("Scale"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    // GUIUtil.setDisposableDialogOptions(this, scale).
    EXPECT_TRUE(dialog.scaleButton().isDefault());
    EXPECT_FALSE(dialog.cancelButton().isDefault());
    const QString scopeTip =
        QStringLiteral("Select whether to scale the entire design or only the selected component");
    EXPECT_EQ(dialog.scopeLabel().toolTip(), scopeTip);
    EXPECT_EQ(dialog.selectionOption().toolTip(), scopeTip);
    const QString scalingTip = QStringLiteral(
        "Resulting size, values above 100% grow and values below 100% shrink the design.");
    EXPECT_EQ(dialog.multiplierSpinner().toolTip(), scalingTip);
    EXPECT_EQ(dialog.multiplierUnit().toolTip(), scalingTip);
    EXPECT_EQ(dialog.multiplierSlider().toolTip(), scalingTip);
    const QString fromToTip =
        QStringLiteral("Define the scaling based on an original and resulting length.");
    EXPECT_EQ(dialog.fromSpinner().toolTip(), fromToTip);
    EXPECT_EQ(dialog.toUnit().toolTip(), fromToTip);
    EXPECT_EQ(dialog.scaleOffsets().toolTip(),
              QStringLiteral("Also scale offsets between components"));
}

TEST_F(ScaleDialogTest, OpensAsTheRequestSays)
{
    const ScaleDialog dialog(bodyTubeRequest());
    EXPECT_EQ(dialog.selectionOption().currentText(),
              QStringLiteral("Selection and all subcomponents"));
    EXPECT_EQ(dialog.scope(), ScaleScope::SUBSELECTION);
    // 100 %, from and to 2.5 cm, the slider in its middle.
    EXPECT_EQ(valuesOf(dialog), "0.025 0.025 1 | 2.5 2.5 100 500");
    EXPECT_EQ(QtStrings::unitSymbol(dialog.multiplierUnit().getSelectedUnit()),
              QStringLiteral("%"));
    EXPECT_EQ(QtStrings::unitSymbol(dialog.fromUnit().getSelectedUnit()), QStringLiteral("cm"));
    EXPECT_TRUE(dialog.scaleMassValues().isEnabled());
    EXPECT_TRUE(dialog.scaleMassValues().isChecked());
    EXPECT_TRUE(dialog.scaleOffsets().isChecked());
    // The multiplier's range and slider: 1 % to 10000 %, getSliderModel(0.25, 1.0, 4.0).
    EXPECT_EQ(dialog.multiplier()->minimum(), 0.01);
    EXPECT_EQ(dialog.multiplier()->maximum(), 100.0);
    EXPECT_EQ(dialog.fromField()->minimum(), 0.0);
    EXPECT_EQ(dialog.multiplierSlider().mapping().getMin(), 0.25);
    EXPECT_EQ(dialog.multiplierSlider().mapping().getMid(), 1.0);
    EXPECT_EQ(dialog.multiplierSlider().mapping().getMax(), 4.0);
    EXPECT_EQ(dialog.answer(), (ScaleChoice{.scope        = ScaleScope::SUBSELECTION,
                                            .multiplier   = 1.0,
                                            .scaleMass    = true,
                                            .scaleOffsets = true}));
}

TEST_F(ScaleDialogTest, TheOffsetsAreUntickedForTheSelectedComponentsOnly)
{
    // Java's item listener: on every change of the scope, ticked unless "Only selected
    // component(s)".
    ScaleRequest request = bodyTubeRequest();
    request.initialScope = ScaleScope::SELECTION;
    const ScaleDialog dialog(request);
    EXPECT_FALSE(dialog.scaleOffsets().isChecked());
    dialog.scaleOffsets().click();
    EXPECT_TRUE(dialog.scaleOffsets().isChecked());
    chooseScope(dialog, ScaleScope::ROCKET);
    EXPECT_TRUE(dialog.scaleOffsets().isChecked());
    chooseScope(dialog, ScaleScope::SELECTION);
    EXPECT_FALSE(dialog.scaleOffsets().isChecked());
    chooseScope(dialog, ScaleScope::SUBSELECTION);
    EXPECT_TRUE(dialog.scaleOffsets().isChecked());
}

TEST_F(ScaleDialogTest, TheMassBoxIsReadWhileItIsDisabled)
{
    ScaleRequest request     = bodyTubeRequest();
    request.scaleMassEnabled = false;
    const ScaleDialog dialog(request);
    EXPECT_FALSE(dialog.scaleMassValues().isEnabled());
    EXPECT_TRUE(dialog.scaleMassValues().isChecked());
    EXPECT_TRUE(dialog.answer().scaleMass);
}

TEST_F(ScaleDialogTest, TheMultiplierAndFromSetToAndToSetsTheMultiplier)
{
    const ScaleDialog dialog(bodyTubeRequest());
    // Typed into the multiplier's spin box and Return: to = from * 2.
    typeOver(dialog.multiplierSpinner(), QStringLiteral("200"));
    QTest::keyClick(&dialog.multiplierSpinner(), Qt::Key_Return);
    EXPECT_EQ(valuesOf(dialog), "0.025 0.05 2 | 2.5 5 200 760");
    // from: to follows the multiplier.
    ASSERT_TRUE(dialog.fromField()->commitText("10"));
    EXPECT_EQ(valuesOf(dialog), "0.1 0.2 2 | 10 20 200 760");
    // to: the multiplier follows, clamped to its range, and to follows it back.
    ASSERT_TRUE(dialog.toField()->commitText("5"));
    EXPECT_EQ(valuesOf(dialog), "0.1 0.05 0.5 | 10 5 50 166");
    ASSERT_TRUE(dialog.toField()->commitText("100000"));
    EXPECT_EQ(valuesOf(dialog), "0.1 10 100 | 10 1000 10000 1000");
    // The slider: 0 is 25 %.
    dialog.multiplierSlider().setValue(0);
    EXPECT_EQ(valuesOf(dialog), "0.1 0.025 0.25 | 10 2.5 25 0");
}

TEST_F(ScaleDialogTest, FromZeroKeepsToAtZero)
{
    const ScaleDialog dialog(bodyTubeRequest());
    ASSERT_TRUE(dialog.fromField()->commitText("0"));
    EXPECT_EQ(valuesOf(dialog), "0 0 1 | 0 0 100 500");
    ASSERT_TRUE(dialog.toField()->commitText("5"));
    EXPECT_EQ(valuesOf(dialog), "0 0 1 | 0 0 100 500");
}

TEST_F(ScaleDialogTest, ScaleCommitsAPendingEditAndAnswersTheChoice)
{
    const ScaleDialog dialog(bodyTubeRequest());
    // Typed, not committed: a button that takes no focus (macOS) leaves it pending.
    typeOver(dialog.multiplierSpinner(), QStringLiteral("150"));
    EXPECT_EQ(dialog.multiplier()->value(), 1.0);
    chooseScope(dialog, ScaleScope::SELECTION);
    dialog.scaleButton().click();
    EXPECT_EQ(dialog.result(), QDialog::Accepted);
    EXPECT_EQ(dialog.answer(), (ScaleChoice{.scope        = ScaleScope::SELECTION,
                                            .multiplier   = 1.5,
                                            .scaleMass    = true,
                                            .scaleOffsets = false}));
}

TEST_F(ScaleDialogTest, CancelAndEscapeCloseIt)
{
    const ScaleDialog cancelled(bodyTubeRequest());
    cancelled.cancelButton().click();
    EXPECT_EQ(cancelled.result(), QDialog::Rejected);
    // GUIUtil.setDisposableDialogOptions(): Escape closes the dialog.
    ScaleDialog escaped(bodyTubeRequest());
    escaped.setResult(QDialog::Accepted);
    QTest::keyClick(&escaped, Qt::Key_Escape);
    EXPECT_EQ(escaped.result(), QDialog::Rejected);
}

TEST_F(ScaleDialogTest, ScaleFinsRequestOffersTheSelectionOnly)
{
    const ScaleDialog dialog({.scopes           = {ScaleScope::SELECTION},
                              .initialScope     = ScaleScope::SELECTION,
                              .initialSize      = 0.05,
                              .scaleMassEnabled = false});
    EXPECT_EQ(itemTexts(dialog.selectionOption()),
              std::vector<std::string>{"Only selected component(s)"});
    EXPECT_FALSE(dialog.scaleOffsets().isChecked());
    EXPECT_EQ(valuesOf(dialog), "0.05 0.05 1 | 5 5 100 500");
}

TEST_F(ScaleDialogTest, ARequestTheDialogCannotShowIsABugError)
{
    ScaleRequest noScope = bodyTubeRequest();
    noScope.scopes.clear();
    EXPECT_THROW(ScaleDialog{noScope}, BugError);
    ScaleRequest otherScope = bodyTubeRequest();
    otherScope.scopes       = {ScaleScope::ROCKET};
    EXPECT_THROW(ScaleDialog{otherScope}, BugError);
    ScaleRequest noSize = bodyTubeRequest();
    noSize.initialSize  = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(ScaleDialog{noSize}, BugError);
    noSize.initialSize = -0.1;
    EXPECT_THROW(ScaleDialog{noSize}, BugError);
}

/// pack(), and the layouts of @p dialog, which is not shown, laid out at that size (the top one
/// first: findChildren() goes down the tree).
void layOut(ScaleDialog& dialog)
{
    dialog.resize(dialog.sizeHint());
    for (QLayout* const layout : dialog.findChildren<QLayout*>())
    {
        layout->invalidate();
        layout->activate();
    }
}

/// Where @p widget is in @p dialog.
[[nodiscard]] QPoint placeIn(const ScaleDialog& dialog, const QWidget& widget)
{
    return widget.mapTo(&dialog, QPoint(0, 0));
}

/// Where @p widget ends at the right in @p dialog.
[[nodiscard]] int rightIn(const ScaleDialog& dialog, const QWidget& widget)
{
    return placeIn(dialog, widget).x() + widget.width();
}

TEST_F(ScaleDialogTest, TheRowsAreLaidOutInJavasOrder)
{
    ScaleDialog dialog(bodyTubeRequest());
    layOut(dialog);
    // Each row below the one before.
    EXPECT_LT(placeIn(dialog, dialog.selectionOption()).y(),
              placeIn(dialog, dialog.multiplierSpinner()).y());
    EXPECT_LT(placeIn(dialog, dialog.multiplierSpinner()).y(),
              placeIn(dialog, dialog.fromSpinner()).y());
    EXPECT_LT(placeIn(dialog, dialog.fromSpinner()).y(),
              placeIn(dialog, dialog.scaleMassValues()).y());
    EXPECT_LT(placeIn(dialog, dialog.scaleMassValues()).y(),
              placeIn(dialog, dialog.scaleOffsets()).y());
    EXPECT_LT(placeIn(dialog, dialog.scaleOffsets()).y(),
              placeIn(dialog, dialog.scaleButton()).y());
    // The labels in one column, the fields after them, Scale before Cancel at the right.
    EXPECT_EQ(rightIn(dialog, dialog.scalingLabel()), rightIn(dialog, dialog.fromLabel()));
    EXPECT_EQ(placeIn(dialog, dialog.multiplierSpinner()).x(),
              placeIn(dialog, dialog.fromSpinner()).x());
    EXPECT_LT(rightIn(dialog, dialog.multiplierSpinner()),
              placeIn(dialog, dialog.multiplierUnit()).x());
    EXPECT_LT(rightIn(dialog, dialog.multiplierUnit()),
              placeIn(dialog, dialog.multiplierSlider()).x());
    EXPECT_LT(rightIn(dialog, dialog.fromUnit()), placeIn(dialog, dialog.toLabel()).x());
    EXPECT_LT(rightIn(dialog, dialog.toLabel()), placeIn(dialog, dialog.toSpinner()).x());
    EXPECT_LT(rightIn(dialog, dialog.scaleButton()), placeIn(dialog, dialog.cancelButton()).x());
    EXPECT_EQ(rightIn(dialog, dialog.cancelButton()),
              dialog.width() - dialog.layout()->contentsMargins().right());
}

}  // namespace

}  // namespace QtRocket::Gui
