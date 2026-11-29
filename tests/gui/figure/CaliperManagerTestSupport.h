#pragma once

// The design view's calipers in a test: a pinned design's figure fitted as the calipers' Java
// probes fitted OpenRocket's (CaliperSnapProbe and the M5 scout's CaliperBehaviourProbe: 1000 x 700
// pixels at 96 dots per inch), its DesignPhysics and its CaliperManager; and the figure's mouse
// events given to the manager as OpenRocket's RocketPanel gives them to its CaliperManager.

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <QObject>
#include <QPointF>
#include <Qt>

#include "QtRocket/figure/CaliperSnapTarget.h"
#include "QtRocket/figure/FigureView.h"
#include "QtRocket/gui/figure/CaliperManager.h"
#include "QtRocket/gui/figure/DesignPhysics.h"
#include "QtRocket/gui/figure/RocketFigure.h"
#include "QtRocket/preferences/InMemoryPreferences.h"
#include "figure/DesignPinSupport.h"

class QEvent;
class QMouseEvent;
class QWidget;

namespace QtRocket
{
class Rocket;
}  // namespace QtRocket

namespace QtRocket::Gui::Test
{

/// Gives the mouse events of a figure to its CaliperManager as the mouse listener of OpenRocket's
/// RocketPanel (its scroll pane's, RocketPanel.java:336-470) gives them to its CaliperManager,
/// with the pixels of the figure (Java's event point plus the viewport's position): the tests'
/// stand-in for the design view's routing, which RocketPanel does in QtRocket.
/// - A press: in snap mode the calipers' (accepted, nothing else); else, of the left button, the
///   calipers' when handleMousePressed() starts a drag or isPressingIndicator().
/// - A move with a button held: in snap mode the calipers' (nothing); else handleMouseDragged()
///   with Shift as the event has it. A move without one: handleSnapModeMouseMoved() in snap mode,
///   handleMouseMoved() otherwise.
/// - The release: handleMouseReleased(); then, when the mouse moved less than the platform's drag
///   distance since the press and no drag of a line moved with it (a click: RocketPanel's rule),
///   handleSnapModeMouseClicked() in snap mode (any button), handleIndicatorClick() otherwise.
/// - The mouse leaving the figure: handleMouseExited().
class CaliperMouseRouter final : public QObject
{
public:
    /// Watches @p figure's mouse events for @p calipers (an event filter, parentless), with the
    /// figure's mouse tracking on (the hover needs the moves without a button); both must outlive
    /// the router.
    CaliperMouseRouter(QWidget& figure, CaliperManager& calipers);

    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    bool pressed(QMouseEvent& event);
    bool moved(QMouseEvent& event);
    bool released(QMouseEvent& event);

    CaliperManager* m_calipers;
    /// The button pressed and where, until its release.
    Qt::MouseButton m_button{Qt::NoButton};
    QPointF         m_pressPosition;
    bool            m_moved{false};
};

/// A pinned design (loadPinnedDesign()) in @p view at @p rotation, its RocketFigure fitted as the
/// calipers' probes fitted OpenRocket's: made at 96 dots per inch, scaleToFit() 1000 x 700, the
/// canvas size, brought up to date; its DesignPhysics (computed at once), its CaliperManager (off,
/// its positions loaded for the view), and a CaliperMouseRouter between them.
class CaliperTestFigure
{
public:
    CaliperTestFigure(std::string_view source, std::string_view name,
                      FigureView view = FigureView::SIDE, double rotation = 0.0);
    ~CaliperTestFigure();
    CaliperTestFigure(const CaliperTestFigure&)            = delete;
    CaliperTestFigure& operator=(const CaliperTestFigure&) = delete;
    CaliperTestFigure(CaliperTestFigure&&)                 = delete;
    CaliperTestFigure& operator=(CaliperTestFigure&&)      = delete;

    /// Whether the design was loaded (the test failed otherwise).
    [[nodiscard]] bool isReady() const noexcept { return m_calipers != nullptr; }

    [[nodiscard]] const QtRocket::Test::PinnedDesign& design() const noexcept { return m_design; }
    [[nodiscard]] Rocket&                             rocket() const { return m_design.rocket(); }
    [[nodiscard]] RocketFigure&                       figure() const { return *m_figure; }
    [[nodiscard]] DesignPhysics&                      physics() const { return *m_physics; }
    [[nodiscard]] CaliperManager&                     calipers() const { return *m_calipers; }

    /// "<component name>/<description>" of @p target, or "none"; "?/<description>" when its
    /// component is no longer in the rocket.
    [[nodiscard]] std::string targetName(const std::optional<CaliperSnapTarget>& target) const;

private:
    InMemoryPreferences                 m_preferences;
    QtRocket::Test::PinnedDesign        m_design;
    std::unique_ptr<RocketFigure>       m_figure;
    std::unique_ptr<DesignPhysics>      m_physics;
    std::unique_ptr<CaliperManager>     m_calipers;
    std::unique_ptr<CaliperMouseRouter> m_router;
};

}  // namespace QtRocket::Gui::Test
