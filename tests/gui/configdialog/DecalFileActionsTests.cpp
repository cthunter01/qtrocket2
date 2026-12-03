// The file actions of a texture section of the Appearance tab (Select file: Java's
// DecalModel.promptForFileSelection(); Delete: AppearancePanel.handleDeleteTexture() with
// DecalModel.deleteDecal()), answered by ScriptedUserPrompts: the file question, the default
// directory, the images registered with their names (a taken one numbered), a file that is no
// image, QtRocket's bounds (O-M5-21), Delete's question and messages, and the tab's model gone
// during a question. OpenRocket has no test of them: the names and texts are pinned from
// tools/openrocket-probes/decal-model ("== registered files", "== deletion", "== texts").

#include "QtRocket/gui/configdialog/DecalFileActions.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/gui/binding/AppearanceEditing.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/DecalListModel.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/MathUtil.h"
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
    [[nodiscard]] std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* /*parent*/, const TextureCreationRequest& request) override
    {
        m_whileAsked();
        return delegate().askTextureCreation(nullptr, request);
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
    // Probe "== texts": Java's Translator.get(base, text) gives the image's name alone, not the
    // text of DecalModel.msg.deleteConfirm; OpenRocket bug 101: that text.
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

TEST_F(DecalFileActionsTest, DeleteQuestionTextIsDeleteConfirmWithTheName)
{
    // Probe "== texts": "deleteConfirm: 'decals/a b.png'", the name alone (Translator.get(base,
    // text)); OpenRocket bug 101: DecalModel.msg.deleteConfirm with the name, as Java means it.
    EXPECT_EQ(DecalFileActions::deleteQuestionText(QStringLiteral("decals/a b.png")),
              QStringLiteral("Delete texture 'decals/a b.png'?\nThis removes it from all "
                             "components."));
    // The name is not read as a placeholder.
    EXPECT_EQ(DecalFileActions::deleteQuestionText(QStringLiteral("%1.png")),
              QStringLiteral("Delete texture '%1.png'?\nThis removes it from all components."));
}

// --------------------------------------------------------------------------- Create texture

using Settings = UserPrompts::TextureCreationSettings;

/// The answer of TextureCreationDialog for a component that is no fin set: @p dpi, @p fileName
/// and @p reset, no outline and the stored black.
[[nodiscard]] Settings plainSettings(double dpi, const QString& fileName, bool reset)
{
    return {.dpi             = dpi,
            .fileName        = fileName,
            .resetTransforms = reset,
            .drawOutline     = false,
            .outlineWidth    = 0,
            .outlineColor    = QColor(0, 0, 0)};
}

/// The fin set's texture section of "A simple model rocket" on @p side (its right side is the
/// inside), with the services of the questions and a widget for their parent.
struct FinSection
{
    explicit FinSection(Side side) : model{example.document(), section.selection(), side, nullptr}
    {
    }

    ExampleDesign     example{ExampleDesign::kSimpleModelRocket};
    RocketComponent&  fins{componentNamed(example.document(), "Trapezoidal fin set")};
    AppearanceSection section{fins};
    DecalListModel    model;
    TestGuiServices   services;
    QWidget           panel;
};

/// The textures in @p files' directory: "<directory>/<file>" for every file in a directory
/// "OR_texture_" and six characters, which are written "XXXXXX"; sorted.
[[nodiscard]] std::vector<std::string> createdTexturesIn(const TemporaryFiles& files)
{
    std::vector<std::string>                   found;
    const std::optional<std::filesystem::path> root = files.directory();
    if (!root.has_value())
    {
        return found;
    }
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(*root))
    {
        const std::string directory = pathToUtf8(entry.path().parent_path().filename());
        if (entry.is_regular_file() && directory.starts_with("OR_texture_"))
        {
            found.push_back("OR_texture_" + std::string(directory.size() - 11, 'X') + "/" +
                            pathToUtf8(entry.path().filename()));
        }
    }
    std::ranges::sort(found);
    return found;
}

/// The image of @p document's decal @p name read back (pixels: a generated texture, O-M5-15).
[[nodiscard]] Gui::Test::ImageReadback decalImageOf(const OpenRocketDocument& document,
                                                    const std::string&        name)
{
    const std::shared_ptr<DecalImage> image = document.findDecalImage(name);
    if (image == nullptr)
    {
        ADD_FAILURE() << "no decal image " << name;
        return {};
    }
    const Result<std::vector<std::byte>> bytes = image->getBytes();
    if (!bytes.has_value())
    {
        ADD_FAILURE() << "unreadable decal image " << name;
        return {};
    }
    return Gui::Test::readImageBytes(std::span<const std::byte>(*bytes));
}

