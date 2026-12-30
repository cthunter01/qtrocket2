#include "QtRocket/gui/main/PrintDesignInfo.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <QPointer>
#include <QScopeGuard>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtContainerFwd>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/file/GeneralRocketSaver.h"
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportOptionsDialog.h"
#include "QtRocket/gui/dialogs/print/MonteCarloReportRunDialog.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/dialogs/print/PrintedReportTexts.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/DesignSaveFlow.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/main/SaveFileNames.h"
#include "QtRocket/gui/main/WindowEstimate.h"
#include "QtRocket/gui/print/PdfDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/gui/util/DecalEditor.h"
#include "QtRocket/gui/util/ExternalLauncher.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/LandingDispersionAnalysisCache.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/DesignReportSimulations.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/PrintableKind.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/simulation/Simulation.h"
#include "QtRocket/simulation/montecarlo/MonteCarloResult.h"
#include "QtRocket/simulation/montecarlo/MonteCarloSettings.h"
#include "QtRocket/simulation/montecarlo/MonteCarloTrajectory.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

using Output       = PrintDialog::Output;
using Simulations  = std::vector<std::shared_ptr<Simulation>>;
using UpdateAction = DesignReportSimulations::UpdateAction;

/// Whether @p window went, or was closed (MainWindow::isClosed(): hidden, to be deleted).
[[nodiscard]] bool windowGone(const QPointer<MainWindow>& window)
{
    const MainWindow* const open = window.data();
    return open == nullptr || open->isClosed();
}

/// The result of @p simulation for its landing-dispersion settings in @p cache; null for none, and
/// for a simulation without settings.
[[nodiscard]] std::shared_ptr<const MonteCarloResult> resultOf(
    const Simulation& simulation, LandingDispersionAnalysisCache& cache)
{
    return cache.get(simulation, simulation.getLandingDispersionSettings());
}

/// The extension of the PDF files.
[[nodiscard]] QString pdfExtension()
{
    return QStringLiteral("pdf");
}

/// The name "Save as PDF" proposes in @p directory (empty: the user's home directory): @p rocket's
/// with the extension, or "rocket.pdf" when that can be no file's, as the SVG export's
/// (SvgExport::proposedFileName()).
[[nodiscard]] QString proposedFileName(const Rocket& rocket, const std::filesystem::path& directory)
{
    const QString     suffix = QStringLiteral(".") + pdfExtension();
    const std::string name   = rocket.getName();
    return (SaveFileNames::isProposableName(name, suffix,
                                            SaveFileNames::chooserDirectory(directory))
                ? QtStrings::fromUtf8(name)
                : QStringLiteral("rocket")) +
           suffix;
}

/// The first line of every message about a preview.
[[nodiscard]] QString previewProblem()
{
    //: PrintDialog.error.preview.desc1
    return PrintDesignInfo::tr("Unable to open PDF preview.");
}

/// The advice for a preview that failed where "Save as PDF" may not.
[[nodiscard]] QString saveAsPdfAdvice()
{
    //: PrintDialog.error.preview.desc2
    return PrintDesignInfo::tr("Please use the \"Save as PDF\" option instead.");
}

/// The message about a preview, of @p lines.
[[nodiscard]] UserPrompts::Message previewMessage(UserPrompts::Severity severity, QStringList lines)
{
    return {.severity = severity,
            //: PrintDialog.error.preview.title
            .title = PrintDesignInfo::tr("Unable to open preview"),
            .lines = std::move(lines)};
}

/// FileHelper.errorWriting(): the message about a file that was not written.
[[nodiscard]] UserPrompts::Message writingMessage(const Error& error)
{
    return {.severity = UserPrompts::Severity::ERROR,
            //: error.writing.title
            .title = PrintDesignInfo::tr("Error writing file"),
            //: error.writing.desc
            .lines = {PrintDesignInfo::tr("An error occurred while writing to the file:"),
                      QtStrings::fromUtf8(error.message)}};
}

