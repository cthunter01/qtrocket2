// Help > Bug report and the internal error dialog's "Bug report..." (dialogs/BugReportDialog): what
// the window says, what is copied and saved, how it closes, and that nothing written is lost by
// accident. OpenRocket has no JUnit test of its BugReportDialog. The report's own text:
// util/BugReportTextTests.cpp.

#include "QtRocket/gui/dialogs/BugReportDialog.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QChar>
#include <QClipboard>
#include <QCoreApplication>
#include <QFontInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QLabel>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QScrollBar>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTextCursor>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "DesignTextChecks.h"
#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/gui/dialogs/BugReportEdit.h"
#include "QtRocket/gui/util/BugReportText.h"
#include "QtRocket/gui/util/BuildInfo.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "dialogs/HelpDialogTestSupport.h"
#include "util/MarkingTranslator.h"

namespace QtRocket::Gui
{

namespace
{

using BugReportDialogTest = Gui::Test::GuiTest;
using Occasion            = BugReportDialog::Occasion;
using PromptKind          = Gui::Test::ScriptedUserPrompts::Kind;
using Gui::Test::HelpDialogClose;

/// The ways a user closes the window, whose text field takes Return.
constexpr std::array kWaysToClose{HelpDialogClose::CLOSE_BUTTON, HelpDialogClose::ESCAPE,
                                  HelpDialogClose::WINDOW_CLOSE_BUTTON};

/// A report of a few lines, the description behind "1. ".
[[nodiscard]] BugReportText::Report shortReport()
{
    BugReportText::Report report;
    report.text                = QStringLiteral("What happened?\n1. ");
    report.descriptionPosition = report.text.size();
    report.text += QStringLiteral("\n2. \nQt: 6.12.1\n");
    return report;
}

/// The window of @p report over no window, its questions answered by @p prompts.
[[nodiscard]] std::unique_ptr<BugReportDialog> makeDialog(
    UserPrompts& prompts, const BugReportText::Report& report = shortReport(),
    const std::filesystem::path& directory = {})
{
    return std::make_unique<BugReportDialog>(report, Occasion::HELP_MENU, prompts, directory);
}

/// Closes @p dialog as a user does (a key goes to the text field, which has the focus); whether it
/// is closed then.
[[nodiscard]] bool closes(BugReportDialog& dialog, HelpDialogClose how)
{
    switch (how)
    {
        case HelpDialogClose::CLOSE_BUTTON:
            dialog.closeButton().click();
            break;
        case HelpDialogClose::ESCAPE:
            QTest::keyClick(&dialog.reportEdit(), Qt::Key_Escape);
            break;
        case HelpDialogClose::RETURN:
            QTest::keyClick(&dialog.reportEdit(), Qt::Key_Return);
            break;
        case HelpDialogClose::WINDOW_CLOSE_BUTTON:
            dialog.close();
            break;
    }
    return !dialog.isVisible();
}

/// The clipboard's text, which is cleared.
[[nodiscard]] QString takeClipboardText()
{
    QClipboard* const clipboard = QGuiApplication::clipboard();
    QString           text      = clipboard->text();
    clipboard->clear();
    return text;
}

/// The bytes of @p file, or a text that no report is.
[[nodiscard]] std::string fileText(const std::filesystem::path& file)
{
    return readTextFile(file).value_or(std::string("(cannot be read)"));
}

/// The answer of the file question that gives @p file.
[[nodiscard]] UserPrompts::SaveFileAnswer answerOf(const std::filesystem::path& file)
{
    UserPrompts::SaveFileAnswer answer;
    answer.file      = file;
    answer.directory = file.parent_path();
    return answer;
}

/// Questions of @p delegate, each of which runs @p during first, as its event loop may.
class PromptsWithAnEventLoop final : public Gui::Test::ForwardingUserPrompts
{
public:
    PromptsWithAnEventLoop(UserPrompts& delegate, std::function<void()> during)
      : ForwardingUserPrompts(delegate), m_during(std::move(during))
    {
    }

