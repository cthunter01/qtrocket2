// File > Save decal images... (main/DecalExport, OpenRocket's ExportDecalAction): the item's
// enabled state (OpenRocket bug 64), the questions and the files written for one decal and for
// several, the overwrite questions, a missing source looked for and written (OpenRocket bug 65),
// two decals of one file name (OpenRocket bug 66), the failures, a window closed during a question,
// the WindowManager's wiring, and (DecalExportGolden) the File menu's item against the design-tab
// pins of OpenRocket's.

#include "QtRocket/gui/main/DecalExport.h"

#include <cstddef>
#include <filesystem>
#include <format>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QByteArray>
#include <QChar>
#include <QCoreApplication>
#include <QList>
#include <QMenu>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/file/FileSystemAttachmentFactory.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/rocket/AppearanceBuilder.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "document/TestAttachments.h"
#include "goldens/DesignTabPins.h"
#include "goldens/SwingEntryPin.h"
#include "widgets/DecalTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using DecalExportTest   = Gui::Test::GuiTest;
using DecalExportGolden = Gui::Test::GuiTest;
using Gui::Test::ScriptedUserPrompts;
using Kind  = ScriptedUserPrompts::Kind;
using Lines = std::vector<std::string>;

/// The bytes of @p file; none, with a test failure, when it cannot be read.
[[nodiscard]] std::vector<std::byte> bytesOfFile(const std::filesystem::path& file)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().message;
        return {};
    }
    return *bytes;
}

/// The bytes of the decal fixture @p fixture (tests/data/decals).
[[nodiscard]] std::vector<std::byte> fixtureBytes(std::string_view fixture)
{
    return bytesOfFile(QtRocket::Test::testDataDir() / "decals" / std::string(fixture));
}

/// Registers in @p document a decal named @p name with the bytes of the decal fixture @p fixture,
/// found by its name as an archive's are (not a file): its image.
std::shared_ptr<DecalImage> addDecal(OpenRocketDocument& document, std::string name,
                                     std::string_view fixture)
{
    return document.getDecalImage(
        std::make_shared<QtRocket::Test::MemoryAttachment>(std::move(name), fixtureBytes(fixture)));
}

/// Gives @p component an appearance with the decal @p image, a change of the design.
void showDecalOn(RocketComponent& component, const DecalImage& image)
{
    AppearanceBuilder builder;
    builder.setImage(image.getName());
    component.setAppearance(builder.getAppearance());
}

/// The kinds of @p prompts' questions and messages, in order, by name.
[[nodiscard]] std::vector<std::string_view> promptKinds(const ScriptedUserPrompts& prompts)
{
    std::vector<std::string_view> kinds;
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// A design window of a design, as the WindowManager opens one for Save decal images (its
/// DecalExport installed), over test services, with a directory for the files.
class ExportWindow
{
public:
    explicit ExportWindow(OpenRocketDocument& document)
      : m_window(std::make_unique<MainWindow>(document, m_services.services()))
    {
        static_cast<void>(DecalExport::install(*m_window, m_services.services()));
    }

    [[nodiscard]] MainWindow* window() const noexcept { return m_window.get(); }
    [[nodiscard]] QAction&    item() const { return *m_window->menus().exportDecalAction(); }
    [[nodiscard]] ScriptedUserPrompts&           prompts() { return m_services.prompts(); }
    [[nodiscard]] Gui::Test::TestGuiServices&    services() { return m_services; }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }
    [[nodiscard]] std::filesystem::path          resolve(std::string_view name) const
    {
        return m_directory.resolve(std::string(name));
    }

    /// Save decal images... at once (DecalExport::exportDecals()).
    void exportDecals() { DecalExport::exportDecals(*m_window, m_services.services()); }

    /// Closes the window (destroys it).
    void closeWindow() { m_window.reset(); }

private:
    Gui::Test::TestGuiServices  m_services;
    QtRocket::Test::TempDir     m_directory;
    std::unique_ptr<MainWindow> m_window;
};

// ---------------------------------------------------------------------- the item (bug 64)