/// One click on an output button of the print dialog: the handler of PrintDialog
/// (PrintDesignInfo's class comment, steps a to f). Every step that asked or showed something is
/// followed by a look whether the dialog and the window are still there (gone()).
class PrintOutput final
{
public:
    PrintOutput(PrintDialog& dialog, QPointer<MainWindow> window, const GuiServices& services,
                double figureRotation, PrintDesignInfo::PlanObserver planObserver,
                PrintDialog::Request request)
      : m_dialog(&dialog),
        m_window(std::move(window)),
        m_services(services),
        m_figureRotation(figureRotation),
        m_planObserver(std::move(planObserver)),
        m_request(std::move(request))
    {
    }

    /// Makes the output: whether it was made (the dialog then closes). False when something was
    /// cancelled, when it failed and said so, and when the dialog or the window went.
    [[nodiscard]] bool make()
    {
        const bool preview = m_request.output == Output::PREVIEW;
        if (preview && m_services.externalLauncher() == nullptr)
        {
            showMessage(previewMessage(UserPrompts::Severity::INFORMATION,
                                       {previewProblem(), saveAsPdfAdvice()}));
            return false;
        }
        if (!prepareMonteCarloReport())
        {
            return false;
        }
        std::optional<std::filesystem::path> file;
        if (!preview)
        {
            file = askFile();
            if (!file.has_value())
            {
                return false;
            }
        }
        if (!updateSimulations())
        {
            return false;
        }
        const Result<std::vector<std::byte>> pdf = makePdf();
        return file.has_value() ? writeFile(*file, pdf) : openPreview(pdf);
    }

private:
    /// Whether the dialog or its window went, or the window was closed, in the event loop of a
    /// question or a message: then nothing of them is touched any more.
    [[nodiscard]] bool gone() const { return m_dialog.isNull() || windowGone(m_window); }

    /// The design of the window, which must still be there (gone()).
    [[nodiscard]] OpenRocketDocument& document() const
    {
        // Not through m_window->: GCC's -Wnull-dereference reports QPointer's operator.
        const MainWindow* const window = m_window.data();
        QTROCKET_ASSERT(window != nullptr);
        return window->document();
    }

    /// Shows @p message over the dialog; nothing when the dialog or the window went.
    void showMessage(const UserPrompts::Message& message) const
    {
        if (!gone())
        {
            m_services.prompts().showMessage(m_dialog.data(), message);
        }
    }

    /// What @p run, a run dialog over the print dialog, answers, with the window's estimate of the
    /// flight paused meanwhile.
    template <class Run>
    [[nodiscard]] auto withTheEstimatePaused(const Run& run) const
    {
        const PauseTheEstimate pause{m_window};
        pause(true);
        // For an exception out of the run dialog alone (its destructor is noexcept): the normal
        // end resumes below, where a BugError of the pause still reaches Guard.
        auto       resumeOnUnwinding = qScopeGuard([&pause] { pause(false); });
        const auto answer            = run();
        resumeOnUnwinding.dismiss();
        pause(false);
        return answer;
    }

    /// Step b: prepares the Monte Carlo report of the request, if there is one, into
    /// m_monteCarloData (prepareMonteCarloReport(), PrintDialog.java:332-380); whether to go on.
    [[nodiscard]] bool prepareMonteCarloReport()
    {
        MainWindow* const window = m_window.data();
        if (window == nullptr || gone())
        {
            return false;
        }
        if (!m_request.selection.contains(PrintableKind::MONTE_CARLO_REPORT))
        {
            return true;
        }
        // The window's, which outlives every use below: each question is followed by gone().
        LandingDispersionAnalysisCache&  cache = window->landingDispersionCache();
        const std::optional<Simulations> chosen =
            MonteCarloReportOptionsDialog::ask(m_dialog.data(), m_services,
                                               {.document            = &window->document(),
                                                .window              = window,
                                                .cache               = &cache,
                                                .pauseBackgroundRuns = PauseTheEstimate{m_window}});
        if (gone() || !chosen.has_value())
        {
            return false;
        }
        if (chosen->empty())
        {
            showMessage({.severity = UserPrompts::Severity::WARNING,
                         //: printdlg.monteCarlo.noneSelected.title
                         .title = PrintDesignInfo::tr("No simulations selected"),
                         .lines = QStringList{
                             //: printdlg.monteCarlo.noneSelected
                             PrintDesignInfo::tr("Select at least one configured simulation for "
                                                 "the Monte Carlo report.")}});
            return false;
        }
        Simulations missing = analysesToRun(*chosen, cache);
        if (gone() || (!missing.empty() && !runMissingAnalyses(std::move(missing), cache)))
        {
            return false;
        }
        m_monteCarloData =
            PrintDesignInfo::monteCarloDataOf(document(), *chosen, cache, m_services.preferences());
        return true;
    }