    [[nodiscard]] bool askYesNo(QWidget* parent, const Question& question) override
    {
        m_during();
        return ForwardingUserPrompts::askYesNo(parent, question);
    }
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget*               parent,
                                                            const SaveFileRequest& request) override
    {
        std::optional<SaveFileAnswer> answer = ForwardingUserPrompts::askSaveFile(parent, request);
        m_during();
        return answer;
    }

private:
    std::function<void()> m_during;
};

TEST_F(BugReportDialogTest, SaysWhereToReportAndWhatIsMadePublic)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    EXPECT_EQ(dialog->objectName(), QStringLiteral("bugReportDialog"));
    // bugreport.dlg.title.
    EXPECT_EQ(dialog->windowTitle(), QStringLiteral("Bug report"));
    EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog->headingLabel().text(),
              QStringLiteral("Please report bugs to the developers of QtRocket, with the text "
                             "below."));
    EXPECT_TRUE(dialog->headingLabel().font().bold());
    // bugreport.dlg.connectedInternet.
    EXPECT_EQ(dialog->addressLeadLabel().text(),
              QStringLiteral("To submit a bug online, include the text below at:"));
    EXPECT_EQ(dialog->addressLabel().text(), BuildInfo::issuesPageAddress());
    // bugreport.lbl.Theinformation, word for word, a point smaller.
    EXPECT_EQ(
        dialog->noticeLabel().text(),
        QStringLiteral("The information above may be included in a public bug report. Make "
                       "sure it does not contain any sensitive information you do not want to "
                       "be made public."));
    EXPECT_LT(QFontInfo(dialog->noticeLabel().font()).pixelSize(),
              QFontInfo(dialog->addressLeadLabel().font()).pixelSize());
    EXPECT_EQ(dialog->copyButton().text(), QStringLiteral("Copy to clipboard"));
    EXPECT_EQ(dialog->saveButton().text(), QStringLiteral("Save..."));
    EXPECT_EQ(dialog->closeButton().text(), QStringLiteral("Close"));
    EXPECT_TRUE(dialog->closeButton().isDefault());
}

TEST_F(BugReportDialogTest, AfterAnInternalErrorTheHeadingIsAnother)
{
    // bugreport.reportDialog.txt2's place.
    Gui::Test::ScriptedUserPrompts prompts;
    const BugReportDialog          dialog(shortReport(), Occasion::INTERNAL_ERROR, prompts, {});
    EXPECT_EQ(dialog.headingLabel().text(),
              QStringLiteral("Sorry for the bug. Please help to fix it by reporting it to the "
                             "developers of QtRocket, with the text below."));
}

TEST_F(BugReportDialogTest, EveryTextIsTranslated)
{
    const Gui::Test::InstalledMarkingTranslator translator;
    Gui::Test::ScriptedUserPrompts              prompts;
    const auto                                  dialog = makeDialog(prompts);
    const QStringList                           texts{
        dialog->windowTitle(),        dialog->headingLabel().text(),
        dialog->noticeLabel().text(), dialog->addressLeadLabel().text(),
        dialog->copyButton().text(),  dialog->saveButton().text(),
        dialog->closeButton().text(), BugReportDialog::heading(Occasion::INTERNAL_ERROR)};
    for (const QString& text : texts)
    {
        EXPECT_TRUE(text.startsWith(QChar(u'[')) && text.endsWith(QChar(u']')))
            << QtStrings::toUtf8(text);
    }
}

