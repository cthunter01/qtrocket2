// The decal editor (util/DecalEditor, OpenRocket's EditDecalHelper): the preference rule, "Edit
// decal" asked through UserPrompts, "just this one" (the image made unique for the component, on
// the outside or the inside appearance), the export to a temporary file that becomes the image's
// decal file and is watched, the missing source looked for and the export tried again, the
// editor started through the ExternalLauncher (never a program: the tests' launcher records), the
// failures shown (OpenRocket bug 63: nothing waits for a program) and what the watcher's change
// does to the design (TEXTURE_CHANGE; the next save writes the edited bytes). Java's values: the
// probe tools/openrocket-probes/decal-editor ("== temporary files": the files' names).

#include "QtRocket/gui/util/DecalEditor.h"

#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QLatin1Char>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualDecalFileWatcher.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/util/EditorCommandLine.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/BodyTube.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/InsideColorComponentHandler.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "RecordingExternalLauncher.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "document/DocumentTestSupport.h"
#include "document/TestAttachments.h"

namespace QtRocket::Gui
{

namespace
{

using DecalEditorTest = Gui::Test::GuiTest;
using Editor          = DecalEditor::Editor;
using Kind            = Gui::Test::ScriptedUserPrompts::Kind;
using Launch          = Gui::Test::RecordingExternalLauncher::Launch;

/// An appearance with a decal of the image named @p image.
[[nodiscard]] Appearance decalAppearance(const std::string& image)
{
    return {Color(10, 20, 30, 200), 0.25,
            Decal(Coordinate(0.125, 0.25), Coordinate(0.375, 0.5), Coordinate(1.5, 2.5), 0.75,
                  image, Decal::EdgeMode::MIRROR),
            true};
}

/// The name of the image of @p appearance's decal, "-" without one.
[[nodiscard]] std::string imageOf(const std::optional<Appearance>& appearance)
{
    if (!appearance.has_value() || !appearance->getTexture().has_value())
    {
        return "-";
    }
    return appearance->getTexture()->getImageName();
}

/// The bytes of @p image as text, "unreadable" when they cannot be read.
[[nodiscard]] std::string textOf(const DecalImage& image)
{
    const Result<std::vector<std::byte>> bytes = image.getBytes();
    return bytes.has_value() ? QtRocket::bytesToString(*bytes) : "unreadable";
}

/// The Alpha III of the core's tests with three images: "decals/a.png" on the body tube's and its
/// fin set's outside (used twice), "decals/b.png" on the body tube's inside (once) and
/// "decals/c.png" on the nose cone (once); and the services of a test.
class EditedDesign
{
public:
    EditedDesign()
      : m_a(document().getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>("decals/a.png", "source a"))),
        m_b(document().getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>("decals/b.png", "source b"))),
        m_c(document().getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>("decals/c.png", "source c")))
    {
        body().setAppearance(decalAppearance("decals/a.png"));
        body().getInsideColorComponentHandler().setInsideAppearance(
            decalAppearance("decals/b.png"));
        fins().setAppearance(decalAppearance("decals/a.png"));
        m_alpha.nose().setAppearance(decalAppearance("decals/c.png"));
    }

    [[nodiscard]] OpenRocketDocument& document() const noexcept { return m_alpha.document(); }
    [[nodiscard]] BodyTube&           body() const { return m_alpha.body(); }
    [[nodiscard]] RocketComponent&    fins() const { return m_alpha.body().getChild(0); }
    [[nodiscard]] RocketComponent&    nose() const { return m_alpha.nose(); }
    [[nodiscard]] const std::shared_ptr<DecalImage>& a() const noexcept { return m_a; }
    [[nodiscard]] const std::shared_ptr<DecalImage>& b() const noexcept { return m_b; }
    [[nodiscard]] const std::shared_ptr<DecalImage>& c() const noexcept { return m_c; }
    [[nodiscard]] Gui::Test::TestGuiServices&        test() noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts&    prompts() noexcept
    {
        return m_services.prompts();
    }
    [[nodiscard]] const GuiServices& services() const noexcept { return m_services.services(); }

    /// The request to edit @p image of @p component's outside (or inside) section, with
    /// @p preference stored; "Always use these settings" stores into remembered().
    [[nodiscard]] DecalEditor::Request request(const RocketComponent&             component,
                                               const std::shared_ptr<DecalImage>& image,
                                               std::optional<Editor>              preference,
                                               bool                               inside = false)
    {
        return {.componentId    = component.getId(),
                .image          = image,
                .inside         = inside,
                .preference     = std::move(preference),
                .rememberEditor = [this](const Editor& editor) { m_remembered.push_back(editor); },
                .copyRefusal    = [this] { return m_refusal; }};
    }

    /// The editors "Always use these settings" stored, in order.
    [[nodiscard]] const std::vector<Editor>& remembered() const noexcept { return m_remembered; }
    /// The refusal the requests' copyRefusal() gives (none at first).
    void refuseCopies(std::optional<UserPrompts::Message> refusal)
    {
        m_refusal = std::move(refusal);
    }

    /// The edit of @p request over no parent.
    [[nodiscard]] std::shared_ptr<DecalImage> edit(const DecalEditor::Request& request) const
    {
        return DecalEditor::edit(nullptr, services(), document(), request);
    }

