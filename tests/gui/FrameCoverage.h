#pragma once

#include <span>

#include <QImage>
#include <QMatrix4x4>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QVector3D>

#include <gtest/gtest.h>

namespace QtRocket::Gui::Test
{

/// What the gl suites may learn of the pixels of a frame they rendered (U-M6-4, plan section 13.6:
/// in gui.opengl only), and nothing more: whether the frame is uniformly its background colour, and
/// the bounding box of the pixels that differ from it, which a test compares with the CPU's
/// projection of what it drew, within +-2 pixels. Never a colour, a count of pixels or a
/// comparison of images: llvmpipe, Apple's software renderer and Qt's opengl32sw rasterise, blend
/// and round differently. Pure: it reads a QImage (OpenGlTest::readFramebuffer() gives one), so
/// that its own tests run without OpenGL.
struct FrameCoverage
{
    /// The image's size.
    QSize size;
    /// Whether there was an image (not a null QImage).
    bool valid = false;
    /// Whether every pixel is the background colour (false for an image that is not valid).
    bool uniform = false;
    /// The smallest rectangle that holds every pixel that is not the background colour, in the
    /// image's coordinates (origin top left, y down); a null QRect when there is none.
    QRect drawnBounds;
};

/// The coverage of @p image against @p background, compared exactly in all four channels (as
/// QImage::pixel() reads them, not premultiplied). The background is the colour the frame was
/// cleared with: give it one whose channels are 0 or 1 (0 or 255), which every format and the
/// sRGB encoding keep exactly.
[[nodiscard]] FrameCoverage frameCoverage(const QImage& image, QRgb background);

/// Success when every edge of @p actual (left, top, right, bottom) is within @p tolerance pixels
/// of the same edge of @p expected and neither is null; else a failure that names both
/// rectangles. For EXPECT_TRUE(boundsWithin(...)).
[[nodiscard]] ::testing::AssertionResult boundsWithin(const QRect& actual, const QRect& expected,
                                                      int tolerance);

/// Where the CPU puts @p points in a frame of @p frameSize: the pixels the bounding box of their
/// projections covers. Each point is taken through @p transform (the projection, view and model
/// matrices a gl suite gives its program, multiplied in that order) into clip space, divided by w,
/// and mapped onto the frame (x from -1 at the left edge to 1 at the right, y from -1 at the bottom
/// to 1 at the top), with the origin top left as readFramebuffer() and FrameCoverage give it; the
/// result is the pixels whose centres lie inside that box (x from floor(left) to ceil(right) - 1,
/// likewise y), for boundsWithin() against FrameCoverage::drawnBounds with a tolerance of 2 (the
/// rasteriser's coverage rule, multisampling and Qt's or OpenGL's arithmetic differ by a pixel or
/// so). Every point must lie in front of the camera (w > 0); null for no point.
[[nodiscard]] QRect projectedPixelBounds(const QMatrix4x4&          transform,
                                         std::span<const QVector3D> points, QSize frameSize);

}  // namespace QtRocket::Gui::Test
