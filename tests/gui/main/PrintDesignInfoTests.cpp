// File > Print design info of a design window (main/PrintDesignInfo, OpenRocket's
// BasicFrame.printAction() and PrintDialog.java:297-497, which no JUnit test covers): what a click
// on "Save as PDF" or "Preview & Print" prints, and every way out of it with what it leaves on the
// disk, in the dialog and in the design. What is on the pages is looked at in the plan each PDF is
// made of (PrintDesignInfo::PlanObserver), the PDF's structure in the file (PdfReadback); what a
// template and a report hold is the area print's (PrintTemplatesPagesGolden,
// PrintReportPagesGolden) and the core's. Two OpenRocket bugs are fixed in the flow, 250 and 252,
// each pinned here where a test names it. "Update simulation data" (DesignReport.java:626-696) runs
// the outdated simulations of "A simple model rocket" #1 and of copies of it only, and so do the
// analyses of the Monte Carlo report (PrintDialog.java:332-380, bug 244), two or three runs each;
// the analyses' own tests are MonteCarloReportRunDialogTests.

#include "QtRocket/gui/main/PrintDesignInfo.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <QCheckBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QLineEdit>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "ManualSimulationExecutor.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/configdialog/RocketComponentConfig.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportTableModel.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
#include "QtRocket/gui/dialogs/simulation/MonteCarloTableView.h"
#include "QtRocket/gui/dialogs/simulation/SimulationRunDialog.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/OpenRocketClipboard.h"
#include "QtRocket/gui/main/WindowManager.h"
#include "QtRocket/gui/print/PdfDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/gui/settings/PrintSettingsPreferences.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/SimulationDialogs.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/logging/SimulationAbort.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReportFigure.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/PageSize.h"
#include "QtRocket/print/PaperOrientation.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/NoseCone.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/FlightData.h"
#include "QtRocket/simulation/FlightDataBranch.h"
#include "QtRocket/simulation/FlightEvent.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/SimulationOptions.h"
#include "QtRocket/simulation/extension/SimulationExtension.h"
#include "QtRocket/simulation/extension/example/RollControl.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "RecordingGuardHook.h"
#include "RecordingSimulationDialogs.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
#include "dialogs/print/MonteCarloReportOptionsPins.h"
#include "dialogs/simulation/EndingExtension.h"
#include "dialogs/simulation/FaultyExecutor.h"
#include "figure/RecordingPaintDevice.h"
#include "file/DesignFileEnvironment.h"
#include "goldens/GoldenExamples.h"
#include "main/PrintDialogWatch.h"
#include "print/DesignReportTestSupport.h"
#include "print/PdfReadback.h"
#include "print/PrintPageChecks.h"
#include "print/PrintedDesignState.h"
#include "simulation/SimulationStatusSupport.h"
#include "tree/ProbeDesign.h"
#include "util/MarkingTranslator.h"

namespace QtRocket::Gui
{

namespace
{

using Gui::Test::NextModalDialog;
using Gui::Test::PdfReadback;
using Gui::Test::ProbeDesign;
using Gui::Test::RunFailure;
using Gui::Test::ScriptedUserPrompts;
using Kinds      = std::vector<std::string_view>;
using RunAnswer  = UserPrompts::RunSimulationsAnswer;
using RunRequest = UserPrompts::RunSimulationsRequest;

/// The default paper the tests give the dialog: neither A4 nor Letter, the ones a machine has.
constexpr PaperSize kDefaultPaper = PaperSize::LEGAL;

/// The name of the design's rocket, the PDF's title: not all of it is Latin-1.
constexpr std::string_view kRocketName = "Prob\303\251 \342\200\231s";

/// The kinds of @p prompts' questions and messages, in order, by name.
[[nodiscard]] Kinds promptKinds(const ScriptedUserPrompts& prompts)
{
    Kinds kinds;
    for (const ScriptedUserPrompts::Prompt& prompt : prompts.prompts())
    {
        kinds.push_back(ScriptedUserPrompts::kindName(prompt.kind));
    }
    return kinds;
}

/// What a message showed: its title, its severity and its lines.
[[nodiscard]] QStringList messageOf(const ScriptedUserPrompts::Prompt& prompt)
{
    EXPECT_EQ(prompt.kind, ScriptedUserPrompts::Kind::MESSAGE);
    return QStringList{prompt.title} + prompt.texts;
}

/// "Error writing file" with @p reason (FileHelper.errorWriting()).
[[nodiscard]] QStringList writingFailed(const Error& reason)
{
    return {QStringLiteral("Error writing file"), QStringLiteral("ERROR"),
            QStringLiteral("An error occurred while writing to the file:"),
            QtStrings::fromUtf8(reason.message)};
}

/// "Unable to open preview" of @p severity with @p reasons and, when @p advice, the advice to use
/// "Save as PDF".
[[nodiscard]] QStringList previewFailed(const QString& severity, const QStringList& reasons,
                                        bool advice)
{
    QStringList lines{QStringLiteral("Unable to open preview"), severity,
                      QStringLiteral("Unable to open PDF preview.")};
    lines += reasons;
    if (advice)
    {
        lines += QStringLiteral("Please use the \"Save as PDF\" option instead.");
    }
    return lines;
}

/// The files of @p directory, in the order of their names; none for a directory that is not there.
[[nodiscard]] std::vector<std::filesystem::path> filesOf(const std::filesystem::path& directory)
{
    std::vector<std::filesystem::path> files;
    std::error_code                    ignored;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(directory, ignored))
    {
        files.push_back(entry.path());
    }
    std::ranges::sort(files);
    return files;
}

/// The PDF of the file @p file, read back; nullopt, with a test failure, when it is none.
[[nodiscard]] std::optional<PdfReadback> readPdf(const std::filesystem::path& file)
{
    const Result<std::vector<std::byte>> bytes = readFile(file);
    if (!bytes.has_value())
    {
        ADD_FAILURE() << bytes.error().message;
        return std::nullopt;
    }
    Result<PdfReadback> pdf = PdfReadback::read(*bytes);
    if (!pdf.has_value())
    {
        ADD_FAILURE() << pdf.error().message;
        return std::nullopt;
    }
    return std::move(*pdf);
}

/// Success when @p file is a whole PDF of @p plan: as many pages, each of the plan's size, and the
/// title @p title.
[[nodiscard]] ::testing::AssertionResult isPdfOf(const std::filesystem::path& file,
                                                 const TemplatePrintPlan&     plan,
                                                 std::string_view             title)
{
    const std::optional<PdfReadback> pdf = readPdf(file);
    if (!pdf.has_value())
    {
        return ::testing::AssertionFailure() << "no PDF";
    }
    if (pdf->title() != QtStrings::fromUtf8(title))
    {
        return ::testing::AssertionFailure() << "the title " << QtStrings::toUtf8(pdf->title());
    }
    // A plan without a page gives a blank one.
    const std::size_t pages = std::max<std::size_t>(plan.getPageCount(), 1);
    if (std::cmp_not_equal(pdf->pageCount(), pages))
    {
        return ::testing::AssertionFailure() << pdf->pageCount() << " pages, not " << pages;
    }
    const PageSize&        size = plan.getPageSize();
    const PdfReadback::Box expected{0.0, 0.0, static_cast<double>(size.width),
                                    static_cast<double>(size.height)};
    for (int page = 0; page < pdf->pageCount(); ++page)
    {
        if (pdf->mediaBox(page) != expected)
        {
            return ::testing::AssertionFailure() << "page " << page << " has another size";
        }
    }
    return ::testing::AssertionSuccess();
}

/// Ticks the kinds @p kinds of @p dialog, a design's of one stage, and no other, as clicks on the
/// boxes do.
void tickOnly(const PrintDialog& dialog, std::initializer_list<PrintableKind> kinds)
{
    PrintTreeModel&   model = dialog.shownModel();
    const QModelIndex root  = model.index(0, 0);
    EXPECT_TRUE(model.setData(root, static_cast<int>(Qt::Unchecked), Qt::CheckStateRole));
    for (int row = 0; row < model.rowCount(root); ++row)
    {
        const QModelIndex                  index = model.index(row, 0, root);
        const std::optional<PrintableKind> kind  = model.kindOf(index);
        if (kind.has_value() && std::ranges::find(kinds, *kind) != kinds.end())
        {
            EXPECT_TRUE(model.setData(index, static_cast<int>(Qt::Checked), Qt::CheckStateRole));
        }
    }
    EXPECT_EQ(model.selection().entries().size(), kinds.size());
}

/// The kinds that have a section in @p plan.
[[nodiscard]] std::vector<PrintableKind> sectionsOf(const TemplatePrintPlan& plan)
{
    std::vector<PrintableKind> kinds;
    for (const TemplatePrintPlan::Section& section : plan.getSections())
    {
        if (section.item.has_value())
        {
            kinds.push_back(*section.item);
        }
    }
    return kinds;
}

/// The angle the design report's figure of @p plan is turned by; a NaN, with a test failure, when
/// @p plan has no design report.
[[nodiscard]] double reportRotationOf(const TemplatePrintPlan& plan)
{
    const std::optional<DesignReportFigure>& figure = plan.designReportFigure();
    if (!figure.has_value())
    {
        ADD_FAILURE() << "no design report";
        return std::numeric_limits<double>::quiet_NaN();
    }
    return figure->rotation();
}

/// The texts on the pages of @p plan, in the order they are drawn.
[[nodiscard]] std::vector<std::string> textsOn(const TemplatePrintPlan& plan)
{
    std::vector<std::string> texts;
    for (const TemplatePrintPlan::Page* const page : plan.getPages())
    {
        std::ranges::move(
            QtRocket::Test::designReportTextsOf(std::span<const PrintItem>{page->items}),
            std::back_inserter(texts));
    }
    return texts;
}

/// Whether @p text is on a page of @p plan.
[[nodiscard]] bool showsText(const TemplatePrintPlan& plan, std::string_view text)
{
    const std::vector<std::string> texts = textsOn(plan);
    return std::ranges::find(texts, text) != texts.end();
}

/// Whether a text on a page of @p plan holds @p part.
[[nodiscard]] bool showsTextWith(const TemplatePrintPlan& plan, std::string_view part)
{
    return std::ranges::any_of(textsOn(plan),
                               [part](const std::string& text) { return text.contains(part); });
}

/// Whether a FILL of the colour @p color is drawn on a page of @p plan.
[[nodiscard]] bool fillsWith(const TemplatePrintPlan& plan, const Color& color)
{
    return std::ranges::any_of(
        plan.getPages(), [&plan, &color](const TemplatePrintPlan::Page* page) {
            return std::ranges::any_of(
                page->placements, [&plan, &color](const TemplatePrintPlan::Placement& placement) {
                    return std::ranges::any_of(
                        plan.drawingOf(placement), [&color](const PrintItem& item) {
                            return item.kind() == PrintItem::Kind::FILL && item.color() == color;
                        });
                });
        });
}

/// The questions and messages of the script, each checked to be asked over the open print dialog
/// and never under a wait cursor, and something of the test's done while one of them is open, as
/// another window's event may.
class DialogPrompts final : public Gui::Test::ForwardingUserPrompts
{
public:
    /// What is open when the test acts.
    enum class During
    {
        FILE,
        OVERWRITE,
        RUN,
        MESSAGE,
        MONTE_CARLO_RUNS,
    };

    explicit DialogPrompts(UserPrompts& delegate) : ForwardingUserPrompts(delegate) { }

    /// Does @p act once, while the next question of @p question is open.
    void actDuring(During question, std::function<void()> act)
    {
        m_during = question;
        m_act    = std::move(act);
    }

    [[nodiscard]] std::optional<SaveFileAnswer> askSaveFile(QWidget*               parent,
                                                            const SaveFileRequest& request) override
    {
        check(parent);
        std::optional<SaveFileAnswer> answer = delegate().askSaveFile(parent, request);
        act(During::FILE);
        return answer;
    }

    [[nodiscard]] bool askOverwrite(QWidget* parent, const QString& fileName) override
    {
        check(parent);
        const bool answer = delegate().askOverwrite(parent, fileName);
        act(During::OVERWRITE);
        return answer;
    }