private:
    Gui::Test::TestGuiServices          m_services;
    QtRocket::Test::AlphaDocument       m_alpha;
    std::shared_ptr<DecalImage>         m_a;
    std::shared_ptr<DecalImage>         m_b;
    std::shared_ptr<DecalImage>         m_c;
    std::vector<Editor>                 m_remembered;
    std::optional<UserPrompts::Message> m_refusal;
};

/// The default editor.
[[nodiscard]] Editor systemEditor()
{
    return {.useSystemEditor = true, .commandLine = QString()};
}

/// The command line @p command.
[[nodiscard]] Editor commandEditor(const QString& command)
{
    return {.useSystemEditor = false, .commandLine = command};
}

/// The decal file of @p image; an empty path (with a test failure) for none.
[[nodiscard]] std::filesystem::path decalFileOf(const DecalImage& image)
{
    if (!image.getDecalFile().has_value())
    {
        ADD_FAILURE() << image.getName() << " has no decal file";
        return {};
    }
    return *image.getDecalFile();
}

/// Expects @p file to be a temporary file of @p design's services named "OR_graphics", six
/// characters and @p suffix.
void expectTemporaryFile(EditedDesign& design, const std::filesystem::path& file,
                         const std::string& suffix)
{
    EXPECT_EQ(file.parent_path(),
              design.test().temporaryFiles().directory().value_or(std::filesystem::path()));
    const std::string name = QtStrings::toUtf8(QtStrings::fromPath(file.filename()));
    EXPECT_TRUE(name.starts_with("OR_graphics")) << name;
    EXPECT_TRUE(name.ends_with(suffix)) << name;
    EXPECT_EQ(name.size(), std::string("OR_graphicsXXXXXX").size() + suffix.size()) << name;
}

/// The URL the default editor opens @p file with.
[[nodiscard]] QUrl urlOf(const std::filesystem::path& file)
{
    return QUrl::fromLocalFile(QtStrings::fromPath(FileNames::absoluteFile(file)));
}

TEST_F(DecalEditorTest, AStoredEditorStartsAtOnceForAnImageUsedOnce)
{
    // EditDecalHelper.editDecal(): usageCount == 1 && sysPrefSet: launchEditor() at once.
    EditedDesign                      design;
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.nose(), design.c(), systemEditor()));
    EXPECT_EQ(edited, design.c());
    EXPECT_TRUE(design.prompts().editDecalRequests().empty());
    // Exported to a temporary file, which is the image's decal file from now on and watched.
    const std::filesystem::path file = decalFileOf(*design.c());
    expectTemporaryFile(design, file, ".png");
    EXPECT_EQ(textOf(*design.c()), "source c");
    EXPECT_EQ(design.test().decalFileWatcher().currentWatches(),
              (std::vector<Gui::Test::ManualDecalFileWatcher::Watch>{
                  {.imageName = "decals/c.png", .file = file}}));
    // The default editor: the file's URL, opened with the desktop's program for it.
    ASSERT_EQ(design.test().externalLauncher().launches().size(), 1U);
    EXPECT_EQ(design.test().externalLauncher().openedUrls(), std::vector<QUrl>{urlOf(file)});
    EXPECT_EQ(imageOf(design.nose().getAppearance()), "decals/c.png");
}

