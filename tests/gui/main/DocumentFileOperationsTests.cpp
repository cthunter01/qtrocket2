#include "QtRocket/gui/main/DocumentFileOperations.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QByteArray>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QGuiApplication>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QWidget>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ImageReadback.h"
#include "QtRocket/document/Attachment.h"
#include "QtRocket/document/DecalImage.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/OpenRocketDocumentFactory.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/document/events/DocumentChangeEvent.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/figure/DesignViewType.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/motor/Manufacturer.h"
#include "QtRocket/motor/ThrustCurveMotor.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/preferences/PreferenceKeys.h"
#include "QtRocket/rocket/Appearance.h"
#include "QtRocket/rocket/Decal.h"
#include "QtRocket/rocket/FlightConfigurationId.h"
#include "QtRocket/rocket/MotorMount.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Signal.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "document/TestAttachments.h"
#include "motor/TestMotorDatabase.h"

// The file operations over a window manager of test services, with the questions answered by
// ScriptedUserPrompts; the facts of OpenRocket that the Java probe FileOperationsProbe pinned
// (probes/m2r3-P3/java/facts.txt) are pinned here.

namespace QtRocket::Gui
{

namespace
{

using LastWindowBehaviour = WindowManager::LastWindowBehaviour;
using PromptKind          = Gui::Test::ScriptedUserPrompts::Kind;
using Prompt              = Gui::Test::ScriptedUserPrompts::Prompt;
using SaveChangesAnswer   = UserPrompts::SaveChangesAnswer;
using Paths               = std::vector<std::filesystem::path>;

/// A design file with a component the loader does not know: one warning.
constexpr std::string_view kWarnedDesign = R"(<?xml version='1.0' encoding='utf-8'?>
<openrocket version="1.9" creator="QtRocket test">
  <rocket>
    <name>Warned</name>
    <subcomponents>
      <stage>
        <name>Sustainer</name>
        <subcomponents>
          <unknowncomponent/>
        </subcomponents>
      </stage>
    </subcomponents>
  </rocket>
</openrocket>
)";

/// The name and the directory Save as proposes.
struct Proposal
{
    QString               fileName;
    std::filesystem::path directory;

    [[nodiscard]] bool operator==(const Proposal& other) const = default;
};

/// The window manager and its file operations over test services and a directory of the test.
class DocumentFileOperationsTest : public Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        // The "Save Design Info" dialog is asked about in a test of its own.
        m_services.preferences().setShowSaveRocketInfo(false);
    }

    void TearDown() override
    {
        // The operations, then the windows (and those still to be deleted), before the fixture
        // looks for windows.
        m_operations.reset();
        m_manager.reset();
        deleteLaterNow();
        GuiTest::TearDown();
    }

    /// The manager, made the first time with @p behaviour, with its file operations.
    [[nodiscard]] WindowManager& manager(LastWindowBehaviour behaviour = LastWindowBehaviour::EXIT)
    {
        if (m_manager == nullptr)
        {
            m_manager = std::make_unique<WindowManager>(m_services.services(), behaviour);
            m_operations =
                std::make_unique<DocumentFileOperations>(*m_manager, m_services.services());
        }
        return *m_manager;
    }

    [[nodiscard]] DocumentFileOperations& operations()
    {
        static_cast<void>(manager());
        return *m_operations;
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() { return m_services.prompts(); }
    [[nodiscard]] InMemoryPreferences&            preferences() { return m_services.preferences(); }
    [[nodiscard]] ThrustCurveMotorSetDatabase&    motors() { return m_services.motors(); }
    [[nodiscard]] const GuiServices&              services() const { return m_services.services(); }
    [[nodiscard]] const QtRocket::Test::TempDir&  directory() const { return m_directory; }

    /// The questions and messages so far.
    [[nodiscard]] const std::vector<Prompt>& asked() const
    {
        return m_services.prompts().prompts();
    }

    /// Writes a design whose rocket is named @p rocketName to @p name in the directory.
    [[nodiscard]] std::filesystem::path writeDesign(const std::filesystem::path& name,
                                                    std::string_view             rocketName)
    {
        const std::filesystem::path         file     = m_directory.resolve(name);
        std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
        document->getRocket().setName(rocketName);
        GeneralRocketSaver saver(m_services.preferences());
        EXPECT_TRUE(saver.save(file, *document).has_value());
        return file;
    }

    /// The design @p file holds, loaded with the services.
    [[nodiscard]] std::unique_ptr<OpenRocketDocument> reload(const std::filesystem::path& file)
    {
        const GeneralRocketLoader loader(m_services.services().loadingContext());
        Result<LoadedDocument>    loaded = loader.load(file);
        EXPECT_TRUE(loaded.has_value()) << (loaded ? std::string() : loaded.error().toString());
        return loaded ? std::move(loaded->document) : nullptr;
    }

    /// The name of the rocket @p file holds.
    [[nodiscard]] std::string savedRocketName(const std::filesystem::path& file)
    {
        const std::unique_ptr<OpenRocketDocument> document = reload(file);
        return document == nullptr ? std::string() : document->getRocket().getName();
    }

    /// A copy of the example design @p name (data/examples) in the directory.
    [[nodiscard]] std::filesystem::path copyExample(std::string_view name) const
    {
        const std::filesystem::path file = pathFromUtf8(name);
        return m_directory.copy(QtRocket::Test::dataDir() / "examples" / file, file);
    }

    /// A copy of OpenRocket's RockSim test file @p name (tests/data/rkt) in the directory.
    [[nodiscard]] std::filesystem::path copyRockSimDesign(std::string_view name) const
    {
        const std::filesystem::path file = pathFromUtf8(name);
        return m_directory.copy(QtRocket::Test::testDataDir() / "rkt" / file, file);
    }

    /// The name and the directory Save as proposes for a design whose file is @p file, asked for
    /// a window of its own and cancelled.
    [[nodiscard]] Proposal proposalFor(const std::filesystem::path& file)
    {
        std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
        document->setFile(file);
        MainWindow& window = manager().addDocument(std::move(document));
        prompts().answerSaveFile(std::nullopt);
        EXPECT_FALSE(operations().saveAs(window));
        const UserPrompts::SaveFileRequest& request = prompts().saveFileRequests().back();
        return {.fileName = request.fileName, .directory = request.directory};
    }

    /// Deletes what was given to deleteLater().
    static void deleteLaterNow()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    /// Opens the copy of the example @p example, which holds OpenRocket's preview.png (G4), and
    /// saves it as another file without its simulated data: the save holds a fresh preview of
    /// QtRocket's in place of the one the file had, which the load did not read.
    void expectAFreshPreviewOf(std::string_view example);

private:
    QtRocket::Test::TempDir                 m_directory;
    Gui::Test::TestGuiServices              m_services;
    std::unique_ptr<WindowManager>          m_manager;
    std::unique_ptr<DocumentFileOperations> m_operations;
};

/// Records the files a signal tells.
struct RecordFiles
{
    QStringList* files;

    void operator()(const QString& file) const { files->append(file); }
};

/// Counts the documentSaving() events of a document.
struct CountSavings
{
    int* count;

    void operator()(const DocumentChangeEvent& /*event*/) const { ++*count; }
};

/// FileHelper.forceExtension(@p file, "ork"), which the design files get (util/FileNames: its
/// own tests are FileNamesTests').
[[nodiscard]] std::filesystem::path forceOrk(const std::filesystem::path& file)
{
    return FileNames::forceExtension(file, QStringLiteral("ork"));
}

/// Whether @p components holds a component.
struct NotEmpty
{
    const std::vector<RocketComponent*>* components;

    [[nodiscard]] bool operator()() const { return !components->empty(); }
};

// ------------------------------------------------------------------ the texts and rules

TEST_F(DocumentFileOperationsTest, TheFiltersAreTheDesignsAndAllFiles)
{
    // FileHelper.OPENROCKET_DESIGN_FILTER ("OpenRocket designs (*.ork)", which takes .ork.gz
    // too) and Swing's accept-all filter "All Files", which JFileChooser lists first (the JDK
    // probe of BasicFrame.openAction()'s calls: All Files, All rocket designs, OpenRocket
    // designs), each text with every pattern its filter takes; the filter of all designs is
    // without RASAero's *.CDX1, which QtRocket does not read.
    EXPECT_EQ(DocumentFileOperations::openRocketDesignFilter(),
              QStringLiteral("OpenRocket designs (*.ork *.ork.gz)"));
    EXPECT_EQ(DocumentFileOperations::allFilesFilter(), QStringLiteral("All Files (*)"));
    EXPECT_EQ(DocumentFileOperations::openFilters(),
              (QStringList{QStringLiteral("All Files (*)"),
                           QStringLiteral("All rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)"),
                           QStringLiteral("OpenRocket designs (*.ork *.ork.gz)")}));
    // BasicFrame.importRockSimAction(): the same chooser with FileHelper.ROCKSIM_DESIGN_FILTER
    // ("RockSim designs (*.rkt)", which takes .rkt.gz too) in the place of OpenRocket's designs.
    EXPECT_EQ(DocumentFileOperations::rockSimImportFilters(),
              (QStringList{QStringLiteral("All Files (*)"),
                           QStringLiteral("All rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)"),
                           QStringLiteral("RockSim designs (*.rkt *.rkt.gz)")}));
}

// ------------------------------------------------------------------ open

