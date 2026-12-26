// The exit suite of the RockSim import (Milestone 8): "a design made in RockSim opens in
// QtRocket". The eleven RockSim design files of tests/data/rkt (OpenRocket's ten RockSim test
// files and its old export apocdecals.rkt; the golden manifest's "rocksim.inputs",
// goldens/GoldenRockSim.h) are each imported through File > Import > RockSim of a New design's
// window, as a user imports it (the application's DocumentFileOperations, the item triggered, the
// file chooser answered by the scripted questions with the file under tests/data/rkt:
// OpenDesignWindows::openThroughFileImport()), and compared with OpenRocket's own import of the
// file (tests/data/goldens/rocksim-<file>/, written by tools/openrocket-goldens):
// (a) load.json: the warnings the user is shown (BasicFrame's WarningDialog "Warnings while
//     opening file", once, with its two lines about the file), every text and in order; the
//     document's file type ROCKSIM; the rocket's name; its stages by stage number; the active
//     stages of its selected configuration; and no simulation (what rockSimLoadOf() of
//     GoldenRockSim.h takes from a LoadedDocument, here taken from the window's document and the
//     message the user saw);
// (b) the window: it takes the place of the New design, with the title "<rocket> (<file>)",
//     saved, without an undo history, and its component tree has a row for every component, in
//     the order of the rocket's tree with the component's name, every row in view and every row
//     below the rocket's with its icon, under QAbstractItemModelTester (as
//     OpenDesignsExitGolden's OpensWithItsTitleTreeAndLoadWarnings checks an opened design; the
//     geometry of the import is the core's to compare: RockSimImportGolden);
// (c) the re-save: File > Save, which for an import is Save as (BasicFrame.saveAction(),
//     BasicFrame.java:1699-1713): the "Save Design Info" dialog, then the file question, which
//     proposes the RockSim file's name with ".ork" in its directory and is answered with that
//     name in a directory of the test's. The archive holds the document and QtRocket's preview
//     (SavedPreviewChecks.h; OpenRocket's re-save is the document alone), and its rocket.ork is
//     OpenRocket's re-save of its own import, resave/rocket.ork, line for line: the creator set
//     aside and the ids, which a RockSim file does not store and both programs draw, numbered by
//     their first occurrence (withoutCreator(), withDrawnIdsNumbered() and compareOrkTexts() of
//     goldens/GoldenResaves.h, as the core's rocksim_import_golden_tests.cpp compares its own
//     save: resaveDifferences() there is the model). Then the design is an OpenRocket design of
//     that .ork file, saved, and the title names the .ork. No archive holds a decal image, and no
//     rocket.ork a <decal>, as OpenRocket's re-saves hold none: nine of the files have textures
//     that name no image ("file=()"), and BodyTubeChildrenTest.rkt and apocdecals.rkt (an export
//     of OpenRocket's, of a design with decals) have no texture at all. What the image a texture
//     does name becomes is the core's rule (OpenRocket bug 178, RockSimAppearanceBuilder.h),
//     which the import's tests show in a window (main/rocksim_import_tests.cpp: an image beside
//     the design is saved with it, one outside its directory is refused with a warning).
//
// No line of a re-save is an expected difference, and the suite has no list of any: the window
// reads the design before the save (its tree, figure and overlay), where the harness saved
// first, and still every line is OpenRocket's.
//
// The services of the windows are the suite's own (ImportServices, after OpenDesignsExitGolden's
// DesignServices): a DesignFileEnvironment with the six component presets of the example designs
// (Presets::EXAMPLES) over the bundled motor database, OpenRocket's built-in materials, the
// scripted questions, the simulations' executor that never runs a job and the design view's
// estimate off. The goldens' own import ran without presets and without motors
// (GoldenRockSim.cpp, importEnvironment()), which gives the same import: the RockSim loader looks
// up neither. The windows are those of the application without its start-up
// (exit/OpenDesignWindows.h).
//
// Each of the three tests of a file imports it anew, so that ctest runs them as separate processes
// in parallel: 33 tests and the one of the list.

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAbstractItemModel>
#include <QAbstractItemModelTester>
#include <QAction>
#include <QIcon>
#include <QLatin1Char>
#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <Qt>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/ZipArchive.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/DocumentFileOperations.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/AxialStage.h"
#include "QtRocket/rocket/ComponentKind.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "SavedPreviewChecks.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/OpenDesignWindows.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenData.h"
#include "goldens/GoldenDesign.h"
#include "goldens/GoldenResaves.h"
#include "goldens/GoldenRockSim.h"
#include "motor/TestMotorDatabase.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenInput;
using QtRocket::Test::GoldenRockSimLoad;
using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;
using Prompt     = Gui::Test::ScriptedUserPrompts::Prompt;