TEST_F(BugReportDialogTest, TheAddressIsATextToSelectAndNoLink)
{
    // As the About dialog's addresses (U-M5-7): nothing opens a browser.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    QLabel&                        label  = dialog->addressLabel();
    EXPECT_EQ(label.textFormat(), Qt::PlainText);
    EXPECT_EQ(label.textInteractionFlags(),
              Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    EXPECT_FALSE(label.openExternalLinks());
    dialog->show();
    QTest::mouseClick(&label, Qt::LeftButton);
    QTest::keySequence(&label, QKeySequence::SelectAll);
    EXPECT_EQ(label.selectedText(), BuildInfo::issuesPageAddress());
}

TEST_F(BugReportDialogTest, TheReportIsPlainTextWhateverAnErrorSays)
{
    // The message of an error may hold a text of a stranger's design.
    Guard::Failure failure;
    failure.message = QtStrings::fromUtf8(Gui::Test::pictureName());
    Gui::Test::ScriptedUserPrompts   prompts;
    bool                             shown = false;
    const Gui::Test::NextModalDialog close([&shown, &failure](QWidget& widget) {
        auto* const dialog = qobject_cast<BugReportDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        shown = dialog->reportText().contains(QStringLiteral("Message: ") + failure.message);
        EXPECT_EQ(Gui::Test::textsThatLoad(*dialog), QStringList());
        dialog->close();
    });
    BugReportDialog::showDialog(nullptr, prompts, failure);
    EXPECT_TRUE(shown);
}

TEST_F(BugReportDialogTest, TheUserWritesWhereTheDescriptionBegins)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    EXPECT_FALSE(dialog->reportEdit().isReadOnly());
    EXPECT_EQ(dialog->focusWidget(), &dialog->reportEdit());
    EXPECT_EQ(dialog->reportText(), shortReport().text);

    // Return is a new line, not the default button.
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));
    QTest::keyClick(&dialog->reportEdit(), Qt::Key_Return);
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("It broke"));
    // Tab goes on to the buttons and leaves the text alone.
    QTest::keyClick(&dialog->reportEdit(), Qt::Key_Tab);
    EXPECT_EQ(dialog->focusWidget(), &dialog->copyButton());
    EXPECT_TRUE(dialog->isVisible());
    EXPECT_EQ(dialog->reportText(),
              QStringLiteral("What happened?\n1. Undo\nIt broke\n2. \nQt: 6.12.1\n"));
}

TEST_F(BugReportDialogTest, OpensWithTheReportAsLargeAsJavas)
{
    // scrollPane.setPreferredSize(600, 400). The offscreen screen, 800 x 800, has room for it.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    EXPECT_GE(dialog->reportEdit().width(), BugReportEdit::kPreferredWidth);
    EXPECT_GE(dialog->reportEdit().height(), BugReportEdit::kPreferredHeight);
}

TEST_F(BugReportDialogTest, CanBeMadeSmallerWithItsButtonsInSight)
{
    // A laptop of 1366 x 768 at 150 % has 512 pixels, the panel and the title bar among them. Java
    // sets a preferred size alone.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    dialog->resize(dialog->width(), 400);
    EXPECT_EQ(dialog->height(), 400);
    for (const QPushButton* const button :
         {&dialog->copyButton(), &dialog->saveButton(), &dialog->closeButton()})
    {
        const QRect place(button->mapTo(dialog.get(), QPoint(0, 0)), button->size());
        EXPECT_TRUE(dialog->rect().contains(place)) << button->text().toStdString();
    }
    EXPECT_GT(dialog->reportEdit().viewport()->height(), 0);
}

TEST_F(BugReportDialogTest, OpensNoLargerThanTheScreenHasRoomFor)
{
    const QSize wanted(622, 582);
    EXPECT_EQ(BugReportDialog::openingSize(wanted, QSize(1920, 1040)), wanted);
    EXPECT_EQ(BugReportDialog::openingSize(wanted, QSize(960, 500)),
              QSize(622, 500 - BugReportDialog::kFrameHeight));
    EXPECT_EQ(BugReportDialog::openingSize(wanted, QSize(600, 1000)), QSize(600, 582));
}

