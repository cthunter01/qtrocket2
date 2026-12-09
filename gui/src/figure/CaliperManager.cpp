#include "QtRocket/gui/figure/CaliperManager.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QString>
#include <QTransform>

#include "QtRocket/figure/CaliperMode.h"
#include "QtRocket/figure/CaliperSnapRegistry.h"
#include "QtRocket/figure/CaliperSnapSearch.h"
#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/binding/DoubleBinding.h"
#include "QtRocket/gui/figure/CaliperLine.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/HorizontalCaliperLine.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/gui/figure/ScaleFigure.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/widgets/UnitSelector.h"
#include "QtRocket/rocket/FlightConfiguration.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/unit/Unit.h"
#include "QtRocket/unit/UnitGroup.h"
#include "QtRocket/util/BoundingBox.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Geometry2D.h"
#include "QtRocket/util/MathUtil.h"

namespace QtRocket::Gui
{

namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

[[nodiscard]] QString guardContext()
{
    return QStringLiteral("Calipers");
}

/// BugError unless @p caliperNumber is 1 or 2 (Java: IllegalArgumentException).
void requireCaliperNumber(int caliperNumber)
{
    if (caliperNumber != 1 && caliperNumber != 2)
    {
        bug("CaliperManager: the caliper number must be 1 or 2");
    }
}

/// The index of caliper @p caliperNumber (1 or 2, else BugError) in the line arrays.
[[nodiscard]] std::size_t lineIndex(int caliperNumber)
{
    requireCaliperNumber(caliperNumber);
    return caliperNumber == 1 ? 0 : 1;
}

/// Whether two optional targets are the same target, value for value (Java compares the objects;
/// its targets are made again at every computation, so a value is what the comparison can mean).
[[nodiscard]] bool sameSnapTarget(const std::optional<CaliperSnapTarget>& a,
                                  const std::optional<CaliperSnapTarget>& b)
{
    if (a.has_value() != b.has_value())
    {
        return false;
    }
    if (!a.has_value())
    {
        return true;
    }
    const auto sameCoordinate = [](const std::optional<Coordinate>& p,
                                   const std::optional<Coordinate>& q) {
        return p.has_value() == q.has_value() && (!p.has_value() || p->exactlyEquals(*q));
    };
    return a->getType() == b->getType() && a->getOrientation() == b->getOrientation() &&
           a->getComponentId() == b->getComponentId() &&
           a->getDescription() == b->getDescription() &&
           a->getPosition().exactlyEquals(b->getPosition()) &&
           sameCoordinate(a->getLineStart(), b->getLineStart()) &&
           sameCoordinate(a->getLineEnd(), b->getLineEnd());
}

/// Where moveCaliperLineIntoView() puts a line at @p current whose sibling is at @p sibling, the
/// visible extent going from @p low to @p high: kIntoViewMargin of the extent from the edge
/// nearer to it, or, when the sibling is in view less than a margin from that spot, one margin
/// from the sibling towards the middle (Java's two branches, which compute the same).
[[nodiscard]] double intoViewPosition(double current, double sibling, double low, double high)
{
    const double margin = (high - low) * CaliperManager::kIntoViewMargin;
    // The edge nearer to the current position.
    const double center   = (low + high) / 2.0;
    double       position = current < center ? low + margin : high - margin;
    // If the sibling is already in view at the same spot, offset by one margin gap.
    const bool siblingInView = sibling >= low && sibling <= high;
    if (siblingInView && std::abs(sibling - position) < margin)
    {
        position = current < center ? sibling + margin : sibling - margin;
    }
    return position;
}

}  // namespace