// ============================================================================ the services

/// The services of the windows (see the top of the file): a DesignFileEnvironment with the six
/// component presets of the example designs over the bundled motor database (read once per test
/// process), OpenRocket's built-in materials as the application's materials, the environment's
/// presets as the windows' presets too, and the scripted questions. The simulations' executor
/// never runs a job (an import brings no simulation, and a test that ran one would fail), and
/// the design view's background estimate is off (GuiPreferenceKeys::kBackgroundFlight, O-M4-12).
/// The other preferences are OpenRocket's test preferences: "Save Design Info" is shown before a
/// Save as, as in the application.
class ImportServices
{
public:
    ImportServices()
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES,
                      QtRocket::Test::bundledMotorDatabase()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }
    [[nodiscard]] const Preferences&              preferences() const noexcept
    {
        return m_environment.preferences();
    }
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const noexcept
    {
        return m_executor;
    }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    Gui::Test::ScriptedUserPrompts      m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

// ============================================================================= the fixture

/// The fixture: the windows of the application over ImportServices, the RockSim design file of
/// the test's parameter (the name of its golden input, "rocksim-podtest") imported through File >
/// Import > RockSim of a New design's window (import()).
class RockSimImportExitGolden : public Gui::Test::GuiTest,
                                public ::testing::WithParamInterface<std::string>
{
protected:
    void TearDown() override
    {
        // The windows (with their documents) go before the services.
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// The golden input of the test, read at its first call; a test failure when the manifest
    /// has none of the parameter's name.
    [[nodiscard]] const GoldenInput& input()
    {
        if (!m_input.has_value())
        {
            Result<GoldenInput> found = QtRocket::Test::goldenRockSimImport(GetParam());
            EXPECT_TRUE(found.has_value()) << (found ? std::string() : found.error().toString());
            m_input = found ? std::move(*found) : GoldenInput{};
        }
        return *m_input;
    }

    /// The RockSim design file of the test (tests/data/rkt/<file>).
    [[nodiscard]] std::filesystem::path rockSimFile()
    {
        return QtRocket::Test::rockSimFileOf(input());
    }

    /// Imports the file of the test through File > Import > RockSim of a New design's window and
    /// returns the window it opened in; null (with a test failure) when none opened.
    [[nodiscard]] MainWindow* import()
    {
        m_services = std::make_unique<ImportServices>();
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        return m_windows->openThroughFileImport(rockSimFile(), prompts());
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] const Preferences& preferences() const { return m_services->preferences(); }
    /// The questions and messages so far.
    [[nodiscard]] const std::vector<Prompt>& asked() const { return prompts().prompts(); }
    /// The windows' executor of the simulations (ImportServices).
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    QtRocket::Test::TempDir                       m_directory;
    std::optional<GoldenInput>                    m_input;
    std::unique_ptr<ImportServices>               m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
};

/// The suite of the test of the list of the files.
using RockSimImportExitGoldenFiles = Gui::Test::GuiTest;

/// The names of @p names whose RockSim design file does not exist.
[[nodiscard]] std::vector<std::string> missingRockSimFiles(const std::vector<std::string>& names)
{
    std::vector<std::string> missing;
    for (const std::string& name : names)
    {
        const Result<GoldenInput> input = QtRocket::Test::goldenRockSimImport(name);
        if (!input || !std::filesystem::is_regular_file(QtRocket::Test::rockSimFileOf(*input)))
        {
            missing.push_back(name);
        }
    }
    return missing;
}

// The suite imports the eleven RockSim design files of the goldens, each a file that exists; the
// open-design exits stay at their 66 designs (exit/OpenDesigns.h lists no RockSim file).
TEST_F(RockSimImportExitGoldenFiles, AreTheElevenOfTheGoldens)
{
    const std::vector<std::string> names = QtRocket::Test::rockSimImportNames();
    EXPECT_EQ(names.size(), 11U);
    EXPECT_EQ(missingRockSimFiles(names), std::vector<std::string>{});
}

// ====================================================================== (a) the load

/// Expects @p message to be BasicFrame's WarningDialog after the load of @p fileName
/// (BasicFrame.java:1649-1660): "Warnings while opening file" with its two lines, then the
/// warnings.
void expectImportWarningsMessage(const Prompt& message, const QString& fileName)
{
    EXPECT_EQ(message.kind, PromptKind::WARNINGS);
    EXPECT_EQ(message.title, QStringLiteral("Warnings while opening file"));
    EXPECT_GE(message.texts.size(), 3);
    EXPECT_EQ(message.texts.value(0),
              QStringLiteral("The following problems were encountered while opening ") + fileName +
                  QLatin1Char('.'));
    EXPECT_EQ(message.texts.value(1),
              QStringLiteral("Some design features may not have been loaded correctly."));
}

/// The warnings of the import the user was shown among @p asked, the questions and messages of
/// File > Import > RockSim after its file question: every message is BasicFrame's WarningDialog
/// about @p fileName (expectImportWarningsMessage()), and its lines after the first two are the
/// warnings.
[[nodiscard]] std::vector<std::string> shownImportWarnings(const std::vector<Prompt>& asked,
                                                           const QString&             fileName)
{
    std::vector<std::string> shown;
    for (std::size_t i = 1; i < asked.size(); ++i)
    {
        const Prompt& message = asked[i];
        expectImportWarningsMessage(message, fileName);
        for (qsizetype line = 2; line < message.texts.size(); ++line)
        {
            shown.push_back(QtStrings::toUtf8(message.texts.at(line)));
        }
    }
    return shown;
}

/// What the window's @p document and @p shownWarnings, the warnings the user was shown, give of
/// what load.json holds, in its form: rockSimLoadOf() of GoldenRockSim.h, which takes the same
/// from a LoadedDocument (the warnings from the load itself).
[[nodiscard]] GoldenRockSimLoad shownLoadOf(const OpenRocketDocument& document,
                                            std::vector<std::string>  shownWarnings)
{
    GoldenRockSimLoad load;
    load.warnings        = std::move(shownWarnings);
    load.fileType        = std::string{name(document.getDefaultStorageOptions().getFileType())};
    const Rocket& rocket = document.getRocket();
    load.rocketName      = rocket.getName();
    std::vector<AxialStage*> stages = rocket.getStageList();
    std::ranges::sort(stages, {}, &AxialStage::getStageNumber);
    for (const AxialStage* const stage : stages)
    {
        load.stages.push_back(stage->getName());
    }
    for (const AxialStage* const stage : rocket.getSelectedConfiguration().getActiveStages())
    {
        load.activeStages.push_back(stage->getStageNumber());
    }
    std::ranges::sort(load.activeStages);
    load.simulationCount = static_cast<int>(document.getSimulationCount());
    return load;
}

TEST_P(RockSimImportExitGolden, ShowsOpenRocketsWarningsAndLoadsItsDesign)
{
    const MainWindow* const window = import();
    ASSERT_NE(window, nullptr);
    const Result<GoldenRockSimLoad> golden = QtRocket::Test::loadGoldenRockSimLoad(input());
    ASSERT_TRUE(golden.has_value()) << golden.error().toString();

    // File > Import > RockSim asked for the files with the RockSim designs chosen
    // (BasicFrame.java:1507-1510), then showed the import's warnings, once, if any.
    ASSERT_FALSE(asked().empty());
    EXPECT_EQ(asked().front().kind, PromptKind::OPEN_FILES);
    ASSERT_EQ(prompts().openFileRequests().size(), 1U);
    EXPECT_EQ(prompts().openFileRequests().front().nameFilters,
              DocumentFileOperations::rockSimImportFilters());
    EXPECT_EQ(prompts().openFileRequests().front().selectedNameFilter,
              QStringLiteral("RockSim designs (*.rkt *.rkt.gz)"));
    EXPECT_EQ(asked().size(), golden->warnings.empty() ? 1U : 2U);

    const std::vector<std::string> shown =
        shownImportWarnings(asked(), QtStrings::fromPath(rockSimFile().filename()));
    EXPECT_EQ(toText(shownLoadOf(window->document(), shown)), toText(*golden));
    EXPECT_EQ(golden->fileType, "ROCKSIM");
    EXPECT_EQ(golden->simulationCount, 0);
    // Nothing ran: an import has no simulation, and the estimate is off.
    EXPECT_TRUE(executor().submittedJobs().empty());
}

// ============================================================== (b) the window and the tree

/// The rows of @p model below @p index, @p index's own first, each as the indentation of its
/// depth, the Java class of its component and the name it shows in quotes.
void collectTreeRows(const ComponentTreeModel& model, const QModelIndex& index, int depth,
                     std::vector<std::string>& rows)
{
    const RocketComponent* const component = model.component(index);
    rows.push_back(
        std::format("{}{} '{}'", std::string(static_cast<std::size_t>(2 * depth), ' '),
                    component != nullptr ? className(component->kind()) : std::string_view("?"),
                    QtStrings::toUtf8(model.data(index, Qt::DisplayRole).toString())));
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        collectTreeRows(model, model.index(row, 0, index), depth + 1, rows);
    }
}