TEST_F(BugReportDialogTest, ALongReportOpensAtItsTopWithTheTextCursorInSight)
{
    // What is asked of the user stands above the text cursor.
    BugReportText::Report report = shortReport();
    report.text += QStringLiteral("a line\n").repeated(200);
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts, report);
    dialog->show();
    const QPlainTextEdit& edit = dialog->reportEdit();
    EXPECT_GT(edit.verticalScrollBar()->maximum(), 0);
    EXPECT_EQ(edit.verticalScrollBar()->value(), 0);
    EXPECT_EQ(edit.textCursor().position(), static_cast<int>(report.descriptionPosition));
    EXPECT_TRUE(edit.viewport()->rect().contains(edit.cursorRect()));
}

TEST_F(BugReportDialogTest, EveryLineCanBeRemoved)
{
    // OpenRocket bug 266: nothing asks the user to leave what identifies him in the report.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    QTest::keySequence(&dialog->reportEdit(), QKeySequence::SelectAll);
    QTest::keyClick(&dialog->reportEdit(), Qt::Key_Delete);
    EXPECT_EQ(dialog->reportText(), QString());
}

/// Signs beyond ASCII, a no-break space among them.
[[nodiscard]] QString foreignSigns()
{
    return QStringLiteral("M\u00FCller\u00A0\u2013 \U0001F680");
}

TEST_F(BugReportDialogTest, CopiesExactlyWhatStandsInTheReport)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->reportEdit().insertPlainText(foreignSigns());
    dialog->copyButton().click();
    EXPECT_EQ(takeClipboardText(), QStringLiteral("What happened?\n1. ") + foreignSigns() +
                                       QStringLiteral("\n2. \nQt: 6.12.1\n"));
}

TEST_F(BugReportDialogTest, SavesExactlyWhatStandsInTheReportAsUtf8)
{
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts, shortReport(), directory.path());
    dialog->reportEdit().insertPlainText(foreignSigns());

    // The extension is added to a name without it.
    prompts.answerSaveFile(answerOf(directory.resolve("my report")));
    dialog->saveButton().click();
    EXPECT_EQ(fileText(directory.resolve("my report.txt")),
              "What happened?\n1. M\xC3\xBCller\xC2\xA0\xE2\x80\x93 \xF0\x9F\x9A\x80\n2. \nQt: "
              "6.12.1\n");

    ASSERT_EQ(prompts.saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = prompts.saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Save bug report"));
    EXPECT_EQ(request.nameFilters, QStringList{QStringLiteral("Text files (*.txt)")});
    EXPECT_EQ(request.fileName, QStringLiteral("QtRocket bug report.txt"));
    EXPECT_EQ(request.directory, directory.path());
    EXPECT_TRUE(request.refuseIllegalNames);
    // No message says that all went well.
    EXPECT_EQ(prompts.prompts().size(), 1U);
}

TEST_F(BugReportDialogTest, ASaveThatIsCancelledOrOverwritesNothingWritesNothing)
{
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   file = directory.resolve("report.txt");
    ASSERT_TRUE(writeTextFile(file, "another report").has_value());
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->reportEdit().insertPlainText(QStringLiteral("Undo"));

    prompts.answerSaveFile(std::nullopt);
    dialog->saveButton().click();
    prompts.answerSaveFile(answerOf(file));
    prompts.answerOverwrite(false);
    dialog->saveButton().click();
    EXPECT_EQ(fileText(file), "another report");
    EXPECT_TRUE(dialog->hasUnkeptChanges());
    ASSERT_EQ(prompts.prompts().size(), 3U);
    EXPECT_EQ(prompts.prompts().back().kind, PromptKind::OVERWRITE);
    EXPECT_EQ(prompts.prompts().back().texts, QStringList{QStringLiteral("report.txt")});

    prompts.answerSaveFile(answerOf(file));
    prompts.answerOverwrite(true);
    dialog->saveButton().click();
    EXPECT_EQ(fileText(file), "What happened?\n1. Undo\n2. \nQt: 6.12.1\n");
    EXPECT_FALSE(dialog->hasUnkeptChanges());
}