CaliperManager::CaliperManager(RocketFigure& figure, DesignPhysics& physics, QObject* parent)
  : QObject(parent),
    m_figure(&figure),
    m_physics(&physics),
    m_lines{CaliperLine(0.0, figure.figureDotsPerInch()),
            CaliperLine(0.0, figure.figureDotsPerInch())},
    m_horizontalLines{HorizontalCaliperLine(0.0, figure.figureDotsPerInch()),
                      HorizontalCaliperLine(0.0, figure.figureDotsPerInch())},
    m_positionsView(figure.view()),
    m_verticalDistance(std::make_shared<DoubleBinding>(0.0, unitGroup(UnitGroupId::LENGTH))),
    m_horizontalDistance(std::make_shared<DoubleBinding>(0.0, unitGroup(UnitGroupId::LENGTH)))
{
    if (physics.figure() != &figure)
    {
        bug("CaliperManager: the physics must be of the figure");
    }
    for (const QObject* ancestor = parent; ancestor != nullptr; ancestor = ancestor->parent())
    {
        if (ancestor == &figure)
        {
            bug("CaliperManager: the manager must not be a child of its figure");
        }
    }

    // The lines at 0 with their labels, each the sibling of the other (CaliperManager.java:
    // 186-197).
    const std::array<QString, 2> labels{QStringLiteral("1"), QStringLiteral("2")};
    for (std::size_t i = 0; i < 2; ++i)
    {
        m_lines.at(i).setHandleLabel(labels.at(i));
        m_lines.at(i).setSiblingLine(&m_lines.at(1 - i));
        m_horizontalLines.at(i).setHandleLabel(labels.at(i));
        m_horizontalLines.at(i).setSiblingLine(&m_horizontalLines.at(1 - i));
    }

    // Any change of the rocket ends snap mode (Java's StateChangeListener and
    // ComponentChangeListener, which hear the same events).
    m_rocketConnection = figure.rocket().addComponentChangeListener(
        guarded([this] { rocketChanged(); }, guardContext()));
    connect(&figure, &ScaleFigure::changed, this,
            guarded([this] { figureChanged(); }, guardContext()));
    connect(&physics, &DesignPhysics::updated, this,
            guarded([this] { physicsUpdated(); }, guardContext()));

    // RocketPanel.addExtras(): the positions of the view shown, from the rocket as it is now.
    loadCaliperStateForView(m_positionsView);
    updateFigureElements();
}

CaliperManager::~CaliperManager()
{
    RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return;
    }
    removeTopExtras(*figure);
    showOverlay(*figure, Overlay::ROCKET_INFO);
    figure->update();
}

// ---------------------------------------------------------------------------------- the tool

void CaliperManager::setEnabled(bool enabled)
{
    // OpenRocket bug 88: turning the calipers off leaves snap mode (Java's setEnabled() kept it:
    // the overlay showed the snap instruction, presses were ignored, the next click was eaten).
    if (!enabled && m_snapModeActive)
    {
        exitSnapMode();
    }
    // Deviation: a drag under way ends too (class comment).
    if (!enabled)
    {
        m_dragging.reset();
        m_shiftDragSnappedTarget.reset();
        for (std::size_t i = 0; i < 2; ++i)
        {
            m_lines.at(i).setDragPositionLabel(std::nullopt);
            m_horizontalLines.at(i).setDragPositionLabel(std::nullopt);
        }
    }
    m_enabled = enabled;
    // Initialize the mode's positions if not already set.
    const bool unset = m_mode == CaliperMode::VERTICAL
                           ? std::isnan(m_positions.caliper1X) || std::isnan(m_positions.caliper2X)
                           : std::isnan(m_positions.caliper1Y) || std::isnan(m_positions.caliper2Y);
    if (enabled && unset)
    {
        initializeCaliperPositions();
    }
    refreshInfoMessage();
    figureUpdate();
}

void CaliperManager::onSwitchTo3D()
{
    // Called when switching to 3D view - saves state and disables caliper.
    saveCurrentCaliperState();
    m_wasEnabledBefore3D = m_enabled;
    if (m_enabled)
    {
        setEnabled(false);
    }
}

void CaliperManager::onSwitchTo2D()
{
    // Called when switching to 2D view - restores caliper state if it was enabled.
    if (m_wasEnabledBefore3D)
    {
        setEnabled(true);
    }
    m_wasEnabledBefore3D = false;
}

void CaliperManager::setMode(CaliperMode mode)
{
    if (m_mode == mode || (mode != CaliperMode::VERTICAL && mode != CaliperMode::HORIZONTAL))
    {
        return;
    }
    m_mode = mode;
    // Exit snap mode when switching between vertical and horizontal.
    if (m_snapModeActive)
    {
        exitSnapMode();
    }
    if (UnitSelector* selector = m_unitSelector.data(); selector != nullptr)
    {
        selector->setBinding(currentDistanceBinding());
    }
    figureUpdate();
}

void CaliperManager::setSnapEnabled(bool snapEnabled)
{
    m_snapEnabled = snapEnabled;
    refreshInfoMessage();
}

void CaliperManager::setUnitSelector(UnitSelector* selector)
{
    m_unitSelector = selector;
    if (selector != nullptr)
    {
        selector->setBinding(currentDistanceBinding());
    }
}

// ----------------------------------------------------------------------------- the positions