    /// Also notes the pauses of the window's estimate of the flight while the runs last
    /// (pausesDuringRuns()), and checks that the request can take simulations out of its hands.
    [[nodiscard]] RunSimulationsAnswer runSimulations(QWidget*                     parent,
                                                      const RunSimulationsRequest& request) override
    {
        check(parent);
        const auto* const window = qobject_cast<const MainWindow*>(request.window);
        m_pauses.push_back(window != nullptr ? window->backgroundRunPauses() : -1);
        EXPECT_TRUE(request.cancelBackgroundRuns);
        const RunSimulationsAnswer answer = delegate().runSimulations(parent, request);
        act(During::RUN);
        return answer;
    }

    [[nodiscard]] MonteCarloRunsChoice askMonteCarloRuns(
        QWidget* parent, const MonteCarloRunsRequest& request) override
    {
        check(parent);
        const MonteCarloRunsChoice choice = delegate().askMonteCarloRuns(parent, request);
        act(During::MONTE_CARLO_RUNS);
        return choice;
    }

    /// MainWindow::backgroundRunPauses() of the window of every run so far, as the run began.
    [[nodiscard]] const std::vector<int>& pausesDuringRuns() const noexcept { return m_pauses; }

    void showMessage(QWidget* parent, const Message& message) override
    {
        check(parent);
        delegate().showMessage(parent, message);
        act(During::MESSAGE);
    }

private:
    static void check(const QWidget* parent)
    {
        const auto* const dialog = qobject_cast<const PrintDialog*>(parent);
        EXPECT_TRUE(dialog != nullptr && dialog->isVisible());
        EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
    }

    void act(During question)
    {
        if (m_act && question == m_during)
        {
            std::exchange(m_act, {})();
        }
    }

    During                m_during{During::FILE};
    std::function<void()> m_act;
    std::vector<int>      m_pauses;
};

/// What became of the print dialog after what a user did in it.
enum class DialogAfter
{
    OPEN,    ///< it waits for the next click (the fixture then presses Cancel)
    CLOSED,  ///< it closed: the output was made
    GONE,    ///< it was destroyed, with its window
};

/// What a user does in the question which simulations the Monte Carlo report holds.
using ReportChoice = std::function<void(MonteCarloReportOptionsDialog& options)>;

/// OK with the simulations it ticks when it opens: every one that has settings.
void takeThoseConfigured(const MonteCarloReportOptionsDialog& options)
{
    options.okButton().click();
}

/// OK without the simulation of the row @p row.
[[nodiscard]] ReportChoice takeAllBut(int row)
{
    return [row](const MonteCarloReportOptionsDialog& options) {
        MonteCarloReportTableModel& model = options.model();
        EXPECT_TRUE(model.setData(model.index(row, MonteCarloReportTableModel::kIncludeColumn),
                                  static_cast<int>(Qt::Unchecked), Qt::CheckStateRole));
        options.okButton().click();
    };
}

/// Clicks @p button, an output button of the print dialog with the Monte Carlo report ticked, and
/// does @p choose in the question that comes at once.
void clickAndChoose(QPushButton& button, const ReportChoice& choose)
{
    const NextModalDialog options([&choose](QWidget& widget) {
        auto* const dialog = qobject_cast<MonteCarloReportOptionsDialog*>(&widget);
        ASSERT_NE(dialog, nullptr) << widget.objectName().toStdString();
        choose(*dialog);
    });
    button.click();
}

/// A window of a window manager on the probes' design with one stage (ProbeDesign: the stage
/// "Sustainer" with NC, BT1 holding IT with EB, CR1 and Fins, and BT2 holding Chute; no
/// transition), its rocket named kRocketName, over test services whose prompts the test scripts,
/// and a directory for the files. The fixture of the tests that open the configuration dialog
/// (ConfigDialogTest), as one of these does.
class PrintDesignInfoTest : public Gui::Test::ConfigDialogTest
{
protected:
    void SetUp() override
    {
        ConfigDialogTest::SetUp();
        m_manager = std::make_unique<WindowManager>(m_services.services(), m_clipboard,
                                                    WindowManager::LastWindowBehaviour::EXIT);
    }

    void TearDown() override
    {
        m_manager = nullptr;
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        ConfigDialogTest::TearDown();
    }

    /// Opens the window; its design is of the file @p file when one is given.
    [[nodiscard]] MainWindow& open(const std::filesystem::path& file = {})
    {
        std::unique_ptr<OpenRocketDocument> document =
            ProbeDesign::makeDocument(ProbeDesign::Booster::NONE);
        document->getRocket().setName(kRocketName);
        if (!file.empty())
        {
            document->setFile(file);
        }
        return open(std::move(document));
    }

    /// Opens a window on @p document.
    [[nodiscard]] MainWindow& open(std::unique_ptr<OpenRocketDocument> document)
    {
        return m_manager->addDocument(std::move(document));
    }

    /// Shows the dialog of @p window (PrintDesignInfo::show()) for a user who does @p user in it,
    /// and says what became of it; an open one is then left with Cancel. The services are the
    /// test's (services()) with the prompts dialogPrompts().
    [[nodiscard]] DialogAfter show(MainWindow&                              window,
                                   const std::function<void(PrintDialog&)>& user)
    {
        auto                  after = DialogAfter::GONE;
        const NextModalDialog acting([&user, &after](QWidget& widget) {
            auto* const dialog = qobject_cast<PrintDialog*>(&widget);
            ASSERT_NE(dialog, nullptr);
            const QPointer<PrintDialog> alive(dialog);
            user(*dialog);
            if (alive.isNull())
            {
                return;
            }
            after = dialog->isVisible() ? DialogAfter::OPEN : DialogAfter::CLOSED;
            dialog->cancelButton().click();
        });
        PrintDesignInfo::show(window, m_usedServices.withPrompts(m_dialogPrompts), kDefaultPaper,
                              [this](const std::shared_ptr<const TemplatePrintPlan>& plan) {
                                  // The pages are laid out and painted under a wait cursor.
                                  EXPECT_NE(QGuiApplication::overrideCursor(), nullptr);
                                  m_plans.push_back(plan);
                              });
        EXPECT_TRUE(acting.acted());
        EXPECT_EQ(QGuiApplication::overrideCursor(), nullptr);
        return after;
    }

    /// show() for a user who presses "Save as PDF" at once.
    [[nodiscard]] DialogAfter saveAsPdf(MainWindow& window)
    {
        return show(window, [](PrintDialog& dialog) { dialog.saveAsPdfButton().click(); });
    }

    /// show() for a user who presses "Preview & Print" at once.
    [[nodiscard]] DialogAfter preview(MainWindow& window)
    {
        return show(window, [](PrintDialog& dialog) { dialog.previewButton().click(); });
    }

    /// Opens a window on "A simple model rocket" with its first @p simulations simulations alone,
    /// whose flight data is up to date. Only the first of them, and copies of it, may be flown
    /// (CLAUDE.md).
    [[nodiscard]] MainWindow& openExample(std::size_t simulations = 1)
    {
        std::unique_ptr<OpenRocketDocument> design = loadExample("A simple model rocket.ork");
        while (design->getSimulationCount() > simulations)
        {
            static_cast<void>(design->removeSimulation(design->getSimulationCount() - 1));
        }
        for (const std::shared_ptr<Simulation>& simulation : design->getSimulations())
        {
            EXPECT_TRUE(Simulation::isStatusUpToDate(simulation->getStatus()));
        }
        return open(std::move(design));
    }

    /// The design of the example @p name, loaded and settled.
    [[nodiscard]] static std::unique_ptr<OpenRocketDocument> loadExample(std::string_view name)
    {
        // An environment that outlives the window: a run reads the preferences the simulations
        // were loaded with.
        const QtRocket::Test::GoldenExample* const example =
            QtRocket::Test::findGoldenExample(name);
        QTROCKET_ASSERT(example != nullptr);
        Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(
            *example, QtRocket::Test::ExampleSource::ORIGINAL,
            QtRocket::Test::DesignFileEnvironment::Presets::NONE);
        QTROCKET_ASSERT(loaded.has_value());
        return std::move(loaded->document);
    }

    /// openExample() with @p simulations simulations, each with landing-dispersion settings: of 2
    /// runs the first, 3 the second, ...
    [[nodiscard]] MainWindow& openConfiguredExample(std::size_t simulations)
    {
        MainWindow& window = openExample(simulations);
        int         runs   = 2;
        for (const std::shared_ptr<Simulation>& simulation : window.document().getSimulations())
        {
            simulation->setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(runs));
            ++runs;
        }
        return window;
    }

    /// Gives the simulation @p index of @p window's design, which openConfiguredExample() made, a
    /// result for its settings that was not flown, in the window's cache.
    static void giveAResult(MainWindow& window, std::size_t index)
    {
        window.landingDispersionCache().put(
            window.document().getSimulation(index),
            Gui::Test::monteCarloReportResult(static_cast<int>(index) + 2));
    }

    /// Whether the cache of @p window has a result of the simulation @p index for its settings.
    [[nodiscard]] static bool hasAResult(MainWindow& window, std::size_t index)
    {
        const Simulation& simulation = *window.document().getSimulation(index);
        return window.landingDispersionCache().get(
                   simulation, simulation.getLandingDispersionSettings()) != nullptr;
    }

    /// show() for a user who ticks the Monte Carlo report alone, presses "Save as PDF" and does
    /// @p choose in the question which simulations the report holds.
    [[nodiscard]] DialogAfter saveTheMonteCarloReport(MainWindow&         window,
                                                      const ReportChoice& choose)
    {
        return show(window, [&choose](PrintDialog& dialog) {
            tickOnly(dialog, {PrintableKind::MONTE_CARLO_REPORT});
            clickAndChoose(dialog.saveAsPdfButton(), choose);
        });
    }

    /// Has the user run the missing analyses at the next question about them, and do @p act in
    /// their run dialog; the trajectories fly when @p act says (flyTheAnalyses()).
    void runTheAnalyses(std::function<void(MonteCarloReportRunDialog&)> act)
    {
        testServices().executor().setMode(Gui::Test::ManualSimulationExecutor::Mode::STEPPED);
        prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
        // The run dialog is the next one after the answer.
        m_inTheRunDialog = std::move(act);
        m_dialogPrompts.actDuring(DialogPrompts::During::MONTE_CARLO_RUNS, [this] {
            m_duringTheAnalyses = std::make_unique<const NextModalDialog>(
                [this](QWidget& widget) { useTheRunDialog(widget); });
        });
    }

    /// Flies the trajectories of the run dialog's analyses, one analysis after another, until it
    /// has none left or has closed.
    void flyTheAnalyses()
    {
        // The next analysis starts in a turn of the event loop of its own.
        QCoreApplication::processEvents();
        while (testServices().executor().runAll() > 0)
        {
            QCoreApplication::processEvents();
        }
    }

    /// runTheAnalyses() to their end.
    void runTheAnalyses()
    {
        runTheAnalyses([this](const MonteCarloReportRunDialog& /*run*/) { flyTheAnalyses(); });
    }

    /// runTheAnalyses() for a user who cancels the second one.
    void runTheAnalysesButCancelTheSecond()
    {
        runTheAnalyses([this](const MonteCarloReportRunDialog& run) {
            QCoreApplication::processEvents();
            EXPECT_GT(testServices().executor().runAll(), 0U);
            QCoreApplication::processEvents();
            run.cancelButton().click();
            testServices().executor().runAll();
        });
    }

    /// The pauses of the window's estimate of the flight in the run dialog of each analyses so
    /// far, as it opened.
    [[nodiscard]] const std::vector<int>& pausesDuringAnalyses() const noexcept
    {
        return m_analysesPauses;
    }

    /// show() for a user who ticks the design report alone and presses "Save as PDF".
    [[nodiscard]] DialogAfter saveTheReport(MainWindow& window)
    {
        return show(window, [](PrintDialog& dialog) {
            tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
            dialog.saveAsPdfButton().click();
        });
    }

    /// Expects @p dialog to be open still, no plan to have been made, and @p file to be as it was.
    void expectNothingWritten(const PrintDialog& dialog, const std::filesystem::path& file)
    {
        EXPECT_TRUE(dialog.isVisible());
        EXPECT_EQ(readTextFile(file).value_or(""), "kept");
        EXPECT_TRUE(plans().empty());
    }

    /// The run question asked last; a test failure and an empty one when there was none.
    [[nodiscard]] ScriptedUserPrompts::RunSimulationsQuestion theLastRun()
    {
        if (prompts().runSimulationsQuestions().empty())
        {
            ADD_FAILURE() << "no simulation was run";
            return {};
        }
        return prompts().runSimulationsQuestions().back();
    }

