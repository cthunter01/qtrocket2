// The dialog "Edit decal" (OpenRocket's EditDecalDialog, swing gui/dialogs/EditDecalDialog.java),
// which the decal editor asks (UserPrompts::askEditDecal()): its parts as the request says, what OK
// answers, OpenRocket bug 62 (Escape and the close button cancel here; Java's act as OK) and the
// chooser "Select Graphics Editor Program" (GraphicsEditorChooser) through UserPrompts. OpenRocket
// cannot make the dialog headless: its texts are messages.properties' and its order the source's.

#include "QtRocket/gui/dialogs/EditDecalDialog.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <QCheckBox>
#include <QLabel>
#include <QObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "dialogs/simulation/SimulationDialogWalk.h"

namespace QtRocket::Gui
{

namespace
{

using EditDecalDialogTest = Gui::Test::GuiTest;
using Answer              = UserPrompts::EditDecalAnswer;
using Request             = UserPrompts::EditDecalRequest;

/// The request of an image used @p usageCount times, asking for the editor or not.
[[nodiscard]] Request requestOf(bool askForEditor, std::size_t usageCount)
{
    return {.askForEditor = askForEditor, .usageCount = usageCount, .editorDirectory = {}};
}

/// The walk of @p dialog without its OK and Cancel buttons (whose order is the platform's).
[[nodiscard]] std::vector<std::string> walkWithoutButtons(const EditDecalDialog& dialog)
{
    std::vector<std::string> lines = Gui::Test::dialogWalk(dialog);
    std::erase_if(lines, [](const std::string& line) {
        return line.ends_with("BUTTON OK") || line.ends_with("BUTTON Cancel");
    });
    return lines;
}

TEST_F(EditDecalDialogTest, ShowsTheEditorAndTheUsageChoices)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const EditDecalDialog          dialog(requestOf(true, 2), prompts);
    EXPECT_EQ(dialog.objectName(), QStringLiteral("EditDecalDialog"));
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Edit decal"));
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    Gui::Test::expectSameLines(
        walkWithoutButtons(dialog),
        std::vector<std::string>{"LABEL Select Editor", "RADIO Use Default Editor selected=true",
                                 "RADIO Command Line selected=false", "TEXTAREA  disabled",
                                 "BUTTON Select Graphics Editor Program disabled",
                                 "RADIO just this one selected=true", "RADIO all selected=false",
                                 "CHECK Always use these settings selected=false"});
    // Java's field and local names.
    ASSERT_NE(dialog.selectLabel(), nullptr);
    EXPECT_EQ(dialog.selectLabel()->objectName(), QStringLiteral("selectLbl"));
    EXPECT_EQ(dialog.systemRadio()->objectName(), QStringLiteral("systemRadio"));
    EXPECT_EQ(dialog.commandRadio()->objectName(), QStringLiteral("commandRadio"));
    EXPECT_EQ(dialog.commandText()->objectName(), QStringLiteral("commandText"));
    EXPECT_EQ(dialog.chooserButton()->objectName(), QStringLiteral("chooser"));
    EXPECT_EQ(dialog.justThisOneRadio()->objectName(), QStringLiteral("justThisOne"));
    EXPECT_EQ(dialog.allRadio()->objectName(), QStringLiteral("all"));
    EXPECT_EQ(dialog.savePreferenceBox()->objectName(), QStringLiteral("savePref"));
    EXPECT_EQ(dialog.okButton().objectName(), QStringLiteral("okButton"));
    EXPECT_EQ(dialog.okButton().text(), QStringLiteral("OK"));
    EXPECT_TRUE(dialog.okButton().isDefault());
    EXPECT_EQ(dialog.cancelButton().objectName(), QStringLiteral("cancelButton"));
    EXPECT_EQ(dialog.cancelButton().text(), QStringLiteral("Cancel"));
    // "just this one" at the left, "all" at the right, in one row.
    EXPECT_EQ(dialog.justThisOneRadio()->parentWidget(), dialog.allRadio()->parentWidget());
}

TEST_F(EditDecalDialogTest, ADecalUsedOnceWithAStoredEditorAsksNothingButOk)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const EditDecalDialog          dialog(requestOf(false, 1), prompts);
    EXPECT_TRUE(walkWithoutButtons(dialog).empty());
    EXPECT_EQ(dialog.selectLabel(), nullptr);
    EXPECT_EQ(dialog.systemRadio(), nullptr);
    EXPECT_EQ(dialog.commandText(), nullptr);
    EXPECT_EQ(dialog.justThisOneRadio(), nullptr);
    EXPECT_EQ(dialog.savePreferenceBox(), nullptr);
    // The answer of a dialog that asks nothing.
    EXPECT_EQ(dialog.answer(), (Answer{.editOne         = true,
                                       .useSystemEditor = true,
                                       .commandLine     = QString(),
                                       .rememberEditor  = false}));
}

