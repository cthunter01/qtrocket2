#include "QtRocket/gui/figure/HorizontalCaliperLine.h"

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
#include "QtRocket/util/MathUtil.h"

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
/// The pixels between the indicator's label and its hint.
constexpr double kHintGap = 2.0;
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

HorizontalCaliperLine::HorizontalCaliperLine(double y, double dotsPerInch)
  : m_y(y), m_dotsPerInch(dotsPerInch)
{
    QTROCKET_ASSERT(isValidDotsPerInch(dotsPerInch));
}

void HorizontalCaliperLine::setDotsPerInch(double dotsPerInch)
{
    QTROCKET_ASSERT(isValidDotsPerInch(dotsPerInch));
    m_dotsPerInch = dotsPerInch;
}

double HorizontalCaliperLine::screenY(const QTransform& transform) const
{
    return transform.map(QPointF(0, m_y)).y();
}

std::optional<QRectF> HorizontalCaliperLine::handleBounds(const QTransform& transform,
                                                          const QRect&      visible) const
{
    const double handleY = screenY(transform);
    if (!std::isfinite(handleY))
    {
        return std::nullopt;
    }

    // Use the visible rectangle's left X coordinate to position the handle correctly
    const double handleX    = visible.x();
    const double halfWidth  = scaled(kBaseDiamondHalfWidth);
    const double halfHeight = scaled(kBaseDiamondHalfHeight);

    // Return bounds that encompass the diamond handle
    const double minX = handleX;
    const double maxX = handleX + (halfWidth * 2);
    const double minY = handleY - halfHeight;
    const double maxY = handleY + halfHeight;

    // Add some padding for easier clicking
    const double padding = halfHeight * kHandlePaddingFactor;
    return QRectF(minX - padding, minY - padding, (maxX - minX) + (2 * padding),
                  (maxY - minY) + (2 * padding));
}

bool HorizontalCaliperLine::isPointNearLine(double pointX, double pointY,
                                            const QTransform& transform, const QRect& visible) const
{
    // Get the screen Y position of the line
    const double lineY = screenY(transform);
    if (!std::isfinite(lineY))
    {
        return false;
    }

    // Check if point is within tolerance of the line's Y position
    // Use a DPI-scaled tolerance (base 10 pixels at 96 DPI)
    const double tolerance = (kBaseLineHitTolerance * m_dotsPerInch) / kBaseDotsPerInch;
    const double distance  = std::abs(pointY - lineY);
    if (distance > tolerance)
    {
        return false;
    }

    // Also check that the point is within the visible area horizontally
    // (we don't want to drag if clicking way outside the viewport)
    return pointX >= visible.x() && pointX <= visible.x() + visible.width();
}

QRectF HorizontalCaliperLine::dragTooltipBounds(const QFont& uiFont, const QPaintDevice* device,
                                                double cx, double topY, const QRect& visible) const
{
    const QSizeF bounds    = Detail::caliperStringBounds(dragLabelFont(uiFont), device,
                                                         m_dragPositionLabel.value_or(QString()));
    const double boxWidth  = bounds.width() + (kDragLabelPadding * 2);
    const double boxHeight = bounds.height() + kDragLabelPadding;
    const double boxY      = topY + kDragLabelGap;

    // Constrain the box to the visible viewport horizontally
    const double minimumX = visible.x() + kDragLabelViewportPadding;
    const double maximumX = visible.x() + visible.width() - kDragLabelViewportPadding - boxWidth;
    const double boxX =
        MathUtil::javaMax(minimumX, MathUtil::javaMin(cx - (boxWidth / 2.0), maximumX));
    return {boxX, boxY, boxWidth, boxHeight};
}

std::optional<QRectF> HorizontalCaliperLine::indicatorBounds(double       caliperYScreen,
                                                             const QRect& visible,
                                                             double       siblingYScreen) const
{
    if (!isOutOfView(caliperYScreen, visible))
    {
        return std::nullopt;
    }

    // Determine which edge to draw the arrow on
    const bool   isTop     = caliperYScreen < visible.y();
    const double arrowY    = isTop ? visible.y() : visible.y() + visible.height();
    const double arrowX    = indicatorX(isTop, visible, siblingYScreen);
    const double arrowSize = scaled(kBaseArrowSize);
    const double offset    = scaled(kBaseLabelOffset);
    const bool   hasLabel  = !m_handleLabel.isEmpty();

    // Calculate bounds: arrow area + label area
    double minX = arrowX - (arrowSize / 2.0) - kIndicatorPadding;
    double maxX = arrowX + (arrowSize / 2.0) + kIndicatorPadding;
    if (hasLabel)
    {
        // Account for label width (approximate)
        minX -= kIndicatorLabelExtent;
        maxX += kIndicatorLabelExtent;
    }

    double minY = 0;
    double maxY = 0;
    if (isTop)
    {
        minY = arrowY;
        maxY = arrowY + arrowSize + offset;
        if (hasLabel)
        {
            // Add label height
            maxY += kIndicatorLabelExtent;
        }
    }
    else
    {
        maxY = arrowY;
        minY = arrowY - arrowSize - offset;
        if (hasLabel)
        {
            // Subtract label height
            minY -= kIndicatorLabelExtent;
        }
    }
    return QRectF(minX, minY, maxX - minX, maxY - minY);
}

