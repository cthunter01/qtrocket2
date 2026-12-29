// The print settings dialog (dialogs/print/PrintSettingsDialog) against OpenRocket's
// PrintSettingsDialog (swing gui/dialogs/PrintSettingsDialog.java): its controls, Reset, and how it
// closes. print_settings_dialog_golden_tests.cpp compares it with a walk of OpenRocket's own.

#include "QtRocket/gui/dialogs/print/PrintSettingsDialog.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QList>
#include <QObject>
#include <QPushButton>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/util/Color.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/PreferencesPageTranscript.h"
#include "dialogs/print/PrintDialogPins.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::chooseItem;
using Gui::Test::NextModalDialog;
using Gui::Test::printSettingsLine;
using Gui::Test::ScriptedUserPrompts;

using PrintSettingsDialogTest = Gui::Test::GuiTest;

/// Settings unlike the defaults: red, blue, Legal, landscape.
[[nodiscard]] PrintSettings otherSettings()
{
    PrintSettings settings(PaperSize::LEGAL);
    settings.setTemplateFillColor(Color(255, 0, 0));
    settings.setTemplateBorderColor(Color(0, 0, 255));
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    return settings;
}

/// What the four controls of @p dialog show, in the form of printSettingsLine().
[[nodiscard]] std::string shownBy(const PrintSettingsDialog& dialog)
{
    PrintSettings shown(PaperSize::A1);
    const QColor& fill   = dialog.fillColorButton().selectedColor();
    const QColor& border = dialog.borderColorButton().selectedColor();
    shown.setTemplateFillColor(Color(fill.red(), fill.green(), fill.blue(), fill.alpha()));
    shown.setTemplateBorderColor(
        Color(border.red(), border.green(), border.blue(), border.alpha()));
    for (const PaperSize size : kAllPaperSizes)
    {
        if (displayName(size) == QtStrings::toUtf8(dialog.sizeCombo().currentText()))
        {
            shown.setPaperSize(size);
        }
    }
    for (const PaperOrientation orientation : kAllPaperOrientations)
    {
        if (displayName(orientation) == QtStrings::toUtf8(dialog.orientCombo().currentText()))
        {
            shown.setPaperOrientation(orientation);
        }
    }
    return printSettingsLine(shown);
}

/// The dialog edit() shows, handed to @p action.
[[nodiscard]] NextModalDialog::Action onDialog(std::function<void(PrintSettingsDialog&)> action)
{
    return [action = std::move(action)](QWidget& widget) {
        auto* const dialog = qobject_cast<PrintSettingsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        action(*dialog);
    };
}

/// edit() of the default settings where the user chooses A3 and then does @p close: the settings
/// it answers, as a line, or "none".
[[nodiscard]] std::string editedA3(const std::function<void(PrintSettingsDialog&)>& close)
{
    ScriptedUserPrompts                prompts;
    const NextModalDialog              user(onDialog([&close](PrintSettingsDialog& dialog) {
        chooseItem(dialog.sizeCombo(), static_cast<int>(PaperSize::A3));
        close(dialog);
    }));
    const std::optional<PrintSettings> edited =
        PrintSettingsDialog::edit(nullptr, PrintSettings(PaperSize::A4), PaperSize::A4, prompts);
    EXPECT_TRUE(user.acted());
    return edited.has_value() ? printSettingsLine(*edited) : "none";
}

/// The push buttons of @p dialog by their objectNames, each with " default" and " autoDefault"
/// where it is one.
[[nodiscard]] std::vector<std::string> buttonLines(const PrintSettingsDialog& dialog)
{
    std::vector<std::string> lines;
    for (const QPushButton* const button : dialog.findChildren<QPushButton*>())
    {
        std::string line = QtStrings::toUtf8(button->objectName());
        line += button->isDefault() ? " default" : "";
        line += button->autoDefault() ? " autoDefault" : "";
        lines.push_back(line);
    }
    return lines;
}