TEST_F(DecalEditorTest, AStoredCommandLineStartsItsProgramDetached)
{
    // OpenRocket bug 63, fixed: the program is started detached, nothing waits for it.
    EditedDesign                      design;
    const std::shared_ptr<DecalImage> edited = design.edit(
        design.request(design.nose(), design.c(), commandEditor(QStringLiteral("gimp --new %%"))));
    EXPECT_EQ(edited, design.c());
    const QString     file = QtStrings::fromPath(FileNames::absoluteFile(decalFileOf(*design.c())));
    const QStringList tokens = EditorCommandLine::build(QStringLiteral("gimp --new %%"), file);
    const std::vector<Launch>& launches = design.test().externalLauncher().launches();
    ASSERT_EQ(launches.size(), 1U);
    EXPECT_EQ(launches.at(0).kind, Launch::Kind::PROGRAM);
    EXPECT_EQ(launches.at(0).program, tokens.first());
    EXPECT_EQ(launches.at(0).arguments, tokens.mid(1));
    EXPECT_EQ(launches.at(0).arguments.last(), file);
}

TEST_F(DecalEditorTest, WithoutAPreferenceTheDialogAsksForTheEditor)
{
    EditedDesign                  design;
    const QtRocket::Test::TempDir directory;
    design.test().preferences().setDefaultDirectory(directory.path());
    design.prompts().answerEditDecal(
        UserPrompts::EditDecalAnswer{.editOne         = true,
                                     .useSystemEditor = false,
                                     .commandLine     = QStringLiteral("gimp"),
                                     .rememberEditor  = false});
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.nose(), design.c(), std::nullopt));
    EXPECT_EQ(edited, design.c());
    // Asked for the editor, the image used once (no "just this one"), the chooser starting in the
    // default directory (GraphicsEditorChooser.determineInitialDirectory()).
    ASSERT_EQ(design.prompts().editDecalRequests().size(), 1U);
    EXPECT_EQ(design.prompts().editDecalRequests().front(),
              (UserPrompts::EditDecalRequest{
                  .askForEditor = true, .usageCount = 1, .editorDirectory = directory.path()}));
    // The dialog's command line, not stored.
    ASSERT_EQ(design.test().externalLauncher().launches().size(), 1U);
    EXPECT_EQ(design.test().externalLauncher().launches().front().program,
              EditorCommandLine::build(QStringLiteral("gimp"), QStringLiteral("f")).first());
    EXPECT_TRUE(design.remembered().empty());
    // Used once: "just this one" gives the image itself (makeUniqueDecal()), set again.
    EXPECT_EQ(design.document().getDecalList().size(), 3U);
    EXPECT_EQ(imageOf(design.nose().getAppearance()), "decals/c.png");
}

TEST_F(DecalEditorTest, AlwaysUseTheseSettingsStoresTheDialogsEditor)
{
    EditedDesign design;
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = true});
    static_cast<void>(design.edit(design.request(design.nose(), design.c(), std::nullopt)));
    EXPECT_EQ(design.remembered(), std::vector<Editor>{systemEditor()});
    design.prompts().answerEditDecal(
        UserPrompts::EditDecalAnswer{.editOne         = true,
                                     .useSystemEditor = false,
                                     .commandLine     = QStringLiteral("gimp %%"),
                                     .rememberEditor  = true});
    static_cast<void>(design.edit(design.request(design.nose(), design.c(), std::nullopt)));
    EXPECT_EQ(design.remembered(),
              (std::vector<Editor>{systemEditor(), commandEditor(QStringLiteral("gimp %%"))}));
}