    /// The plans of the outputs so far.
    [[nodiscard]] const std::vector<std::shared_ptr<const TemplatePrintPlan>>& plans()
        const noexcept
    {
        return m_plans;
    }

    /// The plan of the one output so far; null, with a test failure, for another number of them.
    [[nodiscard]] const TemplatePrintPlan* thePlan() const
    {
        if (m_plans.size() != 1)
        {
            ADD_FAILURE() << m_plans.size() << " plans";
            return nullptr;
        }
        return m_plans.front().get();
    }

    /// Whether @p plan's pages are, drawing call for drawing call, those of @p selection of
    /// @p window's design with the figure turned by @p rotation, on the default settings.
    [[nodiscard]] bool hasThePagesOf(const TemplatePrintPlan& plan, const MainWindow& window,
                                     const PrintSelection& selection, double rotation)
    {
        const Result<TemplatePrintPlan> expected = PrintDesignInfo::planOf(
            window.document(), rotation, preferences(), selection, PrintSettings(kDefaultPaper));
        const PdfFonts* const fonts = Gui::Test::printedFonts();
        if (!expected.has_value() || fonts == nullptr)
        {
            ADD_FAILURE() << "no plan to compare with";
            return false;
        }
        const Rocket& rocket = window.document().getRocket();
        const auto    pages  = Gui::Test::paintedPages(
            plan,
            PrintPagePainter(*fonts, PrintPagePainter::picturesOf(plan, rocket, preferences())));
        const auto expectedPages = Gui::Test::paintedPages(
            *expected, PrintPagePainter(
                           *fonts, PrintPagePainter::picturesOf(*expected, rocket, preferences())));
        return std::ranges::equal(
            pages, expectedPages,
            [](const std::vector<Gui::Test::RecordedPaint>& page,
               const std::vector<Gui::Test::RecordedPaint>& expectedPage) {
                return Gui::Test::firstRecordDifference(page, expectedPage).empty();
            });
    }

    /// Scripts the file dialog's answer: @p file, in the directory of the test.
    void chooseFile(const std::filesystem::path& file)
    {
        prompts().answerSaveFile(UserPrompts::SaveFileAnswer{
            .file = file, .directory = m_directory.path(), .saveSimulationData = std::nullopt});
    }

    /// The one file question asked so far; a test failure and an empty one otherwise.
    [[nodiscard]] UserPrompts::SaveFileRequest theFileQuestion()
    {
        if (prompts().saveFileRequests().size() != 1)
        {
            ADD_FAILURE() << prompts().saveFileRequests().size() << " file questions";
            return {};
        }
        return prompts().saveFileRequests().front();
    }

    /// The files of QtRocket's temporary directory.
    [[nodiscard]] std::vector<std::filesystem::path> temporaryFiles()
    {
        return filesOf(m_services.temporaryFiles().directory().value_or(std::filesystem::path()));
    }

    /// Closes @p window as its close button does (its design saved, so that nothing is asked):
    /// hidden and to be deleted (MainWindow::isClosed()).
    void close(MainWindow& window)
    {
        window.document().setSaved(true);
        EXPECT_TRUE(m_manager->close(window));
    }

    /// Destroys @p window at once, with the dialogs over it, as when QtRocket ends.
    void destroy(MainWindow& window)
    {
        const QPointer<MainWindow> alive(&window);
        m_manager = nullptr;
        EXPECT_TRUE(alive.isNull());
    }

    /// close() of @p window while the next question of @p question is open.
    void closeDuring(DialogPrompts::During question, MainWindow& window)
    {
        m_dialogPrompts.actDuring(question, [this, &window] { close(window); });
    }

    /// destroy() of @p window while the next question of @p question is open.
    void destroyDuring(DialogPrompts::During question, MainWindow& window)
    {
        m_dialogPrompts.actDuring(question, [this, &window] { destroy(window); });
    }

    /// Makes @p window's nose cone so long that its template needs more pages than a print may
    /// have.
    static void makeTheNoseConeEndless(MainWindow& window)
    {
        auto* const nose =
            dynamic_cast<NoseCone*>(&ProbeDesign::find(window.document().getRocket(), "NC"));
        ASSERT_NE(nose, nullptr);
        nose->setLength(5000.0);
        nose->setAftRadius(0.5);
    }

    /// Why @p window's design as makeTheNoseConeEndless() left it is not printed.
    [[nodiscard]] Error theEndlessNoseConesError(const MainWindow& window)
    {
        PrintSelection selection;
        selection.add(std::nullopt, PrintableKind::NOSE_CONE_TEMPLATE);
        const Result<TemplatePrintPlan> plan = PrintDesignInfo::planOf(
            window.document(), 0.0, preferences(), selection, PrintSettings(kDefaultPaper));
        if (plan.has_value())
        {
            ADD_FAILURE() << "the nose cone is printed";
            return {};
        }
        EXPECT_FALSE(plan.error().message.empty());
        return plan.error();
    }

    [[nodiscard]] ScriptedUserPrompts& prompts() noexcept { return m_services.prompts(); }
    [[nodiscard]] DialogPrompts&       dialogPrompts() noexcept { return m_dialogPrompts; }
    [[nodiscard]] InMemoryPreferences& preferences() noexcept { return m_services.preferences(); }
    [[nodiscard]] Gui::Test::TestGuiServices& testServices() noexcept { return m_services; }
    /// The services the dialog is shown with, which a test may take something from.
    [[nodiscard]] GuiServices&                   usedServices() noexcept { return m_usedServices; }
    [[nodiscard]] const QtRocket::Test::TempDir& directory() const noexcept { return m_directory; }

private:
    /// Notes the pauses of the estimate of the window below the print dialog that @p widget, the
    /// run dialog of the analyses, is over (pausesDuringAnalyses()), and does in it what
    /// runTheAnalyses() was given.
    void useTheRunDialog(QWidget& widget)
    {
        auto* const run = qobject_cast<MonteCarloReportRunDialog*>(&widget);
        ASSERT_NE(run, nullptr) << widget.objectName().toStdString();
        const auto* const dialog = qobject_cast<const PrintDialog*>(run->parentWidget());
        ASSERT_NE(dialog, nullptr);
        const auto* const window = qobject_cast<const MainWindow*>(dialog->parentWidget());
        ASSERT_NE(window, nullptr);
        m_analysesPauses.push_back(window->backgroundRunPauses());
        m_inTheRunDialog(*run);
    }

    Gui::Test::ConfigDialogServices                       m_services;
    GuiServices                                           m_usedServices{m_services.services()};
    DialogPrompts                                         m_dialogPrompts{m_services.prompts()};
    OpenRocketClipboard                                   m_clipboard;
    QtRocket::Test::TempDir                               m_directory;
    std::vector<std::shared_ptr<const TemplatePrintPlan>> m_plans;
    std::unique_ptr<const NextModalDialog>                m_duringTheAnalyses;
    std::function<void(MonteCarloReportRunDialog&)>       m_inTheRunDialog;
    std::vector<int>                                      m_analysesPauses;
    std::unique_ptr<WindowManager>                        m_manager;
};

/// The figure of @p window's design view.
[[nodiscard]] RocketFigure& figureOf(const MainWindow& window)
{
    const RocketPanel* const panel = window.componentRocketPanel();
    QTROCKET_ASSERT(panel != nullptr);
    return panel->figure();
}

// ------------------------------------------------------------------------- what is printed

