#include "QtRocket/gui/figure/CaliperLine.h"

#include <cmath>
#include <limits>
#include <optional>

#include <QColor>
#include <QFont>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QTransform>
#include <Qt>

#include "CaliperPaintSupport.h"
#include "QtRocket/gui/util/CaliperColors.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// What the indicator's bounds add around the arrow, and for a label (Java's approximations).
constexpr double kIndicatorPadding     = 10.0;
constexpr double kIndicatorLabelExtent = 30.0;
/// The brightening of a hovered indicator.
constexpr int kIndicatorHoverIncrement = 60;
/// The alpha of the "click" hint, and in snap mode.
constexpr int kHintAlpha         = 180;
constexpr int kSnapModeHintAlpha = 100;
/// The drag label's padding and its gap below the handle.
constexpr double kDragLabelPadding = 4.0;
constexpr double kDragLabelGap     = 5.0;
/// The drag label's font size, in handle label font sizes (deriveFont(PLAIN, size * 1.2f)).
constexpr double kDragLabelFontFactor = 1.2;

[[nodiscard]] bool isValidDotsPerInch(double dotsPerInch) noexcept
{
    return std::isfinite(dotsPerInch) && dotsPerInch > 0;
}

}  // namespace

CaliperLine::CaliperLine(double x, double dotsPerInch) : m_x(x), m_dotsPerInch(dotsPerInch)
{
    QTROCKET_ASSERT(isValidDotsPerInch(dotsPerInch));
}

void CaliperLine::setDotsPerInch(double dotsPerInch)
{
    QTROCKET_ASSERT(isValidDotsPerInch(dotsPerInch));
    m_dotsPerInch = dotsPerInch;
}

double CaliperLine::screenX(const QTransform& transform) const
{
    return transform.map(QPointF(m_x, 0)).x();
}

std::optional<QRectF> CaliperLine::handleBounds(const QTransform& transform,
                                                const QRect&      visible) const
{
    const double handleX = screenX(transform);
    if (!std::isfinite(handleX))
    {
        return std::nullopt;
    }
    const double handleY    = visible.y();
    const double halfWidth  = scaled(kBaseDiamondHalfWidth);
    const double halfHeight = scaled(kBaseDiamondHalfHeight);

    // Return bounds that encompass the diamond handle
    const double minX = handleX - halfWidth;
    const double maxX = handleX + halfWidth;
    const double minY = handleY;
    const double maxY = handleY + (halfHeight * 2);

    // Add some padding for easier clicking
    const double padding = halfWidth * kHandlePaddingFactor;
    return QRectF(minX - padding, minY - padding, (maxX - minX) + (2 * padding),
                  (maxY - minY) + (2 * padding));
}

bool CaliperLine::isPointNearLine(double pointX, double pointY, const QTransform& transform,
                                  const QRect& visible) const
{
    // Get the screen X position of the line
    const double lineX = screenX(transform);
    if (!std::isfinite(lineX))
    {
        return false;
    }

    // Check if point is within tolerance of the line's X position
    // Use a DPI-scaled tolerance (base 10 pixels at 96 DPI)
    const double tolerance = (kBaseLineHitTolerance * m_dotsPerInch) / kBaseDotsPerInch;
    const double distance  = std::abs(pointX - lineX);
    if (distance > tolerance)
    {
        return false;
    }

    // Also check that the point is within the visible area vertically
    // (we don't want to drag if clicking way outside the viewport)
    return pointY >= visible.y() && pointY <= visible.y() + visible.height();
}

std::optional<QRectF> CaliperLine::indicatorBounds(double caliperXScreen, const QRect& visible,
                                                   double siblingXScreen) const
{
    if (!isOutOfView(caliperXScreen, visible))
    {
        return std::nullopt;
    }

    // Determine which edge to draw the arrow on
    const bool   isLeft    = caliperXScreen < visible.x();
    const double arrowX    = isLeft ? visible.x() : visible.x() + visible.width();
    const double arrowY    = indicatorY(isLeft, visible, siblingXScreen);
    const double arrowSize = scaled(kBaseArrowSize);
    const double offset    = scaled(kBaseLabelOffset);
    const bool   hasLabel  = !m_handleLabel.isEmpty();

    // Calculate bounds: arrow area + label area
    double minX = 0;
    double maxX = 0;
    if (isLeft)
    {
        minX = arrowX;
        maxX = arrowX + arrowSize + offset;
        if (hasLabel)
        {
            // Add label width (approximate)
            maxX += kIndicatorLabelExtent;
        }
    }
    else
    {
        maxX = arrowX;
        minX = arrowX - arrowSize - offset;
        if (hasLabel)
        {
            // Subtract label width (approximate)
            minX -= kIndicatorLabelExtent;
        }
    }

    const double minY = arrowY - (arrowSize / 2.0) - kIndicatorPadding;
    double       maxY = arrowY + (arrowSize / 2.0) + kIndicatorPadding;
    if (hasLabel)
    {
        // Account for label height
        maxY += kIndicatorLabelExtent;
    }
    return QRectF(minX, minY, maxX - minX, maxY - minY);
}