/// The components below @p component, @p component's own first, in the order of the rocket's
/// tree (a component before its children), each as collectTreeRows() gives its row.
void collectComponents(const RocketComponent& component, int depth, std::vector<std::string>& rows)
{
    rows.push_back(std::format("{}{} '{}'", std::string(static_cast<std::size_t>(2 * depth), ' '),
                               className(component.kind()), component.getName()));
    for (const RocketComponent* const child : component.getChildren())
    {
        collectComponents(*child, depth + 1, rows);
    }
}

/// The components below @p index whose rows @p view does not show: a row hidden, or below a
/// collapsed one, by name.
[[nodiscard]] std::vector<std::string> rowsOutOfView(const ComponentTreeView& view,
                                                     const QModelIndex&       index)
{
    std::vector<std::string>  unseen;
    const QAbstractItemModel& model = *view.model();
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        const QModelIndex child = model.index(row, 0, index);
        if (view.isRowHidden(row, index) || !view.isExpanded(index))
        {
            unseen.push_back(QtStrings::toUtf8(child.data(Qt::DisplayRole).toString()));
        }
        const std::vector<std::string> below = rowsOutOfView(view, child);
        unseen.insert(unseen.end(), below.begin(), below.end());
    }
    return unseen;
}

/// The rows below @p index of @p model that have no icon, by name: every component's row has its
/// component's icon, the Rocket's none (ComponentTreeModel).
[[nodiscard]] std::vector<std::string> rowsLackingAnIcon(const ComponentTreeModel& model,
                                                         const QModelIndex&        index)
{
    std::vector<std::string> without;
    for (int row = 0; row < model.rowCount(index); ++row)
    {
        const QModelIndex child = model.index(row, 0, index);
        if (model.data(child, Qt::DecorationRole).value<QIcon>().isNull())
        {
            without.push_back(QtStrings::toUtf8(model.data(child, Qt::DisplayRole).toString()));
        }
        const std::vector<std::string> below = rowsLackingAnIcon(model, child);
        without.insert(without.end(), below.begin(), below.end());
    }
    return without;
}