TEST_F(PrintDesignInfoTest, PrintsWhatIsTickedOnTheDefaultPaper)
{
    MainWindow&    window = open();
    PrintSelection selection;
    chooseFile(directory().resolve("design.pdf"));
    EXPECT_EQ(show(window,
                   [&selection](PrintDialog& dialog) {
                       selection = dialog.shownModel().selection();
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    // No settings are stored: the paper is the default one the dialog was given.
    EXPECT_EQ(plan->getPageSize(), PrintSettings(kDefaultPaper).getPageSize());
    EXPECT_EQ(sectionsOf(*plan).size(), selection.entries().size());
    EXPECT_TRUE(hasThePagesOf(*plan, window, selection, 0.0));
}

TEST_F(PrintDesignInfoTest, TheReportsFigureIsTurnedAsTheDesignViewsWasWhenTheItemWasChosen)
{
    // BasicFrame.printAction(): rocketpanel.getFigure().getRotation(), once.
    constexpr double kAngle = 0.7;
    MainWindow&      window = open();
    figureOf(window).setRotation(kAngle);
    PrintSelection selection;
    chooseFile(directory().resolve("design.pdf"));
    EXPECT_EQ(show(window,
                   [&selection, &window](PrintDialog& dialog) {
                       figureOf(window).setRotation(1.3);
                       tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
                       selection = dialog.shownModel().selection();
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(reportRotationOf(*plan), kAngle);
    EXPECT_TRUE(hasThePagesOf(*plan, window, selection, kAngle));
    EXPECT_FALSE(hasThePagesOf(*plan, window, selection, 0.0));
}

TEST_F(PrintDesignInfoTest, TheTopViewsQuarterTurnIsNotTheReports)
{
    // RocketFigure.getRotation() is the rotation without the top view's own.
    constexpr double kAngle = 0.25;
    MainWindow&      window = open();
    figureOf(window).setRotation(kAngle);
    window.componentRocketPanel()->setViewType(FigureView::TOP);
    chooseFile(directory().resolve("design.pdf"));
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(reportRotationOf(*plan), kAngle);
}

TEST_F(PrintDesignInfoTest, AnUntickedItemIsNotPrinted)
{
    MainWindow& window = open();
    chooseFile(directory().resolve("templates.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog,
                                {PrintableKind::NOSE_CONE_TEMPLATE, PrintableKind::FIN_TEMPLATE});
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(sectionsOf(*plan),
              (std::vector{PrintableKind::NOSE_CONE_TEMPLATE, PrintableKind::FIN_TEMPLATE}));
    EXPECT_FALSE(plan->designReportFigure().has_value());
}

TEST_F(PrintDesignInfoTest, TheStoredSettingsAreThePrints)
{
    constexpr Color kFill(12, 200, 34);
    PrintSettings   settings(PaperSize::A3);
    settings.setPaperOrientation(PaperOrientation::LANDSCAPE);
    settings.setTemplateFillColor(kFill);
    PrintSettingsPreferences::store(preferences(), settings);
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("fins.pdf");
    chooseFile(file);
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::FIN_TEMPLATE});
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(plan->getPageSize(), settings.getPageSize());
    EXPECT_TRUE(fillsWith(*plan, kFill));
    EXPECT_FALSE(fillsWith(*plan, PrintSettings::kDefaultTemplateFillColor));
    EXPECT_TRUE(isPdfOf(file, *plan, kRocketName));
}

TEST_F(PrintDesignInfoTest, AMonteCarloReportWithoutResultsSaysSo)
{
    // The one simulation it was to hold has none, and its analysis is not run.
    MainWindow& window = openConfiguredExample(1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(sectionsOf(*plan), std::vector{PrintableKind::MONTE_CARLO_REPORT});
    ASSERT_EQ(plan->getPageCount(), 1U);
    EXPECT_TRUE(std::ranges::any_of(plan->getPages().front()->items, [](const PrintItem& item) {
        return item.textString() == "No Monte Carlo results were available for this report.";
    }));
}

TEST_F(PrintDesignInfoTest, TheReportsLabelsAreInTheGuisLanguage)
{
    const MainWindow& window = open();
    PrintSelection    selection;
    selection.add(std::nullopt, PrintableKind::DESIGN_REPORT);
    selection.add(std::nullopt, PrintableKind::PARTS_DETAIL);
    selection.add(std::nullopt, PrintableKind::MONTE_CARLO_REPORT);
    const Gui::Test::InstalledMarkingTranslator translator;
    const Result<TemplatePrintPlan>             plan = PrintDesignInfo::planOf(
        window.document(), 0.0, preferences(), selection, PrintSettings(kDefaultPaper));
    ASSERT_TRUE(plan.has_value());
    for (const std::string_view title : {"Rocket Design", "Parts Detail",
                                         "No Monte Carlo results were available for this report."})
    {
        EXPECT_TRUE(showsText(*plan, "[" + std::string(title) + "]")) << title;
        EXPECT_FALSE(showsText(*plan, title)) << title;
    }
}

TEST_F(PrintDesignInfoTest, TemplatesOfADesignWithoutThemAreOneBlankPage)
{
    // PrintController.java:165-168, writer.setPageEmpty(false).
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("transitions.pdf");
    chooseFile(file);
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::TRANSITION_TEMPLATE});
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_EQ(plan->getPageCount(), 0U);
    EXPECT_TRUE(isPdfOf(file, *plan, kRocketName));
    const std::optional<PdfReadback> pdf = readPdf(file);
    EXPECT_EQ(pdf.has_value() ? pdf->pageCount() : 0, 1);
}

TEST_F(PrintDesignInfoTest, TheEditBeingTypedInTheConfigurationDialogIsPrinted)
{
    // As Save and the exports: a field keeps its focus while a menu bar is used. The rocket's own
    // name is typed, as the print dialog's tree has it in its first row from the start: that row is
    // what holds show() to its commit before the dialog. What is printed is not: the edit would be
    // committed anyway when the modal dialog takes the focus.
    MainWindow& window = open();
    ComponentConfigDialog::showDialog(window, testServices().services(), window.document(),
                                      window.document().getRocket());
    const ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    QLineEdit& field = dialog->configurator().nameField();
    field.selectAll();
    QTest::keyClicks(&field, QStringLiteral("Mars"));
    ASSERT_EQ(window.document().getRocket().getName(), kRocketName);
    const std::filesystem::path file = directory().resolve("mars.pdf");
    chooseFile(file);
    QString shown;
    EXPECT_EQ(show(window,
                   [&shown](PrintDialog& print) {
                       const PrintTreeModel& model = print.shownModel();
                       shown = model.index(0, 0, QModelIndex()).data(Qt::DisplayRole).toString();
                       print.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    EXPECT_EQ(shown, QStringLiteral("Mars"));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(isPdfOf(file, *plan, "Mars"));
    // The configuration dialog stays open, as after a Save.
    EXPECT_TRUE(ComponentConfigDialog::isDialogVisible());
}

TEST_F(PrintDesignInfoTest, NothingOfTheDesignChanges)
{
    std::unique_ptr<OpenRocketDocument> design =
        Gui::Test::settledExample("A simple model rocket.ork");
    ASSERT_NE(design, nullptr);
    MainWindow& window = open(std::move(design));
    chooseFile(directory().resolve("design.pdf"));
    const QtRocket::Test::PrintedDesignState before =
        QtRocket::Test::printedDesignStateOf(window.document());
    const QtRocket::Test::DesignChangeCounter changes(window.document());
    EXPECT_EQ(show(window, [](PrintDialog& dialog) { dialog.previewButton().click(); }),
              DialogAfter::CLOSED);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(plans().size(), 2U);
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(QtRocket::Test::printedDesignStateOf(window.document()), before);
}

// ------------------------------------------------------------------- Update simulation data

/// The run dialog cancelled at once, before a flight ended.
constexpr RunAnswer kCancelled{.cancelled = true, .allSuccessful = false};
/// The run dialog at its end, every flight flown.
constexpr RunAnswer kAllFlown{.cancelled = false, .allSuccessful = true};
/// The run dialog at its end, a flight failed.
constexpr RunAnswer kNotAllFlown{.cancelled = false, .allSuccessful = false};

/// The names of the simulations of @p window's design, in its order.
[[nodiscard]] QStringList simulationNames(const MainWindow& window)
{
    QStringList names;
    for (const std::shared_ptr<Simulation>& simulation : window.document().getSimulations())
    {
        names.append(QtStrings::fromUtf8(simulation->getName()));
    }
    return names;
}

/// The run dialog of the program for a run, over the print dialog, whose flights end at their
/// first step as @p failure says, their messages shown through @p prompts.
[[nodiscard]] ScriptedUserPrompts::RunSimulationsAction failingRunDialog(UserPrompts& prompts,
                                                                         RunFailure   failure)
{
    return [&prompts, failure](QWidget* parent, const RunRequest& request) {
        return SimulationRunDialog::run(
            parent, prompts, request,
            {.extraListeners =
                 [failure](std::size_t /*index*/, const std::stop_token& /*stopToken*/) {
                     return std::vector{Gui::Test::failingRunListener(failure)};
                 },
             .sampleClock = {}});
    };
}

/// The run dialog of a run that flies its first simulation, on this thread, and ends as @p answer
/// says.
[[nodiscard]] ScriptedUserPrompts::RunSimulationsAction flyTheFirst(RunAnswer answer)
{
    return [answer](QWidget* /*parent*/, const RunRequest& request) {
        EXPECT_TRUE(request.simulations.front()->simulate().has_value());
        return answer;
    };
}

/// A run dialog that fails on a programming error, as the program's does when it is opened from
/// inside a callback of the executor.
[[nodiscard]] RunAnswer failOnABug(QWidget* /*parent*/, const RunRequest& /*request*/)
{
    bug("The test's run dialog fails");
}

/// Whether @p plan is the plan of the PDF @p file of @p window's design.
[[nodiscard]] ::testing::AssertionResult isTheReportOf(const std::filesystem::path& file,
                                                       const TemplatePrintPlan*     plan,
                                                       const MainWindow&            window)
{
    if (plan == nullptr)
    {
        return ::testing::AssertionFailure() << "no plan";
    }
    return isPdfOf(file, *plan, window.document().getRocket().getName());
}

/// A simulation of @p document's design as @p original, never run.
std::shared_ptr<Simulation> addACopyOf(OpenRocketDocument& document, const Simulation& original,
                                       std::string_view name)
{
    std::shared_ptr<Simulation> copy = original.duplicateSimulation(document.getRocket());
    copy->setName(name);
    document.addSimulation(copy);
    return copy;
}

/// A simulation of @p document's design as @p original whose stored flight was aborted.
void addAnAbortedOne(OpenRocketDocument& document, const Simulation& original,
                     std::string_view name)
{
    const std::shared_ptr<FlightDataBranch> branch = QtRocket::Test::newBranch("Sustainer");
    branch->addEvent(FlightEvent(FlightEvent::Type::SIM_ABORT, 1.0, nullptr,
                                 SimulationAbort(SimulationAbort::Cause::TUMBLE_UNDER_THRUST)));
    const auto aborted = std::make_shared<Simulation>(
        &document, document.getRocket(), Simulation::Status::UPTODATE, std::string(name),
        SimulationOptions(), std::vector<std::shared_ptr<SimulationExtension>>{},
        std::make_shared<FlightData>(std::vector{branch}));
    aborted->setFlightConfigurationId(original.getId());
    document.addSimulation(aborted);
    EXPECT_EQ(aborted->getStatus(), Simulation::Status::ABORTED);
}

/// A simulation of @p document's design in a flight configuration without motors.
void addOneWithoutMotors(OpenRocketDocument& document, const Simulation& original,
                         std::string_view name)
{
    const std::shared_ptr<Simulation> motorless = addACopyOf(document, original, name);
    motorless->setFlightConfigurationId(document.getRocket().createFlightConfiguration().getId());
    EXPECT_EQ(motorless->getStatus(), Simulation::Status::CANT_RUN);
}

TEST_F(PrintDesignInfoTest, NothingIsRunForADesignWhoseDataIsUpToDate)
{
    MainWindow& window = openExample(5);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_EQ(plans().size(), 1U);
}

TEST_F(PrintDesignInfoTest, NothingIsRunWithoutTheBoxTheDesignReportOrAnExecutor)
{
    // DesignReport.java:628-631; the parts detail and the templates run nothing in Java, which
    // looks at the simulations in the design report's making alone.
    MainWindow& window = openConfiguredExample(5);
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("unticked.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       dialog.updateSimulationsCheckBox().setChecked(false);
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    chooseFile(directory().resolve("templates.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::PARTS_DETAIL, PrintableKind::FIN_TEMPLATE,
                                         PrintableKind::MONTE_CARLO_REPORT});
                       clickAndChoose(dialog.saveAsPdfButton(), takeThoseConfigured);
                   }),
              DialogAfter::CLOSED);
    usedServices().setSimulationExecutor(nullptr);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()),
              (Kinds{"SAVE_FILE", "MONTE_CARLO_RUNS", "SAVE_FILE", "SAVE_FILE"}));
    ASSERT_EQ(plans().size(), 3U);
    // The outdated data is printed as it is.
    EXPECT_TRUE(showsText(*plans().front(), "Flight Time"));
    EXPECT_TRUE(showsText(*plans().back(), "Flight Time"));
    EXPECT_EQ(window.document().getSimulation(0)->getStatus(), Simulation::Status::OUTDATED);
}

TEST_F(PrintDesignInfoTest, TheOutdatedSimulationsAreRunAfterTheFileQuestions)
{
    // The report is made once the file is known (PrintDialog.java:454-497), and its simulations
    // are run in its making (DesignReport.java:294). That the question is asked over the print
    // dialog, DialogPrompts checks.
    MainWindow& window = openExample(5);
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().write("report.pdf", "kept"));
    prompts().answerOverwrite(true);
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(saveTheReport(window), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE", "RUN_SIMULATIONS"}));
    const ScriptedUserPrompts::RunSimulationsQuestion question = theLastRun();
    EXPECT_EQ(question.simulationNames.size(), 5);
    EXPECT_EQ(question.simulationNames, simulationNames(window));
    EXPECT_EQ(question.window, &window);
    EXPECT_EQ(question.document, &window.document());
    EXPECT_EQ(question.executor, &testServices().executor());
    EXPECT_EQ(dialogPrompts().pausesDuringRuns(), std::vector{1});
    EXPECT_EQ(window.backgroundRunPauses(), 0);
}

TEST_F(PrintDesignInfoTest, WhatIsRunIsWhatHasToBeRun)
{
    // DesignReport.java:639-663, the statuses of now: CANT_RUN is left out, NOT_SIMULATED,
    // OUTDATED and ABORTED are run, the last in place (Java: a copy), and what is up to date is
    // not.
    MainWindow&                       window   = openExample();
    OpenRocketDocument&               document = window.document();
    const std::shared_ptr<Simulation> first    = document.getSimulation(0);
    addOneWithoutMotors(document, *first, "without motors");
    addAnAbortedOne(document, *first, "aborted");
    static_cast<void>(addACopyOf(document, *first, "never run"));
    // The new flight configuration was an edit of the rocket, which outdated the first one.
    ASSERT_TRUE(first->simulate().has_value());
    ASSERT_TRUE(Simulation::isStatusUpToDate(first->getStatus()));
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(saveTheReport(window), DialogAfter::OPEN);
    EXPECT_EQ(theLastRun().simulationNames,
              (QStringList{QStringLiteral("aborted"), QStringLiteral("never run")}));

    first->getOptions().setLaunchRodLength(first->getOptions().getLaunchRodLength() + 0.5);
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(saveTheReport(window), DialogAfter::OPEN);
    EXPECT_EQ(theLastRun().simulationNames,
              (QStringList{QtStrings::fromUtf8(first->getName()), QStringLiteral("aborted"),
                           QStringLiteral("never run")}));
}

TEST_F(PrintDesignInfoTest, TheStatusOfNowSaysWhatHasToBeRun)
{
    // getStatus(), as Java's, and not the status stored when the window's table last read it: here
    // nothing told it of the change.
    MainWindow& window     = openExample();
    Simulation& simulation = *window.document().getSimulation(0);
    simulation.getSimulationExtensions().push_back(
        std::make_shared<Gui::Test::EndingExtension>(1, Gui::Test::Ending::FAILURE, "never flown"));
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(show(window,
                   [&simulation](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
                       EXPECT_TRUE(Simulation::isStatusUpToDate(simulation.getStoredStatus()));
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::OPEN);
    EXPECT_EQ(theLastRun().simulationNames, simulationNames(window));
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, ACancelledUpdatePrintsNothingAndTheNextClickRunsTheRest)
{
    // OpenRocket prints on with what there is; QtRocket keeps the old results of a cancelled run
    // (OpenRocket bug 40), which would be printed as updated ones.
    MainWindow&                       window   = openExample();
    OpenRocketDocument&               document = window.document();
    const std::shared_ptr<Simulation> first    = document.getSimulation(0);
    const std::shared_ptr<Simulation> second   = addACopyOf(document, *first, "second");
    QtRocket::Test::editAPart(document);
    const std::filesystem::path file = directory().write("report.pdf", "kept");
    chooseFile(file);
    prompts().answerOverwrite(true);
    // The first had been flown when the user cancelled.
    prompts().answerRunSimulationsWith(flyTheFirst(kCancelled));
    EXPECT_EQ(show(window,
                   [this, &file](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
                       dialog.saveAsPdfButton().click();
                       expectNothingWritten(dialog, file);
                       chooseFile(file);
                       prompts().answerOverwrite(true);
                       prompts().answerRunSimulationsWith(flyTheFirst(kAllFlown));
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    ASSERT_EQ(prompts().runSimulationsQuestions().size(), 2U);
    EXPECT_EQ(prompts().runSimulationsQuestions().front().simulationNames,
              (QStringList{QtStrings::fromUtf8(first->getName()), QStringLiteral("second")}));
    EXPECT_EQ(theLastRun().simulationNames, QStringList{QStringLiteral("second")});
    EXPECT_EQ(second->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_TRUE(isTheReportOf(file, thePlan(), window));
}

TEST_F(PrintDesignInfoTest, ACancelledUpdateOfAPreviewLeavesNoFile)
{
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    // No message: the user knows.
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_FALSE(testServices().temporaryFiles().directory().has_value());
    EXPECT_TRUE(testServices().externalLauncher().launches().empty());
}

TEST_F(PrintDesignInfoTest, WhateverTheFlightsGaveIsPrinted)
{
    // DesignReport.java:677-680 never asks how the run dialog ended.
    MainWindow&                       window     = openExample();
    const std::shared_ptr<Simulation> simulation = window.document().getSimulation(0);
    const std::filesystem::path       file       = directory().resolve("report.pdf");
    QtRocket::Test::editAPart(window.document());
    chooseFile(file);
    prompts().answerRunSimulationsWith(flyTheFirst(kNotAllFlown));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_TRUE(isTheReportOf(file, thePlan(), window));
    EXPECT_EQ(window.backgroundRunPauses(), 0);
}

TEST_F(PrintDesignInfoTest, AFlightThatFailsIsToldByTheRunDialogAndTheReportIsPrinted)
{
    // SimulationRunDialog.java's simulationInterrupted(): a message, over the run dialog here
    // (dialogPrompts() checks the print dialog's alone), and the simulation is up to date with
    // the data it got to.
    MainWindow&                       window     = openExample();
    const std::shared_ptr<Simulation> simulation = window.document().getSimulation(0);
    const std::filesystem::path       file       = directory().resolve("report.pdf");
    QtRocket::Test::editAPart(window.document());
    chooseFile(file);
    prompts().answerRunSimulationsWith(
        failingRunDialog(prompts(), RunFailure::SIMULATION_EXCEPTION));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS", "MESSAGE"}));
    EXPECT_TRUE(prompts().prompts().back().texts.contains(QStringLiteral("the listener gave up")));
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_TRUE(isTheReportOf(file, thePlan(), window));
}

TEST_F(PrintDesignInfoTest, AFlightThatThrowsIsReportedAndTheReportIsPrinted)
{
    // Java: handleErrorCondition(), then the report. The run recorded what it got to.
    const Gui::Test::RecordingGuardHook hook;
    MainWindow&                         window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulationsWith(failingRunDialog(prompts(), RunFailure::OTHER_EXCEPTION));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS"}));
    EXPECT_EQ(plans().size(), 1U);
}

TEST_F(PrintDesignInfoTest, NothingIsPrintedWhileASimulationIsStillOutdatedAfterItsRun)
{
    // A run that recorded nothing or that the simulation could not take over: Guard reported it.
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    const std::filesystem::path file = directory().write("report.pdf", "kept");
    chooseFile(file);
    prompts().answerOverwrite(true);
    prompts().answerRunSimulations(kNotAllFlown);
    EXPECT_EQ(saveTheReport(window), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE", "RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_EQ(readTextFile(file).value_or(""), "kept");
    EXPECT_EQ(window.backgroundRunPauses(), 0);
}

TEST_F(PrintDesignInfoTest, AFlightThatAbortsAgainIsPrinted)
{
    MainWindow& window = openExample();
    addAnAbortedOne(window.document(), *window.document().getSimulation(0), "aborted");
    chooseFile(directory().resolve("report.pdf"));
    // Nothing runs: as after a run that aborted, the simulation is aborted.
    prompts().answerRunSimulations(kAllFlown);
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(theLastRun().simulationNames, QStringList{QStringLiteral("aborted")});
    EXPECT_EQ(plans().size(), 1U);
}

TEST_F(PrintDesignInfoTest, AnErrorInTheRunDialogEndsThePauseOfTheEstimate)
{
    const Gui::Test::RecordingGuardHook hook;
    MainWindow&                         window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulationsWith(failOnABug);
    EXPECT_EQ(saveTheReport(window), DialogAfter::OPEN);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(dialogPrompts().pausesDuringRuns(), std::vector{1});
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(filesOf(directory().path()).empty());
}

TEST_F(PrintDesignInfoTest, TheExecutorFliesTheOutdatedSimulationInPlace)
{
    // The one flight of these tests through the services' executor (ManualSimulationExecutor), as
    // the run dialog's batch flies it (ScriptedUserPrompts::runSimulations()).
    MainWindow&                       window     = openExample();
    const std::shared_ptr<Simulation> simulation = window.document().getSimulation(0);
    QtRocket::Test::editAPart(window.document());
    const std::shared_ptr<const FlightData> before = simulation->getSimulatedData();
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS"}));
    ASSERT_EQ(testServices().executor().submittedJobs().size(), 1U);
    EXPECT_EQ(testServices().executor().submittedJobs().front().window, &window);
    EXPECT_EQ(simulation->getStatus(), Simulation::Status::UPTODATE);
    EXPECT_NE(simulation->getSimulatedData(), before);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(showsText(*plan, "Flight Time"));
}

TEST_F(PrintDesignInfoTest, TheNextPrintHasNothingToRun)
{
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulationsWith(flyTheFirst(kAllFlown));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    chooseFile(directory().resolve("again.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS", "SAVE_FILE"}));
    EXPECT_EQ(plans().size(), 2U);
}

TEST_F(PrintDesignInfoTest, ASimulationThatWasNeverRunGetsItsFlightTable)
{
    MainWindow&                       window   = openExample();
    OpenRocketDocument&               document = window.document();
    const std::shared_ptr<Simulation> flown    = document.getSimulation(0);
    static_cast<void>(addACopyOf(document, *flown, "never run"));
    document.removeSimulation(*flown);
    chooseFile(directory().resolve("without.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
                       dialog.updateSimulationsCheckBox().setChecked(false);
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    chooseFile(directory().resolve("with.pdf"));
    prompts().answerRunSimulationsWith(flyTheFirst(kAllFlown));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    ASSERT_EQ(plans().size(), 2U);
    EXPECT_FALSE(showsText(*plans().front(), "Flight Time"));
    EXPECT_TRUE(showsText(*plans().back(), "Flight Time"));
}

TEST_F(PrintDesignInfoTest, AnUpdatedReportLeavesOutTheOldDataOfASimulationWithoutMotors)
{
    // DesignReport.java:640-643: a simulation that cannot run is in no list of an updated report.
    // Without the update, or without an executor to run it on, the data it still holds is printed.
    MainWindow&         window   = openExample();
    OpenRocketDocument& document = window.document();
    const Simulation&   flown    = *document.getSimulation(0);
    QtRocket::Test::removeMotorsOf(document.getRocket(), flown.getId());
    chooseFile(directory().resolve("updated.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(flown.getStoredStatus(), Simulation::Status::CANT_RUN);
    EXPECT_NE(flown.getSimulatedData(), nullptr);
    chooseFile(directory().resolve("unticked.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::DESIGN_REPORT});
                       dialog.updateSimulationsCheckBox().setChecked(false);
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    usedServices().setSimulationExecutor(nullptr);
    chooseFile(directory().resolve("without an executor.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "SAVE_FILE", "SAVE_FILE"}));
    ASSERT_EQ(plans().size(), 3U);
    EXPECT_FALSE(showsText(*plans()[0], "Flight Time"));
    EXPECT_TRUE(showsText(*plans()[1], "Flight Time"));
    EXPECT_TRUE(showsText(*plans()[2], "Flight Time"));
}

// -------------------------------------------------------------------- the Monte Carlo report

/// "No simulations selected" (printdlg.monteCarlo.noneSelected).
[[nodiscard]] QStringList noneSelected()
{
    return {
        QStringLiteral("No simulations selected"), QStringLiteral("WARNING"),
        QStringLiteral("Select at least one configured simulation for the Monte Carlo report.")};
}

/// The line of the message about simulations an analysis refuses for the one named @p name, whose
/// extension is Roll Control.
[[nodiscard]] QString refusalOf(const QString& name)
{
    return name + QStringLiteral(
                      ": Landing-dispersion analysis cannot run extensions with possible external "
                      "side effects: Roll Control. Disable them before starting the analysis.");
}

/// The question about the missing results of @p simulations, whose analyses have @p runs runs.
[[nodiscard]] UserPrompts::MonteCarloRunsRequest missingResultsOf(QStringList simulations, int runs)
{
    return {.simulations = std::move(simulations), .dispersedRuns = runs};
}

/// The names of the entries of @p data.
[[nodiscard]] std::vector<std::string> entryNames(const MonteCarloReportData& data)
{
    std::vector<std::string> names;
    for (const MonteCarloReportData::Entry& entry : data.entries)
    {
        EXPECT_NE(entry.result, nullptr) << entry.simulationName;
        names.push_back(entry.simulationName);
    }
    return names;
}

/// Adds to @p window's design a copy of its first simulation, named @p name, with settings and
/// with Roll Control, whose extension an analysis refuses.
void addOneWithRollControl(const MainWindow& window, std::string_view name)
{
    OpenRocketDocument&               document = window.document();
    const std::shared_ptr<Simulation> copy = addACopyOf(document, *document.getSimulation(0), name);
    copy->setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(2));
    copy->getSimulationExtensions().push_back(std::make_shared<RollControl>());
    copy->notifyExtensionsChanged();
}

TEST_F(PrintDesignInfoTest, TheMonteCarloReportHoldsTheChosenSimulations)
{
    // With every result in the window's cache nothing is asked but the choice and the file.
    MainWindow& window = openConfiguredExample(3);
    giveAResult(window, 0);
    giveAResult(window, 1);
    giveAResult(window, 2);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeAllBut(1)), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(isTheReportOf(directory().resolve("report.pdf"), plan, window));
    const QStringList names = simulationNames(window);
    EXPECT_TRUE(showsText(*plan, QtStrings::toUtf8(names.at(0))));
    EXPECT_FALSE(showsText(*plan, QtStrings::toUtf8(names.at(1))));
    EXPECT_TRUE(showsText(*plan, QtStrings::toUtf8(names.at(2))));
    EXPECT_FALSE(showsText(*plan, "Omitted simulations"));
    EXPECT_TRUE(testServices().executor().submittedJobs().empty());
}

TEST_F(PrintDesignInfoTest, ACancelledChoiceEndsBeforeAnyOtherQuestion)
{
    MainWindow& window = openConfiguredExample(1);
    EXPECT_EQ(saveTheMonteCarloReport(window,
                                      [](const MonteCarloReportOptionsDialog& options) {
                                          options.cancelButton().click();
                                      }),
              DialogAfter::OPEN);
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, AMonteCarloReportOfNoSimulationIsRefused)
{
    // PrintDialog.java:338-345: every one unticked, none configured, none in the design.
    MainWindow& unticked = openConfiguredExample(1);
    EXPECT_EQ(saveTheMonteCarloReport(unticked, takeAllBut(0)), DialogAfter::OPEN);
    MainWindow& notConfigured = openExample();
    EXPECT_EQ(saveTheMonteCarloReport(notConfigured, takeThoseConfigured), DialogAfter::OPEN);
    MainWindow& none = open();
    EXPECT_EQ(saveTheMonteCarloReport(none, takeThoseConfigured), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "MESSAGE", "MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().at(0)), noneSelected());
    EXPECT_EQ(messageOf(prompts().prompts().at(1)), noneSelected());
    EXPECT_EQ(messageOf(prompts().prompts().at(2)), noneSelected());
    EXPECT_TRUE(plans().empty());
}

/// In place of the Monte Carlo setup dialog opened from the question which simulations the report
/// holds: checks that it gets the design, the cache and the pause of @c window, and notes the
/// pauses of its estimate while it pauses it.
struct SetupDialogCheck
{
    void operator()(QWidget*                                           parent,
                    const SimulationDialogs::LandingDispersionRequest& request) const
    {
        EXPECT_EQ(parent, window);
        EXPECT_EQ(request.document, &window->document());
        EXPECT_EQ(request.cache, &window->landingDispersionCache());
        ASSERT_TRUE(request.pauseBackgroundRuns);
        request.pauseBackgroundRuns(true);
        *pauses = window->backgroundRunPauses();
        request.pauseBackgroundRuns(false);
    }

    MainWindow* window;
    int*        pauses;
};

/// Opens the setup dialog of the second simulation, then presses Cancel.
void configureTheSecond(const MonteCarloReportOptionsDialog& options)
{
    options.table().selectRow(1);
    options.configureButton().click();
    QCoreApplication::processEvents();
    options.cancelButton().click();
}

TEST_F(PrintDesignInfoTest, TheChoiceIsMadeOverTheWindowsResultsAndPausesItsEstimate)
{
    MainWindow& window = openConfiguredExample(2);
    int         pauses = 0;
    testServices().simulationDialogs().whileShowingLandingDispersion(
        SetupDialogCheck{.window = &window, .pauses = &pauses});
    EXPECT_EQ(saveTheMonteCarloReport(window, configureTheSecond), DialogAfter::OPEN);
    ASSERT_EQ(testServices().simulationDialogs().requests().size(), 1U);
    EXPECT_EQ(testServices().simulationDialogs().requests().front().simulationNames,
              QStringList{simulationNames(window).at(1)});
    EXPECT_EQ(pauses, 1);
    EXPECT_EQ(window.backgroundRunPauses(), 0);
}

TEST_F(PrintDesignInfoTest, TheMissingResultsAreAskedForBeforeTheFile)
{
    // PrintDialog.java:347-357: the chosen ones without a valid result for their settings; the
    // runs without the nominal ones.
    MainWindow& window = openConfiguredExample(4);
    giveAResult(window, 1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::CANCEL);
    EXPECT_EQ(saveTheMonteCarloReport(window, takeAllBut(3)), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    const QStringList names = simulationNames(window);
    ASSERT_EQ(prompts().monteCarloRunsRequests().size(), 1U);
    EXPECT_EQ(prompts().monteCarloRunsRequests().front(),
              missingResultsOf({names.at(0), names.at(2)}, 2 + 4));
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(testServices().executor().submittedJobs().empty());
}

TEST_F(PrintDesignInfoTest, AResultForOtherSettingsIsMissing)
{
    MainWindow& window = openConfiguredExample(1);
    giveAResult(window, 0);
    window.document().getSimulation(0)->setLandingDispersionSettings(
        Gui::Test::monteCarloReportSettings(7));
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::CANCEL);
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::OPEN);
    ASSERT_EQ(prompts().monteCarloRunsRequests().size(), 1U);
    EXPECT_EQ(prompts().monteCarloRunsRequests().front(),
              missingResultsOf(simulationNames(window), 7));
}

TEST_F(PrintDesignInfoTest, SkippedAnalysesAreListedAsOmitted)
{
    MainWindow& window = openConfiguredExample(3);
    giveAResult(window, 1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "SAVE_FILE"}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    const QStringList names = simulationNames(window);
    EXPECT_FALSE(showsText(*plan, QtStrings::toUtf8(names.at(0))));
    EXPECT_TRUE(showsText(*plan, QtStrings::toUtf8(names.at(1))));
    EXPECT_FALSE(showsText(*plan, QtStrings::toUtf8(names.at(2))));
    EXPECT_TRUE(showsText(*plan, "Omitted simulations"));
    EXPECT_TRUE(testServices().executor().submittedJobs().empty());
}

TEST_F(PrintDesignInfoTest, TheMissingAnalysesAreRunBeforeTheFileQuestion)
{
    MainWindow&       window = openConfiguredExample(1);
    const QStringList names  = simulationNames(window);
    runTheAnalyses();
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "SAVE_FILE"}));
    EXPECT_EQ(pausesDuringAnalyses(), std::vector{1});
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    // The nominal trajectory and two more, for the window; the design's own data stays.
    ASSERT_EQ(testServices().executor().submittedJobs().size(), 3U);
    EXPECT_EQ(testServices().executor().submittedJobs().front().window, &window);
    EXPECT_TRUE(Simulation::isStatusUpToDate(window.document().getSimulation(0)->getStatus()));
    EXPECT_TRUE(hasAResult(window, 0));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(showsText(*plan, QtStrings::toUtf8(names.front())));
    EXPECT_FALSE(showsText(*plan, "Omitted simulations"));

    // The next print has nothing to run.
    chooseFile(directory().resolve("again.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    EXPECT_EQ(testServices().executor().submittedJobs().size(), 3U);
}

TEST_F(PrintDesignInfoTest, ACancelledAnalysisEndsTheClickAndTheNextOneRunsTheRest)
{
    // PrintDialog.java:361-363; what had been analysed stays in the cache.
    MainWindow& window = openConfiguredExample(1);
    addACopyOf(window.document(), *window.document().getSimulation(0), "The copy")
        ->setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(2));
    runTheAnalysesButCancelTheSecond();
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    EXPECT_TRUE(hasAResult(window, 0));
    EXPECT_FALSE(hasAResult(window, 1));
    EXPECT_TRUE(plans().empty());

    runTheAnalyses();
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    ASSERT_EQ(prompts().monteCarloRunsRequests().size(), 2U);
    EXPECT_EQ(prompts().monteCarloRunsRequests().back(),
              missingResultsOf({QStringLiteral("The copy")}, 2));
    EXPECT_EQ(plans().size(), 1U);
}

TEST_F(PrintDesignInfoTest, AFailedAnalysisIsToldAndEndsTheClick)
{
    // As in OpenRocket: whoever wants the rest skips the missing ones.
    MainWindow& window     = openConfiguredExample(1);
    Simulation& simulation = *window.document().getSimulation(0);
    simulation.getSimulationExtensions().push_back(std::make_shared<Gui::Test::EndingExtension>(
        1, Gui::Test::Ending::CANCEL, "the extension stopped it"));
    simulation.notifyExtensionsChanged();
    runTheAnalyses();
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()),
              (QStringList{QStringLiteral("Monte Carlo analysis failed"), QStringLiteral("ERROR"),
                           QStringLiteral("the extension stopped it")}));
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, AnErrorInTheAnalysesRunDialogEndsThePauseOfTheEstimate)
{
    // Services without an executor cannot run any (MonteCarloReportRunDialog::run()).
    const Gui::Test::RecordingGuardHook hook;
    MainWindow&                         window = openConfiguredExample(1);
    usedServices().setSimulationExecutor(nullptr);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::OPEN);
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, ADefectInTheAnalysesIsReportedAndEndsTheClick)
{
    // In the open run dialog: the executor reports the nominal trajectory twice, which is no
    // trajectory in flight any more.
    const Gui::Test::RecordingGuardHook hook;
    MainWindow&                         window = openConfiguredExample(1);
    Gui::Test::FaultyExecutor           faulty(testServices().executor(),
                                               Gui::Test::FaultyExecutor::Fault::REPORTS_TWICE, 1);
    usedServices().setSimulationExecutor(&faulty);
    runTheAnalyses();
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    ASSERT_EQ(hook.failures().size(), 1U);
    EXPECT_EQ(hook.failures().front().kind, Guard::Failure::Kind::BUG);
    EXPECT_EQ(hook.failures().front().context, QStringLiteral("Monte Carlo analysis"));
    EXPECT_EQ(pausesDuringAnalyses(), std::vector{1});
    EXPECT_EQ(window.backgroundRunPauses(), 0);
    EXPECT_TRUE(testServices().executor().waitingJobs().empty());
    EXPECT_FALSE(hasAResult(window, 0));
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, ASimulationThatCannotBeAnalysedIsToldAndLeftOut)
{
    // OpenRocket bug 244: One simulation that cannot be analysed aborts the whole print.
    // "Simulation extensions" #2 flies with Roll Control; nothing of that design is flown.
    MainWindow&                       window     = open(loadExample("Simulation extensions.ork"));
    const std::shared_ptr<Simulation> simulation = window.document().getSimulation(1);
    simulation->setLandingDispersionSettings(Gui::Test::monteCarloReportSettings(2));
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "SAVE_FILE"}));
    EXPECT_EQ(messageOf(prompts().prompts().front()),
              (QStringList{QStringLiteral("Monte Carlo analysis failed"), QStringLiteral("ERROR"),
                           refusalOf(QtStrings::fromUtf8(simulation->getName()))}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(showsText(*plan, "No Monte Carlo results were available for this report."));
    EXPECT_TRUE(showsText(*plan, "Omitted simulations"));
    EXPECT_TRUE(testServices().executor().submittedJobs().empty());
}

TEST_F(PrintDesignInfoTest, TheSimulationsThatCanBeAnalysedAreRunBesideThoseThatCannot)
{
    // OpenRocket bug 244 again: all of them told in one message, before the question, which counts
    // only what is run.
    MainWindow& window = openConfiguredExample(1);
    addOneWithRollControl(window, "Rolling");
    addOneWithRollControl(window, "Rolling again");
    const QStringList names = simulationNames(window);
    runTheAnalyses();
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "MONTE_CARLO_RUNS", "SAVE_FILE"}));
    EXPECT_EQ(messageOf(prompts().prompts().front()),
              (QStringList{QStringLiteral("Monte Carlo analysis failed"), QStringLiteral("ERROR"),
                           refusalOf(QStringLiteral("Rolling")),
                           refusalOf(QStringLiteral("Rolling again"))}));
    EXPECT_EQ(prompts().monteCarloRunsRequests().front(), missingResultsOf({names.front()}, 2));
    EXPECT_EQ(testServices().executor().submittedJobs().size(), 3U);
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(showsText(*plan, QtStrings::toUtf8(names.front())));
    EXPECT_TRUE(showsText(*plan, "Omitted simulations"));
    EXPECT_TRUE(showsTextWith(*plan, "Rolling, Rolling again"));
}

TEST_F(PrintDesignInfoTest, TheMonteCarloReportComesBeforeTheUpdateOfTheDesignReport)
{
    // prepareReport() before the file question, the design report's runs in its making.
    MainWindow& window = openConfiguredExample(1);
    QtRocket::Test::editAPart(window.document());
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulations(kCancelled);
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog,
                                {PrintableKind::DESIGN_REPORT, PrintableKind::MONTE_CARLO_REPORT});
                       clickAndChoose(dialog.saveAsPdfButton(), takeThoseConfigured);
                   }),
              DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "SAVE_FILE", "RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
}

/// Fails the test for each question which simulations the Monte Carlo report holds that opens while
/// it lives, and cancels it in the next turn of its event loop: unanswered it would wait for good.
class NoReportChoice final : public QObject
{
public:
    NoReportChoice() { QCoreApplication::instance()->installEventFilter(this); }
    ~NoReportChoice() override { QCoreApplication::instance()->removeEventFilter(this); }
    NoReportChoice(const NoReportChoice&)            = delete;
    NoReportChoice& operator=(const NoReportChoice&) = delete;
    NoReportChoice(NoReportChoice&&)                 = delete;
    NoReportChoice& operator=(NoReportChoice&&)      = delete;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const auto* const options =
            event->type() == QEvent::Show
                ? qobject_cast<const MonteCarloReportOptionsDialog*>(watched)
                : nullptr;
        if (options != nullptr)
        {
            ADD_FAILURE() << "the simulations of the Monte Carlo report are asked for";
            QTimer::singleShot(0, options, [options] { options->cancelButton().click(); });
        }
        return QObject::eventFilter(watched, event);
    }
};

TEST_F(PrintDesignInfoTest, APreviewAsksTheSameOfTheMonteCarloReport)
{
    MainWindow& window = openConfiguredExample(1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::MONTE_CARLO_REPORT});
                       clickAndChoose(dialog.previewButton(), takeThoseConfigured);
                   }),
              DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    EXPECT_EQ(testServices().externalLauncher().openedUrls().size(), 1U);
    // Without a program that shows it, nothing is asked at all.
    usedServices().setExternalLauncher(nullptr);
    const NoReportChoice nothingAsked;
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::MONTE_CARLO_REPORT});
                       dialog.previewButton().click();
                   }),
              DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "MESSAGE"}));
}

