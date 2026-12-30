#pragma once

#include <QColor>
#include <QPointF>
#include <QString>
#include <Qt>

#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/print/PrintItem.h"

class QPainter;

namespace QtRocket::Gui
{

/// Draws the texts of the printed pages in their two fonts (PdfFonts), for the items of a page
/// (PrintItemPainter) and the texts of the Monte Carlo report's charts: with any QPainter whose
/// unit the caller made one point, y down (a PDF's page, an image, a test's recording device).
///
/// A text of s points is drawn with the em font of its face in a coordinate system scaled by
/// s / PdfFonts::kEmPixels, never with a font of s points (PdfFonts says why). So a PDF holds the
/// text as text, one embedded font per face (on Windows from Qt 6.9.1: PdfFonts).
///
/// A bold text is the text and, over it, its outlines stroked with a line of
/// PrintItem::reportBoldStrokeWidth() in the same colour, as iText draws the bold of a font
/// without a bold face (text render mode 2, fill and stroke, with the line's cap, join and miter
/// limit of an untouched PDF graphics state: butt, miter, 10). Never a bold QFont.
///
/// OpenRocket bug 239: Characters DejaVu Serif lacks vanish from the reports. Here, in the
/// reports' and in the templates' texts, a character the font lacks is drawn as the font's box
/// for a missing character, glyph 0, as wide as the core measured it (ReportTextMeasurer). The
/// page shows that something stands there; the text layer of the PDF holds nothing readable for
/// it, so whoever copies or searches the text does not find the character.
///
/// A control character below U+0020 is left out, as the reports' layout leaves it out and measures
/// it without a width (Qt would draw the box). A soft hyphen (U+00AD) is drawn as the hyphen '-',
/// which it looks like and is as wide as in both fonts: iText prints it and the core measures it
/// so (but for a table's cell, whose text has lost it: ReportParagraph), and Qt would show nothing
/// in its place. The letters of a right-to-left script are put in
/// their visual order in a text that runs from left to right, as Java's drawString() does for the
/// templates; iText, whose reports are in a font without Hebrew and Arabic letters, does not.
///
/// Nothing is drawn for an empty text, for a size that is not a finite number above 0, or at a
/// place that is not finite (Qt would warn).
class PdfText
{
public:
    /// How a text looks.
    struct Style
    {
        PdfFonts::Face face{PdfFonts::Face::SANS};
        /// The font size in points.
        float  size{PrintItem::kDefaultPointSize};
        bool   bold{false};
        QColor color{Qt::black};
    };

    /// Texts in @p fonts (which must outlive it: PdfFonts::instance()).
    explicit PdfText(const PdfFonts& fonts) noexcept : m_fonts(&fonts) { }

    /// Draws @p text in @p style, its baseline starting at @p baselineStart (points) and turned
    /// about it by @p rotation radians (positive: clockwise on the page). The painter's state is
    /// restored afterwards.
    void draw(QPainter& painter, QPointF baselineStart, double rotation, const QString& text,
              const Style& style) const;

    /// How wide @p text is in @p style, in points: PdfFonts::textWidth(), as the core measures
    /// it. Bold changes no width.
    [[nodiscard]] float width(const QString& text, const Style& style) const;

private:
    const PdfFonts* m_fonts;
};

}  // namespace QtRocket::Gui
