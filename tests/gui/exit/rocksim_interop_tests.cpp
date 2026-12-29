// The interop check's two inputs of the RockSim format (Milestone 8; the README of
// tools/openrocket-goldens, "Interop check"): the DISABLED_ writers, which neither ctest nor CI
// runs, write what QtRocket's GUI makes of a RockSim design it imports and of an example it exports
// as RockSim, and InteropCheck (interop.sh, its inputs of the kinds GUI_IMPORT and GUI_EXPORT)
// has OpenRocket read both files:
// - RockSimImportInteropSave, "gui-rocksim-import" (kGuiRockSimImportInput of
//   tests/core/goldens/GuiInteropInputs.h, InteropCheck.GUI_IMPORT_INPUT): the RockSim file
//   apocdecals.rkt of tests/data/rkt (kGuiRockSimImportFile) through File > Import > RockSim, saved
//   with File > Save as, an archive without simulation data (an import brings no simulation, so the
//   chooser offers no storage option). The check holds it to OpenRocket's own import of the file,
//   as the other saves of the GUI to OpenRocket's load of their input;
// - RockSimExportInteropSave, "gui-rocksim-export" (kGuiRockSimExportInput,
//   InteropCheck.GUI_EXPORT_INPUT): the example "Three stage low power rocket"
//   (kGuiRockSimExportExample) through File > Open, exported with File > Export as > RockSim,
//   gui-rocksim-export.rkt, the one file of the check that is no .ork. OpenRocket imports it
//   without a warning as it imports its own export.
// Each works in QtRocket started as main() starts it (InteropApplication, whose preferences file
// lies in the test's directory), saves into the test's directory and copies the file into the
// directory of the interop check's saves (InteropSaves.h). By hand, from the source tree, one
// command per line (the core's writer first: it removes the saves of an earlier run, these two
// among them):
//
// clang-format off
//   build/<preset>/bin/QtRocket_core_tests --gtest_also_run_disabled_tests --gtest_filter='OrkInteropSaves.*'
//   build/<preset>/bin/QtRocket_gui_tests --gtest_also_run_disabled_tests --gtest_filter='*InteropSave*'
//   tools/openrocket-goldens/interop.sh build/<preset>/interop-saves
// clang-format on
//
// Beside each writer a test that ctest and CI run does the same steps into the test's directory
// alone and loads the file with the core: the writers stay as honest as the other tests, though
// only the hand run has OpenRocket read what they write.

#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/GeneralRocketLoader.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/InteropApplication.h"
#include "exit/InteropSaves.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenRockSim.h"
#include "goldens/GoldenRockSimExport.h"
#include "goldens/GuiInteropInputs.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::InteropApplication;

/// The fixture of the writers and of their twins: the test's directory, which holds the
/// application's preferences file and the file before it is copied.
class RockSimInteropFixture : public Gui::Test::GuiTest
{
protected:
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    QtRocket::Test::TempDir m_directory;
};

using RockSimImportInteropSave = RockSimInteropFixture;
using RockSimExportInteropSave = RockSimInteropFixture;

// ================================================================================= the steps

/// The file kGuiRockSimImportFile, a RockSim import of the goldens; a test failure and an empty
/// path when it is none.
[[nodiscard]] std::filesystem::path importedFile()
{
    for (const std::string& name : QtRocket::Test::rockSimImportNames())
    {
        const Result<QtRocket::Test::GoldenInput> input = QtRocket::Test::goldenRockSimImport(name);
        if (!input)
        {
            continue;
        }
        std::filesystem::path file = QtRocket::Test::rockSimFileOf(*input);
        if (pathToUtf8(file.filename()) == QtRocket::Test::kGuiRockSimImportFile)
        {
            return file;
        }
    }
    ADD_FAILURE() << QtRocket::Test::kGuiRockSimImportFile
                  << " is no RockSim import of the goldens";
    return {};
}