TEST_F(BugReportDialogTest, AFileThatCannotBeWrittenIsToldAndTheReportStaysUnsaved)
{
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->reportEdit().insertPlainText(QStringLiteral("Undo"));
    prompts.answerSaveFile(answerOf(directory.resolve("missing") / "report.txt"));
    dialog->saveButton().click();

    ASSERT_EQ(prompts.prompts().size(), 2U);
    const Gui::Test::ScriptedUserPrompts::Prompt& message = prompts.prompts().back();
    EXPECT_EQ(message.kind, PromptKind::MESSAGE);
    // error.writing.title, error.writing.desc.
    EXPECT_EQ(message.title, QStringLiteral("Error writing file"));
    ASSERT_EQ(message.texts.size(), 3);
    EXPECT_EQ(message.texts.at(0), QStringLiteral("ERROR"));
    EXPECT_EQ(message.texts.at(1), QStringLiteral("An error occurred while writing to the file:"));
    EXPECT_FALSE(message.texts.at(2).isEmpty());
    EXPECT_TRUE(dialog->hasUnkeptChanges());
}

TEST_F(BugReportDialogTest, AReportThatWasNotChangedClosesWithoutAQuestion)
{
    // Whatever ends its lines: an error message is free text.
    BugReportText::Report report = shortReport();
    report.text += QStringLiteral("a\r\nb\rc\u2028d\u2029e\n");
    for (const HelpDialogClose how : kWaysToClose)
    {
        Gui::Test::ScriptedUserPrompts prompts;
        const auto                     dialog = makeDialog(prompts, report);
        dialog->show();
        EXPECT_TRUE(closes(*dialog, how));
        EXPECT_TRUE(prompts.prompts().empty());
    }
}

/// Expects @p prompts to have asked one question: whether to close and lose the changes.
void expectOnlyTheClosingQuestion(const Gui::Test::ScriptedUserPrompts& prompts)
{
    ASSERT_EQ(prompts.prompts().size(), 1U);
    const Gui::Test::ScriptedUserPrompts::Prompt& question = prompts.prompts().front();
    EXPECT_EQ(question.kind, PromptKind::YES_NO);
    EXPECT_EQ(question.title, QStringLiteral("Close bug report"));
    EXPECT_EQ(question.texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("Your changes to the bug report will be lost when it "
                                          "closes. Close it anyway?")}));
}

/// Expects a report the user wrote in to close in the way @p how only after a question answered
/// with Yes.
void expectAQuestionBeforeItCloses(HelpDialogClose how)
{
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));

    prompts.answerYesNo(false);
    EXPECT_FALSE(closes(*dialog, how));
    EXPECT_EQ(dialog->reportText(), QStringLiteral("What happened?\n1. Undo\n2. \nQt: 6.12.1\n"));
    expectOnlyTheClosingQuestion(prompts);

    prompts.answerYesNo(true);
    EXPECT_TRUE(closes(*dialog, how));
}

TEST_F(BugReportDialogTest, WhatTheUserWroteIsNotLostWithoutAQuestion)
{
    // OpenRocket closes at once, whatever was written.
    for (const HelpDialogClose how : kWaysToClose)
    {
        expectAQuestionBeforeItCloses(how);
    }
}

