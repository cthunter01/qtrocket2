#include "QtRocket/gui/figure/View3DImage.h"

#include <algorithm>
#include <cmath>

#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/figure/View3DOverlay.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// Meters per inch, for a QImage's resolution in dots per meter.
constexpr double kMetersPerInch = 0.0254;

/// @p dotsPerInch as a QImage's dots per meter (which QImage gives back rounded to whole dots per
/// inch).
[[nodiscard]] int dotsPerMeterOf(int dotsPerInch) noexcept
{
    return static_cast<int>(std::lround(dotsPerInch / kMetersPerInch));
}

}  // namespace

Result<QImage> View3DImage::capture(View3D& view, View3DOverlay* overlay)
{
    // RocketFigure3d.captureImage(): nothing of a canvas that is missing or failed.
    View3DSurface* const surface = view.surface();
    if (surface == nullptr)
    {
        return fail(ErrorCode::NOT_FOUND, "the 3D view shows no frame (it is not live)");
    }
    Result<QImage> frame = surface->captureFrame();
    if (!frame.has_value())
    {
        return frame;
    }

    // compositeHudOverlay(): the overlay painted into the image. The image's resolution is the
    // overlay's screen's while it is painted, so that its texts take the sizes they show with; the
    // image keeps its own afterwards.
    QImage image(frame->size(), QImage::Format_ARGB32);
    image.setDevicePixelRatio(1.0);
    const int dotsPerMeterX = image.dotsPerMeterX();
    const int dotsPerMeterY = image.dotsPerMeterY();
    if (overlay != nullptr)
    {
        image.setDotsPerMeterX(dotsPerMeterOf(overlay->logicalDpiX()));
        image.setDotsPerMeterY(dotsPerMeterOf(overlay->logicalDpiY()));
    }
    composite(image, *frame, overlay, surface->widget().size());
    image.setDotsPerMeterX(dotsPerMeterX);
    image.setDotsPerMeterY(dotsPerMeterY);
    return image;
}

void View3DImage::composite(QPaintDevice& device, const QImage& frame, View3DOverlay* overlay,
                            QSize logicalSize)
{
    QPainter painter(&device);
    // The frame as it is (its own image in Java, which the HUD is painted into).
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.drawImage(QPoint(), frame);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (overlay == nullptr || overlay->isHidden())
    {
        return;
    }

    // paintHudIntoImage(): the HUD laid out at the canvas' logical size, scaled to the image's.
    const int    logicalWidth  = std::max(1, logicalSize.width());
    const int    logicalHeight = std::max(1, logicalSize.height());
    const double scaleX        = frame.width() / static_cast<double>(logicalWidth);
    const double scaleY        = frame.height() / static_cast<double>(logicalHeight);
    painter.scale(scaleX, scaleY);
    painter.setFont(overlay->font());
    overlay->paintContents(painter, QRect(0, 0, logicalWidth, logicalHeight));
}

}  // namespace QtRocket::Gui