bool HorizontalCaliperLine::isHandleOrLineHit(QPointF point, const QTransform& transform,
                                              const QRect& visible) const
{
    const std::optional<QRectF> bounds = handleBounds(transform, visible);
    const bool hitHandle = bounds.has_value() && Detail::caliperRectangleContains(*bounds, point);
    return hitHandle || isPointNearLine(point.x(), point.y(), transform, visible);
}

bool HorizontalCaliperLine::isIndicatorHit(QPointF point, const QTransform& transform,
                                           const QRect& visible) const
{
    const double siblingY = m_sibling != nullptr ? m_sibling->screenY(transform) : kNaN;
    const std::optional<QRectF> bounds = indicatorBounds(screenY(transform), visible, siblingY);
    return bounds.has_value() && Detail::caliperRectangleContains(*bounds, point);
}

QString HorizontalCaliperLine::clickHint()
{
    //: Not translated in OpenRocket (HorizontalCaliperLine.java): the hint beside a caliper's
    //: out-of-view indicator
    return tr("click");
}

void HorizontalCaliperLine::paint(QPainter& painter, double /*scale*/, const QRect& visible)
{
    // Calculate screen coordinates for the handle
    const QTransform transform = painter.worldTransform();
    const double     handleY   = screenY(transform);
    if (!std::isfinite(handleY))
    {
        return;
    }
    const double siblingY = m_sibling != nullptr ? m_sibling->screenY(transform) : kNaN;
    const QFont  uiFont   = painter.font();

    // Reset transform to draw in screen coordinates
    painter.save();
    painter.setWorldTransform(QTransform());
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (Detail::isCaliperDeviceCoordinate(handleY))
    {
        paintLineAndHandle(painter, uiFont, handleY, visible);
    }

    // Draw out-of-view indicator if the caliper line is outside the visible area
    if (isOutOfView(handleY, visible))
    {
        paintOutOfViewIndicator(painter, uiFont, handleY, visible, siblingY);
    }
    painter.restore();
}

double HorizontalCaliperLine::scaled(double base) const noexcept
{
    return Detail::caliperSize(base, m_dotsPerInch);
}

bool HorizontalCaliperLine::isOutOfView(double lineY, const QRect& visible) noexcept
{
    // Add a small margin to avoid flickering when the line is right at the edge
    return (lineY < visible.y() - kOutOfViewMargin) ||
           (lineY > visible.y() + visible.height() + kOutOfViewMargin);
}

double HorizontalCaliperLine::indicatorX(bool isTop, const QRect& visible, double siblingY) const
{
    const bool siblingOnSameSide =
        std::isfinite(siblingY) &&
        ((isTop && siblingY < visible.y() - kOutOfViewMargin) ||
         (!isTop && siblingY > visible.y() + visible.height() + kOutOfViewMargin));
    if (siblingOnSameSide)
    {
        return visible.x() +
               (visible.width() * (m_handleLabel == QStringLiteral("1") ? 1.0 / 3.0 : 2.0 / 3.0));
    }
    return visible.x() + (visible.width() / 2.0);
}

QFont HorizontalCaliperLine::handleLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseHandleLabelFontSize), true);
}

QFont HorizontalCaliperLine::indicatorLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseIndicatorLabelFontSize), true);
}

QFont HorizontalCaliperLine::indicatorHintFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseIndicatorLabelFontSize), false);
}

QFont HorizontalCaliperLine::dragLabelFont(const QFont& uiFont) const
{
    return Detail::caliperFont(uiFont, scaled(kBaseHandleLabelFontSize) * kDragLabelFontFactor,
                               false);
}

