// QtRocket's saves for section 7's interop check (plan section 7: a design QtRocket saved opens in
// OpenRocket without a warning): a DISABLED_ test, which neither ctest nor CI runs, writes them,
// and the Java tool tools/openrocket-goldens/InteropCheck.java, run by interop.sh, has OpenRocket
// read each and compares what it gets with what it gets from its own save of the same input
// (tools/openrocket-goldens/README.md, "Interop check"). Run it by hand from the build tree:
//
//   bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//
// The saves go into the directory interop-saves of the build tree (the directory above the bin/ of
// the test program: build/<preset>/interop-saves), or into the directory a command-line argument
// --interop-saves=<directory> names. The test makes the directory, removes the saves an earlier run
// left there, and writes one file per save, named <input>.<form>.ork after the input of the
// goldens' manifest (tests/data/goldens/manifest.json) and the form of the save: "zip-data" or
// "zip-nodata" for an .ork archive (GeneralRocketSaver) with or without the simulation data,
// "plain-data" or "plain-nodata" for plain XML (OpenRocketSaver). It also removes the saves of the
// GUI's designs that the GUI tests' DISABLED_ writers put into the same directory
// (guiInteropInputs() of GuiInteropInputs.h: gui-from-scratch.<form>.ork of
// FromScratchInteropSave, tests/gui/exit/from_scratch_exit_tests.cpp;
// gui-flight-configurations.<form>.ork and gui-multi-stage.<form>.ork of
// FlightConfigurationsInteropSave, tests/gui/exit/flight_configurations_exit_tests.cpp;
// gui-simulations.<form>.ork of SimulationsInteropSave, tests/gui/exit/simulations_exit_tests.cpp;
// gui-design-tab-edits.<form>.ork of DesignTabInteropSave,
// tests/gui/exit/design_tab_exit_tests.cpp; gui-design-view-3d.<form>.ork of
// DesignView3DInteropSave, tests/gui/exit/design_view_3d_exit_tests.cpp;
// gui-analysis-tools.<form>.ork of AnalysisToolsInteropSave,
// tests/gui/exit/analysis_tools_exit_tests.cpp, Milestone 7's scenario of the analysis tools;
// gui-run-<example>.<form>.ork of FlightDataInteropSave,
// tests/gui/exit/flight_data_interop_tests.cpp; gui-3d-docprefs.<form>.ork of
// View3DSettingsInteropSave, tests/gui/exit/view3d_settings_interop_tests.cpp; Milestone 7's
// gui-extensions.<form>.ork, gui-run-custom-expressions.<form>.ork, gui-optimized.<form>.ork and
// gui-landing-dispersion.<form>.ork of ExtensionsInteropSave, CustomExpressionsInteropSave,
// OptimizedInteropSave and LandingDispersionInteropSave,
// tests/gui/exit/analysis_interop_tests.cpp; Milestone 8's gui-rocksim-import.<form>.ork and
// gui-rocksim-export.rkt, a RockSim file, of RockSimImportInteropSave and RockSimExportInteropSave,
// tests/gui/exit/rocksim_interop_tests.cpp), so that the writers can run in turn. It
// removes no other file: a directory that holds another
// *.ork or *.rkt file (a design of the user's, say) is refused, and nothing is written into it (the
// check fails on a file of either kind that is no save of an input). Each save is the
// first save of a load of its own: a save stores the automatic dimensions its getters compute, so
// the saves of one loaded document can differ (kDualParachuteSaves of
// ork_resave_diff_golden_tests.cpp), and OpenRocket's own save, which the check compares with, is
// the first save of its load. 65 files:
// - the sixteen examples (data/examples), loaded from the original archives with the six presets
//   of the examples (goldenExampleEnvironment()): an archive with the document's default storage
//   options (all sixteen save their flight data) and plain XML without the simulation data (the
//   form of the harness's re-saves);
// - the thirteen test rockets, loaded from their re-saves against the seven motors of TestRockets
//   (loadResave() of GoldenResaves.h): an archive with the document's default storage options;
// - the eighteen design files of tests/data/ork (the legacy files), loaded as RecordedOrkFiles.h
//   records them (DesignFileEnvironment): an archive with the simulation data, but plain XML with
//   it for v1.6-apocd.ork, whose decal images are no files beside it, so that its archive fails in
//   OpenRocket as here (the manifest's archiveError; legacy_ork_roundtrip_tests.cpp);
// - the two saver-coverage documents of the harness, loaded from their re-saves
//   (DesignFileEnvironment): an archive with the document's default storage options.