TEST_F(DecalExportTest, TheItemFollowsTheDecalsOfTheDesign)
{
    // OpenRocket bug 64: BasicFrame sets the state at the window's creation only.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const ExportWindow exporting(*document);
    EXPECT_FALSE(exporting.item().isEnabled());
    RocketComponent&                  stage = document->getRocket().getChild(0);
    const std::shared_ptr<DecalImage> image = addDecal(*document, "decals/small.png", "small.png");
    showDecalOn(stage, *image);
    EXPECT_TRUE(exporting.item().isEnabled());
    // The Appearance tab's Delete takes it off the components and out of the list.
    EXPECT_TRUE(document->removeDecal(image.get()));
    EXPECT_FALSE(exporting.item().isEnabled());
}

TEST_F(DecalExportTest, AnOpenedDesignWithDecalsHasTheItemEnabled)
{
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const ExportWindow             exporting(example.document());
    EXPECT_TRUE(exporting.item().isEnabled());
    EXPECT_EQ(exporting.item().objectName(), QStringLiteral("exportDecalAction"));
}

TEST_F(DecalExportTest, TheItemAsksOneTurnOfTheEventLoopLater)
{
    // After the menu has closed: nothing is asked inside the item's action.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    exporting.prompts().answerExportDecals(std::nullopt);
    exporting.item().trigger();
    EXPECT_TRUE(exporting.prompts().prompts().empty());
    QCoreApplication::processEvents();
    ASSERT_EQ(exporting.prompts().exportDecalsQuestions().size(), 1U);
    EXPECT_EQ(exporting.prompts().exportDecalsQuestions().front().decalNames,
              (QStringList{QStringLiteral("decals/BodyStripe.png"),
                           QStringLiteral("decals/TailStripe.png")}));
    EXPECT_EQ(promptKinds(exporting.prompts()), std::vector<std::string_view>{"EXPORT_DECALS"});
}

TEST_F(DecalExportTest, AWindowClosedBeforeTheTurnAsksNothing)
{
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    exporting.item().trigger();
    exporting.closeWindow();
    QCoreApplication::processEvents();
    EXPECT_TRUE(exporting.prompts().prompts().empty());
}

TEST_F(DecalExportTest, ADesignWithoutDecalsSaysSo)
{
    // ExportDecalAction.export(): JOptionPane.showMessageDialog(parent, selection.required).
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    ExportWindow exporting(*document);
    exporting.exportDecals();
    ASSERT_EQ(exporting.prompts().prompts().size(), 1U);
    const ScriptedUserPrompts::Prompt& message = exporting.prompts().prompts().front();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Message"));
    EXPECT_EQ(message.texts, (QStringList{QStringLiteral("INFORMATION"),
                                          QStringLiteral("Select at least one decal to export.")}));
}

TEST_F(DecalExportTest, CancelOfTheSelectionWritesNothing)
{
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    exporting.prompts().answerExportDecals(std::nullopt);
    exporting.exportDecals();
    EXPECT_EQ(promptKinds(exporting.prompts()), std::vector<std::string_view>{"EXPORT_DECALS"});
    EXPECT_TRUE(exporting.prompts().saveFileRequests().empty());
}

// ------------------------------------------------------------------------------- one decal