void HorizontalCaliperLine::paintLineAndHandle(QPainter& painter, const QFont& uiFont,
                                               double handleY, const QRect& visible) const
{
    const QColor                      caliper = CaliperColors::color(CaliperColors::Key::CALIPER);
    const CaliperColors::HandleColors colours = CaliperColors::handleColors(caliper);

    // Use the visible rectangle's left X coordinate to position the handle correctly
    // This ensures the handle stays at the left of the visible area after window resize
    const double handleX = visible.x();

    // Draw horizontal line covering the full visible area width
    const double lineLeft  = visible.x();
    const double lineRight = visible.x() + visible.width();
    const double lineWidth = scaled(m_hovered ? kBaseLineWidthHover : kBaseLineWidthNormal);
    const QColor drawColor =
        Detail::caliperColorWithAlpha(caliper, m_snapMode ? kSnapModeAlpha : 255);
    painter.setPen(QPen(drawColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawLine(QLineF(lineLeft, handleY, lineRight, handleY));

    // Diamond shape: left tip at left edge, right tip pointing toward the line
    const double halfWidth      = scaled(kBaseDiamondHalfWidth);
    const double halfHeight     = scaled(kBaseDiamondHalfHeight);
    const double diamondCenterX = handleX + halfWidth;
    QPainterPath marker;
    marker.moveTo(handleX, handleY);                      // Left tip
    marker.lineTo(diamondCenterX, handleY - halfHeight);  // Top point
    marker.lineTo(handleX + (halfWidth * 2), handleY);    // Right tip
    marker.lineTo(diamondCenterX, handleY + halfHeight);  // Bottom point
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
        // Position text horizontally centered within diamond
        const double textX = diamondCenterX - (bounds.width() / 2.0);
        const double textY = handleY + (bounds.height() / 4.0);
        painter.setFont(font);
        painter.setPen(colours.text);
        painter.drawText(QPointF(textX, textY), m_handleLabel);
    }

    // Draw drag position tooltip below the handle
    if (m_dragPositionLabel.has_value())
    {
        const QFont  font = dragLabelFont(uiFont);
        const QRectF box  = dragTooltipBounds(uiFont, painter.device(), diamondCenterX,
                                              handleY + halfHeight, visible);
        const QSizeF bounds =
            Detail::caliperStringBounds(font, painter.device(), *m_dragPositionLabel);
        painter.setFont(font);
        Detail::drawCaliperDragLabel(painter, box, *m_dragPositionLabel, bounds.height(), colours);
    }
}

void HorizontalCaliperLine::paintOutOfViewIndicator(QPainter& painter, const QFont& uiFont,
                                                    double caliperY, const QRect& visible,
                                                    double siblingY) const
{
    const QColor lineColor = CaliperColors::color(CaliperColors::Key::CALIPER);
    const QColor baseColor =
        m_indicatorHovered ? ColorConversion::brightenColor(lineColor, kIndicatorHoverIncrement)
                           : lineColor;
    const QColor indicatorColor =
        m_snapMode ? Detail::caliperColorWithAlpha(baseColor, kSnapModeAlpha) : baseColor;

    // Determine which edge to draw the arrow on
    const bool   isTop  = caliperY < visible.y();
    const double arrowY = isTop ? visible.y() : visible.y() + visible.height();

    // Position arrow horizontally: offset from center when both calipers are on the same edge
    const double arrowX    = indicatorX(isTop, visible, siblingY);
    const double arrowSize = scaled(kBaseArrowSize);

    // Draw arrow pointing toward the caliper line
    const double tipToBase = isTop ? arrowSize : -arrowSize;
    QPainterPath arrow;
    arrow.moveTo(arrowX, arrowY);
    arrow.lineTo(arrowX - (arrowSize / 2), arrowY + tipToBase);
    arrow.lineTo(arrowX + (arrowSize / 2), arrowY + tipToBase);
    arrow.closeSubpath();
    Detail::drawCaliperArrow(painter, arrow, indicatorColor, scaled(kBaseArrowStrokeWidth));

    // Draw caliper number label and "click" hint beside the arrow
    const double offset    = scaled(kBaseLabelOffset);
    const QFont  labelFont = indicatorLabelFont(uiFont);
    const QSizeF labelBounds =
        Detail::caliperStringBounds(labelFont, painter.device(), m_handleLabel);
    if (!m_handleLabel.isEmpty())
    {
        const double labelX = arrowX - (labelBounds.width() / 2.0);
        const double labelY = isTop ? arrowY + arrowSize + offset + labelBounds.height()
                                    : arrowY - arrowSize - offset;
        painter.setFont(labelFont);
        painter.setPen(indicatorColor);
        painter.drawText(QPointF(labelX, labelY), m_handleLabel);
    }

    // Always draw a small "click to return" hint beside the arrow
    const QFont   hintFont   = indicatorHintFont(uiFont);
    const QString hint       = clickHint();
    const QSizeF  hintBounds = Detail::caliperStringBounds(hintFont, painter.device(), hint);
    const double  hintX      = arrowX - (hintBounds.width() / 2.0);
    double        hintY =
        isTop ? arrowY + arrowSize + offset + hintBounds.height() : arrowY - arrowSize - offset;
    // Offset below/above the number label
    if (!m_handleLabel.isEmpty())
    {
        hintY = isTop ? hintY + labelBounds.height() + kHintGap
                      : hintY - labelBounds.height() - kHintGap;
    }
    painter.setFont(hintFont);
    painter.setPen(Detail::caliperColorWithAlpha(indicatorColor,
                                                 m_snapMode ? kSnapModeHintAlpha : kHintAlpha));
    painter.drawText(QPointF(hintX, hintY), hint);
}

}  // namespace QtRocket::Gui