/// Whether @p mirrored is @p original mirrored left to right (TextureCreationServiceTest's
/// isHorizontallyMirror()).
[[nodiscard]] bool isLeftRightMirror(const QImage& original, const QImage& mirrored)
{
    if (original.isNull() || original.size() != mirrored.size())
    {
        return false;
    }
    for (int x = 0; x < original.width(); ++x)
    {
        for (int y = 0; y < original.height(); ++y)
        {
            if (original.pixel(x, y) != mirrored.pixel(original.width() - 1 - x, y))
            {
                return false;
            }
        }
    }
    return true;
}

/// The expected size of a body tube's texture at @p dpi (Java's arithmetic).
[[nodiscard]] QSize bodyTubeTextureSize(const RocketComponent& tube, double dpi)
{
    const auto&  body  = dynamic_cast<const BodyTube&>(tube);
    const double scale = dpi / 0.0254;
    return {
        static_cast<int>(MathUtil::javaRound(2 * std::numbers::pi * body.getOuterRadius() * scale)),
        static_cast<int>(MathUtil::javaRound(body.getLength() * scale))};
}

TEST_F(DecalFileActionsTest, CreateTextureAsksWithTheStoredValuesAndMakesTheImage)
{
    // AppearancePanel.handleCreateTexture() to its decal editor: TextureCreationDialog with the
    // stored preferences and the component's slug, the texture written as OR_texture_*/<slug>.png,
    // registered and chosen on the section.
    DecalSection section;
    section.prompts().answerTextureCreation(plainSettings(10.0, QStringLiteral("Body tube"), true));
    const std::optional<DecalFileActions::CreatedTexture> created = DecalFileActions::createTexture(
        &section.panel, section.services.services(), section.model, section.tube.getId());
    ASSERT_TRUE(created.has_value());
    EXPECT_EQ(created.value_or(DecalFileActions::CreatedTexture{}).imageName,
              "decals/body-tube.png");
    EXPECT_TRUE(created.value_or(DecalFileActions::CreatedTexture{}).resetTransforms);

    ASSERT_EQ(section.prompts().textureCreationRequests().size(), 1U);
    EXPECT_EQ(
        section.prompts().textureCreationRequests().front(),
        (UserPrompts::TextureCreationRequest{.initial = {.dpi      = 300.0,
                                                         .fileName = QStringLiteral("body-tube"),
                                                         .resetTransforms = true,
                                                         .drawOutline     = true,
                                                         .outlineWidth    = 1,
                                                         .outlineColor    = QColor(0, 0, 0)},
                                             .finSet  = false}));
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/body-tube.png"));
    EXPECT_EQ(section.model.selectedRow(), section.model.rowCount() - 1);
    EXPECT_EQ(createdTexturesIn(section.services.temporaryFiles()),
              std::vector<std::string>{"OR_texture_XXXXXX/body-tube.png"});
    const Gui::Test::ImageReadback image = decalImageOf(section.document(), "decals/body-tube.png");
    EXPECT_TRUE(image.valid);
    EXPECT_EQ(image.format, QByteArrayLiteral("png"));
    EXPECT_EQ(image.size, bodyTubeTextureSize(section.tube, 10.0));
    // The answer stored (a body tube's: no outline values).
    const Preferences& preferences = section.services.preferences();
    EXPECT_EQ(preferences.getTextureGenerationDpi(), 10.0);
    EXPECT_TRUE(preferences.isTextureGenerationResetTransforms());
    EXPECT_TRUE(preferences.isTextureGenerationDrawOutline());
    EXPECT_EQ(preferences.getTextureGenerationOutlinePx(), 1);
    // A second texture of the same name: a directory of its own, the image's name numbered.
    section.prompts().answerTextureCreation(
        plainSettings(20.0, QStringLiteral("body-tube"), false));
    EXPECT_EQ(DecalFileActions::createTexture(&section.panel, section.services.services(),
                                              section.model, section.tube.getId())
                  .value_or(DecalFileActions::CreatedTexture{})
                  .imageName,
              "decals/body-tube (1).png");
    EXPECT_EQ(createdTexturesIn(section.services.temporaryFiles()).size(), 2U);
    EXPECT_FALSE(section.services.preferences().isTextureGenerationResetTransforms());
}

