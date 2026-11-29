// The dialog "Create texture" (OpenRocket's TextureCreationDialog, swing
// gui/configdialog/TextureCreationDialog.java), which the Appearance tab's Create texture asks
// (UserPrompts::askTextureCreation()): its fields for a fin set and for another component, as the
// probe tools/openrocket-probes/texture-creation walks Java's panel ("== dialogs": texts,
// tooltips, enabled states and values over fresh and stored preferences, the outline box
// clicked), what OK answers, Cancel, Escape and the close button, and the deviations: a whole
// resolution, the spin boxes' own correction, the request's values out of range at their bounds.

#include "QtRocket/gui/dialogs/TextureCreationDialog.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QColor>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QObject>
#include <QPushButton>
#include <QSpinBox>
#include <QString>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/ColorChooserButton.h"
#include "ScriptedUserPrompts.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using TextureCreationDialogTest = Gui::Test::GuiTest;
using Request                   = UserPrompts::TextureCreationRequest;
using Settings                  = UserPrompts::TextureCreationSettings;

/// The request of fresh preferences (300 DPI, reset, the outline of 1 px in black) for a
/// component whose slug is @p fileName, a fin set when @p finSet.
[[nodiscard]] Request freshRequest(const QString& fileName, bool finSet)
{
    return {.initial = {.dpi             = 300.0,
                        .fileName        = fileName,
                        .resetTransforms = true,
                        .drawOutline     = true,
                        .outlineWidth    = 1,
                        .outlineColor    = QColor(0, 0, 0)},
            .finSet  = finSet};
}

/// The request of the probe's stored preferences (150 DPI, no reset, no outline of 3 px in
/// 10,20,30, stored without its alpha).
[[nodiscard]] Request storedRequest(const QString& fileName, bool finSet)
{
    return {.initial = {.dpi             = 150.0,
                        .fileName        = fileName,
                        .resetTransforms = false,
                        .drawOutline     = false,
                        .outlineWidth    = 3,
                        .outlineColor    = QColor(10, 20, 30)},
            .finSet  = finSet};
}

/// The walk of @p dialog without its OK and Cancel buttons (whose order is the platform's).
[[nodiscard]] std::vector<std::string> walkWithoutButtons(const TextureCreationDialog& dialog)
{
    std::vector<std::string> lines = Gui::Test::dialogWalk(dialog);
    std::erase_if(lines, [](const std::string& line) {
        return line.starts_with("BUTTON OK") || line.starts_with("BUTTON Cancel");
    });
    return lines;
}

// Java's tooltips (messages.properties; the probe's "== texts").
constexpr const char* kDpiTip = " tip=Dots per inch (DPI) of the generated texture";
constexpr const char* kResetTip =
    " tip=Set texture scale to 1, offsets to 0, and rotation to 0 when creating a new texture";
constexpr const char* kOutlineTip = " tip=Adds a fin outline guide for the generated texture";
constexpr const char* kWidthTip   = " tip=Thickness of the fin-outline guide in pixels";
constexpr const char* kColorTip   = " tip=Select the color used to draw the fin outline guide";

/// The probe's walk of a dialog's first three rows (a body tube's whole panel).
[[nodiscard]] std::vector<std::string> firstRows(const std::string& dpi, const std::string& name,
                                                 bool reset)
{
    return {std::string("LABEL Resolution (DPI):") + kDpiTip, "SPINNER " + dpi + kDpiTip,
            "LABEL File name:", "FIELD " + name,
            std::string("CHECK Reset texture transforms selected=") + (reset ? "true" : "false") +
                kResetTip};
}

