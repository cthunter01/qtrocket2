// The exit suite of the SVG parts export (Milestone 8): "the parts of a design are exported as
// OpenRocket exports them". The 18 inputs of the SVG export goldens
// (tests/data/goldens/interchange/svg-export, tools/openrocket-interchange's family svg-export;
// goldens/GoldenSvgExport.h: the 16 example designs of data/examples and the two synthetic
// designs OpenRocket saved, synthetic-profiles and synthetic-fins-and-rings, each the goldens' own
// design.ork) are each opened through File > Open of a New design's window, as a user opens it
// (exit/OpenDesignWindows.h), in windows whose SVG export is the application's
// (main/SvgExportRequests made over them before the first window opens, as ApplicationSession
// makes it), and exported as a user exports them, every question answered by the scripted
// prompts: the options and the components (UserPrompts::askSvgExportOptions()), then the file (a
// file of the test's own directory, a new one for every export, so that nothing asks to
// overwrite), and no other. The files written are compared with OpenRocket's own SVG parts export
// with QtRocket's fixes of OpenRocket bugs 187, 188 and 189 (the goldens' tool fixes):
// (a) the sheets: for each sheet of the input (the option sets "dialog" and "crosshair", and for
//     a synthetic design "unlabelled"), File > Export as > SVG (.svg) answered with those options
//     and with every component the dialog offers, in its order (the dialog's Select All: the
//     Rocket first; the components are those a first question, cancelled, offered, and each
//     later question offers the same). An example's file is the sheet byte for byte; a synthetic
//     design's agrees with it in its structure and in every number within 0.001
//     (svgSheetDifferences() with kGoldenSvgSyntheticTolerance: its profiles and elliptical fins
//     come from libm). The question shows the options stored before it, and after it the eight
//     SVG preferences hold the options answered. For "A simple model rocket" once more through
//     the real dialog (SvgExportExitGoldenDialog): SvgOptionsDialog shown over the window, its
//     Select All and OK clicked, writes the same sheet;
// (b) the components offered: the ids of the question's request, in its order, are the goldens'
//     offered components by golden path, Java class and name;
// (c) an example's single exports (272 in all, each with a part): each offered component
//     selected alone by a click on its row of the window's tree, "Export as SVG (.svg)" of the
//     tree's popup menu, which is enabled, asks with exactly that component selected, and
//     answered with it alone and the dialog's options it writes the file whose size and SHA-256
//     are the goldens' export of the component alone;
// (d) the configuration dialog's menu: for the first offered component of the input that is no
//     assembly, selected the same way, its configuration dialog opened through Edit, "Export as
//     SVG (.svg)" chosen in the menu of its header (the three dots): the same question and, for
//     an example, the same file as (c); for a synthetic design, which has no single exports
//     among the goldens, the file is SvgRocketPartsExporter::exportText() of that component
//     alone.
//
// THE DESIGNS ARE EXPORTED AS THEY OPEN, NOT SETTLED. The goldens describe the settled design
// (GoldenSvgExport.h: OpenRocket's first export of "Dual parachute deployment" reads a stale
// automatic radius, and the generator settles every design first), and the core's
// SvgExportGolden settles its designs as the generator does (settleAutomaticDimensions()). A user
// settles nothing: here each design is exported right after File > Open, when the window has
// read it for its tree, its figure and its overlay, which leaves the automatic dimensions as
// settling leaves them: every sheet and single export of every input is OpenRocket's of the
// settled design, and the suite settles no input. (The core's exporter alone, on a design just
// loaded that nothing has read, writes "Dual parachute deployment" with the stale radius, as
// OpenRocket's own first export does: measured when the suite was written, pinned by no test.)
//
// The comparisons are the goldens' (GoldenSvgExport.h); the helpers that put them together are
// the suite's own, after the file-local ones of tests/core/goldens/svg_export_golden_tests.cpp,
// each named where it is made.
//
// The services of the windows are the suite's own (ExportServices, after OpenDesignsExitGolden's
// DesignServices): a DesignFileEnvironment with the six component presets of the example designs
// (Presets::EXAMPLES) over the bundled motor database, OpenRocket's built-in materials, the
// simulations' executor that never runs a job, the design view's estimate off, and the scripted
// questions behind ExportPrompts, which shows the real options dialog in the one test of it. The
// SVG preferences are the store's defaults, the option set "dialog".
//
// Each check of an input opens it anew, so that ctest runs them as separate processes in
// parallel: three tests for each of the 18 inputs, the single exports of each of the 16 examples,
// the real dialog's and the one of the list.

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QAction>
#include <QCoreApplication>
#include <QEvent>
#include <QList>
#include <QMenu>
#include <QModelIndex>
#include <QObject>
#include <QPushButton>
#include <QRect>
#include <QString>
#include <QWidget>
#include <Qt>
#include <QtTest/qtestmouse.h>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/openrocket/DocumentConfig.h"
#include "QtRocket/file/svg/SvgExportOptions.h"
#include "QtRocket/file/svg/SvgRocketPartsExporter.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/SvgOptionsDialog.h"
#include "QtRocket/gui/main/DesignPanel.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/RocketActions.h"
#include "QtRocket/gui/main/SvgExport.h"
#include "QtRocket/gui/main/SvgExportRequests.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/tree/ComponentTreeModel.h"
#include "QtRocket/gui/tree/ComponentTreeView.h"
#include "QtRocket/gui/tree/DocumentSelectionModel.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/KebabMenu.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/ComponentAssembly.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "QtRocket/util/Uuid.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "exit/OpenDesignWindows.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "goldens/GoldenGeometry.h"
#include "goldens/GoldenSvgExport.h"
#include "motor/TestMotorDatabase.h"
#include "widgets/WidgetTestSupport.h"