TEST_F(DocumentFileOperationsTest, OpensADesignFileInAWindowOfItsOwn)
{
    const std::filesystem::path file = writeDesign("rocket.ork", "Mars");
    QStringList                 opened;
    QObject::connect(&operations(), &DocumentFileOperations::designFileOpened, &operations(),
                     RecordFiles{.files = &opened});

    const MainWindow* const window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(window->document().getFile(), std::optional(std::filesystem::absolute(file)));
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(window->document().getRocket().getName(), "Mars");
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]Mars (rocket.ork)"));
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_FALSE(manager().isReplaceable(*window));
    EXPECT_TRUE(asked().empty());
    EXPECT_EQ(opened, QStringList{QtStrings::fromPath(std::filesystem::absolute(file))});
    // The wait cursor of the load is gone.
    EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
}

TEST_F(DocumentFileOperationsTest, AFileThatCannotBeReadIsNotFound)
{
    // BasicFrame.open(): FileNotFoundException, for a missing file and for a directory (the
    // Java probe's FIS lines).
    static_cast<void>(directory().write("sub/inside.txt", "x"));
    EXPECT_EQ(operations().open(directory().resolve("missing.ork"), nullptr), nullptr);
    EXPECT_EQ(operations().open(directory().resolve("sub"), nullptr), nullptr);
    EXPECT_EQ(manager().windowCount(), 0U);
    ASSERT_EQ(asked().size(), 2U);
    EXPECT_EQ(asked().at(0).kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked().at(0).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(asked().at(0).texts, (QStringList{QStringLiteral("ERROR"),
                                                QStringLiteral("File not found: missing.ork")}));
    EXPECT_EQ(asked().at(1).texts,
              (QStringList{QStringLiteral("ERROR"), QStringLiteral("File not found: sub")}));
}

TEST_F(DocumentFileOperationsTest, AFileThatIsNoDesignCannotBeOpened)
{
    const std::filesystem::path file =
        directory().write("broken.ork", "this is not a design file at all");
    EXPECT_EQ(operations().open(file, nullptr), nullptr);
    EXPECT_EQ(manager().windowCount(), 0U);
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(asked().front().kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked().front().title, QStringLiteral("Error opening file"));
    EXPECT_EQ(asked().front().texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral(
                               "Unable to open file 'broken.ork': Unsupported or corrupt file.")}));
    EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
}

/// Records how many questions and messages there were when a window opened.
struct PromptsWhenOpened
{
    const Gui::Test::ScriptedUserPrompts* prompts;
    std::size_t*                          count;

    void operator()() const { *count = prompts->prompts().size(); }
};

TEST_F(DocumentFileOperationsTest, TheWarningsOfALoadAreShownBeforeTheWindowOpens)
{
    const std::filesystem::path file       = directory().write("warned.ork", kWarnedDesign);
    std::size_t                 whenOpened = 0;
    QObject::connect(&manager(), &WindowManager::windowOpened, &manager(),
                     PromptsWhenOpened{.prompts = &prompts(), .count = &whenOpened});
    const MainWindow* const window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(window->document().getRocket().getName(), "Warned");
    EXPECT_TRUE(window->document().isSaved());
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(whenOpened, 1U);
    const Prompt& warnings = asked().front();
    EXPECT_EQ(warnings.kind, PromptKind::WARNINGS);
    // The texts of the Java probe: OPEN-TITLE, OPEN-TXT1, OPEN-TXT2.
    EXPECT_EQ(warnings.title, QStringLiteral("Warnings while opening file"));
    EXPECT_EQ(
        warnings.texts,
        (QStringList{
            QStringLiteral("The following problems were encountered while opening warned.ork."),
            QStringLiteral("Some design features may not have been loaded correctly."),
            QStringLiteral("Unknown element unknowncomponent, ignoring.")}));
}

TEST_F(DocumentFileOperationsTest, AnOpenedFileHasThePlatformsSeparators)
{
    // Java's File has the platform's separators whatever it was named with: a file named with
    // '/' (as Qt's file dialogs name it on Windows) is the same document file and recent file as
    // the one the command line names with '\' (on Linux and macOS both are '/' anyway).
    const std::filesystem::path file = writeDesign("rocket.ork", "Mars");
    const QString native = QtStrings::fromPath(std::filesystem::path(file).make_preferred());
    const std::filesystem::path generic =
        QtStrings::toPath(QDir::fromNativeSeparators(QtStrings::fromPath(file)));
    QStringList opened;
    QObject::connect(&operations(), &DocumentFileOperations::designFileOpened, &operations(),
                     RecordFiles{.files = &opened});
    const MainWindow* const window = operations().open(generic, nullptr);
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(QtStrings::fromPath(window->document().getFile().value_or(std::filesystem::path())),
              native);
    EXPECT_EQ(opened, QStringList{native});
    // A file whose extension is forced, too.
    const std::filesystem::path bare = QtStrings::toPath(
        QDir::fromNativeSeparators(QtStrings::fromPath(directory().resolve("x"))));
    std::filesystem::path forced = directory().resolve("x.ork");
    EXPECT_EQ(QtStrings::fromPath(forceOrk(bare)), QtStrings::fromPath(forced.make_preferred()));
}

TEST_F(DocumentFileOperationsTest, TheSameFileOpenedTwiceActivatesItsWindow)
{
    // Decision U4 (OpenRocket opens a second window on the same file).
    const std::filesystem::path file = writeDesign("rocket.ork", "Mars");
    QStringList                 opened;
    QObject::connect(&operations(), &DocumentFileOperations::designFileOpened, &operations(),
                     RecordFiles{.files = &opened});
    const MainWindow* const first = operations().open(file, nullptr);
    ASSERT_NE(first, nullptr);
    // The window is raised: the offscreen platform cannot, and says so.
    const Gui::Test::ExpectedQtMessage raised(QStringLiteral("does not support raise\\(\\)"));
    EXPECT_EQ(operations().open(file, nullptr), first);
    // By another path too.
    static_cast<void>(directory().write("sub/other.txt", "x"));
    EXPECT_EQ(operations().open(directory().resolve("sub") / ".." / "rocket.ork", nullptr), first);
    EXPECT_EQ(raised.count(), 2);
    EXPECT_EQ(operations().findWindowOfFile(file), first);
    EXPECT_EQ(manager().windowCount(), 1U);
    EXPECT_TRUE(asked().empty());
    EXPECT_EQ(opened.size(), 3);
    EXPECT_EQ(operations().findWindowOfFile(directory().resolve("other.ork")), nullptr);
}

TEST_F(DocumentFileOperationsTest, OpenAsksForTheFilesInTheDefaultDirectory)
{
    const std::filesystem::path first  = writeDesign("first.ork", "First");
    const std::filesystem::path second = writeDesign("second.ork", "Second");
    const std::filesystem::path chosen = directory().resolve("chosen");
    preferences().setDefaultDirectory(directory().path());

    // BasicFrame.openAction(): JFileChooser with the filters, several files, the default
    // directory, which the chooser's directory then becomes.
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {first, second}, .directory = chosen});
    operations().openAction(nullptr);
    EXPECT_EQ(manager().windowCount(), 2U);
    ASSERT_EQ(prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = prompts().openFileRequests().front();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters, DocumentFileOperations::openFilters());
    // "SELECTED OpenRocket designs (*.ork)".
    EXPECT_EQ(request.selectedNameFilter, DocumentFileOperations::openRocketDesignFilter());
    EXPECT_EQ(request.directory, directory().path());
    EXPECT_TRUE(request.multipleFiles);
    EXPECT_TRUE(request.description.isEmpty());
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(chosen));

    // Cancelled: nothing opens, and the directory stays.
    prompts().answerOpenFiles(std::nullopt);
    operations().openAction(nullptr);
    EXPECT_EQ(manager().windowCount(), 2U);
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(chosen));
}

TEST_F(DocumentFileOperationsTest, AFileOpenedFromANewDesignTakesItsPlace)
{
    // BasicFrame.closeIfReplaceable().
    const std::filesystem::path file      = writeDesign("rocket.ork", "Mars");
    MainWindow&                 newDesign = manager().newDesign();
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = directory().path()});
    operations().openAction(&newDesign);
    deleteLaterNow();
    ASSERT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(manager().windows().front()->document().getRocket().getName(), "Mars");
}

TEST_F(DocumentFileOperationsTest, ImportRockSimAsksWithItsFiltersAndOpensTheDesigns)
{
    // BasicFrame.importRockSimAction(): openAction(parent, ROCKSIM_DESIGN_FILTER), the chooser of
    // File > Open with the RockSim designs chosen: several files, the default directory, which
    // the chooser's directory then becomes. A RockSim design opens as any design file does, with
    // its file and the file type ROCKSIM (RockSimLoader), and is told as an opened file.
    const std::filesystem::path rkt    = copyRockSimDesign("PodTest.rkt");
    const std::filesystem::path ork    = writeDesign("rocket.ork", "Mars");
    const std::filesystem::path chosen = directory().resolve("chosen");
    preferences().setDefaultDirectory(directory().path());
    QStringList opened;
    QObject::connect(&operations(), &DocumentFileOperations::designFileOpened, &operations(),
                     RecordFiles{.files = &opened});

    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {rkt, ork}, .directory = chosen});
    operations().importRockSimAction(nullptr);
    ASSERT_EQ(prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = prompts().openFileRequests().front();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters, DocumentFileOperations::rockSimImportFilters());
    EXPECT_EQ(request.selectedNameFilter, QStringLiteral("RockSim designs (*.rkt *.rkt.gz)"));
    EXPECT_EQ(request.directory, directory().path());
    EXPECT_TRUE(request.multipleFiles);
    EXPECT_TRUE(request.description.isEmpty());
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(chosen));

    // Both files open, whatever the chosen filter: what a file holds decides how it is read.
    ASSERT_EQ(manager().windowCount(), 2U);
    const MainWindow* const   first    = manager().windows().front();
    const MainWindow* const   second   = manager().windows().back();
    const OpenRocketDocument& imported = first->document();
    EXPECT_EQ(imported.getRocket().getName(), "Pod Test");
    EXPECT_EQ(imported.getFile(), std::optional(FileNames::absoluteFile(rkt)));
    EXPECT_TRUE(imported.isSaved());
    EXPECT_EQ(imported.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM);
    const OpenRocketDocument& design = second->document();
    EXPECT_EQ(design.getRocket().getName(), "Mars");
    EXPECT_EQ(design.getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
    EXPECT_EQ(opened, (QStringList{QtStrings::fromPath(FileNames::absoluteFile(rkt)),
                                   QtStrings::fromPath(FileNames::absoluteFile(ork))}));
}

