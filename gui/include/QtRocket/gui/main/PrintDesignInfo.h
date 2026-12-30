#pragma once

#include <functional>
#include <memory>
#include <span>

#include <QCoreApplication>

#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/util/Error.h"

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
class PrintSelection;
class PrintSettings;
class Simulation;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class LandingDispersionAnalysisCache;
class MainWindow;

/// File > Print design info... of a design window (OpenRocket's BasicFrame.printAction(), swing
/// gui/main/BasicFrame.java:2359-2362) and what the two output buttons of its dialog do
/// (gui/dialogs/PrintDialog.java:297-497, with gui/print/PrintController.java's print()):
/// "Preview & Print" and "Save as PDF". The dialog itself is dialogs/print/PrintDialog, which
/// prints nothing and calls the handler made here; the core lays the pages out
/// (print/TemplatePrintPlan) and the area print paints them into the PDF (print/PrintPagePainter,
/// print/PdfDocument). main/PrintRequests connects the item for the application's windows.
///
/// show() first commits the edits still being typed in the configuration dialog
/// (ComponentConfigDialog::commitPendingEdits()), as Save and the RockSim export do. Then it takes
/// the rotation of the design view's figure, once, as printAction() does (without the top view's
/// quarter turn), and shows the dialog, modal, until it closes.
///
/// A click on one of the two buttons goes these steps, every question and message over the dialog:
/// a. "Preview & Print" without a program that opens files (no GuiServices::externalLauncher();
///    Java's desktop == null, PrintDialog.java:425-432): the message "Unable to open preview",
///    with the advice to use "Save as PDF", before any question.
/// b. The Monte Carlo report, when it is among what is printed, is prepared (prepareReport() and
///    prepareMonteCarloReport(), :322-380): which simulations it holds and which of their analyses
///    are run first. How is said below. The data it prints is what the window's cache holds then
///    (monteCarloDataOf()).
/// c. "Save as PDF" asks for the file (UserPrompts::askSaveFile(), :460-480): "PDF files (*.pdf)"
///    or all files, in the directory of the design's file, else in the preferences' default
///    directory. The design's name with ".pdf" is proposed (the rocket's; "rocket.pdf" when that
///    holds a character no file name may have: SaveFileNames::isProposableName()); a name
///    with an illegal character is refused (Java's SaveFileChooser); the directory chosen does not
///    become the default one (Java stores none here). The extension "pdf" is forced
///    (FileNames::forceExtension()), and an existing file is replaced only when the user says so
///    (DesignSaveFlow::confirmWrite()).
/// d. "Update simulation data", ticked, with the design report among what is printed: the
///    simulations that need it are run first. In Java that is done inside the report's making
///    (DesignReport.getSimulations(), DesignReport.java:626-683), so after the file question and
///    only for the design report. What is run and how it may end is said below.
/// e. The plan of the request's selection on the request's settings, both those of the click
///    (planOf()), its labels in the GUI's language (dialogs/print/PrintedReportTexts), and its
///    PDF, with the rocket's name as the title, under a wait cursor. A plan without a page
///    ("Transition templates" alone of a design without a transition) gives one blank page, as in
///    OpenRocket (PrintController.java:165-168).
/// f. "Save as PDF" writes the file in one step (PdfDocument::writeFile()). "Preview & Print"
///    writes a file of QtRocket's temporary ones (GuiServices::temporaryFiles()), asked for only
///    now that the PDF is there, and opens it in the system's viewer, from which the user prints:
///    there is no printer dialog.
/// The dialog closes when the output was made. After a cancelled question, and after a failure,
/// which is always told, it stays open with its ticks. The questions and messages run the event
/// loop, in which the dialog or the window may go or be closed: then nothing more is asked, shown
/// or written.
///
/// The Monte Carlo report (step b):
/// 1. Which simulations it holds is asked (dialogs/print/MonteCarloReportOptionsDialog, from which
///    the setup dialog can be opened). OK with none of them ends the click with the message "No
///    simulations selected".
/// 2. Those without a result for their settings in the window's cache
///    (MainWindow::landingDispersionCache()) are missing. A missing one whose extensions an
///    analysis refuses (MonteCarloTrajectory::validateExtensions()) is told now, all of them in one
///    message, "Monte Carlo analysis failed" with a line "<simulation>: <why>" for each; the report
///    lists it among those without results.
/// 3. For the other missing ones the user is asked (UserPrompts::askMonteCarloRuns(),
///    showMissingResultsPrompt()) whether to run their analyses, to print without them (the report
///    then lists them) or to cancel. The run dialog runs them (dialogs/print/
///    MonteCarloReportRunDialog), and the window's estimate of the flight pauses meanwhile. A
///    cancelled run and a failed one, which is told, end the click, as in Java; what had been
///    analysed stays in the cache, and "Skip missing" prints without the rest.
///
/// Update simulation data (step d). The simulations of the design, in its order, are asked for
/// their status now (Simulation::getStatus(), as :639, not the status they have stored), and what
/// DesignReportSimulations::updateActionOf() answers is done: those not simulated yet or outdated
/// (:649-653) and the aborted ones (:658-662) are run; those up to date, loaded or external are
/// printed as they are, and those without motors are left out (:640-643), of the report too: the
/// data such a simulation still holds is printed only with the box unticked
/// (ReportInputs::simulationsUpdated). With none to run no dialog comes; without a
/// GuiServices::simulationExecutor() the step is left out, as with the box unticked. They run in
/// the run dialog over the print dialog (UserPrompts::runSimulations(), Java's SimulationRunDialog,
/// :692-696), as from the Simulations tab: each flown simulation of the design has the new data and
/// tells it, and the window's estimate of the flight pauses meanwhile (main/WindowEstimate.h). Java
/// never looks at how the dialog ended (:677-680); here:
/// - cancelled: the click ends there, nothing is written and the print dialog stays open. The
///   simulations that had been flown keep their new data, and the next click runs the rest;
/// - otherwise the report is printed with the data there is, as in Java, also after a flight that
///   failed, that an extension cancelled or that ended by an exception: the run dialog has shown
///   why, and the simulation has the part of the flight flown until then, or none;
/// - only when a simulation is still not simulated or outdated afterwards (its run recorded
///   nothing, or the simulation could not take it over; both are reported as errors) the click
///   ends as after a cancel. An aborted simulation may well have aborted again: that is its data.
///
/// What a failure says:
/// - "Save as PDF", whatever failed (the pages, the PDF, the file): "Error writing file" with "An
///   error occurred while writing to the file:" and the reason (FileHelper.errorWriting());
/// - "Preview & Print", the pages or the PDF: "Unable to open preview" with "Unable to open PDF
///   preview." and the reason;
/// - "Preview & Print", the temporary file or the viewer: the same, and below it the advice 'Please
///   use the "Save as PDF" option instead.'; the reason only where one is known (a launcher gives
///   none).
/// A read-only file is replaced and stays read-only, and a warning tells it once the PDF is
/// written, as a design's save does (GeneralRocketSaver::fileWasReadOnly()); OpenRocket fails to
/// open such a file.
///
/// The OpenRocket bugs fixed here:
/// OpenRocket bug 244: One simulation that cannot be analysed aborts the whole print.
/// MonteCarloReportRunDialog.java:115-166 ends at the first simulation with an extension that an
/// analysis refuses, and PrintDialog.java:361-363 then prints nothing; only "Skip missing" prints,
/// without the analyses that could be run too. Here such a simulation is told and left out before
/// the question, and the others are run and printed.
/// OpenRocket bug 245: The report's analyses run on a worker thread against the live simulation;
/// Cancel leaves one running.
/// MonteCarloReportRunDialog.java:97-131 analyses the document's simulation on a thread of its own,
/// which puts the results into the cache too, and done() closes the dialog at once after a Cancel,
/// while the analysis runs on beside whatever the user does next. Here only duplicates fly, on the
/// executor's threads, the cache is touched on the GUI thread alone, and the dialog closes once no
/// trajectory is left running (dialogs/print/MonteCarloReportRunDialog).
/// OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file.
/// PrintController.java:172-173 catches what goes wrong while the document is made and drops it,
/// after PrintDialog.java:317 opened the file, and so emptied it: the dialog closes as if the PDF
/// were written. Here nothing touches the file before the whole PDF is there, a file that existed
/// stays as it was when anything fails, none is left empty, and the reason is told.
/// OpenRocket bug 252: Every preview leaves a temporary PDF until OpenRocket ends.
/// PrintDialog.java:297-301 makes the file of a preview in the system's temporary folder, where it
/// stays until the program ends, that of a failed preview too, and for good when the program is
/// killed (deleteOnExit()). Here the previews are in QtRocket's own temporary folder
/// (util/TemporaryFiles): that of a failed preview is removed at once, before its message, and the
/// others go with the folder when QtRocket ends, not earlier, as a viewer may still show them.
///
/// Deviations from OpenRocket:
/// - "Save as PDF" proposes the design's name for the file (the user's decision of 2026-12-30);
///   OpenRocket proposes none.
/// - The edits still being typed are committed first (above); OpenRocket prints without them.
/// - A simulation whose extensions an analysis refuses is told before the question about the
///   missing results, so that the question counts only what will be run (OpenRocket bug 244).
/// - OpenRocket gives the advice to use "Save as PDF" for every IOException, one of the report's
///   making too (PrintDialog.java:416-424). Here it stands only where it helps: when the pages or
///   the PDF cannot be made, "Save as PDF" fails alike.
/// - A cancelled update of the simulations ends the output, where OpenRocket prints on with
///   whatever data there is. It has the part of the flight flown so far then, marked as up to
///   date, in place of the earlier results; QtRocket keeps those (OpenRocket bug 40), so that
///   going on would print outdated values as the updated ones the user asked for. Whoever wants
///   them unticks "Update simulation data".
/// - An aborted simulation is run in place, as the Simulations tab does; OpenRocket runs a copy of
///   it for the report alone, and the design keeps the earlier run.
/// - When several simulations have one flight configuration, the report shows the first of them in
///   the design's order that has data, ticked or not (DesignReportSimulations::flightDataOf()).
///   With the box ticked OpenRocket prefers one that was up to date before to one it has just run
///   (:677-682), and shows another one at the next print.
/// - The labels of the design report and of the parts detail are in the GUI's language; they are
///   constants in OpenRocket.
/// - openPreviewHelper()'s branch for a snap package (:436-443, xdg-open) is not ported: how a file
///   is opened is the launcher's business (QDesktopServices).
/// - The reasons are QtRocket's, where OpenRocket shows the Java exception's text, or none.
///
/// gui/print/PrintSimulationWorker.java is not ported: dead in OpenRocket (no caller).
class PrintDesignInfo final
{
    Q_DECLARE_TR_FUNCTIONS(PrintDesignInfo)

public:
    /// Is given the plan of each output, once, just before its PDF is made of it. A hook for the
    /// tests, as DataPlot::setReadoutHook() is one: of a PDF they read back the structure alone, so
    /// that what is on its pages can be looked at only in the very plan they were made of. The
    /// program gives none.
    using PlanObserver = std::function<void(const std::shared_ptr<const TemplatePrintPlan>& plan)>;