TEST_P(RockSimImportExitGolden, OpensWithItsTitleAndTree)
{
    const MainWindow* const window = import();
    ASSERT_NE(window, nullptr);
    const OpenRocketDocument&   document = window->document();
    const Rocket&               rocket   = document.getRocket();
    const std::filesystem::path rkt      = rockSimFile();

    // The title of any opened design: the rocket's name and the file's; the design has its file
    // and is saved (OpenFileWorker.java:76-77), without an undo history (RockSimLoader.java:63).
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]") + QtStrings::fromUtf8(rocket.getName()) +
                                         QStringLiteral(" (") +
                                         QtStrings::fromPath(rkt.filename()) + QLatin1Char(')'));
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_EQ(document.getFile(), std::optional(FileNames::absoluteFile(rkt)));
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(document.isUndoAvailable());
    EXPECT_FALSE(document.isRedoAvailable());

    // The component tree: a row for every component, in the order of the rocket's tree, every
    // one in view (the tree is expanded when it is made: ComponentTree's expandTree()).
    const DesignPanel* const panel = window->componentDesignPanel();
    ASSERT_NE(panel, nullptr);
    ComponentTreeModel&            model = panel->treeModel();
    const QAbstractItemModelTester tester(&model,
                                          QAbstractItemModelTester::FailureReportingMode::Warning);
    std::vector<std::string>       rows;
    collectTreeRows(model, model.rocketIndex(), 0, rows);
    std::vector<std::string> components;
    collectComponents(rocket, 0, components);
    EXPECT_EQ(model.rowCount(), 1);
    EXPECT_EQ(rows, components);
    EXPECT_EQ(rows.size(), static_cast<std::size_t>(QtRocket::Test::componentCount(rocket)));
    EXPECT_GT(rows.size(), 2U);
    EXPECT_EQ(panel->tree().model(), &model);
    EXPECT_EQ(rowsOutOfView(panel->tree(), model.rocketIndex()), std::vector<std::string>{});
    EXPECT_TRUE(model.data(model.rocketIndex(), Qt::DecorationRole).value<QIcon>().isNull());
    EXPECT_EQ(rowsLackingAnIcon(model, model.rocketIndex()), std::vector<std::string>{});
}