#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <gtest/gtest.h>

#include "QtRocket/cli/DataDirectory.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/OpenRocketSaver.h"
#include "QtRocket/logging/ErrorSet.h"
#include "QtRocket/logging/WarningSet.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "TestTempDir.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GuiInteropInputs.h"

namespace
{

using QtRocket::ErrorSet;
using QtRocket::GeneralRocketLoader;
using QtRocket::GeneralRocketSaver;
using QtRocket::LoadedDocument;
using QtRocket::OpenRocketDocument;
using QtRocket::OpenRocketSaver;
using QtRocket::Preferences;
using QtRocket::Result;
using QtRocket::StorageOptions;
using QtRocket::WarningSet;
using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenExample;
using QtRocket::Test::GoldenInput;
using QtRocket::Test::LoadedResave;
using QtRocket::Test::ResaveInput;

/// The command-line argument that names the directory of the saves.
constexpr std::string_view kDirectoryArgument = "--interop-saves=";
/// The directory of the saves in the build tree, when no argument names one.
constexpr std::string_view kBuildTreeDirectory = "interop-saves";

/// The directory of the saves: the one --interop-saves=<directory> names on the command line of
/// the test program (GoogleTest keeps the arguments it does not know), else interop-saves in the
/// build tree, the directory above the bin/ of the test program; nothing when the operating system
/// does not say where the program is.
[[nodiscard]] std::optional<std::filesystem::path> savesDirectory()
{
    for (const std::string& argument : ::testing::internal::GetArgvs())
    {
        if (argument.starts_with(kDirectoryArgument))
        {
            return QtRocket::pathFromUtf8(
                std::string_view(argument).substr(kDirectoryArgument.size()));
        }
    }
    const std::optional<std::filesystem::path> program = QtRocket::DataDirectory::executablePath();
    if (!program.has_value())
    {
        return std::nullopt;
    }
    return program->parent_path().parent_path() / kBuildTreeDirectory;
}

/// The forms of a save, as its file name has them.
constexpr std::array<std::string_view, 4> kForms{"zip-data", "zip-nodata", "plain-data",
                                                 "plain-nodata"};

/// The names of the files this test removes as saves of an earlier run: <input>.<form>.ork for
/// every input of the manifest and every form, which it writes, and for the GUI's saves
/// (guiInteropInputs() of GuiInteropInputs.h), which the GUI tests write after it, with the RockSim
/// file among them (guiRockSimExportFile()); what went wrong goes to @p problems.
[[nodiscard]] std::set<std::string> saveNames(std::string& problems)
{
    std::vector<std::string> inputs = QtRocket::Test::guiInteropInputs();
    for (const GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        inputs.push_back(example.name);
    }
    for (const GoldenInput& input : QtRocket::Test::testRocketInputs(problems))
    {
        inputs.push_back(input.name);
    }
    constexpr std::array<std::string_view, 2> kResaveKinds{QtRocket::Test::kLegacyKind,
                                                           QtRocket::Test::kCoverageKind};
    for (const std::string_view kind : kResaveKinds)
    {
        for (const ResaveInput& input : QtRocket::Test::resaveInputsOf(kind, problems))
        {
            inputs.push_back(input.name);
        }
    }
    std::set<std::string> names{QtRocket::Test::guiRockSimExportFile()};
    for (const std::string& input : inputs)
    {
        for (const std::string_view form : kForms)
        {
            names.insert(std::format("{}.{}.ork", input, form));
        }
    }
    return names;
}

/// Whether the check reads the file @p file among the saves: a design (*.ork) or a RockSim file
/// (*.rkt).
[[nodiscard]] bool isReadByTheCheck(const std::filesystem::path& file)
{
    return file.extension() == ".ork" || file.extension() == ".rkt";
}

/// Makes @p directory and removes the saves of an earlier run from it (saveNames(): the GUI's saves
/// too, which the GUI tests write again after this test), so that the check reads the saves of
/// this run alone; what went wrong, or "". A directory that holds any other file named *.ork or
/// *.rkt is refused, and nothing is removed from it.
[[nodiscard]] std::string preparedDirectory(const std::filesystem::path& directory)
{
    std::string                 problems;
    const std::set<std::string> names = saveNames(problems);
    std::error_code             error;
    std::filesystem::create_directories(directory, error);
    std::vector<std::filesystem::path> earlier;
    std::string                        others;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, error))
    {
        if (!entry.is_regular_file() || !isReadByTheCheck(entry.path()))
        {
            continue;
        }
        if (names.contains(QtRocket::pathToUtf8(entry.path().filename())))
        {
            earlier.push_back(entry.path());
        }
        else
        {
            others += std::format(" {}", QtRocket::pathToUtf8(entry.path().filename()));
        }
    }
    if (error)
    {
        return problems + std::format("{}: {}\n", QtRocket::pathToUtf8(directory), error.message());
    }
    if (!others.empty())
    {
        return problems + std::format(
                              "{} holds .ork or .rkt files that are no saves of this test, which "
                              "it does not remove: name an empty directory, or move "
                              "them:{}\n",
                              QtRocket::pathToUtf8(directory), others);
    }
    for (const std::filesystem::path& file : earlier)
    {
        std::filesystem::remove(file, error);
        if (error)
        {
            problems += std::format("{}: {}\n", QtRocket::pathToUtf8(file), error.message());
        }
    }
    return problems;
}

