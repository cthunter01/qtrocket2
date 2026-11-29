// The file actions of a texture section of the Appearance tab (Select file: Java's
// DecalModel.promptForFileSelection(); Delete: AppearancePanel.handleDeleteTexture() with
// DecalModel.deleteDecal()), answered by ScriptedUserPrompts: the file question, the default
// directory, the images registered with their names (a taken one numbered), a file that is no
// image, QtRocket's bounds (O-M5-21), Delete's question and messages, and the tab's model gone
// during a question. OpenRocket has no test of them: the names and texts are pinned from
// tools/openrocket-probes/decal-model ("== registered files", "== deletion", "== texts").

#include "QtRocket/gui/configdialog/DecalFileActions.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <QString>
#include <QStringList>
#include <QWidget>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "tree/TreeEditingSupport.h"
#include "widgets/DecalTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DecalFileActionsTest = Test::GuiTest;
using Side                 = AppearanceEditing::Side;
using Kind                 = Test::ScriptedUserPrompts::Kind;
using Test::AppearanceSection;
using Test::componentNamed;
using Test::copyDecalFixture;
using Test::ExampleDesign;
using Test::ForwardingUserPrompts;
using Test::itemTexts;
using Test::outsideImageOf;
using Test::registerImages;
using Test::ScriptedUserPrompts;
using Test::TestGuiServices;

/// The body tube's texture section of "A simple model rocket", its decal list, the services of
/// the questions, a widget for their parent and a directory of the test's own.
struct DecalSection
{
    QtRocket::Test::TempDir directory;
    ExampleDesign           example{ExampleDesign::kSimpleModelRocket};
    RocketComponent&        tube{componentNamed(example.document(), "Body tube")};
    AppearanceSection       section{tube};
    DecalListModel          model{example.document(), section.selection(), Side::OUTSIDE, nullptr};
    TestGuiServices         services;
    QWidget                 panel;

    [[nodiscard]] OpenRocketDocument&  document() const noexcept { return example.document(); }
    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return services.prompts(); }

    /// The decal fixture @p file copied into the subdirectory @p subdirectory of the directory.
    [[nodiscard]] std::filesystem::path fixture(const char* file, const char* subdirectory) const
    {
        return copyDecalFixture(file, directory.resolve(subdirectory));
    }

    /// Answers the next file question with @p file, the dialog in @p file's directory.
    void answerFile(const std::filesystem::path& file)
    {
        prompts().answerOpenFiles(
            UserPrompts::OpenFileAnswer{.files = {file}, .directory = file.parent_path()});
    }

    /// Select file for the section.
    std::optional<std::string> selectFile()
    {
        return DecalFileActions::selectFile(&panel, services.services(), model);
    }
};

/// The prompts of a test's ScriptedUserPrompts that run @p whileAsked in the file question or the
/// OK/Cancel question before the script answers it, as something a modal dialog's event loop runs
/// (the configuration dialog closed by a change in another window).
class WhileAskedPrompts final : public ForwardingUserPrompts
{
public:
    WhileAskedPrompts(UserPrompts& delegate, std::function<void()> whileAsked)
      : ForwardingUserPrompts(delegate), m_whileAsked(std::move(whileAsked))
    {
    }

    // The parent is not passed on: it may have gone.
    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* /*parent*/, const OpenFileRequest& request) override
    {
        m_whileAsked();
        return delegate().askOpenFiles(nullptr, request);
    }
    [[nodiscard]] bool askOkCancel(QWidget* /*parent*/, const Question& question) override
    {
        m_whileAsked();
        return delegate().askOkCancel(nullptr, question);
    }

private:
    std::function<void()> m_whileAsked;
};