TEST_F(DecalFileActionsTest, CreateTextureOfAFinSetStoresTheOutlineAndMirrorsTheRightSide)
{
    // The fin set's request has the outline; the answer's outline is stored (its colour without
    // the alpha, as Java's ORColor); the right side (the inside) is the left side mirrored.
    FinSection     left(Side::OUTSIDE);
    const Settings fins{.dpi             = 40.0,
                        .fileName        = QStringLiteral("Fins"),
                        .resetTransforms = false,
                        .drawOutline     = true,
                        .outlineWidth    = 3,
                        .outlineColor    = QColor(10, 20, 30, 40)};
    left.services.prompts().answerTextureCreation(fins);
    ASSERT_TRUE(DecalFileActions::createTexture(&left.panel, left.services.services(), left.model,
                                                left.fins.getId())
                    .has_value());
    ASSERT_EQ(left.services.prompts().textureCreationRequests().size(), 1U);
    EXPECT_TRUE(left.services.prompts().textureCreationRequests().front().finSet);
    EXPECT_EQ(left.services.prompts().textureCreationRequests().front().initial.fileName,
              QStringLiteral("trapezoidal-fin-set"));
    const Preferences& preferences = left.services.preferences();
    EXPECT_EQ(preferences.getTextureGenerationDpi(), 40.0);
    EXPECT_TRUE(preferences.isTextureGenerationDrawOutline());
    EXPECT_EQ(preferences.getTextureGenerationOutlinePx(), 3);
    EXPECT_EQ(preferences.getTextureGenerationOutlineColor(), Color(10, 20, 30));
    EXPECT_FALSE(preferences.isTextureGenerationResetTransforms());
    EXPECT_EQ(outsideImageOf(left.fins), std::optional<std::string>("decals/fins.png"));

    FinSection right(Side::INSIDE);
    right.services.prompts().answerTextureCreation(fins);
    const std::optional<DecalFileActions::CreatedTexture> inside = DecalFileActions::createTexture(
        &right.panel, right.services.services(), right.model, right.fins.getId());
    ASSERT_TRUE(inside.has_value());
    EXPECT_EQ(inside.value_or(DecalFileActions::CreatedTexture{}).imageName, "decals/fins.png");
    const Gui::Test::ImageReadback leftImage =
        decalImageOf(left.example.document(), "decals/fins.png");
    const Gui::Test::ImageReadback rightImage =
        decalImageOf(right.example.document(), "decals/fins.png");
    ASSERT_TRUE(leftImage.valid);
    ASSERT_TRUE(rightImage.valid);
    const QImage leftPixels  = leftImage.image.convertToFormat(QImage::Format_ARGB32);
    const QImage rightPixels = rightImage.image.convertToFormat(QImage::Format_ARGB32);
    EXPECT_TRUE(isLeftRightMirror(leftPixels, rightPixels));
    EXPECT_FALSE(isLeftRightMirror(leftPixels, leftPixels));
}

TEST_F(DecalFileActionsTest, CreateTextureCancelledChangesNothing)
{
    DecalSection section;
    section.prompts().answerTextureCreation(std::nullopt);
    EXPECT_EQ(DecalFileActions::createTexture(&section.panel, section.services.services(),
                                              section.model, section.tube.getId()),
              std::nullopt);
    EXPECT_EQ(section.prompts().prompts().size(), 1U);
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
    EXPECT_EQ(section.services.preferences().getTextureGenerationDpi(), 300.0);
    EXPECT_FALSE(section.services.temporaryFiles().directory().has_value());
}

/// The last message of @p prompts: its title and texts (the severity first); empty with a test
/// failure when the last prompt is no message.
[[nodiscard]] QStringList lastMessageOf(const ScriptedUserPrompts& prompts)
{
    if (prompts.prompts().empty() || prompts.prompts().back().kind != Kind::MESSAGE)
    {
        ADD_FAILURE() << "no message";
        return {};
    }
    return QStringList{prompts.prompts().back().title} + prompts.prompts().back().texts;
}

TEST_F(DecalFileActionsTest, CreateTextureRefusesAFileNameWithoutLettersOrDigits)
{
    // TextureCreationDialog.showDialog(): the error, and nothing stored.
    DecalSection section;
    section.prompts().answerTextureCreation(
        plainSettings(10.0, QStringLiteral("\u65e5\u672c\u8a9e -"), false));
    EXPECT_EQ(DecalFileActions::createTexture(&section.panel, section.services.services(),
                                              section.model, section.tube.getId()),
              std::nullopt);
    EXPECT_EQ(lastMessageOf(section.prompts()),
              (QStringList{QStringLiteral("Create texture"), QStringLiteral("ERROR"),
                           QStringLiteral("Enter a file name containing letters or digits.")}));
    EXPECT_EQ(section.services.preferences().getTextureGenerationDpi(), 300.0);
    EXPECT_TRUE(section.services.preferences().isTextureGenerationResetTransforms());
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
}

