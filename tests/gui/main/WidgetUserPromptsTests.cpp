#include "QtRocket/gui/main/WidgetUserPrompts.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QChar>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QRect>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTimer>
#include <QVariant>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "NextModalDialog.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/configdialog/RocketConfig.h"
#include "QtRocket/gui/dialogs/BugReportDialog.h"
#include "QtRocket/gui/dialogs/CaptureDesignViewDialog.h"
#include "QtRocket/gui/dialogs/CustomMaterialDialog.h"
#include "QtRocket/gui/dialogs/DecalNotFoundDialog.h"
#include "QtRocket/gui/dialogs/DeploymentSelectionDialog.h"
#include "QtRocket/gui/dialogs/DetailDialog.h"
#include "QtRocket/gui/dialogs/EditDecalDialog.h"
#include "QtRocket/gui/dialogs/ErrorWarningDialog.h"
#include "QtRocket/gui/dialogs/ExportDecalSelectionDialog.h"
#include "QtRocket/gui/dialogs/IgnitionSelectionDialog.h"
#include "QtRocket/gui/dialogs/InternalErrorDialog.h"
#include "QtRocket/gui/dialogs/MessageList.h"
#include "QtRocket/gui/dialogs/OptionDialog.h"
#include "QtRocket/gui/dialogs/RenameConfigDialog.h"
#include "QtRocket/gui/dialogs/SaveDesignInfoDialog.h"
#include "QtRocket/gui/dialogs/ScaleDialog.h"
#include "QtRocket/gui/dialogs/SeparationSelectionDialog.h"
#include "QtRocket/gui/dialogs/StorageOptionsDialog.h"
#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"
#include "QtRocket/gui/dialogs/TextureCreationDialog.h"
#include "QtRocket/gui/dialogs/WarningDialog.h"
#include "QtRocket/gui/dialogs/simulation/CsvOptionsDialog.h"
#include "QtRocket/gui/settings/CsvOptionPreferences.h"
#include "QtRocket/gui/util/CsvOptionValues.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SystemInformation.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/CsvOptionPanel.h"
#include "QtRocket/gui/widgets/DescriptionArea.h"
#include "QtRocket/gui/widgets/StyledLabel.h"
#include "QtRocket/material/Material.h"
#include "QtRocket/material/MaterialGroup.h"
#include "QtRocket/motor/IgnitionEvent.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/DeploymentConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/StageSeparationConfiguration.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "document/TestAttachments.h"
#include "widgets/WidgetTestSupport.h"

// The dialogs are shown (offscreen) and answered by NextModalDialog from their own event loop.

namespace QtRocket::Gui
{

namespace
{

using WidgetUserPromptsTest = Test::GuiTest;
using SaveChangesAnswer     = UserPrompts::SaveChangesAnswer;

/// What the "Design not saved" question looked like.
struct SaveQuestion
{
    QString                      title;
    QString                      text;
    Qt::TextFormat               format = Qt::AutoText;
    QMessageBox::StandardButtons buttons;
    QMessageBox::StandardButton  defaultButton = QMessageBox::NoButton;
    bool                         qtDialog      = false;
};

/// Records the "Design not saved" question and clicks @p button (Esc for NoButton).
struct AnswerSaveQuestion
{
    QMessageBox::StandardButton button;
    SaveQuestion*               seen;

    void operator()(QWidget& widget) const
    {
        auto* const box = qobject_cast<QMessageBox*>(&widget);
        ASSERT_NE(box, nullptr);
        seen->title    = box->windowTitle();
        seen->text     = box->text();
        seen->format   = box->textFormat();
        seen->buttons  = box->standardButtons();
        seen->qtDialog = box->testOption(QMessageBox::Option::DontUseNativeDialog);
        if (box->defaultButton() != nullptr)
        {
            seen->defaultButton = box->standardButton(box->defaultButton());
        }
        if (button == QMessageBox::NoButton)
        {
            box->reject();
            return;
        }
        box->button(button)->click();
    }
};

/// Records the message lines and the title of the message dialog and closes it.
struct CloseMessage
{
    QStringList* lines;
    QString*     title;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<DetailDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        *lines = dialog->messageLines();
        *title = dialog->windowTitle();
        EXPECT_EQ(dialog->detailsView(), nullptr);
        dialog->buttonBox()->button(QDialogButtonBox::Ok)->click();
    }
};

/// Clicks "Continue" in the internal error dialog.
struct ClickContinue
{
    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->continueButton()->click();
    }
};

/// The answer to "Design not saved" when the user clicks @p button, and what the question
/// looked like.
[[nodiscard]] SaveChangesAnswer askToSave(QMessageBox::StandardButton button, SaveQuestion& seen)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog answer(AnswerSaveQuestion{.button = button, .seen = &seen});
    return prompts.askSaveChanges(nullptr, QStringLiteral("Rocket"));
}

TEST_F(WidgetUserPromptsTest, AsksBasicFramesQuestionWhetherToSaveTheDesign)
{
    SaveQuestion seen;
    EXPECT_EQ(askToSave(QMessageBox::Yes, seen), SaveChangesAnswer::SAVE);
#ifdef __APPLE__
    // A QMessageBox drops its title on macOS (Apple's guidelines: QMessageBox::setWindowTitle()).
    EXPECT_TRUE(seen.title.isEmpty());
#else
    EXPECT_EQ(seen.title, QStringLiteral("Design not saved"));
#endif
    EXPECT_EQ(seen.text,
              QStringLiteral("Design 'Rocket' has not been saved.  Do you want to save it?"));
    EXPECT_EQ(seen.format, Qt::PlainText);
    EXPECT_EQ(seen.buttons, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    EXPECT_EQ(seen.defaultButton, QMessageBox::Yes);
    // Never a platform theme's native message box, which would show the name as rich text.
    EXPECT_TRUE(seen.qtDialog);
}

TEST_F(WidgetUserPromptsTest, NoDiscardsAndCancelOrEscCancels)
{
    SaveQuestion seen;
    EXPECT_EQ(askToSave(QMessageBox::No, seen), SaveChangesAnswer::DISCARD);
    EXPECT_EQ(askToSave(QMessageBox::Cancel, seen), SaveChangesAnswer::CANCEL);
    EXPECT_EQ(askToSave(QMessageBox::NoButton, seen), SaveChangesAnswer::CANCEL);
}

TEST_F(WidgetUserPromptsTest, TheDesignsNameIsPlainText)
{
    EXPECT_EQ(WidgetUserPrompts::saveChangesText(QStringLiteral("<b>Mars</b>")),
              QStringLiteral("Design '<b>Mars</b>' has not been saved.  Do you want to save it?"));
}

TEST_F(WidgetUserPromptsTest, ShowsAMessageWithItsLines)
{
    WidgetUserPrompts                prompts;
    QStringList                      lines;
    QString                          title;
    const Gui::Test::NextModalDialog close(CloseMessage{.lines = &lines, .title = &title});
    prompts.showMessage(nullptr, {.severity = UserPrompts::Severity::WARNING,
                                  .title    = QStringLiteral("Design not saved"),
                                  .lines    = {QStringLiteral("first"), QStringLiteral("second")}});
    EXPECT_EQ(title, QStringLiteral("Design not saved"));
    EXPECT_EQ(lines, (QStringList{QStringLiteral("first"), QStringLiteral("second")}));
}

TEST_F(WidgetUserPromptsTest, ShowsTheInternalErrorDialog)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog close{ClickContinue{}};
    Guard::Failure                   failure;
    failure.kind    = Guard::Failure::Kind::EXCEPTION;
    failure.message = QStringLiteral("boom");
    EXPECT_EQ(prompts.showInternalError(nullptr, failure),
              UserPrompts::InternalErrorAnswer::CONTINUE);
}

/// Facts of a program whose version is a word.
[[nodiscard]] SystemInformation unusualInformation()
{
    SystemInformation information;
    information.version = QStringLiteral("unusual");
    return information;
}

/// Answers QtRocket's own question with Yes and No by clicking @p button.
struct ClickQuestion
{
    QDialogButtonBox::StandardButton button;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<OptionDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->buttonBox()->button(button)->click();
    }
};

/// Writes a line into the Bug report window, closes it with Escape, says No to the question and
/// closes it again with Yes; the report goes to @p report.
struct WriteAndCloseReport
{
    QString* report;

    void operator()(QWidget& widget) const
    {
        const QPointer<BugReportDialog> dialog(qobject_cast<BugReportDialog*>(&widget));
        ASSERT_FALSE(dialog.isNull());
        *report = dialog->reportText();
        QTest::keyClicks(&dialog->reportEdit(), QStringLiteral("Undo"));
        {
            const Gui::Test::NextModalDialog no{ClickQuestion{.button = QDialogButtonBox::No}};
            QTest::keyClick(&dialog->reportEdit(), Qt::Key_Escape);
        }
        EXPECT_TRUE(dialog->isVisible());
        const Gui::Test::NextModalDialog yes{ClickQuestion{.button = QDialogButtonBox::Yes}};
        QTest::keyClick(&dialog->reportEdit(), Qt::Key_Escape);
        EXPECT_FALSE(dialog->isVisible());
    }
};

TEST_F(WidgetUserPromptsTest, TheReportOfAnInternalErrorHasThePromptsFactsAndQuestions)
{
    WidgetUserPrompts prompts;
    prompts.setSystemInformationSource(&unusualInformation);
    QString                          report;
    const Gui::Test::NextModalDialog answer([&report](QWidget& widget) {
        auto* const dialog = qobject_cast<InternalErrorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        const Gui::Test::NextModalDialog write{WriteAndCloseReport{.report = &report}};
        dialog->bugReportButton()->click();
        EXPECT_TRUE(dialog->isVisible());
        dialog->quitButton()->click();
    });
    Guard::Failure                   failure;
    failure.message = QStringLiteral("boom");
    EXPECT_EQ(prompts.showInternalError(nullptr, failure), UserPrompts::InternalErrorAnswer::QUIT);
    EXPECT_TRUE(report.contains(QStringLiteral("\nMessage: boom\n")));
    EXPECT_TRUE(report.contains(QStringLiteral("\nQtRocket version: unusual\n")));
}

/// What the "Save Design Info" dialog looked like when it was shown.
struct DesignInformationSeen
{
    QString        title;
    const QWidget* parent = nullptr;
    bool           modal  = false;
    QString        designName;
};

/// Records the "Save Design Info" dialog, types the designer "Ann" and clicks OK (@p cancel:
/// Cancel).
struct AnswerDesignInformation
{
    bool                   cancel;
    DesignInformationSeen* seen;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<SaveDesignInfoDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        seen->title      = dialog->windowTitle();
        seen->parent     = dialog->parentWidget();
        seen->modal      = dialog->isModal();
        seen->designName = dialog->panel().nameField().text();
        QTest::keyClicks(&dialog->panel().designerArea(), QStringLiteral("Ann"));
        if (cancel)
        {
            dialog->cancelButton().click();
        }
        else
        {
            dialog->okButton().click();
        }
    }
};

TEST_F(WidgetUserPromptsTest, TheDesignInformationIsTheSaveDesignInfoDialog)
{
    // BasicFrame.showSaveRocketInfoDialog(): SaveDesignInfoPanel in a modal dialog, editing the
    // rocket in place; the design name shown (the user's decision R3-1).
    const Gui::Test::ConfigDialogServices     services;
    WidgetUserPrompts                         prompts;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    document->getRocket().setName("Mars");
    QWidget                          parent;
    DesignInformationSeen            seen;
    const Gui::Test::NextModalDialog answer{
        AnswerDesignInformation{.cancel = false, .seen = &seen}};
    prompts.editDesignInformation(&parent, services.services(), *document);
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(seen.title, QStringLiteral("Save Design Info"));
    EXPECT_EQ(seen.parent, &parent);
    EXPECT_TRUE(seen.modal);
    EXPECT_EQ(seen.designName, QStringLiteral("Mars"));
    EXPECT_EQ(document->getRocket().getDesigner(), "Ann");
    EXPECT_TRUE(services.prompts().prompts().empty());
}

TEST_F(WidgetUserPromptsTest, ACancelledDesignInformationKeepsItsEdits)
{
    // The user's decision R3-3: the Save As that asks goes on, and the edits stay (Java's Cancel
    // undoes nothing).
    Gui::Test::ConfigDialogServices           services;
    WidgetUserPrompts                         prompts;
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    services.prompts().answerDiscardChanges({.discard = true, .doNotAskAgain = false});
    DesignInformationSeen            seen;
    const Gui::Test::NextModalDialog answer{AnswerDesignInformation{.cancel = true, .seen = &seen}};
    prompts.editDesignInformation(nullptr, services.services(), *document);
    EXPECT_TRUE(answer.acted());
    EXPECT_EQ(seen.parent, nullptr);
    EXPECT_EQ(document->getRocket().getDesigner(), "Ann");
    ASSERT_EQ(services.prompts().prompts().size(), 1U);
    EXPECT_EQ(services.prompts().prompts().front().kind,
              Gui::Test::ScriptedUserPrompts::Kind::DISCARD_CHANGES);
}

/// What an OptionDialog question looked like.
struct OptionQuestion
{
    QString     objectName;
    QString     title;
    QStringList lines;
    QStringList options;
    QString     initial;
    bool        icon = false;
    QString     check;
    QString     note;
};

/// Records the OptionDialog question, ticks its check box when @p tick, and
/// answers with the standard option @p standard, or else the option whose text
/// is @p text, or else Esc.
struct AnswerOption
{
    QDialogButtonBox::StandardButton standard = QDialogButtonBox::NoButton;
    QString                          text;
    bool                             tick = false;
    OptionQuestion*                  seen = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<OptionDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            record(*dialog);
        }
        if (tick)
        {
            auto* const box = dialog->findChild<QCheckBox*>();
            ASSERT_NE(box, nullptr);
            box->click();
        }
        if (standard != QDialogButtonBox::NoButton)
        {
            dialog->buttonBox()->button(standard)->click();
            return;
        }
        for (QAbstractButton* const option : dialog->buttonBox()->buttons())
        {
            if (!text.isEmpty() && option->text() == text)
            {
                option->click();
                return;
            }
        }
        QTest::keyClick(dialog, Qt::Key_Escape);
    }

    void record(const OptionDialog& dialog) const
    {
        seen->objectName = dialog.objectName();
        seen->title      = dialog.windowTitle();
        seen->lines      = dialog.messageLines();
        seen->icon       = !dialog.iconLabel()->pixmap().isNull();
        for (const QAbstractButton* const option : dialog.buttonBox()->buttons())
        {
            seen->options.append(option->text());
            if (const auto* const push = qobject_cast<const QPushButton*>(option);
                push != nullptr && push->isDefault())
            {
                seen->initial = option->text();
            }
        }
        seen->options.sort();
        if (const auto* const box = dialog.findChild<QCheckBox*>(); box != nullptr)
        {
            seen->check = box->text();
        }
        if (const auto* const note = dialog.findChild<StyledLabel*>(QStringLiteral("note"));
            note != nullptr)
        {
            seen->note = note->text();
        }
    }
};

/// The text of the standard option @p button.
[[nodiscard]] QString optionText(QDialogButtonBox::StandardButton button)
{
    const QDialogButtonBox box(button);
    return box.button(button)->text();
}

/// The texts of the standard options @p first and @p second, sorted.
[[nodiscard]] QStringList optionTexts(QDialogButtonBox::StandardButton first,
                                      QDialogButtonBox::StandardButton second)
{
    QStringList texts{optionText(first), optionText(second)};
    texts.sort();
    return texts;
}