TEST_F(PrintDesignInfoTest, TheMonteCarloDataHasTheChosenSimulationsInTheirOrder)
{
    // PrintDialog.java:366-379. The configurations' names have their motors' designations: the
    // test's store has no "motor name column" (Preferences::getMotorNameColumn()).
    MainWindow& window = openConfiguredExample(4);
    giveAResult(window, 0);
    giveAResult(window, 1);
    giveAResult(window, 3);
    const OpenRocketDocument&                      document    = window.document();
    const std::vector<std::shared_ptr<Simulation>> simulations = document.getSimulations();
    const std::vector          chosen{simulations.at(3), simulations.at(2), simulations.at(0)};
    const MonteCarloReportData data = PrintDesignInfo::monteCarloDataOf(
        document, chosen, window.landingDispersionCache(), preferences());
    EXPECT_EQ(entryNames(data),
              (std::vector{simulations.at(3)->getName(), simulations.at(0)->getName()}));
    EXPECT_EQ(data.omittedSimulations, std::vector{simulations.at(2)->getName()});
    ASSERT_EQ(data.entries.size(), 2U);
    EXPECT_EQ(data.entries.back().configurationName, "[A8-3]");
    EXPECT_EQ(data.entries.back().result->getSettings().getRunCount(), 2);
    EXPECT_EQ(data.entries.front().result->getSettings().getRunCount(), 5);
}