TEST_F(DecalEditorTest, CancelEndsTheEditWithTheImageGiven)
{
    EditedDesign design;
    design.prompts().answerEditDecal(std::nullopt);
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.body(), design.a(), std::nullopt));
    EXPECT_EQ(edited, design.a());
    EXPECT_FALSE(design.a()->getDecalFile().has_value());
    EXPECT_TRUE(design.test().externalLauncher().launches().empty());
    EXPECT_TRUE(design.test().decalFileWatcher().watchHistory().empty());
    EXPECT_FALSE(design.test().temporaryFiles().directory().has_value());
    EXPECT_EQ(design.document().getDecalList().size(), 3U);
}

TEST_F(DecalEditorTest, AnImageUsedTwiceIsAskedForEvenWithAStoredEditor)
{
    // usageCount 2: the dialog offers "just this one" and "all", and with an editor stored it
    // does not ask for one (promptForEditor false); the stored editor starts.
    EditedDesign design;
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = false,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    const std::shared_ptr<DecalImage> edited = design.edit(
        design.request(design.body(), design.a(), commandEditor(QStringLiteral("gimp"))));
    ASSERT_EQ(design.prompts().editDecalRequests().size(), 1U);
    EXPECT_FALSE(design.prompts().editDecalRequests().front().askForEditor);
    EXPECT_EQ(design.prompts().editDecalRequests().front().usageCount, 2U);
    // "all": the image both components show is edited.
    EXPECT_EQ(edited, design.a());
    expectTemporaryFile(design, decalFileOf(*design.a()), ".png");
    EXPECT_EQ(imageOf(design.body().getAppearance()), "decals/a.png");
    EXPECT_EQ(imageOf(design.fins().getAppearance()), "decals/a.png");
    ASSERT_EQ(design.test().externalLauncher().launches().size(), 1U);
    EXPECT_EQ(design.test().externalLauncher().launches().front().kind, Launch::Kind::PROGRAM);
    EXPECT_TRUE(design.remembered().empty());
}

TEST_F(DecalEditorTest, JustThisOneGivesTheComponentACopyOfItsOwn)
{
    // EditDecalHelper.makeDecalUnique(): document.makeUniqueDecal(), then the component's
    // appearance with the copy; the copy is exported and watched, the original untouched.
    EditedDesign design;
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.body(), design.a(), std::nullopt));
    ASSERT_NE(edited, nullptr);
    EXPECT_EQ(edited->getName(), "decals/a (1).png");
    EXPECT_EQ(design.document().findDecalImage("decals/a (1).png"), edited);
    EXPECT_EQ(imageOf(design.body().getAppearance()), "decals/a (1).png");
    // Only the image changed: the decal's other fields are kept.
    EXPECT_EQ(design.body().getAppearance(),
              std::optional<Appearance>(decalAppearance("decals/a (1).png")));
    EXPECT_EQ(imageOf(design.fins().getAppearance()), "decals/a.png");
    EXPECT_EQ(imageOf(design.body().getInsideColorComponentHandler().getInsideAppearance()),
              "decals/b.png");
    expectTemporaryFile(design, decalFileOf(*edited), ".png");
    EXPECT_EQ(textOf(*edited), "source a");
    EXPECT_FALSE(design.a()->getDecalFile().has_value());
    EXPECT_FALSE(edited->hasSameSource(*design.a()));
    ASSERT_EQ(design.test().decalFileWatcher().currentWatches().size(), 1U);
    EXPECT_EQ(design.test().decalFileWatcher().currentWatches().front().imageName,
              "decals/a (1).png");
}

TEST_F(DecalEditorTest, JustThisOneOfTheInsideGivesTheInsideACopy)
{
    // EditDecalHelper.makeDecalUniqueInside(): the inside appearance's image.
    EditedDesign design;
    design.body().setAppearance(decalAppearance("decals/b.png"));
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.body(), design.b(), std::nullopt, true));
    ASSERT_NE(edited, nullptr);
    EXPECT_EQ(edited->getName(), "decals/b (1).png");
    EXPECT_EQ(imageOf(design.body().getInsideColorComponentHandler().getInsideAppearance()),
              "decals/b (1).png");
    EXPECT_EQ(imageOf(design.body().getAppearance()), "decals/b.png");
}

