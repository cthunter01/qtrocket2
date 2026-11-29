#include "FigureElementTestSupport.h"

#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>

#include <gtest/gtest.h>

#include "QtRocket/gui/figure/FigureElement.h"
#include "RecordingPaintDevice.h"

namespace QtRocket::Gui::Test
{

QTransform probeFigureProjection()
{
    // CaliperBehaviourProbe: scale 2209.685 px/m, origin (30, 350).
    constexpr double kScale = 2209.685;
    QTransform       projection;
    projection.translate(30, 350);
    projection.scale(kScale, -kScale);
    return projection;
}

std::vector<RecordedPaint> paintFigureElement(FigureElement& element, const QTransform& transform,
                                              const QRect& visible, double scale, QSize deviceSize)
{
    RecordingPaintDevice device(deviceSize);
    QPainter             painter(&device);
    painter.setWorldTransform(transform);
    const QPen   pen(QColor(1, 2, 3));
    const QBrush brush(QColor(4, 5, 6));
    painter.setPen(pen);
    painter.setBrush(brush);
    const QFont font = painter.font();
    element.paint(painter, scale, visible);
    EXPECT_EQ(painter.worldTransform(), transform);
    EXPECT_EQ(painter.pen(), pen);
    EXPECT_EQ(painter.brush(), brush);
    EXPECT_EQ(painter.font(), font);
    painter.end();
    return device.records();
}

std::vector<RecordedPaint> pathFills(std::span<const RecordedPaint> records)
{
    std::vector<RecordedPaint> fills;
    for (const RecordedPaint& record : records)
    {
        if (record.kind == RecordedPaint::Kind::PATH && record.pen.style() == Qt::NoPen &&
            record.brush.style() != Qt::NoBrush)
        {
            fills.push_back(record);
        }
    }
    return fills;
}

std::vector<RecordedPaint> pathStrokes(std::span<const RecordedPaint> records)
{
    std::vector<RecordedPaint> strokes;
    for (const RecordedPaint& record : records)
    {
        if (record.kind == RecordedPaint::Kind::PATH && record.pen.style() != Qt::NoPen &&
            record.brush.style() == Qt::NoBrush)
        {
            strokes.push_back(record);
        }
    }
    return strokes;
}

std::vector<RecordedPaint> recordsOfKind(std::span<const RecordedPaint> records,
                                         RecordedPaint::Kind            kind)
{
    std::vector<RecordedPaint> found;
    for (const RecordedPaint& record : records)
    {
        if (record.kind == kind)
        {
            found.push_back(record);
        }
    }
    return found;
}

SortedPaint sortPaint(std::span<const RecordedPaint> records)
{
    return {.lines   = recordsOfKind(records, RecordedPaint::Kind::LINE),
            .fills   = pathFills(records),
            .strokes = pathStrokes(records),
            .texts   = joinTextRuns(recordsOfKind(records, RecordedPaint::Kind::TEXT))};
}

RecordedPaint onlyRecord(std::span<const RecordedPaint> records)
{
    if (records.size() != 1)
    {
        ADD_FAILURE() << records.size() << " records where one was expected";
        return {};
    }
    return records.front();
}

QRectF boundsOrEmpty(const std::optional<QRectF>& bounds)
{
    if (!bounds.has_value())
    {
        ADD_FAILURE() << "no bounds";
        return {};
    }
    return *bounds;
}

std::vector<QPointF> pathPoints(const QPainterPath& path)
{
    std::vector<QPointF> points;
    points.reserve(static_cast<std::size_t>(path.elementCount()));
    for (int i = 0; i < path.elementCount(); ++i)
    {
        points.emplace_back(path.elementAt(i));
    }
    return points;
}

QSizeF javaStringBounds(const QFont& font, const QString& text)
{
    const RecordingPaintDevice device(QSize(10, 10));
    const QFontMetricsF        metrics(font, &device);
    return {metrics.horizontalAdvance(text), metrics.lineSpacing()};
}

QRectF visualTextBounds(const QFont& font, const QString& text)
{
    const RecordingPaintDevice device(QSize(10, 10));
    return QFontMetricsF(font, &device).tightBoundingRect(text);
}

std::string rectangleText(const QRectF& rectangle)
{
    return std::format("({}, {}, {} x {})", rectangle.x(), rectangle.y(), rectangle.width(),
                       rectangle.height());
}

::testing::AssertionResult rectanglesNear(const QRectF& actual, const QRectF& expected,
                                          double tolerance)
{
    if (std::abs(actual.x() - expected.x()) <= tolerance &&
        std::abs(actual.y() - expected.y()) <= tolerance &&
        std::abs(actual.width() - expected.width()) <= tolerance &&
        std::abs(actual.height() - expected.height()) <= tolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure()
           << rectangleText(actual) << " is not " << rectangleText(expected);
}

::testing::AssertionResult pointsNear(QPointF actual, QPointF expected, double tolerance)
{
    if (std::abs(actual.x() - expected.x()) <= tolerance &&
        std::abs(actual.y() - expected.y()) <= tolerance)
    {
        return ::testing::AssertionSuccess();
    }
    return ::testing::AssertionFailure() << std::format("({}, {}) is not ({}, {})", actual.x(),
                                                        actual.y(), expected.x(), expected.y());
}

}  // namespace QtRocket::Gui::Test
