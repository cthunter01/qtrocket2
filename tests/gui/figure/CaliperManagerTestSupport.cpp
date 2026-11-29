#include "figure/CaliperManagerTestSupport.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <QApplication>
#include <QEvent>
#include <QMouseEvent>
#include <QObject>
#include <QPointF>
#include <QSize>
#include <QWidget>
#include <Qt>

#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/rocket/RocketComponent.h"
#include "figure/DesignPinSupport.h"

namespace QtRocket::Gui::Test
{

namespace
{

/// The probes' resolution (GUIUtil.getDPI() when headless).
constexpr double kProbeDotsPerInch = 96.0;
/// The size the probes fit the figure to.
constexpr QSize kProbeFitSize(1000, 700);

}  // namespace

CaliperMouseRouter::CaliperMouseRouter(QWidget& figure, CaliperManager& calipers)
  : m_calipers(&calipers)
{
    // The moves without a button reach a widget only with mouse tracking (QApplication::notify()
    // drops them otherwise; Java's mouseMoved() always comes).
    figure.setMouseTracking(true);
    figure.installEventFilter(this);
}

bool CaliperMouseRouter::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Leave)
    {
        m_calipers->handleMouseExited();
        return false;
    }
    auto* const mouse = dynamic_cast<QMouseEvent*>(event);
    if (mouse == nullptr)
    {
        return QObject::eventFilter(watched, event);
    }
    switch (event->type())
    {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick:
            return pressed(*mouse);
        case QEvent::MouseMove:
            return moved(*mouse);
        case QEvent::MouseButtonRelease:
            return released(*mouse);
        default:
            return QObject::eventFilter(watched, event);
    }
}

bool CaliperMouseRouter::pressed(QMouseEvent& event)
{
    m_button        = event.button();
    m_pressPosition = event.position();
    m_moved         = false;
    // In snap mode, the press does nothing (no selection, no pan, no rotation).
    if (m_calipers->isSnapModeActive())
    {
        event.accept();
        return true;
    }
    if (event.button() == Qt::LeftButton && (m_calipers->handleMousePressed(event.position()) ||
                                             m_calipers->isPressingIndicator(event.position())))
    {
        event.accept();
        return true;
    }
    return false;
}

bool CaliperMouseRouter::moved(QMouseEvent& event)
{
    if (event.buttons() == Qt::NoButton)
    {
        if (m_calipers->isSnapModeActive())
        {
            m_calipers->handleSnapModeMouseMoved(event.position());
        }
        else
        {
            m_calipers->handleMouseMoved(event.position());
        }
        return false;
    }
    if ((event.position() - m_pressPosition).manhattanLength() >= QApplication::startDragDistance())
    {
        m_moved = true;
    }
    if (m_calipers->isSnapModeActive())
    {
        event.accept();
        return true;
    }
    if (m_calipers->handleMouseDragged(event.position(),
                                       event.modifiers().testFlag(Qt::ShiftModifier)))
    {
        // A drag of a line that moved is no click, however short (RocketPanel::figureMoved()).
        if (event.position() != m_pressPosition)
        {
            m_moved = true;
        }
        event.accept();
        return true;
    }
    return false;
}

bool CaliperMouseRouter::released(QMouseEvent& event)
{
    if (event.button() != m_button)
    {
        return false;
    }
    m_calipers->handleMouseReleased();
    const bool click = !m_moved;
    m_button         = Qt::NoButton;
    m_moved          = false;
    if (click)
    {
        if (m_calipers->isSnapModeActive())
        {
            m_calipers->handleSnapModeMouseClicked(event.position());
        }
        else
        {
            m_calipers->handleIndicatorClick(event.position());
        }
    }
    return false;
}

CaliperTestFigure::CaliperTestFigure(std::string_view source, std::string_view name,
                                     FigureView view, double rotation)
  : m_design(QtRocket::Test::loadPinnedDesign(source, name))
{
    if (!m_design.isLoaded())
    {
        return;
    }
    m_figure = std::make_unique<RocketFigure>(m_design.rocket(), m_preferences, kProbeDotsPerInch,
                                              nullptr);
    m_figure->setView(view);
    m_figure->setRotation(rotation);
    m_figure->scaleToFit(kProbeFitSize);
    m_figure->updateFigure();
    m_figure->resize(m_figure->canvasSize());
    m_figure->updateFigure();
    m_physics  = std::make_unique<DesignPhysics>(*m_figure, m_preferences);
    m_calipers = std::make_unique<CaliperManager>(*m_figure, *m_physics);
    m_router   = std::make_unique<CaliperMouseRouter>(*m_figure, *m_calipers);
}

CaliperTestFigure::~CaliperTestFigure()
{
    // The router goes first (it watches the figure), then the manager, the physics and the
    // figure: the reverse order of their making.
    m_router.reset();
    m_calipers.reset();
    m_physics.reset();
    m_figure.reset();
}

std::string CaliperTestFigure::targetName(const std::optional<CaliperSnapTarget>& target) const
{
    if (!target.has_value())
    {
        return "none";
    }
    const RocketComponent* component = rocket().findComponent(target->getComponentId());
    return (component == nullptr ? std::string("?") : component->getName()) + "/" +
           target->getDescription();
}

}  // namespace QtRocket::Gui::Test
