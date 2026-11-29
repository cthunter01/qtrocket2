#include "QtRocket/gui/figure/SnapTargetHighlight.h"

#include <optional>
#include <utility>

#include <QColor>
#include <QLineF>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRect>
#include <QTransform>
#include <Qt>

#include "CaliperPaintSupport.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/util/CaliperColors.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"

namespace QtRocket::Gui
{

namespace
{

/// The pixel at which the figure coordinate @p c is drawn in @p view under @p transform; nullopt
/// when it may not be handed to Qt.
[[nodiscard]] std::optional<QPointF> screenPoint(const QTransform& transform, FigureView view,
                                                 const Coordinate& c)
{
    // In back view, screen X maps to model Z, screen Y maps to model Y
    // In side/top view, screen X maps to model X, screen Y maps to model Y
    const Point2D model  = projectToView(view, c);
    const QPointF screen = transform.map(QPointF(model.x, model.y));
    if (!Detail::isCaliperDeviceCoordinate(screen.x()) ||
        !Detail::isCaliperDeviceCoordinate(screen.y()))
    {
        return std::nullopt;
    }
    return screen;
}

/// The pen of the highlight: kLineWidth pixels, round caps and joins, in @p colour.
[[nodiscard]] QPen highlightPen(const QColor& colour)
{
    return {colour, SnapTargetHighlight::kLineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin};
}

}  // namespace

SnapTargetHighlight::SnapTargetHighlight(CaliperSnapTarget target, FigureView view)
  : m_target(std::move(target)), m_view(view)
{
}

void SnapTargetHighlight::paint(QPainter& painter, double /*scale*/, const QRect& /*visible*/)
{
    const QTransform transform      = painter.worldTransform();
    const QColor     highlightColor = CaliperColors::color(CaliperColors::Key::SNAP_HIGHLIGHT);
    const QColor     highlightBorderColor = Detail::caliperColorWithAlpha(highlightColor, 255);

    if (m_target.getType() == CaliperSnapTarget::SnapType::POINT)
    {
        // Draw a highlighted point
        const std::optional<QPointF> center =
            screenPoint(transform, m_view, m_target.getPosition());
        if (!center.has_value())
        {
            return;
        }
        QPainterPath circle;
        circle.addEllipse(*center, kPointRadius, kPointRadius);
        painter.save();
        painter.setWorldTransform(QTransform());
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.fillPath(circle, highlightColor);
        // Draw a border
        painter.strokePath(circle, highlightPen(highlightBorderColor));
        painter.restore();
        return;
    }

    // Draw a highlighted line
    const std::optional<Coordinate>& start = m_target.getLineStart();
    const std::optional<Coordinate>& end   = m_target.getLineEnd();
    if (!start.has_value() || !end.has_value())
    {
        return;
    }
    const std::optional<QPointF> startScreen = screenPoint(transform, m_view, *start);
    const std::optional<QPointF> endScreen   = screenPoint(transform, m_view, *end);
    if (!startScreen.has_value() || !endScreen.has_value())
    {
        return;
    }
    painter.save();
    painter.setWorldTransform(QTransform());
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(highlightPen(highlightColor));
    painter.drawLine(QLineF(*startScreen, *endScreen));
    painter.restore();
}

}  // namespace QtRocket::Gui
