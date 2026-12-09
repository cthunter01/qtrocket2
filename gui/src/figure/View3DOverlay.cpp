#include "QtRocket/gui/figure/View3DOverlay.h"

#include <QColor>
#include <QEvent>
#include <QFontMetrics>
#include <QObject>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QResizeEvent>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/gui/figure/RocketInfo.h"
#include "QtRocket/gui/figure/ScopedRocketInfoView.h"
#include "QtRocket/gui/figure3d/View3D.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/util/BugError.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the overlay's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("3D view overlay");
}

/// The view @p view as the overlay's parent (not null).
[[nodiscard]] View3D* checkedView(View3D* view)
{
    QTROCKET_ASSERT(view != nullptr);
    return view;
}

}  // namespace

View3DOverlay::View3DOverlay(RocketInfo& info, View3D* view)
  : QWidget(checkedView(view)), m_info(&info), m_view(view)
{
    // RocketFigure3d's hudPanel: transparent (setOpaque(false)), and the surface below takes the
    // mouse and the keys.
    setObjectName(QStringLiteral("hudPanel"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    m_view->installEventFilter(this);
    connect(m_view, &View3D::surfaceChanged, this, guarded([this] { followSurface(); }, context()));
    followSurface();
}

View3DOverlay::~View3DOverlay() = default;

QString View3DOverlay::panModeHintText()
{
    //: RocketFigure3d.HUD.panModeHint
    return tr("Click and drag to pan rocket");
}

QRect View3DOverlay::panModeHintBox(const QFontMetrics& metrics, int width)
{
    // HUDPanel.paintPanModeHint(): stringWidth(), getHeight() (Qt's lineSpacing(): the leading,
    // the ascent and the descent), the box centred in integers at the top.
    const int textWidth  = metrics.horizontalAdvance(panModeHintText());
    const int textHeight = metrics.lineSpacing();
    const int boxWidth   = textWidth + (kHintPaddingX * 2);
    const int boxHeight  = textHeight + (kHintPaddingY * 2);
    return {(width - boxWidth) / 2, kHintTop, boxWidth, boxHeight};
}

void View3DOverlay::setPanModeEnabled(bool enabled)
{
    // HUDPanel.setPanModeEnabled(): a change repaints.
    if (m_panMode == enabled)
    {
        return;
    }
    m_panMode = enabled;
    invalidate();
}

void View3DOverlay::invalidate()
{
    m_needsRepaint = true;
    update();
}

bool View3DOverlay::showsScene() const noexcept
{
    return m_view->isLive() && m_view->orchestrator() != nullptr;
}

void View3DOverlay::paintContents(QPainter& painter, const QRect& area)
{
    // HUDPanel.paintComponent(): nothing without a scene.
    if (!showsScene())
    {
        return;
    }
    // Paint rocket info, as over the 3D view (the 3D text colour).
    {
        const ScopedRocketInfoView threeD(*m_info, true);
        painter.save();
        m_info->paint(painter, 1.0, area);
        painter.restore();
    }
    paintPanModeHint(painter, area);
}

void View3DOverlay::paintPanModeHint(QPainter& painter, const QRect& area) const
{
    if (!m_panMode)
    {
        return;
    }
    const QFontMetrics metrics = painter.fontMetrics();
    const QRect        box     = panModeHintBox(metrics, area.width()).translated(area.topLeft());
    painter.save();
    // g2.setColor(new Color(0, 0, 0, 170)); g2.fillRoundRect(boxX, boxY, boxWidth, boxHeight, 10,
    // 10): the arcs' diameters, Qt's radii.
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, kHintAlpha));
    constexpr double kArcRadius = kHintArc / 2.0;
    painter.drawRoundedRect(box, kArcRadius, kArcRadius);
    // g2.setColor(Color.WHITE); g2.drawString(hintText, boxX + paddingX, boxY + paddingY +
    // metrics.getAscent()).
    painter.setPen(QColor(Qt::white));
    painter.drawText(QPoint(box.x() + kHintPaddingX, box.y() + kHintPaddingY + metrics.ascent()),
                     panModeHintText());
    painter.restore();
}

bool View3DOverlay::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_view && event->type() == QEvent::Resize)
    {
        const auto* const resize = dynamic_cast<const QResizeEvent*>(event);
        if (resize != nullptr)
        {
            setGeometry(QRect(QPoint(), resize->size()));
        }
    }
    return QWidget::eventFilter(watched, event);
}

void View3DOverlay::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    paintContents(painter, rect());
    // needsRepaint = false, once painted with the scene.
    if (showsScene())
    {
        m_needsRepaint = false;
    }
}

void View3DOverlay::followSurface()
{
    // The overlay over the view's whole rectangle, shown while the view is live, above a new
    // surface (which the view's stack raised above it as it showed it).
    setGeometry(m_view->rect());
    setVisible(m_view->isLive());
    raise();
    invalidate();
}

}  // namespace QtRocket::Gui