double CaliperManager::caliperPosition(int caliperNumber) const
{
    const bool first = lineIndex(caliperNumber) == 0;
    if (m_mode == CaliperMode::VERTICAL)
    {
        return first ? m_positions.caliper1X : m_positions.caliper2X;
    }
    return first ? m_positions.caliper1Y : m_positions.caliper2Y;
}

void CaliperManager::setCaliperPosition(int caliperNumber, double value)
{
    const bool first = lineIndex(caliperNumber) == 0;
    if (m_mode == CaliperMode::VERTICAL)
    {
        setCaliperLinePosition(first, value);
    }
    else
    {
        setHorizontalCaliperLinePosition(first, value);
    }
}

const CaliperLine& CaliperManager::caliperLine(int caliperNumber) const
{
    return m_lines.at(lineIndex(caliperNumber));
}

const HorizontalCaliperLine& CaliperManager::horizontalCaliperLine(int caliperNumber) const
{
    return m_horizontalLines.at(lineIndex(caliperNumber));
}

QTransform CaliperManager::modelToScreenTransform() const
{
    const RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return {};
    }
    const QPoint origin = figure->subjectOrigin();
    const double scale  = figure->absoluteScale();
    QTransform   transform;
    transform.translate(origin.x(), origin.y());
    transform.scale(scale, -scale);  // Y is inverted
    return transform;
}

Point2D CaliperManager::screenToModel(QPointF pixel) const
{
    const RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return {kNaN, kNaN};
    }
    // AffineTransform.inverseTransform() of translate(origin) * scale(s, -s): the translation
    // taken off, then divided by the scale.
    const QPoint origin = figure->subjectOrigin();
    const double scale  = figure->absoluteScale();
    return {(pixel.x() - origin.x()) / scale, (pixel.y() - origin.y()) / -scale};
}

CaliperManager::CaliperState& CaliperManager::stateForView(FigureView view) noexcept
{
    return view == FigureView::BACK ? m_backViewState : m_sideViewState;
}

void CaliperManager::saveCurrentCaliperState() noexcept
{
    stateForView(m_positionsView) = m_positions;
}

void CaliperManager::loadCaliperStateForView(FigureView view)
{
    m_positionsView = view;
    m_positions     = stateForView(view);
    // If the state is uninitialized (NaN), initialize it for this view.
    if (std::isnan(m_positions.caliper1X) || std::isnan(m_positions.caliper2X) ||
        std::isnan(m_positions.caliper1Y) || std::isnan(m_positions.caliper2Y))
    {
        initializeCaliperPositions();
        return;
    }
    placeLines();
    updateCaliperDistance();
    updateCaliperHorizontalDistance();
}

void CaliperManager::initializeCaliperPositions()
{
    const RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return;
    }
    const BoundingBox bounds =
        std::as_const(figure->rocket()).getSelectedConfiguration().getBoundingBox();
    const Coordinate span = bounds.span();
    CaliperState&    p    = m_positions;
    if (m_positionsView == FigureView::BACK)
    {
        // For the back view, symmetric positions around 0 (the centre of the view).
        if (span.y <= 0)
        {
            p.caliper1X = -0.1;
            p.caliper2X = 0.1;
            // For the horizontal calipers: 1 at the top (positive y), 2 at the bottom.
            p.caliper1Y = 0.1;
            p.caliper2Y = -0.1;
        }
        else
        {
            // The screen's x is the model's z, its y the model's y, but Java takes the vertical
            // lines from the span's y and the horizontal ones from its z (kept).
            const double halfSpanX = span.y / 2.0;
            const double halfSpanY = span.z / 2.0;
            p.caliper1X            = -halfSpanX;
            p.caliper2X            = halfSpanX;
            p.caliper1Y            = halfSpanY;
            p.caliper2Y            = -halfSpanY;
        }
    }
    else
    {
        // The side and top views: fractions of the rocket's length, unless the box is invalid or
        // the default empty box (0 to 1).
        const bool isEmptyBounds = span.x <= 0 || (MathUtil::equals(bounds.min().x, 0.0) &&
                                                   MathUtil::equals(bounds.max().x, 1.0));
        if (isEmptyBounds)
        {
            p.caliper1X = 0.0;
            p.caliper2X = 0.2;
            p.caliper1Y = 0.05;
            p.caliper2Y = -0.05;
        }
        else
        {
            // 15 % and 85 % of the rocket's length, and symmetric heights.
            const double length    = span.x;
            p.caliper1X            = bounds.min().x + (0.15 * length);
            p.caliper2X            = bounds.min().x + (0.85 * length);
            const double halfSpanY = span.y / 2.0;
            p.caliper1Y            = halfSpanY;
            p.caliper2Y            = -halfSpanY;
        }
    }
    placeLines();
    updateCaliperDistance();
    updateCaliperHorizontalDistance();
    saveCurrentCaliperState();
}