namespace QtRocket::Gui
{

namespace
{

using QtRocket::Test::DesignFileEnvironment;
using QtRocket::Test::GoldenSvgExportCase;
using QtRocket::Test::GoldenSvgExportManifest;
using QtRocket::Test::GoldenSvgInputKind;
using QtRocket::Test::GoldenSvgOfferedComponent;
using QtRocket::Test::GoldenSvgSheet;
using SvgQuestion = Gui::Test::ScriptedUserPrompts::SvgExportOptionsQuestion;
/// The kinds of some questions and messages, in order, by name.
using Kinds = std::vector<std::string>;

// ============================================================================== the inputs

/// An input of the suite, by the name of its golden input ("example-a-simple-model-rocket",
/// "synthetic-profiles").
struct SvgExportInput
{
    std::string name;
};

/// What GoogleTest prints for the input of a test that failed: its name.
// NOLINTNEXTLINE(readability-identifier-naming): the name GoogleTest looks for
void PrintTo(const SvgExportInput& input, std::ostream* out)
{
    *out << input.name;
}

/// The test name of an input: its name, '_' for '-'.
[[nodiscard]] std::string svgExportInputTestName(
    const ::testing::TestParamInfo<SvgExportInput>& parameter)
{
    std::string name = parameter.param.name;
    std::ranges::replace(name, '-', '_');
    return name;
}

/// Which inputs of the manifest (svgExportInputs()).
enum class Inputs
{
    /// The 16 examples and the two synthetic designs.
    ALL,
    /// The 16 examples, which have single exports.
    EXAMPLES,
};

/// The inputs @p which of the goldens' manifest, in its order; none when the manifest cannot be
/// read (the test of the list says why).
[[nodiscard]] std::vector<SvgExportInput> svgExportInputs(Inputs which)
{
    std::vector<SvgExportInput>            inputs;
    const Result<GoldenSvgExportManifest>& manifest = QtRocket::Test::goldenSvgExportManifest();
    if (!manifest)
    {
        return inputs;
    }
    for (const QtRocket::Test::GoldenSvgInputEntry& entry : manifest->inputs)
    {
        if (which == Inputs::ALL || entry.kind == GoldenSvgInputKind::EXAMPLE)
        {
            inputs.push_back({.name = entry.name});
        }
    }
    return inputs;
}

/// The manifest, or an empty one after reporting why it cannot be read (svgManifestOrFail() of
/// svg_export_golden_tests.cpp).
[[nodiscard]] const GoldenSvgExportManifest& exitManifestOrFail()
{
    static const GoldenSvgExportManifest   kEmpty;
    const Result<GoldenSvgExportManifest>& manifest = QtRocket::Test::goldenSvgExportManifest();
    if (!manifest)
    {
        ADD_FAILURE() << manifest.error().toString();
        return kEmpty;
    }
    return *manifest;
}

/// The table of @p input, or an empty one after reporting why it cannot be read (svgCaseOrFail()
/// of svg_export_golden_tests.cpp).
[[nodiscard]] GoldenSvgExportCase exitCaseOrFail(std::string_view input)
{
    Result<GoldenSvgExportCase> golden = QtRocket::Test::loadGoldenSvgExportCase(input);
    if (!golden)
    {
        ADD_FAILURE() << golden.error().toString();
        return {};
    }
    return std::move(*golden);
}

/// The options of the goldens' option set @p name; the preferences' defaults after reporting
/// that there is none (svgOptionsOrFail() of svg_export_golden_tests.cpp).
[[nodiscard]] SvgExportOptions exitOptionsOrFail(std::string_view   name,
                                                 const Preferences& preferences)
{
    if (const QtRocket::Test::GoldenSvgOptionSet* const set =
            exitManifestOrFail().findOptions(name))
    {
        return set->options;
    }
    ADD_FAILURE() << "no option set " << name;
    return SvgExport::storedOptions(preferences);
}

/// The design file of @p golden: an example's file of data/examples, a synthetic design's
/// design.ork among the goldens; none for an example the goldens do not know.
[[nodiscard]] std::optional<std::filesystem::path> designFileOf(const GoldenSvgExportCase& golden)
{
    if (golden.kind == GoldenSvgInputKind::EXAMPLE)
    {
        const QtRocket::Test::GoldenExample* const example =
            QtRocket::Test::findGoldenExample(golden.input);
        return example == nullptr ? std::nullopt : std::optional(example->original);
    }
    return QtRocket::Test::svgExportGoldensDir() / golden.input / golden.source;
}

// ============================================================================ the services

/// Clicks "Select All" and then OK in the SVG Export Options dialog, as a user who exports
/// everything does, and keeps what it showed.
struct SelectAllAndOk
{
    /// What the dialog showed.
    struct Shown
    {
        QString title;
        /// The components selected after Select All, in their order.
        std::vector<Uuid> selected;
        /// The dialog's options (its fields' values) when OK was clicked.
        std::optional<SvgExportOptions> options;
        /// What went wrong with a click, or "".
        std::string problem;
    };

    Shown* shown;

    void operator()(QWidget& widget) const
    {
        auto* const dialog = qobject_cast<SvgOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr);
        shown->title    = dialog->windowTitle();
        shown->problem  = Gui::Test::ScenarioInput::click(dialog->selectAllButton(), "Select All");
        shown->selected = dialog->selectedComponentIds();
        shown->options  = dialog->exportOptions();
        if (shown->problem.empty())
        {
            shown->problem = Gui::Test::ScenarioInput::click(dialog->okButton(), "OK");
        }
        if (!shown->problem.empty())
        {
            // Never leave the modal dialog open.
            dialog->reject();
        }
    }
};

/// The questions of the suite's windows: the test's script (ScriptedUserPrompts), but, once
/// answerInTheRealDialog() was called, for the options and components of an SVG export, which are
/// then asked in the real dialog: SvgOptionsDialog itself, as the application's WidgetUserPrompts
/// shows it, over the window, with the script for its own messages and colour choosers, answered
/// by clicks on Select All and OK (SelectAllAndOk). The script records nothing of that question;
/// shown() and dialogRequests() keep it. (After PartsLibraryPrompts of
/// open_designs_exit_tests.cpp. The file question stays the script's.)
class ExportPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    explicit ExportPrompts(Gui::Test::ScriptedUserPrompts& script) noexcept
      : ForwardingUserPrompts(script), m_script(&script)
    {
    }