TEST_F(WidgetUserPromptsTest, AsksForTheInsertPositionOfAComponent)
{
    WidgetUserPrompts                 prompts;
    OptionQuestion                    seen;
    UserPrompts::InsertPositionAnswer answer;
    {
        const Gui::Test::NextModalDialog choose(
            AnswerOption{.standard = QDialogButtonBox::NoButton,
                         .text     = QStringLiteral("Add to the end"),
                         .tick     = true,
                         .seen     = &seen});
        answer =
            prompts.askInsertPosition(nullptr, UserPrompts::InsertPositionQuestion::BODY_COMPONENT);
    }
    EXPECT_EQ(answer.position, UserPrompts::InsertPosition::ADD_TO_END);
    EXPECT_TRUE(answer.doNotAskAgain);
    // ComponentAddButtons.askPosition(): QUESTION_MESSAGE, the options with
    // "Insert here" first.
    EXPECT_EQ(seen.objectName, QStringLiteral("insertPositionQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Select component position"));
    EXPECT_EQ(seen.lines, QStringList{QStringLiteral(
                              "Insert the component after the current component or as the last "
                              "component?")});
    EXPECT_EQ(seen.options, (QStringList{QStringLiteral("Add to the end"), QStringLiteral("Cancel"),
                                         QStringLiteral("Insert here")}));
    EXPECT_EQ(seen.initial, QStringLiteral("Insert here"));
    EXPECT_TRUE(seen.icon);
    EXPECT_EQ(seen.check, QStringLiteral("Do not ask me again"));
    EXPECT_EQ(seen.note,
              QStringLiteral("You can change the default operation in the preferences."));
}

TEST_F(WidgetUserPromptsTest, AsksForTheInsertPositionOfAStage)
{
    WidgetUserPrompts prompts;
    OptionQuestion    seen;
    {
        const Gui::Test::NextModalDialog choose(AnswerOption{.standard = QDialogButtonBox::NoButton,
                                                             .text = QStringLiteral("Insert here"),
                                                             .tick = false,
                                                             .seen = &seen});
        const UserPrompts::InsertPositionAnswer answer =
            prompts.askInsertPosition(nullptr, UserPrompts::InsertPositionQuestion::STAGE);
        EXPECT_EQ(answer.position, UserPrompts::InsertPosition::INSERT_HERE);
        EXPECT_FALSE(answer.doNotAskAgain);
    }
    EXPECT_EQ(seen.title, QStringLiteral("Select stage position"));
    EXPECT_EQ(seen.lines, QStringList{QStringLiteral(
                              "Insert the stage after the current stage or as the last stage?")});
    {
        const Gui::Test::NextModalDialog cancel(AnswerOption{.standard = QDialogButtonBox::NoButton,
                                                             .text     = QStringLiteral("Cancel"),
                                                             .tick     = false,
                                                             .seen     = nullptr});
        EXPECT_EQ(
            prompts.askInsertPosition(nullptr, UserPrompts::InsertPositionQuestion::STAGE).position,
            UserPrompts::InsertPosition::CANCEL);
    }
    // Closing the dialog cancels (JOptionPane.CLOSED_OPTION); the box is still
    // told.
    const Gui::Test::NextModalDialog        close(AnswerOption{
        .standard = QDialogButtonBox::NoButton, .text = QString(), .tick = true, .seen = nullptr});
    const UserPrompts::InsertPositionAnswer closed =
        prompts.askInsertPosition(nullptr, UserPrompts::InsertPositionQuestion::STAGE);
    EXPECT_EQ(closed.position, UserPrompts::InsertPosition::CANCEL);
    EXPECT_TRUE(closed.doNotAskAgain);
}

/// The question whether to discard @p question's changes, answered by @p
/// answer.
[[nodiscard]] UserPrompts::DiscardAnswer askToDiscard(UserPrompts::DiscardQuestion question,
                                                      const AnswerOption&          answer)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog respond(answer);
    return prompts.askDiscardChanges(nullptr, question);
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToDiscardTheChangesToAComponent)
{
    OptionQuestion                   seen;
    const UserPrompts::DiscardAnswer yes = askToDiscard(
        UserPrompts::DiscardQuestion::COMPONENT_CHANGES,
        AnswerOption{
            .standard = QDialogButtonBox::Yes, .text = QString(), .tick = false, .seen = &seen});
    EXPECT_TRUE(yes.discard);
    EXPECT_FALSE(yes.doNotAskAgain);
    // RocketComponentConfig: JOptionPane.showConfirmDialog(YES_NO_OPTION,
    // WARNING_MESSAGE).
    EXPECT_EQ(seen.objectName, QStringLiteral("discardChangesQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Cancel operation"));
    EXPECT_EQ(seen.lines, QStringList{QStringLiteral(
                              "<html>Are you sure you want to <b>discard</b> your <b>changes</b> "
                              "to this component?</html>")});
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Yes, QDialogButtonBox::No));
    EXPECT_EQ(seen.initial, optionText(QDialogButtonBox::Yes));
    EXPECT_EQ(seen.check, QStringLiteral("Don't ask me again"));
    EXPECT_TRUE(seen.icon);

    // The box is told whatever the answer (OpenRocket stores it as soon as it is
    // ticked).
    const UserPrompts::DiscardAnswer no = askToDiscard(
        UserPrompts::DiscardQuestion::COMPONENT_CHANGES,
        AnswerOption{
            .standard = QDialogButtonBox::No, .text = QString(), .tick = true, .seen = nullptr});
    EXPECT_FALSE(no.discard);
    EXPECT_TRUE(no.doNotAskAgain);
    const UserPrompts::DiscardAnswer closed =
        askToDiscard(UserPrompts::DiscardQuestion::COMPONENT_CHANGES, AnswerOption{});
    EXPECT_FALSE(closed.discard);
    EXPECT_FALSE(closed.doNotAskAgain);
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToUndoAddingAComponentOrToDiscardThePreferences)
{
    OptionQuestion added;
    EXPECT_TRUE(askToDiscard(UserPrompts::DiscardQuestion::COMPONENT_ADDITION,
                             AnswerOption{.standard = QDialogButtonBox::Yes,
                                          .text     = QString(),
                                          .tick     = false,
                                          .seen     = &added})
                    .discard);
    EXPECT_EQ(added.title, QStringLiteral("Cancel operation"));
    EXPECT_EQ(added.lines, QStringList{QStringLiteral("<html>Are you sure you want to <b>undo "
                                                      "adding</b> this component?</html>")});

    OptionQuestion preferences;
    EXPECT_TRUE(askToDiscard(UserPrompts::DiscardQuestion::PREFERENCE_CHANGES,
                             AnswerOption{.standard = QDialogButtonBox::Yes,
                                          .text     = QString(),
                                          .tick     = false,
                                          .seen     = &preferences})
                    .discard);
    EXPECT_EQ(preferences.title, QStringLiteral("Discard Preference Changes"));
    EXPECT_EQ(preferences.lines,
              QStringList{QStringLiteral("<html>Are you sure you want to <b>discard the "
                                         "preference changes</b>?</html>")});
    EXPECT_EQ(preferences.check, QStringLiteral("Don't ask me again"));
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToDiscardTheChangesToASimulationOrToUndoAddingIt)
{
    // SimulationConfigDialog.createCancelOperationContent(): YES_NO_OPTION, WARNING_MESSAGE.
    OptionQuestion changes;
    EXPECT_TRUE(askToDiscard(UserPrompts::DiscardQuestion::SIMULATION_CHANGES,
                             AnswerOption{.standard = QDialogButtonBox::Yes,
                                          .text     = QString(),
                                          .tick     = true,
                                          .seen     = &changes})
                    .doNotAskAgain);
    EXPECT_EQ(changes.objectName, QStringLiteral("discardChangesQuestion"));
    EXPECT_EQ(changes.title, QStringLiteral("Cancel operation"));
    EXPECT_EQ(changes.lines,
              QStringList{QStringLiteral("<html>Are you sure you want to <b>discard</b> your "
                                         "<b>changes</b> to this simulation?</html>")});
    EXPECT_EQ(changes.options, optionTexts(QDialogButtonBox::Yes, QDialogButtonBox::No));
    EXPECT_EQ(changes.check, QStringLiteral("Don't ask me again"));
    EXPECT_TRUE(changes.icon);

    OptionQuestion added;
    EXPECT_FALSE(
        askToDiscard(
            UserPrompts::DiscardQuestion::SIMULATION_ADDITION,
            AnswerOption{
                .standard = QDialogButtonBox::No, .text = QString(), .tick = false, .seen = &added})
            .discard);
    EXPECT_EQ(added.title, QStringLiteral("Cancel operation"));
    EXPECT_EQ(added.lines, QStringList{QStringLiteral("<html>Are you sure you want to <b>undo "
                                                      "adding</b> this simulation?</html>")});
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToDeleteTheSimulations)
{
    WidgetUserPrompts                    prompts;
    OptionQuestion                       seen;
    UserPrompts::DeleteSimulationsAnswer answer;
    {
        const Gui::Test::NextModalDialog choose(AnswerOption{
            .standard = QDialogButtonBox::Ok, .text = QString(), .tick = true, .seen = &seen});
        answer = prompts.askDeleteSimulations(nullptr, 2);
    }
    EXPECT_TRUE(answer.confirmed);
    EXPECT_TRUE(answer.doNotAskAgain);
    // SimulationPanel.verifyDeleteSimulation(): OK_CANCEL_OPTION, WARNING_MESSAGE, the message
    // with an empty line under it, then the box and the note.
    EXPECT_EQ(seen.objectName, QStringLiteral("deleteSimulationsQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Delete simulations"));
    EXPECT_EQ(seen.lines,
              (QStringList{QStringLiteral("Delete the selected simulations?"), QString()}));
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Ok, QDialogButtonBox::Cancel));
    EXPECT_EQ(seen.initial, optionText(QDialogButtonBox::Ok));
    EXPECT_TRUE(seen.icon);
    EXPECT_EQ(seen.check, QStringLiteral("Do not ask me again"));
    EXPECT_EQ(seen.note,
              QStringLiteral("You can change the default operation in the preferences."));

    {
        const Gui::Test::NextModalDialog cancel(AnswerOption{.standard = QDialogButtonBox::Cancel,
                                                             .text     = QString(),
                                                             .tick     = false,
                                                             .seen     = nullptr});
        EXPECT_EQ(
            prompts.askDeleteSimulations(nullptr, 1),
            (UserPrompts::DeleteSimulationsAnswer{.confirmed = false, .doNotAskAgain = false}));
    }
    // Closing it deletes nothing; the box is told whatever the answer.
    const Gui::Test::NextModalDialog close(AnswerOption{
        .standard = QDialogButtonBox::NoButton, .text = QString(), .tick = true, .seen = nullptr});
    EXPECT_EQ(prompts.askDeleteSimulations(nullptr, 1),
              (UserPrompts::DeleteSimulationsAnswer{.confirmed = false, .doNotAskAgain = true}));
}

/// What the colour dialog looked like.
struct ColorQuestion
{
    QString objectName;
    QString title;
    QColor  initial;
    bool    qtDialog = false;
    bool    alpha    = false;
};

/// What the colour dialog's user does.
enum class ColorAction
{
    /// Chooses the answer's colour and presses OK.
    CHOOSE,
    /// Presses OK without touching anything.
    ACCEPT,
    /// Presses Cancel.
    CANCEL,
};

/// Records the colour dialog and answers it as @p action says (CHOOSE: with @p color).
struct AnswerColor
{
    ColorAction    action;
    QColor         color;
    ColorQuestion* seen;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<QColorDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            seen->objectName = dialog->objectName();
            seen->title      = dialog->windowTitle();
            seen->initial    = dialog->currentColor();
            seen->qtDialog   = dialog->testOption(QColorDialog::DontUseNativeDialog);
            seen->alpha      = dialog->testOption(QColorDialog::ShowAlphaChannel);
        }
        switch (action)
        {
            case ColorAction::CHOOSE:
                dialog->setCurrentColor(color);
                dialog->accept();
                return;
            case ColorAction::ACCEPT:
                dialog->accept();
                return;
            case ColorAction::CANCEL:
                dialog->reject();
                return;
        }
    }
};

TEST_F(WidgetUserPromptsTest, AsksForAColourInQtsOwnDialog)
{
    // ColorChooserButton: JColorChooser.createDialog(button, "Select color", true, ...), the
    // button's colour to start with; Java's chooser has a transparency slider.
    WidgetUserPrompts     prompts;
    ColorQuestion         seen;
    std::optional<QColor> chosen;
    {
        const Gui::Test::NextModalDialog choose(AnswerColor{
            .action = ColorAction::CHOOSE, .color = QColor(10, 20, 30, 40), .seen = &seen});
        chosen = prompts.askColor(nullptr, QColor(1, 2, 3), QStringLiteral("Select color"));
    }
    EXPECT_EQ(chosen, std::optional<QColor>(QColor(10, 20, 30, 40)));
    EXPECT_EQ(seen.objectName, QStringLiteral("colorDialog"));
    EXPECT_EQ(seen.title, QStringLiteral("Select color"));
    EXPECT_EQ(seen.initial, QColor(1, 2, 3));
    EXPECT_TRUE(seen.qtDialog);
    EXPECT_TRUE(seen.alpha);

    // Cancel and the close button choose nothing.
    const Gui::Test::NextModalDialog cancel(
        AnswerColor{.action = ColorAction::CANCEL, .color = QColor(), .seen = nullptr});
    EXPECT_EQ(prompts.askColor(nullptr, QColor(1, 2, 3), QStringLiteral("Select color")),
              std::nullopt);
}

TEST_F(WidgetUserPromptsTest, AnUntouchedColourDialogKeepsTheColourWithItsAlpha)
{
    // Java's chooser starts at the button's colour (chooser.setColor(originalColor)), its alpha
    // included, so OK without a change changes nothing. QColorDialog makes the colour it is
    // given opaque while ShowAlphaChannel is off (and, with a native dialog, which the offscreen
    // platform has not, starts its own widgets at white): the options come first.
    WidgetUserPrompts     prompts;
    ColorQuestion         seen;
    std::optional<QColor> chosen;
    {
        const Gui::Test::NextModalDialog accept(
            AnswerColor{.action = ColorAction::ACCEPT, .color = QColor(), .seen = &seen});
        chosen = prompts.askColor(nullptr, QColor(10, 20, 30, 40), QStringLiteral("Select color"));
    }
    EXPECT_EQ(seen.initial, QColor(10, 20, 30, 40));
    EXPECT_EQ(chosen, std::optional<QColor>(QColor(10, 20, 30, 40)));
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToOverwriteAFile)
{
    // FileHelper.confirmWrite() (the Java probe FileOperationsProbe: EXISTS).
    EXPECT_EQ(WidgetUserPrompts::overwriteText(QStringLiteral("rocket.ork")),
              QStringLiteral("File 'rocket.ork' exists.  Do you want to overwrite it?"));
    EXPECT_EQ(WidgetUserPrompts::overwriteText(QStringLiteral("{filename}.ork")),
              QStringLiteral("File '{filename}.ork' exists.  Do you want to overwrite it?"));
    // Deviations: Java's L10N.replace() throws for these names, or drops the
    // backslash.
    EXPECT_EQ(WidgetUserPrompts::overwriteText(QStringLiteral("a$b.ork")),
              QStringLiteral("File 'a$b.ork' exists.  Do you want to overwrite it?"));
    EXPECT_EQ(WidgetUserPrompts::overwriteText(QStringLiteral("a\\b.ork")),
              QStringLiteral("File 'a\\b.ork' exists.  Do you want to overwrite it?"));

    WidgetUserPrompts prompts;
    OptionQuestion    seen;
    {
        const Gui::Test::NextModalDialog yes(AnswerOption{
            .standard = QDialogButtonBox::Yes, .text = QString(), .tick = false, .seen = &seen});
        EXPECT_TRUE(prompts.askOverwrite(nullptr, QStringLiteral("rocket.ork")));
    }
    EXPECT_EQ(seen.objectName, QStringLiteral("overwriteQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("File exists"));
    EXPECT_EQ(
        seen.lines,
        QStringList{QStringLiteral("File 'rocket.ork' exists.  Do you want to overwrite it?")});
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Yes, QDialogButtonBox::No));
    EXPECT_TRUE(seen.icon);
    {
        const Gui::Test::NextModalDialog no(AnswerOption{
            .standard = QDialogButtonBox::No, .text = QString(), .tick = false, .seen = nullptr});
        EXPECT_FALSE(prompts.askOverwrite(nullptr, QStringLiteral("rocket.ork")));
    }
    const Gui::Test::NextModalDialog close(AnswerOption{});
    EXPECT_FALSE(prompts.askOverwrite(nullptr, QStringLiteral("rocket.ork")));
}