TEST_F(DecalFileActionsTest, SelectFileAsksForAnImageAndGivesTheSectionIt)
{
    // Probe "== registered files": small.png becomes decals/small.png, decal file the file itself.
    DecalSection                section;
    const std::filesystem::path start = section.directory.resolve("start");
    section.services.preferences().setDefaultDirectory(start);
    const std::filesystem::path small = section.fixture("small.png", "a");
    section.answerFile(small);

    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/small.png"));
    ASSERT_EQ(section.prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = section.prompts().openFileRequests().front();
    EXPECT_EQ(request.nameFilters,
              (QStringList{FileNames::decalImageFilter(), FileNames::allFilesFilter()}));
    EXPECT_EQ(request.directory, start);
    EXPECT_FALSE(request.multipleFiles);
    EXPECT_EQ(request.selection, UserPrompts::OpenFileSelection::FILES);
    EXPECT_TRUE(request.title.isEmpty());
    // Java: setDefaultDirectory(fc.getCurrentDirectory()).
    EXPECT_EQ(section.services.preferences().getDefaultDirectory(),
              std::optional<std::filesystem::path>(small.parent_path()));

    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/small.png"));
    const std::shared_ptr<DecalImage> image = section.document().findDecalImage("decals/small.png");
    ASSERT_NE(image, nullptr);
    EXPECT_EQ(image->getDecalFile(), std::optional<std::filesystem::path>(small));
    EXPECT_EQ(
        itemTexts(section.model),
        (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/BodyStripe.png"),
                     QStringLiteral("decals/TailStripe.png"), QStringLiteral("decals/small.png")}));
    // Java's String.compareTo(): capitals first.
    EXPECT_EQ(section.model.selectedRow(), 3);
    EXPECT_EQ(section.prompts().unusedAnswers(), 0U);
}

TEST_F(DecalFileActionsTest, SelectFileNumbersATakenNameAndReusesAFileItHas)
{
    // Probe "== registered files": small.png of other directories becomes "decals/small (1).png",
    // then "decals/small (2).png"; the same file again gives the same image.
    DecalSection                section;
    const std::filesystem::path first  = section.fixture("small.png", "a");
    const std::filesystem::path second = section.fixture("small.png", "b");
    section.answerFile(first);
    section.answerFile(second);
    section.answerFile(first);
    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/small.png"));
    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/small (1).png"));
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/small (1).png"));
    const std::size_t images = section.document().getDecalImageCount();
    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/small.png"));
    EXPECT_EQ(section.document().getDecalImageCount(), images);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/small.png"));
}

TEST_F(DecalFileActionsTest, SelectFileTakesAFileThatIsNoImage)
{
    // Probe "== registered files": broken.png is registered, its preview has no picture.
    DecalSection section;
    section.answerFile(section.fixture("broken.png", "a"));
    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/broken.png"));
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/broken.png"));
    const DecalListModel::PreviewData preview =
        section.model.previewData(section.model.selectedRow());
    EXPECT_EQ(preview.title, QStringLiteral("decals/broken.png"));
    EXPECT_TRUE(preview.image.isNull());
}

TEST_F(DecalFileActionsTest, SelectFileCancelledChangesNothing)
{
    DecalSection section;
    section.services.preferences().setDefaultDirectory(section.directory.path());
    section.prompts().answerOpenFiles(std::nullopt);
    EXPECT_EQ(section.selectFile(), std::nullopt);
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(section.services.preferences().getDefaultDirectory(),
              std::optional<std::filesystem::path>(section.directory.path()));
}

TEST_F(DecalFileActionsTest, SelectFileRefusesAFileOfMoreThan32MiB)
{
    // QtRocket's bound (O-M5-21): such an image could be neither shown nor saved. The file is
    // made sparse: its size, not its bytes.
    DecalSection                section;
    const std::filesystem::path large = section.fixture("small.png", "big");
    std::filesystem::resize_file(large, Attachment::kMaxAttachmentBytes + 1);
    section.answerFile(large);

    EXPECT_EQ(section.selectFile(), std::nullopt);
    ASSERT_EQ(section.prompts().prompts().size(), 2U);
    const ScriptedUserPrompts::Prompt& message = section.prompts().prompts().back();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Select file"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("The image small.png is 33554433 bytes long. QtRocket "
                                          "reads decal images of at most 33554432 bytes: it could "
                                          "neither show this one nor save the design with it.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
    // The directory is stored all the same (Java stores it before anything else).
    EXPECT_EQ(section.services.preferences().getDefaultDirectory(),
              std::optional<std::filesystem::path>(large.parent_path()));
}

