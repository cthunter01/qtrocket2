// The RockSim import as a user meets it (Milestone 8): a RockSim design (.rkt) opened through
// File > Import > RockSim or File > Open, what its window shows, and what Save and Close do with
// it, against OpenRocket's BasicFrame (swing gui/main/BasicFrame.java: openAction() at 1465-1498,
// importRockSimAction() at 1507-1510, open() at 1574-1670, saveAction() at 1699-1713,
// saveAsAction() at 2167-2185, saveAsOpenRocket() at 2216-2281), its OpenFileWorker (swing
// gui/util/OpenFileWorker.java:52-90) and the core's RockSimLoader (core
// file/rocksim/importt/RockSimLoader.java:55-64). OpenRocket has no JUnit test of these: each
// expectation names the Java line it follows.
//
// The windows are a WindowManager's, with a clipboard of its own, and its DocumentFileOperations
// over the test services; the questions are answered by ScriptedUserPrompts, and the RockSim
// designs are OpenRocket's test files (tests/data/rkt), copied into a directory of the test's.
// The import itself (what a RockSim file gives a design) is the core's (RockSimImportGolden), and
// the exit suite RockSimImportExitGolden (tests/gui/exit/rocksim_import_exit_tests.cpp) imports
// every file through the menu against OpenRocket's own import.

#include <cstddef>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ExpectedQtMessage.h"
#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GzipStream.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/file/openrocket/LoaderWarnings.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestGuiServices.h"
#include "TestPaths.h"
#include "TestTempDir.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenRockSim.h"
#include "widgets/DecalTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using RockSimImport = Gui::Test::GuiTest;

using FileType          = StorageOptions::FileType;
using PromptKind        = Gui::Test::ScriptedUserPrompts::Kind;
using Prompt            = Gui::Test::ScriptedUserPrompts::Prompt;
using SaveChangesAnswer = UserPrompts::SaveChangesAnswer;

/// The texts of QtRocket's filters, each with every pattern it takes (decision O10; Java:
/// FileHelper.java:36-78, "All rocket designs (*.ork; *.rkt, *.CDX1)", "OpenRocket designs
/// (*.ork)" and "RockSim designs (*.rkt)", which take the .gz names too).
[[nodiscard]] QString allFilesText()
{
    return QStringLiteral("All Files (*)");
}

[[nodiscard]] QString allDesignsText()
{
    return QStringLiteral("All rocket designs (*.ork *.ork.gz *.rkt *.rkt.gz)");
}

[[nodiscard]] QString openRocketDesignsText()
{
    return QStringLiteral("OpenRocket designs (*.ork *.ork.gz)");
}

[[nodiscard]] QString rockSimDesignsText()
{
    return QStringLiteral("RockSim designs (*.rkt *.rkt.gz)");
}

/// Records the files a signal of the file operations tells.
struct RecordFiles
{
    QStringList* files;

    void operator()(const QString& file) const { files->append(file); }
};

/// Records how many questions and messages there were when a window opened.
struct PromptsWhenOpened
{
    const Gui::Test::ScriptedUserPrompts* prompts;
    std::vector<std::size_t>*             counts;

    void operator()() const { counts->push_back(prompts->prompts().size()); }
};