TEST_F(WidgetUserPromptsTest, AsksAYesNoQuestionWithTheCallersTexts)
{
    WidgetUserPrompts prompts;
    OptionQuestion    seen;
    {
        const Gui::Test::NextModalDialog yes(AnswerOption{
            .standard = QDialogButtonBox::Yes, .text = QString(), .tick = false, .seen = &seen});
        EXPECT_TRUE(prompts.askYesNo(
            nullptr,
            {.severity = UserPrompts::Severity::WARNING,
             .title    = QStringLiteral("Reset preferences?"),
             .text     = QStringLiteral("Are you sure you want to reset all your preferences?")}));
    }
    EXPECT_EQ(seen.objectName, QStringLiteral("yesNoQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Reset preferences?"));
    EXPECT_EQ(seen.lines,
              QStringList{QStringLiteral("Are you sure you want to reset all your preferences?")});
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Yes, QDialogButtonBox::No));
    const Gui::Test::NextModalDialog no(AnswerOption{
        .standard = QDialogButtonBox::No, .text = QString(), .tick = false, .seen = nullptr});
    EXPECT_FALSE(prompts.askYesNo(nullptr, {.severity = UserPrompts::Severity::INFORMATION,
                                            .title    = QStringLiteral("Title"),
                                            .text     = QStringLiteral("Text")}));
}

TEST_F(WidgetUserPromptsTest, AsksAnOkCancelQuestionWithTheCallersTexts)
{
    // AppearancePanel.handleDeleteTexture()'s question (JOptionPane OK_CANCEL_OPTION, WARNING).
    WidgetUserPrompts           prompts;
    const UserPrompts::Question question{
        .severity = UserPrompts::Severity::WARNING,
        .title    = QStringLiteral("Delete texture"),
        .text =
            QStringLiteral("Delete texture 'flame.png'?\nThis removes it from all components.")};
    OptionQuestion seen;
    {
        const Gui::Test::NextModalDialog ok(AnswerOption{
            .standard = QDialogButtonBox::Ok, .text = QString(), .tick = false, .seen = &seen});
        EXPECT_TRUE(prompts.askOkCancel(nullptr, question));
    }
    EXPECT_EQ(seen.objectName, QStringLiteral("okCancelQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Delete texture"));
    EXPECT_EQ(seen.lines, QStringList{question.text});
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Ok, QDialogButtonBox::Cancel));
    EXPECT_EQ(seen.initial, optionText(QDialogButtonBox::Ok));
    EXPECT_TRUE(seen.icon);
    {
        const Gui::Test::NextModalDialog cancel(AnswerOption{.standard = QDialogButtonBox::Cancel,
                                                             .text     = QString(),
                                                             .tick     = false,
                                                             .seen     = nullptr});
        EXPECT_FALSE(prompts.askOkCancel(nullptr, question));
    }
    const Gui::Test::NextModalDialog escape(AnswerOption{});
    EXPECT_FALSE(prompts.askOkCancel(nullptr, question));
}

TEST_F(WidgetUserPromptsTest, AYesNoQuestionCanBeAQuestion)
{
    // DisplaySettingsDialog's "Save as Default" (QUESTION_MESSAGE).
    EXPECT_EQ(OptionDialog::messageType(UserPrompts::Severity::QUESTION),
              OptionDialog::MessageType::QUESTION);
    WidgetUserPrompts                prompts;
    OptionQuestion                   seen;
    const Gui::Test::NextModalDialog yes(AnswerOption{
        .standard = QDialogButtonBox::Yes, .text = QString(), .tick = false, .seen = &seen});
    EXPECT_TRUE(prompts.askYesNo(
        nullptr, {.severity = UserPrompts::Severity::QUESTION,
                  .title    = QStringLiteral("Save as Default"),
                  .text     = QStringLiteral(
                      "Save the current display settings as default for all new designs?")}));
    EXPECT_TRUE(seen.icon);
}

/// Records OverwritePrompter's question and clicks its option @p text (Escape for none).
[[nodiscard]] UserPrompts::OverwriteChoice askOverwriteAllAnswering(const QString&  text,
                                                                    OptionQuestion* seen)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog answer(AnswerOption{
        .standard = QDialogButtonBox::NoButton, .text = text, .tick = false, .seen = seen});
    return prompts.askOverwriteAll(nullptr, QStringLiteral("flame.png"));
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToOverwriteOneFileOrAllOfAnExport)
{
    // OverwritePrompter.defaultPrompt(): "File exists", WARNING, Overwrite (initial), Overwrite
    // all, Cancel.
    OptionQuestion seen;
    EXPECT_EQ(askOverwriteAllAnswering(QStringLiteral("Overwrite"), &seen),
              UserPrompts::OverwriteChoice::OVERWRITE);
    EXPECT_EQ(seen.objectName, QStringLiteral("overwriteAllQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("File exists"));
    EXPECT_EQ(
        seen.lines,
        QStringList{QStringLiteral("File 'flame.png' exists.  Do you want to overwrite it?")});
    EXPECT_EQ(seen.options, (QStringList{QStringLiteral("Cancel"), QStringLiteral("Overwrite"),
                                         QStringLiteral("Overwrite all")}));
    EXPECT_EQ(seen.initial, QStringLiteral("Overwrite"));
    EXPECT_TRUE(seen.icon);
    EXPECT_EQ(askOverwriteAllAnswering(QStringLiteral("Overwrite all"), nullptr),
              UserPrompts::OverwriteChoice::OVERWRITE_ALL);
    EXPECT_EQ(askOverwriteAllAnswering(QStringLiteral("Cancel"), nullptr),
              UserPrompts::OverwriteChoice::CANCEL);
    EXPECT_EQ(askOverwriteAllAnswering(QString(), nullptr), UserPrompts::OverwriteChoice::CANCEL);
}

/// What the decal export's question looked like.
struct ExportDecalsSeen
{
    QString     title;
    QStringList rows;
};

/// Answers the decal export's question (ExportDecalSelectionDialog): unticks the row @p untick
/// (none for -1), then OK (@p ok), Cancel, or Escape (@p escape), recording what it showed.
struct AnswerExportDecals
{
    int               untick = -1;
    bool              ok     = true;
    bool              escape = false;
    ExportDecalsSeen* seen   = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<ExportDecalSelectionDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            seen->title = dialog->windowTitle();
            for (int row = 0; row < dialog->decalList().count(); ++row)
            {
                seen->rows.append(dialog->decalList().item(row)->text());
            }
        }
        if (untick >= 0)
        {
            dialog->decalList().item(untick)->setCheckState(Qt::Unchecked);
        }
        if (escape)
        {
            QTest::keyClick(dialog, Qt::Key_Escape);
            return;
        }
        (ok ? dialog->okButton() : dialog->cancelButton()).click();
    }
};

/// Two decals whose bytes are no image: "decals/flame.png" and "decals/smoke.png".
[[nodiscard]] UserPrompts::ExportDecalsRequest twoDecals()
{
    UserPrompts::ExportDecalsRequest request;
    for (const char* const name : {"decals/flame.png", "decals/smoke.png"})
    {
        request.decals.push_back(std::make_shared<DecalImage>(
            std::make_shared<QtRocket::Test::MemoryAttachment>(name, "no image")));
    }
    return request;
}

/// The names of the decals @p decals, in order; "none" for no answer.
[[nodiscard]] QStringList exportedNames(
    const std::optional<std::vector<std::shared_ptr<DecalImage>>>& decals)
{
    if (!decals.has_value())
    {
        return {QStringLiteral("none")};
    }
    QStringList names;
    for (const std::shared_ptr<DecalImage>& decal : *decals)
    {
        names.append(QtStrings::fromUtf8(decal->getName()));
    }
    return names;
}

TEST_F(WidgetUserPromptsTest, AsksWhichDecalsToExport)
{
    // ExportDecalAction.export(): ExportDecalSelectionDialog, every decal ticked; OK gives the
    // ticked ones, Cancel and Escape none.
    WidgetUserPrompts                      prompts;
    const UserPrompts::ExportDecalsRequest request = twoDecals();
    ExportDecalsSeen                       seen;
    {
        const Gui::Test::NextModalDialog answer(AnswerExportDecals{.seen = &seen});
        EXPECT_EQ(
            exportedNames(prompts.askExportDecals(nullptr, request)),
            (QStringList{QStringLiteral("decals/flame.png"), QStringLiteral("decals/smoke.png")}));
    }
    EXPECT_EQ(seen.title, QStringLiteral("Select decals"));
    EXPECT_EQ(seen.rows, (QStringList{QStringLiteral("flame.png"), QStringLiteral("smoke.png")}));
    {
        const Gui::Test::NextModalDialog answer(AnswerExportDecals{.untick = 0});
        EXPECT_EQ(exportedNames(prompts.askExportDecals(nullptr, request)),
                  QStringList{QStringLiteral("decals/smoke.png")});
    }
    {
        const Gui::Test::NextModalDialog answer(AnswerExportDecals{.ok = false});
        EXPECT_EQ(exportedNames(prompts.askExportDecals(nullptr, request)),
                  QStringList{QStringLiteral("none")});
    }
    const Gui::Test::NextModalDialog escape(AnswerExportDecals{.escape = true});
    EXPECT_EQ(exportedNames(prompts.askExportDecals(nullptr, request)),
              QStringList{QStringLiteral("none")});
}

TEST_F(WidgetUserPromptsTest, TheDecalsToExportAreNoneWhenTheParentGoes)
{
    // The dialog goes with its parent while it is open: no decals.
    WidgetUserPrompts                      prompts;
    const UserPrompts::ExportDecalsRequest request = twoDecals();
    auto                                   parent  = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    EXPECT_FALSE(prompts.askExportDecals(parent.get(), request).has_value());
    EXPECT_EQ(parent, nullptr);
}

/// A design (a new rocket whose stage holds a body tube) and the question of its SVG export:
/// everything the export offers (the rocket, the stage and the body tube), the body tube
/// selected.
struct SvgExportDesign
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    InMemoryPreferences                 preferences;
    Uuid tube = document->getRocket().getChild(0).addChild(std::make_unique<BodyTube>()).getId();
    SvgExportOptions options{Color{0, 0, 0}, 0.1, false, Color{128, 128, 128}, 2.0, true,
                             Color{0, 0, 0}, 0.01};

    [[nodiscard]] std::vector<Uuid> offered() const
    {
        return SvgRocketPartsExporter::collectExportableComponents(document->getRocket());
    }

    [[nodiscard]] UserPrompts::SvgExportOptionsRequest request() const
    {
        return {.document         = document.get(),
                .preferences      = &preferences,
                .offered          = offered(),
                .initialSelection = {tube},
                .options          = options};
    }
};

/// The SVG export's answer @p choice; without one, a failure and an answer without a component.
[[nodiscard]] UserPrompts::SvgExportChoice svgExportAnswer(
    const std::optional<UserPrompts::SvgExportChoice>& choice, const SvgExportDesign& design)
{
    if (!choice.has_value())
    {
        ADD_FAILURE() << "the SVG export's question gave no answer";
        return {.options = design.options, .componentIds = {}};
    }
    return *choice;
}

/// What the SVG export's question looked like, and the message it showed.
struct SvgExportSeen
{
    QString        title;
    const QWidget* dialog = nullptr;
    const QWidget* parent = nullptr;
    QString        messageTitle;
    QStringList    messageLines;
    /// Whether the message was shown over the question's dialog.
    bool messageOverTheDialog = false;
};

/// Records the message of the SVG export's question and closes it.
struct CloseSvgExportMessage
{
    SvgExportSeen* seen;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<DetailDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        seen->messageTitle         = dialog->windowTitle();
        seen->messageLines         = dialog->messageLines();
        seen->messageOverTheDialog = dialog->parentWidget() == seen->dialog;
        dialog->buttonBox()->button(QDialogButtonBox::Ok)->click();
    }
};

/// Answers the SVG export's question (SvgOptionsDialog), recording what it showed in @p seen:
/// "Select None" and OK first when @p emptyFirst (the message that follows is recorded and
/// closed), then "Select All" when @p selectAll, then OK (@p ok), Cancel, or Escape (@p escape).
struct AnswerSvgExport
{
    bool           emptyFirst = false;
    bool           selectAll  = false;
    bool           ok         = true;
    bool           escape     = false;
    SvgExportSeen* seen       = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<SvgOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        ASSERT_NE(seen, nullptr);
        seen->title  = dialog->windowTitle();
        seen->dialog = dialog;
        seen->parent = dialog->parentWidget();
        if (emptyFirst)
        {
            dialog->selectNoneButton().click();
            const Gui::Test::NextModalDialog close(CloseSvgExportMessage{.seen = seen});
            dialog->okButton().click();
        }
        if (selectAll)
        {
            dialog->selectAllButton().click();
        }
        if (escape)
        {
            QTest::keyClick(dialog, Qt::Key_Escape);
            return;
        }
        (ok ? dialog->okButton() : dialog->cancelButton()).click();
    }
};

TEST_F(WidgetUserPromptsTest, AsksTheSvgExportsOptionsAndComponents)
{
    // BasicFrame.exportSvgProfilesAction(): new SvgOptionsDialog(frame, document, components)
    // over the window; OK gives the fields' values and the components selected, Cancel and Escape
    // nothing.
    WidgetUserPrompts                          prompts;
    const SvgExportDesign                      design;
    const UserPrompts::SvgExportOptionsRequest request = design.request();
    QWidget                                    parent;
    SvgExportSeen                              seen;
    {
        const Gui::Test::NextModalDialog   answer(AnswerSvgExport{.seen = &seen});
        const UserPrompts::SvgExportChoice choice =
            svgExportAnswer(prompts.askSvgExportOptions(&parent, request), design);
        EXPECT_TRUE(choice.options == design.options);
        EXPECT_EQ(choice.componentIds, std::vector<Uuid>{design.tube});
    }
    EXPECT_EQ(seen.title, QStringLiteral("SVG Export Options"));
    EXPECT_EQ(seen.parent, &parent);
    {
        const Gui::Test::NextModalDialog answer(AnswerSvgExport{.selectAll = true, .seen = &seen});
        const UserPrompts::SvgExportChoice choice =
            svgExportAnswer(prompts.askSvgExportOptions(&parent, request), design);
        EXPECT_EQ(choice.componentIds, design.offered());
        EXPECT_EQ(choice.componentIds.size(), 3U);
    }
    {
        const Gui::Test::NextModalDialog answer(
            AnswerSvgExport{.selectAll = true, .ok = false, .seen = &seen});
        EXPECT_FALSE(prompts.askSvgExportOptions(&parent, request).has_value());
    }
    const Gui::Test::NextModalDialog escape(AnswerSvgExport{.escape = true, .seen = &seen});
    EXPECT_FALSE(prompts.askSvgExportOptions(nullptr, request).has_value());
    EXPECT_EQ(seen.parent, nullptr);
    // Nothing was stored: the caller stores the answer.
    EXPECT_TRUE(design.preferences.keys().empty());
}

TEST_F(WidgetUserPromptsTest, TheSvgExportSaysSoWhenNoComponentIsSelected)
{
    // SvgOptionsDialog's OK with no component selected: JOptionPane.showMessageDialog(
    // SvgOptionsDialog.this, ...) through these prompts, over the dialog, which stays open and
    // is answered afterwards.
    WidgetUserPrompts                prompts;
    const SvgExportDesign            design;
    SvgExportSeen                    seen;
    const Gui::Test::NextModalDialog answer(
        AnswerSvgExport{.emptyFirst = true, .selectAll = true, .seen = &seen});
    const UserPrompts::SvgExportChoice choice =
        svgExportAnswer(prompts.askSvgExportOptions(nullptr, design.request()), design);
    EXPECT_EQ(choice.componentIds, design.offered());
    EXPECT_EQ(seen.messageTitle, QStringLiteral("No Components Selected"));
    EXPECT_EQ(seen.messageLines,
              QStringList{QStringLiteral("Please select at least one component to export.")});
    EXPECT_TRUE(seen.messageOverTheDialog);
}

TEST_F(WidgetUserPromptsTest, TheSvgExportIsNothingWhenTheParentGoes)
{
    // The dialog goes with its parent while it is open: no answer.
    WidgetUserPrompts                prompts;
    const SvgExportDesign            design;
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy([&parent](QWidget& /*dialog*/) { parent.reset(); });
    EXPECT_FALSE(prompts.askSvgExportOptions(parent.get(), design.request()).has_value());
    EXPECT_EQ(parent, nullptr);
}

