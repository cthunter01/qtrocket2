#include "QtRocket/gui/main/PrintDesignInfo.h"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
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
#include "QtRocket/gui/configdialog/ComponentConfigDialog.h"
#include "QtRocket/gui/dialogs/print/PrintDialog.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/RocketPanel.h"
#include "QtRocket/gui/main/DesignSaveFlow.h"
#include "QtRocket/gui/main/MainWindow.h"
#include "QtRocket/gui/print/PdfDocument.h"
#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PrintPagePainter.h"
#include "QtRocket/gui/util/DecalEditor.h"
#include "QtRocket/gui/util/ExternalLauncher.h"
#include "QtRocket/gui/util/FileNames.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/TemporaryFiles.h"
#include "QtRocket/gui/util/UserPrompts.h"
#include "QtRocket/gui/util/WaitCursor.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/print/MonteCarloReportData.h"
#include "QtRocket/print/PaperSize.h"
#include "QtRocket/print/PrintSelection.h"
#include "QtRocket/print/PrintSettings.h"
#include "QtRocket/print/ReportInputs.h"
#include "QtRocket/print/TemplatePrintPlan.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

namespace
{

using Output = PrintDialog::Output;

/// Whether @p window went, or was closed (MainWindow::isClosed(): hidden, to be deleted).
[[nodiscard]] bool windowGone(const QPointer<MainWindow>& window)
{
    const MainWindow* const open = window.data();
    return open == nullptr || open->isClosed();
}

/// The extension of the PDF files.
[[nodiscard]] QString pdfExtension()
{
    return QStringLiteral("pdf");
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
    [[nodiscard]] const OpenRocketDocument& document() const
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

    /// Step b: prepares the Monte Carlo report of the request into m_monteCarloData
    /// (PrintDialog.java:332-380); whether to go on. Nothing to ask yet: the report prints its
    /// page without results.
    [[nodiscard]] bool prepareMonteCarloReport() const { return !gone(); }

    /// Step c: the file of "Save as PDF" (PrintDialog.java:460-480); nullopt when the user gave
    /// none or keeps the file that is there, and when the dialog or the window went.
    [[nodiscard]] std::optional<std::filesystem::path> askFile() const
    {
        UserPrompts& prompts = m_services.prompts();
        // new SaveFileChooser(), setFileFilter(FileHelper.PDF_FILTER): chosen, beside its
        // accept-all filter; no title and no name of its own.
        UserPrompts::SaveFileRequest request;
        request.nameFilters        = {FileNames::pdfFilter(), FileNames::allFilesFilter()};
        request.directory          = fileDirectory();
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

    /// Step d: brings the outdated simulations of the design report up to date
    /// (DesignReport.java:602-690); whether to go on. Nothing runs them yet: the report prints the
    /// data there is.
    [[nodiscard]] bool updateSimulations() const { return !gone(); }

    /// Step e: the PDF of the request, whose plan the observer is given first.
    [[nodiscard]] Result<std::vector<std::byte>> makePdf() const
    {
        const WaitCursor          wait;
        const OpenRocketDocument& design      = document();
        const Preferences&        preferences = m_services.preferences();
        Result<TemplatePrintPlan> made =
            PrintDesignInfo::planOf(design, m_figureRotation, preferences, m_request.selection,
                                    m_request.settings, m_monteCarloData);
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
        if (const Result<FileReplacement> written = PdfDocument::writeFile(file, *pdf);
            !written.has_value())
        {
            showMessage(writingMessage(written.error()));
            return false;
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

Result<TemplatePrintPlan> PrintDesignInfo::planOf(const OpenRocketDocument& document,
                                                  double                    figureRotation,
                                                  const Preferences&        preferences,
                                                  const PrintSelection&     selection,
                                                  const PrintSettings&      settings,
                                                  MonteCarloReportData      monteCarloData)
{
    const Result<PdfFonts>& fonts = PdfFonts::instance();
    if (!fonts.has_value())
    {
        return std::unexpected(fonts.error());
    }
    // The labels are the core's own, OpenRocket's English.
    return TemplatePrintPlan::create(
        ReportInputs{.document             = document,
                     .figureRotation       = figureRotation,
                     .preferences          = preferences,
                     .measurer             = fonts->measurer(PdfFonts::Face::SERIF),
                     .monteCarloReportData = std::move(monteCarloData)},
        selection, settings);
}

}  // namespace QtRocket::Gui
