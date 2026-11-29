#include "CaliperPaintSupport.h"

#include <algorithm>
#include <cmath>

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <Qt>

#include "QtRocket/gui/figure/RocketFigurePainter.h"
#include "QtRocket/gui/util/CaliperColors.h"

namespace QtRocket::Gui::Detail
{

namespace
{

/// The width of a handle's border (new BasicStroke(2.0f)).
constexpr double kHandleBorderWidth = 2.0;
/// The drag label's padding, the arcs of its corners and the alpha of its border.
constexpr double kDragLabelPadding     = 4.0;
constexpr double kDragLabelCornerArc   = 6.0;
constexpr int    kDragLabelBorderAlpha = 120;
/// Where the drag label's baseline is, in its text's heights below the box's top.
constexpr double kDragLabelBaseline = 0.8;

}  // namespace

double caliperSize(double base, double dotsPerInch) noexcept
{
    const double scale = dotsPerInch / kCaliperBaseDotsPerInch;
    return static_cast<double>(static_cast<float>(base * scale));
}

QFont caliperFont(const QFont& uiFont, double pixelSize, bool bold)
{
    QFont font(uiFont);
    font.setPixelSize(std::max(1, static_cast<int>(std::lround(pixelSize))));
    font.setBold(bold);
    return font;
}

QSizeF caliperStringBounds(const QFont& font, const QPaintDevice* device, const QString& text)
{
    const QFontMetricsF metrics(font, device);
    return {metrics.horizontalAdvance(text), metrics.lineSpacing()};
}

QColor caliperColorWithAlpha(const QColor& color, int alpha)
{
    QColor result = color.toRgb();
    result.setAlpha(alpha);
    return result;
}

bool caliperRectangleContains(const QRectF& rectangle, QPointF point) noexcept
{
    return point.x() >= rectangle.x() && point.y() >= rectangle.y() &&
           point.x() < rectangle.x() + rectangle.width() &&
           point.y() < rectangle.y() + rectangle.height();
}

bool isCaliperDeviceCoordinate(double value) noexcept
{
    return std::isfinite(value) && std::abs(value) <= RocketFigurePainter::kMaxDeviceCoordinate;
}

void drawCaliperHandle(QPainter& painter, const QPainterPath& marker, const QColor& fill,
                       const QColor& border)
{
    // Fill the entire marker shape
    painter.fillPath(marker, fill);
    // Draw high-contrast border around the diamond
    painter.strokePath(
        marker, QPen(border, kHandleBorderWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

void drawCaliperDragLabel(QPainter& painter, const QRectF& box, const QString& text,
                          double textHeight, const CaliperColors::HandleColors& colours)
{
    // RoundRectangle2D's arcs are the diameters of its corners.
    QPainterPath rounded;
    rounded.addRoundedRect(box, kDragLabelCornerArc / 2, kDragLabelCornerArc / 2);
    painter.fillPath(rounded, colours.fill);
    // new BasicStroke(1.0f): square caps, mitred joins.
    painter.strokePath(rounded, QPen(caliperColorWithAlpha(colours.border, kDragLabelBorderAlpha),
                                     1.0, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter.setPen(colours.text);
    painter.drawText(
        QPointF(box.x() + kDragLabelPadding, box.y() + (textHeight * kDragLabelBaseline)), text);
}

void drawCaliperArrow(QPainter& painter, const QPainterPath& arrow, const QColor& colour,
                      double strokeWidth)
{
    painter.fillPath(arrow, colour);
    painter.strokePath(arrow,
                       QPen(colour, strokeWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
}

}  // namespace QtRocket::Gui::Detail