void CaliperManager::placeLines()
{
    m_lines.at(0).setX(m_positions.caliper1X);
    m_lines.at(1).setX(m_positions.caliper2X);
    m_horizontalLines.at(0).setY(m_positions.caliper1Y);
    m_horizontalLines.at(1).setY(m_positions.caliper2Y);
}

void CaliperManager::updateCaliperDistance()
{
    if (std::isnan(m_positions.caliper1X) || std::isnan(m_positions.caliper2X))
    {
        return;
    }
    m_verticalDistance->setValue(std::abs(m_positions.caliper2X - m_positions.caliper1X));
}

void CaliperManager::updateCaliperHorizontalDistance()
{
    if (std::isnan(m_positions.caliper1Y) || std::isnan(m_positions.caliper2Y))
    {
        return;
    }
    m_horizontalDistance->setValue(std::abs(m_positions.caliper2Y - m_positions.caliper1Y));
}

void CaliperManager::setCaliperLinePosition(bool caliper1, double position)
{
    if (std::isnan(position))
    {
        return;
    }
    (caliper1 ? m_positions.caliper1X : m_positions.caliper2X) = position;
    m_lines.at(caliper1 ? 0 : 1).setX(position);
    updateCaliperDistance();
    saveCurrentCaliperState();
    figureUpdate();
}

void CaliperManager::setHorizontalCaliperLinePosition(bool caliper1, double position)
{
    if (std::isnan(position))
    {
        return;
    }
    (caliper1 ? m_positions.caliper1Y : m_positions.caliper2Y) = position;
    m_horizontalLines.at(caliper1 ? 0 : 1).setY(position);
    updateCaliperHorizontalDistance();
    saveCurrentCaliperState();
    figureUpdate();
}

// --------------------------------------------------------------------------------- the mouse

bool CaliperManager::handleMousePressed(QPointF pixel)
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return false;
    }
    // Screen-space hit tests of the handle and the line, caliper 1 first.
    const QTransform transform = modelToScreenTransform();
    const QRect      visible   = figure->visibleRect();
    for (int caliper = 1; caliper <= 2; ++caliper)
    {
        const std::size_t i = lineIndex(caliper);
        const bool hit = m_mode == CaliperMode::VERTICAL
                             ? m_lines.at(i).isHandleOrLineHit(pixel, transform, visible)
                             : m_horizontalLines.at(i).isHandleOrLineHit(pixel, transform, visible);
        if (hit)
        {
            m_dragging = Drag{.mode = m_mode, .caliperNumber = caliper};
            setInfoMessage(draggingInfoMessage());
            return true;
        }
    }
    return false;
}

bool CaliperManager::handleMouseDragged(QPointF pixel, bool shiftDown)
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr || !m_dragging.has_value())
    {
        return false;
    }
    const Drag        drag     = *m_dragging;
    const Point2D     model    = screenToModel(pixel);
    const CaliperMode dragMode = drag.mode;
    const bool        vertical = dragMode == CaliperMode::VERTICAL;
    double            position = vertical ? model.x : model.y;

    // Snap when Shift is held or snapping is on.
    if (shiftDown || m_snapEnabled)
    {
        // The targets are computed for the drag when snap mode does not hold them, and cleared
        // again after: a copy of the snapped target is kept, never an index into them.
        const bool wasInSnapMode = m_snapModeActive;
        if (!wasInSnapMode)
        {
            updateSnapTargets();
        }
        const FigureView view = figure->view();
        // Java takes the caliper's position (the mouse's coordinate in the moved direction) and
        // the mouse's other coordinate, and measures in the moved direction alone.
        const std::optional<std::size_t> nearest =
            CaliperSnapSearch::findNearestSnapTargetForCaliper(
                m_currentSnapTargets, dragMode, vertical ? position : model.x,
                vertical ? model.y : position, view,
                kShiftDragSnapPixelTolerance / figure->absoluteScale());
        if (nearest.has_value())
        {
            const CaliperSnapTarget& target = m_currentSnapTargets.at(*nearest);
            position                        = target.getSnapValue(dragMode, view);
            m_shiftDragSnappedTarget        = target;
        }
        else
        {
            m_shiftDragSnappedTarget.reset();
        }
        if (!wasInSnapMode)
        {
            m_currentSnapTargets.clear();
        }
    }
    else
    {
        m_shiftDragSnappedTarget.reset();
    }

    const bool    first = drag.caliperNumber == 1;
    const QString label =
        QtStrings::fromUtf8(currentDistanceBinding()->getCurrentUnit().toStringUnit(position));
    if (vertical)
    {
        m_lines.at(first ? 0 : 1).setDragPositionLabel(label);
        setCaliperLinePosition(first, position);
    }
    else
    {
        m_horizontalLines.at(first ? 0 : 1).setDragPositionLabel(label);
        setHorizontalCaliperLinePosition(first, position);
    }
    return true;
}