TEST_F(DecalFileActionsTest, SelectFileRefusesAnImageBeyondTheBoundOfTheDesign)
{
    // DocumentConfig::kMaxDecalImages (O-M5-21, ComponentLimits' text): a new image refused, one
    // the design has already taken.
    DecalSection                section;
    const std::filesystem::path small = section.fixture("small.png", "a");
    section.answerFile(small);
    ASSERT_EQ(section.selectFile(), std::optional<std::string>("decals/small.png"));
    registerImages(section.document(),
                   DocumentConfig::kMaxDecalImages - section.document().getDecalImageCount());
    ASSERT_EQ(section.document().getDecalImageCount(), DocumentConfig::kMaxDecalImages);

    section.answerFile(section.fixture("wide.png", "a"));
    EXPECT_EQ(section.selectFile(), std::nullopt);
    const ScriptedUserPrompts::Prompt& message = section.prompts().prompts().back();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Select file"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("The design would have 1001 decal images. QtRocket opens "
                                          "at most 1000 decal images of a design and would ignore "
                                          "the decals of the ones beyond when it opens this design "
                                          "again.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), DocumentConfig::kMaxDecalImages);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/small.png"));

    section.services.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {small}, .directory = small.parent_path()});
    section.tube.setAppearance(std::nullopt);
    EXPECT_EQ(section.selectFile(), std::optional<std::string>("decals/small.png"));
    EXPECT_EQ(section.document().getDecalImageCount(), DocumentConfig::kMaxDecalImages);
}

TEST_F(DecalFileActionsTest, RefusalNamesEveryBoundExceeded)
{
    const DecalSection          section;
    const std::filesystem::path large = section.fixture("small.png", "big");
    std::filesystem::resize_file(large, Attachment::kMaxAttachmentBytes + 10);
    const std::shared_ptr<const Attachment> attachment =
        FileSystemAttachmentFactory::getFileAttachment(large);
    EXPECT_EQ(
        DecalFileActions::refusal(section.document(), attachment, large, QStringLiteral("Title"))
            .value_or(UserPrompts::Message{})
            .lines.size(),
        1);
    registerImages(section.document(),
                   DocumentConfig::kMaxDecalImages - section.document().getDecalImageCount());
    const std::optional<UserPrompts::Message> both =
        DecalFileActions::refusal(section.document(), attachment, large, QStringLiteral("Title"));
    ASSERT_TRUE(both.has_value());
    EXPECT_EQ(both.value_or(UserPrompts::Message{}).title, QStringLiteral("Title"));
    EXPECT_EQ(both.value_or(UserPrompts::Message{}).lines.size(), 2);
    // A file whose size cannot be read is not refused for it.
    const std::filesystem::path gone = section.directory.resolve("gone.png");
    EXPECT_EQ(DecalFileActions::refusal(section.document(),
                                        FileSystemAttachmentFactory::getFileAttachment(gone), gone,
                                        QStringLiteral("Title"))
                  .value_or(UserPrompts::Message{})
                  .lines.size(),
              1);
}

TEST_F(DecalFileActionsTest, SelectFileDoesNothingWhenTheTabWentDuringTheQuestion)
{
    DecalSection section;
    section.answerFile(section.fixture("small.png", "a"));
    WhileAskedPrompts prompts(section.prompts(), [&section] { section.section.destroyModel(); });
    EXPECT_EQ(DecalFileActions::selectFile(
                  &section.panel, Gui::Test::withPrompts(section.services.services(), prompts),
                  section.model),
              std::nullopt);
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
}