TEST_F(EditDecalDialogTest, ADecalUsedTwiceWithAStoredEditorAsksForTheUsageOnly)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const EditDecalDialog          dialog(requestOf(false, 3), prompts);
    Gui::Test::expectSameLines(
        walkWithoutButtons(dialog),
        std::vector<std::string>{"RADIO just this one selected=true", "RADIO all selected=false"});
    dialog.allRadio()->click();
    EXPECT_EQ(dialog.answer(), (Answer{.editOne         = false,
                                       .useSystemEditor = true,
                                       .commandLine     = QString(),
                                       .rememberEditor  = false}));
}

TEST_F(EditDecalDialogTest, CommandLineEnablesItsFieldAndTheChooser)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const EditDecalDialog          dialog(requestOf(true, 1), prompts);
    dialog.commandRadio()->click();
    EXPECT_TRUE(dialog.commandText()->isEnabled());
    EXPECT_TRUE(dialog.chooserButton()->isEnabled());
    dialog.commandText()->setPlainText(QStringLiteral("gimp %%"));
    dialog.savePreferenceBox()->click();
    EXPECT_EQ(dialog.answer(), (Answer{.editOne         = true,
                                       .useSystemEditor = false,
                                       .commandLine     = QStringLiteral("gimp %%"),
                                       .rememberEditor  = true}));
    dialog.systemRadio()->click();
    EXPECT_FALSE(dialog.commandText()->isEnabled());
    EXPECT_FALSE(dialog.chooserButton()->isEnabled());
    // The default editor answers no command (the text stays in the field).
    EXPECT_EQ(dialog.answer().commandLine, QString());
    EXPECT_TRUE(dialog.answer().useSystemEditor);
    EXPECT_EQ(dialog.commandText()->toPlainText(), QStringLiteral("gimp %%"));
}

/// How the dialog is left.
enum class Leave
{
    OK,
    CANCEL,
    ESCAPE,
    CLOSE,
};

/// Chooses "Command Line" with "gimp", then leaves the dialog as @p leave says.
struct ChooseAndLeave
{
    Leave leave = Leave::OK;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<EditDecalDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->commandRadio()->click();
        dialog->commandText()->setPlainText(QStringLiteral("gimp"));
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

/// The answer of the dialog of @p request left as @p leave says.
[[nodiscard]] std::optional<Answer> askAndLeave(Leave leave)
{
    Gui::Test::ScriptedUserPrompts   prompts;
    const Gui::Test::NextModalDialog answering(ChooseAndLeave{.leave = leave});
    return EditDecalDialog::ask(nullptr, requestOf(true, 1), prompts);
}

TEST_F(EditDecalDialogTest, OkAnswersTheChoice)
{
    EXPECT_EQ(askAndLeave(Leave::OK), (Answer{.editOne         = true,
                                              .useSystemEditor = false,
                                              .commandLine     = QStringLiteral("gimp"),
                                              .rememberEditor  = false}));
}

TEST_F(EditDecalDialogTest, CancelEscapeAndTheCloseButtonCancel)
{
    // OpenRocket bug 62, fixed: Java's Escape and close button act as OK.
    EXPECT_EQ(askAndLeave(Leave::CANCEL), std::nullopt);
    EXPECT_EQ(askAndLeave(Leave::ESCAPE), std::nullopt);
    EXPECT_EQ(askAndLeave(Leave::CLOSE), std::nullopt);
}

TEST_F(EditDecalDialogTest, AParentDestroyedWhileItIsOpenCancels)
{
    Gui::Test::ScriptedUserPrompts   prompts;
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroying([&parent](QWidget& dialog) {
        EXPECT_EQ(dialog.parentWidget(), parent.get());
        parent.reset();
    });
    EXPECT_EQ(EditDecalDialog::ask(parent.get(), requestOf(true, 2), prompts), std::nullopt);
}

TEST_F(EditDecalDialogTest, TheChooserPutsTheChosenProgramIntoTheField)
{
    // GraphicsEditorChooser.chooseEditor(): the request's directory, no filter; the program's
    // absolute path, quoted when it has a blank.
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    Request                        request = requestOf(true, 1);
    request.editorDirectory                = directory.path();
    const EditDecalDialog dialog(request, prompts);
    dialog.commandRadio()->click();
    const std::filesystem::path program = directory.resolve("my editor");
    prompts.answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {program}, .directory = directory.path()});
    dialog.chooserButton()->click();
    ASSERT_EQ(prompts.openFileRequests().size(), 1U);
    EXPECT_EQ(prompts.openFileRequests().front().directory, directory.path());
    EXPECT_TRUE(prompts.openFileRequests().front().nameFilters.isEmpty());
    EXPECT_EQ(dialog.commandText()->toPlainText(),
              QStringLiteral("\"") +
                  QtStrings::fromPath(FileNames::absoluteFile(program))
                      .replace(QStringLiteral("\\"), QStringLiteral("\\\\")) +
                  QStringLiteral("\""));
    // Cancelled: the field keeps its text.
    prompts.answerOpenFiles(std::nullopt);
    dialog.chooserButton()->click();
    EXPECT_TRUE(dialog.commandText()->toPlainText().startsWith(QStringLiteral("\"")));
}

}  // namespace

}  // namespace QtRocket::Gui