TEST_F(PrintDesignInfoTest, ASimulationThatLeftTheDesignHasNoMonteCarloResult)
{
    MainWindow& window = openConfiguredExample(3);
    giveAResult(window, 0);
    giveAResult(window, 1);
    OpenRocketDocument&                            document    = window.document();
    const std::vector<std::shared_ptr<Simulation>> simulations = document.getSimulations();
    static_cast<void>(document.removeSimulation(0));
    // One without settings has no result either.
    simulations.at(2)->setLandingDispersionSettings(std::nullopt);
    const MonteCarloReportData data = PrintDesignInfo::monteCarloDataOf(
        document, simulations, window.landingDispersionCache(), preferences());
    EXPECT_EQ(entryNames(data), std::vector{simulations.at(1)->getName()});
    EXPECT_EQ(data.omittedSimulations,
              (std::vector{simulations.at(0)->getName(), simulations.at(2)->getName()}));
}

// ------------------------------------------------------------------------------ Save as PDF

TEST_F(PrintDesignInfoTest, SaveAsPdfWritesTheWholePdfAndCloses)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().resolve("design.pdf");
    chooseFile(file);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_GT(plan->getPageCount(), 2U);
    EXPECT_TRUE(isPdfOf(file, *plan, kRocketName));
    // Only the PDF, and nothing in the temporary files or for the viewer.
    EXPECT_EQ(filesOf(directory().path()), std::vector{file});
    EXPECT_TRUE(temporaryFiles().empty());
    EXPECT_TRUE(testServices().externalLauncher().launches().empty());
}