/// The windows of a test: a WindowManager with a clipboard of its own and its file operations
/// over the test services, whose default directory is the directory of the test, where the
/// RockSim designs are copied to. "Save Design Info" is off, but for the test that asks about it.
class ImportWindows
{
public:
    ImportWindows()
      : m_manager(std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                  WindowManager::LastWindowBehaviour::EXIT)),
        m_operations(std::make_unique<DocumentFileOperations>(*m_manager, m_services.services()))
    {
        m_services.preferences().setShowSaveRocketInfo(false);
        m_services.preferences().setDefaultDirectory(m_directory.path());
        QObject::connect(m_operations.get(), &DocumentFileOperations::designFileOpened,
                         m_operations.get(), RecordFiles{.files = &m_opened});
        QObject::connect(m_operations.get(), &DocumentFileOperations::designFileSavedAs,
                         m_operations.get(), RecordFiles{.files = &m_savedAs});
    }

    /// The operations, then the windows (and those still to be deleted), before the fixture looks
    /// for windows left behind.
    ~ImportWindows()
    {
        m_operations.reset();
        m_manager.reset();
        deleteLaterNow();
    }
    ImportWindows(const ImportWindows&)            = delete;
    ImportWindows& operator=(const ImportWindows&) = delete;
    ImportWindows(ImportWindows&&)                 = delete;
    ImportWindows& operator=(ImportWindows&&)      = delete;

    [[nodiscard]] WindowManager&                  manager() const { return *m_manager; }
    [[nodiscard]] DocumentFileOperations&         operations() const { return *m_operations; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() { return m_services.prompts(); }
    [[nodiscard]] InMemoryPreferences&            preferences() { return m_services.preferences(); }
    [[nodiscard]] const GuiServices&              services() const { return m_services.services(); }
    [[nodiscard]] const std::filesystem::path&    directory() const { return m_directory.path(); }

    /// The questions and messages so far.
    [[nodiscard]] const std::vector<Prompt>& asked() const
    {
        return m_services.prompts().prompts();
    }
    /// The files told as opened (designFileOpened()) and as saved as (designFileSavedAs()) so
    /// far: what the application puts on top of its recent files (MRUDesignFile.addFile()).
    [[nodiscard]] const QStringList& opened() const { return m_opened; }
    [[nodiscard]] const QStringList& savedAs() const { return m_savedAs; }

    /// @p name in the directory of the test.
    [[nodiscard]] std::filesystem::path file(std::string_view name) const
    {
        return m_directory.resolve(pathFromUtf8(name));
    }

    /// A copy of OpenRocket's RockSim test file @p name (tests/data/rkt) in the directory, named
    /// @p as (the same name by default).
    [[nodiscard]] std::filesystem::path copyRockSimDesign(std::string_view name,
                                                          std::string_view as = {}) const
    {
        return m_directory.copy(QtRocket::Test::testDataDir() / "rkt" / pathFromUtf8(name),
                                pathFromUtf8(as.empty() ? name : as));
    }

    /// OpenRocket's RockSim test file @p name packed as a gzip stream, written to @p as in the
    /// directory; an empty path, with a test failure, when it cannot be.
    [[nodiscard]] std::filesystem::path gzipRockSimDesign(std::string_view name,
                                                          std::string_view as) const
    {
        const Result<std::vector<std::byte>> bytes =
            readFile(QtRocket::Test::testDataDir() / "rkt" / pathFromUtf8(name));
        const Result<std::vector<std::byte>> packed =
            bytes ? gzipDeflate(*bytes) : Result<std::vector<std::byte>>{};
        std::filesystem::path target = file(as);
        if (!bytes || !packed || !writeFile(target, *packed))
        {
            ADD_FAILURE() << name << " could not be packed";
            target.clear();
        }
        return target;
    }

    /// OpenRocket's RockSim test file @p name with the first @p from of its text replaced by
    /// @p to, written to @p as in the directory; an empty path, with a test failure, when the
    /// file has no such text.
    [[nodiscard]] std::filesystem::path changedRockSimDesign(std::string_view name,
                                                             std::string_view from,
                                                             std::string_view to,
                                                             std::string_view as) const
    {
        Result<std::string> text =
            readTextFile(QtRocket::Test::testDataDir() / "rkt" / pathFromUtf8(name));
        const std::size_t at = text ? text->find(from) : std::string::npos;
        if (at == std::string::npos)
        {
            ADD_FAILURE() << name << " has no " << from;
            return {};
        }
        text->replace(at, from.size(), to);
        return m_directory.write(pathFromUtf8(as), *text);
    }

    /// OpenRocket's RockSim test file @p name with the image of its first texture, which names
    /// none ("file=()"), named @p image, written to @p as in the directory
    /// (changedRockSimDesign()).
    [[nodiscard]] std::filesystem::path rockSimDesignWithTexture(std::string_view name,
                                                                 std::string_view image,
                                                                 std::string_view as) const
    {
        return changedRockSimDesign(name, "file=()", std::format("file=({})", image), as);
    }

    /// The design @p design, a file of this directory, and the image @p image of the decal
    /// fixtures packed into the zip archive @p as in the directory, the design first; an empty
    /// path, with a test failure, when it cannot be.
    [[nodiscard]] std::filesystem::path zipWithImage(const std::filesystem::path& design,
                                                     std::string_view             image,
                                                     std::string_view             as) const
    {
        const Result<std::vector<std::byte>> document = readFile(design);
        const Result<std::vector<std::byte>> pixels =
            readFile(QtRocket::Test::testDataDir() / "decals" / pathFromUtf8(image));
        std::filesystem::path target = file(as);
        if (!document || !pixels)
        {
            ADD_FAILURE() << "no design or no image for " << as;
            return {};
        }
        ZipWriter writer;
        writer.add(pathToUtf8(design.filename()), *document);
        writer.add(image, *pixels);
        const Result<std::vector<std::byte>> packed = writer.finish();
        if (!packed || !writeFile(target, *packed))
        {
            ADD_FAILURE() << as << " could not be packed";
            target.clear();
        }
        return target;
    }

    /// Opens @p file as from no window (the command line, a recent file); null when it did not
    /// open.
    [[nodiscard]] MainWindow* open(const std::filesystem::path& file) const
    {
        return m_operations->open(file, nullptr);
    }

    /// The answer of the next file question of an Open or an Import: @p files, the chooser left
    /// in the directory of the test.
    void chooseFiles(const std::vector<std::filesystem::path>& files)
    {
        prompts().answerOpenFiles(
            UserPrompts::OpenFileAnswer{.files = files, .directory = m_directory.path()});
    }

    /// The answer of the next file question of a Save as: @p name in the directory of the test.
    void chooseSaveFile(std::string_view name)
    {
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = file(name),
                                                             .directory = m_directory.path(),
                                                             .saveSimulationData = std::nullopt});
    }

    /// The name of the rocket of the design @p file holds, loaded with the services; empty, with
    /// a test failure, when it does not load.
    [[nodiscard]] std::string savedRocketName(const std::filesystem::path& file) const
    {
        const GeneralRocketLoader    loader(m_services.services().loadingContext());
        const Result<LoadedDocument> loaded = loader.load(file);
        EXPECT_TRUE(loaded.has_value()) << (loaded ? std::string() : loaded.error().toString());
        return loaded ? loaded->document->getRocket().getName() : std::string();
    }

    /// Deletes what was given to deleteLater() (the closed windows).
    static void deleteLaterNow()
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

private:
    QtRocket::Test::TempDir                 m_directory;
    Gui::Test::TestGuiServices              m_services;
    OpenRocketClipboard                     m_clipboard;
    QStringList                             m_opened;
    QStringList                             m_savedAs;
    std::unique_ptr<WindowManager>          m_manager;
    std::unique_ptr<DocumentFileOperations> m_operations;
};

/// The number of entries of the directory @p directory.
[[nodiscard]] std::ptrdiff_t entryCount(const std::filesystem::path& directory)
{
    return std::distance(std::filesystem::directory_iterator(directory),
                         std::filesystem::directory_iterator());
}

/// The text of the file @p path; empty when it cannot be read.
[[nodiscard]] std::string textOf(const std::filesystem::path& path)
{
    const Result<std::string> text = readTextFile(path);
    return text ? *text : std::string();
}

/// The file @p path as the file operations tell it and the windows' documents keep it.
[[nodiscard]] QString told(const std::filesystem::path& path)
{
    return QtStrings::fromPath(FileNames::absoluteFile(path));
}