void CaliperManager::handleMouseReleased()
{
    const bool wasDragging = isDragging();
    m_dragging.reset();
    for (std::size_t i = 0; i < 2; ++i)
    {
        m_lines.at(i).setDragPositionLabel(std::nullopt);
        m_horizontalLines.at(i).setDragPositionLabel(std::nullopt);
    }
    // The snapped target goes when the drag stops.
    m_shiftDragSnappedTarget.reset();
    if (wasDragging)
    {
        refreshInfoMessage();
        figureUpdate();
    }
}

void CaliperManager::handleMouseMoved(QPointF pixel)
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return;
    }
    const QTransform transform = modelToScreenTransform();
    const QRect      visible   = figure->visibleRect();
    bool             repaint   = false;
    for (std::size_t i = 0; i < 2; ++i)
    {
        if (m_mode == CaliperMode::VERTICAL)
        {
            CaliperLine& line      = m_lines.at(i);
            const bool   hit       = line.isHandleOrLineHit(pixel, transform, visible);
            const bool   indicator = line.isIndicatorHit(pixel, transform, visible);
            repaint = repaint || line.isHovered() != hit || line.isIndicatorHovered() != indicator;
            line.setHovered(hit);
            line.setIndicatorHovered(indicator);
        }
        else
        {
            HorizontalCaliperLine& line      = m_horizontalLines.at(i);
            const bool             hit       = line.isHandleOrLineHit(pixel, transform, visible);
            const bool             indicator = line.isIndicatorHit(pixel, transform, visible);
            repaint = repaint || line.isHovered() != hit || line.isIndicatorHovered() != indicator;
            line.setHovered(hit);
            line.setIndicatorHovered(indicator);
        }
    }
    if (repaint)
    {
        figureUpdate();
    }
}

void CaliperManager::handleMouseExited()
{
    if (!m_enabled)
    {
        return;
    }
    bool wasHovered = false;
    for (std::size_t i = 0; i < 2; ++i)
    {
        if (m_mode == CaliperMode::VERTICAL)
        {
            CaliperLine& line = m_lines.at(i);
            wasHovered        = wasHovered || line.isHovered() || line.isIndicatorHovered();
            line.setHovered(false);
            line.setIndicatorHovered(false);
        }
        else
        {
            HorizontalCaliperLine& line = m_horizontalLines.at(i);
            wasHovered = wasHovered || line.isHovered() || line.isIndicatorHovered();
            line.setHovered(false);
            line.setIndicatorHovered(false);
        }
    }
    if (wasHovered)
    {
        figureUpdate();
    }
}

bool CaliperManager::isPressingIndicator(QPointF pixel) const
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return false;
    }
    const QTransform transform = modelToScreenTransform();
    const QRect      visible   = figure->visibleRect();
    for (std::size_t i = 0; i < 2; ++i)
    {
        const bool hit = m_mode == CaliperMode::VERTICAL
                             ? m_lines.at(i).isIndicatorHit(pixel, transform, visible)
                             : m_horizontalLines.at(i).isIndicatorHit(pixel, transform, visible);
        if (hit)
        {
            return true;
        }
    }
    return false;
}

bool CaliperManager::isAnyLineHovered() const noexcept
{
    if (m_mode == CaliperMode::VERTICAL)
    {
        return m_lines[0].isHovered() || m_lines[0].isIndicatorHovered() ||
               m_lines[1].isHovered() || m_lines[1].isIndicatorHovered();
    }
    return m_horizontalLines[0].isHovered() || m_horizontalLines[0].isIndicatorHovered() ||
           m_horizontalLines[1].isHovered() || m_horizontalLines[1].isIndicatorHovered();
}

