// The tests' own paint device (RecordingPaintDevice.h): the clip, the pictures and the hint for
// them that a record holds beside what is drawn.

#include "RecordingPaintDevice.h"

#include <functional>
#include <optional>
#include <vector>

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QRegion>
#include <QSize>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

using RecordingPaintDeviceTest = GuiTest;

/// The records of @p paint on a device of 1000 by 1000 pixels.
[[nodiscard]] std::vector<RecordedPaint> recorded(const std::function<void(QPainter&)>& paint)
{
    RecordingPaintDevice device(QSize(1000, 1000));
    QPainter             painter(&device);
    paint(painter);
    painter.end();
    return device.records();
}

/// Draws something, for a record of the painter's state.
void mark(QPainter& painter)
{
    painter.drawRect(QRectF(0.5, 0.5, 1, 1));
}

/// The clips of @p records: each one's bounding rectangle, or nothing.
[[nodiscard]] std::vector<std::optional<QRectF>> clipBoundsOf(
    const std::vector<RecordedPaint>& records)
{
    std::vector<std::optional<QRectF>> bounds;
    bounds.reserve(records.size());
    for (const RecordedPaint& record : records)
    {
        bounds.push_back(record.clip.has_value()
                             ? std::optional<QRectF>(record.clip->boundingRect())
                             : std::nullopt);
    }
    return bounds;
}

using Clips = std::vector<std::optional<QRectF>>;

TEST_F(RecordingPaintDeviceTest, AClipIsRecordedInTheDevicesCoordinates)
{
    // Under a scale of 2: an integral rectangle, which Qt hands over as a region, a fractional one
    // and a path.
    QPainterPath circle;
    circle.addEllipse(QRectF(10, 10, 20, 20));
    const std::vector<RecordedPaint> records = recorded([&](QPainter& painter) {
        painter.scale(2, 2);
        mark(painter);
        painter.setClipRect(QRectF(10, 20, 30, 40));
        mark(painter);
        painter.setClipRect(QRectF(10.25, 20, 30, 40.5));
        mark(painter);
        painter.setClipPath(circle);
        mark(painter);
        // What follows turns no clip that is set.
        painter.translate(100, 100);
        mark(painter);
    });
    EXPECT_EQ(clipBoundsOf(records),
              (Clips{std::nullopt, QRectF(20, 40, 60, 80), QRectF(20.5, 40, 60, 81),
                     QRectF(20, 20, 40, 40), QRectF(20, 20, 40, 40)}));
    const QPainterPath clip = records.back().clip.value_or(QPainterPath());
    EXPECT_TRUE(clip.contains(QPointF(40, 40)));
    EXPECT_FALSE(clip.contains(QPointF(21, 21)));
}

TEST_F(RecordingPaintDeviceTest, NestedClipsIntersectAndRestoreBringsTheOuterOneBack)
{
    const std::vector<RecordedPaint> records = recorded([](QPainter& painter) {
        painter.save();
        painter.setClipRect(QRectF(10, 20, 30, 40), Qt::IntersectClip);
        mark(painter);
        painter.save();
        painter.setClipRect(QRectF(15.5, 0, 100, 30), Qt::IntersectClip);
        mark(painter);
        painter.setClipRect(QRectF(0, 0, 20, 25), Qt::IntersectClip);
        mark(painter);
        painter.restore();
        mark(painter);
        painter.restore();
        mark(painter);
    });
    EXPECT_EQ(clipBoundsOf(records),
              (Clips{QRectF(10, 20, 30, 40), QRectF(15.5, 20, 24.5, 10), QRectF(15.5, 20, 4.5, 5),
                     QRectF(10, 20, 30, 40), std::nullopt}));
}

TEST_F(RecordingPaintDeviceTest, RestoreBringsBackAClipSetUnderAnotherTransform)
{
    const std::vector<RecordedPaint> records = recorded([](QPainter& painter) {
        painter.scale(2, 2);
        painter.setClipRect(QRectF(10, 20, 30, 40));
        painter.scale(3, 3);
        painter.save();
        painter.setClipRect(QRectF(0, 0, 1, 1));
        mark(painter);
        painter.restore();
        mark(painter);
    });
    EXPECT_EQ(clipBoundsOf(records), (Clips{QRectF(0, 0, 6, 6), QRectF(20, 40, 60, 80)}));
    EXPECT_EQ(records.back().transform.m11(), 6.0);
}