// ================================================================== (c) the re-save

/// The text of the file @p path; empty when it cannot be read.
[[nodiscard]] std::string fileTextOf(const std::filesystem::path& path)
{
    const Result<std::string> text = readTextFile(path);
    return text ? *text : std::string{};
}

/// @p save, a save of an import of the RockSim design @p rockSimText, with its creator set aside
/// and its drawn ids numbered (a RockSim file spells out no id: every id of a save of its import
/// is a drawn one). The model: comparable() of rocksim_import_golden_tests.cpp.
[[nodiscard]] std::string comparableSave(std::string_view save, std::string_view rockSimText)
{
    return QtRocket::Test::withDrawnIdsNumbered(QtRocket::Test::withoutCreator(save), rockSimText);
}

/// What differs between @p saved, the rocket.ork of the GUI's save of its import of @p input, and
/// OpenRocket's re-save of its own import (resave/rocket.ork): the differing lines
/// (compareOrkTexts()); empty when none does. The model: resaveDifferences() of
/// rocksim_import_golden_tests.cpp.
[[nodiscard]] std::string guiResaveDifferences(const GoldenInput& input, std::string_view saved)
{
    const std::string resave  = fileTextOf(QtRocket::Test::goldensDir() / input.resave);
    const std::string rktText = fileTextOf(QtRocket::Test::rockSimFileOf(input));
    if (resave.empty() || rktText.empty() || saved.empty())
    {
        return std::format("{}: nothing to compare\n", input.name);
    }
    const QtRocket::Test::OrkTextComparison comparison = QtRocket::Test::compareOrkTexts(
        comparableSave(saved, rktText), comparableSave(resave, rktText));
    if (comparison.differing == 0 && comparison.byValue == 0)
    {
        return "";
    }
    return std::format("{}: {} of {} lines differ, {} by value only\n{}", input.name,
                       comparison.differing, comparison.lines, comparison.byValue,
                       comparison.differences);
}

