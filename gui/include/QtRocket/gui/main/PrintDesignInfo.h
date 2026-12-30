#pragma once

#include <functional>
#include <memory>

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
}  // namespace QtRocket

namespace QtRocket::Gui
{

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
/// b. The Monte Carlo report is prepared (prepareReport(), :322-330). Nothing prepares it yet: a
///    ticked Monte Carlo report prints its page that says that no results were available.
/// c. "Save as PDF" asks for the file (UserPrompts::askSaveFile(), :460-480): "PDF files (*.pdf)"
///    or all files, in the directory of the design's file, else in the preferences' default
///    directory. No name is proposed, as in Java; a name with an illegal character is refused
///    (Java's SaveFileChooser); the directory chosen does not become the default one (Java stores
///    none here). The extension "pdf" is forced (FileNames::forceExtension()), and an existing file
///    is replaced only when the user says so (DesignSaveFlow::confirmWrite()).
/// d. The outdated simulations of the design report are brought up to date: in Java inside the
///    report's making (DesignReport.java:602-690), so after the file question. Nothing runs them
///    yet: the report prints the data there is.
/// e. The plan of the request's selection on the request's settings, both those of the click
///    (planOf()), and its PDF, with the rocket's name as the title, under a wait cursor. A plan
///    without a page ("Transition templates" alone of a design without a transition) gives one
///    blank page, as in OpenRocket (PrintController.java:165-168).
/// f. "Save as PDF" writes the file in one step (PdfDocument::writeFile()). "Preview & Print"
///    writes a file of QtRocket's temporary ones (GuiServices::temporaryFiles()), asked for only
///    now that the PDF is there, and opens it in the system's viewer, from which the user prints:
///    there is no printer dialog.
/// The dialog closes when the output was made. After a cancelled question, and after a failure,
/// which is always told, it stays open with its ticks. The questions and messages run the event
/// loop, in which the dialog or the window may go or be closed: then nothing more is asked, shown
/// or written.
///
/// What a failure says:
/// - "Save as PDF", whatever failed (the pages, the PDF, the file): "Error writing file" with "An
///   error occurred while writing to the file:" and the reason (FileHelper.errorWriting());
/// - "Preview & Print", the pages or the PDF: "Unable to open preview" with "Unable to open PDF
///   preview." and the reason;
/// - "Preview & Print", the temporary file or the viewer: the same, and below it the advice 'Please
///   use the "Save as PDF" option instead.'; the reason only where one is known (a launcher gives
///   none).
///
/// The OpenRocket bugs fixed here:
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
/// - The edits still being typed are committed first (above); OpenRocket prints without them.
/// - OpenRocket gives the advice to use "Save as PDF" for every IOException, one of the report's
///   making too (PrintDialog.java:416-424). Here it stands only where it helps: when the pages or
///   the PDF cannot be made, "Save as PDF" fails alike.
/// - openPreviewHelper()'s branch for a snap package (:436-443, xdg-open) is not ported: how a file
///   is opened is the launcher's business (QDesktopServices).
/// - The reasons are QtRocket's, where OpenRocket shows the Java exception's text, or none.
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
    /// reports measured in the font they are painted in, and @p monteCarloData in the Monte Carlo
    /// report (without data it is the page that says that no results were available). Changes
    /// nothing of the design. An Error when it cannot be made: a font of the pages is missing
    /// (PdfFonts::instance(): then nothing can be printed), or what TemplatePrintPlan::create()
    /// refuses.
    [[nodiscard]] static Result<TemplatePrintPlan> planOf(const OpenRocketDocument& document,
                                                          double                    figureRotation,
                                                          const Preferences&        preferences,
                                                          const PrintSelection&     selection,
                                                          const PrintSettings&      settings,
                                                          MonteCarloReportData monteCarloData = {});
};

}  // namespace QtRocket::Gui