int CaliperManager::handleClickedAt(QPointF pixel) const
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return 0;
    }
    const QTransform transform = modelToScreenTransform();
    const QRect      visible   = figure->visibleRect();
    for (int caliper = 1; caliper <= 2; ++caliper)
    {
        const std::size_t           i = lineIndex(caliper);
        const std::optional<QRectF> bounds =
            m_mode == CaliperMode::VERTICAL
                ? m_lines.at(i).handleBounds(transform, visible)
                : m_horizontalLines.at(i).handleBounds(transform, visible);
        // Java's Rectangle2D.contains(): half-open.
        if (bounds.has_value() && pixel.x() >= bounds->x() && pixel.y() >= bounds->y() &&
            pixel.x() < bounds->x() + bounds->width() && pixel.y() < bounds->y() + bounds->height())
        {
            return caliper;
        }
    }
    return 0;
}

bool CaliperManager::handleIndicatorClick(QPointF pixel)
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || m_snapModeActive || figure == nullptr)
    {
        return false;
    }
    const QTransform transform = modelToScreenTransform();
    const QRect      visible   = figure->visibleRect();
    for (int caliper = 1; caliper <= 2; ++caliper)
    {
        const std::size_t i = lineIndex(caliper);
        const bool hit = m_mode == CaliperMode::VERTICAL
                             ? m_lines.at(i).isIndicatorHit(pixel, transform, visible)
                             : m_horizontalLines.at(i).isIndicatorHit(pixel, transform, visible);
        if (hit)
        {
            moveCaliperLineIntoView(caliper);
            return true;
        }
    }
    return false;
}

void CaliperManager::moveCaliperLineIntoView(int caliperNumber)
{
    const bool          first  = lineIndex(caliperNumber) == 0;
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return;
    }
    // The visible bounds in model coordinates (Java's Rectangle: x + width, y + height).
    const QRect   visible = figure->visibleRect();
    const Point2D topLeft = screenToModel(QPointF(visible.x(), visible.y()));
    const Point2D bottomRight =
        screenToModel(QPointF(visible.x() + visible.width(), visible.y() + visible.height()));

    if (m_mode == CaliperMode::VERTICAL)
    {
        // The model's x grows to the right: from the left edge to the right one.
        const double current = first ? m_positions.caliper1X : m_positions.caliper2X;
        const double sibling = first ? m_positions.caliper2X : m_positions.caliper1X;
        setCaliperLinePosition(first, intoViewPosition(current, sibling, topLeft.x, bottomRight.x));
    }
    else
    {
        // The model's y grows upwards: the visible extent's least and greatest y.
        const double minY    = MathUtil::javaMin(topLeft.y, bottomRight.y);
        const double maxY    = MathUtil::javaMax(topLeft.y, bottomRight.y);
        const double current = first ? m_positions.caliper1Y : m_positions.caliper2Y;
        const double sibling = first ? m_positions.caliper2Y : m_positions.caliper1Y;
        setHorizontalCaliperLinePosition(first, intoViewPosition(current, sibling, minY, maxY));
    }
}

// --------------------------------------------------------------------------------- snap mode

void CaliperManager::enterSnapMode(int caliperNumber)
{
    requireCaliperNumber(caliperNumber);
    const bool wasActive = m_snapModeActive;
    m_snapModeActive     = true;
    m_activeSnapCaliper  = caliperNumber;
    m_hoveredSnapTarget.reset();
    updateSnapTargets();
    setInfoMessage(InfoMessage::SNAP_MODE);
    figureUpdate();
    // Java requests the scroll pane's focus here, so that Escape works.
    if (!wasActive)
    {
        Q_EMIT snapModeChanged(true);
    }
}

void CaliperManager::exitSnapMode()
{
    const bool wasActive = m_snapModeActive;
    m_snapModeActive     = false;
    m_activeSnapCaliper.reset();
    m_hoveredSnapTarget.reset();
    m_currentSnapTargets.clear();
    refreshInfoMessage();
    figureUpdate();
    if (wasActive)
    {
        Q_EMIT snapModeChanged(false);
    }
}

void CaliperManager::updateSnapTargets()
{
    m_currentSnapTargets.clear();
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr)
    {
        return;
    }
    // The CG and CP where RocketPanel.updateExtras() gave them: the carets' positions for the
    // figure's view and rotation now (none in the back view or without length).
    DesignPhysics::CaretPositions carets;
    if (const DesignPhysics* physics = m_physics.data(); physics != nullptr)
    {
        carets = DesignPhysics::caretPositions(physics->physics(), figure->view(),
                                               figure->rotation(true));
    }
    m_currentSnapTargets = CaliperSnapRegistry::figureSnapTargets(
        std::as_const(figure->rocket()).getSelectedConfiguration(), figure->view(),
        figure->rotation(), m_mode, Point2D{carets.cgX, carets.cgY},
        Point2D{carets.cpX, carets.cpY});
}