/// The warnings OpenRocket's import of the RockSim design of the golden input @p input gave
/// (its load.json), in their order; none, with a test failure, when the golden data cannot be
/// read.
[[nodiscard]] QStringList goldenImportWarnings(std::string_view input)
{
    const Result<QtRocket::Test::GoldenInput> import = QtRocket::Test::goldenRockSimImport(input);
    const Result<QtRocket::Test::GoldenRockSimLoad> load =
        import ? QtRocket::Test::loadGoldenRockSimLoad(*import)
               : Result<QtRocket::Test::GoldenRockSimLoad>{};
    QStringList warnings;
    if (!import || !load)
    {
        ADD_FAILURE() << "no load.json of " << input;
        return warnings;
    }
    for (const std::string& warning : load->warnings)
    {
        warnings.append(QtStrings::fromUtf8(warning));
    }
    return warnings;
}

/// Whether @p window's design is the RockSim design opened from @p file, as OpenFileWorker and
/// RockSimLoader leave it: with that file, saved, of the type ROCKSIM, and without an undo
/// history.
void expectAnImportOf(const MainWindow& window, const std::filesystem::path& file)
{
    const OpenRocketDocument& document = window.document();
    // OpenFileWorker.java:76-77: setFile(file), setSaved(true).
    EXPECT_EQ(document.getFile(), std::optional(FileNames::absoluteFile(file)));
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(window.isWindowModified());
    // RockSimLoader.java:63-64: clearUndo(), setFileType(FileType.ROCKSIM).
    EXPECT_FALSE(document.isUndoAvailable());
    EXPECT_FALSE(document.isRedoAvailable());
    EXPECT_EQ(document.getDefaultStorageOptions().getFileType(), FileType::ROCKSIM);
}

// ------------------------------------------------------------------ the two ways in

TEST_F(RockSimImport, FileImportRockSimAsksForTheDesignsWithTheRockSimFilterChosen)
{
    // BasicFrame.importRockSimAction() (BasicFrame.java:1507-1510) is openAction(parent,
    // ROCKSIM_DESIGN_FILTER) (1465-1498): JFileChooser's accept-all filter, ALL_DESIGNS_FILTER
    // and the RockSim designs, which are chosen; files only, several at once (1474), starting in
    // the default directory (1475), which the chooser's directory then becomes (1482).
    ImportWindows               windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    const std::filesystem::path chosen = windows.file("chosen");
    const MainWindow&           start  = windows.manager().newDesign();
    ASSERT_TRUE(start.menus().importRockSimAction()->isEnabled());

    windows.prompts().answerOpenFiles(
        UserPrompts::OpenFileAnswer{.files = {rkt}, .directory = chosen});
    start.menus().importRockSimAction()->trigger();
    ImportWindows::deleteLaterNow();

    ASSERT_EQ(windows.prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = windows.prompts().openFileRequests().front();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters,
              (QStringList{allFilesText(), allDesignsText(), rockSimDesignsText()}));
    EXPECT_EQ(request.selectedNameFilter, rockSimDesignsText());
    EXPECT_EQ(request.directory, windows.directory());
    EXPECT_TRUE(request.multipleFiles);
    EXPECT_TRUE(request.description.isEmpty());
    EXPECT_EQ(windows.preferences().getDefaultDirectory(), std::optional(chosen));

    // The import takes the place of the New design it came from (BasicFrame.java:1666:
    // closeIfReplaceable()), as an opened design does.
    ASSERT_EQ(windows.manager().windowCount(), 1U);
    const MainWindow* const window = windows.manager().windows().front();
    EXPECT_FALSE(windows.manager().isReplaceable(*window));
    expectAnImportOf(*window, rkt);
    EXPECT_EQ(window->document().getRocket().getName(), "Airplane Look-A-Like Design");
    // The file question, and nothing else: this file imports without a warning.
    ASSERT_EQ(windows.asked().size(), 1U);
    EXPECT_EQ(windows.asked().front().kind, PromptKind::OPEN_FILES);
}

TEST_F(RockSimImport, FileOpenOpensARockSimDesignTheSameWay)
{
    // BasicFrame.openAction(parent) (BasicFrame.java:1503-1505) is the same chooser with
    // OpenRocket's designs chosen; a RockSim design found through "All rocket designs" or "All
    // Files" is read as what it is (GeneralRocketLoader looks at the file's first bytes, not at
    // the menu item), through the one open() of BasicFrame.java:1586-1593.
    ImportWindows               windows;
    const std::filesystem::path rkt   = windows.copyRockSimDesign("TubeFins1.rkt");
    const MainWindow&           start = windows.manager().newDesign();

    windows.chooseFiles({rkt});
    start.menus().openAction()->trigger();
    ImportWindows::deleteLaterNow();

    ASSERT_EQ(windows.prompts().openFileRequests().size(), 1U);
    const UserPrompts::OpenFileRequest& request = windows.prompts().openFileRequests().front();
    EXPECT_EQ(request.nameFilters,
              (QStringList{allFilesText(), allDesignsText(), openRocketDesignsText()}));
    EXPECT_EQ(request.selectedNameFilter, openRocketDesignsText());
    EXPECT_EQ(request.directory, windows.directory());
    EXPECT_TRUE(request.multipleFiles);

    ASSERT_EQ(windows.manager().windowCount(), 1U);
    const MainWindow* const window = windows.manager().windows().front();
    expectAnImportOf(*window, rkt);
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]Airplane Look-A-Like Design (TubeFins1.rkt)"));
    EXPECT_EQ(windows.opened(), QStringList{told(rkt)});
}

TEST_F(RockSimImport, TwoFilesChosenAtOnceOpenInTwoWindows)
{
    // BasicFrame.java:1487-1493: each selected file is opened in turn, from the same parent. The
    // New design the import came from is replaced by the first (closeIfReplaceable() finds it
    // closed at the second), and each file is told as opened, in the order chosen.
    ImportWindows               windows;
    const std::filesystem::path first  = windows.copyRockSimDesign("TubeFins1.rkt");
    const std::filesystem::path second = windows.copyRockSimDesign("rocksimTestRocket1.rkt");
    const MainWindow&           start  = windows.manager().newDesign();

    windows.chooseFiles({first, second});
    start.menus().importRockSimAction()->trigger();
    ImportWindows::deleteLaterNow();

    ASSERT_EQ(windows.manager().windowCount(), 2U);
    const std::vector<MainWindow*> opened = windows.manager().windows();
    expectAnImportOf(*opened.front(), first);
    expectAnImportOf(*opened.back(), second);
    EXPECT_EQ(opened.front()->document().getRocket().getName(), "Airplane Look-A-Like Design");
    EXPECT_EQ(opened.back()->document().getRocket().getName(), "FooBar Test");
    EXPECT_EQ(windows.opened(), (QStringList{told(first), told(second)}));
    EXPECT_EQ(windows.asked().size(), 1U);
}

