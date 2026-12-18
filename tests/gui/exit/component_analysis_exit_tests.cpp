// The exit suite of Milestone 7's component analysis (plan section 14.6's GUI exits,
// ComponentAnalysisExitGolden; the tests-exit scout's E1 and T7a; Milestone 7 run 4, part T1):
// OpenRocket's sixteen example designs, each opened through File > Open of a New design's window
// (exit/OpenDesignWindows.h), as a user opens it, and analysed through Tools > Component analysis
// (main/ComponentAnalysisRequests, made over the windows as app/ApplicationSession makes it: the
// windows of OpenDesignWindows serve no Tools item of their own), the dialog driven as a user
// drives it (ScenarioInput.h: the spinners typed into, the tabs, boxes and buttons clicked),
// against OpenRocket's own dialog over the same design (the gui-pins family component-analysis,
// componentanalysis/ComponentAnalysisDialogPins.h, whose numbers are the core's component analysis
// goldens', tests/data/goldens/analysis/component-analysis/) and the core's goldens themselves:
// - the dialog as it opens: its title, tabs, buttons, labels and tables' headers
//   (caDialogFactsDifferences());
// - "worst", the General tab as it opens, with Worst on: Worst is on, its wind direction is one of
//   the 360 directions getWorstCP() tries and the rocket's CP is OpenRocket's (the worst direction
//   of a design whose CP is the same in every direction is rounding noise, which no port
//   reproduces: GoldenComponentAnalysisChecks.h); where its wind direction is not OpenRocket's, the
//   user types OpenRocket's into the spinner (which turns Worst off); then the whole tab and its
//   three tables at OpenRocket's direction (caGeneralDifferences());
// - "fixed": 30, 5, 0.8 and 60 typed into the spinners in their default units (Worst off); the
//   tab and its tables;
// - the Plot / Export tab as it opens (caPlotExportDifferences()); its default plot (the preset,
//   the rocket's total CD over the default Mach range) plotted with its Plot button, against
//   OpenRocket's plot "preset" of the design (the core's ca-plots.json, compareCAPlotChart()); the
//   X axis set to the angle of attack, every variable ticked with "Select all" and exported with
//   its Export button into the test's directory: the file is the core golden's export, byte for
//   byte, and the save's file question is the only question asked (OpenRocket bug 127, fixed: no
//   "No components selected");
// - "supersonic": 45, 10, 1.5 and 120 typed on the General tab; the tab and its tables;
// - Close: the dialog goes, and the window's design view keeps the conditions the dialog set last
//   (OpenRocket keeps them, ComponentAnalysisGeneralPanel.java:546-547).
// Nothing else is asked, no Qt warning, no error report (GuiTest).
//
// The environment of the windows is that of OpenDesignsExitGolden (DesignFileEnvironment with the
// six component presets of the example designs over the bundled motors, OpenRocket's built-in
// materials, the scripted questions, the executor that never runs a job, the design view's estimate
// off). One test per design: 16 tests.

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QTabWidget>
#include <QTest>
#include <Qt>
#include <QtWidgets/qtestsupport_widgets.h>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"
#include "ManualSimulationExecutor.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/CAPlotDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisDialog.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisGeneralPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisPlotExportPanel.h"
#include "QtRocket/gui/dialogs/componentanalysis/ComponentAnalysisTableModel.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"  // IWYU pragma: keep (DesignPhysics' QPointer)
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/ComponentAnalysisRequests.h"
#include "QtRocket/gui/main/MainMenus.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/plot/CAPlot.h"
#include "QtRocket/gui/settings/GuiPreferenceKeys.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/material/BuiltinMaterials.h"
#include "QtRocket/material/MaterialStorage.h"
#include "QtRocket/motor/ThrustCurveMotorSetDatabase.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "ScriptedUserPrompts.h"
#include "TestTempDir.h"
#include "componentanalysis/ComponentAnalysisDialogPins.h"
#include "dialogs/plot/PlotDialogTestSupport.h"
#include "exit/ComponentAnalysisDialogPinChecks.h"
#include "exit/OpenDesignWindows.h"
#include "exit/OpenDesigns.h"
#include "exit/ScenarioInput.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenComponentAnalysis.h"
#include "goldens/GoldenDesign.h"
#include "plot/CAPlotGoldenChecks.h"
#include "plot/CAPlotGoldens.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::CADialogDifferences;
using Gui::Test::OpenDesign;
using QtRocket::Test::CADialogDesignPin;
using QtRocket::Test::CADialogSetPin;
using QtRocket::Test::CADialogTable;
using QtRocket::Test::DesignFileEnvironment;
namespace Input = Gui::Test::ScenarioInput;