/// What the test wrote.
struct InteropSaves
{
    std::filesystem::path directory;
    int                   files{0};
    std::string           problems;  ///< what went wrong, one line each; empty when nothing did
};

/// The form of a save in its file name.
[[nodiscard]] std::string_view formOf(bool archive, bool withData)
{
    if (archive)
    {
        return withData ? "zip-data" : "zip-nodata";
    }
    return withData ? "plain-data" : "plain-nodata";
}

/// Writes @p bytes, the save of the input @p input in the form @p form, as
/// <directory>/<input>.<form>.ork.
void writeSave(InteropSaves& saves, std::string_view input, std::string_view form,
               std::span<const std::byte> bytes)
{
    const std::filesystem::path file =
        saves.directory / QtRocket::pathFromUtf8(std::format("{}.{}.ork", input, form));
    const Result<void> written = QtRocket::writeFile(file, bytes);
    if (!written)
    {
        saves.problems += std::format("{}: {}\n", input, written.error().toString());
        return;
    }
    saves.files++;
}

/// Saves @p document as an .ork archive with @p options (a GeneralRocketSaver with @p preferences)
/// and writes the archive; a save that fails or warns is a problem.
void writeArchive(InteropSaves& saves, std::string_view input, OpenRocketDocument& document,
                  StorageOptions& options, const Preferences& preferences)
{
    const bool                           withData = options.getSaveSimulationData();
    GeneralRocketSaver                   saver(preferences);
    const Result<std::vector<std::byte>> bytes = saver.saveToBytes(document, options);
    if (!bytes || !saver.getWarnings().empty())
    {
        saves.problems +=
            std::format("{}: the archive {}\n", input,
                        bytes ? std::format("gave {} warnings", saver.getWarnings().size())
                              : "failed: " + bytes.error().toString());
        return;
    }
    writeSave(saves, input, formOf(true, withData), *bytes);
}

