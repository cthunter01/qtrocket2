// The exit suite of the RockSim export (Milestone 8): "a design is exported as OpenRocket exports
// it". The 20 designs of the RockSim export goldens
// (tests/data/goldens/interchange/rocksim-export, tools/openrocket-interchange's family
// rocksim-export; goldens/GoldenRockSimExport.h: the 16 example designs of data/examples and the
// four synthetic designs OpenRocket saved, synthetic-airframe, synthetic-attachments,
// synthetic-pods-and-boosters and synthetic-simulations, each the goldens' own design.ork) are
// each opened through File > Open of a New design's window, as a user opens it
// (exit/OpenDesignWindows.h), in windows whose RockSim export is the application's
// (main/RockSimExportRequests made over them before the first window opens, as ApplicationSession
// makes it), and exported through File > Export as > RockSim (.rkt), every question answered by
// the scripted prompts:
// (a) the load shows the warnings the design's load gives (those of the core's own load of the
//     design), and nothing else;
// (b) the first export: the file question ("Export as RockSim rkt file", the RockSim designs'
//     filter alone, no storage option, the design's file with the extension "rkt" proposed in its
//     directory, where File > Open left the default directory), answered with a file of the
//     test's own directory that does not exist; then the warning of the format, answered OK with
//     "Do not show this dialog again" ticked. The file written is OpenRocket's export with
//     QtRocket's fixes, <input>/export.rkt: the same lines, the doubles within 1e-9 relative
//     (rockSimTextDifferences(): masses, CGs and angles come from libm, whose last bits differ
//     between the platforms) and everything else exactly. Then the warnings QtRocket gives of
//     what the format has no place for, in the message a Save shows its own in: exactly those of
//     expectedRockSimExportWarnings(), the core's table (RockSimExportGolden checks each of its
//     lines against the design), in their order, and no message for a design without one;
// (c) the second export to the same file, whose text the test has replaced with another one, so
//     that only an export that writes passes: the warning of the format, turned off in (b), is not
//     asked, the overwrite question is, answered Overwrite; the bytes are those of the first
//     export and the warnings too;
// (d) the export leaves the window and the design as they were: the document's file, its default
//     storage options' file type (what the next Save writes), its saved state and the window's
//     title; and nothing ran.
// One more test over one example: the warning of the format cancelled writes no file and keeps
// the preference (OpenRocket bugs 222 and 223).
//
// THE DESIGNS ARE EXPORTED AS THEY OPEN, NOT SETTLED. The goldens describe the settled design
// (GoldenRockSimExport.h), and the core's RockSimExportGolden settles its designs as the
// generator does. A user settles nothing: here each design is exported after File > Open, when
// the window has read it for its tree, its figure and its overlay, which leaves the automatic
// dimensions as settling leaves them (as in the SVG export's exit, svg_export_exit_tests.cpp).
// No line of an export is an expected difference, and the suite has no list of any.
//
// The services of the windows are the suite's own (ExportServices, after the SVG export's exit):
// a DesignFileEnvironment with the six component presets of the example designs
// (Presets::EXAMPLES) over the bundled motor database, OpenRocket's built-in materials, the
// simulations' executor that never runs a job, the design view's estimate off, and the scripted
// questions. "Show warning when saving in RockSim format" is the store's default, on.

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QLatin1Char>
#include <QString>
#include <QStringList>
#include <QtContainerFwd>
#include <QtTypes>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/document/StorageOptions.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RockSimExportRequests.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/logging/Warning.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/OpenDesignWindows.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenRockSimExport.h"
#include "motor/TestMotorDatabase.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenRockSimExportCase;
using QtRocket::Test::GoldenRockSimExportFile;
using QtRocket::Test::GoldenRockSimInputKind;
using QtRocket::Test::RockSimExportDesignCase;
using PromptKind = Gui::Test::ScriptedUserPrompts::Kind;
using Prompt     = Gui::Test::ScriptedUserPrompts::Prompt;
/// The kinds of some questions and messages, in order, by name.
using Kinds = std::vector<std::string>;

/// The example of the test of the warning's Cancel.
constexpr std::string_view kCancelledExample = "example-a-simple-model-rocket";

// ============================================================================ the services