TEST_F(DocumentFileOperationsTest, ACancelledImportOpensNothing)
{
    preferences().setDefaultDirectory(directory().path());
    prompts().answerOpenFiles(std::nullopt);
    operations().importRockSimAction(nullptr);
    EXPECT_EQ(manager().windowCount(), 0U);
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(asked().front().kind, PromptKind::OPEN_FILES);
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(directory().path()));
}

TEST_F(DocumentFileOperationsTest, OpenFilesOpensEachAndTellsWhetherAnyOpened)
{
    // SwingStartup.handleCommandLine().
    const std::filesystem::path file = writeDesign("rocket.ork", "Mars");
    EXPECT_FALSE(operations().openFiles({}, nullptr));
    EXPECT_FALSE(operations().openFiles({directory().resolve("missing.ork")}, nullptr));
    EXPECT_TRUE(operations().openFiles({directory().resolve("gone.ork"), file}, nullptr));
    EXPECT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(asked().size(), 2U);
}

// ------------------------------------------------------------------ save and save as

TEST_F(DocumentFileOperationsTest, SaveWritesTheDesignToItsFile)
{
    const std::filesystem::path file   = writeDesign("rocket.ork", "Mars");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    int                                                        savings = 0;
    const Signal<const DocumentChangeEvent&>::ScopedConnection counting(
        window->document().documentSaving().connect(CountSavings{.count = &savings}));
    window->document().getRocket().setName("Venus");
    EXPECT_FALSE(window->document().isSaved());

    EXPECT_TRUE(operations().save(*window));
    EXPECT_EQ(savings, 1);
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]Venus (rocket.ork)"));
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_EQ(savedRocketName(file), "Venus");
    EXPECT_TRUE(asked().empty());
    // The preview of the design view right after the document (E6); the options hold it no
    // more after the save (GeneralRocketSaver clears it, as Java's), and the type of the file.
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(file), "");
    EXPECT_FALSE(window->document().getDefaultStorageOptions().getPreviewImage().has_value());
    EXPECT_EQ(window->document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
    EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
}

TEST_F(DocumentFileOperationsTest, SaveOfADesignWithoutAFileIsSaveAs)
{
    MainWindow&                                                window  = manager().newDesign();
    int                                                        savings = 0;
    const Signal<const DocumentChangeEvent&>::ScopedConnection counting(
        window.document().documentSaving().connect(CountSavings{.count = &savings}));
    QStringList savedAs;
    QObject::connect(&operations(), &DocumentFileOperations::designFileSavedAs, &operations(),
                     RecordFiles{.files = &savedAs});
    const std::filesystem::path chosenDirectory = directory().resolve("chosen");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("new"),
                                                         .directory = chosenDirectory,
                                                         .saveSimulationData = std::nullopt});

    EXPECT_TRUE(operations().save(window));
    EXPECT_EQ(savings, 1);
    const std::filesystem::path file = directory().resolve("new.ork");
    EXPECT_EQ(window.document().getFile(), std::optional(file));
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_EQ(window.windowTitle(), QStringLiteral("[*]Rocket (new.ork)"));
    EXPECT_EQ(savedRocketName(file), "Rocket");
    EXPECT_EQ(savedAs, QStringList{QtStrings::fromPath(file)});
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(chosenDirectory));
    // StorageOptionChooser.storeOptions() marks the options set, whatever they are.
    EXPECT_TRUE(window.document().getDefaultStorageOptions().isExplicitlySet());

    // DesignFileSaveAsFileChooser: the title, the OpenRocket designs only, no default directory
    // and no file yet, no simulated data to store.
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Save as OpenRocket ork file"));
    EXPECT_EQ(request.nameFilters,
              QStringList{QStringLiteral("OpenRocket designs (*.ork *.ork.gz)")});
    EXPECT_TRUE(request.directory.empty());
    EXPECT_TRUE(request.fileName.isEmpty());
    EXPECT_EQ(request.saveSimulationData, std::nullopt);
    // SaveFileChooser.approveSelection(): names with illegal characters refused.
    EXPECT_TRUE(request.refuseIllegalNames);
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(asked().front().kind, PromptKind::SAVE_FILE);
}

TEST_F(DocumentFileOperationsTest, SaveAsProposesTheDesignsFileWithTheExtensionForced)
{
    // forceExtension(document.getFileNoExtension(), "ork") (the Java probe's PROPOSED lines), for
    // files of the default directory, where SaveFileChooser.setSelectedFile() takes them.
    const std::filesystem::path defaultDirectory = directory().resolve("default");
    preferences().setDefaultDirectory(defaultDirectory);
    const Proposal gzip = proposalFor(defaultDirectory / "x.ork.gz");
    EXPECT_EQ(gzip.fileName, QStringLiteral("x.ork.gz.ork"));
    EXPECT_EQ(gzip.directory, defaultDirectory);
    EXPECT_EQ(proposalFor(defaultDirectory / "x.ORK").fileName, QStringLiteral("x.ORK"));
    EXPECT_EQ(proposalFor(defaultDirectory / "x.rkt").fileName, QStringLiteral("x.ork"));
    EXPECT_EQ(proposalFor(defaultDirectory / "x").fileName, QStringLiteral("x.ork"));
}

TEST_F(DocumentFileOperationsTest, SaveAsProposesOnlyAFileSaveFileChooserTakes)
{
    // SaveFileChooser.setSelectedFile(): the file's path relative to the chooser's directory
    // (getFilenameInput()) must be a legal name; JFileChooser.setSelectedFile() then takes the
    // chooser to the file's directory. The probe of DesignFileSaveAsFileChooser.build() with the
    // default directory <work>/default (selected file, directory):
    const std::filesystem::path defaultDirectory = directory().resolve("default");
    preferences().setDefaultDirectory(defaultDirectory);
    // default/x.ork: proposed, in default.
    const Proposal inDefault = proposalFor(defaultDirectory / "x.ork");
    EXPECT_EQ(inDefault.fileName, QStringLiteral("x.ork"));
    EXPECT_EQ(inDefault.directory, defaultDirectory);
    // other/y.ork, default/sub/z.ork, default/a:b.ork and other/w.rkt: nothing, in default.
    const Proposal nothing{.fileName = QString(), .directory = defaultDirectory};
    EXPECT_EQ(proposalFor(directory().resolve("other") / "y.ork"), nothing);
    EXPECT_EQ(proposalFor(defaultDirectory / "sub" / "z.ork"), nothing);
    EXPECT_EQ(proposalFor(defaultDirectory / "a:b.ork"), nothing);
    EXPECT_EQ(proposalFor(directory().resolve("other") / "w.rkt"), nothing);
    // defaultX/s.ork: "X" + "/s.ork" without its first separator is a legal name: proposed, in
    // defaultX.
    const Proposal sibling = proposalFor(directory().resolve("defaultX") / "s.ork");
    EXPECT_EQ(sibling.fileName, QStringLiteral("s.ork"));
    EXPECT_EQ(sibling.directory, directory().resolve("defaultX"));

    // Without a default directory, the chooser's directory is the user's home directory, which
    // the test's directory is not: nothing is proposed.
    preferences().setDefaultDirectory(std::nullopt);
    const Proposal noDefault = proposalFor(defaultDirectory / "x.ork");
    EXPECT_TRUE(noDefault.fileName.isEmpty());
    EXPECT_TRUE(noDefault.directory.empty());
}

TEST_F(DocumentFileOperationsTest, SaveAsAsksBeforeOverwritingAFile)
{
    const std::filesystem::path taken  = directory().write("taken.ork", "taken");
    MainWindow&                 window = manager().newDesign();
    window.document().getRocket().setName("Mars");

    // FileHelper.confirmWrite() after the extension is forced: No keeps the file.
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("taken"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    prompts().answerOverwrite(false);
    EXPECT_FALSE(operations().saveAs(window));
    EXPECT_EQ(readTextFile(taken).value_or(""), "taken");
    EXPECT_EQ(window.document().getFile(), std::nullopt);
    EXPECT_FALSE(window.document().isSaved());
    ASSERT_EQ(asked().size(), 2U);
    EXPECT_EQ(asked().at(1).kind, PromptKind::OVERWRITE);
    EXPECT_EQ(asked().at(1).texts, QStringList{QStringLiteral("taken.ork")});

    // Yes overwrites it.
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = taken, .directory = directory().path(), .saveSimulationData = std::nullopt});
    prompts().answerOverwrite(true);
    EXPECT_TRUE(operations().saveAs(window));
    EXPECT_EQ(savedRocketName(taken), "Mars");
    EXPECT_EQ(window.document().getFile(), std::optional(taken));
}

