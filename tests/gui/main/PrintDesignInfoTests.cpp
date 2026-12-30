// File > Print design info of a design window (main/PrintDesignInfo, OpenRocket's
// BasicFrame.printAction() and PrintDialog.java:297-497, which no JUnit test covers): what a click
// on "Save as PDF" or "Preview & Print" prints, and every way out of it with what it leaves on the
// disk, in the dialog and in the design. What is on the pages is looked at in the plan each PDF is
// made of (PrintDesignInfo::PlanObserver), the PDF's structure in the file (PdfReadback); what a
// template and a report hold is the area print's (PrintTemplatesPagesGolden,
// PrintReportPagesGolden) and the core's. Two OpenRocket bugs are fixed in the flow, 250 and 252,
// each pinned here where a test names it. "Update simulation data" (DesignReport.java:626-696) runs
// the outdated simulations of "A simple model rocket" #1 and of copies of it only.

#include "QtRocket/gui/main/PrintDesignInfo.h"

#include <algorithm>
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

#include <QApplication>
#include <QCheckBox>
#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QModelIndex>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

#include "ForwardingUserPrompts.h"
#include "NextModalDialog.h"
#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/file/LoadedDocument.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintTreeModel.h"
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
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/widgets/UnitSpinBox.h"
#include "QtRocket/logging/SimulationAbort.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "QtRocket/print/DesignReportFigure.h"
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
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Color.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"
#include "RecordingGuardHook.h"
#include "ScriptedUserPrompts.h"
#include "SimulationRunTestSupport.h"
#include "TestGuiServices.h"
#include "TestTempDir.h"
#include "configdialog/ConfigDialogTestSupport.h"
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
#include "widgets/WidgetTestSupport.h"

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
    const PdfReadback::Box expected{0.0, 0.0, double{size.width}, double{size.height}};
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
        // An environment that outlives the window: a run reads the preferences the simulations
        // were loaded with.
        const QtRocket::Test::GoldenExample* const example =
            QtRocket::Test::findGoldenExample("A simple model rocket.ork");
        QTROCKET_ASSERT(example != nullptr);
        Result<LoadedDocument> loaded = QtRocket::Test::loadSettledGoldenExample(
            *example, QtRocket::Test::ExampleSource::ORIGINAL,
            QtRocket::Test::DesignFileEnvironment::Presets::NONE);
        QTROCKET_ASSERT(loaded.has_value());
        std::unique_ptr<OpenRocketDocument> design = std::move(loaded->document);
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
    Gui::Test::ConfigDialogServices                       m_services;
    GuiServices                                           m_usedServices{m_services.services()};
    DialogPrompts                                         m_dialogPrompts{m_services.prompts()};
    OpenRocketClipboard                                   m_clipboard;
    QtRocket::Test::TempDir                               m_directory;
    std::vector<std::shared_ptr<const TemplatePrintPlan>> m_plans;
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
    MainWindow& window = open();
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::MONTE_CARLO_REPORT});
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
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
    // As Save and the exports: a field keeps its focus while a menu bar is used.
    MainWindow& window = open();
    ComponentConfigDialog::showDialog(window, testServices().services(), window.document(),
                                      ProbeDesign::find(window.document().getRocket(), "BT1"));
    ComponentConfigDialog* const dialog = ComponentConfigDialog::dialog();
    ASSERT_NE(dialog, nullptr);
    dialog->activateWindow();
    ASSERT_TRUE(QTest::qWaitFor([dialog] { return QApplication::activeWindow() == dialog; }));
    auto* const length = dialog->findChild<UnitSpinBox*>(QStringLiteral("Length"));
    ASSERT_NE(length, nullptr);
    Gui::Test::typeInto(*length, QStringLiteral("5"));
    ASSERT_NE(ProbeDesign::find(window.document().getRocket(), "BT1").getLength(), 0.05);
    double shown = 0.0;
    EXPECT_EQ(show(window,
                   [&shown, &window](PrintDialog& /*dialog*/) {
                       shown = ProbeDesign::find(window.document().getRocket(), "BT1").getLength();
                   }),
              DialogAfter::OPEN);
    EXPECT_DOUBLE_EQ(shown, 0.05);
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
    MainWindow& window = openExample(5);
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("unticked.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       dialog.updateSimulationsCheckBox().setChecked(false);
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    chooseFile(directory().resolve("templates.pdf"));
    EXPECT_EQ(show(window,
                   [](PrintDialog& dialog) {
                       tickOnly(dialog, {PrintableKind::PARTS_DETAIL, PrintableKind::FIN_TEMPLATE,
                                         PrintableKind::MONTE_CARLO_REPORT});
                       dialog.saveAsPdfButton().click();
                   }),
              DialogAfter::CLOSED);
    usedServices().setSimulationExecutor(nullptr);
    chooseFile(directory().resolve("report.pdf"));
    EXPECT_EQ(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "SAVE_FILE", "SAVE_FILE"}));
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
    // Files", in the directory of the design's file, no title and no name of its own.
    preferences().setDefaultDirectory(directory().resolve("default"));
    MainWindow& window = open(directory().resolve("designs") / "rocket.ork");
    prompts().answerSaveFile(std::nullopt);
    EXPECT_EQ(saveAsPdf(window), DialogAfter::OPEN);
    const UserPrompts::SaveFileRequest request = theFileQuestion();
    EXPECT_TRUE(request.title.isEmpty());
    EXPECT_EQ(request.nameFilters,
              (QStringList{QStringLiteral("PDF files (*.pdf)"), QStringLiteral("All Files (*)")}));
    EXPECT_EQ(request.directory, directory().resolve("designs"));
    EXPECT_TRUE(request.fileName.isEmpty());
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
    EXPECT_TRUE(theFileQuestion().fileName.isEmpty());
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

    // Their directory is gone, removed by someone else.
    usedServices().setTemporaryFiles(&testServices().temporaryFiles());
    ASSERT_TRUE(testServices().temporaryFiles().createFile(QStringLiteral("x"), {}).has_value());
    std::filesystem::remove_all(
        testServices().temporaryFiles().directory().value_or(std::filesystem::path()));
    EXPECT_EQ(preview(window), DialogAfter::OPEN);
    ASSERT_EQ(promptKinds(prompts()), (Kinds{"MESSAGE", "MESSAGE"}));
    EXPECT_EQ(messageOf(prompts().prompts().back()), failure);
    EXPECT_TRUE(testServices().externalLauncher().launches().empty());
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

TEST_F(PrintDesignInfoTest, NothingIsWrittenForAWindowClosedDuringTheRun)
{
    MainWindow& window = openExample();
    QtRocket::Test::editAPart(window.document());
    chooseFile(directory().resolve("report.pdf"));
    prompts().answerRunSimulationsWith(flyTheFirst(kAllFlown));
    closeDuring(DialogPrompts::During::RUN, window);
    EXPECT_NE(saveTheReport(window), DialogAfter::CLOSED);
    EXPECT_EQ(promptKinds(prompts()), (Kinds{"SAVE_FILE", "RUN_SIMULATIONS"}));
    EXPECT_TRUE(plans().empty());
    EXPECT_TRUE(filesOf(directory().path()).empty());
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