/// Asks for the Monte Carlo runs of @p request and answers with @p respond.
template <class Respond>
[[nodiscard]] UserPrompts::MonteCarloRunsChoice askForMonteCarloRuns(
    const UserPrompts::MonteCarloRunsRequest& request, const Respond& respond)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog answer(respond);
    return prompts.askMonteCarloRuns(nullptr, request);
}

/// Clicks the option @p text of the question (Escape for none), which it records.
[[nodiscard]] AnswerOption clickOption(const QString& text, OptionQuestion* seen = nullptr)
{
    return {.standard = QDialogButtonBox::NoButton, .text = text, .tick = false, .seen = seen};
}

TEST_F(WidgetUserPromptsTest, AsksWhetherToRunTheMissingMonteCarloAnalyses)
{
    // PrintDialog.showMissingResultsPrompt(): showOptionDialog(DEFAULT_OPTION, QUESTION_MESSAGE),
    // "Run analyses" initial; %,d groups the digits.
    const UserPrompts::MonteCarloRunsRequest request{
        .simulations   = {QStringLiteral("Simulation 1"), QStringLiteral("Windy day")},
        .dispersedRuns = 1234};
    OptionQuestion seen;
    EXPECT_EQ(askForMonteCarloRuns(request, clickOption(QStringLiteral("Run analyses"), &seen)),
              UserPrompts::MonteCarloRunsChoice::RUN);
    EXPECT_EQ(seen.objectName, QStringLiteral("monteCarloRunsQuestion"));
    EXPECT_EQ(seen.title, QStringLiteral("Monte Carlo results required"));
    EXPECT_EQ(seen.lines,
              QStringList{QStringLiteral(
                  "No valid cached Monte Carlo results were found for:\n\n\u2022 Simulation "
                  "1\n\u2022 Windy day\n\nRunning these analyses requires 1,234 dispersed runs. "
                  "Would you like to run them now?")});
    EXPECT_EQ(seen.options, (QStringList{QStringLiteral("Cancel"), QStringLiteral("Run analyses"),
                                         QStringLiteral("Skip missing")}));
    EXPECT_EQ(seen.initial, QStringLiteral("Run analyses"));
    EXPECT_TRUE(seen.icon);
    EXPECT_EQ(askForMonteCarloRuns(request, clickOption(QStringLiteral("Skip missing"))),
              UserPrompts::MonteCarloRunsChoice::SKIP);
    EXPECT_EQ(askForMonteCarloRuns(request, clickOption(QStringLiteral("Cancel"))),
              UserPrompts::MonteCarloRunsChoice::CANCEL);
    // Escape and the close button.
    EXPECT_EQ(askForMonteCarloRuns(request, clickOption(QString())),
              UserPrompts::MonteCarloRunsChoice::CANCEL);
    EXPECT_EQ(askForMonteCarloRuns(request, [](QWidget& widget) { EXPECT_TRUE(widget.close()); }),
              UserPrompts::MonteCarloRunsChoice::CANCEL);
}

TEST_F(WidgetUserPromptsTest, TheMissingMonteCarloAnalysesNamesAreShownAsTyped)
{
    // A name that looks like a place of the text, and one that looks like markup.
    QString        text;
    Qt::TextFormat format = Qt::AutoText;
    const auto     read   = [&text, &format](QWidget& widget) {
        const auto* const dialog = qobject_cast<OptionDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        ASSERT_EQ(dialog->messageLabels().size(), 1);
        text   = dialog->messageLabels().front()->text();
        format = dialog->messageLabels().front()->textFormat();
        widget.close();
    };
    EXPECT_EQ(askForMonteCarloRuns(
                  {.simulations   = {QStringLiteral("100%2 of %1"), QStringLiteral("<b>bold</b>")},
                   .dispersedRuns = 999},
                  read),
              UserPrompts::MonteCarloRunsChoice::CANCEL);
    EXPECT_EQ(text, QStringLiteral(
                        "No valid cached Monte Carlo results were found for:\n\n\u2022 100%2 of "
                        "%1\n\u2022 <b>bold</b>\n\nRunning these analyses requires 999 dispersed "
                        "runs. Would you like to run them now?"));
    EXPECT_EQ(format, Qt::PlainText);
}

/// The answer of a RockSim export's warning: whether to export, and its box.
using RockSimExportAnswer = UserPrompts::RockSimExportAnswer;

/// The warning of the RockSim export's format, answered by @p respond.
template <class Respond>
[[nodiscard]] RockSimExportAnswer askToExport(const Respond& respond)
{
    WidgetUserPrompts                prompts;
    const Gui::Test::NextModalDialog answer(respond);
    return prompts.askRockSimExport(nullptr);
}

/// Ticks the check box of the OptionDialog question when @p tick, and closes the dialog as its
/// title bar's button does.
struct CloseQuestion
{
    bool tick = false;

    void operator()(QWidget& widget) const
    {
        if (tick)
        {
            auto* const box = widget.findChild<QCheckBox*>();
            ASSERT_NE(box, nullptr);
            box->click();
        }
        EXPECT_TRUE(widget.close());
    }
};

TEST_F(WidgetUserPromptsTest, WarnsOfTheRockSimExportsFormat)
{
    // BasicFrame.saveAsRockSim() (BasicFrame.java:1902-1928): JOptionPane.showOptionDialog(
    // OK_CANCEL_OPTION, WARNING_MESSAGE) of SaveRktWarningDialog.txt1 and its check box, OK
    // initial.
    OptionQuestion seen;
    EXPECT_EQ(
        askToExport(AnswerOption{
            .standard = QDialogButtonBox::Ok, .text = QString(), .tick = false, .seen = &seen}),
        (RockSimExportAnswer{.exportDesign = true, .doNotAskAgain = false}));
    EXPECT_EQ(seen.objectName, QStringLiteral("rockSimExportQuestion"));
    EXPECT_EQ(seen.lines,
              QStringList{QStringLiteral("Exporting to RockSim file format does not support all "
                                         "features of QtRocket.")});
    EXPECT_EQ(seen.options, optionTexts(QDialogButtonBox::Ok, QDialogButtonBox::Cancel));
    EXPECT_EQ(seen.initial, optionText(QDialogButtonBox::Ok));
    EXPECT_TRUE(seen.icon);
    EXPECT_EQ(seen.check, QStringLiteral("Do not show this dialog again"));
    EXPECT_EQ(seen.note, QString());
}

TEST_F(WidgetUserPromptsTest, TheRockSimExportsWarningAnswersItsBoxWhateverClosedIt)
{
    // OK with the box ticked; Cancel, Escape and the close button export nothing (OpenRocket bug
    // 222), and tell the box as it is, which the caller stores with OK only (bug 223).
    EXPECT_EQ(
        askToExport(AnswerOption{
            .standard = QDialogButtonBox::Ok, .text = QString(), .tick = true, .seen = nullptr}),
        (RockSimExportAnswer{.exportDesign = true, .doNotAskAgain = true}));
    for (const bool tick : {false, true})
    {
        SCOPED_TRACE(tick ? "ticked" : "not ticked");
        const RockSimExportAnswer nothing{.exportDesign = false, .doNotAskAgain = tick};
        EXPECT_EQ(askToExport(AnswerOption{.standard = QDialogButtonBox::Cancel,
                                           .text     = QString(),
                                           .tick     = tick,
                                           .seen     = nullptr}),
                  nothing);
        EXPECT_EQ(askToExport(AnswerOption{.standard = QDialogButtonBox::NoButton,
                                           .text     = QString(),
                                           .tick     = tick,
                                           .seen     = nullptr}),
                  nothing);
        EXPECT_EQ(askToExport(CloseQuestion{.tick = tick}), nothing);
    }
}

/// Chooses "Only summary data" in the storage options and OK, or Cancel when @p
/// cancel.
struct ChooseStorage
{
    bool cancel = false;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<StorageOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->summaryButton().click();
        (cancel ? dialog->cancelButton() : dialog->okButton())->click();
    }
};

TEST_F(WidgetUserPromptsTest, AsksForTheStorageOptions)
{
    WidgetUserPrompts prompts;
    {
        const Gui::Test::NextModalDialog choose{ChooseStorage{}};
        EXPECT_EQ(prompts.askStorageOptions(nullptr, true), std::optional<bool>(false));
    }
    const Gui::Test::NextModalDialog cancel(ChooseStorage{.cancel = true});
    EXPECT_EQ(prompts.askStorageOptions(nullptr, true), std::nullopt);
}

/// Whether the save dialog is Qt's own: on macOS, whose save panel always confirms an overwrite.
#ifdef __APPLE__
constexpr bool kQtSaveDialog = true;
#else
constexpr bool kQtSaveDialog = false;
#endif

/// What a file dialog looked like.
struct FileDialogSeen
{
    QString                 objectName;
    QString                 title;
    QStringList             nameFilters;
    QString                 selectedFilter;
    QString                 directory;
    QStringList             proposed;
    QFileDialog::FileMode   fileMode          = QFileDialog::AnyFile;
    QFileDialog::AcceptMode acceptMode        = QFileDialog::AcceptOpen;
    bool                    confirmsOverwrite = true;
    bool                    qtDialog          = false;
    bool                    showDirsOnly      = false;
    QString                 description;
    QString                 acceptLabel;
};

/// Records the modal file dialog and chooses @p file in it, or cancels it for
/// an empty one.
struct ChooseFile
{
    QString         file;
    FileDialogSeen* seen = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<QFileDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            record(*dialog);
        }
        if (file.isEmpty())
        {
            dialog->reject();
            return;
        }
        dialog->selectFile(file);
        // QFileDialog::accept() is protected; QDialog's is its public face.
        QDialog& asDialog = *dialog;
        asDialog.accept();
    }

    void record(const QFileDialog& dialog) const
    {
        seen->objectName        = dialog.objectName();
        seen->title             = dialog.windowTitle();
        seen->nameFilters       = dialog.nameFilters();
        seen->selectedFilter    = dialog.selectedNameFilter();
        seen->directory         = dialog.directory().absolutePath();
        seen->proposed          = dialog.selectedFiles();
        seen->fileMode          = dialog.fileMode();
        seen->acceptMode        = dialog.acceptMode();
        seen->confirmsOverwrite = !dialog.testOption(QFileDialog::DontConfirmOverwrite);
        seen->qtDialog          = dialog.testOption(QFileDialog::DontUseNativeDialog);
        seen->showDirsOnly      = dialog.testOption(QFileDialog::ShowDirsOnly);
        seen->acceptLabel       = dialog.labelText(QFileDialog::Accept);
        if (const auto* const area = dialog.findChild<DescriptionArea*>(); area != nullptr)
        {
            seen->description = area->description();
        }
    }
};

/// Records the modal file dialog as it opened, chooses the name filter @p filter in it and then
/// @p file (ChooseFile).
struct ChooseFileAs
{
    QString         file;
    QString         filter;
    FileDialogSeen* seen = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<QFileDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            ChooseFile{.file = file, .seen = seen}.record(*dialog);
        }
        dialog->selectNameFilter(filter);
        ChooseFile{.file = file, .seen = nullptr}(widget);
    }
};

/// The first action, then arms @p next for the dialog that follows (a question
/// of two dialogs).
struct ThenNext
{
    Gui::Test::NextModalDialog::Action         first;
    Gui::Test::NextModalDialog::Action         second;
    std::optional<Gui::Test::NextModalDialog>* next;

    void operator()(QWidget& widget) const
    {
        next->emplace(second);
        first(widget);
    }
};

/// The state Qt's file dialog keeps (QSettings(UserScope, "QtProject"), group "FileDialog": its
/// history, last directory, view), put back as it was when this goes. The dialog writes it in the
/// native format, the registry on Windows and CFPreferences on macOS, which the test main's
/// QSettings::setPath() does not redirect; a test leaves the user's state as it found it. (ctest
/// runs the tests in parallel processes, so a test that starts after another test's dialog wrote
/// its state may put that state back instead of the user's.)
class QtFileDialogState
{
public:
    QtFileDialogState()
    {
        QSettings settings(QSettings::UserScope, organization());
        settings.beginGroup(group());
        for (const QString& key : settings.allKeys())
        {
            m_values.emplace_back(key, settings.value(key));
        }
    }

    ~QtFileDialogState()
    {
        QSettings settings(QSettings::UserScope, organization());
        settings.remove(group());
        settings.beginGroup(group());
        for (const auto& [key, value] : m_values)
        {
            settings.setValue(key, value);
        }
    }

    QtFileDialogState(const QtFileDialogState&)            = delete;
    QtFileDialogState& operator=(const QtFileDialogState&) = delete;
    QtFileDialogState(QtFileDialogState&&)                 = delete;
    QtFileDialogState& operator=(QtFileDialogState&&)      = delete;

private:
    [[nodiscard]] static QString organization() { return QStringLiteral("QtProject"); }
    [[nodiscard]] static QString group() { return QStringLiteral("FileDialog"); }

    std::vector<std::pair<QString, QVariant>> m_values;
};

/// A directory of the test with the files a.ork and b.png; Qt's file dialog state is put back
/// afterwards.
// Whether this build runs under ThreadSanitizer (GCC defines the macro, Clang has the feature).
#ifdef __SANITIZE_THREAD__
constexpr bool kThreadSanitizer = true;
#else
#ifdef __has_feature
#if __has_feature(thread_sanitizer)
constexpr bool kThreadSanitizer = true;
#else
constexpr bool kThreadSanitizer = false;
#endif
#else
constexpr bool kThreadSanitizer = false;
#endif
#endif

class WidgetFileDialogTest : public Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        // A QFileDialog starts Qt's QFileInfoGatherer thread. Under ThreadSanitizer the
        // uninstrumented libQt6Core then shows races on implicitly shared QStrings between that
        // thread and the main thread, and TSan's own thread registry fails a CHECK: false
        // positives of Qt's code, not of QtRocket's (O7). These tests run in every other preset.
        if constexpr (kThreadSanitizer)
        {
            GTEST_SKIP() << "ThreadSanitizer: Qt's QFileInfoGatherer thread (uninstrumented Qt)";
        }
    }

    WidgetFileDialogTest()
    {
        static_cast<void>(m_directory.write("a.ork", "design"));
        static_cast<void>(m_directory.write("b.png", "image"));
    }

    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }
    [[nodiscard]] QString                        path(const char* name) const
    {
        return QtStrings::fromPath(m_directory.resolve(name));
    }

private:
    /// Declared first: it goes last, after the dialogs (GuiTest::TearDown() deletes those given
    /// to deleteLater()).
    QtFileDialogState       m_fileDialogState;
    QtRocket::Test::TempDir m_directory;
};

/// Whether @p first and @p second are the same file or directory (by another path too: macOS's
/// temporary directory is behind a link); false when one does not exist.
[[nodiscard]] bool isSamePath(const std::filesystem::path& first,
                              const std::filesystem::path& second)
{
    std::error_code error;
    return std::filesystem::equivalent(first, second, error);
}

/// Whether @p files is the one file @p expected.
[[nodiscard]] bool isFile(const std::vector<std::filesystem::path>& files,
                          const std::filesystem::path&              expected)
{
    return files.size() == 1 && isSamePath(files.front(), expected);
}

/// Whether @p directory is @p expected.
[[nodiscard]] bool isDirectory(const QString& directory, const std::filesystem::path& expected)
{
    return isSamePath(QtStrings::toPath(directory), expected);
}

/// The files of @p answer, none without an answer.
[[nodiscard]] std::vector<std::filesystem::path> filesOf(
    const std::optional<UserPrompts::OpenFileAnswer>& answer)
{
    return answer.has_value() ? answer->files : std::vector<std::filesystem::path>();
}

/// The directory of @p answer, empty without an answer.
[[nodiscard]] std::filesystem::path openedDirectoryOf(
    const std::optional<UserPrompts::OpenFileAnswer>& answer)
{
    return answer.has_value() ? answer->directory : std::filesystem::path();
}

/// The file of @p answer, empty without an answer.
[[nodiscard]] std::filesystem::path savedFileOf(
    const std::optional<UserPrompts::SaveFileAnswer>& answer)
{
    return answer.has_value() ? answer->file : std::filesystem::path();
}

/// The directory of @p answer, empty without an answer.
[[nodiscard]] std::filesystem::path savedDirectoryOf(
    const std::optional<UserPrompts::SaveFileAnswer>& answer)
{
    return answer.has_value() ? answer->directory : std::filesystem::path();
}

