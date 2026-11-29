#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QTransform>

#include <gtest/gtest.h>

#include "RecordingPaintDevice.h"

class QFont;
class QPainterPath;
class QString;

namespace QtRocket::Gui
{
class FigureElement;
}

namespace QtRocket::Gui::Test
{

/// The tolerance of a text's recorded position: QPainter hands it to the paint engine in QFixed,
/// 1/64 of a pixel.
inline constexpr double kTextPositionTolerance = 1.0 / 64;

/// The design view's figure as the caliper probes fit it (CaliperBehaviourProbe, "A simple model
/// rocket" in the side view, fitted to 1000 x 700 pixels at 96 dots per inch): the origin at the
/// pixel (30, 350), 2209.685 pixels per metre, y up. A projection like the figure's for tests of
/// figure elements.
[[nodiscard]] QTransform probeFigureProjection();

/// What @p element paints on a RecordingPaintDevice of @p deviceSize pixels when it is painted
/// with the world transform @p transform (a relative element: the figure's projection; an
/// absolute one: the identity) and the visible rectangle @p visible, at @p scale, as RocketFigure
/// paints its extras. Fails the test unless the painter's world transform, pen, brush and font
/// are as they were afterwards (the element restores the painter).
[[nodiscard]] std::vector<RecordedPaint> paintFigureElement(FigureElement&    element,
                                                            const QTransform& transform,
                                                            const QRect&      visible,
                                                            double            scale = 1.0,
                                                            QSize deviceSize = QSize(1000, 800));

/// The PATH records of @p records that fill (a brush and no pen: QPainter::fillPath()).
[[nodiscard]] std::vector<RecordedPaint> pathFills(std::span<const RecordedPaint> records);
/// The PATH records that stroke (a pen and no brush: QPainter::strokePath()).
[[nodiscard]] std::vector<RecordedPaint> pathStrokes(std::span<const RecordedPaint> records);
/// The records of @p kind.
[[nodiscard]] std::vector<RecordedPaint> recordsOfKind(std::span<const RecordedPaint> records,
                                                       RecordedPaint::Kind            kind);

/// What a figure element painted, sorted by kind, each in the order it was painted.
struct SortedPaint
{
    /// The LINE records (drawLine()).
    std::vector<RecordedPaint> lines;
    /// pathFills().
    std::vector<RecordedPaint> fills;
    /// pathStrokes().
    std::vector<RecordedPaint> strokes;
    /// The TEXT records, their runs joined (joinTextRuns()).
    std::vector<RecordedPaint> texts;
};

/// @p records sorted by kind (SortedPaint).
[[nodiscard]] SortedPaint sortPaint(std::span<const RecordedPaint> records);

/// The one record of @p records: a failure and an empty record when there is not exactly one.
[[nodiscard]] RecordedPaint onlyRecord(std::span<const RecordedPaint> records);

/// The value of @p bounds: a failure and an empty rectangle when there is none.
[[nodiscard]] QRectF boundsOrEmpty(const std::optional<QRectF>& bounds);

/// The points of @p path, one per element (the control points of curves included).
[[nodiscard]] std::vector<QPointF> pathPoints(const QPainterPath& path);

/// The size Java's Font.getStringBounds() gives @p text in @p font: its advance and the font's
/// line spacing (ascent, descent and leading), measured on a device like RecordingPaintDevice.
[[nodiscard]] QSizeF javaStringBounds(const QFont& font, const QString& text);

/// The visual (ink) bounds of @p text in @p font (Java's GlyphVector.getVisualBounds()), its
/// origin at the baseline's start, measured on a device like RecordingPaintDevice.
[[nodiscard]] QRectF visualTextBounds(const QFont& font, const QString& text);

/// "(x, y, width x height)" for a failure message.
[[nodiscard]] std::string rectangleText(const QRectF& rectangle);

/// Success when each of @p actual's x, y, width and height is within @p tolerance of
/// @p expected's.
[[nodiscard]] ::testing::AssertionResult rectanglesNear(const QRectF& actual,
                                                        const QRectF& expected,
                                                        double        tolerance = 1e-9);

/// Success when @p actual is within @p tolerance of @p expected in x and in y.
[[nodiscard]] ::testing::AssertionResult pointsNear(QPointF actual, QPointF expected,
                                                    double tolerance = 1e-9);

}  // namespace QtRocket::Gui::Test