TEST_F(DecalExportTest, OneDecalGoesToTheFileChosen)
{
    // openChooserDialog(): SINGLE_FILE, the decal's file name in the default directory; then the
    // chooser's directory stored and the image's own bytes written.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    const std::filesystem::path    start = exporting.resolve("start");
    exporting.services().preferences().setDefaultDirectory(start);
    const std::filesystem::path file = exporting.resolve("stripe.png");
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/BodyStripe.png")});
    exporting.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = file,
                                    .directory          = exporting.directory().path(),
                                    .saveSimulationData = std::nullopt});
    exporting.exportDecals();

    ASSERT_EQ(exporting.prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = exporting.prompts().saveFileRequests().front();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters, QStringList{FileNames::allFilesFilter()});
    EXPECT_EQ(request.directory, start);
    EXPECT_EQ(request.fileName, QStringLiteral("BodyStripe.png"));
    EXPECT_TRUE(request.refuseIllegalNames);
    EXPECT_FALSE(request.saveSimulationData.has_value());
    EXPECT_EQ(promptKinds(exporting.prompts()),
              (std::vector<std::string_view>{"EXPORT_DECALS", "SAVE_FILE"}));
    EXPECT_EQ(exporting.services().preferences().getDefaultDirectory(),
              exporting.directory().path());

    const Gui::Test::ImageReadback written = Gui::Test::readImageFile(file);
    EXPECT_TRUE(written.valid) << QtStrings::toUtf8(written.error);
    EXPECT_EQ(written.format, QByteArrayLiteral("png"));
    EXPECT_EQ(written.size, QSize(64, 64));
    const Result<std::vector<std::byte>> source =
        example.document().findDecalImage("decals/BodyStripe.png")->getBytes();
    ASSERT_TRUE(source.has_value());
    EXPECT_EQ(bytesOfFile(file), *source);
}

TEST_F(DecalExportTest, OneDecalReplacesAFileOnlyWhenTheUserSaysSo)
{
    // FileHelper.confirmWrite(); the chooser's directory is stored before it.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    const std::filesystem::path    file = exporting.resolve("stripe.png");
    ASSERT_TRUE(writeTextFile(file, "old").has_value());
    const UserPrompts::SaveFileAnswer answer{.file               = file,
                                             .directory          = exporting.directory().path(),
                                             .saveSimulationData = std::nullopt};
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/TailStripe.png")});
    exporting.prompts().answerSaveFile(answer);
    exporting.prompts().answerOverwrite(false);
    exporting.exportDecals();
    EXPECT_EQ(bytesOfFile(file), stringToBytes("old"));
    EXPECT_EQ(exporting.services().preferences().getDefaultDirectory(),
              exporting.directory().path());
    const ScriptedUserPrompts::Prompt& overwrite = exporting.prompts().prompts().back();
    EXPECT_EQ(overwrite.kind, Kind::OVERWRITE);
    EXPECT_EQ(overwrite.texts, QStringList{QStringLiteral("stripe.png")});

    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/TailStripe.png")});
    exporting.prompts().answerSaveFile(answer);
    exporting.prompts().answerOverwrite(true);
    exporting.exportDecals();
    EXPECT_EQ(Gui::Test::readImageFile(file).size, QSize(64, 64));
}

TEST_F(DecalExportTest, AFileThatCannotBeWrittenSaysSo)
{
    // The IOException: ERROR, an empty title, ExportDecalDialog.exception with the absolute path.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    const std::filesystem::path    folder = exporting.resolve("folder");
    std::filesystem::create_directories(folder);
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/BodyStripe.png")});
    exporting.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = folder,
                                    .directory          = exporting.directory().path(),
                                    .saveSimulationData = std::nullopt});
    exporting.prompts().answerOverwrite(true);
    exporting.exportDecals();
    const ScriptedUserPrompts::Prompt& message = exporting.prompts().prompts().back();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_TRUE(message.title.isEmpty());
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("Unable to write decal to file '%1'")
                               .arg(QtStrings::fromPath(FileNames::absoluteFile(folder)))}));
}

// --------------------------------------------------------------------- a missing source (65)