TEST_F(PrintSettingsDialogTest, ShowsTheSettingsItIsGivenAndChangesNone)
{
    ScriptedUserPrompts       prompts;
    const PrintSettingsDialog dialog(otherSettings(), PaperSize::A4, prompts);
    EXPECT_EQ(dialog.objectName(), QStringLiteral("PrintSettingsDialog"));
    EXPECT_EQ(dialog.fillColorButton().objectName(), QStringLiteral("fillColorButton"));
    EXPECT_EQ(dialog.borderColorButton().objectName(), QStringLiteral("borderColorButton"));
    EXPECT_EQ(dialog.sizeCombo().objectName(), QStringLiteral("sizeCombo"));
    EXPECT_EQ(dialog.orientCombo().objectName(), QStringLiteral("orientCombo"));
    EXPECT_EQ(dialog.resetButton().objectName(), QStringLiteral("resetButton"));
    EXPECT_EQ(dialog.closeButton().objectName(), QStringLiteral("closeButton"));
    EXPECT_EQ(shownBy(dialog), printSettingsLine(otherSettings()));
    EXPECT_EQ(dialog.settings(), otherSettings());
    // pack().
    EXPECT_EQ(dialog.size(), dialog.sizeHint());
}

TEST_F(PrintSettingsDialogTest, EachComboBoxChangesItsSetting)
{
    ScriptedUserPrompts       prompts;
    const PrintSettingsDialog dialog(PrintSettings(PaperSize::A4), PaperSize::A4, prompts);
    PrintSettings             expected(PaperSize::A4);
    for (const PaperSize size : kAllPaperSizes)
    {
        chooseItem(dialog.sizeCombo(), static_cast<int>(size));
        expected.setPaperSize(size);
        EXPECT_EQ(printSettingsLine(dialog.settings()), printSettingsLine(expected));
    }
    for (const PaperOrientation orientation :
         {PaperOrientation::LANDSCAPE, PaperOrientation::PORTRAIT})
    {
        chooseItem(dialog.orientCombo(), static_cast<int>(orientation));
        expected.setPaperOrientation(orientation);
        EXPECT_EQ(printSettingsLine(dialog.settings()), printSettingsLine(expected));
    }
    EXPECT_EQ(shownBy(dialog), printSettingsLine(expected));
}

TEST_F(PrintSettingsDialogTest, AColourChosenWithOkChangesItsSetting)
{
    ScriptedUserPrompts       prompts;
    const PrintSettingsDialog dialog(PrintSettings(PaperSize::A4), PaperSize::A4, prompts);
    prompts.answerColor(QColor(10, 20, 30));
    dialog.fillColorButton().click();
    EXPECT_EQ(printSettingsLine(dialog.settings()),
              "fill 10,20,30,255 border 64,64,64,255 A4 PORTRAIT");
    // Java's chooser gives a colour with its alpha.
    prompts.answerColor(QColor(40, 50, 60, 70));
    dialog.borderColorButton().click();
    EXPECT_EQ(printSettingsLine(dialog.settings()),
              "fill 10,20,30,255 border 40,50,60,70 A4 PORTRAIT");
    EXPECT_EQ(shownBy(dialog), printSettingsLine(dialog.settings()));
    // Each was asked for with the colour the setting had.
    ASSERT_EQ(prompts.colorQuestions().size(), 2U);
    EXPECT_EQ(prompts.colorQuestions().at(0).initial, QColor(192, 192, 192));
    EXPECT_EQ(prompts.colorQuestions().at(1).initial, QColor(64, 64, 64));
}

TEST_F(PrintSettingsDialogTest, ACancelledColourChangesNothing)
{
    ScriptedUserPrompts       prompts;
    const PrintSettingsDialog dialog(otherSettings(), PaperSize::A4, prompts);
    prompts.answerColor(std::nullopt);
    dialog.fillColorButton().click();
    prompts.answerColor(std::nullopt);
    dialog.borderColorButton().click();
    EXPECT_EQ(dialog.settings(), otherSettings());
    EXPECT_EQ(shownBy(dialog), printSettingsLine(otherSettings()));
}

TEST_F(PrintSettingsDialogTest, OnlyTheUsersChoicesAreWritten)
{
    // A control that is set to a value, as Reset sets it, writes nothing back.
    ScriptedUserPrompts       prompts;
    const PrintSettingsDialog dialog(otherSettings(), PaperSize::A4, prompts);
    dialog.sizeCombo().setCurrentIndex(0);
    dialog.orientCombo().setCurrentIndex(0);
    dialog.fillColorButton().setSelectedColor(QColor(1, 2, 3));
    dialog.borderColorButton().setSelectedColor(QColor(4, 5, 6));
    EXPECT_EQ(dialog.settings(), otherSettings());
}