// ------------------------------------------------------------------ what the window shows

TEST_F(RockSimImport, AnImportedDesignKeepsItsFileAndIsARockSimDesign)
{
    // OpenFileWorker.java:76-77 gives the document the file and marks it saved, after
    // RockSimLoader.java:62-64 took the file away, cleared the undo history and set the type
    // ROCKSIM; the window's title is that of any opened design, "<rocket> (<file>)"
    // (BasicFrame.setTitle()), and the file goes to the top of the recent files, a .rkt as an
    // .ork (BasicFrame.java:1589-1590: MRUDesignFile.addFile(file.getAbsolutePath())).
    const ImportWindows         windows;
    const std::filesystem::path rkt = windows.copyRockSimDesign("rocksimTestRocket1.rkt");

    const MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    expectAnImportOf(*window, rkt);
    EXPECT_EQ(window->document().getRocket().getName(), "FooBar Test");
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]FooBar Test (rocksimTestRocket1.rkt)"));
    EXPECT_EQ(window->document().getSimulationCount(), 0U);
    EXPECT_FALSE(windows.manager().isReplaceable(*window));
    EXPECT_EQ(windows.opened(), QStringList{told(rkt)});
    EXPECT_TRUE(windows.savedAs().isEmpty());
    EXPECT_TRUE(windows.asked().empty());
}

TEST_F(RockSimImport, TheImportsWarningsAreShownOnceBeforeTheWindowOpens)
{
    // BasicFrame.java:1649-1660: WarningDialog.showWarnings() with BasicFrame.WarningDialog.txt1
    // and the file's name, txt2 and the title, then (1663-1664) the frame. PodTest.rkt gives the
    // five warnings of OpenRocket's own import (its load.json), each text as OpenRocket's.
    ImportWindows               windows;
    const std::filesystem::path rkt = windows.copyRockSimDesign("PodTest.rkt");
    std::vector<std::size_t>    whenOpened;
    QObject::connect(&windows.manager(), &WindowManager::windowOpened, &windows.manager(),
                     PromptsWhenOpened{.prompts = &windows.prompts(), .counts = &whenOpened});

    const MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    expectAnImportOf(*window, rkt);
    ASSERT_EQ(windows.asked().size(), 1U);
    EXPECT_EQ(whenOpened, std::vector<std::size_t>{1U});
    const Prompt& shown = windows.asked().front();
    EXPECT_EQ(shown.kind, PromptKind::WARNINGS);
    EXPECT_EQ(shown.title, QStringLiteral("Warnings while opening file"));
    const QStringList warnings = goldenImportWarnings("rocksim-podtest");
    EXPECT_EQ(warnings.size(), 5);
    EXPECT_EQ(
        shown.texts,
        (QStringList{
             QStringLiteral("The following problems were encountered while opening PodTest.rkt."),
             QStringLiteral("Some design features may not have been loaded correctly.")} +
         warnings));
}

TEST_F(RockSimImport, AnImportWithoutWarningsShowsNone)
{
    // BasicFrame.java:1650: "if (!warnings.isEmpty())".
    const ImportWindows         windows;
    const std::filesystem::path rkt = windows.copyRockSimDesign("TubeFins1.rkt");
    EXPECT_TRUE(goldenImportWarnings("rocksim-tubefins1").isEmpty());
    ASSERT_NE(windows.open(rkt), nullptr);
    EXPECT_TRUE(windows.asked().empty());
}

TEST_F(RockSimImport, AFileThatIsNoDesignSaysWhyAndOpensNoWindow)
{
    // BasicFrame.java:1624-1631: a RocketLoadException shows "Unable to open file '<name>': "
    // and its message, titled "Error opening file", and open() returns null: no frame, and no
    // recent file (1588). A file whose first bytes are no design's is GeneralRocketLoader's
    // "Unsupported or corrupt file."; a RockSim document that is not well-formed is
    // RockSimLoader.java:59's "Malformed XML in input.".
    const ImportWindows         windows;
    const std::filesystem::path notes = windows.file("notes.rkt");
    ASSERT_TRUE(writeTextFile(notes, "these are notes, not a design"));
    const std::filesystem::path broken = windows.file("broken.rkt");
    ASSERT_TRUE(writeTextFile(broken, "<RockSimDocument><DesignInformation><RocketDesign>"));

    EXPECT_EQ(windows.open(notes), nullptr);
    EXPECT_EQ(windows.open(broken), nullptr);
    EXPECT_EQ(windows.manager().windowCount(), 0U);
    EXPECT_TRUE(windows.opened().isEmpty());
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(0).kind, PromptKind::MESSAGE);
    EXPECT_EQ(windows.asked().at(0).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(windows.asked().at(0).texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral(
                               "Unable to open file 'notes.rkt': Unsupported or corrupt file.")}));
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::MESSAGE);
    EXPECT_EQ(windows.asked().at(1).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(
        windows.asked().at(1).texts,
        (QStringList{QStringLiteral("ERROR"),
                     QStringLiteral("Unable to open file 'broken.rkt': Malformed XML in input.")}));
}