TEST_F(DecalExportTest, AMissingSourceFoundIsWrittenFromIt)
{
    // DecalNotFoundDialog: the file found becomes the decal file and its directory the default
    // directory. OpenRocket bug 65: the decal is then written (Java writes nothing).
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    ExportWindow                      exporting(*document);
    const std::filesystem::path       gone = exporting.resolve("gone/missing.png");
    const std::shared_ptr<DecalImage> image =
        document->getDecalImage(FileSystemAttachmentFactory::getFileAttachment(gone));
    const std::filesystem::path found =
        Gui::Test::copyDecalFixture("tall.png", exporting.resolve("found"));
    const std::filesystem::path file = exporting.resolve("out.png");
    exporting.prompts().answerExportDecals(QStringList{QtStrings::fromUtf8(image->getName())});
    exporting.prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = file,
                                    .directory          = exporting.directory().path(),
                                    .saveSimulationData = std::nullopt});
    exporting.prompts().answerDecalFile(
        UserPrompts::OpenFileAnswer{.files = {found}, .directory = exporting.resolve("found")});
    exporting.exportDecals();

    EXPECT_EQ(promptKinds(exporting.prompts()),
              (std::vector<std::string_view>{"EXPORT_DECALS", "SAVE_FILE", "DECAL_FILE"}));
    const ScriptedUserPrompts::Prompt& question = exporting.prompts().prompts().back();
    ASSERT_FALSE(question.texts.isEmpty());
    EXPECT_TRUE(
        question.texts.front().startsWith(QStringLiteral("Could not find decal source file")));
    EXPECT_EQ(image->getDecalFile(), std::optional(found));
    EXPECT_EQ(exporting.services().preferences().getDefaultDirectory(), exporting.resolve("found"));
    EXPECT_EQ(bytesOfFile(file), fixtureBytes("tall.png"));
}

TEST_F(DecalExportTest, AMissingSourceNotLookedForEndsTheExport)
{
    // DecalNotFoundDialog answered No: export() fails and exportMultiple() stops.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    ExportWindow                      exporting(*document);
    const std::shared_ptr<DecalImage> missing = document->getDecalImage(
        FileSystemAttachmentFactory::getFileAttachment(exporting.resolve("gone/missing.png")));
    static_cast<void>(addDecal(*document, "decals/small.png", "small.png"));
    exporting.prompts().answerExportDecals(
        QStringList{QStringLiteral("decals/missing.png"), QStringLiteral("decals/small.png")});
    exporting.prompts().answerOpenFiles(UserPrompts::OpenFileAnswer{
        .files = {exporting.resolve("out")}, .directory = exporting.directory().path()});
    exporting.prompts().answerDecalFile(std::nullopt);
    exporting.exportDecals();
    EXPECT_EQ(promptKinds(exporting.prompts()),
              (std::vector<std::string_view>{"EXPORT_DECALS", "OPEN_FILES", "DECAL_FILE"}));
    EXPECT_FALSE(std::filesystem::exists(exporting.resolve("out/missing.png")));
    EXPECT_FALSE(std::filesystem::exists(exporting.resolve("out/small.png")));
    EXPECT_EQ(missing->getDecalFile(), std::optional(exporting.resolve("gone/missing.png")));
}

// --------------------------------------------------------------------------- several decals

/// The size of the image of each file @p names of @p directory, "<name> <width>x<height>", or
/// "<name> invalid".
[[nodiscard]] std::vector<std::string> imageSizes(const std::filesystem::path&       directory,
                                                  std::initializer_list<const char*> names)
{
    std::vector<std::string> sizes;
    for (const char* const name : names)
    {
        const Gui::Test::ImageReadback written = Gui::Test::readImageFile(directory / name);
        sizes.push_back(written.valid ? std::format("{} {}x{}", name, written.size.width(),
                                                    written.size.height())
                                      : std::format("{} invalid", name));
    }
    return sizes;
}

TEST_F(DecalExportTest, SeveralDecalsGoToTheDirectoryChosenWhichIsMade)
{
    // openChooserDialog(): DIRECTORY in the default directory; ensureDirectory() makes it; each
    // decal under its file name, in the answer's order; the directory stored.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    const std::filesystem::path    start = exporting.resolve("start");
    exporting.services().preferences().setDefaultDirectory(start);
    const std::filesystem::path out = exporting.resolve("out/deeper");
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/TailStripe.png"),
                                                       QStringLiteral("decals/BodyStripe.png")});
    exporting.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {out}, .directory = exporting.resolve("out")});
    exporting.exportDecals();

    ASSERT_EQ(exporting.prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = exporting.prompts().openFileRequests().front();
    EXPECT_EQ(request.selection, UserPrompts::OpenFileSelection::DIRECTORY);
    EXPECT_EQ(request.directory, start);
    EXPECT_FALSE(request.multipleFiles);
    EXPECT_EQ(promptKinds(exporting.prompts()),
              (std::vector<std::string_view>{"EXPORT_DECALS", "OPEN_FILES"}));
    EXPECT_EQ(exporting.services().preferences().getDefaultDirectory(), out);
    EXPECT_EQ(imageSizes(out, {"TailStripe.png", "BodyStripe.png"}),
              (std::vector<std::string>{"TailStripe.png 64x64", "BodyStripe.png 64x64"}));
}