TEST_F(DecalEditorTest, ACopyTooManyIsRefused)
{
    // The orchestrator's decision O-M5-21: the copy is refused with the caller's message, and
    // nothing changes.
    EditedDesign design;
    design.refuseCopies(UserPrompts::Message{.severity = UserPrompts::Severity::WARNING,
                                             .title    = DecalEditor::title(),
                                             .lines    = {QStringLiteral("Too many images.")}});
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    EXPECT_EQ(design.edit(design.request(design.body(), design.a(), std::nullopt)), nullptr);
    ASSERT_EQ(design.prompts().prompts().size(), 2U);
    EXPECT_EQ(design.prompts().prompts().at(1).kind, Kind::MESSAGE);
    EXPECT_EQ(design.prompts().prompts().at(1).title, QStringLiteral("Edit decal"));
    EXPECT_EQ(design.prompts().prompts().at(1).texts,
              (QStringList{QStringLiteral("WARNING"), QStringLiteral("Too many images.")}));
    EXPECT_EQ(design.document().getDecalList().size(), 3U);
    EXPECT_EQ(imageOf(design.body().getAppearance()), "decals/a.png");
    EXPECT_TRUE(design.test().externalLauncher().launches().empty());
    // An image used once makes no copy, and is not refused.
    EXPECT_EQ(design.edit(design.request(design.nose(), design.c(), systemEditor())), design.c());
}

TEST_F(DecalEditorTest, AComponentThatIsGoneEndsTheEditWithoutAnImage)
{
    // The component is looked up by its id after "Edit decal" (whose event loop may change the
    // design): one that is gone ends the edit.
    EditedDesign               design;
    const DecalEditor::Request request = design.request(design.fins(), design.a(), std::nullopt);
    static_cast<void>(design.body().removeChild(&design.fins()));
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    EXPECT_EQ(design.edit(request), nullptr);
    EXPECT_TRUE(design.test().externalLauncher().launches().empty());
    EXPECT_EQ(design.document().getDecalList().size(), 3U);
}

TEST_F(DecalEditorTest, AMissingSourceIsLookedForAndTheExportTriedAgain)
{
    // DecalNotFoundException: DecalNotFoundDialog, then launchEditor() again.
    EditedDesign                  design;
    const QtRocket::Test::TempDir directory;
    const std::filesystem::path   missing = directory.resolve("missing.png");
    design.c()->setDecalFile(missing);
    const std::filesystem::path found = directory.resolve("found.png");
    ASSERT_TRUE(QtRocket::writeTextFile(found, "found c").has_value());
    design.prompts().answerDecalFile(
        UserPrompts::OpenFileAnswer{.files = {found}, .directory = directory.path()});
    const std::shared_ptr<DecalImage> edited =
        design.edit(design.request(design.nose(), design.c(), systemEditor()));
    EXPECT_EQ(edited, design.c());
    ASSERT_EQ(design.prompts().prompts().size(), 1U);
    EXPECT_EQ(design.prompts().prompts().front().kind, Kind::DECAL_FILE);
    EXPECT_TRUE(design.prompts()
                    .prompts()
                    .front()
                    .texts.join(QStringLiteral("\n"))
                    .contains(QStringLiteral("Could not find decal source file")));
    // The file found, then exported: the editor edits a copy of what was found.
    EXPECT_EQ(textOf(*design.c()), "found c");
    expectTemporaryFile(design, decalFileOf(*design.c()), ".png");
    EXPECT_EQ(design.test().preferences().getDefaultDirectory(), directory.path());
    EXPECT_EQ(design.test().externalLauncher().launches().size(), 1U);
}

