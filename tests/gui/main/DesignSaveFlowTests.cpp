// What File > Save as and File > Export as > RockSim share (main/DesignSaveFlow): the file a save
// chooser proposes, the question before an existing file is replaced, and the messages of a save
// that failed or warned. The two flows themselves are DocumentFileOperationsTests' and
// RockSimExportTests'; SaveFileChooser's rule about the proposed file is SaveFileNamesTests'.

#include "QtRocket/gui/main/DesignSaveFlow.h"

#include <filesystem>
#include <memory>

#include <QString>
#include <QStringList>
#include <QWidget>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"

namespace QtRocket::Gui
{

namespace
{

using DesignSaveFlowTest = Gui::Test::GuiTest;

using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;

/// A save request whose chooser starts in @p directory, with nothing proposed.
[[nodiscard]] UserPrompts::SaveFileRequest requestIn(const std::filesystem::path& directory)
{
    UserPrompts::SaveFileRequest request;
    request.directory = directory;
    return request;
}

/// @p request after DesignSaveFlow::proposeFile() for a design with the file @p file (none when it
/// is empty) and the extension @p extension.
[[nodiscard]] UserPrompts::SaveFileRequest proposed(UserPrompts::SaveFileRequest request,
                                                    const std::filesystem::path& file,
                                                    const QString&               extension)
{
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    if (!file.empty())
    {
        document->setFile(file);
    }
    DesignSaveFlow::proposeFile(request, *document, extension);
    return request;
}

TEST_F(DesignSaveFlowTest, ProposesTheDesignsFileOfTheChoosersDirectory)
{
    // document.getFileNoExtension() with the extension forced (DesignFileSaveAsFileChooser.java:
    // 55-70), as SaveFileChooser.setSelectedFile() takes it.
    const QtRocket::Test::TempDir      directory;
    const UserPrompts::SaveFileRequest rkt = proposed(
        requestIn(directory.path()), directory.resolve("rocket.ork"), QStringLiteral("rkt"));
    EXPECT_EQ(rkt.fileName, QStringLiteral("rocket.rkt"));
    EXPECT_EQ(rkt.directory, directory.path());
    const UserPrompts::SaveFileRequest ork = proposed(
        requestIn(directory.path()), directory.resolve("rocket.rkt"), QStringLiteral("ork"));
    EXPECT_EQ(ork.fileName, QStringLiteral("rocket.ork"));
    EXPECT_EQ(ork.directory, directory.path());
}

TEST_F(DesignSaveFlowTest, ProposesNoFileOfAnotherDirectory)
{
    // SaveFileChooser.setSelectedFile() refuses a name with a separator in it, which the path of
    // a file of another directory is.
    const QtRocket::Test::TempDir      directory;
    const UserPrompts::SaveFileRequest request =
        proposed(requestIn(directory.resolve("exports")), directory.resolve("rocket.ork"),
                 QStringLiteral("rkt"));
    EXPECT_TRUE(request.fileName.isEmpty());
    EXPECT_EQ(request.directory, directory.resolve("exports"));
}

TEST_F(DesignSaveFlowTest, ProposesNothingForADesignWithoutAFile)
{
    const QtRocket::Test::TempDir      directory;
    const UserPrompts::SaveFileRequest request =
        proposed(requestIn(directory.path()), {}, QStringLiteral("rkt"));
    EXPECT_TRUE(request.fileName.isEmpty());
    EXPECT_EQ(request.directory, directory.path());
}

TEST_F(DesignSaveFlowTest, AsksOnlyBeforeAnExistingFileIsReplaced)
{
    // FileHelper.confirmWrite().
    const QtRocket::Test::TempDir  directory;
    Gui::Test::ScriptedUserPrompts prompts;
    QWidget                        parent;
    EXPECT_TRUE(DesignSaveFlow::confirmWrite(prompts, &parent, directory.resolve("new.rkt")));
    EXPECT_TRUE(prompts.prompts().empty());

    const std::filesystem::path existing = directory.write("old.rkt", "old");
    prompts.answerOverwrite(false);
    prompts.answerOverwrite(true);
    EXPECT_FALSE(DesignSaveFlow::confirmWrite(prompts, &parent, existing));
    EXPECT_TRUE(DesignSaveFlow::confirmWrite(prompts, &parent, existing));
    ASSERT_EQ(prompts.prompts().size(), 2U);
    EXPECT_EQ(prompts.prompts().front().kind, PromptKind::OVERWRITE);
    EXPECT_EQ(prompts.prompts().front().texts, QStringList{QStringLiteral("old.rkt")});
}

TEST_F(DesignSaveFlowTest, AFailureIsAnIoError)
{
    // BasicFrame's hard-coded texts (BasicFrame.java:2258-2260), the error's message in the place
    // of the exception's.
    Gui::Test::ScriptedUserPrompts prompts;
    DesignSaveFlow::showFailure(
        prompts, nullptr, Error{.code = ErrorCode::IO, .message = "the disk is full", .where = {}});
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, PromptKind::MESSAGE);
    EXPECT_EQ(prompts.prompts().front().title, QStringLiteral("Saving failed"));
    EXPECT_EQ(
        prompts.prompts().front().texts,
        (QStringList{QStringLiteral("ERROR"), QStringLiteral("An I/O error occurred while saving:"),
                     QStringLiteral("the disk is full")}));
}

TEST_F(DesignSaveFlowTest, TheWarningsAreShownWithTheFilesName)
{
    // BasicFrame.saveRASAeroFile() (BasicFrame.java:1842-1864); nothing without a warning or an
    // error (decision U4 of Milestone 2).
    Gui::Test::ScriptedUserPrompts prompts;
    const std::filesystem::path    file = std::filesystem::path("designs") / "rocket.rkt";
    DesignSaveFlow::showWarnings(prompts, nullptr, file, {}, {});
    EXPECT_TRUE(prompts.prompts().empty());

    WarningSet warnings;
    warnings.add("first");
    warnings.add("second");
    DesignSaveFlow::showWarnings(prompts, nullptr, file, {},
                                 DesignSaveFlow::messageTexts(warnings));
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, PromptKind::WARNINGS);
    EXPECT_EQ(prompts.prompts().front().title, QStringLiteral("Warnings while saving file"));
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("The following problems were encountered while saving "
                                          "'rocket.rkt'."),
                           QStringLiteral("Some design features may not have exported correctly."),
                           QStringLiteral("first"), QStringLiteral("second")}));
}

TEST_F(DesignSaveFlowTest, TheErrorsAreShownWithTheWarnings)
{
    Gui::Test::ScriptedUserPrompts prompts;
    ErrorSet                       errors;
    errors.add("broken");
    DesignSaveFlow::showWarnings(prompts, nullptr, std::filesystem::path("rocket.rkt"),
                                 DesignSaveFlow::messageTexts(errors), {QStringLiteral("odd")});
    ASSERT_EQ(prompts.prompts().size(), 1U);
    EXPECT_EQ(prompts.prompts().front().kind, PromptKind::ERRORS_AND_WARNINGS);
    EXPECT_EQ(prompts.prompts().front().title, QStringLiteral("Errors/Warnings while saving file"));
    EXPECT_EQ(prompts.prompts().front().texts,
              (QStringList{QStringLiteral("The following problems were encountered while saving "
                                          "'rocket.rkt'."),
                           QStringLiteral("<html>Please <b>correct the errors</b>.</html>"),
                           QStringLiteral("broken"), QStringLiteral("odd")}));
}

}  // namespace

}  // namespace QtRocket::Gui