/// firstRows() and the probe's outline rows of a fin set, with the outline drawn when @p drawn
/// and the colour's label enabled when @p colorLabelEnabled.
[[nodiscard]] std::vector<std::string> finSetRows(const std::string& dpi, const std::string& name,
                                                  bool reset, bool drawn, const std::string& width,
                                                  bool colorLabelEnabled)
{
    std::vector<std::string> lines    = firstRows(dpi, name, reset);
    const std::string        disabled = drawn ? "" : " disabled";
    lines.push_back(std::string("CHECK Draw component outline selected=") +
                    (drawn ? "true" : "false") + kOutlineTip);
    lines.push_back("LABEL Outline width (px):" + disabled + kWidthTip);
    lines.push_back("SPINNER " + width + disabled + kWidthTip);
    lines.push_back(std::string("LABEL Outline color") + (colorLabelEnabled ? "" : " disabled") +
                    kColorTip);
    lines.push_back("BUTTON  icon" + disabled + kColorTip);
    return lines;
}

TEST_F(TextureCreationDialogTest, ABodyTubesDialogHasTheResolutionTheNameAndTheReset)
{
    // The probe's "body tube, fresh preferences".
    Gui::Test::ScriptedUserPrompts prompts;
    const TextureCreationDialog dialog(freshRequest(QStringLiteral("body-tube"), false), prompts);
    EXPECT_EQ(dialog.objectName(), QStringLiteral("TextureCreationDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Create texture"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    Gui::Test::expectSameLines(walkWithoutButtons(dialog), firstRows("300", "body-tube", true));
    EXPECT_EQ(dialog.outlineBox(), nullptr);
    EXPECT_EQ(dialog.outlineWidthLabel(), nullptr);
    EXPECT_EQ(dialog.outlineWidthSpinner(), nullptr);
    EXPECT_EQ(dialog.outlineColorLabel(), nullptr);
    EXPECT_EQ(dialog.outlineColorButton(), nullptr);
    // Java's names, the bounds and the step of its spinner models, the default button.
    EXPECT_EQ(dialog.dpiLabel().objectName(), QStringLiteral("dpiLabel"));
    EXPECT_EQ(dialog.dpiSpinner().objectName(), QStringLiteral("dpiSpinner"));
    EXPECT_EQ(dialog.fileNameField().objectName(), QStringLiteral("fileNameField"));
    EXPECT_EQ(dialog.resetTransformsBox().objectName(), QStringLiteral("resetTransformsCheckbox"));
    EXPECT_EQ(dialog.dpiSpinner().minimum(), 10.0);
    EXPECT_EQ(dialog.dpiSpinner().maximum(), 2000.0);
    EXPECT_EQ(dialog.dpiSpinner().singleStep(), 10.0);
    EXPECT_EQ(dialog.dpiSpinner().decimals(), 0);
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(dialog.okButton().text(), QStringLiteral("OK"));
    EXPECT_TRUE(dialog.okButton().isDefault());
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancelButton"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
}

TEST_F(TextureCreationDialogTest, AFinSetsDialogHasTheOutline)
{
    // The probe's "trapezoid fin set, fresh preferences", then the outline box clicked twice.
    Gui::Test::ScriptedUserPrompts prompts;
    const TextureCreationDialog    dialog(freshRequest(QStringLiteral("trapezoidal-fin-set"), true),
                                          prompts);
    Gui::Test::expectSameLines(walkWithoutButtons(dialog),
                               finSetRows("300", "trapezoidal-fin-set", true, true, "1", true));
    ASSERT_NE(dialog.outlineBox(), nullptr);
    EXPECT_EQ(dialog.outlineBox()->objectName(), QStringLiteral("outlineCheckbox"));
    EXPECT_EQ(dialog.outlineWidthLabel()->objectName(), QStringLiteral("outlineWidthLabel"));
    EXPECT_EQ(dialog.outlineWidthSpinner()->objectName(), QStringLiteral("outlineWidthSpinner"));
    EXPECT_EQ(dialog.outlineColorLabel()->objectName(), QStringLiteral("outlineColorLabel"));
    EXPECT_EQ(dialog.outlineColorButton()->objectName(), QStringLiteral("outlineColorButton"));
    EXPECT_EQ(dialog.outlineWidthSpinner()->minimum(), 0);
    EXPECT_EQ(dialog.outlineWidthSpinner()->maximum(), 50);
    EXPECT_EQ(dialog.outlineColorButton()->selectedColor(), QColor(0, 0, 0));

    dialog.outlineBox()->click();
    Gui::Test::expectSameLines(walkWithoutButtons(dialog),
                               finSetRows("300", "trapezoidal-fin-set", true, false, "1", false));
    dialog.outlineBox()->click();
    Gui::Test::expectSameLines(walkWithoutButtons(dialog),
                               finSetRows("300", "trapezoidal-fin-set", true, true, "1", true));
}

TEST_F(TextureCreationDialogTest, TheFieldsStartWithTheStoredPreferences)
{
    // The probe's "elliptical fin set, stored preferences" (kept as Java: the colour's label is
    // enabled with the outline off) and "nose cone, stored preferences".
    Gui::Test::ScriptedUserPrompts prompts;
    const TextureCreationDialog    fins(storedRequest(QStringLiteral("elliptical-fin-set"), true),
                                        prompts);
    Gui::Test::expectSameLines(walkWithoutButtons(fins),
                               finSetRows("150", "elliptical-fin-set", false, false, "3", true));
    EXPECT_EQ(fins.outlineColorButton()->selectedColor(), QColor(10, 20, 30));
    const TextureCreationDialog nose(storedRequest(QStringLiteral("nose-cone"), false), prompts);
    Gui::Test::expectSameLines(walkWithoutButtons(nose), firstRows("150", "nose-cone", false));
}

TEST_F(TextureCreationDialogTest, OkAnswersTheFields)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const TextureCreationDialog    dialog(freshRequest(QStringLiteral("fins"), true), prompts);
    EXPECT_EQ(dialog.settings(), (Settings{.dpi             = 300.0,
                                           .fileName        = QStringLiteral("fins"),
                                           .resetTransforms = true,
                                           .drawOutline     = true,
                                           .outlineWidth    = 1,
                                           .outlineColor    = QColor(0, 0, 0)}));
    dialog.dpiSpinner().setValue(120.0);
    dialog.fileNameField().setText(QStringLiteral(" My fins! "));
    dialog.resetTransformsBox().click();
    dialog.outlineWidthSpinner()->setValue(7);
    // "Outline color" asks the prompts, starting with its colour.
    prompts.answerColor(QColor(120, 10, 180, 100));
    dialog.outlineColorButton()->click();
    ASSERT_EQ(prompts.colorQuestions().size(), 1U);
    EXPECT_EQ(prompts.colorQuestions().front().initial, QColor(0, 0, 0));
    dialog.outlineBox()->click();
    // The file name as typed (the caller makes its slug).
    EXPECT_EQ(dialog.settings(), (Settings{.dpi             = 120.0,
                                           .fileName        = QStringLiteral(" My fins! "),
                                           .resetTransforms = false,
                                           .drawOutline     = false,
                                           .outlineWidth    = 7,
                                           .outlineColor    = QColor(120, 10, 180, 100)}));
}

TEST_F(TextureCreationDialogTest, AnotherComponentAnswersNoOutlineAndTheStoredColor)
{
    // Java: drawOutline false, outlineWidth 0 and the stored colour for a component that is no
    // fin set, whatever is stored.
    Gui::Test::ScriptedUserPrompts prompts;
    const TextureCreationDialog    dialog(storedRequest(QStringLiteral("tube"), false), prompts);
    EXPECT_EQ(dialog.settings(), (Settings{.dpi             = 150.0,
                                           .fileName        = QStringLiteral("tube"),
                                           .resetTransforms = false,
                                           .drawOutline     = false,
                                           .outlineWidth    = 0,
                                           .outlineColor    = QColor(10, 20, 30)}));
    const TextureCreationDialog fresh(freshRequest(QStringLiteral("tube"), false), prompts);
    EXPECT_FALSE(fresh.settings().drawOutline);
    EXPECT_EQ(fresh.settings().outlineWidth, 0);
}

TEST_F(TextureCreationDialogTest, ARequestOutOfTheRangesIsShownAtTheBounds)
{
    // Deviation: Java's SpinnerNumberModel throws for a stored resolution of 5000, 5 or 0 and an
    // outline width of 60 (the probe). A stored 155.5 shows "156" and answers 156 in both (Java's
    // OK commits the shown text).
    Gui::Test::ScriptedUserPrompts prompts;
    Request                        request = freshRequest(QStringLiteral("fins"), true);
    request.initial.dpi                    = 5000.0;
    request.initial.outlineWidth           = 60;
    const TextureCreationDialog high(request, prompts);
    EXPECT_EQ(high.dpiSpinner().value(), 2000.0);
    EXPECT_EQ(high.outlineWidthSpinner()->value(), 50);
    request.initial.dpi          = 5.0;
    request.initial.outlineWidth = -4;
    const TextureCreationDialog low(request, prompts);
    EXPECT_EQ(low.dpiSpinner().value(), 10.0);
    EXPECT_EQ(low.outlineWidthSpinner()->value(), 0);
    request.initial.dpi = 155.5;
    const TextureCreationDialog fraction(request, prompts);
    EXPECT_EQ(fraction.dpiSpinner().text(), QStringLiteral("156"));
    EXPECT_EQ(fraction.settings().dpi, 156.0);
}

/// Lays @p dialog out at its size hint without showing it (each child layout activated: a hidden
/// widget's child layouts lay out only when shown).
void layOut(TextureCreationDialog& dialog)
{
    dialog.resize(dialog.sizeHint());
    dialog.layout()->activate();
    for (QLayout* const layout : dialog.findChildren<QLayout*>())
    {
        layout->activate();
    }
}

TEST_F(TextureCreationDialogTest, TheLabelsAreRightAlignedBeforeTheirFields)
{
    // MigLayout's "[right][grow]": the labels end at one place, the fields start at one place.
    Gui::Test::ScriptedUserPrompts prompts;
    TextureCreationDialog          dialog(freshRequest(QStringLiteral("fins"), true), prompts);
    layOut(dialog);
    const int labelsEnd = dialog.dpiLabel().geometry().right();
    EXPECT_EQ(dialog.fileNameLabel().geometry().right(), labelsEnd);
    EXPECT_EQ(dialog.outlineWidthLabel()->geometry().right(), labelsEnd);
    EXPECT_EQ(dialog.outlineColorLabel()->geometry().right(), labelsEnd);
    const int fieldsStart = dialog.dpiSpinner().geometry().left();
    EXPECT_GT(fieldsStart, labelsEnd);
    EXPECT_EQ(dialog.fileNameField().geometry().left(), fieldsStart);
    EXPECT_EQ(dialog.resetTransformsBox().geometry().left(), fieldsStart);
    EXPECT_EQ(dialog.outlineBox()->geometry().left(), fieldsStart);
    EXPECT_EQ(dialog.outlineWidthSpinner()->geometry().left(), fieldsStart);
    EXPECT_EQ(dialog.outlineColorButton()->geometry().left(), fieldsStart);
    // The file name field grows ("growx"), wider than the spin boxes.
    EXPECT_GT(dialog.fileNameField().width(), dialog.dpiSpinner().width());
}

/// How the dialog is left.
enum class Leave
{
    OK,
    CANCEL,
    ESCAPE,
    CLOSE,
};

/// Types a resolution of 250 and a width of 4, then leaves the dialog as @p leave says.
struct TypeAndLeave
{
    Leave leave = Leave::OK;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<TextureCreationDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->dpiSpinner().setValue(250.0);
        dialog->outlineWidthSpinner()->setValue(4);
        switch (leave)
        {
            case Leave::OK:
                dialog->okButton().click();
                break;
            case Leave::CANCEL:
                dialog->cancelButton().click();
                break;
            case Leave::ESCAPE:
                QTest::keyClick(dialog, Qt::Key_Escape);
                break;
            case Leave::CLOSE:
                dialog->close();
                break;
        }
    }
};