/// The name filter of @p answer, empty without an answer.
[[nodiscard]] QString nameFilterOf(const std::optional<UserPrompts::SaveFileAnswer>& answer)
{
    return answer.has_value() ? answer->selectedNameFilter : QString();
}

/// The storage option of @p answer, nullopt without an answer.
[[nodiscard]] std::optional<bool> storageOf(
    const std::optional<UserPrompts::SaveFileAnswer>& answer)
{
    return answer.has_value() ? answer->saveSimulationData : std::nullopt;
}

TEST_F(WidgetFileDialogTest, AsksForTheFilesToOpen)
{
    WidgetUserPrompts                          prompts;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("a.ork"), .seen = &seen});
        answer = prompts.askOpenFiles(
            nullptr, {.title              = QString(),
                      .nameFilters        = {QStringLiteral("All Files (*)"),
                                             QStringLiteral("OpenRocket designs (*.ork *.ork.gz)")},
                      .directory          = directory().path(),
                      .multipleFiles      = true,
                      .description        = QString(),
                      .selectedNameFilter = QStringLiteral("OpenRocket designs (*.ork *.ork.gz)"),
                      .selection          = UserPrompts::OpenFileSelection::FILES,
                      .approveButtonText  = QString()});
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), directory().resolve("a.ork")));
    EXPECT_TRUE(isSamePath(openedDirectoryOf(answer), directory().path()));
    // With the platform's separators, as Java's File (Qt names files with '/' on Windows).
    EXPECT_EQ(QtStrings::fromPath(filesOf(answer).front()),
              QDir::toNativeSeparators(QtStrings::fromPath(filesOf(answer).front())));
    EXPECT_EQ(QtStrings::fromPath(openedDirectoryOf(answer)),
              QDir::toNativeSeparators(QtStrings::fromPath(openedDirectoryOf(answer))));
    EXPECT_EQ(seen.objectName, QStringLiteral("openFileDialog"));
    EXPECT_EQ(seen.nameFilters,
              (QStringList{QStringLiteral("All Files (*)"),
                           QStringLiteral("OpenRocket designs (*.ork *.ork.gz)")}));
    EXPECT_EQ(seen.selectedFilter, QStringLiteral("OpenRocket designs (*.ork *.ork.gz)"));
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    EXPECT_EQ(seen.fileMode, QFileDialog::ExistingFiles);
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptOpen);
    EXPECT_TRUE(seen.description.isEmpty());

    // Without a filter asked for, the first is chosen; the accepting button named as asked
    // (JFileChooser.showDialog(parent, "Add")).
    {
        const Gui::Test::NextModalDialog cancel{ChooseFile{.file = QString(), .seen = &seen}};
        EXPECT_EQ(prompts.askOpenFiles(nullptr, {.title       = QStringLiteral("Open"),
                                                 .nameFilters = {QStringLiteral("All Files (*)"),
                                                                 QStringLiteral("Images (*.png)")},
                                                 .directory   = directory().path(),
                                                 .multipleFiles      = false,
                                                 .description        = QString(),
                                                 .selectedNameFilter = QString(),
                                                 .selection = UserPrompts::OpenFileSelection::FILES,
                                                 .approveButtonText = QStringLiteral("Add")}),
                  std::nullopt);
    }
    EXPECT_EQ(seen.selectedFilter, QStringLiteral("All Files (*)"));
    EXPECT_EQ(seen.acceptLabel, QStringLiteral("Add"));
}

TEST_F(WidgetFileDialogTest, AnOpenDialogSelectsTheFileAskedFor)
{
    // The aerodynamic lookup's "Load from file...": JFileChooser.setSelectedFile() of the table's
    // current file, in its directory.
    WidgetUserPrompts                          prompts;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("a.ork"), .seen = &seen});
        UserPrompts::OpenFileRequest     request;
        request.title       = QStringLiteral("Select CSV file");
        request.nameFilters = {QStringLiteral("CSV files (*.csv *.txt *.dat)"),
                               QStringLiteral("All Files (*)")};
        request.directory   = directory().path();
        request.fileName    = QStringLiteral("a.ork");
        answer              = prompts.askOpenFiles(nullptr, request);
    }
    ASSERT_EQ(seen.proposed.size(), 1);
    EXPECT_EQ(QtStrings::toPath(seen.proposed.front()).filename(), "a.ork");
    EXPECT_TRUE(isFile(filesOf(answer), directory().resolve("a.ork")));
}

TEST_F(WidgetFileDialogTest, ADescriptionStandsBesideTheFiles)
{
    // FreeformFinSetConfig's image import: the JFileChooser accessory, in Qt's
    // own dialog.
    WidgetUserPrompts                prompts;
    FileDialogSeen                   seen;
    const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("b.png"), .seen = &seen});
    const std::optional<UserPrompts::OpenFileAnswer> answer =
        prompts.askOpenFiles(nullptr, {.title         = QStringLiteral("Import"),
                                       .nameFilters   = {},
                                       .directory     = directory().path(),
                                       .multipleFiles = false,
                                       .description   = QStringLiteral("The image will be ..."),
                                       .selectedNameFilter = QString(),
                                       .selection          = UserPrompts::OpenFileSelection::FILES,
                                       .approveButtonText  = QString()});
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), directory().resolve("b.png")));
    EXPECT_EQ(seen.title, QStringLiteral("Import"));
    EXPECT_EQ(seen.fileMode, QFileDialog::ExistingFile);
    EXPECT_TRUE(seen.qtDialog);
    EXPECT_EQ(seen.description, QStringLiteral("The image will be ..."));
}

TEST_F(WidgetFileDialogTest, AsksForTheFileToSaveWithoutConfirmingAnOverwrite)
{
    WidgetUserPrompts                          prompts;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::SaveFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("a.ork"), .seen = &seen});
        answer = prompts.askSaveFile(
            nullptr, {.title              = QStringLiteral("Save as OpenRocket ork file"),
                      .nameFilters        = {QStringLiteral("OpenRocket designs (*.ork *.ork.gz)")},
                      .directory          = directory().path(),
                      .fileName           = QStringLiteral("rocket.ork"),
                      .saveSimulationData = std::nullopt,
                      .refuseIllegalNames = true});
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isSamePath(savedFileOf(answer), directory().resolve("a.ork")));
    EXPECT_TRUE(isSamePath(savedDirectoryOf(answer), directory().path()));
    EXPECT_EQ(storageOf(answer), std::nullopt);
    EXPECT_EQ(seen.objectName, QStringLiteral("saveFileDialog"));
    EXPECT_EQ(seen.title, QStringLiteral("Save as OpenRocket ork file"));
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptSave);
    EXPECT_EQ(seen.fileMode, QFileDialog::AnyFile);
    EXPECT_FALSE(seen.confirmsOverwrite);
    // macOS's save panel would confirm an overwrite all the same: Qt's dialog there.
    EXPECT_EQ(seen.qtDialog, kQtSaveDialog);
    // The proposed name in the directory.
    ASSERT_EQ(seen.proposed.size(), 1);
    EXPECT_EQ(QtStrings::toPath(seen.proposed.front()).filename(), "rocket.ork");
    EXPECT_TRUE(std::filesystem::equivalent(QtStrings::toPath(seen.proposed.front()).parent_path(),
                                            directory().path()));
}

TEST_F(WidgetFileDialogTest, ASaveThatOffersTheStorageOptionAsksForThemAfterTheFile)
{
    WidgetUserPrompts                          prompts;
    std::optional<Gui::Test::NextModalDialog>  storage;
    std::optional<UserPrompts::SaveFileAnswer> answer;
    const UserPrompts::SaveFileRequest         request{.title              = QString(),
                                                       .nameFilters        = {},
                                                       .directory          = directory().path(),
                                                       .fileName           = QString(),
                                                       .saveSimulationData = true,
                                                       .refuseIllegalNames = false};
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("a.ork"), .seen = nullptr},
                     .second = ChooseStorage{},
                     .next   = &storage});
        answer = prompts.askSaveFile(nullptr, request);
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(storageOf(answer), std::optional<bool>(false));
    storage.reset();

    // Cancel in the storage options cancels the save.
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("a.ork"), .seen = nullptr},
                     .second = ChooseStorage{.cancel = true},
                     .next   = &storage});
        EXPECT_EQ(prompts.askSaveFile(nullptr, request), std::nullopt);
    }
    storage.reset();
}

TEST_F(WidgetFileDialogTest, ASaveThatRefusesIllegalNamesWarnsAndAsksAgain)
{
    // SaveFileChooser.approveSelection(): a name with one of FileUtils.ILLEGAL_CHARS is refused
    // with "Illegal filename" and the chooser stays: here it is shown again, in its directory
    // with the name (the probe: "x|y.ork" refused, warned of "x|y.ork" and '|'; "ab.ork" taken).
    WidgetUserPrompts                          prompts;
    std::optional<Gui::Test::NextModalDialog>  warning;
    std::optional<Gui::Test::NextModalDialog>  again;
    QStringList                                lines;
    QString                                    title;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::SaveFileAnswer> answer;
    const UserPrompts::SaveFileRequest         request{.title              = QString(),
                                                       .nameFilters        = {},
                                                       .directory          = directory().path(),
                                                       .fileName           = QString(),
                                                       .saveSimulationData = std::nullopt,
                                                       .refuseIllegalNames = true};
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("x|y.ork"), .seen = nullptr},
                     .second = ThenNext{.first  = CloseMessage{.lines = &lines, .title = &title},
                                        .second = ChooseFile{.file = path("ab.ork"), .seen = &seen},
                                        .next   = &again},
                     .next   = &warning});
        answer = prompts.askSaveFile(nullptr, request);
    }
    warning.reset();
    again.reset();
    EXPECT_TRUE(isSamePath(savedFileOf(answer).parent_path(), directory().path()));
    EXPECT_EQ(savedFileOf(answer).filename(), "ab.ork");
    EXPECT_EQ(title, QStringLiteral("Illegal filename"));
    EXPECT_EQ(lines, QStringList{QStringLiteral(
                         "The filename 'x|y.ork' may not contain the character ' | '. Please "
                         "remove it.")});
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    ASSERT_EQ(seen.proposed.size(), 1);
    EXPECT_EQ(QtStrings::toPath(seen.proposed.front()).filename(), "x|y.ork");

    // A save that does not refuse them (a plain JFileChooser) takes the name.
    const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("x|y.ork"), .seen = nullptr});
    UserPrompts::SaveFileRequest     plain = request;
    plain.refuseIllegalNames               = false;
    EXPECT_EQ(savedFileOf(prompts.askSaveFile(nullptr, plain)).filename(), "x|y.ork");
}

TEST_F(WidgetFileDialogTest, ASaveAnswersTheNameFilterChosenAndKeepsItWhenAskedAgain)
{
    // JFileChooser.getFileFilter() after the save dialog (a plot's export gives the name the
    // chosen kind's suffix); SaveFileChooser's chooser stays open after "Illegal filename", with
    // its filter: shown again here, the dialog starts with the filter chosen.
    WidgetUserPrompts                          prompts;
    const QString                              png = QStringLiteral("PNG image (*.png)");
    const QString                              svg = QStringLiteral("SVG files (*.svg)");
    std::optional<Gui::Test::NextModalDialog>  warning;
    std::optional<Gui::Test::NextModalDialog>  again;
    QStringList                                lines;
    QString                                    title;
    FileDialogSeen                             first;
    FileDialogSeen                             second;
    std::optional<UserPrompts::SaveFileAnswer> answer;
    const UserPrompts::SaveFileRequest         request{.title              = QString(),
                                                       .nameFilters        = {png, svg},
                                                       .directory          = directory().path(),
                                                       .fileName           = QString(),
                                                       .saveSimulationData = std::nullopt,
                                                       .refuseIllegalNames = true};
    {
        const Gui::Test::NextModalDialog choose(ThenNext{
            .first = ChooseFileAs{.file = path("x|y"), .filter = svg, .seen = &first},
            .second =
                ThenNext{
                    .first  = CloseMessage{.lines = &lines, .title = &title},
                    .second = ChooseFileAs{.file = path("plot"), .filter = svg, .seen = &second},
                    .next   = &again},
            .next = &warning});
        answer = prompts.askSaveFile(nullptr, request);
    }
    warning.reset();
    again.reset();
    EXPECT_EQ(first.selectedFilter, png);
    EXPECT_EQ(title, QStringLiteral("Illegal filename"));
    EXPECT_EQ(second.selectedFilter, svg);
    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(savedFileOf(answer).filename(), "plot");
    EXPECT_EQ(nameFilterOf(answer), svg);

    // Without filters, none.
    const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("plain"), .seen = nullptr});
    UserPrompts::SaveFileRequest     plain = request;
    plain.nameFilters.clear();
    const std::optional<UserPrompts::SaveFileAnswer> unfiltered =
        prompts.askSaveFile(nullptr, plain);
    ASSERT_TRUE(unfiltered.has_value());
    EXPECT_TRUE(nameFilterOf(unfiltered).isEmpty());
}

/// The SVG export's request (SvgExport::exportParts(), step d; SvgExportTests reads it) in
/// @p directory, with the name of a component proposed.
[[nodiscard]] UserPrompts::SaveFileRequest svgExportRequest(const std::filesystem::path& directory)
{
    UserPrompts::SaveFileRequest request;
    request.nameFilters        = {FileNames::svgFilter(), FileNames::allFilesFilter()};
    request.directory          = directory;
    request.fileName           = QStringLiteral("Body tube-profile.svg");
    request.refuseIllegalNames = false;
    return request;
}

TEST_F(WidgetFileDialogTest, TheSvgExportsFileIsAskedForWithItsFilterAndTakenAsItIs)
{
    // BasicFrame.exportSvgProfilesAction()'s plain JFileChooser: FileHelper.SVG_FILTER chosen
    // beside the accept-all filter, the proposed file in the default directory, no title of its
    // own, no question about a file that exists (the export asks it, FileHelper.confirmWrite())
    // and no refusal of a name: the file comes back as it was typed, its extension still to be
    // forced (FileHelper.forceExtension()).
    WidgetUserPrompts                          prompts;
    FileDialogSeen                             seen;
    const UserPrompts::SaveFileRequest         request = svgExportRequest(directory().path());
    std::optional<UserPrompts::SaveFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog choose(ChooseFile{.file = path("x|y"), .seen = &seen});
        answer = prompts.askSaveFile(nullptr, request);
    }
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptSave);
    EXPECT_EQ(seen.fileMode, QFileDialog::AnyFile);
    EXPECT_EQ(seen.nameFilters,
              (QStringList{QStringLiteral("SVG files (*.svg)"), QStringLiteral("All Files (*)")}));
    EXPECT_EQ(seen.selectedFilter, QStringLiteral("SVG files (*.svg)"));
    EXPECT_FALSE(seen.confirmsOverwrite);
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    ASSERT_EQ(seen.proposed.size(), 1);
    EXPECT_EQ(QtStrings::toPath(seen.proposed.front()).filename(), "Body tube-profile.svg");
    EXPECT_EQ(savedFileOf(answer).filename(), "x|y");
    EXPECT_TRUE(isSamePath(savedDirectoryOf(answer), directory().path()));
    EXPECT_EQ(nameFilterOf(answer), QStringLiteral("SVG files (*.svg)"));

    // Cancel gives no file.
    const Gui::Test::NextModalDialog cancel(ChooseFile{.file = QString(), .seen = nullptr});
    EXPECT_EQ(prompts.askSaveFile(nullptr, request), std::nullopt);
}

TEST_F(WidgetUserPromptsTest, TheIllegalNameTextPutsInTheNameAsItIs)
{
    // String.format("... '%s' ... ' %c ' ...", fileName, c).
    EXPECT_EQ(WidgetUserPrompts::illegalFileNameText(QStringLiteral("a%1b:c.ork"), QChar(u':')),
              QStringLiteral("The filename 'a%1b:c.ork' may not contain the character ' : '. "
                             "Please remove it."));
}

/// Answers the decal question with Yes or No.
struct AnswerDecal
{
    bool yes;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<DecalNotFoundDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        (yes ? dialog->yesButton() : dialog->noButton())->click();
    }
};