/// The kinds of @p asked, in order, by name ("OPEN_FILES").
[[nodiscard]] std::vector<std::string> kindsOf(const std::vector<Prompt>& asked)
{
    std::vector<std::string> kinds;
    kinds.reserve(asked.size());
    for (const Prompt& prompt : asked)
    {
        kinds.emplace_back(Gui::Test::ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

TEST_P(RockSimImportExitGolden, SavesAsOpenRocketsResaveOfItsImport)
{
    const MainWindow* const window = import();
    ASSERT_NE(window, nullptr);
    const OpenRocketDocument&   document = window->document();
    const std::filesystem::path rkt      = rockSimFile();
    const std::size_t           imported = asked().size();
    const std::string           rocket   = document.getRocket().getName();
    const QString               proposed = QtStrings::fromPath(rkt.stem()) + QStringLiteral(".ork");
    const std::filesystem::path ork      = directory().resolve(QtStrings::toPath(proposed));
    ASSERT_EQ(document.getDefaultStorageOptions().getFileType(), StorageOptions::FileType::ROCKSIM);
    ASSERT_TRUE(preferences().isShowSaveRocketInfo());

    // File > Save of an import is Save as (BasicFrame.java:1703-1706): the design information,
    // then the file, which the user gives in a directory of the test's.
    prompts().answerDesignInformation();
    prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
        .file = ork, .directory = directory().path(), .saveSimulationData = std::nullopt});
    ASSERT_TRUE(window->menus().saveAction()->isEnabled());
    window->menus().saveAction()->trigger();
    Gui::Test::settleWindows();

    // The two questions, and no warning of the save.
    const std::vector<std::string> kinds = kindsOf(asked());
    EXPECT_EQ(std::vector<std::string>(kinds.begin() + static_cast<std::ptrdiff_t>(imported),
                                       kinds.end()),
              (std::vector<std::string>{"DESIGN_INFORMATION", "SAVE_FILE"}));
    // The file question proposed the RockSim file's name with ".ork", in its directory (the
    // default directory since the import: DesignFileSaveAsFileChooser).
    ASSERT_EQ(prompts().saveFileRequests().size(), 1U);
    EXPECT_EQ(prompts().saveFileRequests().front().fileName, proposed);
    EXPECT_EQ(prompts().saveFileRequests().front().directory, rkt.parent_path());
    EXPECT_EQ(prompts().saveFileRequests().front().nameFilters,
              QStringList{DocumentFileOperations::openRocketDesignFilter()});

    // The archive: the document, then QtRocket's preview, and no decal image (no texture of these
    // files names one); OpenRocket's re-save is the document alone.
    const Result<ZipArchive> archive = Gui::Test::savedArchiveOf(ork);
    ASSERT_TRUE(archive.has_value()) << archive.error().toString();
    EXPECT_EQ(Gui::Test::archiveEntryNames(*archive),
              Gui::Test::withSavedPreviewEntry({"rocket.ork"}));
    EXPECT_EQ(Gui::Test::savedPreviewDifference(*archive), "");
    const std::vector<std::byte>* const saved = archive->find("rocket.ork");
    ASSERT_NE(saved, nullptr);
    EXPECT_EQ(guiResaveDifferences(input(), bytesToString(*saved)), "");

    // The design is an OpenRocket design of the .ork now, saved, and the title names it.
    EXPECT_EQ(document.getDefaultStorageOptions().getFileType(),
              StorageOptions::FileType::OPENROCKET);
    EXPECT_EQ(document.getFile(), std::optional(ork));
    EXPECT_TRUE(document.isSaved());
    EXPECT_FALSE(window->isWindowModified());
    EXPECT_EQ(window->windowTitle(), QStringLiteral("[*]") + QtStrings::fromUtf8(rocket) +
                                         QStringLiteral(" (") + proposed + QLatin1Char(')'));
    EXPECT_EQ(document.getRocket().getName(), rocket);
    EXPECT_TRUE(executor().submittedJobs().empty());
}

INSTANTIATE_TEST_SUITE_P(Files, RockSimImportExitGolden,
                         ::testing::ValuesIn(QtRocket::Test::rockSimImportNames()),
                         QtRocket::Test::rockSimImportTestName);

}  // namespace

}  // namespace QtRocket::Gui
