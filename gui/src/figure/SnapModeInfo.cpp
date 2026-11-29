#include "QtRocket/gui/figure/SnapModeInfo.h"

#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>

#include "CaliperPaintSupport.h"
#include "QtRocket/gui/util/CaliperColors.h"

namespace QtRocket::Gui
{

QString SnapModeInfo::message() const
{
    //: CaliperManager.snapModeMessage (Java: "%d")
    return tr("Select the edge or point to snap caliper %1 to").arg(m_caliperNumber);
}

QString SnapModeInfo::escapeHint()
{
    //: CaliperManager.snapModeEscapeHint
    return tr("Press Escape or click empty space to exit");
}

void SnapModeInfo::paint(QPainter& painter, double /*scale*/, const QRect& visible)
{
    const QFont uiFont = painter.font();

    // Create the main message text and the escape hint text
    const QString mainMessage = message();
    const QString hintMessage = escapeHint();
    const QFont   font        = Detail::caliperFont(uiFont, kFontSize, false);
    const QFont   hintFont    = Detail::caliperFont(uiFont, kHintFontSize, false);

    // Calculate bounds for the text
    const QRectF mainBounds = QFontMetricsF(font, painter.device()).tightBoundingRect(mainMessage);
    const QRectF hintBounds =
        QFontMetricsF(hintFont, painter.device()).tightBoundingRect(hintMessage);

    // Draw the main message at top center of visible area in snap highlight color
    const QColor snapHighlightColor = CaliperColors::color(CaliperColors::Key::SNAP_HIGHLIGHT);
    const double mainX              = visible.x() + ((visible.width() - mainBounds.width()) / 2);
    const double mainY              = visible.y() + kMargin + mainBounds.height();
    painter.save();
    painter.setFont(font);
    painter.setPen(snapHighlightColor);
    painter.drawText(QPointF(mainX, mainY), mainMessage);

    // Draw the escape hint below the main message in a dimmer color
    const double hintX = visible.x() + ((visible.width() - hintBounds.width()) / 2);
    const double hintY = mainY + hintBounds.height() + kHintGap;
    painter.setFont(hintFont);
    painter.setPen(Detail::caliperColorWithAlpha(
        snapHighlightColor, static_cast<int>(snapHighlightColor.alpha() * kHintAlphaFactor)));
    painter.drawText(QPointF(hintX, hintY), hintMessage);
    painter.restore();
}

}  // namespace QtRocket::Gui