/// The answer of a fin set's dialog left as @p leave says.
[[nodiscard]] std::optional<Settings> askAndLeave(Leave leave)
{
    Gui::Test::ScriptedUserPrompts   prompts;
    const Gui::Test::NextModalDialog answering(TypeAndLeave{.leave = leave});
    return TextureCreationDialog::ask(nullptr, freshRequest(QStringLiteral("fins"), true), prompts);
}

TEST_F(TextureCreationDialogTest, OkOfTheAskedDialogAnswersItsFields)
{
    EXPECT_EQ(askAndLeave(Leave::OK), (Settings{.dpi             = 250.0,
                                                .fileName        = QStringLiteral("fins"),
                                                .resetTransforms = true,
                                                .drawOutline     = true,
                                                .outlineWidth    = 4,
                                                .outlineColor    = QColor(0, 0, 0)}));
}

TEST_F(TextureCreationDialogTest, CancelEscapeAndTheCloseButtonCancel)
{
    // JOptionPane's CANCEL_OPTION and CLOSED_OPTION: no texture.
    EXPECT_EQ(askAndLeave(Leave::CANCEL), std::nullopt);
    EXPECT_EQ(askAndLeave(Leave::ESCAPE), std::nullopt);
    EXPECT_EQ(askAndLeave(Leave::CLOSE), std::nullopt);
}