TEST_F(DocumentFileOperationsTest, SaveAsCancelledSavesNothing)
{
    MainWindow& window = manager().newDesign();
    window.document().getRocket().setName("Mars");
    prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(operations().saveAs(window));
    EXPECT_EQ(window.document().getFile(), std::nullopt);
    EXPECT_FALSE(window.document().isSaved());
    EXPECT_FALSE(window.document().getDefaultStorageOptions().isExplicitlySet());
    EXPECT_EQ(preferences().getDefaultDirectory(), std::nullopt);
}

/// The design information's edit: the designer.
struct SetDesigner
{
    void operator()(OpenRocketDocument& document) const
    {
        document.getRocket().setDesigner("Sampo");
    }
};

TEST_F(DocumentFileOperationsTest, SaveAsShowsTheDesignInformationFirstWithTheRocketSelected)
{
    // BasicFrame.showSaveRocketInfoDialog() when the preference asks for it.
    preferences().setShowSaveRocketInfo(true);
    MainWindow& window = manager().newDesign();
    prompts().answerDesignInformation(SetDesigner{});
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file = directory().resolve("info.ork"),
                                                         .directory          = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    EXPECT_TRUE(operations().saveAs(window));
    ASSERT_EQ(asked().size(), 2U);
    EXPECT_EQ(asked().at(0).kind, PromptKind::DESIGN_INFORMATION);
    EXPECT_EQ(asked().at(1).kind, PromptKind::SAVE_FILE);
    const DesignPanel* const panel = window.componentDesignPanel();
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(panel->selection().selectedComponent(), &window.document().getRocket());
    const std::unique_ptr<OpenRocketDocument> saved = reload(directory().resolve("info.ork"));
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(saved->getRocket().getDesigner(), "Sampo");
}

TEST_F(DocumentFileOperationsTest, AFailedSaveSaysSoAndSavesNothing)
{
    MainWindow& window = manager().newDesign();
    window.document().getRocket().setName("Mars");
    prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = directory().resolve("nowhere") / "x",
                                    .directory          = directory().path(),
                                    .saveSimulationData = std::nullopt});
    EXPECT_FALSE(operations().saveAs(window));
    EXPECT_EQ(window.document().getFile(), std::nullopt);
    EXPECT_FALSE(window.document().isSaved());
    ASSERT_EQ(asked().size(), 2U);
    const Prompt& message = asked().at(1);
    EXPECT_EQ(message.kind, PromptKind::MESSAGE);
    EXPECT_EQ(message.title, QStringLiteral("Saving failed"));
    ASSERT_EQ(message.texts.size(), 3);
    EXPECT_EQ(message.texts.at(0), QStringLiteral("ERROR"));
    EXPECT_EQ(message.texts.at(1), QStringLiteral("An I/O error occurred while saving:"));
    EXPECT_FALSE(message.texts.at(2).isEmpty());
    EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
}

/// The number of entries of the directory @p directory.
[[nodiscard]] std::ptrdiff_t entryCount(const std::filesystem::path& directory)
{
    return std::distance(std::filesystem::directory_iterator(directory),
                         std::filesystem::directory_iterator());
}

TEST_F(DocumentFileOperationsTest, AFailedSaveOfADesignWithAFileKeepsItsFile)
{
    // BasicFrame.saveAsOpenRocket(): an IOException leaves the document's file as it was and the
    // design not saved. Here a directory took the file's place, which the save cannot replace
    // (as root too, as the CI containers run); it stays as it was, and no temporary file is left.
    const std::filesystem::path file   = writeDesign("rocket.ork", "Mars");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    const std::optional<std::filesystem::path> opened = window->document().getFile();
    ASSERT_TRUE(std::filesystem::remove(file));
    static_cast<void>(directory().write("rocket.ork/kept.txt", "kept"));
    window->document().getRocket().setName("Venus");
    EXPECT_FALSE(operations().save(*window));
    EXPECT_EQ(window->document().getFile(), opened);
    EXPECT_FALSE(window->document().isSaved());
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(asked().front().kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked().front().title, QStringLiteral("Saving failed"));
    EXPECT_EQ(asked().front().texts.value(1),
              QStringLiteral("An I/O error occurred while saving:"));
    EXPECT_TRUE(std::filesystem::is_directory(file));
    EXPECT_EQ(readTextFile(file / "kept.txt").value_or(""), "kept");
    EXPECT_EQ(entryCount(directory().path()), 1);
    EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
}

TEST_F(DocumentFileOperationsTest, AFailedSaveOfARockSimDesignLeavesItARockSimDesign)
{
    // OpenRocket bug 225: Save as sets the file type to OPENROCKET before a save that can fail.
    // BasicFrame.java:2234 sets the type before the save, so after a failed save of a design opened
    // from a RockSim file the next Save took the design for an OpenRocket file and wrote
    // "PodTest.rkt.ork" beside the RockSim file, without a file question. Here the type changes
    // only once the file is written.
    const std::filesystem::path rkt    = copyRockSimDesign("PodTest.rkt");
    MainWindow* const           window = operations().open(rkt, nullptr);
    ASSERT_NE(window, nullptr);
    const OpenRocketDocument& document = window->document();
    const StorageOptions&     options  = document.getDefaultStorageOptions();
    ASSERT_EQ(options.getFileType(), StorageOptions::FileType::ROCKSIM);
    const std::optional<std::filesystem::path> opened  = document.getFile();
    const std::ptrdiff_t                       entries = entryCount(directory().path());

    // Save of a RockSim design asks for an OpenRocket file (BasicFrame.saveAction()); the save
    // into a directory that is not there fails.
    prompts().answerSaveFile(
        UserPrompts::SaveFileAnswer{.file               = directory().resolve("nowhere") / "x",
                                    .directory          = directory().path(),
                                    .saveSimulationData = std::nullopt});
    EXPECT_FALSE(operations().save(*window));
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(asked().back().kind, PromptKind::MESSAGE);
    EXPECT_EQ(asked().back().title, QStringLiteral("Saving failed"));
    EXPECT_EQ(options.getFileType(), StorageOptions::FileType::ROCKSIM);
    EXPECT_EQ(document.getFile(), opened);
    EXPECT_FALSE(options.getPreviewImage().has_value());

    // So the next Save asks for a file again, and nothing is written beside the RockSim file.
    prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(operations().save(*window));
    EXPECT_EQ(prompts().saveFileRequests().size(), 2U);
    EXPECT_EQ(asked().back().kind, PromptKind::SAVE_FILE);
    EXPECT_FALSE(std::filesystem::exists(directory().resolve("PodTest.rkt.ork")));
    EXPECT_EQ(entryCount(directory().path()), entries);
    EXPECT_EQ(options.getFileType(), StorageOptions::FileType::ROCKSIM);
}

TEST_F(DocumentFileOperationsTest, ASavedRockSimDesignIsAnOpenRocketDesign)
{
    // BasicFrame.saveAsOpenRocket(): the file type OPENROCKET, here once the file is written.
    // The next Save then writes that file without a question.
    const std::filesystem::path rkt    = copyRockSimDesign("PodTest.rkt");
    MainWindow* const           window = operations().open(rkt, nullptr);
    ASSERT_NE(window, nullptr);
    const StorageOptions& options = window->document().getDefaultStorageOptions();
    ASSERT_EQ(options.getFileType(), StorageOptions::FileType::ROCKSIM);

    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("saved"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    EXPECT_TRUE(operations().save(*window));
    const std::filesystem::path saved = directory().resolve("saved.ork");
    EXPECT_EQ(options.getFileType(), StorageOptions::FileType::OPENROCKET);
    EXPECT_EQ(window->document().getFile(), std::optional(saved));
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_FALSE(options.getPreviewImage().has_value());
    EXPECT_EQ(savedRocketName(saved), "Pod Test");

    window->document().getRocket().setName("Venus");
    EXPECT_TRUE(operations().save(*window));
    EXPECT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(savedRocketName(saved), "Venus");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(saved), "");
}

TEST_F(DocumentFileOperationsTest, TheSaversWarningsAreShownAfterTheSave)
{
    // Decision U4: GeneralRocketSaver's warnings, here the read-only file it replaced, with the
    // texts of BasicFrame's RASAero save (the Java probe: SAVE-TITLE, SAVE-TXT1, SAVE-TXT2).
    const std::filesystem::path file   = writeDesign("rocket.ork", "Mars");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    ASSERT_TRUE(QtRocket::Test::makeReadOnly(file));
    window->document().getRocket().setName("Venus");
    EXPECT_TRUE(operations().save(*window));
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(savedRocketName(file), "Venus");
    ASSERT_EQ(asked().size(), 1U);
    const Prompt& warnings = asked().front();
    EXPECT_EQ(warnings.kind, PromptKind::WARNINGS);
    EXPECT_EQ(warnings.title, QStringLiteral("Warnings while saving file"));
    EXPECT_EQ(warnings.texts,
              (QStringList{QStringLiteral("The following problems were encountered while saving "
                                          "'rocket.ork'."),
                           QStringLiteral("Some design features may not have exported correctly."),
                           QtStrings::fromUtf8(GeneralRocketSaver::fileWasReadOnly(
                               std::filesystem::absolute(file)))}));
}