bool CaliperLine::isHandleOrLineHit(QPointF point, const QTransform& transform,
                                    const QRect& visible) const
{
    const std::optional<QRectF> bounds = handleBounds(transform, visible);
    const bool hitHandle = bounds.has_value() && Detail::caliperRectangleContains(*bounds, point);
    return hitHandle || isPointNearLine(point.x(), point.y(), transform, visible);
}

bool CaliperLine::isIndicatorHit(QPointF point, const QTransform& transform,
                                 const QRect& visible) const
{
    const double siblingX = m_sibling != nullptr ? m_sibling->screenX(transform) : kNaN;
    const std::optional<QRectF> bounds = indicatorBounds(screenX(transform), visible, siblingX);
    return bounds.has_value() && Detail::caliperRectangleContains(*bounds, point);
}

QString CaliperLine::clickHint()
{
    //: Not translated in OpenRocket (CaliperLine.java): the hint beside a caliper's out-of-view
    //: indicator
    return tr("click");
}

void CaliperLine::paint(QPainter& painter, double /*scale*/, const QRect& visible)
{
    // Calculate screen coordinates for the handle
    const QTransform transform = painter.worldTransform();
    const double     handleX   = screenX(transform);
    if (!std::isfinite(handleX))
    {
        return;
    }
    const double siblingX = m_sibling != nullptr ? m_sibling->screenX(transform) : kNaN;
    const QFont  uiFont   = painter.font();

    // Reset transform to draw in screen coordinates
    painter.save();
    painter.setWorldTransform(QTransform());
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (Detail::isCaliperDeviceCoordinate(handleX))
    {
        paintLineAndHandle(painter, uiFont, handleX, visible);
    }

    // Draw out-of-view indicator if the caliper line is outside the visible area
    if (isOutOfView(handleX, visible))
    {
        paintOutOfViewIndicator(painter, uiFont, handleX, visible, siblingX);
    }
    painter.restore();
}

double CaliperLine::scaled(double base) const noexcept
{
    return Detail::caliperSize(base, m_dotsPerInch);
}

bool CaliperLine::isOutOfView(double lineX, const QRect& visible) noexcept
{
    // Add a small margin to avoid flickering when the line is right at the edge
    return (lineX < visible.x() - kOutOfViewMargin) ||
           (lineX > visible.x() + visible.width() + kOutOfViewMargin);
}

double CaliperLine::indicatorY(bool isLeft, const QRect& visible, double siblingX) const
{
    const bool siblingOnSameSide =
        std::isfinite(siblingX) &&
        ((isLeft && siblingX < visible.x() - kOutOfViewMargin) ||
         (!isLeft && siblingX > visible.x() + visible.width() + kOutOfViewMargin));
    if (siblingOnSameSide)
    {
        return visible.y() +
               (visible.height() * (m_handleLabel == QStringLiteral("1") ? 1.0 / 3.0 : 2.0 / 3.0));
    }
    return visible.y() + (visible.height() / 2.0);
}

QFont CaliperLine::handleLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseHandleLabelFontSize), true);
}

QFont CaliperLine::indicatorLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseIndicatorLabelFontSize), true);
}

QFont CaliperLine::indicatorHintFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseIndicatorLabelFontSize), false);
}

QFont CaliperLine::dragLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseHandleLabelFontSize) * kDragLabelFontFactor,
                               false);
}