/// The services of the windows (see the top of the file): a DesignFileEnvironment with the six
/// component presets of the example designs over the bundled motor database (read once per test
/// process), OpenRocket's built-in materials as the application's materials, the environment's
/// presets as the windows' presets too, and the scripted questions. The simulations' executor
/// never runs a job (an export runs no simulation, and a test that ran one would fail), and the
/// design view's background estimate is off (GuiPreferenceKeys::kBackgroundFlight, O-M4-12). The
/// other preferences are OpenRocket's test preferences.
class ExportServices
{
public:
    ExportServices()
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES,
                      QtRocket::Test::bundledMotorDatabase()),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_script)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& script() noexcept { return m_script; }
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
    Gui::Test::ScriptedUserPrompts      m_script;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

// ============================================================================== the designs

/// The table of @p input with its export's text, or an empty one after reporting why it cannot
/// be read (rktCaseOrFail() of rocksim_export_golden_tests.cpp).
[[nodiscard]] GoldenRockSimExportCase exitDesignCaseOrFail(std::string_view input)
{
    Result<GoldenRockSimExportCase> golden = QtRocket::Test::loadGoldenRockSimExportCase(input);
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    return std::move(*golden);
}

/// The design file of @p golden: an example's file of data/examples, a synthetic design's
/// design.ork among the goldens; none for an example the goldens do not know and for the inputs
/// that are no design.
[[nodiscard]] std::optional<std::filesystem::path> designFileOf(
    const GoldenRockSimExportCase& golden)
{
    switch (golden.kind)
    {
        case GoldenRockSimInputKind::EXAMPLE:
        {
            const QtRocket::Test::GoldenExample* const example =
                QtRocket::Test::findGoldenExample(golden.input);
            return example == nullptr ? std::nullopt : std::optional(example->original);
        }
        case GoldenRockSimInputKind::SYNTHETIC:
            return QtRocket::Test::rockSimExportGoldensDir() / golden.input / golden.source;
        case GoldenRockSimInputKind::TEXT_RULES:
            break;
    }
    return std::nullopt;
}

/// The warnings of the core's own load of the design of @p golden, in their order.
[[nodiscard]] QStringList loadWarningsOf(const GoldenRockSimExportCase& golden)
{
    QStringList                  texts;
    const Result<LoadedDocument> loaded =
        QtRocket::Test::loadSettledGoldenRockSimExportDesign(golden);
    if (!loaded)
    {
        ADD_FAILURE() << loaded.error().toString();
        return texts;
    }
    for (const Warning& warning : loaded->warnings)
    {
        texts.append(QtStrings::fromUtf8(warning.toString()));
    }
    return texts;
}

// ============================================================================= the messages

/// The text of the messages @p messages, each "<kind>: <title>" and its lines: what the tests
/// compare, so that a failure shows them whole.
[[nodiscard]] std::vector<std::string> messageLinesOf(const std::vector<Prompt>& messages)
{
    std::vector<std::string> lines;
    for (const Prompt& message : messages)
    {
        lines.push_back(std::string(Gui::Test::ScriptedUserPrompts::kindName(message.kind)) + ": " +
                        QtStrings::toUtf8(message.title));
        for (const QString& text : message.texts)
        {
            lines.push_back("  " + QtStrings::toUtf8(text));
        }
    }
    return lines;
}

/// messageLinesOf() of the one message that shows @p warnings under @p title with its two lines
/// @p first and @p second; nothing without a warning.
[[nodiscard]] std::vector<std::string> warningsMessage(const QString& title, const QString& first,
                                                       const QString&     second,
                                                       const QStringList& warnings)
{
    if (warnings.isEmpty())
    {
        return {};
    }
    return messageLinesOf({Prompt{.kind  = PromptKind::WARNINGS,
                                  .title = title,
                                  .texts = QStringList{first, second} + warnings}});
}

/// BasicFrame's message of the warnings @p warnings of the load of @p fileName
/// (BasicFrame.java:1649-1660).
[[nodiscard]] std::vector<std::string> openingMessage(const QString&     fileName,
                                                      const QStringList& warnings)
{
    return warningsMessage(
        QStringLiteral("Warnings while opening file"),
        QStringLiteral("The following problems were encountered while opening ") + fileName +
            QLatin1Char('.'),
        QStringLiteral("Some design features may not have been loaded correctly."), warnings);
}