TEST_F(DecalExportTest, ADirectoryThatIsAFileSaysSoAndWritesNothing)
{
    // ensureDirectory(): ExportDecalDialog.directory.required.
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    const std::filesystem::path    file = exporting.resolve("a-file");
    ASSERT_TRUE(writeTextFile(file, "old").has_value());
    exporting.services().preferences().setDefaultDirectory(exporting.resolve("start"));
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/BodyStripe.png"),
                                                       QStringLiteral("decals/TailStripe.png")});
    exporting.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = exporting.directory().path()});
    exporting.exportDecals();
    const ScriptedUserPrompts::Prompt& message = exporting.prompts().prompts().back();
    EXPECT_EQ(message.kind, Kind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Message"));
    EXPECT_EQ(message.texts,
              (QStringList{QStringLiteral("INFORMATION"),
                           QStringLiteral("Select or create a folder when exporting multiple "
                                          "decals.")}));
    EXPECT_EQ(bytesOfFile(file), stringToBytes("old"));
    EXPECT_EQ(exporting.services().preferences().getDefaultDirectory(), exporting.resolve("start"));
}

/// A design with the decals a, b and c (the fixtures small, tall and wide), each found by its
/// name.
[[nodiscard]] std::unique_ptr<OpenRocketDocument> threeDecalDesign()
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    static_cast<void>(addDecal(*document, "decals/a.png", "small.png"));
    static_cast<void>(addDecal(*document, "decals/b.png", "tall.png"));
    static_cast<void>(addDecal(*document, "decals/c.png", "wide.png"));
    return document;
}

/// Writes "old" into a.png, b.png and c.png of @p directory.
void writeOldFiles(const std::filesystem::path& directory)
{
    std::filesystem::create_directories(directory);
    for (const char* const name : {"a.png", "b.png", "c.png"})
    {
        EXPECT_TRUE(writeTextFile(directory / name, "old").has_value());
    }
}

/// Which of a.png, b.png and c.png of @p directory hold their decal's bytes ("new") or still
/// "old".
[[nodiscard]] std::vector<std::string> fileStates(const std::filesystem::path& directory)
{
    std::vector<std::string> states;
    for (const char* const name : {"a.png", "b.png", "c.png"})
    {
        states.emplace_back(bytesOfFile(directory / name) == stringToBytes("old") ? "old" : "new");
    }
    return states;
}

/// Exports the three decals of threeDecalDesign() into @p directory through @p exporting, with
/// @p choices for the overwrite questions.
void exportThree(ExportWindow& exporting, const std::filesystem::path& directory,
                 const std::vector<UserPrompts::OverwriteChoice>& choices)
{
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/a.png"),
                                                       QStringLiteral("decals/b.png"),
                                                       QStringLiteral("decals/c.png")});
    exporting.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {directory}, .directory = directory});
    for (const UserPrompts::OverwriteChoice choice : choices)
    {
        exporting.prompts().answerOverwriteAll(choice);
    }
    exporting.exportDecals();
}

/// The file names of the overwrite questions of @p prompts, in order.
[[nodiscard]] QStringList overwriteAllQuestions(const ScriptedUserPrompts& prompts)
{
    QStringList names;
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        if (prompt.kind == Kind::OVERWRITE_ALL)
        {
            names.append(prompt.texts);
        }
    }
    return names;
}