TEST_F(RockSimImport, ANumberThatCannotBeReadSaysSoAndOpensNoWindow)
{
    // PositionDependentHandler reads a part's <Xb> outside the try of the other numbers: a text
    // that is no number fails the load with the NumberFormatException's message, which
    // GeneralRocketLoader puts its words in front of ("Exception loading stream: "), and the user
    // is told as of any file that does not load (BasicFrame.java:1624-1631). A NaN is no number
    // here (decision L3 of the .ork loader): OpenRocket reads it and then fails with the internal
    // error "setAxialOffset is broken -- attempted to update as NaN" (OpenRocket bug 204).
    const ImportWindows         windows;
    const std::filesystem::path text = windows.changedRockSimDesign(
        "TubeFins1.rkt", "<Xb>60.325</Xb>", "<Xb>abc</Xb>", "text.rkt");
    const std::filesystem::path nan =
        windows.changedRockSimDesign("TubeFins1.rkt", "<Xb>60.325</Xb>", "<Xb>NaN</Xb>", "nan.rkt");
    ASSERT_FALSE(text.empty());
    ASSERT_FALSE(nan.empty());

    EXPECT_EQ(windows.open(text), nullptr);
    EXPECT_EQ(windows.open(nan), nullptr);
    EXPECT_EQ(windows.manager().windowCount(), 0U);
    EXPECT_TRUE(windows.opened().isEmpty());
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(0).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(windows.asked().at(0).texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("Unable to open file 'text.rkt': Exception loading "
                                          "stream: For input string: \"abc\"")}));
    EXPECT_EQ(windows.asked().at(1).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(windows.asked().at(1).texts,
              (QStringList{QStringLiteral("ERROR"),
                           QStringLiteral("Unable to open file 'nan.rkt': Exception loading "
                                          "stream: For input string: \"NaN\"")}));
}

TEST_F(RockSimImport, AMissingFileIsNotFoundAndOpensNoWindow)
{
    // BasicFrame.java:1617-1623: a FileNotFoundException shows "File not found: <name>", titled
    // "Error opening file", and no frame opens. Chosen through the menu, the New design the
    // import came from stays.
    ImportWindows     windows;
    const MainWindow& start = windows.manager().newDesign();

    windows.chooseFiles({windows.file("missing.rkt")});
    start.menus().importRockSimAction()->trigger();
    ImportWindows::deleteLaterNow();

    ASSERT_EQ(windows.manager().windowCount(), 1U);
    EXPECT_EQ(windows.manager().windows().front(), &start);
    EXPECT_TRUE(windows.opened().isEmpty());
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::MESSAGE);
    EXPECT_EQ(windows.asked().at(1).title, QStringLiteral("Error opening file"));
    EXPECT_EQ(
        windows.asked().at(1).texts,
        (QStringList{QStringLiteral("ERROR"), QStringLiteral("File not found: missing.rkt")}));
}

TEST_F(RockSimImport, AGzippedRockSimDesignOpensAsTheDesign)
{
    // GeneralRocketLoader reads a gzip stream as what it holds (GeneralRocketLoader.java,
    // loadStep1(): "Check for GZIP"), so "x.rkt.gz" is the RockSim design, with its own file and
    // name. Its Save as proposes the whole name with ".ork": OpenRocketDocument.
    // getFileNoExtension() takes off only what follows the last '.' when that is one of its
    // extensions, and "gz" is none.
    ImportWindows               windows;
    const std::filesystem::path packed = windows.gzipRockSimDesign("TubeFins1.rkt", "x.rkt.gz");
    ASSERT_FALSE(packed.empty());

    MainWindow* const window = windows.open(packed);
    ASSERT_NE(window, nullptr);
    expectAnImportOf(*window, packed);
    EXPECT_EQ(window->document().getRocket().getName(), "Airplane Look-A-Like Design");
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]Airplane Look-A-Like Design (x.rkt.gz)"));
    EXPECT_EQ(windows.opened(), QStringList{told(packed)});
    EXPECT_TRUE(windows.asked().empty());

    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().save(*window));
    ASSERT_EQ(windows.prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(windows.prompts().saveFileRequests().front().fileName,
              QStringLiteral("x.rkt.gz.ork"));
}

TEST_F(RockSimImport, ARockSimDesignAlreadyOpenActivatesItsWindow)
{
    // QtRocket's decision U4, as for an .ork (OpenRocket opens the file again, in a second
    // window): the window is shown and raised, and the file told as opened again, so that it
    // goes to the top of the recent files.
    ImportWindows               windows;
    const std::filesystem::path rkt   = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           first = windows.open(rkt);
    ASSERT_NE(first, nullptr);
    const MainWindow& other = windows.manager().newDesign();

    // The window is raised: the offscreen platform cannot, and says so.
    const Gui::Test::ExpectedQtMessage raised(QStringLiteral("does not support raise\\(\\)"));
    windows.chooseFiles({rkt});
    other.menus().importRockSimAction()->trigger();
    ImportWindows::deleteLaterNow();
    EXPECT_EQ(raised.count(), 1);
    // No second window of the file, and the New design is not replaced: nothing was opened.
    EXPECT_EQ(windows.manager().windowCount(), 2U);
    EXPECT_EQ(windows.operations().findWindowOfFile(rkt), first);
    EXPECT_EQ(windows.opened(), (QStringList{told(rkt), told(rkt)}));
    expectAnImportOf(*first, rkt);
}

// ------------------------------------------------------------------ Save, which is Save as