TEST_F(DecalFileActionsTest, DeleteWithoutATextureSaysSo)
{
    // Kept as Java: Delete may be clicked with "<none>" selected.
    DecalSection section;
    section.tube.setAppearance(std::nullopt);
    AppearanceSection none(section.tube);
    DecalListModel    model(section.document(), none.selection(), Side::OUTSIDE, nullptr);
    EXPECT_FALSE(DecalFileActions::deleteTexture(&section.panel, section.prompts(), model));
    ASSERT_EQ(section.prompts().prompts().size(), 1U);
    const ScriptedUserPrompts::Prompt& message = section.prompts().prompts().front();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Delete texture"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("INFORMATION"),
                                          QStringLiteral("Select a texture before deleting.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
}

TEST_F(DecalFileActionsTest, DeleteAsksAndCancelKeepsTheTexture)
{
    DecalSection section;
    section.prompts().answerOkCancel(false);
    EXPECT_FALSE(DecalFileActions::deleteTexture(&section.panel, section.prompts(), section.model));
    ASSERT_EQ(section.prompts().prompts().size(), 1U);
    const ScriptedUserPrompts::Prompt& question = section.prompts().prompts().front();
    EXPECT_EQ(question.kind, Kind::OK_CANCEL);
    EXPECT_EQ(question.title, QStringLiteral("Delete texture"));
    // Probe "== texts", the intended deleteConfirm (Java shows the name alone: the deviation).
    EXPECT_EQ(question.texts,
              (QStringList{QStringLiteral("WARNING"),
                           QStringLiteral("Delete texture 'decals/BodyStripe.png'?\nThis removes "
                                          "it from all components.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
}

TEST_F(DecalFileActionsTest, DeleteRemovesTheTextureFromEveryComponent)
{
    // Probe "== deletion": the image off the document's list and the tube, the section at <none>.
    DecalSection     section;
    RocketComponent& nose = componentNamed(section.document(), "Nose cone");
    nose.setAppearance(section.tube.getAppearance());
    section.prompts().answerOkCancel(true);
    EXPECT_TRUE(DecalFileActions::deleteTexture(&section.panel, section.prompts(), section.model));
    EXPECT_EQ(outsideImageOf(section.tube), std::nullopt);
    EXPECT_EQ(outsideImageOf(nose), std::nullopt);
    EXPECT_EQ(section.section.editing().builder(Side::OUTSIDE).getImage(), std::nullopt);
    EXPECT_EQ(itemTexts(section.model),
              (QStringList{QStringLiteral("<none>"), QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(section.model.selectedRow(), 0);
    EXPECT_EQ(section.prompts().prompts().size(), 1U);
}

TEST_F(DecalFileActionsTest, DeleteOfAnImageRemovedMeanwhileFails)
{
    // The image was removed during the question (another window): the document has nothing to
    // remove, DecalModel.msg.deleteFailed.
    DecalSection      section;
    WhileAskedPrompts prompts(section.prompts(), [&section] {
        static_cast<void>(section.document().removeDecal(
            section.document().findDecalImage("decals/BodyStripe.png").get()));
    });
    section.prompts().answerOkCancel(true);
    EXPECT_FALSE(DecalFileActions::deleteTexture(&section.panel, prompts, section.model));
    const ScriptedUserPrompts::Prompt& message = section.prompts().prompts().back();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Delete texture"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("Unable to delete the selected texture.")}));
}

TEST_F(DecalFileActionsTest, DeleteDoesNothingWhenTheTabWentDuringTheQuestion)
{
    DecalSection      section;
    WhileAskedPrompts prompts(section.prompts(), [&section] { section.section.destroyModel(); });
    section.prompts().answerOkCancel(true);
    EXPECT_FALSE(DecalFileActions::deleteTexture(&section.panel, prompts, section.model));
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
}

TEST_F(DecalFileActionsTest, DeleteQuestionTextHasTheNameAndTheSecondLine)
{
    EXPECT_EQ(DecalFileActions::deleteQuestionText(QStringLiteral("decals/a b.png")),
              QStringLiteral("Delete texture 'decals/a b.png'?\nThis removes it from all "
                             "components."));
    // The name is not read as a placeholder.
    EXPECT_EQ(DecalFileActions::deleteQuestionText(QStringLiteral("%1.png")),
              QStringLiteral("Delete texture '%1.png'?\nThis removes it from all components."));
}

}  // namespace

}  // namespace QtRocket::Gui