TEST_F(DecalExportTest, OverwriteAllAsksNoMore)
{
    // OverwritePrompter: Overwrite for a.png, Overwrite all for b.png, c.png without a question.
    const std::unique_ptr<OpenRocketDocument> document = threeDecalDesign();
    ExportWindow                              exporting(*document);
    const std::filesystem::path               out = exporting.resolve("out");
    writeOldFiles(out);
    exportThree(
        exporting, out,
        {UserPrompts::OverwriteChoice::OVERWRITE, UserPrompts::OverwriteChoice::OVERWRITE_ALL});
    EXPECT_EQ(overwriteAllQuestions(exporting.prompts()),
              (QStringList{QStringLiteral("a.png"), QStringLiteral("b.png")}));
    EXPECT_EQ(fileStates(out), (std::vector<std::string>{"new", "new", "new"}));
    EXPECT_EQ(bytesOfFile(out / "c.png"), fixtureBytes("wide.png"));
}

TEST_F(DecalExportTest, CancelOfAnOverwriteEndsTheExport)
{
    // OverwritePrompter's Cancel: exportMultiple() returns, what is written stays.
    const std::unique_ptr<OpenRocketDocument> document = threeDecalDesign();
    ExportWindow                              exporting(*document);
    const std::filesystem::path               out = exporting.resolve("out");
    writeOldFiles(out);
    exportThree(exporting, out,
                {UserPrompts::OverwriteChoice::OVERWRITE, UserPrompts::OverwriteChoice::CANCEL});
    EXPECT_EQ(overwriteAllQuestions(exporting.prompts()),
              (QStringList{QStringLiteral("a.png"), QStringLiteral("b.png")}));
    EXPECT_EQ(fileStates(out), (std::vector<std::string>{"new", "old", "old"}));
}

TEST_F(DecalExportTest, OnlyTheFilesThatExistAreAskedFor)
{
    const std::unique_ptr<OpenRocketDocument> document = threeDecalDesign();
    ExportWindow                              exporting(*document);
    const std::filesystem::path               out = exporting.resolve("out");
    writeOldFiles(out);
    std::filesystem::remove(out / "a.png");
    std::filesystem::remove(out / "c.png");
    exportThree(exporting, out, {UserPrompts::OverwriteChoice::OVERWRITE});
    EXPECT_EQ(overwriteAllQuestions(exporting.prompts()), QStringList{QStringLiteral("b.png")});
    EXPECT_EQ(fileStates(out), (std::vector<std::string>{"new", "new", "new"}));
}

// ------------------------------------------------------------------- one file name (bug 66)

TEST_F(DecalExportTest, TwoDecalsOfOneFileNameGoToTwoFiles)
{
    // OpenRocket bug 66: Java writes both to <directory>/stripe.png (and asks to overwrite the
    // file it has just written); QtRocket numbers the second.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    static_cast<void>(addDecal(*document, "decals/stripe.png", "small.png"));
    static_cast<void>(addDecal(*document, "/datafiles/textures/stripe.png", "tall.png"));
    ExportWindow                exporting(*document);
    const std::filesystem::path out = exporting.resolve("out");
    exporting.prompts().answerExportDecals(QStringList{
        QStringLiteral("decals/stripe.png"), QStringLiteral("/datafiles/textures/stripe.png")});
    exporting.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {out}, .directory = out});
    exporting.exportDecals();
    EXPECT_EQ(promptKinds(exporting.prompts()),
              (std::vector<std::string_view>{"EXPORT_DECALS", "OPEN_FILES"}));
    EXPECT_EQ(bytesOfFile(out / "stripe.png"), fixtureBytes("small.png"));
    EXPECT_EQ(bytesOfFile(out / "stripe (1).png"), fixtureBytes("tall.png"));
}

TEST_F(DecalExportTest, TargetFileNamesNumberTheNamesTakenBefore)
{
    // Compared ignoring case; a decal's own name is kept when it is unique, so a numbered one
    // takes the next free number.
    EXPECT_EQ(
        DecalExport::targetFileNames(
            {QStringLiteral("a.png"), QStringLiteral("b.png"), QStringLiteral("A.PNG"),
             QStringLiteral("a.png"), QStringLiteral("a (1).png"), QStringLiteral("noext"),
             QStringLiteral("noext"), QStringLiteral(".png"), QStringLiteral(".png")}),
        (QStringList{QStringLiteral("a.png"), QStringLiteral("b.png"), QStringLiteral("A (2).PNG"),
                     QStringLiteral("a (3).png"), QStringLiteral("a (1).png"),
                     QStringLiteral("noext"), QStringLiteral("noext (1)"), QStringLiteral(".png"),
                     QStringLiteral(".png (1)")}));
    EXPECT_EQ(DecalExport::targetFileNames({}), QStringList{});
    EXPECT_EQ(
        DecalExport::targetFileNames({QStringLiteral("x.tar.gz"), QStringLiteral("x.tar.gz")}),
        (QStringList{QStringLiteral("x.tar.gz"), QStringLiteral("x.tar (1).gz")}));
}