/// The examples of OpenDesignsExitGolden's designs (the first sixteen).
[[nodiscard]] std::vector<OpenDesign> exampleDesigns()
{
    std::vector<OpenDesign> examples;
    for (const OpenDesign& design : Gui::Test::openDesigns())
    {
        if (design.source == Gui::Test::OpenDesignSource::EXAMPLE)
        {
            examples.push_back(design);
        }
    }
    return examples;
}

/// The services of the windows (OpenDesignsExitGolden's DesignServices): a DesignFileEnvironment
/// with the six component presets of the example designs over the bundled motors, OpenRocket's
/// built-in materials, the environment's presets, the scripted questions, the simulations'
/// executor that never runs a job and the design view's estimate off.
class AnalysisServices
{
public:
    explicit AnalysisServices(const ThrustCurveMotorSetDatabase& motors)
      : m_environment(DesignFileEnvironment::Presets::EXAMPLES, motors),
        m_services(m_environment.preferences(), m_materials, motors, m_environment.presets(),
                   m_environment.context(), m_prompts)
    {
        addBuiltinMaterials(m_materials);
        m_environment.preferences().putBoolean(GuiPreferenceKeys::kBackgroundFlight, false);
        m_services.setSimulationExecutor(&m_executor);
    }

    [[nodiscard]] const GuiServices&              services() const noexcept { return m_services; }
    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() noexcept { return m_prompts; }

private:
    DesignFileEnvironment               m_environment;
    MaterialStorage                     m_materials;
    Gui::Test::ScriptedUserPrompts      m_prompts;
    Gui::Test::ManualSimulationExecutor m_executor{
        Gui::Test::ManualSimulationExecutor::Mode::NEVER};
    GuiServices m_services;
};

/// The fixture: the windows of the application over AnalysisServices with the item Tools >
/// Component analysis served (ComponentAnalysisRequests), the design of the test's parameter opened
/// through File > Open of a New design's window (open()).
class ComponentAnalysisExitGolden : public Gui::Test::GuiTest,
                                    public ::testing::WithParamInterface<OpenDesign>
{
protected:
    void TearDown() override
    {
        // The requests (closing their dialog) go before the windows, the windows (with the
        // documents) before the services.
        m_requests = nullptr;
        m_windows  = nullptr;
        m_services = nullptr;
        GuiTest::TearDown();
    }

    /// Opens the design of the test through File > Open of a New design's window and returns the
    /// window it opened in; null (with a test failure) when none opened.
    MainWindow* open()
    {
        const OpenDesign& design = GetParam();
        m_services = std::make_unique<AnalysisServices>(Gui::Test::openDesignMotors(design));
        m_windows  = std::make_unique<Gui::Test::OpenDesignWindows>(m_services->services());
        m_requests = std::make_unique<ComponentAnalysisRequests>(m_windows->windows());
        return m_windows->openThroughFileOpen(design.file, m_services->prompts());
    }

    [[nodiscard]] Gui::Test::ScriptedUserPrompts& prompts() const { return m_services->prompts(); }
    [[nodiscard]] ComponentAnalysisRequests&      requests() const { return *m_requests; }

private:
    std::unique_ptr<AnalysisServices>             m_services;
    std::unique_ptr<Gui::Test::OpenDesignWindows> m_windows;
    std::unique_ptr<ComponentAnalysisRequests>    m_requests;
};