TEST_F(PrintDesignInfoTest, TheFileQuestionIsJavasSaveChooserOfThePdfFiles)
{
    // PrintDialog.java:460-473: new SaveFileChooser() with FileHelper.PDF_FILTER beside "All
    // Files", in the directory of the design's file, no title of its own. The design's name is
    // QtRocket's addition.
    preferences().setDefaultDirectory(directory().resolve("default"));
    MainWindow& window = open(directory().resolve("designs") / "rocket.ork");
    prompts().answerSaveFile(std::nullopt);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
    const UserPrompts::SaveFileRequest request = theFileQuestion();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters,
              (QStringList{QStringLiteral("PDF files (*.pdf)"), QStringLiteral("All Files (*)")}));
    EXPECT_EQ(request.directory, directory().resolve("designs"));
    EXPECT_EQ(request.fileName, QtStrings::fromUtf8(kRocketName) + QStringLiteral(".pdf"));
    EXPECT_TRUE(request.refuseIllegalNames);
    EXPECT_FALSE(request.saveSimulationData.has_value());
    EXPECT_FALSE(request.csvOptions.has_value());
}

TEST_F(PrintDesignInfoTest, WithoutADesignFileTheQuestionStartsInTheDefaultDirectory)
{
    preferences().setDefaultDirectory(directory().resolve("default"));
    MainWindow& window = open();
    prompts().answerSaveFile(std::nullopt);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
    EXPECT_EQ(theFileQuestion().directory, directory().resolve("default"));
    EXPECT_EQ(theFileQuestion().fileName,
              QtStrings::fromUtf8(kRocketName) + QStringLiteral(".pdf"));
}

TEST_F(PrintDesignInfoTest, TheDesignsNameIsProposedForTheFileWhenItCanBeAFiles)
{
    // The user's decision; OpenRocket proposes no name. A name that can be no file's gives
    // "rocket.pdf", as the SVG export's "rocket-profile.svg"; a rocket named with nothing is
    // called "Rocket" (RocketComponent.setName()).
    struct NameCase
    {
        std::string_view name;
        std::string_view proposed;
    };
    constexpr std::array kCases{
        NameCase{.name = "A simple model rocket", .proposed = "A simple model rocket.pdf"},
        NameCase{.name = "Mk 2.5", .proposed = "Mk 2.5.pdf"},
        NameCase{.name = "Scale 1/4", .proposed = "rocket.pdf"},
        NameCase{.name = "/Mars", .proposed = "rocket.pdf"},
        NameCase{.name = "Why?", .proposed = "rocket.pdf"},
        NameCase{.name = "  ", .proposed = "Rocket.pdf"},
        NameCase{.name = "", .proposed = "Rocket.pdf"}};
    MainWindow& window = open();
    for (const NameCase& nameCase : kCases)
    {
        window.document().getRocket().setName(nameCase.name);
        prompts().answerSaveFile(std::nullopt);
        EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
        ASSERT_FALSE(prompts().saveFileRequests().empty());
        EXPECT_EQ(QtStrings::toUtf8(prompts().saveFileRequests().back().fileName),
                  nameCase.proposed);
    }
}

TEST_F(PrintDesignInfoTest, WithoutADesignFileAndADefaultDirectoryTheQuestionStartsAnywhere)
{
    ASSERT_FALSE(preferences().getDefaultDirectory().has_value());
    MainWindow& window = open();
    prompts().answerSaveFile(std::nullopt);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
    EXPECT_TRUE(theFileQuestion().directory.empty());
}

TEST_F(PrintDesignInfoTest, TheChosenDirectoryDoesNotBecomeTheDefaultOne)
{
    const std::filesystem::path before = directory().resolve("default");
    preferences().setDefaultDirectory(before);
    MainWindow& window = open();
    chooseFile(directory().resolve("design.pdf"));
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(preferences().getDefaultDirectory(), std::optional(before));
}

TEST_F(PrintDesignInfoTest, TheExtensionIsForced)
{
    MainWindow& window = open();
    for (const std::string_view name : {"plain", "text.txt", "capitals.PDF"})
    {
        chooseFile(directory().resolve(name));
        EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    }
    EXPECT_EQ(filesOf(directory().path()),
              (std::vector{directory().resolve("capitals.PDF"), directory().resolve("plain.pdf"),
                           directory().resolve("text.txt.pdf")}));
}

TEST_F(PrintDesignInfoTest, AnExistingFileIsReplacedOnlyWhenTheUserSaysSo)
{
    // FileHelper.confirmWrite(), after the extension.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("design.pdf", "kept");
    chooseFile(directory().resolve("design"));
    prompts().answerOverwrite(false);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(prompts().prompts().back().texts, QStringList{QStringLiteral("design.pdf")});
    EXPECT_EQ(readTextFile(file).value_or(""), "kept");
    EXPECT_TRUE(plans().empty());

    chooseFile(directory().resolve("design"));
    prompts().answerOverwrite(true);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE", "SAVE_FILE", "OVERWRITE"}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(isPdfOf(file, *plan, kRocketName));
}

TEST_F(PrintDesignInfoTest, AReadOnlyFileIsReplacedWithAWarning)
{
    // As by a design's save (GeneralRocketSaver); OpenRocket cannot open such a file to write it.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("design.pdf", "kept");
    ASSERT_TRUE(QtRocket::Test::makeReadOnly(file));
    chooseFile(file);
    prompts().answerOverwrite(true);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE", "MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()),
              (QStringList{QStringLiteral("Warnings while saving file"), QStringLiteral("WARNING"),
                           QtStrings::fromUtf8(GeneralRocketSaver::fileWasReadOnly(file))}));
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    EXPECT_TRUE(isPdfOf(file, *plan, kRocketName));
}

TEST_F(PrintDesignInfoTest, ACancelledFileQuestionLeavesTheDialogAsItIs)
{
    MainWindow& window = open();
    prompts().answerSaveFile(std::nullopt);
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::PARTS_DETAIL});
                       const PrintSelection before = dialog.shownModel().selection();
                       dialog.saveAsPdfButton().click();
                       EXPECT_EQ(dialog.shownModel().selection(), before);
                       EXPECT_TRUE(dialog.saveAsPdfButton().isEnabled());
                   }),
              DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(filesOf(directory().path()).empty());
}

TEST_F(PrintDesignInfoTest, AFileThatCannotBeWrittenIsToldAndTheNextClickMayWriteAnother)
{
    // OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file.
    MainWindow&                   window = open();
    const std::filesystem::path   lost   = directory().resolve("missing") / "design.pdf";
    const std::filesystem::path   good   = directory().resolve("design.pdf");
    const Result<FileReplacement> reason = PdfDocument::writeFile(lost, {});
    ASSERT_FALSE(reason.has_value());
    chooseFile(lost);
    chooseFile(good);
    EXPECT_EQ(show(window,
                   [this, &reason](PrintDialog& dialog) {
                       dialog.saveAsPdfButton().click();
                       EXPECT_TRUE(dialog.isVisible());
                       EXPECT_EQ(messageOf(prompts().prompts().back()),
                                 writingFailed(reason.error()));
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "MESSAGE", "SAVE_FILE"}));
    EXPECT_FALSE(std::filesystem::exists(lost.parent_path()));
    ASSERT_EQ(plans().size(), 2U);
    EXPECT_TRUE(isPdfOf(good, *plans().back(), kRocketName));
}

TEST_F(PrintDesignInfoTest, PagesThatCannotBeMadeLeaveTheFileThatWasThere)
{
    // OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file.
    MainWindow& window = open();
    makeTheNoseConeEndless(window);
    const std::filesystem::path old = directory().write("old.pdf", "kept");
    chooseFile(old);
    prompts().answerOverwrite(true);
    chooseFile(directory().resolve("new.pdf"));
    const QStringList failure = writingFailed(theEndlessNoseConesError(window));
    EXPECT_EQ(show(window,
                   [this, &failure](PrintDialog& dialog) {
                       dialog.saveAsPdfButton().click();
                       EXPECT_EQ(messageOf(prompts().prompts().back()), failure);
                       dialog.saveAsPdfButton().click();
                       EXPECT_EQ(messageOf(prompts().prompts().back()), failure);
                   }),
              DialogAfter::OPEN);
    EXPECT_EQ(promptKinds(prompts()),
              (Kinds{"SAVE_FILE", "OVERWRITE", "MESSAGE", "SAVE_FILE", "MESSAGE"}));
    EXPECT_TRUE(plans().empty());
    // The old file is as it was, and the new one was not begun.
    EXPECT_EQ(filesOf(directory().path()), std::vector{old});
    EXPECT_EQ(readTextFile(old).value_or(""), "kept");
}

// -------------------------------------------------------------------------- Preview & Print