    /// The simulations of @p chosen without a result for their settings in @p cache, but for those
    /// an analysis refuses, which are told (OpenRocket bug 244).
    [[nodiscard]] Simulations analysesToRun(const Simulations&              chosen,
                                            LandingDispersionAnalysisCache& cache) const
    {
        Simulations missing;
        QStringList refusals;
        for (const std::shared_ptr<Simulation>& simulation : chosen)
        {
            if (resultOf(*simulation, cache) != nullptr)
            {
                continue;
            }
            if (const Result<void> valid = MonteCarloTrajectory::validateExtensions(*simulation);
                valid.has_value())
            {
                missing.push_back(simulation);
            }
            else
            {
                refusals.append(
                    QStringLiteral("%1: %2").arg(QtStrings::fromUtf8(simulation->getName()),
                                                 QtStrings::fromUtf8(valid.error().message)));
            }
        }
        if (!refusals.isEmpty())
        {
            showMessage({.severity = UserPrompts::Severity::ERROR,
                         //: printdlg.monteCarlo.running.failed.title
                         .title = PrintDesignInfo::tr("Monte Carlo analysis failed"),
                         .lines = std::move(refusals)});
        }
        return missing;
    }

    /// Asks whether to run the analyses of @p missing (not empty) and runs them into @p cache
    /// (PrintDialog.java:352-364); whether to go on: they were run, or the user skips them.
    [[nodiscard]] bool runMissingAnalyses(Simulations                     missing,
                                          LandingDispersionAnalysisCache& cache) const
    {
        UserPrompts::MonteCarloRunsRequest request;
        for (const std::shared_ptr<Simulation>& simulation : missing)
        {
            const std::optional<MonteCarloSettings>& settings =
                simulation->getLandingDispersionSettings();
            request.simulations.append(QtStrings::fromUtf8(simulation->getName()));
            // Without the nominal runs, as in Java.
            request.dispersedRuns += settings.has_value() ? settings->getRunCount() : 0;
        }
        const UserPrompts::MonteCarloRunsChoice choice =
            m_services.prompts().askMonteCarloRuns(m_dialog.data(), request);
        if (gone() || choice == UserPrompts::MonteCarloRunsChoice::CANCEL)
        {
            return false;
        }
        if (choice == UserPrompts::MonteCarloRunsChoice::SKIP)
        {
            return true;
        }
        const bool ran = withTheEstimatePaused([this, &missing, &cache] {
            return MonteCarloReportRunDialog::run(m_dialog.data(), m_services, m_window.data(),
                                                  cache, std::move(missing));
        });
        return ran && !gone();
    }

    /// Step c: the file of "Save as PDF" (PrintDialog.java:460-480); nullopt when the user gave
    /// none or keeps the file that is there, and when the dialog or the window went.
    [[nodiscard]] std::optional<std::filesystem::path> askFile() const
    {
        UserPrompts& prompts = m_services.prompts();
        // new SaveFileChooser(), setFileFilter(FileHelper.PDF_FILTER): chosen, beside its
        // accept-all filter; no title of its own.
        UserPrompts::SaveFileRequest request;
        request.nameFilters        = {FileNames::pdfFilter(), FileNames::allFilesFilter()};
        request.directory          = fileDirectory();
        request.fileName           = proposedFileName(document().getRocket(), request.directory);
        request.refuseIllegalNames = true;
        const std::optional<UserPrompts::SaveFileAnswer> answer =
            prompts.askSaveFile(m_dialog.data(), request);
        if (gone() || !answer.has_value())
        {
            return std::nullopt;
        }
        // FileHelper.forceExtension(file, "pdf"), then FileHelper.confirmWrite().
        std::filesystem::path file = FileNames::forceExtension(answer->file, pdfExtension());
        if (!DesignSaveFlow::confirmWrite(prompts, m_dialog.data(), file) || gone())
        {
            return std::nullopt;
        }
        return file;
    }