// ------------------------------------------------------------------ the storage options

TEST_F(DocumentFileOperationsTest, SaveAsksForTheStorageOptionsOfSimulatedData)
{
    // A loaded example with stored flight data: options not set, all data saved (the Java
    // probe: STORAGE Tube fin rocket.ork saveSimulationData=true explicitlySet=false
    // hasData=true; without motors its simulation cannot run, and still has data).
    const std::filesystem::path file   = copyExample("Tube fin rocket.ork");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    const StorageOptions& options = window->document().getDefaultStorageOptions();
    EXPECT_FALSE(options.isExplicitlySet());
    EXPECT_TRUE(options.getSaveSimulationData());
    EXPECT_TRUE(DocumentFileOperations::hasSimulatedData(window->document()));
    const std::size_t                    loadMessages = asked().size();
    const Result<std::vector<std::byte>> before       = readFile(file);
    ASSERT_TRUE(before.has_value());

    // StorageOptionChooser.verifyStorageOptions(): Cancel cancels the save.
    prompts().answerStorageOptions(std::nullopt);
    EXPECT_FALSE(operations().save(*window));
    EXPECT_EQ(readFile(file).value_or(std::vector<std::byte>()), *before);
    ASSERT_EQ(asked().size(), loadMessages + 1);
    EXPECT_EQ(asked().back().kind, PromptKind::STORAGE_OPTIONS);
    EXPECT_EQ(asked().back().texts, QStringList{QStringLiteral("all simulated data")});

    // The summary only: the options are set, and the file holds no flight data.
    prompts().answerStorageOptions(false);
    EXPECT_TRUE(operations().save(*window));
    EXPECT_TRUE(options.isExplicitlySet());
    EXPECT_FALSE(options.getSaveSimulationData());
    const std::unique_ptr<OpenRocketDocument> saved = reload(file);
    ASSERT_NE(saved, nullptr);
    EXPECT_FALSE(DocumentFileOperations::hasSimulatedData(*saved));

    // Set explicitly: the next save asks nothing.
    const std::size_t asks = asked().size();
    EXPECT_TRUE(operations().save(*window));
    EXPECT_EQ(asked().size(), asks);
}

TEST_F(DocumentFileOperationsTest, SaveAsOffersTheStorageOptionOfSimulatedData)
{
    // The design's file in the default directory, where Save as proposes it.
    preferences().setDefaultDirectory(directory().path());
    const std::filesystem::path file   = copyExample("Tube fin rocket.ork");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file = directory().resolve("copy.ork"),
                                                         .directory          = directory().path(),
                                                         .saveSimulationData = false});
    EXPECT_TRUE(operations().saveAs(*window));
    ASSERT_FALSE(prompts().saveFileRequests().empty());
    EXPECT_EQ(prompts().saveFileRequests().back().saveSimulationData, std::optional<bool>(true));
    EXPECT_EQ(prompts().saveFileRequests().back().fileName, QStringLiteral("Tube fin rocket.ork"));
    const StorageOptions& options = window->document().getDefaultStorageOptions();
    EXPECT_TRUE(options.isExplicitlySet());
    EXPECT_FALSE(options.getSaveSimulationData());
    // No second question: the options are set.
    EXPECT_NE(asked().back().kind, PromptKind::STORAGE_OPTIONS);
}

// ------------------------------------------------------------------ the decal loop

/// A design with a nose cone whose decal image's source file is missing, saved as decal.ork.
struct MissingDecal
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();
    std::shared_ptr<DecalImage>         image;

    explicit MissingDecal(const std::filesystem::path& gone)
    {
        RocketComponent& stage = document->getRocket().getChild(0);
        auto&            nose  = stage.addChild(std::make_unique<NoseCone>());
        image                  = document->getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>("decals/logo.png", "attached"));
        image->setDecalFile(gone);
        nose.setAppearance(Appearance(Color(10, 20, 30), 0.5,
                                      Decal(Coordinate(0, 0), Coordinate(0, 0), Coordinate(1, 1),
                                            0.0, "decals/logo.png", Decal::EdgeMode::REPEAT)));
    }
};

/// The bytes of the entry @p name of the archive @p file, as text; nullopt when it has none.
[[nodiscard]] std::optional<std::string> entryText(const std::filesystem::path& file,
                                                   std::string_view             name)
{
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(file);
    if (!archive.has_value())
    {
        return std::nullopt;
    }
    const std::vector<std::byte>* const entry = archive->find(name);
    if (entry == nullptr)
    {
        return std::nullopt;
    }
    return bytesToString(*entry);
}

TEST_F(DocumentFileOperationsTest, AMissingDecalFileIsLookedForAndTheSaveTriedAgain)
{
    // BasicFrame.saveAsOpenRocket(): DecalNotFoundException -> DecalNotFoundDialog -> the chosen
    // file is the image's source, and the save is tried again.
    const std::filesystem::path gone  = directory().resolve("gone.png");
    const std::filesystem::path found = directory().write("pictures/found.png", "found");
    MissingDecal                design(gone);
    design.document->setFile(directory().resolve("decal.ork"));
    MainWindow& window = manager().addDocument(std::move(design.document));
    preferences().setDefaultDirectory(directory().path());
    prompts().answerDecalFile(
        UserPrompts::OpenFileAnswer{.files = {found}, .directory = found.parent_path()});

    EXPECT_TRUE(operations().save(window));
    EXPECT_TRUE(window.document().isSaved());
    ASSERT_EQ(asked().size(), 1U);
    EXPECT_EQ(asked().front().kind, PromptKind::DECAL_FILE);
    EXPECT_EQ(
        asked().front().texts,
        (QStringList{QtStrings::fromUtf8(QtRocket::decalNotFound(
                                             QtRocket::pathToUtf8(std::filesystem::absolute(gone)))
                                             .error()
                                             .message),
                     QtStrings::fromPath(directory().path())}));
    EXPECT_EQ(design.image->getDecalFile(), std::optional(found));
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(found.parent_path()));
    EXPECT_EQ(entryText(directory().resolve("decal.ork"), "decals/logo.png"),
              std::optional<std::string>("found"));
}

TEST_F(DocumentFileOperationsTest, AMissingDecalFileNotLookedForIsLeftOutOfTheSave)
{
    // DecalNotFoundDialog answered No (or its chooser cancelled): decal.setIgnored(true), and the
    // save is tried again without the image, which is not ignored afterwards.
    MissingDecal design(directory().resolve("gone.png"));
    design.document->setFile(directory().resolve("decal.ork"));
    MainWindow& window = manager().addDocument(std::move(design.document));
    prompts().answerDecalFile(std::nullopt);

    EXPECT_TRUE(operations().save(window));
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_EQ(entryText(directory().resolve("decal.ork"), "decals/logo.png"), std::nullopt);
    EXPECT_TRUE(entryText(directory().resolve("decal.ork"), "rocket.ork").has_value());
    EXPECT_FALSE(design.image->isIgnored());
    EXPECT_EQ(preferences().getDefaultDirectory(), std::nullopt);
}

/// Prompts that note the file type of a design at each question for a missing decal file, and
/// pass every question on to the test's prompts.
class TypeAtDecalQuestion final : public Gui::Test::ForwardingUserPrompts
{
public:
    using ForwardingUserPrompts::ForwardingUserPrompts;

    /// The design whose file type is noted.
    void watch(const OpenRocketDocument& document) noexcept { m_document = &document; }

    /// The design's file type at each decal question so far.
    [[nodiscard]] const std::vector<StorageOptions::FileType>& types() const noexcept
    {
        return m_types;
    }

    [[nodiscard]] std::optional<OpenFileAnswer> askDecalFile(
        QWidget* parent, const QString& message, const std::filesystem::path& directory) override
    {
        if (m_document != nullptr)
        {
            m_types.push_back(m_document->getDefaultStorageOptions().getFileType());
        }
        return ForwardingUserPrompts::askDecalFile(parent, message, directory);
    }

private:
    const OpenRocketDocument*             m_document{nullptr};
    std::vector<StorageOptions::FileType> m_types;
};