TEST_F(PrintSettingsDialogTest, ResetSetsTheSettingsAndAllFourControls)
{
    // OpenRocket bug 249: there the two combo boxes keep what they show. The paper is the default
    // one, not always A4.
    for (const PaperSize defaultPaperSize : {PaperSize::A4, PaperSize::LETTER})
    {
        ScriptedUserPrompts       prompts;
        const PrintSettingsDialog dialog(otherSettings(), defaultPaperSize, prompts);
        dialog.resetButton().click();
        EXPECT_EQ(printSettingsLine(dialog.settings()),
                  printSettingsLine(PrintSettings(defaultPaperSize)));
        EXPECT_EQ(shownBy(dialog), printSettingsLine(PrintSettings(defaultPaperSize)));
        // The paper shown before can be chosen again (Java's model takes it for the current one).
        chooseItem(dialog.sizeCombo(), static_cast<int>(PaperSize::LEGAL));
        EXPECT_EQ(printSettingsLine(dialog.settings()),
                  printSettingsLine(PrintSettings(PaperSize::LEGAL)));
    }
}

TEST_F(PrintSettingsDialogTest, EveryWayToCloseItKeepsTheEdits)
{
    const std::string a3 = printSettingsLine(PrintSettings(PaperSize::A3));
    EXPECT_EQ(editedA3([](PrintSettingsDialog& dialog) { dialog.closeButton().click(); }), a3);
    EXPECT_EQ(
        editedA3([](PrintSettingsDialog& dialog) { QTest::keyClick(&dialog, Qt::Key_Escape); }),
        a3);
    EXPECT_EQ(editedA3([](PrintSettingsDialog& dialog) { dialog.close(); }), a3);
}

TEST_F(PrintSettingsDialogTest, ReturnPressesCloseFromEveryControl)
{
    // From a colour button too: Return asks for no colour (the prompts would fail the test).
    const std::string a3 = printSettingsLine(PrintSettings(PaperSize::A3));
    const std::vector<std::function<QWidget*(const PrintSettingsDialog&)>> controls{
        [](const PrintSettingsDialog& dialog) { return &dialog.fillColorButton(); },
        [](const PrintSettingsDialog& dialog) { return &dialog.borderColorButton(); },
        [](const PrintSettingsDialog& dialog) { return &dialog.sizeCombo(); },
        [](const PrintSettingsDialog& dialog) { return &dialog.orientCombo(); },
        [](const PrintSettingsDialog& dialog) { return &dialog.resetButton(); },
        [](const PrintSettingsDialog& dialog) { return &dialog.closeButton(); },
    };
    for (const auto& control : controls)
    {
        EXPECT_EQ(editedA3([&control](PrintSettingsDialog& dialog) {
                      QWidget* const widget = control(dialog);
                      SCOPED_TRACE(QtStrings::toUtf8(widget->objectName()));
                      widget->setFocus();
                      QTest::keyClick(widget, Qt::Key_Return);
                      EXPECT_FALSE(dialog.isVisible());
                      dialog.close();
                  }),
                  a3);
    }
}

TEST_F(PrintSettingsDialogTest, OnlyCloseIsTheDefaultButtonOfTheShownDialog)
{
    // A shown QDialog without a default button takes its first auto-default one.
    std::vector<std::string> buttons;
    EXPECT_NE(editedA3([&buttons](PrintSettingsDialog& dialog) {
                  buttons = buttonLines(dialog);
                  dialog.close();
              }),
              "none");
    EXPECT_EQ(buttons,
              (std::vector<std::string>{"fillColorButton", "borderColorButton", "resetButton",
                                        "closeButton default autoDefault"}));
}

TEST_F(PrintSettingsDialogTest, IsModalToTheApplicationOverItsParent)
{
    QWidget               parent;
    ScriptedUserPrompts   prompts;
    const NextModalDialog user(onDialog([&parent](PrintSettingsDialog& dialog) {
        EXPECT_EQ(dialog.parentWidget(), &parent);
        EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
        dialog.close();
    }));
    EXPECT_EQ(PrintSettingsDialog::edit(&parent, otherSettings(), PaperSize::A4, prompts),
              otherSettings());
    EXPECT_TRUE(user.acted());
}

TEST_F(PrintSettingsDialogTest, AnswersNoneWhenItsParentGoes)
{
    auto                  parent = std::make_unique<QWidget>();
    ScriptedUserPrompts   prompts;
    const NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    EXPECT_EQ(PrintSettingsDialog::edit(parent.get(), otherSettings(), PaperSize::A4, prompts),
              std::nullopt);
    EXPECT_TRUE(destroy.acted());
}

}  // namespace

}  // namespace QtRocket::Gui