TEST_F(PrintDesignInfoTest, PreviewOpensATemporaryPdf)
{
    MainWindow& window = open();
    EXPECT_EQ(preview(window), DialogAfter::CLOSED);
    EXPECT_TRUE(prompts().prompts().empty());
    const TemplatePrintPlan* const plan = thePlan();
    ASSERT_NE(plan, nullptr);
    const std::vector<std::filesystem::path> files = temporaryFiles();
    ASSERT_EQ(files.size(), 1U);
    EXPECT_TRUE(
        QtStrings::fromPath(files.front().filename()).startsWith(QStringLiteral("QtRocket-")));
    EXPECT_EQ(files.front().extension(), ".pdf");
    EXPECT_TRUE(isPdfOf(files.front(), *plan, kRocketName));
    const std::vector<QUrl> urls = testServices().externalLauncher().openedUrls();
    ASSERT_EQ(urls.size(), 1U);
    EXPECT_TRUE(urls.front().isLocalFile());
    EXPECT_EQ(QtStrings::toPath(urls.front().toLocalFile()), files.front());
    EXPECT_EQ(testServices().externalLauncher().launches().size(), 1U);
}

TEST_F(PrintDesignInfoTest, EachPreviewIsAFileOfItsOwn)
{
    // A viewer may still show the first.
    MainWindow& window = open();
    EXPECT_EQ(preview(window), DialogAfter::CLOSED);
    EXPECT_EQ(preview(window), DialogAfter::CLOSED);
    EXPECT_EQ(temporaryFiles().size(), 2U);
}

TEST_F(PrintDesignInfoTest, APreviewNoViewerOpensIsToldAndItsFileRemoved)
{
    // OpenRocket bug 252: Every preview leaves a temporary PDF until OpenRocket ends.
    MainWindow& window = open();
    testServices().externalLauncher().setSucceeds(false);
    std::optional<std::size_t> filesAtTheMessage;
    dialogPrompts().actDuring(DialogPrompts::During::MESSAGE, [this, &filesAtTheMessage] {
        filesAtTheMessage = temporaryFiles().size();
    });
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    // The file is gone before the message.
    EXPECT_EQ(filesAtTheMessage, std::optional<std::size_t>(0));
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()),
              previewFailed(QStringLiteral("ERROR"), {}, true));
    EXPECT_EQ(testServices().externalLauncher().openedUrls().size(), 1U);
}

TEST_F(PrintDesignInfoTest, PreviewWithoutAProgramToOpenItIsRefusedAtOnce)
{
    // PrintDialog.java:425-432, desktop == null: a message for information, before anything else.
    MainWindow& window = open();
    usedServices().setExternalLauncher(nullptr);
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()),
              previewFailed(QStringLiteral("INFORMATION"), {}, true));
    EXPECT_TRUE(plans().empty());
    // Save as PDF needs none.
    chooseFile(directory().resolve("design.pdf"));
    EXPECT_EQ(saveAsPdf(window), DialogAfter::CLOSED);
}

TEST_F(PrintDesignInfoTest, APreviewWithoutATemporaryFileIsTold)
{
    MainWindow& window = open();
    // No temporary files at all.
    usedServices().setTemporaryFiles(nullptr);
    const QStringList failure =
        previewFailed(QStringLiteral("ERROR"),
                      {QStringLiteral("Cannot create temporary file QtRocket-.pdf")}, true);
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()), failure);

    // A file is where their directory was.
    usedServices().setTemporaryFiles(&testServices().temporaryFiles());
    ASSERT_TRUE(testServices().temporaryFiles().createFile(QStringLiteral("x"), {}).has_value());
    const std::filesystem::path place =
        testServices().temporaryFiles().directory().value_or(std::filesystem::path());
    std::filesystem::remove_all(place);
    ASSERT_TRUE(writeTextFile(place, "").has_value());
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()), failure);
    EXPECT_TRUE(testServices().externalLauncher().launches().empty());

    // Their directory is gone, removed by someone else: they get a new one.
    EXPECT_TRUE(std::filesystem::remove(place));
    EXPECT_EQ(preview(window), DialogAfter::CLOSED);
    EXPECT_EQ(prompts().prompts().size(), 2U);
    EXPECT_EQ(testServices().externalLauncher().openedUrls().size(), 1U);
}

TEST_F(PrintDesignInfoTest, APreviewWhosePagesCannotBeMadeIsToldWithoutTheAdvice)
{
    // OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file. "Save as
    // PDF" would fail alike.
    MainWindow& window = open();
    makeTheNoseConeEndless(window);
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE"}));
    EXPECT_EQ(
        messageOf(prompts().prompts().back()),
        previewFailed(QStringLiteral("ERROR"),
                      {QtStrings::fromUtf8(theEndlessNoseConesError(window).message)}, false));
    // No temporary file was asked for.
    EXPECT_FALSE(testServices().temporaryFiles().directory().has_value());
    EXPECT_TRUE(testServices().externalLauncher().launches().empty());
}

// ------------------------------------------------------------------- the window goes meanwhile

TEST_F(PrintDesignInfoTest, AClosedWindowHasNoDialog)
{
    MainWindow& window = open();
    close(window);
    ASSERT_TRUE(window.isClosed());
    const Gui::Test::PrintDialogWatch watch;
    PrintDesignInfo::show(window, testServices().services(), kDefaultPaper);
    EXPECT_TRUE(watch.windows().empty());
}

TEST_F(PrintDesignInfoTest, NothingIsAskedOrWrittenForAWindowClosedDuringTheFileQuestion)
{
    // The dialog may be there still, over a hidden window.
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("design.pdf", "kept");
    chooseFile(file);
    closeDuring(DialogPrompts::During::FILE, window);
    EXPECT_NE(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_EQ(readTextFile(file).value_or(""), "kept");
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowClosedDuringTheOverwriteQuestion)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("design.pdf", "kept");
    chooseFile(file);
    prompts().answerOverwrite(true);
    closeDuring(DialogPrompts::During::OVERWRITE, window);
    EXPECT_NE(saveAsPdf(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(readTextFile(file).value_or(""), "kept");
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowDestroyedDuringTheFileQuestion)
{
    MainWindow& window = open();
    chooseFile(directory().resolve("design.pdf"));
    destroyDuring(DialogPrompts::During::FILE, window);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE"}));
    EXPECT_TRUE(filesOf(directory().path()).empty());
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowDestroyedDuringTheOverwriteQuestion)
{
    MainWindow&                 window = open();
    const std::filesystem::path file   = directory().write("design.pdf", "kept");
    chooseFile(file);
    prompts().answerOverwrite(true);
    destroyDuring(DialogPrompts::During::OVERWRITE, window);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "OVERWRITE"}));
    EXPECT_EQ(readTextFile(file).value_or(""), "kept");
    EXPECT_TRUE(plans().empty());
}

/// How many pauses of its estimate of the flight last in @p window, which was closed: it is hidden
/// and still to be deleted. A test failure and -1 for one that is gone.
[[nodiscard]] int estimatePausesOf(const QPointer<MainWindow>& window)
{
    const MainWindow* const closed = window.data();
    if (closed == nullptr)
    {
        ADD_FAILURE() << "the window is gone";
        return -1;
    }
    EXPECT_TRUE(closed->isClosed());
    return closed->backgroundRunPauses();
}

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowClosedDuringTheRun)
{
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulationsWith(flyTheFirst(kAllFlown));
    closeDuring(DialogPrompts::During::RUN, window);
    const QPointer<MainWindow> alive(&window);
    EXPECT_NE(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(filesOf(directory().path()).empty());
    // The pause of the estimate has ended, though the window was closed meanwhile.
    EXPECT_EQ(dialogPrompts().pausesDuringRuns(), std::vector{1});
    EXPECT_EQ(estimatePausesOf(alive), 0);
}

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowDestroyedDuringTheRun)
{
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulations(kAllFlown);
    destroyDuring(DialogPrompts::During::RUN, window);
    EXPECT_EQ(saveTheReport(window), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(filesOf(directory().path()).empty());
}

TEST_F(PrintDesignInfoTest, NothingMoreIsAskedForAWindowThatWentDuringTheMonteCarloChoice)
{
    MainWindow& closed = openConfiguredExample(1);
    EXPECT_NE(
        saveTheMonteCarloReport(closed,
                                [this, &closed](const MonteCarloReportOptionsDialog& options) {
                                    close(closed);
                                    options.okButton().click();
                                }),
        DialogAfter::CLOSED);
    MainWindow& destroyed = openConfiguredExample(1);
    EXPECT_EQ(saveTheMonteCarloReport(
                  destroyed,
                  [this, &destroyed](const MonteCarloReportOptionsDialog& /*options*/) {
                      destroy(destroyed);
                  }),
              DialogAfter::GONE);
    EXPECT_TRUE(prompts().prompts().empty());
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingMoreIsAskedForAWindowThatWentDuringAMonteCarloMessage)
{
    // The refusal is followed by the question about the other simulation. The first of the two
    // messages of a destroyed window is the test's last: it ends QtRocket's windows.
    MainWindow& closed = openConfiguredExample(1);
    addOneWithRollControl(closed, "Rolling");
    closeDuring(DialogPrompts::During::MESSAGE, closed);
    EXPECT_NE(saveTheMonteCarloReport(closed, takeThoseConfigured), DialogAfter::CLOSED);
    MainWindow& unticked = openConfiguredExample(1);
    closeDuring(DialogPrompts::During::MESSAGE, unticked);
    EXPECT_NE(saveTheMonteCarloReport(unticked, takeAllBut(0)), DialogAfter::CLOSED);
    MainWindow& destroyed = openConfiguredExample(1);
    addOneWithRollControl(destroyed, "Rolling");
    destroyDuring(DialogPrompts::During::MESSAGE, destroyed);
    EXPECT_EQ(saveTheMonteCarloReport(destroyed, takeThoseConfigured), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "MESSAGE", "MESSAGE"}));
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingIsRunForAWindowThatWentDuringTheMonteCarloQuestion)
{
    // Nor is the file asked for after "Skip missing".
    MainWindow& closed = openConfiguredExample(1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::RUN);
    closeDuring(DialogPrompts::During::MONTE_CARLO_RUNS, closed);
    EXPECT_NE(saveTheMonteCarloReport(closed, takeThoseConfigured), DialogAfter::CLOSED);
    MainWindow& destroyed = openConfiguredExample(1);
    prompts().answerMonteCarloRuns(UserPrompts::MonteCarloRunsChoice::SKIP);
    destroyDuring(DialogPrompts::During::MONTE_CARLO_RUNS, destroyed);
    EXPECT_EQ(saveTheMonteCarloReport(destroyed, takeThoseConfigured), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS", "MONTE_CARLO_RUNS"}));
    EXPECT_TRUE(testServices().executor().submittedJobs().empty());
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingMoreIsAskedForAWindowClosedDuringTheAnalyses)
{
    // They run to their end, in the window that is hidden and still to be deleted.
    MainWindow& window = openConfiguredExample(1);
    runTheAnalyses([this, &window](const MonteCarloReportRunDialog& /*run*/) {
        close(window);
        flyTheAnalyses();
    });
    const QPointer<MainWindow> alive(&window);
    EXPECT_NE(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::CLOSED);
    EXPECT_EQ(pausesDuringAnalyses(), std::vector{1});
    EXPECT_EQ(estimatePausesOf(alive), 0);
    EXPECT_TRUE(testServices().executor().abandonedJobs().empty());
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, NothingMoreIsAskedForAWindowDestroyedDuringTheAnalyses)
{
    MainWindow& window = openConfiguredExample(1);
    runTheAnalyses([this, &window](const MonteCarloReportRunDialog& /*run*/) {
        QCoreApplication::processEvents();
        destroy(window);
    });
    EXPECT_EQ(saveTheMonteCarloReport(window, takeThoseConfigured), DialogAfter::GONE);
    // The nominal trajectory and two more went with their window.
    EXPECT_EQ(testServices().executor().abandonedJobs().size(), 3U);
    EXPECT_TRUE(testServices().executor().waitingJobs().empty());
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MONTE_CARLO_RUNS"}));
    EXPECT_TRUE(plans().empty());
}

TEST_F(PrintDesignInfoTest, AWindowMayGoDuringAMessage)
{
    MainWindow& closed = open();
    testServices().externalLauncher().setSucceeds(false);
    closeDuring(DialogPrompts::During::MESSAGE, closed);
    EXPECT_NE(preview(closed), DialogAfter::CLOSED);

    MainWindow& destroyed = open();
    chooseFile(directory().resolve("missing") / "design.pdf");
    destroyDuring(DialogPrompts::During::MESSAGE, destroyed);
    EXPECT_EQ(saveAsPdf(destroyed), DialogAfter::GONE);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "SAVE_FILE", "MESSAGE"}));
}

}  // namespace

}  // namespace QtRocket::Gui