TEST_F(WidgetFileDialogTest, AsksWhetherToLookForADecalFileAndThenForTheFile)
{
    // DecalNotFoundDialog.showDialog(): the question, then a file chooser in the
    // directory.
    WidgetUserPrompts                          prompts;
    const QString                              message = QStringLiteral("Could not find it.");
    std::optional<Gui::Test::NextModalDialog>  chooser;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog yes(
            ThenNext{.first  = AnswerDecal{.yes = true},
                     .second = ChooseFile{.file = path("b.png"), .seen = &seen},
                     .next   = &chooser});
        answer = prompts.askDecalFile(nullptr, message, directory().path());
    }
    chooser.reset();
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), directory().resolve("b.png")));
    EXPECT_EQ(seen.objectName, QStringLiteral("decalFileDialog"));
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    EXPECT_EQ(seen.fileMode, QFileDialog::ExistingFile);
    EXPECT_TRUE(seen.nameFilters.isEmpty() ||
                seen.nameFilters == QStringList{QStringLiteral("All Files (*)")});

    // No: no file chooser; Yes and then Cancel in the chooser: no file.
    {
        const Gui::Test::NextModalDialog no(AnswerDecal{.yes = false});
        EXPECT_EQ(prompts.askDecalFile(nullptr, message, directory().path()), std::nullopt);
    }
    {
        const Gui::Test::NextModalDialog yes(
            ThenNext{.first = AnswerDecal{.yes = true}, .second = ChooseFile{}, .next = &chooser});
        EXPECT_EQ(prompts.askDecalFile(nullptr, message, directory().path()), std::nullopt);
    }
    chooser.reset();
}

/// What the modal warnings dialog showed; closed with OK.
struct CloseWarningsDialog
{
    QString*     title;
    QStringList* lines;
    QStringList* items;

    void operator()(QWidget& widget) const
    {
        if (auto const* const warnings = qobject_cast<WarningDialog*>(&widget); warnings != nullptr)
        {
            *title = warnings->windowTitle();
            *lines = warnings->messageLines();
            *items = warnings->warningList().messages();
            warnings->buttonBox()->button(QDialogButtonBox::Ok)->click();
            return;
        }
        auto* const both = qobject_cast<ErrorWarningDialog*>(&widget);
        ASSERT_NE(both, nullptr);
        *title = both->windowTitle();
        *lines = both->messageLines();
        *items = both->errorList().messages() + both->warningList().messages();
        both->buttonBox()->button(QDialogButtonBox::Ok)->click();
    }
};

TEST_F(WidgetUserPromptsTest, ShowsTheWarningsAndTheErrors)
{
    WidgetUserPrompts prompts;
    QString           title;
    QStringList       lines;
    QStringList       items;
    {
        const Gui::Test::NextModalDialog close(
            CloseWarningsDialog{.title = &title, .lines = &lines, .items = &items});
        prompts.showWarnings(nullptr, {.title    = QStringLiteral("Warnings while opening file"),
                                       .lines    = {QStringLiteral("line")},
                                       .warnings = {QStringLiteral("warning")}});
    }
    EXPECT_EQ(title, QStringLiteral("Warnings while opening file"));
    EXPECT_EQ(lines, QStringList{QStringLiteral("line")});
    EXPECT_EQ(items, QStringList{QStringLiteral("warning")});

    const Gui::Test::NextModalDialog close(
        CloseWarningsDialog{.title = &title, .lines = &lines, .items = &items});
    prompts.showErrorsAndWarnings(nullptr,
                                  {.title    = QStringLiteral("Errors/Warnings while saving file"),
                                   .lines    = {QStringLiteral("line")},
                                   .errors   = {QStringLiteral("error")},
                                   .warnings = {QStringLiteral("warning")}});
    EXPECT_EQ(title, QStringLiteral("Errors/Warnings while saving file"));
    EXPECT_EQ(items, (QStringList{QStringLiteral("error"), QStringLiteral("warning")}));
}

/// Destroys the parent of the modal dialog, and so the dialog, while it is
/// open.
struct DestroyParent
{
    std::unique_ptr<QWidget>* parent;

    void operator()(QWidget& /*dialog*/) const { parent->reset(); }
};

TEST_F(WidgetUserPromptsTest, AQuestionWhoseParentIsDestroyedGivesItsCancellingAnswer)
{
    // The dialog the question is parented to can be deleted while the question is
    // open (run 2's configuration dialog by its window): each dialog is made for
    // its question (ModalDialog).
    WidgetUserPrompts prompts;
    auto              parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_FALSE(prompts.askOverwrite(parent.get(), QStringLiteral("rocket.ork")));
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        const UserPrompts::DiscardAnswer answer = prompts.askDiscardChanges(
            parent.get(), UserPrompts::DiscardQuestion::COMPONENT_CHANGES);
        EXPECT_FALSE(answer.discard);
        EXPECT_FALSE(answer.doNotAskAgain);
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askRockSimExport(parent.get()), RockSimExportAnswer{});
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askMonteCarloRuns(
                      parent.get(),
                      {.simulations = {QStringLiteral("Simulation 1")}, .dispersedRuns = 500}),
                  UserPrompts::MonteCarloRunsChoice::CANCEL);
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts
                      .askInsertPosition(parent.get(),
                                         UserPrompts::InsertPositionQuestion::BODY_COMPONENT)
                      .position,
                  UserPrompts::InsertPosition::CANCEL);
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askSaveChanges(parent.get(), QStringLiteral("Rocket")),
                  SaveChangesAnswer::CANCEL);
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        prompts.showMessage(parent.get(), {.severity = UserPrompts::Severity::ERROR,
                                           .title    = QStringLiteral("Saving failed"),
                                           .lines    = {QStringLiteral("gone")}});
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        Guard::Failure                   failure;
        failure.message = QStringLiteral("boom");
        EXPECT_EQ(prompts.showInternalError(parent.get(), failure),
                  UserPrompts::InternalErrorAnswer::CONTINUE);
    }
    EXPECT_EQ(parent, nullptr);
}

TEST_F(WidgetFileDialogTest, AFileQuestionWhoseParentIsDestroyedAsksNothingMore)
{
    WidgetUserPrompts prompts;
    auto              parent = std::make_unique<QWidget>();
    {
        // The save dialog goes with its parent: no storage options are asked after
        // it.
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askSaveFile(parent.get(), {.title              = QString(),
                                                     .nameFilters        = {},
                                                     .directory          = directory().path(),
                                                     .fileName           = QString(),
                                                     .saveSimulationData = true,
                                                     .refuseIllegalNames = false}),
                  std::nullopt);
    }
    parent = std::make_unique<QWidget>();
    {
        // The decal question goes with its parent: no file chooser after it.
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askDecalFile(parent.get(), QStringLiteral("gone"), directory().path()),
                  std::nullopt);
    }
    EXPECT_EQ(parent, nullptr);
}

/// What the CSV options question looked like.
struct CsvOptionsSeen
{
    QString         title;
    CsvOptionValues values;
};

/// Records the CSV options question, chooses 2 decimal places in it and OK, or Cancel when
/// @p cancel.
struct ChooseCsvOptions
{
    bool            cancel = false;
    CsvOptionsSeen* seen   = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CsvOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (seen != nullptr)
        {
            seen->title  = dialog->windowTitle();
            seen->values = dialog->values();
        }
        dialog->optionPanel().decimalPlacesSpinBox()->setValue(2);
        (cancel ? dialog->cancelButton() : dialog->okButton())->click();
    }
};

/// The CSV options of @p answer, nullopt without an answer.
[[nodiscard]] std::optional<CsvOptionValues> csvOptionsOf(
    const std::optional<UserPrompts::SaveFileAnswer>& answer)
{
    return answer.has_value() ? answer->csvOptions : std::nullopt;
}

/// The simulation table export's request (SimulationPanel::csvExportRequest()) in @p directory,
/// with the CSV options ";", 7 decimal places, no exponential notation and "%".
[[nodiscard]] UserPrompts::SaveFileRequest tableExportRequest(
    const std::filesystem::path& directory)
{
    CsvOptionValues options;
    options.fieldSeparator      = QStringLiteral(";");
    options.decimalPlaces       = 7;
    options.exponentialNotation = false;
    options.commentCharacter    = QStringLiteral("%");
    UserPrompts::SaveFileRequest request;
    request.title              = QStringLiteral("Save as CSV file");
    request.nameFilters        = {QStringLiteral("Comma Separated Files (*.csv)")};
    request.directory          = directory;
    request.fileName           = QStringLiteral("Rocket.csv");
    request.refuseIllegalNames = true;
    request.csvOptions         = options;
    return request;
}

TEST_F(WidgetFileDialogTest, ASaveWithCsvOptionsAsksForThemAfterTheFile)
{
    // The simulation table's export (U-M4-6): the file dialog, then the CSV options question
    // titled as the save, starting from the request's options; its OK answers both.
    WidgetUserPrompts                          prompts;
    std::optional<Gui::Test::NextModalDialog>  options;
    std::optional<UserPrompts::SaveFileAnswer> answer;
    FileDialogSeen                             seen;
    CsvOptionsSeen                             optionsSeen;
    const UserPrompts::SaveFileRequest         request = tableExportRequest(directory().path());
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("table.csv"), .seen = &seen},
                     .second = ChooseCsvOptions{.cancel = false, .seen = &optionsSeen},
                     .next   = &options});
        answer = prompts.askSaveFile(nullptr, request);
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isSamePath(savedFileOf(answer).parent_path(), directory().path()));
    EXPECT_EQ(savedFileOf(answer).filename(), "table.csv");
    EXPECT_EQ(storageOf(answer), std::nullopt);
    EXPECT_EQ(seen.title, QStringLiteral("Save as CSV file"));
    EXPECT_EQ(seen.nameFilters, QStringList{QStringLiteral("Comma Separated Files (*.csv)")});
    EXPECT_EQ(optionsSeen.title, QStringLiteral("Save as CSV file"));
    EXPECT_EQ(optionsSeen.values, request.csvOptions.value_or(CsvOptionValues{}));
    CsvOptionValues chosen = request.csvOptions.value_or(CsvOptionValues{});
    chosen.decimalPlaces   = 2;
    EXPECT_EQ(csvOptionsOf(answer), std::optional(chosen));
    options.reset();

    // Cancel in the CSV options cancels the save.
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("table.csv"), .seen = nullptr},
                     .second = ChooseCsvOptions{.cancel = true, .seen = nullptr},
                     .next   = &options});
        EXPECT_EQ(prompts.askSaveFile(nullptr, request), std::nullopt);
    }
    options.reset();

    // A cancelled file dialog asks no options (NextModalDialog fails a test on a dialog it does
    // not answer).
    {
        const Gui::Test::NextModalDialog cancel(ChooseFile{.file = QString(), .seen = nullptr});
        EXPECT_EQ(prompts.askSaveFile(nullptr, request), std::nullopt);
    }

    // The file dialog goes with its parent: no options are asked after it.
    auto parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(prompts.askSaveFile(parent.get(), request), std::nullopt);
    }
    EXPECT_EQ(parent, nullptr);
}

/// What the CSV options question showed of its panel's comment options.
struct CommentOptionsSeen
{
    QString     title;
    std::string baseClassName;
    QStringList texts;
    QStringList toolTips;
};

/// Records the CSV options question's panel, unticks its first comment option (if any) and answers
/// OK.
struct UntickFirstCommentOption
{
    CommentOptionsSeen* seen = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CsvOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        const CsvOptionPanel& panel = dialog->optionPanel();
        seen->title                 = dialog->windowTitle();
        seen->baseClassName         = panel.baseClassName();
        for (std::size_t i = 0; i < panel.optionCount(); ++i)
        {
            seen->texts.append(panel.optionCheckBox(i)->text());
            seen->toolTips.append(panel.optionCheckBox(i)->toolTip());
        }
        // Answered whatever it shows, so that no test waits on it.
        if (panel.optionCount() > 0)
        {
            panel.optionCheckBox(0)->setChecked(false);
        }
        dialog->okButton()->click();
    }
};

TEST_F(WidgetFileDialogTest, ASavesCommentOptionsAreAskedWithItsCsvOptions)
{
    // The optimizer's Save path (GeneralOptimizationDialog.savePath()): the CSV options of the
    // class GeneralOptimizationDialog with its comment option "Include header line", after a file
    // dialog without a title of its own (Java's SaveFileChooser), whose title they take.
    WidgetUserPrompts                         prompts;
    std::optional<Gui::Test::NextModalDialog> options;
    FileDialogSeen                            fileSeen;
    CommentOptionsSeen                        seen;
    UserPrompts::SaveFileRequest              request = tableExportRequest(directory().path());
    request.title.clear();
    CsvOptionValues values    = request.csvOptions.value_or(CsvOptionValues{});
    values.commentOptions     = {true};
    request.csvOptions        = values;
    request.csvBaseClassName  = std::string(CsvOptionPreferences::kGeneralOptimizationDialog);
    request.csvCommentOptions = {
        {.text = QStringLiteral("Include header line"), .toolTip = QStringLiteral("The tip.")}};
    std::optional<UserPrompts::SaveFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog choose(
            ThenNext{.first  = ChooseFile{.file = path("path.csv"), .seen = &fileSeen},
                     .second = UntickFirstCommentOption{.seen = &seen},
                     .next   = &options});
        answer = prompts.askSaveFile(nullptr, request);
    }
    options.reset();
    EXPECT_FALSE(fileSeen.title.isEmpty());
    EXPECT_EQ(seen.title, fileSeen.title);
    EXPECT_EQ(seen.baseClassName, "GeneralOptimizationDialog");
    EXPECT_EQ(seen.texts, QStringList{QStringLiteral("Include header line")});
    EXPECT_EQ(seen.toolTips, QStringList{QStringLiteral("The tip.")});
    CsvOptionValues chosen = request.csvOptions.value_or(CsvOptionValues{});
    chosen.commentOptions  = {false};
    EXPECT_EQ(csvOptionsOf(answer), std::optional(chosen));
}

/// Answers the next popup menu that the code under test opens (QMenu::exec()), as
/// NextModalDialog answers a modal dialog: armed right before the call, it polls from the menu's
/// event loop for the active popup and hands it to the action, once. A menu that does not appear
/// within NextModalDialog::kTimeout fails the test, and so does one that never comes.
class NextPopupMenu
{
public:
    explicit NextPopupMenu(Gui::Test::NextModalDialog::Action action) : m_action(std::move(action))
    {
        m_timer.setInterval(std::chrono::milliseconds(1));
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this] { poll(); });
        m_elapsed.start();
        m_timer.start();
    }

    ~NextPopupMenu()
    {
        m_timer.stop();
        if (!m_acted)
        {
            ADD_FAILURE() << "no popup menu was shown to answer";
        }
    }

    NextPopupMenu(const NextPopupMenu&)            = delete;
    NextPopupMenu& operator=(const NextPopupMenu&) = delete;
    NextPopupMenu(NextPopupMenu&&)                 = delete;
    NextPopupMenu& operator=(NextPopupMenu&&)      = delete;

private:
    void poll()
    {
        QWidget* const menu = QApplication::activePopupWidget();
        if (menu != nullptr && menu->isVisible())
        {
            m_timer.stop();
            m_acted = true;
            m_action(*menu);
            return;
        }
        if (m_elapsed.durationElapsed() > Gui::Test::NextModalDialog::kTimeout)
        {
            m_timer.stop();
            m_acted = true;
            ADD_FAILURE() << "no popup menu appeared";
        }
    }

    Gui::Test::NextModalDialog::Action m_action;
    QTimer                             m_timer;
    QElapsedTimer                      m_elapsed;
    bool                               m_acted = false;
};

/// What a popup menu looked like: its objectName, its items ("<objectName>:<text>") and where it
/// opened.
struct MenuSeen
{
    QString     objectName;
    QStringList items;
    QPoint      position;
};

/// Records the popup menu and chooses its item named @p item with the keys (Return on it), or
/// closes it (Escape) for an empty one.
struct ChooseMenuItem
{
    QString   item;
    MenuSeen* seen = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const menu = qobject_cast<QMenu*>(&widget);
        ASSERT_NE(menu, nullptr);
        if (seen != nullptr)
        {
            record(*menu);
        }
        if (item.isEmpty())
        {
            QTest::keyClick(menu, Qt::Key_Escape);
            return;
        }
        auto* const action = menu->findChild<QAction*>(item);
        ASSERT_NE(action, nullptr);
        menu->setActiveAction(action);
        QTest::keyClick(menu, Qt::Key_Return);
    }

    void record(const QMenu& menu) const
    {
        seen->objectName = menu.objectName();
        seen->position   = menu.pos();
        for (const QAction* action : menu.actions())
        {
            seen->items.append(action->objectName() + QChar(u':') + action->text());
        }
    }
};