    /// The next questions for the options are asked in the real dialog.
    void answerInTheRealDialog() noexcept { m_realDialog = true; }

    [[nodiscard]] std::optional<SvgExportChoice> askSvgExportOptions(
        QWidget* parent, const SvgExportOptionsRequest& request) override
    {
        if (!m_realDialog)
        {
            return m_script->askSvgExportOptions(parent, request);
        }
        m_dialogRequests.push_back(request);
        SelectAllAndOk::Shown            shown;
        const Gui::Test::NextModalDialog answer(SelectAllAndOk{.shown = &shown});
        std::optional<SvgExportChoice>   choice = SvgOptionsDialog::ask(parent, request, *m_script);
        EXPECT_TRUE(answer.acted());
        m_shown.push_back(std::move(shown));
        return choice;
    }

    /// The real dialogs shown so far, in order, and their requests.
    [[nodiscard]] const std::vector<SelectAllAndOk::Shown>& shown() const noexcept
    {
        return m_shown;
    }
    [[nodiscard]] const std::vector<SvgExportOptionsRequest>& dialogRequests() const noexcept
    {
        return m_dialogRequests;
    }

private:
    Gui::Test::ScriptedUserPrompts*      m_script;
    bool                                 m_realDialog = false;
    std::vector<SelectAllAndOk::Shown>   m_shown;
    std::vector<SvgExportOptionsRequest> m_dialogRequests;
};