/// The kinds of the questions and messages @p application's script answered, in order, by name:
/// those of every question but the file chooser of Save as and of an export.
[[nodiscard]] std::vector<std::string> askedOf(InteropApplication& application)
{
    std::vector<std::string> kinds;
    for (const Gui::Test::ScriptedUserPrompts::Prompt& prompt : application.script().prompts())
    {
        kinds.emplace_back(Gui::Test::ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// kGuiRockSimImportFile imported through File > Import > RockSim of an application over
/// @p directory and saved with Save as to @p file; what went wrong, or "".
[[nodiscard]] std::string importAndSave(const std::filesystem::path& directory,
                                        const std::filesystem::path& file)
{
    const std::filesystem::path imported = importedFile();
    if (imported.empty())
    {
        return "no file to import";
    }
    InteropApplication      application(directory);
    std::string             problem;
    const MainWindow* const window = application.importThroughTheMenu(imported, problem);
    if (window == nullptr)
    {
        return problem;
    }
    if (problem = application.saveAs(*window, file); !problem.empty())
    {
        return problem;
    }
    // An import brings no simulation, so the chooser offers no storage option, and the save is one
    // without simulation data.
    if (application.prompts().offeredStorage() != std::vector<std::optional<bool>>{std::nullopt} ||
        window->document().getDefaultStorageOptions().getSaveSimulationData())
    {
        return "Save as did not ask once for a file, of a design without simulation data";
    }
    if (askedOf(application) != std::vector<std::string>{"OPEN_FILES", "DESIGN_INFORMATION"})
    {
        return "more was asked or shown than the file to import and the design information";
    }
    return window->document().isSaved() ? std::string() : "the design is not saved";
}

/// kGuiRockSimExportExample opened through File > Open of an application over @p directory and
/// exported with File > Export as > RockSim to @p file; what went wrong, or "".
[[nodiscard]] std::string openAndExport(const std::filesystem::path& directory,
                                        const std::filesystem::path& file)
{
    const QtRocket::Test::GoldenExample* const example =
        QtRocket::Test::findGoldenExample(QtRocket::Test::kGuiRockSimExportExample);
    if (example == nullptr)
    {
        return std::format("{} is no example of the goldens",
                           QtRocket::Test::kGuiRockSimExportExample);
    }
    InteropApplication      application(directory);
    std::string             problem;
    const MainWindow* const window = application.openThroughTheMenu(example->original, problem);
    if (window == nullptr)
    {
        return problem;
    }
    if (problem = application.exportRockSim(*window, file); !problem.empty())
    {
        return problem;
    }
    if (application.prompts().offeredStorage() != std::vector<std::optional<bool>>{std::nullopt})
    {
        return "the export did not ask once for a file without a storage option";
    }
    if (askedOf(application) != std::vector<std::string>{"OPEN_FILES", "ROCKSIM_EXPORT"})
    {
        return "more was asked or shown than the file to open and the warning of the format";
    }
    return std::filesystem::is_regular_file(file) ? std::string() : "the export wrote no file";
}

/// Copies @p file into the directory of the interop check's saves as @p name and prints where; what
/// went wrong, or "".
[[nodiscard]] std::string copyForTheInteropCheck(const std::filesystem::path& file,
                                                 std::string_view             name)
{
    const Result<std::filesystem::path> written = Gui::Test::writeInteropSave(file, name);
    if (!written)
    {
        return written.error().toString();
    }
    std::println("{}", pathToUtf8(*written));
    return {};
}

// ================================================================================== the loads

/// What the core's loader makes of a file: its components in the tree's order, each "depth class
/// name", and its warnings; or why it did not load.
struct LoadedDesign
{
    std::vector<std::string> components;
    std::vector<std::string> warnings;
    std::string              error;

    [[nodiscard]] bool operator==(const LoadedDesign&) const = default;
};

/// A file that did not load, for the reason @p error.
[[nodiscard]] LoadedDesign notLoaded(std::string error)
{
    LoadedDesign design;
    design.error = std::move(error);
    return design;
}

[[nodiscard]] std::string componentLine(int depth, std::string_view javaClass,
                                        std::string_view name)
{
    return std::format("{} {} {}", depth, javaClass, name);
}

/// Adds the lines of @p component, at @p depth, and of the components below it to @p lines.
void addComponentLines(const RocketComponent& component, int depth, std::vector<std::string>& lines)
{
    lines.push_back(
        componentLine(depth, DocumentConfig::javaClassName(component), component.getName()));
    for (const RocketComponent* const child : component.getChildren())
    {
        addComponentLines(*child, depth + 1, lines);
    }
}

[[nodiscard]] LoadedDesign designOf(const LoadedDocument& loaded)
{
    LoadedDesign design;
    addComponentLines(loaded.document->getRocket(), 0, design.components);
    for (const Warning& warning : loaded.warnings)
    {
        design.warnings.push_back(warning.toString());
    }
    return design;
}

/// The design of the file @p file, loaded as the goldens' examples are.
[[nodiscard]] LoadedDesign loadDesign(const std::filesystem::path& file)
{
    const QtRocket::Test::DesignFileEnvironment environment;
    const GeneralRocketLoader                   loader(environment.context());
    const Result<LoadedDocument>                loaded = loader.load(file);
    return loaded ? designOf(*loaded) : notLoaded(loaded.error().toString());
}

/// What the goldens record of OpenRocket's import of its own export of kGuiRockSimExportExample.
[[nodiscard]] LoadedDesign openRocketsReimport()
{
    const Result<QtRocket::Test::GoldenRockSimExportCase> golden =
        QtRocket::Test::loadGoldenRockSimExportCase(QtRocket::Test::kGuiRockSimExportExample);
    if (!golden)
    {
        return notLoaded(golden.error().toString());
    }
    const QtRocket::Test::GoldenRockSimExportFile* const exported =
        golden->findExport("export.rkt");
    if (exported == nullptr)
    {
        return notLoaded("no export.rkt");
    }
    LoadedDesign design;
    design.warnings = exported->reimport.warnings;
    for (const QtRocket::Test::GoldenRockSimReimportedComponent& component :
         exported->reimport.components)
    {
        design.components.push_back(
            componentLine(component.depth, component.javaClass, component.name));
    }
    return design;
}

// ================================================================================= the import

// Writes the save of the input gui-rocksim-import of the interop check (see the top of the file).
TEST_F(RockSimImportInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path file = directory().resolve("imported.ork");
    ASSERT_EQ(importAndSave(directory().path(), file), "");
    EXPECT_EQ(copyForTheInteropCheck(file, Gui::Test::interopArchiveName(
                                               QtRocket::Test::kGuiRockSimImportInput, false)),
              "");
}

// The writer's steps: the file is there and holds the design the core's own import of the RockSim
// file makes, the rocket and its 30 components, without a warning.
TEST_F(RockSimImportInteropSave, TheSaveHoldsTheImportedDesign)
{
    const std::filesystem::path file = directory().resolve("imported.ork");
    ASSERT_EQ(importAndSave(directory().path(), file), "");
    const LoadedDesign saved = loadDesign(file);
    EXPECT_EQ(saved.error, "");
    EXPECT_EQ(saved.warnings, std::vector<std::string>{});
    EXPECT_EQ(saved.components.size(), 31U);
    EXPECT_EQ(saved.components, loadDesign(importedFile()).components);
}

// ================================================================================= the export

// Writes the file of the input gui-rocksim-export of the interop check (see the top of the file).
TEST_F(RockSimExportInteropSave, DISABLED_WritesTheSaveForTheInteropCheck)
{
    const std::filesystem::path file = directory().resolve("exported.rkt");
    ASSERT_EQ(openAndExport(directory().path(), file), "");
    EXPECT_EQ(copyForTheInteropCheck(file, QtRocket::Test::guiRockSimExportFile()), "");
}

// The writer's steps: the file is there and QtRocket imports it as OpenRocket imports its own
// export of the example: the same components in the same order, without a warning.
TEST_F(RockSimExportInteropSave, TheExportHoldsTheExample)
{
    const std::filesystem::path file = directory().resolve("exported.rkt");
    ASSERT_EQ(openAndExport(directory().path(), file), "");
    const LoadedDesign exported = loadDesign(file);
    EXPECT_EQ(exported.error, "");
    EXPECT_EQ(exported.warnings, std::vector<std::string>{});
    EXPECT_FALSE(exported.components.empty());
    EXPECT_TRUE(exported == openRocketsReimport()) << ::testing::PrintToString(exported.components);
}

}  // namespace

}  // namespace QtRocket::Gui