TEST_F(BugReportDialogTest, WhatWasCopiedSavedOrUndoneClosesWithoutAQuestion)
{
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    EXPECT_FALSE(dialog->hasUnkeptChanges());
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("a"));
    EXPECT_TRUE(dialog->hasUnkeptChanges());
    QTest::keySequence(&dialog->reportEdit(), QKeySequence::Undo);
    EXPECT_FALSE(dialog->hasUnkeptChanges());

    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("b"));
    dialog->copyButton().click();
    EXPECT_FALSE(dialog->hasUnkeptChanges());
    EXPECT_FALSE(takeClipboardText().isEmpty());

    // A change after the copy is no part of it.
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("c"));
    EXPECT_TRUE(dialog->hasUnkeptChanges());
    prompts.answerSaveFile(answerOf(directory.resolve("report.txt")));
    dialog->saveButton().click();
    EXPECT_FALSE(dialog->hasUnkeptChanges());
    dialog->show();
    EXPECT_TRUE(closes(*dialog, HelpDialogClose::ESCAPE));
    EXPECT_EQ(prompts.prompts().size(), 1U);
}

/// Selects and copies the address of the issues page in @p dialog, as a user does.
void copyTheAddress(const BugReportDialog& dialog)
{
    QLabel& address = dialog.addressLabel();
    QTest::mouseClick(&address, Qt::LeftButton);
    QTest::keySequence(&address, QKeySequence::SelectAll);
    QTest::keySequence(&address, QKeySequence::Copy);
    EXPECT_EQ(QGuiApplication::clipboard()->text(), BuildInfo::issuesPageAddress());
}

TEST_F(BugReportDialogTest, ACopiedReportIsLostOnceTheAddressIsCopied)
{
    // The window asks for both, and the clipboard holds one of them.
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));
    dialog->copyButton().click();
    copyTheAddress(*dialog);
    EXPECT_TRUE(dialog->hasUnkeptChanges());
    prompts.answerYesNo(false);
    EXPECT_FALSE(closes(*dialog, HelpDialogClose::CLOSE_BUTTON));
    expectOnlyTheClosingQuestion(prompts);

    // The other way round, the report is on the clipboard.
    dialog->copyButton().click();
    EXPECT_TRUE(closes(*dialog, HelpDialogClose::CLOSE_BUTTON));
    EXPECT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(takeClipboardText(), dialog->reportText());
}

TEST_F(BugReportDialogTest, ASavedReportAndOneThatWasNotChangedOutliveACopyOfTheAddress)
{
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    const auto                     dialog = makeDialog(prompts);
    dialog->show();
    dialog->copyButton().click();
    copyTheAddress(*dialog);
    EXPECT_FALSE(dialog->hasUnkeptChanges());

    QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));
    prompts.answerSaveFile(answerOf(directory.resolve("report.txt")));
    dialog->saveButton().click();
    dialog->copyButton().click();
    copyTheAddress(*dialog);
    EXPECT_FALSE(dialog->hasUnkeptChanges());
    EXPECT_FALSE(takeClipboardText().isEmpty());
}

/// The two buttons that ask a question.
enum class AskingButton
{
    SAVE,
    CLOSE,
};

/// Writes into the report and clicks @p button; @p seen follows the window.
struct WriteAndClick
{
    AskingButton               button;
    QPointer<BugReportDialog>* seen;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<BugReportDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        *seen = dialog;
        QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));
        (button == AskingButton::SAVE ? dialog->saveButton() : dialog->closeButton()).click();
    }
};

/// Expects the report to go with its parent, which the question of @p button, answered by
/// @p script, destroys.
void expectTheReportToGoWithItsParent(AskingButton button, UserPrompts& script)
{
    auto                             window = std::make_unique<QWidget>();
    PromptsWithAnEventLoop           prompts(script, [&window] { window.reset(); });
    QPointer<BugReportDialog>        dialog;
    const Gui::Test::NextModalDialog edit{WriteAndClick{.button = button, .seen = &dialog}};
    BugReportDialog::showDialog(window.get(), prompts, Guard::Failure());
    EXPECT_TRUE(edit.acted());
    EXPECT_TRUE(dialog.isNull());
    EXPECT_EQ(window, nullptr);
}