TEST_F(DecalFileActionsTest, CreateTextureShowsWhyTheTextureCouldNotBeMade)
{
    // A filled body tube has no inside radius; the answer is stored first (Java's order). Java's
    // message is the reason alone, as its Translator.get(base, text) gives it (probe
    // texture-creation, "== texts"); OpenRocket bug 102: AppearanceCfg.createTexture.msg.
    // generateFailed with the reason.
    ExampleDesign    example{ExampleDesign::kSimpleModelRocket};
    RocketComponent& tube = componentNamed(example.document(), "Body tube");
    dynamic_cast<BodyTube&>(tube).setFilled(true);
    AppearanceSection section{tube};
    DecalListModel    model{example.document(), section.selection(), Side::INSIDE, nullptr};
    TestGuiServices   services;
    QWidget           panel;
    services.prompts().answerTextureCreation(plainSettings(10.0, QStringLiteral("tube"), true));
    EXPECT_EQ(DecalFileActions::createTexture(&panel, services.services(), model, tube.getId()),
              std::nullopt);
    EXPECT_EQ(lastMessageOf(services.prompts()),
              (QStringList{QStringLiteral("Create texture"), QStringLiteral("ERROR"),
                           QStringLiteral("Unable to create texture: Component radius must be "
                                          "greater than zero to create a texture.")}));
    EXPECT_EQ(services.preferences().getTextureGenerationDpi(), 10.0);
    EXPECT_EQ(example.document().getDecalImageCount(), 2U);
}

TEST_F(DecalFileActionsTest, CreateTextureWithoutATemporaryDirectoryCannotWriteIt)
{
    // OpenRocket bug 102: AppearanceCfg.createTexture.msg.writeFailed with the reason (Java's
    // IOException's message alone).
    DecalSection section;
    GuiServices  services = section.services.services();
    services.setTemporaryFiles(nullptr);
    section.prompts().answerTextureCreation(plainSettings(10.0, QStringLiteral("tube"), true));
    EXPECT_EQ(DecalFileActions::createTexture(&section.panel, services, section.model,
                                              section.tube.getId()),
              std::nullopt);
    EXPECT_EQ(lastMessageOf(section.prompts()),
              (QStringList{QStringLiteral("Create texture"), QStringLiteral("ERROR"),
                           QStringLiteral("Failed to write texture data: The temporary directory "
                                          "could not be made.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
}

TEST_F(DecalFileActionsTest, CreateTextureRefusesAnImageBeyondTheBoundOfTheDesign)
{
    // O-M5-21, as Select file: ComponentLimits' text in a WARNING titled "Create texture".
    DecalSection section;
    registerImages(section.document(),
                   DocumentConfig::kMaxDecalImages - section.document().getDecalImageCount());
    section.prompts().answerTextureCreation(plainSettings(10.0, QStringLiteral("tube"), true));
    EXPECT_EQ(DecalFileActions::createTexture(&section.panel, section.services.services(),
                                              section.model, section.tube.getId()),
              std::nullopt);
    EXPECT_EQ(lastMessageOf(section.prompts()),
              (QStringList{QStringLiteral("Create texture"), QStringLiteral("WARNING"),
                           QStringLiteral("The design would have 1001 decal images. QtRocket opens "
                                          "at most 1000 decal images of a design and would ignore "
                                          "the decals of the ones beyond when it opens this design "
                                          "again.")}));
    EXPECT_EQ(section.document().getDecalImageCount(), DocumentConfig::kMaxDecalImages);
    EXPECT_EQ(outsideImageOf(section.tube), std::optional<std::string>("decals/BodyStripe.png"));
}

TEST_F(DecalFileActionsTest, CreateTextureDoesNothingWhenTheTabWentDuringTheQuestion)
{
    DecalSection section;
    section.prompts().answerTextureCreation(plainSettings(10.0, QStringLiteral("tube"), true));
    WhileAskedPrompts prompts(section.prompts(), [&section] { section.section.destroyModel(); });
    EXPECT_EQ(DecalFileActions::createTexture(
                  &section.panel, Gui::Test::withPrompts(section.services.services(), prompts),
                  section.model, section.tube.getId()),
              std::nullopt);
    EXPECT_EQ(section.document().getDecalImageCount(), 2U);
    EXPECT_EQ(section.services.preferences().getTextureGenerationDpi(), 300.0);
    EXPECT_FALSE(section.services.temporaryFiles().directory().has_value());
}

}  // namespace

}  // namespace QtRocket::Gui