/// Types @p text into the resolution's field and clicks OK.
struct TypeResolutionAndOk
{
    QString text;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<TextureCreationDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->dpiSpinner().setFocus();
        dialog->dpiSpinner().selectAll();
        QTest::keyClicks(&dialog->dpiSpinner(), text);
        dialog->okButton().click();
    }
};

TEST_F(TextureCreationDialogTest, OkTakesTheTypedResolutionOrPutsBackTheLastValidOne)
{
    // As Java's: a text out of the range is put back to the last valid value when the field loses
    // the focus or OK takes it (Java's COMMIT_OR_REVERT puts it back before OK commits, so its
    // "Enter a DPI value greater than zero." never shows).
    Gui::Test::ScriptedUserPrompts prompts;
    {
        const Gui::Test::NextModalDialog answering(
            TypeResolutionAndOk{.text = QStringLiteral("70")});
        const std::optional<Settings> answer = TextureCreationDialog::ask(
            nullptr, freshRequest(QStringLiteral("tube"), false), prompts);
        ASSERT_TRUE(answer.has_value());
        EXPECT_EQ(answer.value_or(Settings{}).dpi, 70.0);
    }
    {
        const Gui::Test::NextModalDialog answering(
            TypeResolutionAndOk{.text = QStringLiteral("5")});
        const std::optional<Settings> answer = TextureCreationDialog::ask(
            nullptr, freshRequest(QStringLiteral("tube"), false), prompts);
        ASSERT_TRUE(answer.has_value());
        EXPECT_EQ(answer.value_or(Settings{}).dpi, 300.0);
    }
    EXPECT_TRUE(prompts.prompts().empty());
}

TEST_F(TextureCreationDialogTest, AParentDestroyedWhileItIsOpenCancels)
{
    Gui::Test::ScriptedUserPrompts   prompts;
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroying([&parent](QWidget& dialog) {
        EXPECT_EQ(dialog.parentWidget(), parent.get());
        parent.reset();
    });
    EXPECT_EQ(TextureCreationDialog::ask(parent.get(), freshRequest(QStringLiteral("fins"), true),
                                         prompts),
              std::nullopt);
}

}  // namespace

}  // namespace QtRocket::Gui