std::optional<std::size_t> CaliperManager::findNearestSnapTarget(QPointF pixel) const
{
    const RocketFigure* figure = m_figure.data();
    if (!m_enabled || figure == nullptr || m_currentSnapTargets.empty())
    {
        return std::nullopt;
    }
    return CaliperSnapSearch::findNearestSnapTarget(m_currentSnapTargets, screenToModel(pixel),
                                                    figure->view(), m_mode,
                                                    kSnapPixelTolerance / figure->absoluteScale());
}

void CaliperManager::handleSnapModeMouseMoved(QPointF pixel)
{
    if (!m_snapModeActive)
    {
        return;
    }
    const std::optional<std::size_t> nearest = findNearestSnapTarget(pixel);
    std::optional<CaliperSnapTarget> target;
    if (nearest.has_value())
    {
        target = m_currentSnapTargets.at(*nearest);
    }
    if (!sameSnapTarget(target, m_hoveredSnapTarget))
    {
        m_hoveredSnapTarget = std::move(target);
        figureUpdate();
    }
}

bool CaliperManager::handleSnapModeMouseClicked(QPointF pixel)
{
    const RocketFigure* figure = m_figure.data();
    if (!m_snapModeActive || !m_activeSnapCaliper.has_value())
    {
        return false;
    }
    const std::optional<std::size_t> nearest = findNearestSnapTarget(pixel);
    if (!nearest.has_value() || figure == nullptr)
    {
        // A click on empty space leaves snap mode.
        exitSnapMode();
        return false;
    }
    // The caliper snaps to the target.
    const double snapValue = m_currentSnapTargets.at(*nearest).getSnapValue(m_mode, figure->view());
    const bool   first     = *m_activeSnapCaliper == 1;
    if (m_mode == CaliperMode::VERTICAL)
    {
        setCaliperLinePosition(first, snapValue);
    }
    else
    {
        setHorizontalCaliperLinePosition(first, snapValue);
    }
    exitSnapMode();
    return true;
}

// ------------------------------------------------------------------- the hint and the overlay

QString CaliperManager::infoMessageText(InfoMessage message)
{
    switch (message)
    {
        case InfoMessage::DEFAULT:
            //: RocketPanel.lbl.infoMessage
            return tr(
                "<html>Click to select &nbsp;&nbsp; Shift+click to select other &nbsp;&nbsp; "
                "Double-click to edit &nbsp;&nbsp; Click+drag to move");
        case InfoMessage::CALIPER_DRAGGING:
            //: RocketPanel.lbl.infoMessage.caliperDragging
            return tr(
                "<html>Click+drag to move caliper &nbsp;&nbsp; Shift+click+drag to snap move");
        case InfoMessage::CALIPER_SNAP:
            //: RocketPanel.lbl.infoMessage.caliperSnap
            return tr("<html>Snap active \u2014 Click+drag to snap caliper to geometry");
        case InfoMessage::CALIPER_DRAGGING_SNAP:
            //: RocketPanel.lbl.infoMessage.caliperDraggingSnap
            return tr("<html>Snap-moving caliper to nearest geometry");
        case InfoMessage::SNAP_MODE:
            //: RocketPanel.lbl.infoMessage.snapMode
            return tr(
                "<html>Select edge or point to snap to &nbsp;&nbsp; Press Escape or click "
                "empty space to exit");
    }
    QTROCKET_UNREACHABLE();
}

void CaliperManager::setInfoMessage(InfoMessage message)
{
    if (m_infoMessage == message)
    {
        return;
    }
    m_infoMessage = message;
    Q_EMIT infoMessageChanged();
}

void CaliperManager::refreshInfoMessage()
{
    if (!m_enabled)
    {
        setInfoMessage(InfoMessage::DEFAULT);
    }
    else if (m_snapEnabled)
    {
        setInfoMessage(InfoMessage::CALIPER_SNAP);
    }
    else
    {
        setInfoMessage(InfoMessage::CALIPER_DRAGGING);
    }
}

CaliperManager::InfoMessage CaliperManager::draggingInfoMessage() const noexcept
{
    return m_snapEnabled ? InfoMessage::CALIPER_DRAGGING_SNAP : InfoMessage::CALIPER_DRAGGING;
}

// ---------------------------------------------------------------------------- the elements

void CaliperManager::figureUpdate()
{
    updateFigureElements();
    if (RocketFigure* figure = m_figure.data(); figure != nullptr)
    {
        figure->update();
    }
    Q_EMIT changed();
}