/// The services of the windows (see the top of the file): a DesignFileEnvironment with the six
/// component presets of the example designs over the bundled motor database (read once per test
/// process), OpenRocket's built-in materials as the application's materials, the environment's
/// presets as the windows' presets too, and the scripted questions behind ExportPrompts. The
/// simulations' executor never runs a job (an export runs no simulation, and a test that ran one
/// would fail), and the design view's background estimate is off
/// (GuiPreferenceKeys::kBackgroundFlight, O-M4-12). The other preferences are OpenRocket's test
/// preferences, which hold no SVG preference: the options dialog starts with the defaults.
class ExportServices
{
public:
    ExportServices()
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES,
                      QtRocket::Test::bundledMotorDatabase()),
        m_prompts(m_script),
        m_services(m_environment.preferences(), m_materials, QtRocket::Test::bundledMotorDatabase(),
                   m_environment.presets(), m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& script() noexcept { return m_script; }
    [[nodiscard]] ExportPrompts&                  prompts() noexcept { return m_prompts; }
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
    ExportPrompts                       m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

// ============================================================================== comparing

/// The design panel of @p window (every design window has one).
[[nodiscard]] DesignPanel& designPanelOf(const MainWindow& window)
{
    DesignPanel* const panel = window.componentDesignPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return *panel;
}

/// How the components @p offered of @p rocket differ from the golden ones: their golden paths,
/// Java classes and names, in order (offeredDifferences() of svg_export_golden_tests.cpp).
[[nodiscard]] std::vector<std::string> offeredComponentDifferences(
    const Rocket& rocket, const std::vector<Uuid>& offered,
    const std::vector<GoldenSvgOfferedComponent>& golden)
{
    std::vector<std::string> differences;
    if (offered.size() != golden.size())
    {
        differences.push_back(
            std::format("{} components offered, expected {}", offered.size(), golden.size()));
    }
    for (std::size_t i = 0; i < std::min(offered.size(), golden.size()); ++i)
    {
        const RocketComponent* const component = rocket.findComponent(offered[i]);
        if (component == nullptr)
        {
            differences.push_back(std::format("offered component {} is not in the rocket", i));
            continue;
        }
        const std::string path      = QtRocket::Test::goldenPathOf(*component);
        const std::string javaClass = DocumentConfig::javaClassName(*component);
        if (path != golden[i].path || javaClass != golden[i].javaClass ||
            component->getName() != golden[i].name)
        {
            differences.push_back(std::format(
                "offered component {}: {} {} '{}', expected {} {} '{}'", i, path, javaClass,
                component->getName(), golden[i].path, golden[i].javaClass, golden[i].name));
        }
    }
    return differences;
}

/// How the file @p text a window wrote differs from the sheet @p golden of an example: nothing
/// when they are the same bytes; else what differs beyond one unit of the last decimal, or that
/// only the last decimals differ (exampleSheetDifferences() of svg_export_golden_tests.cpp, which
/// says where an example's numbers could meet a rounding tie on another platform).
[[nodiscard]] std::vector<std::string> exampleFileDifferences(std::string_view      text,
                                                              const GoldenSvgSheet& golden)
{
    if (text == golden.text)
    {
        return {};
    }
    std::vector<std::string> differences = QtRocket::Test::svgSheetDifferences(
        text, golden.text, QtRocket::Test::kGoldenSvgSyntheticTolerance);
    if (differences.empty())
    {
        differences.emplace_back("only numbers differ, each by one unit of its last decimal");
    }
    differences.insert(differences.begin(), golden.file + " is not OpenRocket's:");
    return differences;
}

/// How the file @p text a window wrote differs from the sheet @p golden of a synthetic design
/// beyond the tolerance (syntheticSheetDifferences() of svg_export_golden_tests.cpp).
[[nodiscard]] std::vector<std::string> syntheticFileDifferences(std::string_view      text,
                                                                const GoldenSvgSheet& golden)
{
    std::vector<std::string> differences = QtRocket::Test::svgSheetDifferences(
        text, golden.text, QtRocket::Test::kGoldenSvgSyntheticTolerance);
    if (!differences.empty())
    {
        differences.insert(differences.begin(), golden.file + " is not OpenRocket's:");
    }
    return differences;
}

/// How the file @p text differs from the goldens' export of a component alone, @p alone: its size
/// and SHA-256 ("" when they are the same; singleExportDifferences() of
/// svg_export_golden_tests.cpp).
[[nodiscard]] std::string singleFileDifference(std::string_view                       text,
                                               const QtRocket::Test::GoldenSvgDigest& alone)
{
    const QtRocket::Test::GoldenSvgDigest digest = QtRocket::Test::svgDigestOf(text);
    if (digest == alone)
    {
        return {};
    }
    return std::format("{} bytes {}, expected {} bytes {}", digest.size, digest.sha256, alone.size,
                       alone.sha256);
}

/// Selects @p component alone in @p window's component tree as a user does, by a click on its row,
/// scrolled into view (FromScratchScenario::select()); what went wrong, or "".
[[nodiscard]] std::string_view selectAloneInTheTree(const MainWindow&      window,
                                                    const RocketComponent& component)
{
    const DesignPanel& panel = designPanelOf(window);
    ComponentTreeView& tree  = panel.tree();
    const QModelIndex  index = panel.treeModel().indexOf(component);
    if (!index.isValid())
    {
        return "the tree has no row of the component";
    }
    tree.scrollTo(index);
    const QRect row = tree.visualRect(index);
    if (!tree.viewport()->rect().contains(row.center()))
    {
        return "the component's row is not in view";
    }
    QTest::mouseClick(tree.viewport(), Qt::LeftButton, Qt::NoModifier, row.center());
    const std::vector<RocketComponent*> selected = panel.selection().selectedComponents();
    if (selected.size() != 1 || selected.front() != &component)
    {
        return "a click on the component's row does not select it alone";
    }
    return {};
}

/// Chooses the menu item @p item, named @p name in the messages, as a click on it does, and
/// delivers no event: what the item starts a turn of the event loop later has not begun when
/// this returns. What went wrong (there is none, or it is disabled), or "".
[[nodiscard]] std::string chooseMenuItem(QAction* item, std::string_view name)
{
    if (item == nullptr || !item->isEnabled())
    {
        return std::format("{} is not enabled", name);
    }
    item->trigger();
    return {};
}

/// Chooses @p item in the menu of the header of the open configuration dialog as a user does:
/// the menu shown by its button, the item clicked, which closes the menu; what went wrong, or ""
/// (chooseInTheHeaderMenu() of main/ConfigDialogRequestsTests.cpp).
[[nodiscard]] std::string_view chooseInTheDialogsMenu(QAction* item)
{
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    KebabMenu* const menu = dialog != nullptr ? dialog->configurator().headerMenu() : nullptr;
    if (menu == nullptr)
    {
        return "the configuration dialog has no menu";
    }
    QMenu&                                  popup = menu->popupMenu();
    const Gui::Test::OffscreenPopupWarnings warnings;
    menu->showPopup();
    if (!popup.isVisible() || !popup.actions().contains(item))
    {
        popup.hide();
        return "the configuration dialog's menu has no Export as SVG";
    }
    if (!item->isEnabled())
    {
        popup.hide();
        return "Export as SVG is disabled in the configuration dialog's menu";
    }
    QTest::mouseClick(&popup, Qt::LeftButton, Qt::NoModifier, popup.actionGeometry(item).center());
    return popup.isVisible() ? "the configuration dialog's menu stayed open" : "";
}

// ============================================================================= the fixture

/// The fixture: the windows of the application over ExportServices with the application's
/// SvgExportRequests, a design of the goldens opened through File > Open of a New design's window
/// (open()), and the exports a user makes in it.
class SvgExportExit : public Gui::Test::GuiTest
{
protected:
    void SetUp() override
    {
        GuiTest::SetUp();
        ComponentConfigDialog::forgetPreviousDialogs();
    }

    void TearDown() override
    {
        // The requests go before the windows they answer, the windows (with their documents and
        // the dialog) before the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        ComponentConfigDialog::forgetPreviousDialogs();
        GuiTest::TearDown();
    }

    /// Opens the design of the golden input @p input through File > Open of a New design's
    /// window, in windows whose SVG export the application's SvgExportRequests answers, and
    /// returns the window it opened in; null (with a test failure) when none opened.
    [[nodiscard]] MainWindow* open(std::string_view input)
    {
        m_golden                                        = exitCaseOrFail(input);
        const std::optional<std::filesystem::path> file = designFileOf(m_golden);
        if (!file.has_value())
        {
            ADD_FAILURE() << "no design file of " << input;
            return nullptr;
        }
        m_services = std::make_unique<ExportServices>();
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        // As ApplicationSession makes it: before any window opens.
        m_requests = std::make_unique<SvgExportRequests>(m_windows->windows());
        return m_windows->openThroughFileOpen(*file, script());
    }

    /// The goldens' table of the design open() opened.
    [[nodiscard]] const GoldenSvgExportCase&      golden() const noexcept { return m_golden; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& script() const { return m_services->script(); }
    [[nodiscard]] ExportPrompts&     exportPrompts() const { return m_services->prompts(); }
    [[nodiscard]] const Preferences& preferences() const { return m_services->preferences(); }
    /// The windows' executor of the simulations (ExportServices).
    [[nodiscard]] const Gui::Test::ManualSimulationExecutor& executor() const
    {
        return m_services->executor();
    }

    /// The options of the goldens' option set @p name.
    [[nodiscard]] SvgExportOptions optionsOf(std::string_view name) const
    {
        return exitOptionsOrFail(name, preferences());
    }

    /// The kinds of the questions and messages after the first @p first, in order, by name.
    [[nodiscard]] Kinds kindsSince(std::size_t first) const
    {
        Kinds kinds;
        for (std::size_t i = first; i < script().prompts().size(); ++i)
        {
            kinds.emplace_back(
                Gui::Test::ScriptedUserPrompts::kindName(script().prompts()[i].kind));
        }
        return kinds;
    }

    /// Scripts the answer of the next file question: the file <stem>.svg of the test's directory,
    /// which does not exist yet; returns the file.
    [[nodiscard]] std::filesystem::path scriptTheFile(std::string_view stem)
    {
        std::filesystem::path file = m_directory.path() / std::format("{}.svg", stem);
        EXPECT_FALSE(std::filesystem::exists(file)) << file.filename().string();
        script().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = m_directory.path(), .saveSimulationData = std::nullopt});
        return file;
    }

    /// The text of @p file, which an export wrote; "" with a test failure when it did not.
    [[nodiscard]] static std::string writtenText(const std::filesystem::path& file)
    {
        Result<std::string> text = readTextFile(file);
        if (!text)
        {
            ADD_FAILURE() << text.error().toString();
            return {};
        }
        return std::move(*text);
    }

    /// The last question for the options the script recorded when it has @p count of them now;
    /// null, with a test failure, when it has another number.
    [[nodiscard]] const SvgQuestion* questionNumber(std::size_t count) const
    {
        const std::vector<SvgQuestion>& questions = script().svgExportOptionsQuestions();
        if (questions.size() != count)
        {
            ADD_FAILURE() << questions.size() << " questions for the SVG options, expected "
                          << count;
            return nullptr;
        }
        return &questions.back();
    }

    /// File > Export as > SVG (.svg) of @p window, which begins one turn of the event loop after
    /// the item was chosen (once its menu has closed): the questions it asks then are answered by
    /// what the test scripted before.
    void chooseFileExportAsSvg(const MainWindow& window) const
    {
        const std::size_t asked = script().prompts().size();
        EXPECT_EQ(chooseMenuItem(window.menus().exportSvgAction(), "File > Export as > SVG"), "");
        EXPECT_EQ(script().prompts().size(), asked);
        QCoreApplication::processEvents();
    }

    /// The components the options dialog of @p window's File > Export as > SVG offers, in its
    /// order, as a user sees them who opens the dialog and cancels it; none, with a test failure,
    /// when the item asked nothing.
    [[nodiscard]] std::vector<Uuid> offeredByTheDialog(const MainWindow& window) const
    {
        const std::size_t asked     = script().prompts().size();
        const std::size_t questions = script().svgExportOptionsQuestions().size();
        script().answerSvgExportOptions(std::nullopt);
        chooseFileExportAsSvg(window);
        // Cancel: no file question.
        EXPECT_EQ(kindsSince(asked), Kinds{"SVG_EXPORT_OPTIONS"});
        const SvgQuestion* const question = questionNumber(questions + 1);
        return question == nullptr ? std::vector<Uuid>{} : question->offered;
    }

    /// (a) for one sheet: File > Export as > SVG of @p window answered with the sheet's options
    /// and the components @p everything, which are all the question offers, in its order (the
    /// dialog's Select All), compared with @p sheet; the question shows the options stored before
    /// it, and after it the preferences hold the sheet's.
    void expectTheSheet(const MainWindow& window, const std::vector<Uuid>& everything,
                        const GoldenSvgSheet& sheet)
    {
        const SvgExportOptions options   = optionsOf(sheet.options);
        const SvgExportOptions stored    = SvgExport::storedOptions(preferences());
        const std::size_t      asked     = script().prompts().size();
        const std::size_t      questions = script().svgExportOptionsQuestions().size();
        script().answerSvgExportOptions(
            UserPrompts::SvgExportChoice{.options = options, .componentIds = everything});
        const std::filesystem::path file = scriptTheFile(sheet.options);
        chooseFileExportAsSvg(window);

        EXPECT_EQ(kindsSince(asked), (Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"})) << sheet.file;
        expectTheQuestion(questions + 1, window, everything, stored, sheet.file);
        EXPECT_EQ(sheetFileDifferences(writtenText(file), sheet), std::vector<std::string>{});
        EXPECT_TRUE(SvgExport::storedOptions(preferences()) == options) << sheet.file;
    }

    /// Expects that the script has @p count questions for the options now and that the last one
    /// asked about @p window's design, offered the components @p everything and showed the
    /// options @p stored; @p what names the export in the messages.
    void expectTheQuestion(std::size_t count, const MainWindow& window,
                           const std::vector<Uuid>& everything, const SvgExportOptions& stored,
                           std::string_view what) const
    {
        const SvgQuestion* const question = questionNumber(count);
        if (question == nullptr)
        {
            return;
        }
        EXPECT_EQ(question->document, &window.document()) << what;
        EXPECT_EQ(question->offered, everything) << what;
        EXPECT_TRUE(question->options == stored) << what;
    }

    /// How the file @p text differs from the sheet @p sheet of the design: an example's byte for
    /// byte (exampleFileDifferences()), a synthetic design's beyond the tolerance
    /// (syntheticFileDifferences()).
    [[nodiscard]] std::vector<std::string> sheetFileDifferences(std::string_view      text,
                                                                const GoldenSvgSheet& sheet) const
    {
        return golden().kind == GoldenSvgInputKind::EXAMPLE ? exampleFileDifferences(text, sheet)
                                                            : syntheticFileDifferences(text, sheet);
    }

    /// (a): expectTheSheet() of every sheet of the design, in the goldens' order.
    void expectEverySheet(const MainWindow& window)
    {
        const std::vector<Uuid> everything = offeredByTheDialog(window);
        EXPECT_EQ(everything.size(), golden().offered.size());
        for (const GoldenSvgSheet& sheet : golden().sheets)
        {
            expectTheSheet(window, everything, sheet);
        }
    }

    /// The component of @p window's design at the golden path of the offered component @p index,
    /// which has its Java class and name; null when the design has none there.
    [[nodiscard]] const RocketComponent* offeredComponent(const MainWindow& window,
                                                          std::size_t       index) const
    {
        const GoldenSvgOfferedComponent& offered = golden().offered[index];
        const Rocket&                    rocket  = window.document().getRocket();
        const RocketComponent* const     component =
            QtRocket::Test::componentAtGoldenPath(rocket, offered.path);
        if (component == nullptr || component->getName() != offered.name ||
            DocumentConfig::javaClassName(*component) != offered.javaClass)
        {
            return nullptr;
        }
        return component;
    }

    /// What the export of one component alone asked and wrote (exportedAlone()).
    struct SingleExport
    {
        /// What went wrong before a file was written, or "".
        std::string problem;
        /// The text of the file.
        std::string text;
    };

    /// What the export of @p component alone asks and writes into the file <stem>.svg, begun by
    /// @p choose, which chooses an "Export as SVG (.svg)" of the selection and returns what went
    /// wrong, a text, or "". The question must offer the design's components with exactly
    /// @p component selected, and is answered with it alone and @p options; then comes the file
    /// question, and no other.
    template <typename Choose>
    [[nodiscard]] SingleExport exportedAlone(const RocketComponent&  component,
                                             const SvgExportOptions& options, std::string_view stem,
                                             Choose choose)
    {
        const Uuid        id        = component.getId();
        const std::size_t asked     = script().prompts().size();
        const std::size_t questions = script().svgExportOptionsQuestions().size();
        script().answerSvgExportOptions(
            UserPrompts::SvgExportChoice{.options = options, .componentIds = {id}});
        const std::filesystem::path file = scriptTheFile(stem);
        if (std::string problem(choose()); !problem.empty())
        {
            return {.problem = std::move(problem), .text = {}};
        }
        // The export begins once the menu has closed: one turn of the event loop later.
        if (script().prompts().size() != asked)
        {
            return {.problem = "the export asked before its menu had closed", .text = {}};
        }
        QCoreApplication::processEvents();
        const std::vector<SvgQuestion>& all = script().svgExportOptionsQuestions();
        if (all.size() != questions + 1)
        {
            return {.problem = "no question for the options", .text = {}};
        }
        if (all.back().initialSelection != std::vector<Uuid>{id})
        {
            return {.problem = "the question does not select the component alone", .text = {}};
        }
        if (all.back().offered.size() != golden().offered.size())
        {
            return {.problem = "the question offers other components", .text = {}};
        }
        if (kindsSince(asked) != Kinds{"SVG_EXPORT_OPTIONS", "SAVE_FILE"})
        {
            return {.problem = "other questions than the options and the file", .text = {}};
        }
        Result<std::string> text = readTextFile(file);
        if (!text)
        {
            return {.problem = text.error().toString(), .text = {}};
        }
        return {.problem = {}, .text = std::move(*text)};
    }

    /// (c) for the offered component @p index of an example: selected alone in @p window's tree
    /// by a click on its row, "Export as SVG (.svg)" of the tree's popup menu; how what it asks
    /// and writes differs from the goldens' export of the component alone, or "".
    [[nodiscard]] std::string popupExportDifference(const MainWindow& window, std::size_t index,
                                                    const SvgExportOptions& options)
    {
        const RocketComponent* const component = offeredComponent(window, index);
        if (component == nullptr)
        {
            return "the design has no such component";
        }
        if (const std::string_view problem = selectAloneInTheTree(window, *component);
            !problem.empty())
        {
            return std::string(problem);
        }
        RocketActions& actions = designPanelOf(window).rocketActions();
        QAction* const item    = actions.exportSvgAction();
        // The popup as it shows for this selection (RocketActions::showContextMenu()).
        actions.prepareContextMenu();
        if (actions.contextMenu() == nullptr || !actions.contextMenu()->actions().contains(item))
        {
            return "the tree's popup menu has no Export as SVG";
        }
        const std::optional<QtRocket::Test::GoldenSvgDigest>& alone = golden().offered[index].alone;
        if (!alone.has_value())
        {
            // A component without a part: OpenRocket's export of it alone finds nothing, and
            // QtRocket's item is disabled (OpenRocket bug 191).
            return item->isEnabled() ? "the popup's item is enabled, expected no part" : "";
        }
        const SingleExport exported =
            exportedAlone(*component, options, std::format("alone-{}", index),
                          [item] { return chooseMenuItem(item, "the popup's Export as SVG"); });
        return exported.problem.empty() ? singleFileDifference(exported.text, *alone)
                                        : exported.problem;
    }

    /// (c): popupExportDifference() of every offered component of the example, in the goldens'
    /// order, each named "alone/<index> (<name>)".
    [[nodiscard]] std::vector<std::string> popupExportDifferences(const MainWindow& window)
    {
        std::vector<std::string> differences;
        const SvgExportOptions   options = optionsOf(golden().singles.value_or("dialog"));
        for (std::size_t i = 0; i < golden().offered.size(); ++i)
        {
            const std::string difference = popupExportDifference(window, i, options);
            if (!difference.empty())
            {
                differences.push_back(
                    std::format("alone/{} ({}): {}", i, golden().offered[i].name, difference));
            }
        }
        return differences;
    }

    /// The index of the first offered component of the design that is no assembly (neither the
    /// rocket nor a stage, a booster or a pod set: the Rocket's dialog has no menu); none, with a
    /// test failure, when the design has no such component.
    [[nodiscard]] std::optional<std::size_t> firstOfferedPart(const MainWindow& window) const
    {
        for (std::size_t i = 0; i < golden().offered.size(); ++i)
        {
            const RocketComponent* const component = offeredComponent(window, i);
            if (component != nullptr &&
                dynamic_cast<const ComponentAssembly*>(component) == nullptr)
            {
                return i;
            }
        }
        ADD_FAILURE() << "no offered component that is no assembly";
        return std::nullopt;
    }

    /// (d): the offered component @p index selected by a click on its row, its configuration
    /// dialog opened through Edit, "Export as SVG (.svg)" chosen in its header's menu; how what it
    /// asks and writes differs from the goldens' export of the component alone (an example) or
    /// from the core's sheet of the component alone (a synthetic design), or "". The dialog stays
    /// open over the export and is cancelled afterwards.
    [[nodiscard]] std::string dialogMenuExportDifference(const MainWindow& window,
                                                         std::size_t       index)
    {
        const RocketComponent* const component = offeredComponent(window, index);
        if (component == nullptr)
        {
            return "the design has no such component";
        }
        if (const std::string_view problem = selectAloneInTheTree(window, *component);
            !problem.empty())
        {
            return std::string(problem);
        }
        if (std::string problem =
                Gui::Test::ScenarioInput::triggerAction(window.menus().editAction(), "Edit");
            !problem.empty())
        {
            return problem;
        }
        const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
        if (dialog == nullptr)
        {
            return "Edit opened no configuration dialog";
        }
        const SvgExportOptions options = optionsOf("dialog");
        QAction* const         item    = designPanelOf(window).rocketActions().exportSvgAction();
        const SingleExport     exported =
            exportedAlone(*component, options, std::format("dialog-menu-{}", index),
                          [item] { return chooseInTheDialogsMenu(item); });
        const bool stayedOpen = ComponentConfigDialog::dialog() == dialog;
        if (stayedOpen)
        {
            dialog->configurator().cancelButton().click();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (!exported.problem.empty())
        {
            return exported.problem;
        }
        if (!stayedOpen || ComponentConfigDialog::isDialogVisible())
        {
            return "the configuration dialog did not stay open over the export, or its Cancel "
                   "did not close it";
        }
        return dialogMenuFileDifference(window, index, options, exported.text);
    }

    /// (d)'s comparison of the file @p text of the offered component @p index of @p window's
    /// design: an example's against the goldens' export of the component alone, a synthetic
    /// design's against SvgRocketPartsExporter::exportText() of the component alone.
    [[nodiscard]] std::string dialogMenuFileDifference(const MainWindow& window, std::size_t index,
                                                       const SvgExportOptions& options,
                                                       std::string_view        text) const
    {
        const std::optional<QtRocket::Test::GoldenSvgDigest>& alone = golden().offered[index].alone;
        if (alone.has_value())
        {
            return singleFileDifference(text, *alone);
        }
        if (golden().kind == GoldenSvgInputKind::EXAMPLE)
        {
            return "the goldens have no export of the component alone";
        }
        const RocketComponent* const component = offeredComponent(window, index);
        if (component == nullptr)
        {
            return "the design has no such component";
        }
        const std::vector<Uuid>   selection{component->getId()};
        const Result<std::string> sheet =
            SvgRocketPartsExporter::exportText(window.document().getRocket(), selection, options);
        if (!sheet)
        {
            return sheet.error().toString();
        }
        return text == *sheet ? "" : "the file is not the core's sheet of the component alone";
    }

private:
    QtRocket::Test::TempDir                       m_directory;
    GoldenSvgExportCase                           m_golden;
    std::unique_ptr<ExportServices>               m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<SvgExportRequests>            m_requests;
};

// ============================================================================== the list

/// The suite of the test of the list of the inputs.
using SvgExportExitGoldenInputs = Gui::Test::GuiTest;

/// The names of @p inputs whose table cannot be read or whose design file does not exist.
[[nodiscard]] std::vector<std::string> inputsWithoutADesign(
    const std::vector<SvgExportInput>& inputs)
{
    std::vector<std::string> missing;
    for (const SvgExportInput& input : inputs)
    {
        const Result<GoldenSvgExportCase> golden =
            QtRocket::Test::loadGoldenSvgExportCase(input.name);
        const std::optional<std::filesystem::path> file =
            golden ? designFileOf(*golden) : std::nullopt;
        if (!file.has_value() || !std::filesystem::is_regular_file(*file))
        {
            missing.push_back(input.name);
        }
    }
    return missing;
}

/// The number of offered components of @p inputs with an export of their own among the goldens,
/// and of those without one.
struct SingleExportCounts
{
    std::size_t withAPart    = 0;
    std::size_t withoutAPart = 0;

    [[nodiscard]] bool operator==(const SingleExportCounts&) const = default;
};

[[nodiscard]] SingleExportCounts singleExportCounts(const std::vector<SvgExportInput>& inputs)
{
    SingleExportCounts counts;
    for (const SvgExportInput& input : inputs)
    {
        for (const GoldenSvgOfferedComponent& offered : exitCaseOrFail(input.name).offered)
        {
            ++(offered.alone.has_value() ? counts.withAPart : counts.withoutAPart);
        }
    }
    return counts;
}

// The suite exports the 18 inputs of the goldens, each a design file that exists: the 16 examples,
// whose 272 offered components each have an export of their own, and the two synthetic designs.
TEST_F(SvgExportExitGoldenInputs, AreTheEighteenOfTheGoldens)
{
    const std::vector<SvgExportInput> all      = svgExportInputs(Inputs::ALL);
    const std::vector<SvgExportInput> examples = svgExportInputs(Inputs::EXAMPLES);
    EXPECT_EQ(all.size(), 18U);
    EXPECT_EQ(examples.size(), 16U);
    EXPECT_EQ(inputsWithoutADesign(all), std::vector<std::string>{});
    EXPECT_EQ(singleExportCounts(examples),
              (SingleExportCounts{.withAPart = 272, .withoutAPart = 0}));
}

// ============================================================================== the exports

/// The checks of every input: the test's parameter opened (open()).
class SvgExportExitGolden : public SvgExportExit,
                            public ::testing::WithParamInterface<SvgExportInput>
{
protected:
    /// Opens the design of the test's input.
    [[nodiscard]] MainWindow* open() { return SvgExportExit::open(GetParam().name); }
};

// (a): File > Export as > SVG with every offered component and each of the goldens' option sets
// writes OpenRocket's sheet, and stores the options.
TEST_P(SvgExportExitGolden, FileExportAsSvgWritesOpenRocketsSheets)
{
    const MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    ASSERT_FALSE(golden().sheets.empty());
    expectEverySheet(*window);
    // An export changes nothing of the design and runs nothing.
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_TRUE(executor().submittedJobs().empty());
}

// (b): the options dialog offers the components OpenRocket's offers, the Rocket first; its Cancel
// asks for no file.
TEST_P(SvgExportExitGolden, TheOptionsDialogOffersOpenRocketsComponents)
{
    const MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    const std::vector<Uuid> offered = offeredByTheDialog(*window);
    EXPECT_EQ(
        offeredComponentDifferences(window->document().getRocket(), offered, golden().offered),
        std::vector<std::string>{});
    const SvgQuestion* const question = questionNumber(1);
    ASSERT_NE(question, nullptr);
    EXPECT_EQ(question->document, &window->document());
    EXPECT_TRUE(question->options == optionsOf("dialog"));
    EXPECT_TRUE(window->document().isSaved());
}

// (d): "Export as SVG (.svg)" of the configuration dialog's menu exports the dialog's component
// alone.
TEST_P(SvgExportExitGolden, TheConfigurationDialogsMenuExportsItsComponentAlone)
{
    const MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    const std::optional<std::size_t> part = firstOfferedPart(*window);
    ASSERT_TRUE(part.has_value());
    EXPECT_EQ(dialogMenuExportDifference(*window, part.value_or(0)), "")
        << golden().offered[part.value_or(0)].name;
    EXPECT_TRUE(executor().submittedJobs().empty());
}

INSTANTIATE_TEST_SUITE_P(Inputs, SvgExportExitGolden,
                         ::testing::ValuesIn(svgExportInputs(Inputs::ALL)), svgExportInputTestName);

/// The check of the examples alone: their single exports.
class SvgExportExitGoldenSingles : public SvgExportExitGolden
{ };

// (c): "Export as SVG (.svg)" of the tree's popup menu exports each offered component alone as
// OpenRocket exports it.
TEST_P(SvgExportExitGoldenSingles, TheTreesPopupExportsEachOfferedComponentAlone)
{
    const MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    ASSERT_TRUE(golden().singles.has_value());
    EXPECT_EQ(popupExportDifferences(*window), std::vector<std::string>{});
    EXPECT_TRUE(window->document().isSaved());
    EXPECT_TRUE(executor().submittedJobs().empty());
}

INSTANTIATE_TEST_SUITE_P(Examples, SvgExportExitGoldenSingles,
                         ::testing::ValuesIn(svgExportInputs(Inputs::EXAMPLES)),
                         svgExportInputTestName);

// ============================================================================ the real dialog

/// The suite of the export through the real options dialog.
class SvgExportExitGoldenDialog : public SvgExportExit
{ };

// (a) once more for "A simple model rocket", the options and the components chosen in the real
// SVG Export Options dialog over the window: its Select All selects the offered components in
// OpenRocket's order, and its OK with the fields as they open (the preferences' defaults, the
// option set "dialog") writes the same sheet and stores those options.
TEST_F(SvgExportExitGoldenDialog, SelectAllAndOkInTheRealDialogWriteTheSameSheet)
{
    const MainWindow* const window = open("example-a-simple-model-rocket");
    ASSERT_NE(window, nullptr);
    const GoldenSvgSheet* const sheet = golden().findSheet("dialog");
    ASSERT_NE(sheet, nullptr);
    const SvgExportOptions      options = optionsOf("dialog");
    const std::size_t           asked   = script().prompts().size();
    const std::filesystem::path file    = scriptTheFile("real-dialog");
    exportPrompts().answerInTheRealDialog();
    chooseFileExportAsSvg(*window);

    // The dialog was the application's own, over this window's design, and asked the script
    // nothing: the script saw the file question alone.
    ASSERT_EQ(exportPrompts().shown().size(), 1U);
    ASSERT_EQ(exportPrompts().dialogRequests().size(), 1U);
    const SelectAllAndOk::Shown&                shown   = exportPrompts().shown().front();
    const UserPrompts::SvgExportOptionsRequest& request = exportPrompts().dialogRequests().front();
    EXPECT_EQ(shown.problem, "");
    EXPECT_EQ(shown.title, QStringLiteral("SVG Export Options"));
    EXPECT_EQ(request.document, &window->document());
    EXPECT_EQ(offeredComponentDifferences(window->document().getRocket(), request.offered,
                                          golden().offered),
              std::vector<std::string>{});
    EXPECT_EQ(shown.selected, request.offered);
    EXPECT_TRUE(shown.options == std::optional(options));
    EXPECT_EQ(kindsSince(asked), Kinds{"SAVE_FILE"});
    EXPECT_TRUE(script().svgExportOptionsQuestions().empty());

    EXPECT_EQ(exampleFileDifferences(writtenText(file), *sheet), std::vector<std::string>{});
    EXPECT_TRUE(SvgExport::storedOptions(preferences()) == options);
    EXPECT_TRUE(window->document().isSaved());
}

}  // namespace

}  // namespace QtRocket::Gui