/// The contents of @p file, or nullopt.
[[nodiscard]] std::optional<std::string> fileText(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in)
    {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

/// What one test compares a design's dialog with, and what it found.
class ComponentAnalysisExitCheck
{
public:
    ComponentAnalysisExitCheck(MainWindow& window, ComponentAnalysisRequests& requests,
                               Gui::Test::ScriptedUserPrompts&                    prompts,
                               const QtRocket::Test::ComponentAnalysisDialogPins& pins,
                               const CADialogDesignPin&                           design,
                               const QtRocket::Test::GoldenCAInput&               golden)
      : m_window(&window),
        m_requests(&requests),
        m_prompts(&prompts),
        m_pins(&pins),
        m_design(&design),
        m_golden(&golden)
    {
    }

    /// The whole run (see the top of this file).
    void run()
    {
        if (!openDialog())
        {
            return;
        }
        add(Gui::Test::caDialogFactsDifferences(dialog(), m_pins->dialog));
        checkWorst();
        typeConditions("fixed", {"30", "5", "0.8", "60"});
        checkPlotExport();
        if (m_dialog.isNull())
        {
            return;
        }
        add(Input::showTab(dialog().tabs(), 0));
        typeConditions("supersonic", {"45", "10", "1.5", "120"});
        closeDialog();
    }

    [[nodiscard]] const CADialogDifferences& differences() const noexcept { return m_differences; }
    /// Whether the user typed OpenRocket's worst wind direction (QtRocket's Worst took another,
    /// equally bad one).
    [[nodiscard]] bool retypedWorst() const noexcept { return m_retypedWorst; }
    /// The values of the plot compared.
    [[nodiscard]] std::size_t plotValues() const noexcept { return m_plotValues; }

private:
    /// The dialog, which must be open (a raw pointer: GCC's -Wnull-dereference refuses QPointer's
    /// operator-> into an inline accessor).
    [[nodiscard]] ComponentAnalysisDialog& dialog() const
    {
        ComponentAnalysisDialog* const dialog = m_dialog.data();
        QTROCKET_ASSERT(dialog != nullptr);
        return *dialog;
    }

    void add(const CADialogDifferences& differences)
    {
        m_differences.insert(m_differences.end(), differences.begin(), differences.end());
    }

    void add(std::string problem)
    {
        if (!problem.empty())
        {
            m_differences.push_back(std::move(problem));
        }
    }

    /// The set named @p name of the design's pins, or null (a difference).
    [[nodiscard]] const CADialogSetPin* setPin(std::string_view name)
    {
        const CADialogSetPin* const set = m_design->set(name);
        if (set == nullptr)
        {
            add(std::format("the pins have no set {}", name));
        }
        return set;
    }

    [[nodiscard]] bool openDialog()
    {
        add(Input::triggerAction(m_window->menus().componentAnalysisAction(),
                                 "Tools > Component analysis"));
        m_dialog = m_requests->dialog();
        if (m_dialog.isNull() || !dialog().isVisible())
        {
            add("Tools > Component analysis showed no dialog");
            return false;
        }
        return true;
    }

    /// The General tab as it opens: Worst on, QtRocket's own worst direction, then everything at
    /// OpenRocket's.
    void checkWorst()
    {
        const CADialogSetPin* const pin = setPin("worst");
        if (pin == nullptr || pin->general.rows.empty())
        {
            return;
        }
        ComponentAnalysisGeneralPanel& panel = dialog().generalPanel();
        if (!panel.worstToggle().isChecked())
        {
            add("worst: Worst is off as the dialog opens");
        }
        const double theta = panel.parameters().getTheta();
        if (!QtRocket::Test::isWorstCpDirection(theta))
        {
            add(std::format("worst: the wind direction {} is none of getWorstCP()'s", theta));
        }
        checkRocketCp(panel, *pin);
        const std::string& javaTheta = pin->general.rows.front().text;
        auto* const        spinBox   = panel.findChild<UnitSpinBox*>(QStringLiteral("Theta"));
        auto* const        selector  = panel.findChild<UnitSelector*>(QStringLiteral("Theta"));
        if (spinBox == nullptr || selector == nullptr)
        {
            add("worst: no wind direction spinner");
            return;
        }
        CADialogSetPin expected = *pin;
        if (QtStrings::toUtf8(spinBox->text()) != javaTheta)
        {
            // An equally bad direction of a design whose CP is the same in every direction: the
            // user types OpenRocket's, which turns Worst off.
            m_retypedWorst = true;
            add(Input::typeValue(*spinBox, selector, pin->general.rows.front().unit, javaTheta,
                                 "Wind direction"));
            expected.general.worst = false;
        }
        add(Gui::Test::caGeneralDifferences(panel, expected));
    }

    /// The rocket's CP (the Stability table's first row) as the dialog opens is OpenRocket's.
    void checkRocketCp(const ComponentAnalysisGeneralPanel& panel, const CADialogSetPin& pin)
    {
        constexpr int                      kCpColumn = 4;
        const auto&                        rows      = pin.rows(CADialogTable::STABILITY);
        const ComponentAnalysisTableModel& model     = panel.stabilityModel();
        if (rows.empty() || model.rowCount() == 0 ||
            rows.front().texts.size() <= static_cast<std::size_t>(kCpColumn))
        {
            add("worst: no rocket's CP to compare");
            return;
        }
        const std::string shown =
            QtStrings::toUtf8(model.data(model.index(0, kCpColumn), Qt::DisplayRole).toString());
        const auto alternatives = rows.front().alternatives.find(kCpColumn);
        const bool alternative =
            alternatives != rows.front().alternatives.end() &&
            std::ranges::find(alternatives->second, shown) != alternatives->second.end();
        if (shown != rows.front().texts.at(kCpColumn) && !alternative)
        {
            add(
                std::format("worst: the rocket's CP {} at QtRocket's worst wind direction, {} at "
                            "OpenRocket's",
                            shown, rows.front().texts.at(kCpColumn)));
        }
    }

    /// Types @p values (wind direction, angle of attack, Mach number, roll rate) into the General
    /// tab's spinners in the units the pins show, then compares the tab with the set @p name.
    void typeConditions(std::string_view name, const std::vector<std::string>& values)
    {
        const CADialogSetPin* const pin = setPin(name);
        if (pin == nullptr || m_dialog.isNull() || pin->general.rows.size() != values.size())
        {
            return;
        }
        const ComponentAnalysisGeneralPanel& panel = dialog().generalPanel();
        for (std::size_t i = 0; i < values.size(); ++i)
        {
            const QtRocket::Test::CADialogConditionPin& row = pin->general.rows[i];
            auto* const spinBox  = panel.findChild<UnitSpinBox*>(QtStrings::fromUtf8(row.name));
            auto* const selector = panel.findChild<UnitSelector*>(QtStrings::fromUtf8(row.name));
            if (spinBox == nullptr || selector == nullptr)
            {
                add(std::format("{}: no spinner {}", name, row.name));
                return;
            }
            add(Input::typeValue(*spinBox, selector, row.unit, values[i], row.name));
        }
        add(Gui::Test::caGeneralDifferences(panel, *pin));
    }

    /// The Plot / Export tab: its widgets, its default plot and an export.
    void checkPlotExport()
    {
        add(Input::showTab(dialog().tabs(), 1));
        ComponentAnalysisPlotExportPanel& panel = dialog().plotExportPanel();
        add(Gui::Test::caPlotExportDifferences(panel, m_design->plotExport));
        checkPlot(panel);
        checkExport(panel);
    }

    /// The default plot (Plot) against OpenRocket's plot "preset" of the design.
    void checkPlot(const ComponentAnalysisPlotExportPanel& panel)
    {
        const Result<QtRocket::Test::GoldenCAPlotTable>& table =
            QtRocket::Test::goldenCAPlotTable();
        const QtRocket::Test::GoldenCAPlot* const golden =
            table.has_value() ? table->find(m_design->goldenInput, "preset") : nullptr;
        if (golden == nullptr)
        {
            add("no golden plot \"preset\" of the design");
            return;
        }
        add(Input::click(panel.okButton(), "Plot"));
        auto* const plotDialog = dialog().findChild<CAPlotDialog*>();
        if (plotDialog == nullptr)
        {
            add("Plot showed no plot");
            return;
        }
        const QPointer<CAPlotDialog> plot = plotDialog;
        plotDialog->plot().setReadoutHook(Gui::Test::silentReadout());
        if (!QTest::qWaitForWindowExposed(plotDialog))
        {
            add("the plot is not shown");
        }
        add(Gui::Test::compareCAPlotChart(plotDialog->plot(), *golden, m_plotValues));
        plotDialog->close();
        Input::settleAndDelete();
        if (!plot.isNull())
        {
            add("the plot dialog stayed after its close");
        }
    }

    /// The export of every variable over the angles of attack against the core golden's export.
    void checkExport(ComponentAnalysisPlotExportPanel& panel)
    {
        constexpr int kAngleOfAttack = 2;
        add(Input::chooseComboItem(panel.parameterSelector(), kAngleOfAttack, "X axis"));
        add(Input::showTab(panel.tabs(), ComponentAnalysisPlotExportPanel::kExportIndex));
        QPushButton* const selectAll = panel.exportTab().selectAllButton();
        if (selectAll == nullptr)
        {
            add("the export has no Select all");
            return;
        }
        add(Input::click(*selectAll, "Select all"));
        const std::filesystem::path file      = m_directory.resolve("analysis.csv");
        const std::size_t           questions = m_prompts->prompts().size();
        m_prompts->answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = m_directory.path(), .saveSimulationData = std::nullopt});
        add(Input::click(panel.okButton(), "Export"));
        if (m_prompts->prompts().size() != questions + 1 ||
            m_prompts->prompts().back().kind != Gui::Test::ScriptedUserPrompts::Kind::SAVE_FILE)
        {
            add(std::format("the export asked {} questions, not the file alone",
                            m_prompts->prompts().size() - questions));
        }
        const std::optional<std::string> written = fileText(file);
        if (!written.has_value())
        {
            add("the export wrote no file");
        }
        else if (*written != m_golden->csv)
        {
            add(std::format("the export differs from the golden's:\n{}\nOpenRocket's:\n{}",
                            *written, m_golden->csv));
        }
    }

    /// Close: the dialog goes, the design view keeps the supersonic conditions.
    void closeDialog()
    {
        if (m_dialog.isNull())
        {
            return;
        }
        add(Input::click(dialog().closeButton(), "Close"));
        Input::settleAndDelete();
        if (!m_dialog.isNull() || m_requests->dialog() != nullptr)
        {
            add("Close left the dialog");
        }
        const RocketPanel* const rocketPanel = m_window->componentRocketPanel();
        if (rocketPanel == nullptr)
        {
            add("no design view");
            return;
        }
        const Result<QtRocket::Test::GoldenCAManifest>& manifest =
            QtRocket::Test::goldenCAManifest();
        if (!manifest.has_value())
        {
            add(manifest.error().message);
            return;
        }
        const DesignPhysics&                      physics    = rocketPanel->physics();
        const QtRocket::Test::GoldenCAConditions& conditions = manifest->supersonic;
        if (physics.cpTheta() != conditions.theta || physics.cpAOA() != conditions.aoa ||
            physics.cpMach() != conditions.mach || physics.cpRoll() != conditions.rollRate)
        {
            add(std::format("the design view's conditions after the close: {} {} {} {}",
                            physics.cpTheta(), physics.cpAOA(), physics.cpMach(),
                            physics.cpRoll()));
        }
    }

    MainWindow*                                        m_window;
    ComponentAnalysisRequests*                         m_requests;
    Gui::Test::ScriptedUserPrompts*                    m_prompts;
    const QtRocket::Test::ComponentAnalysisDialogPins* m_pins;
    const CADialogDesignPin*                           m_design;
    const QtRocket::Test::GoldenCAInput*               m_golden;
    QtRocket::Test::TempDir                            m_directory;
    QPointer<ComponentAnalysisDialog>                  m_dialog;
    CADialogDifferences                                m_differences;
    bool                                               m_retypedWorst{false};
    std::size_t                                        m_plotValues{0};
};

