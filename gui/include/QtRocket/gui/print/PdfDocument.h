#pragma once

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <vector>

#include <QBuffer>
#include <QByteArray>
#include <QPainter>
#include <QPdfWriter>
#include <QString>

#include "QtRocket/print/PageSize.h"
#include "QtRocket/util/Error.h"
#include "QtRocket/util/FileIo.h"

namespace QtRocket::Gui
{

/// A PDF made in memory page by page, all pages of one size, as a print plan has one: the file
/// Print design info writes (OpenRocket's PrintController with iText's Document and PdfWriter).
/// The program's one user of QPdfWriter (cmake/CheckLayers.cmake, rule 2). Its caller begins a
/// page, paints on it with painter(), whose unit is one point, y down from the page's top left
/// corner, begins the next, and finish()es the document into its bytes, which writeFile() puts
/// into a file in one step.
///
/// - The page is exactly the PageSize: its MediaBox, without a margin; a landscape page is the
///   turned size itself, without /Rotate (PageSize.h). Every PaperSize is a whole number of points
///   wide and high. QPdfWriter rounds any other size to whole points, so create() refuses it: a
///   wrong size is never written.
/// - The title and the creator (BuildInfo::versionText()) stand in the document's information;
///   OpenRocket's PDF has neither. The producer is Qt, the version 1.4. (Qt writes the title's
///   UTF-16 without escaping a byte 0D, which PDF reads as a line's end, 0A: a strict reader shows
///   U+010D in a title as U+010A.)
/// - The viewer preferences are OpenRocket's (PrintController.java:84-85): a reader prints the
///   page without scaling it (PrintScaling None), so that a template has its true size on the
///   paper, and picks the tray by the page's size (withViewerPreferences()).
/// - A document without a page gets one blank page (PrintController.java:163-166, where iText
///   cannot close an empty one). OpenRocket knows it by the 140 bytes written so far; here no
///   page was begun.
///
/// OpenRocket bug 250: A failed print is silent and leaves an empty or truncated file
/// (PrintController.java:172-173 drops the exception, and PrintDialog has opened the file before
/// anything is laid out). Here nothing touches the file before the PDF is complete, every failure
/// is an Error for the caller to show, and writeFile() replaces the file in one step, so that a
/// print that fails leaves the file that was there.
///
/// QPdfWriter writes a picture as a JPEG of the quality 94 unless the painter has the hint
/// QPainter::LosslessImageRendering. On Windows, before Qt 6.9.1, the program's texts are outlines
/// in the file, as PdfFonts says: they look the same, but can be neither selected nor searched. The
/// file holds the time and a random id, so two of one plan differ.
///
/// Not ported: iText's writer, and OpenRocket's PDFPrintStreamDoc, which nothing in it uses (a
/// javax.print Doc for a printer service: QtRocket makes PDFs only, the user's decision for
/// Milestone 8).
///
/// Used on the GUI thread, which the fonts of its texts belong to.
class PdfDocument
{
    /// Passkey of the constructor, which is public for std::make_unique only.
    struct Key
    {
        explicit Key() = default;
    };

public:
    /// The largest side of a page in points, 200 inches: a PDF 1.4 can say no more.
    static constexpr float kMaximumSide = 14400.0F;

    /// An empty document of pages of @p size with the title @p title (the design's name). An Error
    /// when a side is not a whole number of points from 1 to kMaximumSide, or when Qt does not take
    /// the size.
    [[nodiscard]] static Result<std::unique_ptr<PdfDocument>> create(const PageSize& size,
                                                                     const QString&  title);

    /// For create() alone (Key is private).
    PdfDocument(Key key, const QString& title);
    /// A document that was not finished is dropped.
    ~PdfDocument();

    PdfDocument(const PdfDocument&)            = delete;
    PdfDocument& operator=(const PdfDocument&) = delete;
    PdfDocument(PdfDocument&&)                 = delete;
    PdfDocument& operator=(PdfDocument&&)      = delete;

    /// Begins the next page, which ends the one before it. painter() is then in its first state:
    /// whatever the page before did to its transform, clip, pen, brush, font or opacity is gone.
    /// Every save() of the caller's needs its restore() before the page ends.
    /// @throws BugError after finish()
    [[nodiscard]] Result<void> beginPage();

    /// The painter of the page begun, its unit one point, its origin the page's top left corner, y
    /// down. The caller must not end it.
    /// @throws BugError when no page is begun: before the first, after finish()
    [[nodiscard]] QPainter& painter();

    /// The number of pages begun.
    [[nodiscard]] int pageCount() const noexcept { return m_pageCount; }

    /// Ends the document: the bytes of the PDF file, with a blank page when no page was begun. The
    /// document takes no further call but pageCount(). Should this Qt write a file that
    /// withViewerPreferences() cannot add to, the bytes are the PDF as Qt wrote it, which a reader
    /// may scale (PdfDocumentTests fails with such a Qt).
    /// @throws BugError when it was called before
    [[nodiscard]] Result<std::vector<std::byte>> finish();

    /// @p pdf with the viewer preferences PrintScaling None and PickTrayByPDFSize true.
    /// QPdfWriter has no way to set them, so they are appended as PDF's incremental update (ISO
    /// 32000-1, 7.5.6): the catalog once more, with them, then a cross-reference section of that
    /// one object and a trailer that leads to the file's first. Every byte of @p pdf stays.
    ///
    /// Reads what QPdfWriter writes and what an update adds to it: a last "startxref" whose offset
    /// leads to a classic cross-reference section (no stream) with entries of 20 bytes, a trailer
    /// of /Size, /Info, /Root and /ID (and /Prev), and the catalog's object at the place its newest
    /// entry gives. An Error for anything else, a catalog that has viewer preferences already
    /// included.
    [[nodiscard]] static Result<QByteArray> withViewerPreferences(const QByteArray& pdf);

    /// Writes the bytes @p pdf of a finished document to the file @p path, over the file that is
    /// there: the core's replaceFile(), a new file beside it that takes its name once it is whole.
    /// An Error leaves @p path as it was. The result says whether the file replaced was read-only.
    [[nodiscard]] static Result<FileReplacement> writeFile(const std::filesystem::path& path,
                                                           std::span<const std::byte>   pdf);

private:
    /// Gives the pages the size @p size; whether Qt took it.
    [[nodiscard]] bool setPageSize(const PageSize& size);

    /// Ends the page begun, if there is one: its state of the painter goes.
    void endPage();

    // In this order: the painter goes first, then the writer it paints on, then the buffer.
    QByteArray m_bytes;
    QBuffer    m_buffer;
    QPdfWriter m_writer;
    QPainter   m_painter;
    int        m_pageCount{0};
    bool       m_pageOpen{false};
    bool       m_finished{false};
};

}  // namespace QtRocket::Gui