TEST_F(RockSimImport, SaveOfAnImportIsSaveAsAndMakesItAnOpenRocketDesign)
{
    // BasicFrame.saveAction() (BasicFrame.java:1699-1713): a design of the type ROCKSIM is saved
    // as (1703-1706), although it has a file. saveAsAction() (2167-2185) asks for the .ork file,
    // DesignFileSaveAsFileChooser proposing the design's file name with "ork"
    // (getFileNoExtension(), forceExtension()); saveAsOpenRocket() (2216-2260) writes it and
    // sets the type OPENROCKET, the file and the saved state, and renews the title; then the
    // file goes to the top of the recent files (2179-2180).
    ImportWindows               windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    const OpenRocketDocument& document = window->document();
    ASSERT_TRUE(window->menus().saveAction()->isEnabled());

    windows.chooseSaveFile("TubeFins1.ork");
    window->menus().saveAction()->trigger();

    // The file question alone: the design information is off, no file is overwritten, and a
    // RockSim import has no simulated data to ask the storage options about.
    ASSERT_EQ(windows.asked().size(), 1U);
    EXPECT_EQ(windows.asked().front().kind, PromptKind::SAVE_FILE);
    ASSERT_EQ(windows.prompts().saveFileRequests().size(), 1U);
    const UserPrompts::SaveFileRequest& request = windows.prompts().saveFileRequests().front();
    EXPECT_EQ(request.title, QStringLiteral("Save as OpenRocket ork file"));
    EXPECT_EQ(request.nameFilters, QStringList{openRocketDesignsText()});
    EXPECT_EQ(request.fileName, QStringLiteral("TubeFins1.ork"));
    EXPECT_EQ(request.directory, windows.directory());
    EXPECT_EQ(request.saveSimulationData, std::nullopt);

    const std::filesystem::path ork = windows.file("TubeFins1.ork");
    EXPECT_EQ(document.getFile(), std::optional(ork));
    EXPECT_EQ(document.getDefaultStorageOptions().getFileType(), FileType::OPENROCKET);
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]Airplane Look-A-Like Design (TubeFins1.ork)"));
    EXPECT_EQ(windows.savedAs(), QStringList{told(ork)});
    EXPECT_EQ(windows.savedRocketName(ork), "Airplane Look-A-Like Design");
    EXPECT_EQ(Gui::Test::savedPreviewDifferenceOfFile(ork), "");
    // The RockSim file is left as it was.
    EXPECT_EQ(textOf(rkt), textOf(QtRocket::Test::testDataDir() / "rkt" / "TubeFins1.rkt"));
    EXPECT_FALSE(textOf(rkt).empty());

    // The design is an OpenRocket design with a file now: the next Save writes it without a
    // question (BasicFrame.java:1707-1708), and tells no recent file.
    window->document().getRocket().setName("Renamed");
    EXPECT_FALSE(document.isSaved());
    window->menus().saveAction()->trigger();
    EXPECT_EQ(windows.asked().size(), 1U);
    EXPECT_TRUE(document.isSaved());
    EXPECT_EQ(windows.savedRocketName(ork), "Renamed");
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]Renamed (TubeFins1.ork)"));
    EXPECT_EQ(windows.savedAs(), QStringList{told(ork)});
    EXPECT_EQ(entryCount(windows.directory()), 2);
}

TEST_F(RockSimImport, SaveAsProposesTheDesignsNameOnlyWhereTheChooserTakesIt)
{
    // DesignFileSaveAsFileChooser: forceExtension(document.getFileNoExtension(), "ork"), set as
    // the selected file, which SaveFileChooser takes only for a file of the chooser's directory
    // (SaveFileNames::isProposable()). An import from another directory than the default one
    // is proposed no name, and the chooser starts in the default directory.
    ImportWindows               windows;
    const std::filesystem::path rkt = windows.copyRockSimDesign("PodFins.rkt", "sub/PodFins.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().saveAs(*window));
    ASSERT_EQ(windows.prompts().saveFileRequests().size(), 1U);
    EXPECT_TRUE(windows.prompts().saveFileRequests().back().fileName.isEmpty());
    EXPECT_EQ(windows.prompts().saveFileRequests().back().directory, windows.directory());

    // With the import's directory as the default one, its name is proposed there.
    windows.preferences().setDefaultDirectory(rkt.parent_path());
    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().saveAs(*window));
    ASSERT_EQ(windows.prompts().saveFileRequests().size(), 2U);
    EXPECT_EQ(windows.prompts().saveFileRequests().back().fileName, QStringLiteral("PodFins.ork"));
    EXPECT_EQ(windows.prompts().saveFileRequests().back().directory, rkt.parent_path());
}

/// The design information's edit: the designer.
struct SetDesigner
{
    void operator()(OpenRocketDocument& document) const
    {
        document.getRocket().setDesigner("Sampo");
    }
};

TEST_F(RockSimImport, SaveShowsTheDesignInformationThenTheFileThenTheOverwriteQuestion)
{
    // BasicFrame.saveAsAction() (BasicFrame.java:2167-2176): showSaveRocketInfoDialog() when the
    // preference asks for it, then the file chooser, then FileHelper.confirmWrite() for a file
    // that exists, then the save.
    ImportWindows windows;
    windows.preferences().setShowSaveRocketInfo(true);
    const std::filesystem::path rkt   = windows.copyRockSimDesign("TubeFins1.rkt");
    const std::filesystem::path taken = windows.file("taken.ork");
    ASSERT_TRUE(writeTextFile(taken, "taken"));
    MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    windows.prompts().answerDesignInformation(SetDesigner{});
    windows.chooseSaveFile("taken");
    windows.prompts().answerOverwrite(true);
    EXPECT_TRUE(windows.operations().save(*window));

    ASSERT_EQ(windows.asked().size(), 3U);
    EXPECT_EQ(windows.asked().at(0).kind, PromptKind::DESIGN_INFORMATION);
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(windows.asked().at(2).kind, PromptKind::OVERWRITE);
    EXPECT_EQ(windows.asked().at(2).texts, QStringList{QStringLiteral("taken.ork")});
    EXPECT_EQ(window->document().getFile(), std::optional(taken));
    EXPECT_EQ(window->document().getDefaultStorageOptions().getFileType(), FileType::OPENROCKET);
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_EQ(windows.savedRocketName(taken), "Airplane Look-A-Like Design");
    EXPECT_EQ(window->document().getRocket().getDesigner(), "Sampo");
    EXPECT_EQ(windows.savedAs(), QStringList{told(taken)});
}

TEST_F(RockSimImport, ASaveCancelledAtTheFileQuestionLeavesTheImportAsItWas)
{
    // BasicFrame.java:2172-2175: no file chosen, no save. The design stays the RockSim design
    // of its file, so the next Save asks again.
    ImportWindows               windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().save(*window));
    expectAnImportOf(*window, rkt);
    EXPECT_EQ(window->windowTitle(),
              QStringLiteral("[*]Airplane Look-A-Like Design (TubeFins1.rkt)"));
    EXPECT_TRUE(windows.savedAs().isEmpty());
    EXPECT_EQ(entryCount(windows.directory()), 1);

    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().save(*window));
    EXPECT_EQ(windows.prompts().saveFileRequests().size(), 2U);
}