/// A request for a file or a directory, as the preferences' Add makes one, starting in
/// @p directory.
[[nodiscard]] UserPrompts::OpenFileRequest fileOrDirectoryRequest(
    const std::filesystem::path& directory)
{
    UserPrompts::OpenFileRequest request;
    request.title              = QStringLiteral("Add");
    request.nameFilters        = {QStringLiteral("OpenRocket designs (*.ork *.ork.gz)"),
                                  QStringLiteral("Images (*.png)")};
    request.directory          = directory;
    request.selectedNameFilter = QStringLiteral("Images (*.png)");
    request.selection          = UserPrompts::OpenFileSelection::FILES_AND_DIRECTORIES;
    request.approveButtonText  = QStringLiteral("Add");
    return request;
}

/// Where the window and its button are in the menu's test.
constexpr QRect kWindowGeometry{100, 100, 300, 200};
constexpr QRect kButtonGeometry{10, 20, 80, 30};

TEST_F(WidgetFileDialogTest, AFileOrADirectoryIsChosenInAMenuFirst)
{
    // GeneralPreferencesPanel's Add (the user's decision U-M3-6c): the menu "File..." /
    // "Directory..." below the button that asks, then the platform's file dialog for the
    // request.
    WidgetUserPrompts prompts;
    QWidget           window;
    window.setGeometry(kWindowGeometry);
    auto* const button = makeChild<QPushButton>(&window, QStringLiteral("Add"));
    button->setGeometry(kButtonGeometry);
    MenuSeen                                   menu;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::OffscreenPopupWarnings warnings;
        const NextPopupMenu choose(ChooseMenuItem{.item = QStringLiteral("file"), .seen = &menu});
        const Gui::Test::NextModalDialog file(ChooseFile{.file = path("b.png"), .seen = &seen});
        answer = prompts.askOpenFiles(button, fileOrDirectoryRequest(directory().path()));
    }
    EXPECT_EQ(menu.objectName, QStringLiteral("fileOrDirectoryMenu"));
    EXPECT_EQ(menu.items, (QStringList{QStringLiteral("file:File..."),
                                       QStringLiteral("directory:Directory...")}));
    EXPECT_EQ(menu.position, button->mapToGlobal(QPoint(0, button->height())));
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), directory().resolve("b.png")));
    EXPECT_TRUE(isSamePath(openedDirectoryOf(answer), directory().path()));
    EXPECT_EQ(seen.objectName, QStringLiteral("openFileDialog"));
    EXPECT_EQ(seen.title, QStringLiteral("Add"));
    EXPECT_EQ(seen.nameFilters, (QStringList{QStringLiteral("OpenRocket designs (*.ork *.ork.gz)"),
                                             QStringLiteral("Images (*.png)")}));
    EXPECT_EQ(seen.selectedFilter, QStringLiteral("Images (*.png)"));
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    EXPECT_EQ(seen.fileMode, QFileDialog::ExistingFile);
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptOpen);
    EXPECT_EQ(seen.acceptLabel, QStringLiteral("Add"));
    // The platform's own dialog where it has one.
    EXPECT_FALSE(seen.qtDialog);
}

TEST_F(WidgetFileDialogTest, ADirectoryAloneIsChosenInTheFolderDialogWithoutAMenu)
{
    // OpenFileSelection::DIRECTORY (SaveFileChooser.configureForTargets()'s DIRECTORY mode, the
    // directory of a multi-decal export): the folder dialog at once.
    WidgetUserPrompts           prompts;
    const std::filesystem::path decals = directory().resolve("decals");
    std::filesystem::create_directory(decals);
    UserPrompts::OpenFileRequest request;
    request.directory = directory().path();
    request.selection = UserPrompts::OpenFileSelection::DIRECTORY;
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::NextModalDialog folder(
            ChooseFile{.file = QtStrings::fromPath(decals), .seen = &seen});
        answer = prompts.askOpenFiles(nullptr, request);
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), decals));
    EXPECT_EQ(seen.objectName, QStringLiteral("openDirectoryDialog"));
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    EXPECT_EQ(seen.fileMode, QFileDialog::Directory);
    EXPECT_TRUE(seen.showDirsOnly);
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptOpen);
    EXPECT_FALSE(seen.qtDialog);
}

TEST_F(WidgetFileDialogTest, ADirectoryIsChosenInTheFolderDialog)
{
    WidgetUserPrompts           prompts;
    const std::filesystem::path motors = directory().resolve("motors");
    std::filesystem::create_directory(motors);
    FileDialogSeen                             seen;
    std::optional<UserPrompts::OpenFileAnswer> answer;
    {
        const Gui::Test::OffscreenPopupWarnings warnings;
        const NextPopupMenu choose(ChooseMenuItem{.item = QStringLiteral("directory")});
        const Gui::Test::NextModalDialog folder(
            ChooseFile{.file = QtStrings::fromPath(motors), .seen = &seen});
        answer = prompts.askOpenFiles(nullptr, fileOrDirectoryRequest(directory().path()));
    }
    ASSERT_TRUE(answer.has_value());
    EXPECT_TRUE(isFile(filesOf(answer), motors));
    EXPECT_EQ(seen.objectName, QStringLiteral("openDirectoryDialog"));
    EXPECT_EQ(seen.title, QStringLiteral("Add"));
    EXPECT_TRUE(isDirectory(seen.directory, directory().path()));
    EXPECT_EQ(seen.fileMode, QFileDialog::Directory);
    EXPECT_TRUE(seen.showDirsOnly);
    EXPECT_EQ(seen.acceptMode, QFileDialog::AcceptOpen);
    EXPECT_EQ(seen.acceptLabel, QStringLiteral("Add"));
    EXPECT_FALSE(seen.qtDialog);
}

TEST_F(WidgetFileDialogTest, AFileOrDirectoryMenuClosedWithoutAChoiceShowsNoDialog)
{
    // No dialog is armed: one would hang here.
    WidgetUserPrompts                       prompts;
    const Gui::Test::OffscreenPopupWarnings warnings;
    const NextPopupMenu                     close(ChooseMenuItem{});
    EXPECT_EQ(prompts.askOpenFiles(nullptr, fileOrDirectoryRequest(directory().path())),
              std::nullopt);
}

TEST_F(WidgetFileDialogTest, AFileOrDirectoryQuestionWhoseParentGoesWithItsMenuShowsNoDialog)
{
    // The menu is the child of the question's parent and goes with it (proved under ASan).
    WidgetUserPrompts                       prompts;
    auto                                    parent = std::make_unique<QWidget>();
    const Gui::Test::OffscreenPopupWarnings warnings;
    const NextPopupMenu                     destroy(DestroyParent{.parent = &parent});
    EXPECT_EQ(prompts.askOpenFiles(parent.get(), fileOrDirectoryRequest(directory().path())),
              std::nullopt);
    EXPECT_EQ(parent, nullptr);
}

/// A rename's "Save as default" callback that counts its calls.
struct CountSaveAsDefault
{
    int* count;

    void operator()(QWidget* /*dialog*/, const QString& /*name*/) const { ++*count; }
};

/// @p answer's choice, or a test failure and a default choice when there is none. (A plain if is
/// what clang-tidy's unchecked-optional-access check follows; it cannot see through ASSERT_TRUE.)
template <class Choice>
[[nodiscard]] Choice required(const std::optional<Choice>& answer)
{
    if (!answer.has_value())
    {
        ADD_FAILURE() << "no answer";
        return {};
    }
    return *answer;
}

/// Checks that the modal dialog is a @p Dialog parented to @p parent, then
/// clicks its OK.
template <class Dialog>
struct ExpectDialogAndOk
{
    const QWidget* parent;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<Dialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->parentWidget(), parent);
        dialog->okButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, AskIgnitionIsOpenRocketsIgnitionSelectionDialog)
{
    // OK answers what the dialog started with: the request's radio button, event
    // and delay.
    WidgetUserPrompts                 prompts;
    QWidget                           parent;
    const UserPrompts::IgnitionChoice initial{
        .scope = UserPrompts::ConfigurationScope::THIS_CONFIGURATION,
        .event = IgnitionEvent::BURNOUT,
        .delay = 1.5};
    const Gui::Test::NextModalDialog ok(
        ExpectDialogAndOk<IgnitionSelectionDialog>{.parent = &parent});
    const UserPrompts::IgnitionChoice answer = required(prompts.askIgnition(
        &parent, {.configurationName = QStringLiteral("[B4-4]"), .initial = initial}));
    EXPECT_EQ(answer.scope, initial.scope);
    EXPECT_EQ(answer.event, initial.event);
    EXPECT_EQ(answer.delay, initial.delay);
}

TEST_F(WidgetUserPromptsTest, AskDeploymentIsOpenRocketsDeploymentSelectionDialog)
{
    WidgetUserPrompts       prompts;
    QWidget                 parent;
    DeploymentConfiguration deployment;
    deployment.setDeployEvent(DeploymentConfiguration::DeployEvent::ALTITUDE);
    deployment.setDeployAltitude(150);
    deployment.setDeployDelay(2);
    const Gui::Test::NextModalDialog ok(
        ExpectDialogAndOk<DeploymentSelectionDialog>{.parent = &parent});
    const UserPrompts::DeploymentChoice answer = required(prompts.askDeployment(
        &parent, {.configurationName = QStringLiteral("[B4-4]"),
                  .initial     = {.scope      = UserPrompts::ConfigurationScope::ALL_CONFIGURATIONS,
                                  .deployment = deployment},
                  .bottomStage = false}));
    EXPECT_EQ(answer.scope, UserPrompts::ConfigurationScope::ALL_CONFIGURATIONS);
    EXPECT_EQ(answer.deployment, deployment);
}

TEST_F(WidgetUserPromptsTest, AskSeparationIsOpenRocketsSeparationSelectionDialog)
{
    WidgetUserPrompts            prompts;
    QWidget                      parent;
    StageSeparationConfiguration separation;
    separation.setSeparationEvent(
        StageSeparationConfiguration::SeparationEvent::ALTITUDE_ASCENDING);
    separation.setSeparationAltitude(300);
    separation.setSeparationDelay(0.5);
    const Gui::Test::NextModalDialog ok(
        ExpectDialogAndOk<SeparationSelectionDialog>{.parent = &parent});
    const UserPrompts::SeparationChoice answer = required(prompts.askSeparation(
        &parent, {.configurationName = QStringLiteral("[H148R-0; H148R-0]"),
                  .initial = {.scope      = UserPrompts::ConfigurationScope::THIS_CONFIGURATION,
                              .separation = separation}}));
    EXPECT_EQ(answer.scope, UserPrompts::ConfigurationScope::THIS_CONFIGURATION);
    EXPECT_EQ(answer.separation.getSeparationEvent(), separation.getSeparationEvent());
    EXPECT_EQ(answer.separation.getSeparationAltitude(), 300.0);
    EXPECT_EQ(answer.separation.getSeparationDelay(), 0.5);
}

/// Checks that the modal dialog is a RenameConfigDialog parented to @p parent,
/// then clicks "Save as default" and OK.
struct SaveAsDefaultThenOk
{
    const QWidget* parent;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<RenameConfigDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->parentWidget(), parent);
        dialog->saveAsDefaultButton().click();
        dialog->okButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, AskRenameConfigurationIsOpenRocketsRenameConfigDialog)
{
    WidgetUserPrompts                            prompts;
    QWidget                                      parent;
    int                                          savedAsDefault = 0;
    const Gui::Test::NextModalDialog             answering(SaveAsDefaultThenOk{.parent = &parent});
    const UserPrompts::RenameConfigurationAnswer answer = prompts.askRenameConfiguration(
        &parent, {.name          = QStringLiteral("[{motors}]"),
                  .saveAsDefault = CountSaveAsDefault{.count = &savedAsDefault}});
    EXPECT_EQ(answer.action, UserPrompts::RenameAction::RENAME);
    EXPECT_EQ(answer.name, QStringLiteral("[{motors}]"));
    EXPECT_EQ(savedAsDefault, 1);
}

TEST_F(WidgetUserPromptsTest, AValueQuestionWhoseParentIsDestroyedAnswersNothing)
{
    // The tab's window can go while its question is open (another window's event,
    // a timer): each dialog is made for its question (ModalDialog). Proved under
    // ASan.
    WidgetUserPrompts prompts;
    auto              parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_FALSE(prompts
                         .askIgnition(parent.get(), {.configurationName = QStringLiteral("[B4-4]"),
                                                     .initial           = {}})
                         .has_value());
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_FALSE(
            prompts
                .askDeployment(parent.get(), {.configurationName = QStringLiteral("[B4-4]"),
                                              .initial           = {},
                                              .bottomStage       = true})
                .has_value());
    }
    parent = std::make_unique<QWidget>();
    {
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_FALSE(
            prompts
                .askSeparation(parent.get(),
                               {.configurationName = QStringLiteral("[B4-4]"), .initial = {}})
                .has_value());
    }
    parent = std::make_unique<QWidget>();
    {
        int                              savedAsDefault = 0;
        const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
        EXPECT_EQ(
            prompts
                .askRenameConfiguration(
                    parent.get(), {.name          = QStringLiteral("[{motors}]"),
                                   .saveAsDefault = CountSaveAsDefault{.count = &savedAsDefault}})
                .action,
            UserPrompts::RenameAction::CANCEL);
        EXPECT_EQ(savedAsDefault, 0);
    }
    EXPECT_EQ(parent, nullptr);
}

/// A rename's "Save as default" that destroys the parent of the dialog, and so
/// the dialog (as a window closed during the message it shows would).
struct DestroyParentOnSaveAsDefault
{
    std::unique_ptr<QWidget>* parent;

    void operator()(QWidget* /*dialog*/, const QString& /*name*/) const { parent->reset(); }
};

/// Clicks "Save as default" of the rename dialog.
struct ClickSaveAsDefault
{
    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<RenameConfigDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        dialog->saveAsDefaultButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, ASaveAsDefaultThatTakesTheDialogAlongCancelsTheRename)
{
    // The dialog goes inside its own button's click (proved under ASan).
    WidgetUserPrompts                            prompts;
    auto                                         parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog             click(ClickSaveAsDefault{});
    const UserPrompts::RenameConfigurationAnswer answer = prompts.askRenameConfiguration(
        parent.get(), {.name          = QStringLiteral("[{motors}]"),
                       .saveAsDefault = DestroyParentOnSaveAsDefault{.parent = &parent}});
    EXPECT_EQ(answer.action, UserPrompts::RenameAction::CANCEL);
    EXPECT_EQ(parent, nullptr);
}

/// The text of OpenRocket's warning about a thrust-curve file @p file that its loader refused
/// with @p message (MotorDatabaseLoader.loadFile(), without the paragraph's width).
[[nodiscard]] QString thrustCurveWarning(const QString& message, const QString& file)
{
    return QStringLiteral("<html><body><p><i>") + message +
           QStringLiteral("</i>.<br><br>Thrust curve <b>") + file +
           QStringLiteral(
               "</b> will be ignored during import.<br>You can try replacing, deleting "
               "or manually editing the thrust curve file to fix this issue."
               "</p></body></html>");
}

/// The text of OpenRocket's warning about a component preset file @p file that could not be
/// read (ComponentPresetDatabaseLoader.showLoadingErrorDialog(), without the paragraph's width).
[[nodiscard]] QString componentPresetWarning(const QString& message, const QString& file)
{
    return QStringLiteral("<html><body><p><i>") + message +
           QStringLiteral("</i>.<br><br>Component preset <b>") + file +
           QStringLiteral(
               "</b> will be ignored during import.<br>You can try replacing, deleting "
               "or manually editing the component preset file to fix this issue."
               "</p></body></html>");
}