    PrintDesignInfo() = delete;

    /// BasicFrame.printAction() for the design of @p window with @p services (the window's): shows
    /// the Print design info dialog until it closes and makes the outputs asked for in it, as the
    /// class comment says. @p defaultPaperSize is the paper of print settings that are not stored
    /// (PrintSettingsPreferences::defaultPaperSize()); @p planObserver may be empty. Nothing for a
    /// window that was closed.
    static void show(MainWindow& window, const GuiServices& services, PaperSize defaultPaperSize,
                     PlanObserver planObserver = {});

    /// The plan of printing @p selection of @p document on @p settings, as every output of the
    /// program is made: with the design report's figure turned by @p figureRotation (radians), the
    /// reports measured in the font they are painted in, their labels in the GUI's language
    /// (PrintedReportTexts), and @p monteCarloData in the Monte Carlo report (without data it is
    /// the page that says that no results were available). Changes nothing of the design and runs
    /// no simulation: the design report shows the data there is, but with @p simulationsUpdated,
    /// for a caller that has asked every simulation for its status and run what was out of date,
    /// not that of a simulation without motors. An Error when it cannot be made: a
    /// font of the pages is missing (PdfFonts::instance(): then nothing can be printed), or what
    /// TemplatePrintPlan::create() refuses.
    [[nodiscard]] static Result<TemplatePrintPlan> planOf(
        const OpenRocketDocument& document, double figureRotation, const Preferences& preferences,
        const PrintSelection& selection, const PrintSettings& settings,
        MonteCarloReportData monteCarloData = {}, bool simulationsUpdated = false);

    /// What the Monte Carlo report prints of @p simulations, the ones chosen for it, in their order
    /// (PrintDialog.java:366-379): an entry (MonteCarloReportData::entryOf()) for each that has a
    /// result for its settings in @p cache, the window's, and is still one of @p document's; the
    /// name of every other one among the omitted.
    [[nodiscard]] static MonteCarloReportData monteCarloDataOf(
        const OpenRocketDocument&                    document,
        std::span<const std::shared_ptr<Simulation>> simulations,
        LandingDispersionAnalysisCache& cache, const Preferences& preferences);
};

}  // namespace QtRocket::Gui