TEST_F(BugReportDialogTest, AWindowThatGoesDuringAQuestionTakesTheReportAlong)
{
    // A question runs an event loop, in which the window of the report's parent may be destroyed.
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts script;
    script.answerSaveFile(answerOf(directory.resolve("report.txt")));
    expectTheReportToGoWithItsParent(AskingButton::SAVE, script);
    EXPECT_FALSE(std::filesystem::exists(directory.resolve("report.txt")));
    script.answerYesNo(true);
    expectTheReportToGoWithItsParent(AskingButton::CLOSE, script);
}

/// What a window of the report says, and over which one it is.
struct ShownReport
{
    const QWidget* parent = nullptr;
    QString        heading;
    QString        report;
};

/// Reads the window of a report into @p shown, clicks "Save..." when @p save says so, and closes
/// it.
struct ReadAndClose
{
    ShownReport* shown;
    bool         save = false;

    void operator()(QWidget& widget) const
    {
        const auto* const dialog = qobject_cast<BugReportDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        shown->parent  = dialog->parentWidget();
        shown->heading = dialog->headingLabel().text();
        shown->report  = dialog->reportText();
        if (save)
        {
            dialog->saveButton().click();
        }
        widget.close();
    }
};

TEST_F(BugReportDialogTest, FromTheHelpMenuItKnowsTheServicesFactsAndTheErrorsSinceTheStart)
{
    const QtRocket::Test::TempDir directory;
    Gui::Test::TestGuiServices    services;
    services.preferences().setDefaultDirectory(directory.path());
    services.startupData().motorDatabaseVersion = 20261231;
    {
        const Gui::Test::RecordingGuardHook hook;
        Guard::reportErrorCondition(QStringLiteral("Image not found"));
    }
    services.prompts().answerSaveFile(std::nullopt);

    QWidget                          window;
    ShownReport                      shown;
    const Gui::Test::NextModalDialog close{ReadAndClose{.shown = &shown, .save = true}};
    BugReportDialog::showDialog(&window, services.services());
    EXPECT_EQ(shown.parent, &window);
    EXPECT_EQ(shown.heading, BugReportDialog::heading(Occasion::HELP_MENU));
    EXPECT_TRUE(shown.report.contains(
        QStringLiteral("\nPlease describe what you did and what happened:\n")));
    EXPECT_TRUE(shown.report.contains(QStringLiteral("\nMotor database version: 20261231\n")));
    EXPECT_TRUE(shown.report.contains(QStringLiteral("\nMessage: Image not found\n")));
    // "Save..." starts in the directory of the preferences.
    ASSERT_EQ(services.prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(services.prompts().saveFileRequests().front().directory, directory.path());
}

/// The facts of a program whose version is a word.
[[nodiscard]] SystemInformation unusualInformation()
{
    SystemInformation information;
    information.version = QStringLiteral("unusual");
    return information;
}

TEST_F(BugReportDialogTest, AfterAnInternalErrorItKnowsTheErrorAndThePromptsFacts)
{
    Gui::Test::ScriptedUserPrompts prompts;
    prompts.setSystemInformationSource(&unusualInformation);
    Guard::Failure failure;
    failure.message = QStringLiteral("boom");
    failure.context = QStringLiteral("Delete");

    QWidget                          errorDialog;
    ShownReport                      shown;
    const Gui::Test::NextModalDialog close{ReadAndClose{.shown = &shown}};
    BugReportDialog::showDialog(&errorDialog, prompts, failure);
    EXPECT_EQ(shown.parent, &errorDialog);
    EXPECT_EQ(shown.heading, BugReportDialog::heading(Occasion::INTERNAL_ERROR));
    EXPECT_TRUE(shown.report.contains(QStringLiteral("when the error occurred:\n")));
    EXPECT_TRUE(shown.report.contains(QStringLiteral("\nMessage: boom\nIn: Delete\n")));
    EXPECT_TRUE(shown.report.contains(QStringLiteral("\nQtRocket version: unusual\n")));
}

}  // namespace

}  // namespace QtRocket::Gui