// -------------------------------------------------------------------- the window goes meanwhile

/// Prompts that close the window of @p close's choosing during the next decals question, then
/// answer it as the script says.
class ClosingDuringSelection final : public Gui::Test::ForwardingUserPrompts
{
public:
    ClosingDuringSelection(UserPrompts& delegate, std::function<void()> close)
      : ForwardingUserPrompts(delegate), m_close(std::move(close))
    {
    }

    [[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* parent, const ExportDecalsRequest& request) override
    {
        if (m_close)
        {
            std::exchange(m_close, {})();
        }
        return delegate().askExportDecals(parent, request);
    }

private:
    std::function<void()> m_close;
};

TEST_F(DecalExportTest, AWindowClosedDuringTheSelectionAsksNoMore)
{
    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    ExportWindow                   exporting(example.document());
    ClosingDuringSelection prompts(exporting.prompts(), [&exporting] { exporting.closeWindow(); });
    const GuiServices      services = exporting.services().services().withPrompts(prompts);
    exporting.prompts().answerExportDecals(QStringList{QStringLiteral("decals/BodyStripe.png")});
    DecalExport::exportDecals(*exporting.window(), services);
    EXPECT_EQ(exporting.window(), nullptr);
    EXPECT_EQ(promptKinds(exporting.prompts()), std::vector<std::string_view>{"EXPORT_DECALS"});
}

TEST_F(DecalExportTest, AWindowClosedByTheWindowManagerDuringTheSelectionAsksNoMore)
{
    // Closed while the decals are asked for, but not yet deleted (hidden: MainWindow::isClosed()):
    // nothing more is asked or written either (a review's finding).
    Gui::Test::TestGuiServices services;
    WindowManager manager(services.services(), WindowManager::LastWindowBehaviour::EXIT);
    MainWindow&   window = manager.newDesign();
    showDecalOn(window.document().getRocket().getChild(0),
                *addDecal(window.document(), "decals/small.png", "small.png"));
    window.document().setSaved(true);
    ClosingDuringSelection prompts(services.prompts(),
                                   [&manager, &window] { EXPECT_TRUE(manager.close(window)); });
    services.prompts().answerExportDecals(QStringList{QStringLiteral("decals/small.png")});
    DecalExport::exportDecals(window, services.services().withPrompts(prompts));
    EXPECT_TRUE(window.isClosed());
    EXPECT_EQ(promptKinds(services.prompts()), std::vector<std::string_view>{"EXPORT_DECALS"});
}

// --------------------------------------------------------------------------- the WindowManager

TEST_F(DecalExportTest, TheWindowManagersWindowsHaveIt)
{
    // WindowManager::open(): DecalExport::install().
    Gui::Test::TestGuiServices services;
    WindowManager     manager(services.services(), WindowManager::LastWindowBehaviour::EXIT);
    const MainWindow& window = manager.newDesign();
    QAction&          item   = *window.menus().exportDecalAction();
    EXPECT_FALSE(item.isEnabled());
    showDecalOn(window.document().getRocket().getChild(0),
                *addDecal(window.document(), "decals/small.png", "small.png"));
    EXPECT_TRUE(item.isEnabled());
    services.prompts().answerExportDecals(std::nullopt);
    item.trigger();
    QCoreApplication::processEvents();
    EXPECT_EQ(promptKinds(services.prompts()), std::vector<std::string_view>{"EXPORT_DECALS"});
}

// ------------------------------------------------------------------------- the design-tab pins

/// @p text without its mnemonic marks.
[[nodiscard]] std::string plainMenuText(const QString& text)
{
    QString plain = text;
    plain.remove(QChar(u'&'));
    return QtStrings::toUtf8(plain);
}

/// The top-level items of @p window's File menu: "---" for a separator, else the text and
/// " [icon]" for an icon.
[[nodiscard]] Lines fileMenuLines(const MainWindow& window)
{
    Lines lines;
    for (const QAction* action : window.menus().fileMenu()->actions())
    {
        lines.push_back(action->isSeparator() ? std::string("---")
                                              : plainMenuText(action->text()) +
                                                    (action->icon().isNull() ? "" : " [icon]"));
    }
    return lines;
}

/// Whether @p entry is an item QtRocket leaves out of the File menu: Import (Milestone 8),
/// Export as (Milestone 8) and Print design info (Milestone 8).
[[nodiscard]] bool isLeftOut(const QtRocket::Test::SwingEntryPin& entry)
{
    const std::string_view key = entry.key();
    return key == "main.menu.file.import" || key == "main.menu.file.exportAs" ||
           key == "main.menu.file.print";
}

/// The top-level items of the pins' File menu of the surface @p surfaceId, as fileMenuLines()
/// prints QtRocket's, without the items of later milestones; @p decalItemEnabled is set to
/// whether its Save decal images... is enabled.
[[nodiscard]] Lines pinnedFileMenuLines(std::string_view surfaceId, bool& decalItemEnabled)
{
    const Result<QtRocket::Test::DesignTabPins>& pins = QtRocket::Test::designTabPins();
    if (!pins.has_value())
    {
        ADD_FAILURE() << pins.error().message;
        return {};
    }
    const QtRocket::Test::DesignTabSurfacePin* surface = pins->find(surfaceId);
    const std::string                menuId = std::string(surfaceId) + "/menu:main.menu.file";
    const std::optional<std::size_t> menu =
        surface != nullptr ? surface->indexOf(menuId) : std::nullopt;
    if (!menu.has_value())
    {
        ADD_FAILURE() << "no File menu in " << surfaceId;
        return {};
    }
    Lines lines;
    for (const QtRocket::Test::SwingEntryPin& entry : surface->entries)
    {
        if (entry.parent != menu || isLeftOut(entry))
        {
            continue;
        }
        if (entry.key() == "main.menu.file.exportDecal")
        {
            decalItemEnabled = entry.enabled;
        }
        lines.push_back(entry.kind == QtRocket::Test::SwingEntryKind::SEPARATOR
                            ? std::string("---")
                            : entry.text.value_or("") + (entry.icon ? " [icon]" : ""));
    }
    return lines;
}

TEST_F(DecalExportGolden, TheFileMenuIsOpenRocketsButForTheLaterMilestones)
{
    // DesignTabInventoryProbe's menu bar of a new design and of "A simple model rocket" (a real
    // BasicFrame): the File menu's items and separators in their order, with their texts and
    // icons, Save decal images... disabled without decals and enabled with them, as QtRocket's;
    // Import, Export as and Print design info (Milestone 8) left out.
    const std::unique_ptr<OpenRocketDocument> document =
        OpenRocketDocumentFactory::createNewRocket();
    const ExportWindow newDesign(*document);
    bool               pinnedEnabled = true;
    EXPECT_EQ(fileMenuLines(*newDesign.window()),
              pinnedFileMenuLines("new/stage/menubar", pinnedEnabled));
    EXPECT_EQ(newDesign.item().isEnabled(), pinnedEnabled);

    const Gui::Test::ExampleDesign example(Gui::Test::ExampleDesign::kSimpleModelRocket);
    const ExportWindow             decals(example.document());
    EXPECT_EQ(fileMenuLines(*decals.window()),
              pinnedFileMenuLines("decals/stage/menubar", pinnedEnabled));
    EXPECT_EQ(decals.item().isEnabled(), pinnedEnabled);
    EXPECT_TRUE(pinnedEnabled);
}

}  // namespace

}  // namespace QtRocket::Gui