/// Saves @p document as plain XML, with its simulation data or without (OpenRocketSaver with
/// @p preferences), and writes the text; a save that fails or warns is a problem.
void writePlain(InteropSaves& saves, std::string_view input, OpenRocketDocument& document,
                bool withData, const Preferences& preferences)
{
    StorageOptions options;
    options.setSaveSimulationData(withData);
    WarningSet                warnings;
    ErrorSet                  errors;
    const Result<std::string> text =
        OpenRocketSaver::save(document, options, preferences, warnings, errors);
    if (!text || !warnings.empty() || !errors.empty())
    {
        saves.problems += std::format("{}: the plain save {}\n", input,
                                      text ? "warned" : "failed: " + text.error().toString());
        return;
    }
    writeSave(saves, input, formOf(false, withData), std::as_bytes(std::span(*text)));
}

/// The sixteen examples: an archive with the default storage options and plain XML without the
/// simulation data, each of a load of its own.
void writeTheExamples(InteropSaves& saves)
{
    const DesignFileEnvironment& environment = QtRocket::Test::goldenExampleEnvironment();
    for (const GoldenExample& example : QtRocket::Test::goldenExamples())
    {
        const Result<LoadedDocument> forTheArchive  = QtRocket::Test::loadGoldenExample(example);
        const Result<LoadedDocument> forThePlainXml = QtRocket::Test::loadGoldenExample(example);
        if (!forTheArchive || !forThePlainXml)
        {
            saves.problems += std::format("{}: no load\n", example.name);
            continue;
        }
        OpenRocketDocument& document = *forTheArchive->document;
        writeArchive(saves, example.name, document, document.getDefaultStorageOptions(),
                     environment.preferences());
        writePlain(saves, example.name, *forThePlainXml->document, false,
                   environment.preferences());
    }
}

/// The thirteen test rockets, loaded from their re-saves: an archive with the default storage
/// options.
void writeTheTestRockets(InteropSaves& saves)
{
    for (const GoldenInput& input : QtRocket::Test::testRocketInputs(saves.problems))
    {
        const Result<LoadedResave> resave = QtRocket::Test::loadResave(input);
        if (!resave)
        {
            saves.problems += std::format("{}: {}\n", input.name, resave.error().toString());
            continue;
        }
        OpenRocketDocument& document = *resave->loaded.document;
        writeArchive(saves, input.name, document, document.getDefaultStorageOptions(),
                     resave->environment->preferences());
    }
}

/// The eighteen legacy files: an archive with the simulation data, or plain XML with it where
/// OpenRocket's archive fails (archiveError).
void writeTheLegacyFiles(InteropSaves& saves)
{
    for (const ResaveInput& input :
         QtRocket::Test::resaveInputsOf(QtRocket::Test::kLegacyKind, saves.problems))
    {
        const DesignFileEnvironment  environment;
        const GeneralRocketLoader    loader(environment.context());
        const Result<LoadedDocument> loaded = loader.load(QtRocket::Test::legacyFileOf(input));
        if (!loaded)
        {
            saves.problems += std::format("{}: {}\n", input.name, loaded.error().toString());
            continue;
        }
        if (!input.archiveError.empty())
        {
            writePlain(saves, input.name, *loaded->document, true, environment.preferences());
            continue;
        }
        StorageOptions options;
        options.setSaveSimulationData(true);
        writeArchive(saves, input.name, *loaded->document, options, environment.preferences());
    }
}