    /// Where the file question starts: the directory of the design's file, else the default
    /// directory, else none (the user's home directory).
    [[nodiscard]] std::filesystem::path fileDirectory() const
    {
        const std::optional<std::filesystem::path>& design = document().getFile();
        // File.getParentFile(), which is null for a name alone.
        if (design.has_value() && design->has_parent_path())
        {
            return design->parent_path();
        }
        return m_services.preferences().getDefaultDirectory().value_or(std::filesystem::path());
    }

    /// Step d: brings the outdated simulations of the design report up to date when the user wants
    /// that (DesignReport.getSimulations(), DesignReport.java:626-683); whether to go on. The class
    /// comment says what a cancelled and a failed run mean. Once every simulation was asked for its
    /// status, the report is an updated one (m_simulationsUpdated).
    [[nodiscard]] bool updateSimulations()
    {
        if (gone())
        {
            return false;
        }
        SimulationExecutor* const executor = m_services.simulationExecutor();
        if (executor == nullptr || !m_request.updateSimulations ||
            !m_request.selection.contains(PrintableKind::DESIGN_REPORT))
        {
            return true;
        }
        OpenRocketDocument& design      = document();
        Simulations         simulations = simulationsToRun(design);
        m_simulationsUpdated            = true;
        if (simulations.empty())
        {
            return true;
        }
        const bool cancelled = runSimulations(*executor, design, std::move(simulations)).cancelled;
        // A simulation that still has to be run recorded nothing, or its run could not be taken
        // over: Guard has reported why.
        return !gone() && !cancelled && !hasOutdatedSimulation(design);
    }

    /// The simulations of @p design to run before its report, in the document's order
    /// (DesignReport.java:635-672): those not simulated or outdated, and the aborted ones. Their
    /// statuses are those of now (getStatus()), as Java's, not the ones stored.
    [[nodiscard]] static Simulations simulationsToRun(const OpenRocketDocument& design)
    {
        Simulations simulations;
        for (const std::shared_ptr<Simulation>& simulation : design.getSimulations())
        {
            const UpdateAction action =
                DesignReportSimulations::updateActionOf(simulation->getStatus());
            // Java runs a copy of an aborted one; here it runs in place, as the others.
            if (action == UpdateAction::RUN || action == UpdateAction::RUN_COPY)
            {
                simulations.push_back(simulation);
            }
        }
        return simulations;
    }

    /// Whether @p design has a simulation that is not simulated or outdated. An aborted one is
    /// none: its flight aborts again.
    [[nodiscard]] static bool hasOutdatedSimulation(const OpenRocketDocument& design)
    {
        return std::ranges::any_of(
            design.getSimulations(), [](const std::shared_ptr<Simulation>& simulation) {
                return DesignReportSimulations::updateActionOf(simulation->getStatus()) ==
                       UpdateAction::RUN;
            });
    }

    /// Runs @p simulations of @p design on @p executor with the run dialog over the print dialog
    /// (DesignReport.runSimulations(), :692-696), as SimulationPanel::runSimulations() runs the
    /// Simulations tab's: the window's estimate of the flight pauses meanwhile, and the batch
    /// takes the simulations out of its hands.
    [[nodiscard]] UserPrompts::RunSimulationsAnswer runSimulations(SimulationExecutor& executor,
                                                                   OpenRocketDocument& design,
                                                                   Simulations simulations) const
    {
        const UserPrompts::RunSimulationsRequest request{
            .window               = m_window.data(),
            .document             = &design,
            .simulations          = std::move(simulations),
            .executor             = &executor,
            .cancelBackgroundRuns = CancelTheEstimate{m_window}};
        return withTheEstimatePaused([this, &request] {
            return m_services.prompts().runSimulations(m_dialog.data(), request);
        });
    }