/// The message of the warnings @p warnings of the export to @p fileName, a Save's own
/// (main/DesignSaveFlow; OpenRocket bug 224: OpenRocket shows none).
[[nodiscard]] std::vector<std::string> savingMessage(const QString&     fileName,
                                                     const QStringList& warnings)
{
    return warningsMessage(
        QStringLiteral("Warnings while saving file"),
        QStringLiteral("The following problems were encountered while saving '") + fileName +
            QStringLiteral("'."),
        QStringLiteral("Some design features may not have exported correctly."), warnings);
}

// =============================================================================== the window

/// What an export must leave as it is.
struct WindowState
{
    std::optional<std::filesystem::path> file;
    StorageOptions::FileType             fileType = StorageOptions::FileType::OPENROCKET;
    bool                                 saved    = false;
    QString                              title;

    [[nodiscard]] bool operator==(const WindowState&) const = default;
};

[[nodiscard]] WindowState stateOf(const MainWindow& window)
{
    const OpenRocketDocument& document = window.document();
    return {.file     = document.getFile(),
            .fileType = document.getDefaultStorageOptions().getFileType(),
            .saved    = document.isSaved(),
            .title    = window.windowTitle()};
}

// ============================================================================= the fixture

/// The fixture: the windows of the application over ExportServices with the application's
/// RockSimExportRequests, a design of the goldens opened through File > Open of a New design's
/// window (open()), and the exports a user makes in it (exportTo()).
class RockSimExportExit : public Gui::Test::GuiTest
{
protected:
    void TearDown() override
    {
        // The requests go before the windows they answer, the windows (with their documents)
        // before the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens the design of the golden input @p input through File > Open of a New design's
    /// window, in windows whose RockSim export the application's RockSimExportRequests answers,
    /// and returns the window it opened in; null (with a test failure) when none opened.
    [[nodiscard]] MainWindow* open(std::string_view input)
    {
        m_golden                                        = exitDesignCaseOrFail(input);
        const std::optional<std::filesystem::path> file = designFileOf(m_golden);
        if (!file.has_value())
        {
            ADD_FAILURE() << "no design file of " << input;
            return nullptr;
        }
        m_services = std::make_unique<ExportServices>();
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        // As ApplicationSession makes it: before any window opens.
        m_requests = std::make_unique<RockSimExportRequests>(m_windows->windows());
        return m_windows->openThroughFileOpen(*file, script());
    }

    /// The goldens' table of the design open() opened.
    [[nodiscard]] const GoldenRockSimExportCase&  golden() const noexcept { return m_golden; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& script() const { return m_services->script(); }
    [[nodiscard]] const Preferences& preferences() const { return m_services->preferences(); }
    /// The windows' executor of the simulations (ExportServices).
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }

    /// OpenRocket's export of the design; a test failure and an empty text without one.
    [[nodiscard]] std::string openRocketsExport() const
    {
        const GoldenRockSimExportFile* const file = m_golden.findExport("export.rkt");
        if (file == nullptr || file->text.empty())
        {
            ADD_FAILURE() << m_golden.input << " has no export.rkt";
            return {};
        }
        return file->text;
    }

    /// The questions and messages after the first @p first.
    [[nodiscard]] std::vector<Prompt> askedSince(std::size_t first) const
    {
        const std::vector<Prompt>& all = script().prompts();
        return {all.begin() + static_cast<std::ptrdiff_t>(std::min(first, all.size())), all.end()};
    }

    /// The kinds of the questions and messages after the first @p first, in order, by name.
    [[nodiscard]] Kinds kindsSince(std::size_t first) const
    {
        Kinds kinds;
        for (const Prompt& prompt : askedSince(first))
        {
            kinds.emplace_back(Gui::Test::ScriptedUserPrompts::kindName(prompt.kind));
        }
        return kinds;
    }

    /// The file of the exports: in the test's own directory, which is not the design's.
    [[nodiscard]] std::filesystem::path exportFile() const
    {
        return m_directory.resolve("exported.rkt");
    }

    /// The answer of the next file question: exportFile(). The answers to the questions the export
    /// asks after it are scripted after it.
    void answerTheFileQuestion()
    {
        script().answerSaveFile(UserPrompts::SaveFileAnswer{.file      = exportFile(),
                                                            .directory = m_directory.path(),
                                                            .saveSimulationData = std::nullopt});
    }

    /// File > Export as > RockSim (.rkt) of @p window, its questions answered by the script. The
    /// export begins one turn of the event loop after the item was chosen (once its menu has
    /// closed).
    void chooseTheExport(const MainWindow& window)
    {
        QAction* const item = window.menus().exportRockSimAction();
        ASSERT_NE(item, nullptr);
        ASSERT_TRUE(item->isEnabled());
        const std::size_t asked = script().prompts().size();
        item->trigger();
        EXPECT_EQ(script().prompts().size(), asked);
        QCoreApplication::processEvents();
    }

    /// The text of the exported file; "" with a test failure when there is none.
    [[nodiscard]] std::string exportedText() const
    {
        Result<std::string> text = readTextFile(exportFile());
        if (!text)
        {
            ADD_FAILURE() << text.error().toString();
            return {};
        }
        return std::move(*text);
    }

    /// Replaces the exported file with one that is no export: what the next export to it leaves is
    /// its own.
    void replaceTheExportedFile() const
    {
        ASSERT_TRUE(std::filesystem::exists(exportFile()));
        ASSERT_EQ(m_directory.write(exportFile().filename(), "no export"), exportFile());
        ASSERT_EQ(exportedText(), "no export");
    }

    /// (a): expects that the load asked for the file and then showed the warnings of the design's
    /// load, once, if any.
    void expectTheLoadsWarnings(const MainWindow& window) const
    {
        const std::vector<Prompt> asked = askedSince(1);
        ASSERT_FALSE(script().prompts().empty());
        EXPECT_EQ(script().prompts().front().kind, PromptKind::OPEN_FILES);
        const std::filesystem::path file = window.document().getFile().value_or("");
        EXPECT_EQ(messageLinesOf(asked),
                  openingMessage(QtStrings::fromPath(file.filename()), loadWarningsOf(golden())));
    }

    /// (b): expects that the last file question asked for a RockSim file as the export's chooser
    /// does, in the directory of the design's file @p design, which it proposes with the
    /// extension "rkt".
    void expectTheFileQuestion(const std::filesystem::path& design) const
    {
        ASSERT_FALSE(script().saveFileRequests().empty());
        const UserPrompts::SaveFileRequest& request = script().saveFileRequests().back();
        EXPECT_EQ(request.title, QStringLiteral("Export as RockSim rkt file"));
        EXPECT_EQ(request.nameFilters,
                  QStringList{QStringLiteral("RockSim designs (*.rkt *.rkt.gz)")});
        EXPECT_EQ(request.directory, design.parent_path());
        EXPECT_EQ(request.fileName, QtStrings::fromPath(design.stem()) + QStringLiteral(".rkt"));
        EXPECT_FALSE(request.saveSimulationData.has_value());
    }

    /// Expects that what was asked since the first @p first is the questions @p questions, by
    /// kind, and then the message of the design's expected warnings, if any.
    void expectTheQuestionsAndWarnings(std::size_t first, Kinds questions) const
    {
        QStringList warnings;
        for (const std::string& text :
             QtRocket::Test::expectedRockSimExportWarnings(golden().input).texts())
        {
            warnings.append(QtStrings::fromUtf8(text));
        }
        const std::size_t messages = first + questions.size();
        EXPECT_EQ(messageLinesOf(askedSince(messages)),
                  savingMessage(QtStrings::fromPath(exportFile().filename()), warnings));
        if (!warnings.isEmpty())
        {
            questions.emplace_back("WARNINGS");
        }
        EXPECT_EQ(kindsSince(first), questions);
    }

private:
    QtRocket::Test::TempDir                       m_directory;
    GoldenRockSimExportCase                       m_golden;
    std::unique_ptr<ExportServices>               m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<RockSimExportRequests>        m_requests;
};

// ============================================================================== the list

/// The suite of the test of the list of the designs.
using RockSimExportExitGoldenDesigns = Gui::Test::GuiTest;

/// The names of @p designs whose table cannot be read or whose design file does not exist.
[[nodiscard]] std::vector<std::string> casesWithoutADesign(
    const std::vector<RockSimExportDesignCase>& designs)
{
    std::vector<std::string> missing;
    for (const RockSimExportDesignCase& design : designs)
    {
        const std::optional<std::filesystem::path> file =
            designFileOf(exitDesignCaseOrFail(design.input));
        if (!file.has_value() || !std::filesystem::is_regular_file(*file))
        {
            missing.push_back(design.input);
        }
    }
    return missing;
}

// The suite exports the twenty designs of the goldens, each a design file that exists.
TEST_F(RockSimExportExitGoldenDesigns, AreTheTwentyOfTheGoldens)
{
    const std::vector<RockSimExportDesignCase> designs = QtRocket::Test::rockSimExportDesignCases();
    EXPECT_EQ(designs.size(), 20U);
    EXPECT_EQ(casesWithoutADesign(designs), std::vector<std::string>{});
}

// ============================================================================== the exports

/// The checks of every design: the test's parameter opened (open()).
class RockSimExportExitGolden : public RockSimExportExit,
                                public ::testing::WithParamInterface<RockSimExportDesignCase>
{ };

// (a) to (d): File > Export as > RockSim writes OpenRocket's export with QtRocket's fixes and
// shows the design's warnings; a second one asks to overwrite and writes the same bytes; the
// window and its design stay as they were.
TEST_P(RockSimExportExitGolden, FileExportAsRockSimWritesOpenRocketsFile)
{
    const MainWindow* const window = open(GetParam().input);
    ASSERT_NE(window, nullptr);
    const std::string expected = openRocketsExport();
    ASSERT_FALSE(expected.empty());
    expectTheLoadsWarnings(*window);
    const WindowState before = stateOf(*window);
    EXPECT_TRUE(before.saved);

    // (b): the file and the warning of the format, answered OK with its box ticked.
    std::size_t asked = script().prompts().size();
    answerTheFileQuestion();
    script().answerRockSimExport(true, true);
    chooseTheExport(*window);
    expectTheFileQuestion(before.file.value_or(""));
    expectTheQuestionsAndWarnings(asked, {"SAVE_FILE", "ROCKSIM_EXPORT"});
    const std::string first = exportedText();
    EXPECT_EQ(QtRocket::Test::rockSimTextDifferences(first, expected), std::vector<std::string>{});
    EXPECT_FALSE(preferences().getShowRocksimFormatWarning());

    // (c): the same file again, which holds something else by now.
    replaceTheExportedFile();
    asked = script().prompts().size();
    answerTheFileQuestion();
    script().answerOverwrite(true);
    chooseTheExport(*window);
    expectTheQuestionsAndWarnings(asked, {"SAVE_FILE", "OVERWRITE"});
    EXPECT_TRUE(exportedText() == first) << "the second export did not write the first one's text";

    // (d)
    EXPECT_TRUE(stateOf(*window) == before) << "the export changed the window or its document";
    EXPECT_TRUE(executor().submittedJobs().empty());
}

INSTANTIATE_TEST_SUITE_P(Designs, RockSimExportExitGolden,
                         ::testing::ValuesIn(QtRocket::Test::rockSimExportDesignCases()),
                         QtRocket::Test::rockSimExportDesignCaseTestName);

// ================================================================= the warning cancelled

/// The suite of the format's warning cancelled.
class RockSimExportExitGoldenCancelled : public RockSimExportExit
{ };

// OpenRocket bugs 222 and 223: Cancel at the warning of the format writes no file, though the box
// "Do not show this dialog again" was ticked, and keeps the preference: the next export asks again.
TEST_F(RockSimExportExitGoldenCancelled, WritesNoFileAndAsksAgainTheNextTime)
{
    const MainWindow* const window = open(kCancelledExample);
    ASSERT_NE(window, nullptr);
    const WindowState before = stateOf(*window);

    std::size_t asked = script().prompts().size();
    answerTheFileQuestion();
    script().answerRockSimExport(false, true);
    chooseTheExport(*window);
    EXPECT_EQ(kindsSince(asked), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT"}));
    EXPECT_FALSE(std::filesystem::exists(exportFile()));
    EXPECT_TRUE(std::filesystem::is_empty(exportFile().parent_path()));
    EXPECT_TRUE(preferences().getShowRocksimFormatWarning());

    asked = script().prompts().size();
    answerTheFileQuestion();
    script().answerRockSimExport(false);
    chooseTheExport(*window);
    EXPECT_EQ(kindsSince(asked), (Kinds{"SAVE_FILE", "ROCKSIM_EXPORT"}));
    EXPECT_FALSE(std::filesystem::exists(exportFile()));
    EXPECT_TRUE(stateOf(*window) == before);
}

}  // namespace

}  // namespace QtRocket::Gui