TEST_P(ComponentAnalysisExitGolden, ShowsItsAnalysisAsOpenRocketDoes)
{
    const OpenDesign&                                          design = GetParam();
    const Result<QtRocket::Test::ComponentAnalysisDialogPins>& pins =
        QtRocket::Test::componentAnalysisDialogPins();
    ASSERT_TRUE(pins.has_value()) << pins.error().message;
    const CADialogDesignPin* const pin = pins->design(design.name);
    ASSERT_NE(pin, nullptr) << design.name;
    const Result<QtRocket::Test::GoldenCAInput> golden =
        QtRocket::Test::loadGoldenCAInput(pin->goldenInput);
    ASSERT_TRUE(golden.has_value()) << golden.error().message;

    MainWindow* const window = open();
    ASSERT_NE(window, nullptr);
    const std::size_t          asked = prompts().prompts().size();
    ComponentAnalysisExitCheck check(*window, requests(), prompts(), *pins, *pin, *golden);
    check.run();
    EXPECT_EQ(check.differences(), CADialogDifferences{});
    EXPECT_GT(check.plotValues(), std::size_t{400});
    RecordProperty("retypedWorst", static_cast<int>(check.retypedWorst()));
    // The export's file question alone.
    EXPECT_EQ(prompts().prompts().size(), asked + 1);
}

INSTANTIATE_TEST_SUITE_P(Examples, ComponentAnalysisExitGolden,
                         ::testing::ValuesIn(exampleDesigns()), Gui::Test::openDesignTestName);

}  // namespace

}  // namespace QtRocket::Gui