    /// Step e: the PDF of the request, whose plan the observer is given first.
    [[nodiscard]] Result<std::vector<std::byte>> makePdf() const
    {
        const WaitCursor          wait;
        const OpenRocketDocument& design      = document();
        const Preferences&        preferences = m_services.preferences();
        Result<TemplatePrintPlan> made =
            PrintDesignInfo::planOf(design, m_figureRotation, preferences, m_request.selection,
                                    m_request.settings, m_monteCarloData, m_simulationsUpdated);
        if (!made.has_value())
        {
            return std::unexpected(std::move(made.error()));
        }
        const Result<PdfFonts>& fonts = PdfFonts::instance();
        if (!fonts.has_value())
        {
            return std::unexpected(fonts.error());
        }
        const auto plan = std::make_shared<const TemplatePrintPlan>(std::move(*made));
        if (m_planObserver)
        {
            m_planObserver(plan);
        }
        // The pictures point into the plan, the rocket and the preferences, which all outlive the
        // painter.
        const Rocket& rocket = design.getRocket();
        return PrintPagePainter(*fonts, PrintPagePainter::picturesOf(*plan, rocket, preferences))
            .toPdf(*plan, QtStrings::fromUtf8(rocket.getName()));
    }

    /// Step f of "Save as PDF": writes @p pdf to @p file; whether it was written.
    [[nodiscard]] bool writeFile(const std::filesystem::path&          file,
                                 const Result<std::vector<std::byte>>& pdf) const
    {
        // OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file.
        // Nothing touched the file before; it is replaced in one step, and a failure is told.
        if (!pdf.has_value())
        {
            showMessage(writingMessage(pdf.error()));
            return false;
        }
        const Result<FileReplacement> written = PdfDocument::writeFile(file, *pdf);
        if (!written.has_value())
        {
            showMessage(writingMessage(written.error()));
            return false;
        }
        if (written->wasReadOnly)
        {
            // As a design's save tells it (GeneralRocketSaver); OpenRocket cannot write such a
            // file.
            showMessage(
                {.severity = UserPrompts::Severity::WARNING,
                 //: BasicFrame.WarningDialog.saving.title
                 .title = PrintDesignInfo::tr("Warnings while saving file"),
                 .lines = {QtStrings::fromUtf8(GeneralRocketSaver::fileWasReadOnly(file))}});
        }
        return true;
    }

    /// Step f of "Preview & Print": writes @p pdf to a temporary file and opens it; whether a
    /// viewer was started.
    [[nodiscard]] bool openPreview(const Result<std::vector<std::byte>>& pdf) const
    {
        if (!pdf.has_value())
        {
            showMessage(
                previewMessage(UserPrompts::Severity::ERROR,
                               {previewProblem(), QtStrings::fromUtf8(pdf.error().message)}));
            return false;
        }
        const std::optional<QStringList> reasons = openTemporaryFile(*pdf);
        if (!reasons.has_value())
        {
            return true;
        }
        showMessage(previewMessage(
            UserPrompts::Severity::ERROR,
            QStringList{previewProblem()} + *reasons + QStringList{saveAsPdfAdvice()}));
        return false;
    }

    /// Writes @p pdf to a file of QtRocket's temporary ones and opens it in the system's viewer:
    /// nullopt when the viewer was started, else why not, as far as it is known. The file of a
    /// failure is gone then.
    [[nodiscard]] std::optional<QStringList> openTemporaryFile(
        const std::vector<std::byte>& pdf) const
    {
        // File.createTempFile("openrocket-", ".pdf").
        const QString                              prefix = QStringLiteral("QtRocket-");
        const QString                              suffix = QStringLiteral(".") + pdfExtension();
        TemporaryFiles* const                      files  = m_services.temporaryFiles();
        const std::optional<std::filesystem::path> file =
            files != nullptr ? files->createFile(prefix, suffix) : std::nullopt;
        if (!file.has_value())
        {
            return QStringList{DecalEditor::createFileError(prefix + suffix)};
        }
        // OpenRocket bug 252: Every preview leaves a temporary PDF until OpenRocket ends.
        auto removal = qScopeGuard([&file] {
            std::error_code ignored;
            std::filesystem::remove(*file, ignored);
        });
        if (const Result<FileReplacement> written = PdfDocument::writeFile(*file, pdf);
            !written.has_value())
        {
            return QStringList{QtStrings::fromUtf8(written.error().message)};
        }
        // Desktop.open().
        ExternalLauncher* const launcher = m_services.externalLauncher();
        if (launcher == nullptr || !launcher->openUrl(QUrl::fromLocalFile(
                                       QtStrings::fromPath(FileNames::absoluteFile(*file)))))
        {
            return QStringList();
        }
        removal.dismiss();
        return std::nullopt;
    }