TEST_F(DocumentFileOperationsTest, AMissingDecalIsAskedForWhileTheDesignKeepsItsFileType)
{
    // OpenRocket bug 225: Save as sets the file type to OPENROCKET before a save that can fail. The
    // save that meets a missing decal file has written nothing yet: at the DecalNotFoundDialog's
    // question the design is still the RockSim design it was (a window closed there leaves it so),
    // and it is an OpenRocket design once the save, tried again without the image, has written the
    // file.
    MissingDecal design(directory().resolve("gone.png"));
    design.document->setFile(directory().resolve("decal.rkt"));
    design.document->getDefaultStorageOptions().setFileType(StorageOptions::FileType::ROCKSIM);
    TypeAtDecalQuestion    noting(prompts());
    const GuiServices      noted = Gui::Test::withPrompts(services(), noting);
    WindowManager          windows(noted);
    DocumentFileOperations fileOperations(windows, noted);
    MainWindow&            window = windows.addDocument(std::move(design.document));
    noting.watch(window.document());
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("decal"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    prompts().answerDecalFile(std::nullopt);

    EXPECT_TRUE(fileOperations.save(window));
    ASSERT_EQ(noting.types().size(), 1U);
    EXPECT_EQ(noting.types().front(), StorageOptions::FileType::ROCKSIM);
    EXPECT_EQ(window.document().getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
    EXPECT_TRUE(window.document().isSaved());
    const std::filesystem::path saved = directory().resolve("decal.ork");
    EXPECT_EQ(window.document().getFile(), std::optional(saved));
    EXPECT_EQ(entryText(saved, "decals/logo.png"), std::nullopt);
    EXPECT_TRUE(entryText(saved, "rocket.ork").has_value());
    // The retried save holds the preview of the first try.
    EXPECT_TRUE(entryText(saved, "preview.png").has_value());
    EXPECT_FALSE(design.image->isIgnored());
}

// ------------------------------------------------------------------ the preview

/// The names of the entries of the archive @p file, in their order; none (and a failure) when it
/// cannot be read as one.
[[nodiscard]] std::vector<std::string> savedEntryNames(const std::filesystem::path& file)
{
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(file);
    if (!archive.has_value())
    {
        ADD_FAILURE() << archive.error().toString();
        return {};
    }
    return Gui::Test::archiveEntryNames(*archive);
}

/// A new design whose nose cone shows a decal image named @p name, of the bytes "decal": a name
/// only an archive another program wrote can give an image (QtRocket names its own decals
/// "decals/...").
struct NamedDecal
{
    std::unique_ptr<OpenRocketDocument> document = OpenRocketDocumentFactory::createNewRocket();

    explicit NamedDecal(const std::string& name)
    {
        RocketComponent& stage = document->getRocket().getChild(0);
        auto&            nose  = stage.addChild(std::make_unique<NoseCone>());
        static_cast<void>(document->getDecalImage(
            std::make_shared<QtRocket::Test::MemoryAttachment>(name, "decal")));
        nose.setAppearance(Appearance(Color(10, 20, 30), 0.5,
                                      Decal(Coordinate(0, 0), Coordinate(0, 0), Coordinate(1, 1),
                                            0.0, name, Decal::EdgeMode::REPEAT)));
    }
};

/// The size of the preview @p png, after checking that it is a PNG image.
[[nodiscard]] QSize previewPngSize(const std::optional<std::vector<std::byte>>& png)
{
    if (!png.has_value())
    {
        ADD_FAILURE() << "no preview";
        return {};
    }
    const Gui::Test::ImageReadback readback = Gui::Test::readImageBytes(*png);
    EXPECT_TRUE(readback.valid) << readback.error.toStdString();
    EXPECT_EQ(readback.format, QByteArray("png"));
    return readback.size;
}

TEST_F(DocumentFileOperationsTest, EverySaveHoldsThePreviewOfTheDesignView)
{
    // BasicFrame.saveAsOpenRocket(): generatePreviewImage(), the 2D figure of the window's design
    // view, the entry preview.png right after rocket.ork (plan 12.6 E6), a PNG of 1000 x 600..800,
    // in the save of Save as and in that of Save. The options hold it no more after a save
    // (GeneralRocketSaver clears it), and a load does not read it back.
    MainWindow& window = manager().newDesign();
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("new"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    ASSERT_TRUE(operations().saveAs(window));
    const std::filesystem::path file = directory().resolve("new.ork");
    EXPECT_EQ(savedEntryNames(file), (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(file), "");
    EXPECT_FALSE(window.document().getDefaultStorageOptions().getPreviewImage().has_value());

    window.document().getRocket().setName("Venus");
    ASSERT_TRUE(operations().save(window));
    EXPECT_EQ(savedRocketName(file), "Venus");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(file), "");
    const std::unique_ptr<OpenRocketDocument> loaded = reload(file);
    ASSERT_NE(loaded, nullptr);
    EXPECT_FALSE(loaded->getDefaultStorageOptions().getPreviewImage().has_value());
}

TEST_F(DocumentFileOperationsTest, ThePreviewIsOfTheViewThePreferenceNames)
{
    // generatePreviewImage(): FilePreviewViewType (no page of the preferences sets it), the side
    // view when unset or unknown; a 3D view gives none while the window shows the 2D figure
    // (create3DPreviewFigure(): only while that 3D view shows, ASaveMadeInThreeDHoldsThePreview-
    // OfThatView), and the save then holds the document alone, as BasicFrame's without a preview.
    MainWindow& window = manager().newDesign();
    EXPECT_EQ(previewPngSize(DocumentFileOperations::previewImage(window)).width(), 1000);
    for (const char* const name : {"BackView", "TopView", "nonsense"})
    {
        preferences().putString(PreferenceKeys::kFilePreviewViewType, name);
        EXPECT_EQ(previewPngSize(DocumentFileOperations::previewImage(window)).width(), 1000)
            << name;
    }
    preferences().putString(PreferenceKeys::kFilePreviewViewType, "Figure3D");
    EXPECT_FALSE(DocumentFileOperations::previewImage(window).has_value());
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("flat"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    ASSERT_TRUE(operations().saveAs(window));
    EXPECT_EQ(savedEntryNames(directory().resolve("flat.ork")),
              std::vector<std::string>{"rocket.ork"});
}

TEST_F(DocumentFileOperationsTest, ASaveMadeInThreeDHoldsThePreviewOfThatView)
{
    // generatePreviewImage() while the window shows the 3D view FilePreviewViewType names
    // (create3DPreviewFigure(), Milestone 6 run 4): the 3D view's frame with its overlay, scaled
    // for the preview, right after rocket.ork. Another 3D view shown: none, and the save holds the
    // design alone.
    MainWindow&        window = manager().newDesign();
    RocketPanel* const panel  = window.componentRocketPanel();
    ASSERT_NE(panel, nullptr);
    preferences().putString(PreferenceKeys::kFilePreviewViewType, "Unfinished");
    panel->setDesignViewType(DesignViewType::UNFINISHED);
    QCoreApplication::processEvents();
    ASSERT_TRUE(panel->is3D());
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("solid"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    ASSERT_TRUE(operations().saveAs(window));
    const std::filesystem::path solid = directory().resolve("solid.ork");
    EXPECT_EQ(savedEntryNames(solid), (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(solid), "");

    panel->setDesignViewType(DesignViewType::FINISHED);
    QCoreApplication::processEvents();
    EXPECT_FALSE(DocumentFileOperations::previewImage(window).has_value());
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("other"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    ASSERT_TRUE(operations().saveAs(window));
    EXPECT_EQ(savedEntryNames(directory().resolve("other.ork")),
              std::vector<std::string>{"rocket.ork"});
}

TEST_F(DocumentFileOperationsTest, AWindowWithoutADesignViewSavesNoPreview)
{
    // generatePreviewImage(): "if (rocketpanel == null) return null".
    MainWindow& window = manager().newDesign();
    window.setRocketPanel(makeChild<QWidget>(&window));
    deleteLaterNow();
    ASSERT_EQ(window.componentRocketPanel(), nullptr);
    EXPECT_FALSE(DocumentFileOperations::previewImage(window).has_value());
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("bare"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    ASSERT_TRUE(operations().saveAs(window));
    EXPECT_EQ(savedEntryNames(directory().resolve("bare.ork")),
              std::vector<std::string>{"rocket.ork"});
}

TEST_F(DocumentFileOperationsTest, ADecalNamedLikeThePreviewGivesNoPreview)
{
    // OpenRocket bug 94: a decal image saved as preview.png made OpenRocket's archive hold two
    // entries of that name, and its save failed ("duplicate entry: preview.png"). QtRocket saves
    // such a design without a preview: the entry is the decal's.
    NamedDecal design("preview.png");
    design.document->setFile(directory().resolve("decal.ork"));
    MainWindow& window = manager().addDocument(std::move(design.document));
    EXPECT_TRUE(DocumentFileOperations::isPreviewNameTaken(window.document()));
    EXPECT_FALSE(DocumentFileOperations::previewImage(window).has_value());

    EXPECT_TRUE(operations().save(window));
    EXPECT_TRUE(window.document().isSaved());
    EXPECT_TRUE(asked().empty());
    const std::filesystem::path file = directory().resolve("decal.ork");
    EXPECT_EQ(savedEntryNames(file), (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(entryText(file, "preview.png"), std::optional<std::string>("decal"));
}

TEST_F(DocumentFileOperationsTest, ADecalSavedUnderThePreviewsNameGivesNoPreview)
{
    // Bug 94 by the name the archive gives the image (OrkWriter::decalImageName()): a character a
    // design file cannot hold is dropped, so this one is saved as preview.png too (with the save's
    // warning of the new name).
    NamedDecal  design(std::string("preview.png\x01"));
    MainWindow& window = manager().addDocument(std::move(design.document));
    EXPECT_TRUE(DocumentFileOperations::isPreviewNameTaken(window.document()));
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("odd"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    EXPECT_TRUE(operations().saveAs(window));
    EXPECT_TRUE(window.document().isSaved());
    const std::filesystem::path file = directory().resolve("odd.ork");
    EXPECT_EQ(savedEntryNames(file), (std::vector<std::string>{"rocket.ork", "preview.png"}));
    EXPECT_EQ(entryText(file, "preview.png"), std::optional<std::string>("decal"));
}

TEST_F(DocumentFileOperationsTest, ADecalOfAnotherNameKeepsThePreview)
{
    // A decal whose name only ends like the preview's is no other entry's: the preview stays.
    NamedDecal  design("decals/preview.png");
    MainWindow& window = manager().addDocument(std::move(design.document));
    EXPECT_FALSE(DocumentFileOperations::isPreviewNameTaken(window.document()));
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = directory().resolve("kept"),
                                                         .directory = directory().path(),
                                                         .saveSimulationData = std::nullopt});
    EXPECT_TRUE(operations().saveAs(window));
    const std::filesystem::path file = directory().resolve("kept.ork");
    EXPECT_EQ(savedEntryNames(file),
              (std::vector<std::string>{"rocket.ork", "preview.png", "decals/preview.png"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(file), "");
    EXPECT_EQ(entryText(file, "decals/preview.png"), std::optional<std::string>("decal"));
}

void DocumentFileOperationsTest::expectAFreshPreviewOf(std::string_view example)
{
    const std::filesystem::path copy   = copyExample(example);
    MainWindow* const           window = operations().open(copy, nullptr);
    ASSERT_NE(window, nullptr) << example;
    const std::optional<std::string> loadedPreview = entryText(copy, "preview.png");
    EXPECT_TRUE(loadedPreview.has_value()) << example;
    // The loader does not read it back (StorageOptions).
    EXPECT_FALSE(window->document().getDefaultStorageOptions().getPreviewImage().has_value());
    const std::filesystem::path saved = directory().resolve(std::string(example) + " saved.ork");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = saved, .directory = directory().path(), .saveSimulationData = false});
    ASSERT_TRUE(operations().saveAs(*window)) << example;
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(saved), "") << example;
    // QtRocket's own, not the file's (the two encoders write other bytes, whatever the pixels).
    EXPECT_NE(entryText(saved, "preview.png"), loadedPreview) << example;
}

/// The motors of the example "A simple model rocket" (Estes A8, B4 and C6: every curve of their
/// sets in the bundled database, in its order) added to @p database, so that its load finds them
/// as the application's does and its save holds their thrust curves.
void addSimpleModelRocketMotors(ThrustCurveMotorSetDatabase& database)
{
    constexpr std::array<std::string_view, 3> kDesignations{"A8", "B4", "C6"};
    for (const std::shared_ptr<const ThrustCurveMotor>& motor : QtRocket::Test::bundledMotors())
    {
        if (motor->getManufacturer().getSimpleName() == "Estes" &&
            std::ranges::find(kDesignations, motor->getDesignation()) != kDesignations.end())
        {
            database.addMotor(motor);
        }
    }
}

TEST_F(DocumentFileOperationsTest, ASavedDesignHoldsThePreviewBeforeItsDecalsAndThrustCurves)
{
    // The probe design-view-image's SAVE and RELOAD (tools/openrocket-probes/design-view-image,
    // expected.txt): OpenRocket's save of the example "A simple model rocket" with a preview holds
    // rocket.ork, preview.png, its two decal images and the thrust curves of its three motors, in
    // that order (GeneralRocketSaver.saveAllPartsZipFile(); each entry deflated, as QtRocket's
    // ZipWriter deflates every entry), the options hold no preview after the save, and a load
    // reads no preview back but the two decal images.
    addSimpleModelRocketMotors(motors());
    MainWindow* const window = operations().open(copyExample("A simple model rocket.ork"), nullptr);
    ASSERT_NE(window, nullptr);
    const std::filesystem::path saved = directory().resolve("simple.ork");
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = saved, .directory = directory().path(), .saveSimulationData = false});
    ASSERT_TRUE(operations().saveAs(*window));
    EXPECT_EQ(savedEntryNames(saved),
              (std::vector<std::string>{"rocket.ork", "preview.png", "decals/BodyStripe.png",
                                        "decals/TailStripe.png",
                                        "thrustcurves/c049499ca03fd69115352e5d4be72de7.rse",
                                        "thrustcurves/be11a726b56813c4b1aea0574c8302b2.rse",
                                        "thrustcurves/2967cd7a160b396ef96f09695429d8e9.rse"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(saved), "");
    EXPECT_FALSE(window->document().getDefaultStorageOptions().getPreviewImage().has_value());
    const std::unique_ptr<OpenRocketDocument> loaded = reload(saved);
    ASSERT_NE(loaded, nullptr);
    EXPECT_FALSE(loaded->getDefaultStorageOptions().getPreviewImage().has_value());
    EXPECT_EQ(loaded->getDecalList().size(), 2U);
}

TEST_F(DocumentFileOperationsTest, TheExamplesWithAPreviewAreSavedWithAFreshOne)
{
    // Gap G4 of the M5 scouting (decision O-M5-24): the two examples whose archives hold a
    // preview.png of OpenRocket's.
    expectAFreshPreviewOf("Pods--powered with recovery deployment.ork");
    expectAFreshPreviewOf("Two stage high power rocket.ork");
}

// ------------------------------------------------------------------ closing and the menus

TEST_F(DocumentFileOperationsTest, ClosingAChangedDesignSavesItWhenAsked)
{
    // BasicFrame.closeAction(): Save in "Design not saved" is saveAction().
    const std::filesystem::path file   = writeDesign("rocket.ork", "Mars");
    MainWindow* const           window = operations().open(file, nullptr);
    ASSERT_NE(window, nullptr);
    window->document().getRocket().setName("Venus");
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    EXPECT_TRUE(manager().close(*window));
    EXPECT_EQ(manager().windowCount(), 0U);
    EXPECT_EQ(savedRocketName(file), "Venus");
}

TEST_F(DocumentFileOperationsTest, ClosingANewDesignWhoseSaveIsCancelledKeepsTheWindow)
{
    MainWindow& window = manager().newDesign();
    window.document().getRocket().setName("Venus");
    prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(manager().close(window));
    EXPECT_EQ(manager().windowCount(), 1U);
}

/// Records the components whose configuration dialog a window asks for.
struct RecordDialogRequests
{
    std::vector<RocketComponent*>* components;

    void operator()(RocketComponent* component) const { components->push_back(component); }
};

TEST_F(DocumentFileOperationsTest, TheFileMenuOpensSavesAndShowsTheProperties)
{
    MainWindow&      window = manager().newDesign();
    const MainMenus& menus  = window.menus();
    EXPECT_TRUE(menus.openAction()->isEnabled());
    EXPECT_TRUE(menus.saveAction()->isEnabled());
    EXPECT_TRUE(menus.saveAsAction()->isEnabled());
    EXPECT_TRUE(menus.propertiesAction()->isEnabled());

    prompts().answerOpenFiles(std::nullopt);
    menus.openAction()->trigger();
    prompts().answerSaveFile(std::nullopt);
    menus.saveAction()->trigger();
    prompts().answerSaveFile(std::nullopt);
    menus.saveAsAction()->trigger();
    ASSERT_EQ(asked().size(), 3U);
    EXPECT_EQ(asked().at(0).kind, PromptKind::OPEN_FILES);
    EXPECT_EQ(asked().at(1).kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(asked().at(2).kind, PromptKind::SAVE_FILE);

    // File > Properties: the rocket's configuration dialog (BasicFrame: showDialog(rocket)).
    std::vector<RocketComponent*> requested;
    QObject::connect(&window, &MainWindow::configDialogRequested, &window,
                     RecordDialogRequests{.components = &requested});
    menus.propertiesAction()->trigger();
    EXPECT_EQ(requested, std::vector<RocketComponent*>{&window.document().getRocket()});
}

TEST_F(DocumentFileOperationsTest, TheFileMenuImportsARockSimDesign)
{
    // File > Import > RockSim (.rkt) of a window, enabled as Open: a design imported from a new
    // design takes its place (BasicFrame.closeIfReplaceable()).
    const std::filesystem::path rkt    = copyRockSimDesign("PodTest.rkt");
    const MainWindow&           window = manager().newDesign();
    const MainMenus&            menus  = window.menus();
    EXPECT_TRUE(menus.importRockSimAction()->isEnabled());
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {rkt}, .directory = directory().path()});
    menus.importRockSimAction()->trigger();
    deleteLaterNow();
    ASSERT_EQ(prompts().openFileRequests().size(), 1U);
    EXPECT_EQ(prompts().openFileRequests().front().nameFilters,
              DocumentFileOperations::rockSimImportFilters());
    EXPECT_EQ(prompts().openFileRequests().front().selectedNameFilter,
              FileNames::rockSimDesignFilter());
    ASSERT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(manager().windows().front()->document().getRocket().getName(), "Pod Test");
}

TEST_F(DocumentFileOperationsTest, TheMenusOfNoWindowImportRockSimDesigns)
{
    // macOS without a window (DummyFrameMenuOSX: BasicFrame.addFileCreateAndOpenMenuItems()):
    // File > Import > RockSim (.rkt).
    const std::filesystem::path rkt    = copyRockSimDesign("PodTest.rkt");
    MainWindow&                 window = manager(LastWindowBehaviour::KEEP_RUNNING).newDesign();
    static_cast<void>(operations());
    EXPECT_TRUE(manager().close(window));
    deleteLaterNow();
    const MainMenus* const menus = manager().noWindowMenus();
    ASSERT_NE(menus, nullptr);
    EXPECT_TRUE(menus->importRockSimAction()->isEnabled());
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {rkt}, .directory = directory().path()});
    menus->importRockSimAction()->trigger();
    ASSERT_EQ(prompts().openFileRequests().size(), 1U);
    EXPECT_EQ(prompts().openFileRequests().front().selectedNameFilter,
              FileNames::rockSimDesignFilter());
    ASSERT_EQ(manager().windowCount(), 1U);
    const MainWindow* const   opened   = manager().windows().front();
    const OpenRocketDocument& imported = opened->document();
    EXPECT_EQ(imported.getRocket().getName(), "Pod Test");
    EXPECT_EQ(imported.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM);
}

TEST_F(DocumentFileOperationsTest, TheMenusOfNoWindowOpenFiles)
{
    // macOS without a window (DummyFrameMenuOSX): File > Open.
    const std::filesystem::path file   = writeDesign("rocket.ork", "Mars");
    MainWindow&                 window = manager(LastWindowBehaviour::KEEP_RUNNING).newDesign();
    static_cast<void>(operations());
    EXPECT_TRUE(manager().close(window));
    deleteLaterNow();
    const MainMenus* const menus = manager().noWindowMenus();
    ASSERT_NE(menus, nullptr);
    EXPECT_TRUE(menus->openAction()->isEnabled());
    prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {file}, .directory = directory().path()});
    menus->openAction()->trigger();
    ASSERT_EQ(manager().windowCount(), 1U);
    EXPECT_EQ(manager().windows().front()->document().getRocket().getName(), "Mars");
}

TEST_F(DocumentFileOperationsTest, AnExampleOpensWithoutAFileAndAsksForTheRocketsDialog)
{
    // BasicFrame.open(URL, parent): no file, saved, not a recent file, the rocket's dialog once
    // the window is shown.
    const std::filesystem::path file = copyExample("Tube fin rocket.ork");
    QStringList                 opened;
    QObject::connect(&operations(), &DocumentFileOperations::designFileOpened, &operations(),
                     RecordFiles{.files = &opened});
    const MainWindow* const window = operations().openExample(file, nullptr);
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(window->document().getFile(), std::nullopt);
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(
        window->windowTitle(),
        QStringLiteral("[*]") + QtStrings::fromUtf8(window->document().getRocket().getName()));
    EXPECT_TRUE(opened.isEmpty());
    std::vector<RocketComponent*> requested;
    QObject::connect(window, &MainWindow::configDialogRequested, window,
                     RecordDialogRequests{.components = &requested});
    EXPECT_TRUE(requested.empty());
    EXPECT_TRUE(QTest::qWaitFor(NotEmpty{.components = &requested}));
    EXPECT_EQ(requested, std::vector<RocketComponent*>{&window->document().getRocket()});
    // A missing example is not found.
    EXPECT_EQ(operations().openExample(directory().resolve("missing.ork"), nullptr), nullptr);
    EXPECT_EQ(asked().back().texts, (QStringList{QStringLiteral("ERROR"),
                                                 QStringLiteral("File not found: missing.ork")}));
}

// ------------------------------------------------------------------ a window that goes

/// Questions that close the window of a Save as while it asks for the file (another window's
/// event, a timer), then answer with a file; everything else is answered by cancelling.
class ClosingPrompts final : public UserPrompts
{
public:
    void closeOnSaveFile(WindowManager& manager, MainWindow& window, std::filesystem::path file)
    {
        m_manager = &manager;
        m_window  = &window;
        m_file    = std::move(file);
    }

    [[nodiscard]] InsertPositionAnswer askInsertPosition(
        QWidget* /*parent*/, InsertPositionQuestion /*question*/) override
    {
        return {};
    }
    [[nodiscard]] DiscardAnswer askDiscardChanges(QWidget* /*parent*/,
                                                  DiscardQuestion /*question*/) override
    {
        return {};
    }
    [[nodiscard]] SaveChangesAnswer askSaveChanges(QWidget* /*parent*/,
                                                   const QString& /*designName*/) override
    {
        return SaveChangesAnswer::DISCARD;
    }
    [[nodiscard]] bool askOverwrite(QWidget* /*parent*/, const QString& /*fileName*/) override
    {
        return true;
    }
    [[nodiscard]] std::optional<bool> askStorageOptions(QWidget* /*parent*/,
                                                        bool /*saveSimulationData*/) override
    {
        return true;
    }
    [[nodiscard]] bool askYesNo(QWidget* /*parent*/, const Question& /*question*/) override
    {
        return false;
    }
    [[nodiscard]] std::optional<OpenFileAnswer> askDecalFile(
        QWidget* /*parent*/, const QString& /*message*/,
        const std::filesystem::path& /*directory*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<OpenFileAnswer> askOpenFiles(
        QWidget* /*parent*/, const OpenFileRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(
        QWidget* /*parent*/, const SaveFileRequest& /*request*/) override
    {
        // The window is closed and destroyed while the question is open.
        EXPECT_TRUE(m_manager->close(*m_window));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return SaveFileAnswer{.file = m_file, .directory = {}, .saveSimulationData = std::nullopt};
    }
    void editDesignInformation(QWidget* /*parent*/, const GuiServices& /*services*/,
                               OpenRocketDocument& /*document*/) override
    {
    }
    [[nodiscard]] std::optional<IgnitionChoice> askIgnition(
        QWidget* /*parent*/, const IgnitionRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<DeploymentChoice> askDeployment(
        QWidget* /*parent*/, const DeploymentRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<SeparationChoice> askSeparation(
        QWidget* /*parent*/, const SeparationRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] RenameConfigurationAnswer askRenameConfiguration(
        QWidget* /*parent*/, const RenameConfigurationRequest& /*request*/) override
    {
        return {};
    }
    [[nodiscard]] std::optional<MotorChoice> chooseMotor(
        QWidget* /*parent*/, const GuiServices& /*services*/, const MotorMount& /*mount*/,
        const FlightConfigurationId& /*configurationId*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] PresetAnswer choosePreset(QWidget* /*parent*/, const GuiServices& /*services*/,
                                            const PresetRequest& /*request*/) override
    {
        return {};
    }
    [[nodiscard]] DeleteSimulationsAnswer askDeleteSimulations(QWidget* /*parent*/,
                                                               std::size_t /*count*/) override
    {
        return {};
    }
    [[nodiscard]] RunSimulationsAnswer runSimulations(
        QWidget* /*parent*/, const RunSimulationsRequest& /*request*/) override
    {
        return {};
    }
    [[nodiscard]] std::optional<WindCsvImportSettings> askWindCsvImportSettings(
        QWidget* /*parent*/, const WindCsvImportSettings& /*initial*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<QColor> askColor(QWidget* /*parent*/, const QColor& /*initial*/,
                                                 const QString& /*title*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<ScaleChoice> askScale(QWidget* /*parent*/,
                                                      const ScaleRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<CustomMaterialAnswer> askCustomMaterial(
        QWidget* /*parent*/, const CustomMaterialRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<EditDecalAnswer> askEditDecal(
        QWidget* /*parent*/, const EditDecalRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<TextureCreationSettings> askTextureCreation(
        QWidget* /*parent*/, const TextureCreationRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] std::optional<std::vector<std::shared_ptr<DecalImage>>> askExportDecals(
        QWidget* /*parent*/, const ExportDecalsRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] OverwriteChoice askOverwriteAll(QWidget* /*parent*/,
                                                  const QString& /*fileName*/) override
    {
        return OverwriteChoice::CANCEL;
    }
    [[nodiscard]] std::optional<CaptureDestination> askCaptureDestination(
        QWidget* /*parent*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] bool askOkCancel(QWidget* /*parent*/, const Question& /*question*/) override
    {
        return false;
    }
    [[nodiscard]] std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* /*parent*/, const SvgExportOptionsRequest& /*request*/) override
    {
        return std::nullopt;
    }
    [[nodiscard]] RockSimExportAnswer  askRockSimExport(QWidget* /*parent*/) override { return {}; }
    [[nodiscard]] MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* /*parent*/, const MonteCarloRunsRequest& /*request*/) override
    {
        return MonteCarloRunsChoice::CANCEL;
    }
    void showMessage(QWidget* /*parent*/, const Message& /*message*/) override { }
    void showWarnings(QWidget* /*parent*/, const WarningsMessage& /*message*/) override { }
    void showErrorsAndWarnings(QWidget* /*parent*/,
                               const ErrorsAndWarningsMessage& /*message*/) override
    {
    }
    void showDatabaseProblems(QWidget* /*parent*/,
                              std::span<const DatabaseProblem> /*problems*/) override
    {
    }
    [[nodiscard]] InternalErrorAnswer showInternalError(QWidget* /*parent*/,
                                                        const Guard::Failure& /*failure*/) override
    {
        return InternalErrorAnswer::CONTINUE;
    }

private:
    WindowManager*        m_manager{nullptr};
    MainWindow*           m_window{nullptr};
    std::filesystem::path m_file;
};

TEST_F(DocumentFileOperationsTest, ASaveWhoseWindowClosesDuringAQuestionStops)
{
    // The window and its document are gone when the question returns: the save stops (ASan
    // checks that nothing of them is used).
    ClosingPrompts         closing;
    const GuiServices      base = services();
    const GuiServices      closingServices(base.preferences(), base.materials(), base.motors(),
                                           base.presets(), base.loadingContext(), closing);
    WindowManager          windows(closingServices);
    DocumentFileOperations fileOperations(windows, closingServices);
    MainWindow&            window = windows.newDesign();
    window.document().getRocket().setName("Mars");
    const std::filesystem::path file = directory().resolve("closed.ork");
    closing.closeOnSaveFile(windows, window, file);
    EXPECT_FALSE(fileOperations.saveAs(window));
    EXPECT_EQ(windows.windowCount(), 0U);
    EXPECT_FALSE(std::filesystem::exists(file));
}

}  // namespace

}  // namespace QtRocket::Gui