TEST_F(RockSimImport, ASaveCancelledAtTheOverwriteQuestionLeavesTheImportAsItWas)
{
    // BasicFrame.java:2178: "FileHelper.confirmWrite(file, BasicFrame.this) &&
    // saveAsOpenRocket(file)": No writes nothing, and saveAsOpenRocket(), which sets the type
    // OPENROCKET, is not reached.
    ImportWindows               windows;
    const std::filesystem::path rkt   = windows.copyRockSimDesign("TubeFins1.rkt");
    const std::filesystem::path taken = windows.file("taken.ork");
    ASSERT_TRUE(writeTextFile(taken, "taken"));
    MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    windows.chooseSaveFile("taken.ork");
    windows.prompts().answerOverwrite(false);
    EXPECT_FALSE(windows.operations().save(*window));
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::OVERWRITE);
    EXPECT_EQ(readTextFile(taken).value_or(""), "taken");
    expectAnImportOf(*window, rkt);
    EXPECT_TRUE(windows.savedAs().isEmpty());

    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().save(*window));
    EXPECT_EQ(windows.prompts().saveFileRequests().size(), 2U);
}

TEST_F(RockSimImport, ASaveCancelledAtTheDesignInformationGoesOnToTheFile)
{
    // BasicFrame.saveAsAction() does not look at how the "Save Design Info" dialog closed
    // (BasicFrame.java:2169-2171; the user's decision R3-3): the file question follows, and its
    // Cancel leaves the import as it was.
    ImportWindows windows;
    windows.preferences().setShowSaveRocketInfo(true);
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    windows.prompts().answerDesignInformation();
    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.operations().saveAs(*window));
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(0).kind, PromptKind::DESIGN_INFORMATION);
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::SAVE_FILE);
    expectAnImportOf(*window, rkt);
}

// ------------------------------------------------------------------ decals

TEST_F(RockSimImport, TheImageOfATextureBesideTheDesignIsItsDecalAndIsSavedWithIt)
{
    // QtRocket's rule for the image a texture names (OpenRocket bug 178;
    // RockSimAppearanceBuilder.h): the file of that name in the design's own directory, as a
    // decal of an .ork that is no archive. OpenRocket attaches it under the name "file" when a
    // file of the texture's name exists in the current directory of the process
    // (RockSimAppearanceBuilder.java:74-76): its decal is an image that is not there. The Save as
    // puts the image into the archive, after the document and the preview.
    ImportWindows               windows;
    const std::filesystem::path rkt =
        windows.rockSimDesignWithTexture("TubeFins1.rkt", "small.png", "TubeFins1.rkt");
    ASSERT_FALSE(rkt.empty());
    const std::filesystem::path image =
        Gui::Test::copyDecalFixture("small.png", windows.directory());

    MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    expectAnImportOf(*window, rkt);
    EXPECT_TRUE(windows.asked().empty());
    EXPECT_EQ(window->document().getDecalImageCount(), 1U);
    EXPECT_NE(window->document().findDecalImage("decals/small.png"), nullptr);
    EXPECT_EQ(window->document().findDecalImage("decals/file"), nullptr);

    windows.chooseSaveFile("TubeFins1.ork");
    EXPECT_TRUE(windows.operations().save(*window));
    EXPECT_EQ(windows.asked().size(), 1U);
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(windows.file("TubeFins1.ork"));
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    EXPECT_EQ(Gui::Test::archiveEntryNames(*archive),
              Gui::Test::withSavedPreviewEntry({"rocket.ork", "decals/small.png"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifference(*archive), "");
    const std::vector<std::byte>* const saved = archive->find("decals/small.png");
    ASSERT_NE(saved, nullptr);
    const Result<std::vector<std::byte>> bytes = readFile(image);
    ASSERT_TRUE(bytes.has_value());
    EXPECT_EQ(*saved, *bytes);
    EXPECT_EQ(window->document().getDefaultStorageOptions().getFileType(), FileType::OPENROCKET);
}

TEST_F(RockSimImport, ARockSimDesignInAnArchiveOpensWithTheImageTheArchiveHolds)
{
    // A zip whose first entry is a .rkt is that design (GeneralRocketLoader.java, loadStep1():
    // "Check for ZIP (for future compatibility)"), here with the image its texture names beside
    // it in the archive, chosen through "All Files". QtRocket takes the image from the archive
    // (OpenRocket bug 178, RockSimAttachmentFactory.h); OpenRocket looks for it in the current
    // directory of the process alone (RockSimAppearanceBuilder.java:74), and the design loses it.
    ImportWindows               windows;
    const std::filesystem::path rkt =
        windows.rockSimDesignWithTexture("TubeFins1.rkt", "small.png", "TubeFins1.rkt");
    ASSERT_FALSE(rkt.empty());
    const std::filesystem::path packed = windows.zipWithImage(rkt, "small.png", "packed.zip");
    ASSERT_FALSE(packed.empty());
    // The archive alone: nothing else gives the image, nor the design.
    ASSERT_TRUE(std::filesystem::remove(rkt));
    ASSERT_EQ(entryCount(windows.directory()), 1);

    const MainWindow& start = windows.manager().newDesign();
    windows.chooseFiles({packed});
    start.menus().importRockSimAction()->trigger();
    ImportWindows::deleteLaterNow();
    ASSERT_EQ(windows.manager().windowCount(), 1U);
    MainWindow* const window = windows.manager().windows().front();
    expectAnImportOf(*window, packed);
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]Airplane Look-A-Like Design (packed.zip)"));
    // The file question, and no warning.
    ASSERT_EQ(windows.asked().size(), 1U);
    EXPECT_EQ(windows.asked().front().kind, PromptKind::OPEN_FILES);
    EXPECT_EQ(window->document().getDecalImageCount(), 1U);
    EXPECT_NE(window->document().findDecalImage("small.png"), nullptr);

    // Save is Save as, which writes the image into the design's own archive.
    windows.chooseSaveFile("unpacked.ork");
    EXPECT_TRUE(windows.operations().save(*window));
    EXPECT_EQ(window->document().getDefaultStorageOptions().getFileType(), FileType::OPENROCKET);
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(windows.file("unpacked.ork"));
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    EXPECT_EQ(Gui::Test::archiveEntryNames(*archive),
              Gui::Test::withSavedPreviewEntry({"rocket.ork", "small.png"}));
    const std::vector<std::byte>* const saved = archive->find("small.png");
    ASSERT_NE(saved, nullptr);
    const Result<std::vector<std::byte>> pixels =
        readFile(QtRocket::Test::testDataDir() / "decals" / "small.png");
    ASSERT_TRUE(pixels.has_value());
    EXPECT_EQ(*saved, *pixels);
}

TEST_F(RockSimImport, AnImageOutsideTheDesignsDirectoryIsRefusedWithAWarning)
{
    // The rule of the .ork loader's decals (AppearanceHandler::readableImage()): a design names
    // an image only by a relative path inside its own directory. A texture whose path leaves it
    // gives the loader's warning, which the user is shown as any warning of the import, and the
    // design opens without that image. OpenRocket reads the file, whatever its path, when it
    // exists as seen from the current directory, and warns of nothing.
    const ImportWindows         windows;
    const std::filesystem::path rkt =
        windows.rockSimDesignWithTexture("TubeFins1.rkt", "../small.png", "sub/TubeFins1.rkt");
    ASSERT_FALSE(rkt.empty());
    static_cast<void>(Gui::Test::copyDecalFixture("small.png", windows.directory()));

    const MainWindow* const window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    expectAnImportOf(*window, rkt);
    EXPECT_EQ(window->document().getDecalImageCount(), 0U);
    ASSERT_EQ(windows.asked().size(), 1U);
    EXPECT_EQ(windows.asked().front().kind, PromptKind::WARNINGS);
    EXPECT_EQ(windows.asked().front().title, QStringLiteral("Warnings while opening file"));
    EXPECT_EQ(
        windows.asked().front().texts,
        (QStringList{
            QStringLiteral("The following problems were encountered while opening TubeFins1.rkt."),
            QStringLiteral("Some design features may not have been loaded correctly."),
            QtStrings::fromUtf8(LoaderWarnings::decalFileOutsideDesign("../small.png"))}));
}

// ------------------------------------------------------------------ closing

TEST_F(RockSimImport, ClosingAnUnchangedImportAsksNothing)
{
    // BasicFrame.closeAction(): "if (!document.isSaved())", and OpenFileWorker.java:77 marked the
    // import saved.
    const ImportWindows         windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);

    EXPECT_TRUE(windows.manager().close(*window));
    ImportWindows::deleteLaterNow();
    EXPECT_EQ(windows.manager().windowCount(), 0U);
    EXPECT_TRUE(windows.asked().empty());
    EXPECT_EQ(entryCount(windows.directory()), 1);
}