TEST_F(RecordingPaintDeviceTest, AClipIsReplacedSwitchedOffAndTakenAway)
{
    const std::vector<RecordedPaint> records = recorded([](QPainter& painter) {
        painter.setClipRect(QRectF(10, 10, 10, 10));
        painter.setClipRect(QRectF(50, 50, 10, 10), Qt::ReplaceClip);
        mark(painter);
        painter.save();
        painter.setClipping(false);
        mark(painter);
        painter.setClipping(true);
        mark(painter);
        painter.setClipping(false);
        painter.restore();
        mark(painter);
        painter.setClipRect(QRectF(), Qt::NoClip);
        mark(painter);
    });
    const QRectF                     second(50, 50, 10, 10);
    EXPECT_EQ(clipBoundsOf(records), (Clips{second, std::nullopt, second, second, std::nullopt}));
}

TEST_F(RecordingPaintDeviceTest, AClipThatLetsNothingThroughIsAClip)
{
    const std::vector<RecordedPaint> records = recorded([](QPainter& painter) {
        painter.setClipRect(QRectF(10, 10, 10, 10));
        painter.setClipRect(QRectF(50, 50, 10, 10), Qt::IntersectClip);
        mark(painter);
        painter.setClipRegion(QRegion());
        mark(painter);
    });
    ASSERT_EQ(records.size(), 2U);
    for (const RecordedPaint& record : records)
    {
        EXPECT_TRUE(record.clip.has_value());
        EXPECT_TRUE(record.clip.value_or(QPainterPath()).isEmpty());
    }
}

TEST_F(RecordingPaintDeviceTest, TheOpacityIsRecorded)
{
    const std::vector<RecordedPaint> records = recorded([](QPainter& painter) {
        mark(painter);
        painter.save();
        painter.setOpacity(0.25);
        mark(painter);
        painter.restore();
        mark(painter);
    });
    ASSERT_EQ(records.size(), 3U);
    EXPECT_EQ(records[0].opacity, 1.0);
    EXPECT_EQ(records[1].opacity, 0.25);
    EXPECT_EQ(records[2].opacity, 1.0);
}

/// A picture of 3 by 2 pixels, each of another colour.
[[nodiscard]] QImage picture()
{
    QImage image(3, 2, QImage::Format_ARGB32_Premultiplied);
    for (int x = 0; x < image.width(); ++x)
    {
        for (int y = 0; y < image.height(); ++y)
        {
            image.setPixelColor(x, y, QColor(40 * x, 100 * y, 200));
        }
    }
    return image;
}

/// Expects @p record to be @p image drawn into (10, 20, 30, 40).
void expectPicture(const RecordedPaint& record, const QImage& image)
{
    EXPECT_EQ(record.kind, RecordedPaint::Kind::IMAGE);
    EXPECT_EQ(record.path.boundingRect(), QRectF(10, 20, 30, 40));
    EXPECT_EQ(record.image.convertToFormat(QImage::Format_ARGB32), image);
}

TEST_F(RecordingPaintDeviceTest, APictureIsRecordedWithItsHint)
{
    const QImage                     image = picture();
    const QRectF                     target(10, 20, 30, 40);
    const std::vector<RecordedPaint> records = recorded([&](QPainter& painter) {
        painter.drawImage(target, image);
        painter.save();
        painter.setRenderHint(QPainter::LosslessImageRendering);
        painter.drawPixmap(target, QPixmap::fromImage(image), QRectF(0, 0, 3, 2));
        painter.restore();
        painter.drawTiledPixmap(target, QPixmap::fromImage(image));
        mark(painter);
    });
    ASSERT_EQ(records.size(), 4U);
    const QImage expected = image.convertToFormat(QImage::Format_ARGB32);
    expectPicture(records[0], expected);
    EXPECT_FALSE(records[0].losslessImages);
    expectPicture(records[1], expected);
    EXPECT_TRUE(records[1].losslessImages);
    expectPicture(records[2], expected);
    EXPECT_FALSE(records[2].losslessImages);
    EXPECT_TRUE(records[3].image.isNull());
}

}  // namespace

}  // namespace QtRocket::Gui::Test