/// The saver-coverage documents, loaded from their re-saves: an archive with the default storage
/// options.
void writeTheCoverageDocuments(InteropSaves& saves)
{
    for (const ResaveInput& input :
         QtRocket::Test::resaveInputsOf(QtRocket::Test::kCoverageKind, saves.problems))
    {
        const DesignFileEnvironment  environment;
        const GeneralRocketLoader    loader(environment.context());
        const Result<LoadedDocument> loaded =
            loader.load(QtRocket::Test::goldensDir() / input.resave);
        if (!loaded)
        {
            saves.problems += std::format("{}: {}\n", input.name, loaded.error().toString());
            continue;
        }
        OpenRocketDocument& document = *loaded->document;
        writeArchive(saves, input.name, document, document.getDefaultStorageOptions(),
                     environment.preferences());
    }
}

/// The names of the files in @p directory, sorted.
[[nodiscard]] std::set<std::string> filesIn(const std::filesystem::path& directory)
{
    std::set<std::string> names;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory))
    {
        names.insert(QtRocket::pathToUtf8(entry.path().filename()));
    }
    return names;
}

// The writer's directory, in a directory of the test's own (an enabled test: it writes no save and
// reads no design). The saves of an earlier run go, the core's and the GUI's, the RockSim file
// among them; a file the check does not read stays; and a directory that does not exist is made.
TEST(OrkInteropSaves, TheSavesOfAnEarlierRunAreRemoved)
{
    const QtRocket::Test::TempDir directory;
    static_cast<void>(directory.write("example-a-simple-model-rocket.zip-data.ork", "earlier"));
    static_cast<void>(directory.write("gui-rocksim-import.zip-nodata.ork", "earlier"));
    static_cast<void>(directory.write(QtRocket::Test::guiRockSimExportFile(), "earlier"));
    static_cast<void>(directory.write("notes.txt", "kept"));
    EXPECT_EQ(preparedDirectory(directory.path()), "");
    EXPECT_EQ(filesIn(directory.path()), std::set<std::string>{"notes.txt"});

    const std::filesystem::path made = directory.resolve("made");
    EXPECT_EQ(preparedDirectory(made), "");
    EXPECT_TRUE(std::filesystem::is_directory(made));
}

// A directory with a design or a RockSim file that is no save of the check is refused, and nothing
// is removed from it.
TEST(OrkInteropSaves, ADirectoryWithAnotherDesignIsRefusedAsItIs)
{
    for (const std::string_view foreign : {"my rocket.ork", "my rocket.rkt"})
    {
        const QtRocket::Test::TempDir directory;
        static_cast<void>(directory.write(QtRocket::Test::guiRockSimExportFile(), "earlier"));
        static_cast<void>(directory.write(foreign, "the user's"));
        const std::string problems = preparedDirectory(directory.path());
        EXPECT_TRUE(problems.contains(foreign)) << problems;
        EXPECT_FALSE(problems.contains(QtRocket::Test::guiRockSimExportFile())) << problems;
        EXPECT_EQ(
            filesIn(directory.path()),
            (std::set<std::string>{QtRocket::Test::guiRockSimExportFile(), std::string(foreign)}));
    }
}

// Writes the 65 saves of the interop check (see the top of this file) and prints where.
TEST(OrkInteropSaves, DISABLED_WritesTheSavesOfTheInteropCheck)
{
    const std::optional<std::filesystem::path> directory = savesDirectory();
    // A plain if: clang-tidy's unchecked-optional-access check cannot see through ASSERT_TRUE.
    if (!directory.has_value())
    {
        FAIL() << "the operating system does not say where the test program is";
    }
    InteropSaves saves{
        .directory = *directory, .files = 0, .problems = preparedDirectory(*directory)};
    // Nothing is written into a directory that could not be prepared.
    if (!saves.problems.empty())
    {
        FAIL() << saves.problems;
    }
    writeTheExamples(saves);
    writeTheTestRockets(saves);
    writeTheLegacyFiles(saves);
    writeTheCoverageDocuments(saves);
    EXPECT_EQ(saves.problems, "");
    EXPECT_EQ(saves.files, 65);
    std::println("{} saves in {}", saves.files, QtRocket::pathToUtf8(*directory));
}

}  // namespace
