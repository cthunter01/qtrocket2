#pragma once

// What the area print painted, read back from a RecordingPaintDevice in PDF points: the texts with
// their runs joined, and the comparison of the records with the core's PrintItems. The numbers are
// worked out here from the item and PdfFonts, never by the painters' own code. PrintItemPainter's
// tests use it, and the tests of whole pages.

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <QPointF>
#include <QSizeF>
#include <QString>

#include "QtRocket/gui/print/PdfFonts.h"
#include "figure/RecordingPaintDevice.h"

class QPainter;

namespace QtRocket
{
class FigurePath;
class PrintItem;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// How far a painted coordinate may be from where the item puts it, in points: rounding alone
/// (the painter's transforms, a quadratic curve raised to a cubic one).
inline constexpr double kPaintedTolerance = 1e-6;

/// What @p paint paints on a page of @p points points, with a painter whose unit is one point (the
/// device has a pixel for each): the records of a RecordingPaintDevice, each text in one TEXT
/// record. Qt hands one drawText() to a device in several items, one per script, even in one
/// font ("1" and U+03C3 of "1\u03c3 ellipse"); joinTextRuns() joins them, called here for the runs
/// of one text at a time (one transform, each run right of the one before it), as it would join
/// the cells of a table's row, too, which share their baseline.
[[nodiscard]] std::vector<RecordedPaint> paintedOn(QSizeF                                points,
                                                   const std::function<void(QPainter&)>& paint);

/// The first difference of the path of @p record, where it lands on the page (devicePath()), from
/// @p path, or an empty text: the segments in order, each point within @p tolerance. A path of
/// Qt's has no quadratic curves (they are raised to cubic ones), no segment of repeated points and
/// no close (a line back to the subpath's start, unless the path is there already), so @p path is
/// compared in that form: without the segments that go nowhere, and without the subpaths that
/// have no other.
[[nodiscard]] std::string paintedPathDifference(const RecordedPaint& record, const FigurePath& path,
                                                double tolerance = kPaintedTolerance);

/// A text on the page.
struct PaintedText
{
    QString string;
    /// The start of its baseline, in points.
    QPointF start;
    /// Its font size, in points.
    double size{0.0};
    /// Its rotation in radians, clockwise on the page, in (-pi, pi].
    double rotation{0.0};
    /// The face it is in; nothing when its font is no em font of PdfFonts.
    std::optional<PdfFonts::Face> face;
    /// Whether its outlines were stroked over it.
    bool bold{false};
    /// The width of the line the outlines were stroked with, in points (0 when not bold).
    double boldStrokeWidth{0.0};
};

/// The text the records @p records (of paintedOn()) begin with, or nothing when the first is no
/// TEXT. It is bold when the next record is a PATH without a brush under the same transform.
[[nodiscard]] std::optional<PaintedText> paintedTextOf(std::span<const RecordedPaint> records);

/// What paintedMatches() found.
struct PaintedMatch
{
    /// How the records differ from the item, empty when they do not.
    std::string difference;
    /// How many records the item took.
    std::size_t taken{0};
};

/// Compares the first records of @p records (of paintedOn()) with the drawing call @p item (a
/// STROKE, FILL or TEXT): its path (paintedPathDifference()) with its pen or brush, or its text at
/// the start that the origin, the rotation, the alignment and the metrics of PdfFonts give. An
/// item that leaves no mark (a path without a length) takes no record.
[[nodiscard]] PaintedMatch paintedMatches(std::span<const RecordedPaint> records,
                                          const PrintItem&               item);

/// The first difference of @p records (of paintedOn()) from the drawing calls @p items, each in
/// turn (paintedMatches()) and nothing else, or an empty text.
[[nodiscard]] std::string paintedItemsDifference(std::span<const RecordedPaint> records,
                                                 std::span<const PrintItem>     items);

}  // namespace QtRocket::Gui::Test