void CaliperManager::updateFigureElements()
{
    RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return;
    }
    removeTopExtras(*figure);

    // The overlay: the snap mode's instruction instead of the information, none while dragging.
    if (m_snapModeActive && m_activeSnapCaliper.has_value())
    {
        m_snapModeInfo.setCaliperNumber(*m_activeSnapCaliper);
        showOverlay(*figure, Overlay::SNAP_MODE_INFO);
    }
    else if (isDragging())
    {
        showOverlay(*figure, Overlay::NONE);
    }
    else
    {
        showOverlay(*figure, Overlay::ROCKET_INFO);
    }

    if (!m_enabled)
    {
        return;
    }
    // Only the active snap caliper is drawn translucent.
    for (std::size_t i = 0; i < 2; ++i)
    {
        const bool active = m_snapModeActive && m_activeSnapCaliper == static_cast<int>(i) + 1;
        m_lines.at(i).setSnapMode(active);
        m_horizontalLines.at(i).setSnapMode(active);
    }
    for (std::size_t i = 0; i < 2; ++i)
    {
        if (m_mode == CaliperMode::VERTICAL)
        {
            figure->addRelativeTopExtra(m_lines.at(i));
        }
        else
        {
            figure->addRelativeTopExtra(m_horizontalLines.at(i));
        }
    }
    // The hovered target's highlight in snap mode, then the drag's snapped target's.
    if (m_snapModeActive && m_hoveredSnapTarget.has_value())
    {
        m_hoverHighlight.emplace(*m_hoveredSnapTarget, figure->view());
        figure->addRelativeTopExtra(*m_hoverHighlight);
    }
    if (m_shiftDragSnappedTarget.has_value())
    {
        m_dragHighlight.emplace(*m_shiftDragSnappedTarget, figure->view());
        figure->addRelativeTopExtra(*m_dragHighlight);
    }
}

void CaliperManager::removeTopExtras(RocketFigure& figure) const
{
    for (std::size_t i = 0; i < 2; ++i)
    {
        figure.removeRelativeTopExtra(m_lines.at(i));
        figure.removeRelativeTopExtra(m_horizontalLines.at(i));
    }
    if (m_hoverHighlight.has_value())
    {
        figure.removeRelativeTopExtra(*m_hoverHighlight);
    }
    if (m_dragHighlight.has_value())
    {
        figure.removeRelativeTopExtra(*m_dragHighlight);
    }
}

void CaliperManager::showOverlay(RocketFigure& figure, Overlay overlay)
{
    if (overlay == m_overlay)
    {
        return;
    }
    // The information overlay is the physics' (it added it, and takes it back when it goes):
    // once the physics is gone, there is none to show.
    DesignPhysics* physics = m_physics.data();
    if (m_overlay == Overlay::SNAP_MODE_INFO)
    {
        figure.removeAbsoluteExtra(m_snapModeInfo);
    }
    else if (m_overlay == Overlay::ROCKET_INFO && physics != nullptr)
    {
        figure.removeAbsoluteExtra(physics->info());
    }
    m_overlay = Overlay::NONE;
    if (overlay == Overlay::SNAP_MODE_INFO)
    {
        figure.addAbsoluteExtra(m_snapModeInfo);
        m_overlay = overlay;
    }
    else if (overlay == Overlay::ROCKET_INFO && physics != nullptr)
    {
        figure.addAbsoluteExtra(physics->info());
        m_overlay = overlay;
    }
}

// ---------------------------------------------------------------------------------- listeners

void CaliperManager::figureChanged()
{
    const RocketFigure* figure = m_figure.data();
    if (figure == nullptr)
    {
        return;
    }
    // A view switch (RocketPanel.applyViewTypeSelection()): the positions of the old view are
    // saved, those of the new one loaded.
    const bool newView = figure->view() != m_positionsView;
    if (newView)
    {
        saveCurrentCaliperState();
        loadCaliperStateForView(figure->view());
    }
    // Update the snap targets when the rotation, the zoom or the view changes.
    if (m_snapModeActive && m_enabled)
    {
        updateSnapTargets();
        figureUpdate();
    }
    else if (newView)
    {
        figureUpdate();
    }
}

void CaliperManager::rocketChanged()
{
    // Exit snap mode when the rocket changes (a component added, removed or modified, an undo).
    if (m_snapModeActive)
    {
        exitSnapMode();
    }
}

void CaliperManager::physicsUpdated()
{
    // RocketPanel.updateExtras() gives the calipers the new CG and CP and, in snap mode, computes
    // the targets again.
    if (m_snapModeActive)
    {
        updateSnapTargets();
    }
}

}  // namespace QtRocket::Gui
