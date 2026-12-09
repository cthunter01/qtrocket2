#pragma once

#include <QObject>
#include <QRect>
#include <QString>
#include <QWidget>

class QEvent;
class QFontMetrics;
class QPainter;
class QPaintEvent;

namespace QtRocket::Gui
{

class RocketInfo;
class View3D;

/// The overlay over a design window's 3D view (OpenRocket's HUDPanel, which GLScenePanel's
/// HudOverlay rasterises into a texture and draws over the frame; Milestone 6 run 4, O-M6-9): one
/// child widget of the view (View3D), beside its surface and above it, as large as the view, that
/// paints the design view's numbers and the pan mode's hint over the 3D frame with QPainter (never
/// on the OpenGL surface itself).
///
/// What it paints (paintContents(), HUDPanel.paintComponent()), nothing while the view has no
/// scene (Java's check of its scene3DOrchestrator):
/// - the design view's overlay, RocketInfo, as over the 3D view (set3DView(true) for the paint,
///   ScopedRocketInfoView): its texts in the 3D text colour (View settings' "3D View Text Color":
///   RocketInfo::customTextColor3D(), which RocketPanel::updateTextColors() gives, else the
///   theme's), in the overlay's whole rectangle (rocketInfo.paint(g2, 1.0, getBounds()));
/// - while the pan mode is on (setPanModeEnabled()), its hint "Click and drag to pan rocket"
///   (RocketFigure3d.HUD.panModeHint) in white in a black box of alpha 170 with rounded corners
///   (arcs of 10 pixels), at the top centre (panModeHintBox(), HUDPanel.paintPanModeHint()), in
///   the painter's font (the overlay's).
///
/// OpenRocket bug 118: Java's 3D overlay is a RocketInfo of its own (RocketFigure3d.java:131-133),
/// which reads only the stored simulations (HUDPanel.java:134-150): "Calculating..." with no
/// numbers for good where the 2D overlay shows the design view's estimate; this overlay paints the
/// design view's own RocketInfo (DesignPhysics' info(), the one the 2D figure paints), so the 3D
/// view shows the numbers, the warnings and the flight block of the 2D view, in the 3D text colour
/// (so neither can a save made in 3D leave it in the 2D colours: one overlay, one colour rule).
///
/// The overlay takes no mouse event (Qt::WA_TransparentForMouseEvents: the view's surface below
/// gets every click, drag and wheel, its interaction's) and no focus. It follows the view:
/// - its size (an event filter on the view's resizes);
/// - its surface (View3D::surfaceChanged()): shown while the view is live (View3D::isLive(): a
///   surface was made and has not failed), hidden otherwise, while the failure panel shows (Java's
///   HUD is drawn by the canvas that failed); and raised above a new surface, which Qt stacks above
///   the overlay when the view's stack shows it (the first one, or the one after a failure).
///
/// It is repainted (invalidate(): HUDPanel's needsRepaint and markHudForUpdate()) when what it
/// shows changed: the design view's numbers (DesignPhysics::updated(), BackgroundSimulation::
/// overlayChanged()), "Show warnings" (HUDPanel.setShowWarnings()), the text colours, the pan mode
/// (setPanModeEnabled()) and the palette (Qt's own repaint); RocketPanel tells it.
///
/// Not ported (O-M6-18): HudOverlay's texture path and its rate limit (the widget is painted by Qt
/// when it changed), HUDPanel's own listeners on the rocket and the document (the design view's
/// numbers are DesignPhysics', which follows the rocket).
class View3DOverlay final : public QWidget
{
    Q_OBJECT

public:
    /// The hint box's horizontal and vertical padding around its text (paddingX, paddingY).
    static constexpr int kHintPaddingX = 10;
    static constexpr int kHintPaddingY = 6;
    /// The hint box's distance from the top (boxY).
    static constexpr int kHintTop = 12;
    /// The diameter of the hint box's rounded corners (fillRoundRect()'s arcWidth and arcHeight).
    static constexpr int kHintArc = 10;
    /// The alpha of the hint box's black (new Color(0, 0, 0, 170)).
    static constexpr int kHintAlpha = 170;

    /// The overlay of @p view (its parent, which must not be null) painting @p info, which must
    /// outlive it; shown while @p view is live.
    View3DOverlay(RocketInfo& info, View3D* view);
    ~View3DOverlay() override;
    View3DOverlay(const View3DOverlay&)            = delete;
    View3DOverlay& operator=(const View3DOverlay&) = delete;
    View3DOverlay(View3DOverlay&&)                 = delete;
    View3DOverlay& operator=(View3DOverlay&&)      = delete;

    /// The pan mode's hint ("Click and drag to pan rocket", RocketFigure3d.HUD.panModeHint).
    [[nodiscard]] static QString panModeHintText();
    /// Where the pan mode's hint box goes in an overlay @p width pixels wide whose painter's font
    /// has @p metrics (HUDPanel.paintPanModeHint()): the hint's advance width (stringWidth()) plus
    /// kHintPaddingX on each side wide, its line spacing (getHeight(): the leading, the ascent and
    /// the descent) plus kHintPaddingY above and below high, centred ((width - box width) / 2, in
    /// integers) at kHintTop from the top.
    [[nodiscard]] static QRect panModeHintBox(const QFontMetrics& metrics, int width);

    /// The overlay painted (the design view's, DesignPhysics::info()).
    [[nodiscard]] RocketInfo& info() const noexcept { return *m_info; }
    /// The view it is over.
    [[nodiscard]] View3D& view() const noexcept { return *m_view; }

    /// setPanModeEnabled(enabled) (RocketFigure3d.setPanModeEnabled()'s
    /// hudPanel.setPanModeEnabled()): whether the pan mode's hint shows; a change repaints.
    void setPanModeEnabled(bool enabled);
    /// Whether the pan mode's hint shows (off at first).
    [[nodiscard]] bool isPanModeEnabled() const noexcept { return m_panMode; }

    /// What the overlay shows changed (markHudForUpdate()): needsRepaint() and a repaint.
    void invalidate();
    /// Whether a repaint is due (needsRepaint()): true from the overlay's construction and from
    /// each invalidate() or new pan mode until it is next painted with the view's scene.
    [[nodiscard]] bool needsRepaint() const noexcept { return m_needsRepaint; }

    /// Whether the overlay paints anything: the view is live and has its scene (Java's
    /// scene3DOrchestrator).
    [[nodiscard]] bool showsScene() const noexcept;

    /// Paints the overlay's contents (the class comment) with @p painter in @p area (the overlay's
    /// rectangle, or the image of a capture), the painter's font as the UI font; nothing while
    /// showsScene() is false. The 3D capture composites the overlay with it (Milestone 6 run 4,
    /// part V3).
    void paintContents(QPainter& painter, const QRect& area);

    /// The view's resizes: the overlay takes its size.
    bool eventFilter(QObject* watched, QEvent* event) override;

protected:
    /// paintContents() in the overlay's rectangle; then no repaint is due.
    void paintEvent(QPaintEvent* event) override;

private:
    /// Shown while the view is live, above its surface, at its size.
    void followSurface();
    /// The pan mode's hint in @p area, when the pan mode is on.
    void paintPanModeHint(QPainter& painter, const QRect& area) const;

    RocketInfo* m_info;
    View3D*     m_view;
    bool        m_panMode{false};
    bool        m_needsRepaint{true};
};

}  // namespace QtRocket::Gui
