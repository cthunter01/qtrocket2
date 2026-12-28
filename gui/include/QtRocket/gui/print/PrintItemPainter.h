#pragma once

#include <span>

#include <QCoreApplication>
#include <QPainterPath>
#include <QPen>
#include <QString>

#include "QtRocket/gui/print/PdfFonts.h"
#include "QtRocket/gui/print/PdfText.h"
#include "QtRocket/print/PrintItem.h"
#include "QtRocket/print/PrintStroke.h"

class QPainter;

namespace QtRocket
{
class Color;
class FigurePath;
}  // namespace QtRocket

namespace QtRocket::Gui
{

/// Paints the drawing calls of the printed pages, the core's PrintItems (print/PrintItem.h): the
/// templates' and the reports' STROKEs, FILLs and TEXTs, with any QPainter whose unit the caller
/// made one PDF point, y down from the page's top left (OpenRocket hands the same calls to the
/// Graphics2D of iText's PDF, PrintableComponent.print() and PrintUtilities). The core has
/// decided every coordinate; a painter only draws. The reports' pictures (FIGURE, CHART and ICON)
/// are not its business: whoever paints a page paints them (draws()).
///
/// - STROKE: Java's Graphics2D.draw(): the outline with the item's BasicStroke (penOf()).
/// - FILL: Graphics2D.fill(): the inside by the path's winding rule, without an outline.
/// - TEXT: Graphics2D.drawString() of textOf() by PdfText, in the face of the item's font
///   (PdfFonts::faceOf()), turned about the item's origin. An item that is RIGHT or
///   HALF_LINE_BELOW is placed by the metrics of that face, as Java's code places it by the
///   ints of its FontMetrics: RIGHT starts stringWidth() left of the origin, the width rounded
///   to an int, and HALF_LINE_BELOW has its baseline getHeight() / 2 below it, an int division
///   of the ascent and the descent, each rounded up to an int (at 12 points in DejaVu Sans
///   (12 + 3) / 2 = 7). The shift lies in the text's own turned frame.
///
/// A stroke without a length leaves no mark: QPainterPath drops its points (Java's square caps
/// would draw a dot of it on a screen; a PDF, OpenRocket's too, shows one for round caps alone).
/// Neither does a path with a coordinate that is not finite or beyond
/// RocketFigurePainter::kMaxDeviceCoordinate (pathOf()): no such coordinate reaches Qt, which
/// would warn.
class PrintItemPainter
{
    Q_DECLARE_TR_FUNCTIONS(PrintItemPainter)

public:
    /// A painter whose texts are in @p fonts (which must outlive it: PdfFonts::instance()).
    explicit PrintItemPainter(const PdfFonts& fonts) noexcept;

    /// Whether paint() draws items of @p kind: STROKE, FILL and TEXT.
    [[nodiscard]] static bool draws(PrintItem::Kind kind) noexcept;

    /// Draws @p item, antialiased (what an image shows of a page; a PDF has no use for it). The
    /// painter's state is restored afterwards.
    /// @throws BugError for a FIGURE, CHART or ICON (draws())
    void paint(QPainter& painter, const PrintItem& item) const;
    /// Draws @p items in order.
    void paint(QPainter& painter, std::span<const PrintItem> items) const;

    /// @p path as Qt's: its segments one for one, NON_ZERO as Qt::WindingFill, EVEN_ODD as
    /// Qt::OddEvenFill; an empty path when a coordinate is not one Qt may be given (see the class
    /// comment).
    [[nodiscard]] static QPainterPath pathOf(const FigurePath& path);

    /// @p stroke in @p color as a pen of the painter's unit, not a cosmetic one: BUTT, ROUND and
    /// SQUARE are the flat, round and square caps, ROUND and BEVEL their joins, and MITER is
    /// Qt::SvgMiterJoin with Java's miter limit (a corner beyond the limit is bevelled, where
    /// Qt::MiterJoin would cut its tip). Qt measures dashes in widths of the pen, so the
    /// lengths and the phase are divided by the width; an array of an odd length, which Java
    /// repeats with dashes and gaps exchanged, is written twice (Qt wants pairs). The width 0,
    /// Java's thinnest line, is Qt's pen of the width 0, one pixel of the device wide, whose
    /// dashes Qt measures in units of its own: they stay undivided.
    [[nodiscard]] static QPen penOf(const PrintStroke& stroke, const Color& color);

    /// What a TEXT shows: its own text when it is VERBATIM, else the translation of the
    /// template's fixed text; empty for another kind.
    [[nodiscard]] static QString textOf(const PrintItem& item);

private:
    /// Draws the TEXT @p item.
    void paintText(QPainter& painter, const PrintItem& item) const;

    const PdfFonts* m_fonts;
    PdfText         m_text;
};

}  // namespace QtRocket::Gui