    QPointer<PrintDialog>         m_dialog;
    QPointer<MainWindow>          m_window;
    GuiServices                   m_services;
    double                        m_figureRotation;
    PrintDesignInfo::PlanObserver m_planObserver;
    PrintDialog::Request          m_request;
    /// What the Monte Carlo report prints (step b).
    MonteCarloReportData m_monteCarloData;
    /// Whether step d looked at the simulations: those without motors are then left out of the
    /// design report, with the data they still hold.
    bool m_simulationsUpdated{false};
};

}  // namespace

void PrintDesignInfo::show(MainWindow& window, const GuiServices& services,
                           PaperSize defaultPaperSize, PlanObserver planObserver)
{
    // A window the WindowManager closed (hidden, still to be deleted) asks nothing, as
    // RockSimExport::exportDesign().
    if (window.isClosed())
    {
        return;
    }
    const QPointer<MainWindow> alive(&window);
    // As a Save: a field may keep its focus, and its edit, while a menu is used.
    static_cast<void>(ComponentConfigDialog::commitPendingEdits());
    if (windowGone(alive))
    {
        return;
    }

    // double rotation = rocketpanel.getFigure().getRotation().
    const RocketPanel* const panel    = window.componentRocketPanel();
    const double             rotation = panel != nullptr ? panel->figure().rotation() : 0.0;
    PrintDialog::showDialog(
        window.document().getRocket(), services, defaultPaperSize,
        [alive, services, rotation, observer = std::move(planObserver)](
            PrintDialog& dialog, const PrintDialog::Request& request) {
            return PrintOutput(dialog, alive, services, rotation, observer, request).make();
        },
        window);
}

Result<TemplatePrintPlan> PrintDesignInfo::planOf(
    const OpenRocketDocument& document, double figureRotation, const Preferences& preferences,
    const PrintSelection& selection, const PrintSettings& settings,
    MonteCarloReportData monteCarloData, bool simulationsUpdated)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return std::unexpected(fonts.error());
    }
    return TemplatePrintPlan::create(
        ReportInputs{.document                   = document,
                     .figureRotation             = figureRotation,
                     .simulationsUpdated         = simulationsUpdated,
                     .preferences                = preferences,
                     .measurer                   = fonts->measurer(PdfFonts::Face::SERIF),
                     .designReportTexts          = PrintedReportTexts::designReport(),
                     .partsDetailTexts           = PrintedReportTexts::partsDetail(),
                     .monteCarloReportData       = std::move(monteCarloData),
                     .monteCarloReportTexts      = PrintedReportTexts::monteCarloReport(),
                     .monteCarloReportChartTexts = PrintedReportTexts::monteCarloReportCharts()},
        selection, settings);
}

MonteCarloReportData PrintDesignInfo::monteCarloDataOf(
    const OpenRocketDocument& document, std::span<const std::shared_ptr<Simulation>> simulations,
    LandingDispersionAnalysisCache& cache, const Preferences& preferences)
{
    MonteCarloReportData data;
    const auto           ofTheDesign = document.getSimulations();
    for (const std::shared_ptr<Simulation>& simulation : simulations)
    {
        std::shared_ptr<const MonteCarloResult> result = resultOf(*simulation, cache);
        if (result != nullptr && std::ranges::find(ofTheDesign, simulation) != ofTheDesign.end())
        {
            data.entries.push_back(
                MonteCarloReportData::entryOf(*simulation, preferences, std::move(result)));
        }
        else
        {
            data.omittedSimulations.push_back(simulation->getName());
        }
    }
    return data;
}

}  // namespace QtRocket::Gui