TEST_F(WidgetUserPromptsTest, ShowsTheStartsDatabaseProblemsInOneMessage)
{
    const std::filesystem::path motorFile = std::filesystem::path("motors") / "broken.eng";
    const std::vector<UserPrompts::DatabaseProblem> problems{
        {.database = UserPrompts::DatabaseKind::THRUST_CURVES,
         .file     = motorFile,
         .message  = QStringLiteral("Illegal number")},
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS,
         .file     = "broken.orc",
         .message  = QStringLiteral("Unexpected end of file")}};
    WidgetUserPrompts                prompts;
    QStringList                      lines;
    QString                          title;
    const Gui::Test::NextModalDialog close(CloseMessage{.lines = &lines, .title = &title});
    prompts.showDatabaseProblems(nullptr, problems);
    EXPECT_EQ(title, QStringLiteral(
                         "Error upon thrust curve import / Error upon component preset import"));
    EXPECT_EQ(lines, (QStringList{thrustCurveWarning(QStringLiteral("Illegal number"),
                                                     QtStrings::fromPath(motorFile)),
                                  componentPresetWarning(QStringLiteral("Unexpected end of file"),
                                                         QStringLiteral("broken.orc"))}));
}

TEST_F(WidgetUserPromptsTest, TheDatabaseProblemsAreTitledAfterTheirDatabase)
{
    const std::vector<UserPrompts::DatabaseProblem> motors{
        {.database = UserPrompts::DatabaseKind::THRUST_CURVES, .file = "a.eng", .message = {}},
        {.database = UserPrompts::DatabaseKind::THRUST_CURVES, .file = "b.rse", .message = {}}};
    EXPECT_EQ(WidgetUserPrompts::databaseProblemsTitle(motors),
              QStringLiteral("Error upon thrust curve import"));
    EXPECT_EQ(WidgetUserPrompts::databaseProblemLines(motors).size(), 2);
    const std::vector<UserPrompts::DatabaseProblem> presets{
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS, .file = "a.orc", .message = {}}};
    EXPECT_EQ(WidgetUserPrompts::databaseProblemsTitle(presets),
              QStringLiteral("Error upon component preset import"));
}

TEST_F(WidgetUserPromptsTest, TheDatabaseProblemsShowTheFileAndTheMessageAsTheyAre)
{
    // OpenRocket's HTML would read them as markup.
    const std::vector<UserPrompts::DatabaseProblem> problems{
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS,
         .file     = "a<b>&c.orc",
         .message  = QStringLiteral("Expected '<' & more")}};
    EXPECT_EQ(WidgetUserPrompts::databaseProblemLines(problems),
              QStringList{componentPresetWarning(QStringLiteral("Expected '&lt;' &amp; more"),
                                                 QStringLiteral("a&lt;b&gt;&amp;c.orc"))});
}

TEST_F(WidgetUserPromptsTest, AThrustCurveMessageKeepsTheLineBreaksOfOpenRocketsMessages)
{
    // RASPMotorLoader's messages hold "<br>" and "&nbsp" for this warning: they stay markup
    // ("&nbsp" with the ';' Qt needs). Any other '<' or '&', the file's name, and a preset
    // file's message, are text.
    const std::vector<UserPrompts::DatabaseProblem> problems{
        {.database = UserPrompts::DatabaseKind::THRUST_CURVES,
         .file     = "a<br>&nbsp.eng",
         .message  = QStringLiteral("Illegal file format.<br>&nbsp x &nbsp; y < z & more")},
        {.database = UserPrompts::DatabaseKind::COMPONENT_PRESETS,
         .file     = "b.orc",
         .message  = QStringLiteral("a<br>&nbsp b")}};
    EXPECT_EQ(WidgetUserPrompts::databaseProblemLines(problems),
              (QStringList{
                  thrustCurveWarning(
                      QStringLiteral("Illegal file format.<br>&nbsp; x &nbsp; y &lt; z &amp; more"),
                      QStringLiteral("a&lt;br&gt;&amp;nbsp.eng")),
                  componentPresetWarning(QStringLiteral("a&lt;br&gt;&amp;nbsp b"),
                                         QStringLiteral("b.orc"))}));
}

/// Records whether the message of the database problems wraps its lines at 400 pixels (as
/// OpenRocket's paragraphs), scrolls them in an area that holds every line or that is no
/// taller than two thirds of the screen, and fits the screen, and closes it.
struct CheckWrappedProblems
{
    /// OpenRocket's "<p style='width: 400px;'>".
    static constexpr int kWidth = 400;

    bool* wrapped;
    bool* fits;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<DetailDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        ASSERT_NE(dialog->messageArea(), nullptr);
        *wrapped = std::ranges::all_of(dialog->messageLabels(), [](const QLabel* label) {
            return label->wordWrap() && label->minimumWidth() == kWidth &&
                   label->maximumWidth() == kWidth;
        });
        ASSERT_NE(dialog->screen(), nullptr);
        const int screenHeight = dialog->screen()->availableGeometry().height();
        *fits = dialog->messageArea()->height() <=
                    static_cast<int>(screenHeight * DetailDialog::kMaximumScreenShare) &&
                dialog->height() < screenHeight;
        dialog->buttonBox()->button(QDialogButtonBox::Ok)->click();
    }
};

TEST_F(WidgetUserPromptsTest, TheMessageOfManyDatabaseProblemsScrolls)
{
    // One line for each of 60 files would be some 6000 pixels tall.
    constexpr std::size_t                           kFiles = 60;
    const std::vector<UserPrompts::DatabaseProblem> problems(
        kFiles, {.database = UserPrompts::DatabaseKind::THRUST_CURVES,
                 .file     = std::filesystem::path("motors") / "broken.eng",
                 .message  = QStringLiteral("Illegal file format. Could not convert value to a "
                                            "number.<br>Verify that each number is correctly "
                                            "formatted.")});
    WidgetUserPrompts                prompts;
    bool                             wrapped = false;
    bool                             fits    = false;
    const Gui::Test::NextModalDialog check(
        CheckWrappedProblems{.wrapped = &wrapped, .fits = &fits});
    prompts.showDatabaseProblems(nullptr, problems);
    EXPECT_TRUE(wrapped);
    EXPECT_TRUE(fits);
}

// ------------------------------------------------------ Milestone 5, run 2, part A4: Edit decal

/// Answers "Edit decal": checks that it is EditDecalDialog over @p parent, then "all" and OK.
struct AllThenOk
{
    QWidget* parent = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<EditDecalDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->parentWidget(), parent);
        ASSERT_NE(dialog->allRadio(), nullptr);
        dialog->allRadio()->click();
        dialog->okButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, AskEditDecalIsOpenRocketsEditDecalDialog)
{
    WidgetUserPrompts                                 prompts;
    QWidget                                           parent;
    const Gui::Test::NextModalDialog                  answering(AllThenOk{.parent = &parent});
    const std::optional<UserPrompts::EditDecalAnswer> answer = prompts.askEditDecal(
        &parent, {.askForEditor = true, .usageCount = 2, .editorDirectory = {}});
    EXPECT_EQ(answer, (UserPrompts::EditDecalAnswer{.editOne         = false,
                                                    .useSystemEditor = true,
                                                    .commandLine     = QString(),
                                                    .rememberEditor  = false}));
}

// ------------------------------------------------- Milestone 5, run 2, part A5: Create texture

/// Answers "Create texture": checks that it is TextureCreationDialog over @p parent with the
/// request's fields, then a resolution of 50 and OK.
struct ResolutionThenOk
{
    QWidget* parent = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<TextureCreationDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->parentWidget(), parent);
        EXPECT_EQ(dialog->fileNameField().text(), QStringLiteral("nose-cone"));
        EXPECT_EQ(dialog->outlineBox(), nullptr);
        dialog->dpiSpinner().setValue(50.0);
        dialog->okButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, AskTextureCreationIsOpenRocketsTextureCreationDialog)
{
    WidgetUserPrompts                         prompts;
    QWidget                                   parent;
    const Gui::Test::NextModalDialog          answering(ResolutionThenOk{.parent = &parent});
    const UserPrompts::TextureCreationRequest request{
        .initial = {.dpi             = 300.0,
                    .fileName        = QStringLiteral("nose-cone"),
                    .resetTransforms = true,
                    .drawOutline     = true,
                    .outlineWidth    = 1,
                    .outlineColor    = QColor(0, 0, 0)},
        .finSet  = false};
    const std::optional<UserPrompts::TextureCreationSettings> answer =
        prompts.askTextureCreation(&parent, request);
    EXPECT_EQ(answer, (UserPrompts::TextureCreationSettings{.dpi      = 50.0,
                                                            .fileName = QStringLiteral("nose-cone"),
                                                            .resetTransforms = true,
                                                            .drawOutline     = false,
                                                            .outlineWidth    = 0,
                                                            .outlineColor    = QColor(0, 0, 0)}));
}

// ------------------------------------------------------------------ askCustomMaterial (M5, M1)

/// Checks that the modal dialog is a CustomMaterialDialog parented to @p parent, names the
/// material "Oak" and clicks OK.
struct NameTheMaterialAndOk
{
    const QWidget* parent;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CustomMaterialDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        EXPECT_EQ(dialog->parentWidget(), parent);
        EXPECT_EQ(dialog->windowModality(), Qt::ApplicationModal);
        dialog->nameField().setText(QStringLiteral(" Oak "));
        dialog->okButton().click();
    }
};

TEST_F(WidgetUserPromptsTest, AskCustomMaterialIsOpenRocketsCustomMaterialDialog)
{
    // A material combo box's "Add custom material" of a surface material: the dialog's fields,
    // the name trimmed.
    WidgetUserPrompts                       prompts;
    QWidget                                 parent;
    const Gui::Test::NextModalDialog        ok(NameTheMaterialAndOk{.parent = &parent});
    const UserPrompts::CustomMaterialAnswer answer = required(prompts.askCustomMaterial(
        &parent, {.title         = QStringLiteral("Define custom material"),
                  .note          = QString(),
                  .material      = Material::newMaterial(Material::Type::SURFACE, "Silk", 0.06,
                                                         MaterialGroup::FABRICS, false),
                  .copyTypeOnly  = true,
                  .addToDatabase = false}));
    EXPECT_EQ(answer, (UserPrompts::CustomMaterialAnswer{.type    = Material::Type::SURFACE,
                                                         .name    = QStringLiteral("Oak"),
                                                         .density = 0.0,
                                                         .inPlaneShearModulus = 0.0,
                                                         .group         = MaterialGroup::CUSTOM,
                                                         .addToDatabase = false}));
}

TEST_F(WidgetUserPromptsTest, ACustomMaterialQuestionWhoseParentIsDestroyedAnswersNothing)
{
    // The configuration dialog can go while the question is open (its window closed by another
    // event): the dialog is made for the question (ModalDialog). Proved under ASan.
    WidgetUserPrompts                prompts;
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
    EXPECT_FALSE(prompts
                     .askCustomMaterial(parent.get(), {.title         = QStringLiteral("x"),
                                                       .note          = QString(),
                                                       .material      = std::nullopt,
                                                       .copyTypeOnly  = false,
                                                       .addToDatabase = true})
                     .has_value());
    EXPECT_EQ(parent, nullptr);
}

// ----------------------------------------------------------------------- askScale (M5, M4)

/// Edit > Scale... with a leaf component selected (ScaleDialog's request).
[[nodiscard]] UserPrompts::ScaleRequest leafScaleRequest()
{
    return {.scopes       = {UserPrompts::ScaleScope::ROCKET, UserPrompts::ScaleScope::SELECTION},
            .initialScope = UserPrompts::ScaleScope::SELECTION,
            .initialSize  = 0.05,
            .scaleMassEnabled = true};
}

/// Expects @p dialog to be the ScaleDialog of leafScaleRequest() over @p parent.
void expectTheLeafScaleDialog(const ScaleDialog& dialog, const QWidget* parent)
{
    EXPECT_EQ(dialog.parentWidget(), parent);
    EXPECT_EQ(dialog.windowModality(), Qt::ApplicationModal);
    EXPECT_EQ(dialog.windowTitle(), QStringLiteral("Scale design"));
    EXPECT_EQ(dialog.selectionOption().currentText(), QStringLiteral("Only selected component(s)"));
}

/// Checks that the modal dialog is the ScaleDialog of leafScaleRequest() parented to @p parent,
/// types 200 % into its multiplier and clicks Scale; with @p cancel clicks Cancel, with @p escape
/// presses Escape instead.
struct ScaleByTwo
{
    const QWidget* parent;
    bool           cancel = false;
    bool           escape = false;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<ScaleDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        expectTheLeafScaleDialog(*dialog, parent);
        DoubleBinding& multiplier = *dialog->multiplier();
        ASSERT_TRUE(multiplier.commitText("200"));
        if (escape)
        {
            QTest::keyClick(dialog, Qt::Key_Escape);
            return;
        }
        (cancel ? dialog->cancelButton() : dialog->scaleButton()).click();
    }
};

TEST_F(WidgetUserPromptsTest, AskScaleIsOpenRocketsScaleDialogOverItsWindow)
{
    // Edit > Scale... over its window (U-M5-7): the choice made with Scale.
    WidgetUserPrompts                prompts;
    QWidget                          parent;
    const Gui::Test::NextModalDialog scale(ScaleByTwo{.parent = &parent});
    const UserPrompts::ScaleChoice answer = required(prompts.askScale(&parent, leafScaleRequest()));
    EXPECT_EQ(answer, (UserPrompts::ScaleChoice{.scope        = UserPrompts::ScaleScope::SELECTION,
                                                .multiplier   = 2.0,
                                                .scaleMass    = true,
                                                .scaleOffsets = false}));
}

TEST_F(WidgetUserPromptsTest, CancelAndEscapeOfTheScaleDialogAnswerNothing)
{
    WidgetUserPrompts prompts;
    QWidget           parent;
    {
        const Gui::Test::NextModalDialog cancel(ScaleByTwo{.parent = &parent, .cancel = true});
        EXPECT_FALSE(prompts.askScale(&parent, leafScaleRequest()).has_value());
    }
    const Gui::Test::NextModalDialog escape(ScaleByTwo{.parent = &parent, .escape = true});
    EXPECT_FALSE(prompts.askScale(&parent, leafScaleRequest()).has_value());
}

TEST_F(WidgetUserPromptsTest, AScaleQuestionWhoseParentIsDestroyedAnswersNothing)
{
    // The window can go while the question is open: the dialog is made for the question
    // (ModalDialog). Proved under ASan.
    WidgetUserPrompts                prompts;
    auto                             parent = std::make_unique<QWidget>();
    const Gui::Test::NextModalDialog destroy(DestroyParent{.parent = &parent});
    EXPECT_FALSE(prompts.askScale(parent.get(), leafScaleRequest()).has_value());
    EXPECT_EQ(parent, nullptr);
}

// ------------------------------------------------------------- Milestone 5, run 2, part F4

/// Clicks "Save to file" or "Copy to clipboard" of the capture's question, or closes it with
/// Escape (nullopt), recording its title.
struct AnswerCaptureDestination
{
    std::optional<UserPrompts::CaptureDestination> destination;
    QString*                                       title = nullptr;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<CaptureDesignViewDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        if (title != nullptr)
        {
            *title = dialog->windowTitle();
        }
        if (!destination.has_value())
        {
            QTest::keyClick(dialog, Qt::Key_Escape);
            return;
        }
        (*destination == UserPrompts::CaptureDestination::SAVE_TO_FILE
             ? dialog->saveToFileButton()
             : dialog->copyToClipboardButton())
            .click();
    }
};

TEST_F(WidgetUserPromptsTest, AsksWhereTheCaptureGoes)
{
    // RocketPanel.showCaptureDesignViewDialog(): CaptureDesignViewDialog.
    WidgetUserPrompts prompts;
    QString           title;
    {
        const Gui::Test::NextModalDialog answer(AnswerCaptureDestination{
            .destination = UserPrompts::CaptureDestination::SAVE_TO_FILE, .title = &title});
        EXPECT_EQ(prompts.askCaptureDestination(nullptr),
                  std::optional(UserPrompts::CaptureDestination::SAVE_TO_FILE));
    }
    EXPECT_EQ(title, QStringLiteral("Capture Design View"));
    {
        const Gui::Test::NextModalDialog answer(AnswerCaptureDestination{
            .destination = UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD});
        EXPECT_EQ(prompts.askCaptureDestination(nullptr),
                  std::optional(UserPrompts::CaptureDestination::COPY_TO_CLIPBOARD));
    }
    const Gui::Test::NextModalDialog escape(AnswerCaptureDestination{});
    EXPECT_EQ(prompts.askCaptureDestination(nullptr), std::nullopt);
}
}  // namespace

}  // namespace QtRocket::Gui
