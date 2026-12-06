#include "FrameCoverage.h"

#include <array>

#include <QColor>
#include <QImage>
#include <QMatrix4x4>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QVector3D>
#include <Qt>

#include <gtest/gtest.h>

#include "GuiTestSupport.h"

// The gl suites' readback of a frame (U-M6-4: uniform or not, the bounding box of what differs from
// the background), without OpenGL: on images the tests fill here with exact rectangles, so that
// no pixel QtRocket draws is compared.

namespace QtRocket::Gui::Test
{

namespace
{

using FrameCoverageTest = GuiTest;

constexpr QRgb kBlue = qRgb(0, 0, 255);

/// An image of @p size in @p format filled with kBlue, with @p rect filled with @p colour (none
/// when @p rect is null).
[[nodiscard]] QImage frameWith(QSize size, QImage::Format format, const QRect& rect,
                               const QColor& colour)
{
    QImage image(size, format);
    image.fill(QColor::fromRgba(kBlue));
    if (!rect.isNull())
    {
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(rect, colour);
    }
    return image;
}

TEST_F(FrameCoverageTest, AFrameOfTheBackgroundAloneIsUniform)
{
    const FrameCoverage coverage =
        frameCoverage(frameWith(QSize(64, 32), QImage::Format_RGBA8888, {}, {}), kBlue);
    EXPECT_TRUE(coverage.valid);
    EXPECT_EQ(coverage.size, QSize(64, 32));
    EXPECT_TRUE(coverage.uniform);
    EXPECT_TRUE(coverage.drawnBounds.isNull());
}

TEST_F(FrameCoverageTest, TheBoundsHoldEveryPixelThatDiffers)
{
    const QImage image =
        frameWith(QSize(64, 32), QImage::Format_RGBA8888, QRect(10, 4, 20, 8), QColor(Qt::yellow));
    const FrameCoverage coverage = frameCoverage(image, kBlue);
    EXPECT_TRUE(coverage.valid);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_EQ(coverage.drawnBounds, QRect(10, 4, 20, 8));
    EXPECT_EQ(coverage.drawnBounds.bottomRight(), QPoint(29, 11));
}

TEST_F(FrameCoverageTest, APixelAtACornerCounts)
{
    const FrameCoverage coverage = frameCoverage(
        frameWith(QSize(16, 8), QImage::Format_ARGB32, QRect(15, 7, 1, 1), QColor(Qt::red)), kBlue);
    EXPECT_EQ(coverage.drawnBounds, QRect(15, 7, 1, 1));
}

TEST_F(FrameCoverageTest, ComparesAllFourChannelsUnpremultiplied)
{
    // The same blue, half transparent: not the background. A premultiplied image reads back as
    // the colour it holds.
    const QImage translucent =
        frameWith(QSize(16, 8), QImage::Format_RGBA8888, QRect(2, 3, 4, 1), QColor(0, 0, 255, 128));
    EXPECT_EQ(frameCoverage(translucent, kBlue).drawnBounds, QRect(2, 3, 4, 1));
    const QImage premultiplied = frameWith(QSize(16, 8), QImage::Format_ARGB32_Premultiplied,
                                           QRect(1, 1, 2, 2), QColor(Qt::green));
    EXPECT_EQ(frameCoverage(premultiplied, kBlue).drawnBounds, QRect(1, 1, 2, 2));
}

TEST_F(FrameCoverageTest, ANullImageIsNotValidNorUniform)
{
    const FrameCoverage coverage = frameCoverage(QImage(), kBlue);
    EXPECT_FALSE(coverage.valid);
    EXPECT_FALSE(coverage.uniform);
    EXPECT_TRUE(coverage.size.isEmpty());
    EXPECT_TRUE(coverage.drawnBounds.isNull());
}

TEST_F(FrameCoverageTest, BoundsWithinATolerance)
{
    const QRect expected(64, 32, 96, 48);
    EXPECT_TRUE(boundsWithin(expected, expected, 0));
    EXPECT_TRUE(boundsWithin(QRect(QPoint(62, 34), QPoint(161, 77)), expected, 2));
    EXPECT_FALSE(boundsWithin(QRect(QPoint(61, 32), QPoint(159, 79)), expected, 2));
    EXPECT_FALSE(boundsWithin(QRect(QPoint(64, 32), QPoint(159, 82)), expected, 2));
    EXPECT_FALSE(boundsWithin(QRect(), expected, 2));
    EXPECT_FALSE(boundsWithin(expected, QRect(), 2));
}

TEST_F(FrameCoverageTest, AFailureNamesBothRectangles)
{
    const ::testing::AssertionResult result =
        boundsWithin(QRect(QPoint(60, 32), QPoint(159, 79)), QRect(64, 32, 96, 48), 2);
    EXPECT_STREQ(result.message(),
                 "drawn (60, 32)-(159, 79), expected (64, 32)-(159, 79) within "
                 "2 pixels");
    EXPECT_STREQ(boundsWithin(QRect(), QRect(0, 0, 4, 4), 2).message(),
                 "drawn none, expected (0, 0)-(3, 3) within 2 pixels");
}

TEST_F(FrameCoverageTest, ProjectsPointsInClipSpaceOntoThePixelsTheyCover)
{
    // OpenGlEnvironmentTest's quad: x from -0.5 to 0.25, y from -0.25 to 0.5 in a frame of 256 x
    // 128, the pixels from (64, 32) to (159, 79).
    const std::array<QVector3D, 2> corners{QVector3D(-0.5F, -0.25F, 0.0F),
                                           QVector3D(0.25F, 0.5F, 0.0F)};
    EXPECT_EQ(projectedPixelBounds(QMatrix4x4(), corners, QSize(256, 128)),
              QRect(QPoint(64, 32), QPoint(159, 79)));
    EXPECT_TRUE(projectedPixelBounds(QMatrix4x4(), {}, QSize(256, 128)).isNull());
}

TEST_F(FrameCoverageTest, ProjectsThroughAPerspectiveDividingByW)
{
    // A camera 4 units in front of the origin with a field of view of 90 degrees: a point 4 units
    // off the axis in the plane of the origin lies on the frame's edge.
    QMatrix4x4 projection;
    projection.perspective(90.0F, 1.0F, 0.1F, 100.0F);
    QMatrix4x4 view;
    view.lookAt(QVector3D(0.0F, 0.0F, 4.0F), QVector3D(0.0F, 0.0F, 0.0F),
                QVector3D(0.0F, 1.0F, 0.0F));
    const std::array<QVector3D, 2> corners{QVector3D(-2.0F, 0.0F, 0.0F),
                                           QVector3D(0.0F, 4.0F, 0.0F)};
    // x from (-0.5 + 1) / 2 * 200 = 50 to 100, y from (1 - 1) / 2 * 100 = 0 to 50 (within a
    // pixel: tan() and Qt's matrices round).
    EXPECT_TRUE(boundsWithin(projectedPixelBounds(projection * view, corners, QSize(200, 100)),
                             QRect(QPoint(50, 0), QPoint(99, 49)), 1));
}

}  // namespace

}  // namespace QtRocket::Gui::Test