TEST_F(RockSimImport, ClosingAChangedImportAsksToSaveAndYesGoesTheSaveAsWay)
{
    // BasicFrame.closeAction(): "Design not saved", whose Yes is saveAction(), for a RockSim
    // design saveAsAction(): the window closes once the .ork is written, and the file is told as
    // saved as.
    ImportWindows               windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    window->document().getRocket().setName("Changed");
    EXPECT_FALSE(window->document().isSaved());
    EXPECT_TRUE(window->isWindowModified());

    windows.prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    windows.chooseSaveFile("changed.ork");
    EXPECT_TRUE(windows.manager().close(*window));
    ImportWindows::deleteLaterNow();

    EXPECT_EQ(windows.manager().windowCount(), 0U);
    ASSERT_EQ(windows.asked().size(), 2U);
    EXPECT_EQ(windows.asked().at(0).kind, PromptKind::SAVE_CHANGES);
    EXPECT_EQ(windows.asked().at(1).kind, PromptKind::SAVE_FILE);
    EXPECT_EQ(windows.prompts().saveFileRequests().front().fileName,
              QStringLiteral("TubeFins1.ork"));
    const std::filesystem::path ork = windows.file("changed.ork");
    EXPECT_EQ(windows.savedRocketName(ork), "Changed");
    EXPECT_EQ(windows.savedAs(), QStringList{told(ork)});
}

TEST_F(RockSimImport, ClosingAChangedImportWhoseSaveIsCancelledKeepsTheWindow)
{
    // BasicFrame.closeAction(): a save that did not happen keeps the frame; the design is still
    // the changed RockSim design. Discarding then closes it without a save.
    ImportWindows               windows;
    const std::filesystem::path rkt    = windows.copyRockSimDesign("TubeFins1.rkt");
    MainWindow* const           window = windows.open(rkt);
    ASSERT_NE(window, nullptr);
    window->document().getRocket().setName("Changed");

    windows.prompts().answerSaveChanges(SaveChangesAnswer::SAVE);
    windows.prompts().answerSaveFile(std::nullopt);
    EXPECT_FALSE(windows.manager().close(*window));
    ASSERT_EQ(windows.manager().windowCount(), 1U);
    EXPECT_FALSE(window->document().isSaved());
    EXPECT_EQ(window->document().getFile(), std::optional(FileNames::absoluteFile(rkt)));
    EXPECT_EQ(window->document().getDefaultStorageOptions().getFileType(), FileType::ROCKSIM);

    windows.prompts().answerSaveChanges(SaveChangesAnswer::DISCARD);
    EXPECT_TRUE(windows.manager().close(*window));
    ImportWindows::deleteLaterNow();
    EXPECT_EQ(windows.manager().windowCount(), 0U);
    EXPECT_EQ(entryCount(windows.directory()), 1);
    EXPECT_TRUE(windows.savedAs().isEmpty());
}

}  // namespace

}  // namespace QtRocket::Gui