TEST_F(DecalEditorTest, AMissingSourceNotLookedForStartsNoEditor)
{
    EditedDesign                  design;
    const QtRocket::Test::TempDir directory;
    design.c()->setDecalFile(directory.resolve("missing.png"));
    design.prompts().answerDecalFile(std::nullopt);
    EXPECT_EQ(design.edit(design.request(design.nose(), design.c(), systemEditor())), design.c());
    EXPECT_TRUE(design.test().externalLauncher().launches().empty());
    EXPECT_TRUE(design.test().decalFileWatcher().watchHistory().empty());
    // The temporary file of the failed export is gone.
    const std::filesystem::path made =
        design.test().temporaryFiles().directory().value_or(std::filesystem::path());
    ASSERT_FALSE(made.empty());
    EXPECT_TRUE(std::filesystem::is_empty(made));
}

TEST_F(DecalEditorTest, AnEditorThatDoesNotStartIsShownAndGivesNoImage)
{
    // AppearancePanel.editButtonAction(): ERROR, an empty title, the message and the help.
    EditedDesign design;
    design.test().externalLauncher().setSucceeds(false);
    EXPECT_EQ(design.edit(design.request(design.nose(), design.c(), systemEditor())), nullptr);
    ASSERT_EQ(design.prompts().prompts().size(), 1U);
    EXPECT_EQ(design.prompts().prompts().front().kind, Kind::MESSAGE);
    EXPECT_EQ(design.prompts().prompts().front().title, QString());
    EXPECT_EQ(design.prompts().prompts().front().texts,
              (QStringList{
                  QStringLiteral("ERROR"), QStringLiteral("Cannot launch system graphics editor"),
                  QStringLiteral("The editor used can be modified in the Preferences dialog.")}));
    // The export and the watch stay (as Java's).
    EXPECT_EQ(design.test().decalFileWatcher().currentWatches().size(), 1U);

    const std::shared_ptr<DecalImage> failed = design.edit(
        design.request(design.nose(), design.c(), commandEditor(QStringLiteral("gimp %%"))));
    EXPECT_EQ(failed, nullptr);
    const QString file = QtStrings::fromPath(FileNames::absoluteFile(decalFileOf(*design.c())));
    ASSERT_EQ(design.prompts().prompts().size(), 2U);
    EXPECT_EQ(
        design.prompts().prompts().at(1).texts,
        (QStringList{
            QStringLiteral("ERROR"),
            QStringLiteral("Cannot launch graphics editor with command '") +
                EditorCommandLine::build(QStringLiteral("gimp %%"), file).join(QLatin1Char(' ')) +
                QStringLiteral("'"),
            QStringLiteral("The editor used can be modified in the Preferences dialog.")}));
}

TEST_F(DecalEditorTest, AFailedStartAfterJustThisOneKeepsTheCopy)
{
    // As Java: editDecal() throws after makeDecalUnique(): the component keeps the copy, and the
    // section is given no image.
    EditedDesign design;
    design.test().externalLauncher().setSucceeds(false);
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = true,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    EXPECT_EQ(design.edit(design.request(design.body(), design.a(), std::nullopt)), nullptr);
    EXPECT_EQ(imageOf(design.body().getAppearance()), "decals/a (1).png");
}

TEST_F(DecalEditorTest, WithoutTemporaryFilesTheFileCannotBeMade)
{
    // EditDecalHelper.createFileException: "Cannot create temporary file OR_graphics.png".
    EditedDesign design;
    GuiServices  services = design.services();
    services.setTemporaryFiles(nullptr);
    EXPECT_EQ(DecalEditor::edit(nullptr, services, design.document(),
                                design.request(design.nose(), design.c(), systemEditor())),
              nullptr);
    ASSERT_EQ(design.prompts().prompts().size(), 1U);
    EXPECT_EQ(design.prompts().prompts().front().title, QString());
    EXPECT_EQ(design.prompts().prompts().front().texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("Cannot create temporary file OR_graphics.png")}));
    EXPECT_TRUE(design.test().externalLauncher().launches().empty());
}

