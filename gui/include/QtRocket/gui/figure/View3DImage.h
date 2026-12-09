#pragma once

#include <QImage>
#include <QSize>

#include "QtRocket/util/Error.h"

class QPaintDevice;

namespace QtRocket::Gui
{

class View3D;
class View3DOverlay;

/// The image of a design window's 3D view (Milestone 6 run 4, part V3; O-M6-10): what the design
/// view's capture ("Capture") and the preview of a save take while that 3D view shows
/// (RocketPanel::capturePreviewImage() of a 3D view, create3DPreviewFigure()), before
/// DesignViewImage::scaleForPreview(). OpenRocket's RocketFigure3d.captureImage() with
/// compositeHudOverlay() and paintHudIntoImage() (RocketFigure3d.java:846-934).
///
/// capture(): the frame the view's surface draws now (View3DSurface::captureFrame(): the live
/// frame, as the next paint would draw it, with its background, camera, selection outline and
/// carets, at the framebuffer's size: the surface widget's size times its device pixel ratio),
/// with the view's overlay composited over it (composite()). It fails, with the reason, when the
/// view is not live (no surface: it never showed in 3D, OpenGL is unavailable, its surface failed:
/// Java's captureImage() returns null for a canvas that is missing, failed or not initialized) or
/// its surface cannot capture now.
///
/// composite() (paintHudIntoImage(), on any paint device): the frame drawn at the device's origin
/// as it is, then, while the overlay is shown (hudPanel.isVisible(); View3DOverlay shows while its
/// view is live), the overlay's contents (View3DOverlay::paintContents(): the design view's
/// numbers in the 3D text colour and the pan mode's hint, nothing while the view has no scene)
/// laid out in a rectangle of the surface widget's logical size (at least 1 x 1 pixel:
/// hudPanel.setBounds(0, 0, logicalWidth, logicalHeight)) and scaled by the frame's size over that
/// logical size (g2.scale(scaleX, scaleY): on a screen of a device pixel ratio of 2 the overlay is
/// painted at twice its size, as it shows), in the overlay's font (Swing's paint() gives the
/// graphics its component's font). "Show CG/CP" hides the carets of the frame, never the overlay's
/// texts (RocketFigure3dTest.hidingCaretsKeepsHudTextVisibleForImageCapture).
///
/// capture() paints the overlay into its image at the overlay's screen resolution (its logical
/// dots per inch, so that its texts take the sizes they show with), then gives the image its own
/// resolution back (a QImage's default).
///
/// Deviation from OpenRocket: the frame is drawn at once, outside a paint (Java's capture waits
/// for the render thread's next frame, up to a timeout, and logs "Timed out capturing 3D image").
class View3DImage final
{
public:
    View3DImage() = delete;

    /// The frame @p view's surface draws now with @p overlay (the view's, or null for none)
    /// composited over it (the class comment): an image of the frame's size, Format_ARGB32 at a
    /// device pixel ratio of 1; the error when the view is not live or its surface cannot
    /// capture.
    [[nodiscard]] static Result<QImage> capture(View3D& view, View3DOverlay* overlay);

    /// paintHudIntoImage(): @p frame painted onto @p device at its origin, then @p overlay (null
    /// or hidden: nothing) over it, laid out in @p logicalSize (the surface widget's size; at least
    /// 1 x 1) and scaled by @p frame's size over it (the class comment).
    static void composite(QPaintDevice& device, const QImage& frame, View3DOverlay* overlay,
                          QSize logicalSize);
};

}  // namespace QtRocket::Gui