void CaliperLine::paintLineAndHandle(QPainter& painter, const QFont& uiFont, double handleX,
                                     const QRect& visible) const
{
    const QColor                      caliper = CaliperColors::color(CaliperColors::Key::CALIPER);
    const CaliperColors::HandleColors colours = CaliperColors::handleColors(caliper);

    // Draw the line across the visible viewport and keep its handle at the viewport's top edge.
    const double handleY    = visible.y();
    const double lineBottom = visible.y() + visible.height();
    const double lineWidth  = scaled(m_hovered ? kBaseLineWidthHover : kBaseLineWidthNormal);
    // Apply 50% transparency in snap mode
    const QColor drawColor =
        Detail::caliperColorWithAlpha(caliper, m_snapMode ? kSnapModeAlpha : 255);
    painter.setPen(QPen(drawColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(QLineF(handleX, handleY, handleX, lineBottom));

    // Diamond shape: top tip at the viewport edge, bottom tip pointing down toward the line
    const double halfWidth      = scaled(kBaseDiamondHalfWidth);
    const double halfHeight     = scaled(kBaseDiamondHalfHeight);
    const double diamondCenterY = handleY + halfHeight;
    QPainterPath marker;
    marker.moveTo(handleX, handleY);                     // Top tip
    marker.lineTo(handleX + halfWidth, diamondCenterY);  // Right point
    marker.lineTo(handleX, handleY + (halfHeight * 2));  // Bottom tip
    marker.lineTo(handleX - halfWidth, diamondCenterY);  // Left point
    marker.closeSubpath();

    const QColor baseHandleColor = m_hovered ? colours.hoverFill : colours.fill;
    const QColor fill = m_snapMode ? Detail::caliperColorWithAlpha(baseHandleColor, kSnapModeAlpha)
                                   : baseHandleColor;
    const QColor border = Detail::caliperColorWithAlpha(
        colours.border, m_snapMode ? colours.border.alpha() / 2 : colours.border.alpha());
    Detail::drawCaliperHandle(painter, marker, fill, border);

    // Draw label (1 or 2) inside the handle rectangle if provided
    if (!m_handleLabel.isEmpty())
    {
        const QFont  font   = handleLabelFont(uiFont);
        const QSizeF bounds = Detail::caliperStringBounds(font, painter.device(), m_handleLabel);
        const double textX  = handleX - (bounds.width() / 2.0);
        // Position text vertically centered within diamond
        const double textY = diamondCenterY + (bounds.height() / 4.0);
        painter.setFont(font);
        painter.setPen(colours.text);
        painter.drawText(QPointF(textX, textY), m_handleLabel);
    }

    // Draw drag position tooltip below the handle
    if (m_dragPositionLabel.has_value())
    {
        const QFont  font = dragLabelFont(uiFont);
        const QSizeF bounds =
            Detail::caliperStringBounds(font, painter.device(), *m_dragPositionLabel);
        const double boxWidth  = bounds.width() + (kDragLabelPadding * 2);
        const double boxHeight = bounds.height() + kDragLabelPadding;
        const double topY      = handleY + (halfHeight * 2);
        painter.setFont(font);
        Detail::drawCaliperDragLabel(
            painter, QRectF(handleX - (boxWidth / 2.0), topY + kDragLabelGap, boxWidth, boxHeight),
            *m_dragPositionLabel, bounds.height(), colours);
    }
}

void CaliperLine::paintOutOfViewIndicator(QPainter& painter, const QFont& uiFont, double caliperX,
                                          const QRect& visible, double siblingX) const
{
    const QColor lineColor = CaliperColors::color(CaliperColors::Key::CALIPER);
    const QColor baseColor =
        m_indicatorHovered ? ColorConversion::brightenColor(lineColor, kIndicatorHoverIncrement)
                           : lineColor;
    const QColor indicatorColor =
        m_snapMode ? Detail::caliperColorWithAlpha(baseColor, kSnapModeAlpha) : baseColor;

    // Determine which edge to draw the arrow on
    const bool   isLeft = caliperX < visible.x();
    const double arrowX = isLeft ? visible.x() : visible.x() + visible.width();

    // Position arrow vertically: offset from center when both calipers are on the same edge
    const double arrowY    = indicatorY(isLeft, visible, siblingX);
    const double arrowSize = scaled(kBaseArrowSize);

    // Draw arrow pointing toward the caliper line
    const double tipToBase = isLeft ? arrowSize : -arrowSize;
    QPainterPath arrow;
    arrow.moveTo(arrowX, arrowY);
    arrow.lineTo(arrowX + tipToBase, arrowY - (arrowSize / 2));
    arrow.lineTo(arrowX + tipToBase, arrowY + (arrowSize / 2));
    arrow.closeSubpath();
    Detail::drawCaliperArrow(painter, arrow, indicatorColor, scaled(kBaseArrowStrokeWidth));

    // Draw caliper number label and "click" hint next to the arrow
    const double offset = scaled(kBaseLabelOffset);
    double       labelY = arrowY;
    if (!m_handleLabel.isEmpty())
    {
        const QFont  font   = indicatorLabelFont(uiFont);
        const QSizeF bounds = Detail::caliperStringBounds(font, painter.device(), m_handleLabel);
        const double labelX =
            isLeft ? arrowX + arrowSize + offset : arrowX - arrowSize - offset - bounds.width();
        labelY = arrowY + (bounds.height() / 4.0);
        painter.setFont(font);
        painter.setPen(indicatorColor);
        painter.drawText(QPointF(labelX, labelY), m_handleLabel);
    }

    // "click" hint: aligned with the number label so it stays within the viewport
    const QFont   hintFont   = indicatorHintFont(uiFont);
    const QString hint       = clickHint();
    const QSizeF  hintBounds = Detail::caliperStringBounds(hintFont, painter.device(), hint);
    const double  hintX =
        isLeft ? arrowX + arrowSize + offset : arrowX - arrowSize - offset - hintBounds.width();
    const double hintY = labelY + hintBounds.height();
    painter.setFont(hintFont);
    painter.setPen(Detail::caliperColorWithAlpha(indicatorColor,
                                                 m_snapMode ? kSnapModeHintAlpha : kHintAlpha));
    painter.drawText(QPointF(hintX, hintY), hint);
}

}  // namespace QtRocket::Gui