TEST_F(DecalEditorTest, WithoutALauncherNothingStarts)
{
    EditedDesign design;
    GuiServices  services = design.services();
    services.setExternalLauncher(nullptr);
    services.setDecalFileWatcher(nullptr);
    EXPECT_EQ(DecalEditor::edit(nullptr, services, design.document(),
                                design.request(design.nose(), design.c(), systemEditor())),
              design.c());
    expectTemporaryFile(design, decalFileOf(*design.c()), ".png");
    EXPECT_TRUE(design.prompts().prompts().empty());
}

TEST_F(DecalEditorTest, TheTemporaryFileTakesTheImageNamesExtension)
{
    // The probe's "== temporary files": the text from the last dot, unless the dot is the name's
    // first character; "tmp" (without a dot) for a name without one.
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("decals/a.png"), QStringLiteral(".png"));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("decals/noext"), QStringLiteral("tmp"));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("decals/.hidden"), QStringLiteral(".hidden"));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("decals/b.tar.gz"), QStringLiteral(".gz"));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("decals/c."), QStringLiteral("."));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix(".x"), QStringLiteral("tmp"));
    EXPECT_EQ(DecalEditor::temporaryFileSuffix("/datafiles/textures/balsa.jpg"),
              QStringLiteral(".jpg"));
    EXPECT_EQ(DecalEditor::temporaryFilePrefix(), QStringLiteral("OR_graphics"));
}

TEST_F(DecalEditorTest, TheTextsAreOpenRocketsMessages)
{
    EXPECT_EQ(DecalEditor::createFileError(QStringLiteral("/t/x.png")),
              QStringLiteral("Cannot create temporary file /t/x.png"));
    EXPECT_EQ(DecalEditor::systemEditorError(),
              QStringLiteral("Cannot launch system graphics editor"));
    EXPECT_EQ(DecalEditor::commandError(QStringLiteral("gimp /t/x.png")),
              QStringLiteral("Cannot launch graphics editor with command 'gimp /t/x.png'"));
    EXPECT_EQ(DecalEditor::preferencesHelp(),
              QStringLiteral("The editor used can be modified in the Preferences dialog."));
    EXPECT_EQ(DecalEditor::title(), QStringLiteral("Edit decal"));
}

TEST_F(DecalEditorTest, ARequestWithoutAnImageIsABug)
{
    EditedDesign         design;
    DecalEditor::Request request = design.request(design.nose(), design.c(), systemEditor());
    request.image                = nullptr;
    EXPECT_THROW(static_cast<void>(design.edit(request)), BugError);
}

TEST_F(DecalEditorTest, TheEditorsSavesReachTheDesign)
{
    // The watcher fires the image's change event: the components that show it fire
    // TEXTURE_CHANGE, and the next save writes what the editor saved.
    EditedDesign design;
    design.prompts().answerEditDecal(UserPrompts::EditDecalAnswer{.editOne         = false,
                                                                  .useSystemEditor = true,
                                                                  .commandLine     = QString(),
                                                                  .rememberEditor  = false});
    ASSERT_EQ(design.edit(design.request(design.body(), design.a(), std::nullopt)), design.a());
    const std::filesystem::path file = decalFileOf(*design.a());
    ASSERT_TRUE(QtRocket::writeTextFile(file, "edited a").has_value());
    QtRocket::Test::RocketEventRecorder events(design.document().getRocket());
    design.document().setSaved(true);
    EXPECT_TRUE(design.test().decalFileWatcher().fire(*design.a()));
    EXPECT_EQ(events.take(),
              "C[BodyTube,texture,nonfunctional] C[TrapezoidFinSet,texture,nonfunctional]");
    EXPECT_FALSE(design.document().isSaved());

    GeneralRocketSaver                   saver(design.test().preferences());
    const Result<std::vector<std::byte>> bytes =
        saver.saveToBytes(design.document(), design.document().getDefaultStorageOptions());
    ASSERT_TRUE(bytes.has_value());
    const Result<ZipArchive> archive = ZipArchive::fromBytes(*bytes);
    ASSERT_TRUE(archive.has_value());
    const std::vector<std::byte>* const saved = archive->find("decals/a.png");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(QtRocket::bytesToString(*saved), "edited a");
}

}  // namespace

}  // namespace QtRocket::Gui
