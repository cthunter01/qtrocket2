#pragma once

#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <QColor>
#include <QObject>
#include <QSize>
#include <QString>
#include <QWidget>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/Vector4f.h"
#include "QtRocket/gui/figure3d/SceneInteraction.h"
#include "QtRocket/gui/figure3d/SceneSynchronizer.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Signal.h"
#include "QtRocket/util/Uuid.h"

class QEvent;
class QStackedLayout;

namespace QtRocket
{
class OpenRocketDocument;
class Preferences;
class RenderingConfiguration;
class Scene3DOrchestrator;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class View3DFailurePanel;
class View3DSurface;

/// A design window's 3D view (OpenRocket's RocketFigure3d with the GL-free half of its
/// GLScenePanel; Milestone 6 run 3, plan 13.2): the host of the 3D scene of the window's document,
/// which shows it on a surface the services' 3D backend makes (util/View3DSurface: an OpenGL
/// widget in the application, a headless one in the tests) or, when OpenGL cannot show it, a
/// failure panel (View3DFailurePanel). It holds no OpenGL of its own: the surface draws what the
/// host gives it at each paint (View3DSurfaceHost::frame()).
///
/// It owns the CPU half of the view, the core's Scene3DOrchestrator (the viewport, the camera,
/// the view's RenderingConfiguration, the lights, the rocket's drag rotation, the camera
/// controller, the input and the scene's objects, over the document's rocket and the
/// application's preferences), and around it the view's selection (SceneSelection, by component
/// ids), the design's caret positions, the view's render mode and the custom background and text
/// colours. RocketPanel makes it (RocketPanel::makeView3D()), puts it into the design view's
/// figure holder and switches to it (go3D: startRendering(); go2D: stopRendering()).
///
/// The life of the view:
/// - Made: nothing of 3D yet (no surface, no orchestrator, no OpenGL), as Java's RocketFigure3d
///   makes its canvas at the first switch to 3D only (RocketFigure3d.java:459-491). What the API
///   is given before (the mode, the highlight, the carets, the zoom, the colours) is kept and
///   applied when the scene is made (Java's initialization hook, :184-196).
/// - startRendering() (go3D): at the first call the backend's availability() (unavailable: the
///   failure panel with its reason, U-M6-7, for the rest of the window's life), then its surface
///   (View3DBackend::makeSurface(); none: the failure panel too), then the scene
///   (GLScenePanel.createScene(), :894-918): the orchestrator made with the surface widget's sizes
///   (the window size, at least 1 pixel a side, and the framebuffer, that size times the widget's
///   devicePixelRatio()), its scene synchronizer (SceneSynchronizer, part H2), the scene's objects
///   from the rocket (SceneSynchronizer::rebuildRocketScene(false): RocketMeshBuilder::
///   buildSnapshot(), then prepareSnapshot() with the surface's texture lookup, then
///   Scene3DOrchestrator::replaceRocketObjects()), the highlight, focusOnRocket(), then what the
///   API was given (the mode, the carets' visibility, a zoom scale); then frames (the surface's
///   requestFrame() after each change). Later calls only start the frames again: the scene, the
///   camera, the rocket's rotation and the selection are kept, and the scene is made again first
///   when the design changed while the view did not render (SceneSynchronizer::
///   runPendingRebuild()).
/// - stopRendering() (go2D): no more frames; everything is kept (the surface, the scene, the
///   camera, the rotation, the selection), as Java's stopRendering() only unregisters the canvas.
/// - isLive(): a surface was made and has not failed: what View settings and the Graphics page
///   call "a live 3D view", which stays live in 2D after a return from 3D (Java's canvas stays).
///
/// When OpenGL cannot show the view (plan 13.3 "The failure panel", the critic's C10):
/// - the backend's availability() says unavailable at the first startRendering(), or it makes no
///   surface: the failure panel, with the reason (no surface: an internal reason), for the
///   window's life; startRendering() changes nothing more (Java's glUnavailable);
/// - a surface fails (View3DSurfaceHost::surfaceFailed(), from a zero-time QTimer of the surface:
///   in its initialization or while rendering): the view stops, gives the surface up
///   (deleteLater()) and shows the failure panel with the reason; the next startRendering() makes
///   a new surface once (the scene, the camera, the rotation and the selection are kept, and the
///   scene's objects are made again with the new surface's texture lookup); a second failure keeps
///   the panel for the window. Deviation: Java makes an initialization failure permanent
///   (showGLInitFailureUI() sets glUnavailable) and replaces only a canvas that failed while
///   rendering (startRendering()'s rebuildCanvas(), RocketFigure3dFailureTest), without a panel
///   for it, and as often as it fails; QtRocket shows the panel for both and tries once more for
///   both, then gives up;
/// - the scene cannot be made at the first startRendering() (a BugError of the scene's generators
///   or of the surface's texture lookup: Java's createScene() failing inside initializeGL(),
///   glInitFailed): nothing of the scene is kept (no orchestrator, no synchronizer, an empty
///   selection), the surface is given up and the failure panel shows for the window with the
///   error's text (showGLInitFailureUI()); startRendering() throws the error on to its report.
///
/// The sizes (GLScenePanel.handlePendingResize()): the scene is resized only when the surface's
/// window or framebuffer size differs from its viewport's (a resize fits a fitting camera again,
/// which would drop a pan: Scene3DOrchestrator::resize()); so after a failure the next surface
/// keeps the camera as it was (Java's rebuildCanvas() restores it) unless its sizes differ.
///
/// The view's API (RocketPanel and the 3D settings' dialogs call it), each with its Java
/// original: setRenderMode() (setType()), setHighlightedComponents() (setSelection()),
/// setCaretPositions() and setDrawCarets(), setDragRotationSensitivity(), setPanModeEnabled(),
/// zoomScale(), setZoomScale(), isZoomFitting(), zoomToFit() and zoomChanged() (the zoom model's;
/// addChangeListener()), setCustomBackgroundColor() and setCustomTextColor(),
/// renderingConfiguration() (getSceneController().getRenderingConfiguration(): the live
/// configuration View settings edits), updateFigure(), refreshFromPreferences().
///
/// What it follows on its own:
/// - the design (its scene synchronizer, SceneSynchronizer: OpenRocket's RocketSceneSynchronizer,
///   made with the scene): an appearance change of the rocket updates the scene's objects in
///   place at once, any other change makes them again at the next turn of the event loop (the
///   changes of one turn merged into one rebuild), fitting the camera again when the rocket's
///   bounds changed and the camera fits; while the view does not render (in 2D, after a failure)
///   the rebuild waits until it renders again;
/// - the application's preferences (Preferences::changed(), GLScenePanel's graphics preferences
///   listener, GLScenePanel.java:1464-1515): MSAA and "Disable shadows and post-processing during
///   3D interaction" follow live (the configuration's quality, notified when one changed), and
///   every change draws a frame, also one that changes neither of them ("3D Figure" reads the
///   class default colours from the preferences at each bind: OpenRocket bug 117);
/// - its configuration's visual effects (a listener of RenderingConfiguration::changed(), made
///   with the scene; Milestone 6 run 4, O2): "Show light visualizers" shows or hides the light's
///   visualizer (LightModel::setVisualizersVisible(), whose parts the orchestrator makes and
///   removes) and "Show origin axes" makes the origin axes again (SceneSynchronizer::
///   rebuildOriginAxes()) when the scene's are not the setting's, as Java's View settings does
///   itself (DisplaySettingsDialog.applyVisualEffectsChange()); "Show rotation pivot" is read by
///   every frame (the renderer's CameraPointOfInterestPass);
/// - the theme (a palette change, GLScenePanel's theme listener, :1422-1462): the background
///   again, the custom colour when there is one and the theme's otherwise (ThemeColors'
///   BACKGROUND of the view's palette), in linear light. OpenRocket bug 121: Java's theme listener
///   applies the theme's background whatever the design's 3D background colour is, which the view
///   then shows only after a return from 2D or a change in View settings.
///
/// The background: the custom colour (setCustomBackgroundColor(): View settings' "3D View
/// Background", the design's, else the application's default), else the theme's; in the frame
/// in linear light (ColorSpace::srgbToLinear() of its red, green, blue and alpha / 255f,
/// RocketFigure3d.applyBackgroundColor()), drawn behind the scene (FramePlan::Frame::background).
///
/// The surface's events: the view filters them (eventFilter(), installed on the surface's widget
/// when it is made) and hands them to its interaction (SceneInteraction, part H3: GLScenePanel's
/// mouse, wheel and keys: the drags turn the rocket, orbit or pan the camera or turn the light,
/// the wheel moves closer, F fits the camera again, a click picks and is handed on as
/// sceneClicked(); the interaction mode goes into the frames), gives the widget Qt::StrongFocus and
/// sets its cursor (the pan mode's move cursor, GLScenePanel.setPanModeEnabled()).
///
/// The document and the services' objects must outlive the view; it belongs to the GUI thread.
///
/// Not ported (O-M6-18): the render thread and its scheduler (SharedCanvasRenderScheduler: a frame
/// is the surface's paint on the GUI thread), the GL task queue (the API changes the scene at
/// once), the startup watchdog and the frame recovery timers, robust-context recovery, the canvas
/// debug counters and state, captureImage() (View3DSurface::captureFrame() and figure/View3DImage
/// instead), the HUD (figure/View3DOverlay instead, which paints the design view's RocketInfo),
/// setShowWarnings(), the component selection listeners (RocketPanel's click rules take
/// sceneClicked() instead).
class View3D final : public QWidget,
                     private View3DSurfaceHost,
                     private SceneSynchronizer::Host,
                     private SceneInteraction::Host
{
    Q_OBJECT

public:
    /// How many surfaces a view tries: the first, and one more after a failure (the class
    /// comment).
    static constexpr int kSurfaceAttempts = 2;
    /// The zoom scale's change below which no zoomChanged() is emitted (updateZoomState()'s
    /// 0.001).
    static constexpr double kZoomChangeTolerance = 0.001;

    /// The 3D view of @p document (its rocket, its decal images) with the window's @p services
    /// (the preferences, the 3D backend; copied: they refer to objects that outlive the view).
    View3D(OpenRocketDocument& document, const GuiServices& services, QWidget* parent);
    ~View3D() override;
    View3D(const View3D&)            = delete;
    View3D& operator=(const View3D&) = delete;
    View3D(View3D&&)                 = delete;
    View3D& operator=(View3D&&)      = delete;

    // ------------------------------------------------------------------------- the life

    /// startRendering(): go3D (the class comment).
    /// @throws BugError when the scene's objects cannot be made (a generator's or the texture
    ///         lookup's programming error): the view then keeps nothing of the scene and shows the
    ///         failure panel for the window (the class comment).
    void startRendering();
    /// stopRendering(): go2D; nothing is given up, but a gesture under way and the interaction
    /// mode end (SceneInteraction::cancel()).
    void stopRendering() noexcept;
    /// Whether the view renders: between startRendering() and stopRendering(), and neither failed
    /// nor unavailable.
    [[nodiscard]] bool isRendering() const noexcept { return m_rendering; }
    /// Whether the view is live: a surface was made and has not failed (the class comment).
    [[nodiscard]] bool isLive() const noexcept { return m_surface != nullptr; }
    /// Whether OpenGL cannot show the view for the rest of the window's life (Java's
    /// glUnavailable): the backend said unavailable, made no surface, or two surfaces failed.
    [[nodiscard]] bool isUnavailable() const noexcept { return m_unavailable; }

    /// The surface (null before the first startRendering(), after a failure until the next one,
    /// and when unavailable).
    [[nodiscard]] View3DSurface* surface() const noexcept { return m_surface; }
    /// How many surfaces the view has made (at most kSurfaceAttempts).
    [[nodiscard]] int surfacesMade() const noexcept { return m_surfacesMade; }
    /// The failure panel (null until the view first fails), shown while the view is not live
    /// after a failure.
    [[nodiscard]] View3DFailurePanel* failurePanel() const noexcept { return m_failurePanel; }
    /// The CPU half of the view (Java's getSceneController()): null until the first
    /// startRendering() that made a surface; kept for the view's life from then on.
    [[nodiscard]] Scene3DOrchestrator* orchestrator() const noexcept
    {
        return m_orchestrator.get();
    }
    /// The scene's synchronizer (Java's Scene3DOrchestrator's rocketSynchronizer): null until the
    /// scene is made, with the orchestrator; kept for the view's life from then on.
    [[nodiscard]] SceneSynchronizer* sceneSynchronizer() const noexcept
    {
        return m_synchronizer.get();
    }
    /// The view's interaction (SceneInteraction: the surface's mouse, wheel and keys), made with
    /// the view and kept for its life.
    [[nodiscard]] SceneInteraction&       sceneInteraction() noexcept { return *m_interaction; }
    [[nodiscard]] const SceneInteraction& sceneInteraction() const noexcept
    {
        return *m_interaction;
    }

    // ------------------------------------------------------------------------- the API

    /// setType(TYPE_FIGURE, TYPE_UNFINISHED, TYPE_FINISHED): the display mode of the view's
    /// configuration ("3D Figure" XRAY, "3D Unfinished" UNFINISHED, "3D Finished" FINISHED;
    /// applyViewType(), RocketFigure3d.java:583-610), kept until the scene is made; then a frame.
    /// Nothing else changes (the camera, the rotation and the selection stay).
    void setRenderMode(RenderMode mode);
    /// The mode set (FINISHED at first: Java's currentType TYPE_FINISHED).
    [[nodiscard]] RenderMode renderMode() const noexcept { return m_renderMode; }

    /// setSelection(components) (RocketFigure3d.java:771-805): the components of @p componentIds
    /// (the tree's selection with the components below a selected assembly, the design panel's
    /// highlight) selected in the scene (SceneSelection::setComponents()): their objects are
    /// outlined. Kept, and applied when the scene is made; then a frame.
    void setHighlightedComponents(std::span<const Uuid> componentIds);
    /// The components set by setHighlightedComponents().
    [[nodiscard]] const std::vector<Uuid>& highlightedComponents() const noexcept
    {
        return m_highlighted;
    }
    /// The scene's selection (the outline's objects).
    [[nodiscard]] const SceneSelection& selection() const noexcept { return m_selection; }

    /// setCaretPositions(cg, cp) with the rocket's @p length (RocketPanel.updateExtras(): the
    /// design view's CG, CP and length, CaretsPassState::setPositionsOfDesign()'s arguments): kept
    /// and given to every frame (View3DFrame::carets; the renderer's carets take them on every new
    /// state as well); then a frame. The overlay's numbers are the design view's (figure/
    /// View3DOverlay).
    void setCaretPositions(const Coordinate& cg, const Coordinate& cp, double length);
    /// The caret positions set (NaN before any).
    [[nodiscard]] const View3DFrame::Carets& caretPositions() const noexcept { return m_carets; }
    /// setDrawCarets(draw) ("Show CG/CP"): the configuration's carets visible or not
    /// (applyCaretVisibility(): VisualEffectsSettings::setCaretsVisible(), notifyListeners()),
    /// kept until the scene is made; then a frame.
    void setDrawCarets(bool draw);
    /// Whether the carets show (true at first).
    [[nodiscard]] bool caretsDrawn() const noexcept { return m_drawCarets; }

    /// setDragRotationSensitivity(sensitivity) (the Graphics page's live "3D drag sensitivity"):
    /// the configuration's, VisualEffectsSettings::setDragRotationSensitivity() (Java's rule:
    /// max(0.05, @p sensitivity), no upper bound), notified; then a frame. Nothing before the scene
    /// is made, as in Java (the scene then reads the preference).
    void setDragRotationSensitivity(float sensitivity);

    /// setPanModeEnabled(enabled) (RocketPanel's pan button): a left drag pans (part H3), the
    /// surface's cursor is the move cursor (Qt::SizeAllCursor, Java's MOVE_CURSOR) while it is on;
    /// then a frame. The overlay shows the pan mode's hint (figure/View3DOverlay).
    void setPanModeEnabled(bool enabled);
    /// Whether the pan mode is on (off at first).
    [[nodiscard]] bool isPanModeEnabled() const noexcept { return m_panMode; }

    /// getZoomScale(): the camera's zoom as the zoom selector shows it, the fitted distance over
    /// the distance (CameraController::getZoomScale()), as the view last saw it (1 at first).
    [[nodiscard]] double zoomScale() const noexcept { return m_zoomScale; }
    /// isZoomFitting(): whether the camera follows the fit (true at first).
    [[nodiscard]] bool isZoomFitting() const noexcept { return m_zoomFitting; }
    /// setZoomScale(scale): nothing for a scale that is not finite and above 0; else kept (the
    /// scene, once made, applies it after its fit) and given to the camera controller
    /// (CameraController::setZoomScale()); then zoomChanged() if the zoom changed, and a frame.
    void setZoomScale(double scale);
    /// zoomToFit(): zoom to fit (Scene3DOrchestrator::resetViewAndFocusOnRocket(): the rotation
    /// reset, the side view, the fit); then zoomChanged() if the zoom changed, and a frame. Before
    /// the scene is made, a kept zoom scale of 1.
    void zoomToFit();

    /// setCustomBackgroundColor(color): the 3D background (the class comment); an invalid colour
    /// for none (the theme's). Then a frame.
    void setCustomBackgroundColor(const QColor& color);
    /// The custom background colour, invalid for none.
    [[nodiscard]] const QColor& customBackgroundColor() const noexcept
    {
        return m_customBackground;
    }
    /// The background colour shown (sRGB): the custom one, else the theme's.
    [[nodiscard]] QColor backgroundColor() const;
    /// The background as the frame draws it (linear light, alpha as it is).
    [[nodiscard]] const Vector4f& linearBackground() const noexcept { return m_linearBackground; }
    /// setCustomTextColor(color): the custom 3D text colour (Java's HUD RocketInfo.
    /// setCustomTextColors(null, color)), kept for Java's API: figure/View3DOverlay paints the
    /// design view's RocketInfo, whose 3D text colour RocketPanel::updateTextColors() sets, and
    /// reads none of the view's. An invalid colour for none (the theme's). Then updateFigure().
    void setCustomTextColor(const QColor& color);
    /// The custom text colour, invalid for none.
    [[nodiscard]] const QColor& customTextColor() const noexcept { return m_customText; }

    /// The view's live settings (the orchestrator's RenderingConfiguration), which View settings
    /// edits while the view is live; null until the scene is made. A change is followed by
    /// notifyListeners() and updateFigure(), as Java's DisplaySettingsDialog does.
    [[nodiscard]] RenderingConfiguration*       renderingConfiguration() noexcept;
    [[nodiscard]] const RenderingConfiguration* renderingConfiguration() const noexcept;

    /// updateFigure(): after a change of the configuration (View settings) or of what the overlay
    /// shows: the scene follows the configuration (a new quality makes the scene's objects again:
    /// Java's rebuildRocketScene(false) of DisplaySettingsDialog.applyRenderingChange(), through
    /// the scene synchronizer: at once while the view renders, SceneSynchronizer::
    /// rebuildRocketScene(false), the selection kept, no refit; else when it renders again), then
    /// a frame.
    void updateFigure();

    /// Reads MSAA, "Disable shadows and post-processing during 3D interaction" and the drag
    /// sensitivity of the application's preferences into the view's configuration again, notified
    /// when one changed, then a frame: what the Graphics page calls after Preferences' Cancel or
    /// "Reset all", whose restored values fire no change (OpenRocket bug 123: Java's open views
    /// keep the discarded live values). Nothing before the scene is made (the scene reads them).
    void refreshFromPreferences();

    /// The surface's events (installed on the surface's widget): those its interaction takes
    /// (SceneInteraction::handleEvent(): the mouse, the wheel, F, the context menu) go no further,
    /// the others go on. A failure of the interaction (a BugError) is reported (Guard) and the
    /// event goes on.
    bool eventFilter(QObject* watched, QEvent* event) override;

Q_SIGNALS:
    /// The zoom scale or whether the camera fits changed (Java's change listeners, fired by
    /// updateZoomState(): a scale more than kZoomChangeTolerance away from the one last seen, or
    /// the fitting flag), after a call of the API, a resize or the user's input.
    void zoomChanged();

    /// A click on the view (SceneInteraction: a press and a release of the left or the right
    /// button without a drag, the second click of a double click with the count 2) with what it
    /// picked (View3DClick), for the design view's click rules (RocketPanel::sceneClicked(),
    /// which changes the tree's selection; the view's highlight then follows the tree,
    /// setHighlightedComponents()). Emitted from inside the surface's release event; the view
    /// changes no selection of its own.
    void sceneClicked(const QtRocket::Gui::View3DClick& click);

    // Milestone 6 run 4, group V: the design view's overlay (figure/View3DOverlay, a child of the
    // view beside its surface) follows the view's surface.
    /// The view's surface changed (surface() tells which): one was made (startRendering(): the
    /// first, or the one after a failure), emitted once the view's stack shows it, which Qt stacks
    /// above the view's other children then; or one was given up (its failure, a scene that could
    /// not be made), emitted once it is out of the stack, before the failure panel shows. The
    /// design view raises its overlay above a new surface and shows it only while the view is
    /// live (isLive()).
    void surfaceChanged();

protected:
    /// A palette change: the theme's background again (OpenRocket bug 121's rule, the class
    /// comment).
    void changeEvent(QEvent* event) override;

private:
    // View3DSurfaceHost
    [[nodiscard]] std::optional<View3DFrame> frame(const View3DSurface& surface) override;
    [[nodiscard]] const OpenRocketDocument&  document() const noexcept override;
    void surfaceResized(const View3DSurface& surface, QSize windowSize,
                        QSize framebufferSize) override;
    void surfaceFailed(const View3DSurface& surface, const QString& reason) override;

    // SceneSynchronizer::Host
    [[nodiscard]] bool                                       rendersScene() const noexcept override;
    [[nodiscard]] const Material3DFactory::TextureLoadCheck* sceneTextureLoadCheck()
        const noexcept override;
    void sceneChanged(bool rebuilt) override;

    // SceneInteraction::Host
    [[nodiscard]] Scene3DOrchestrator* interactionScene() noexcept override;
    [[nodiscard]] bool                 interactionPanMode() const noexcept override;
    void                               interactionMoved() override;
    void                               interactionModeChanged() override;
    void                               interactionClicked(const View3DClick& click) override;

    /// Makes a surface (the backend's makeSurface()); false, with the failure panel for the
    /// window, when it makes none.
    bool makeSurface();
    /// The surface given up after its failure: out of the layout, deleted later.
    void discardSurface();
    /// The orchestrator and the scene (GLScenePanel.createScene() and the initialization hook),
    /// kept only once whole: a throw leaves the view without them.
    void createScene();
    /// After createScene() failed: no selection, the surface given up, the failure panel with
    /// @p reason for the window.
    void abandonScene(const QString& reason);
    /// The scene's rocket objects made again from the rocket with the surface's texture lookup
    /// (the synchronizer's rebuildRocketScene(false), with a rebuild that waited): the selection
    /// restored, no refit but the waiting rebuild's.
    void rebuildScene();
    /// The scene follows the configuration (updateFigure()): a new quality rebuilds the objects,
    /// at once while the view renders, else when it renders again.
    void followConfiguration();
    /// The configuration's listener (made with the scene): the lights' visualizers shown as
    /// "Show light visualizers" says (LightModel::setVisualizersVisible(): the scene makes or
    /// removes their parts) and the origin axes made again when the scene's are not those of "Show
    /// origin axes" (SceneSynchronizer::rebuildOriginAxes()); a frame when one changed.
    void followVisualEffects();
    /// The failure panel with @p reason, in the surface's place; @p permanent: for the window.
    void showFailure(const QString& reason, bool permanent);
    /// The background again from the custom colour or the theme, and a frame.
    void applyBackground();
    /// The surface's cursor for the pan mode.
    void applyCursor();
    /// MSAA and the interaction flag of the preferences into the configuration (notified when one
    /// changed); with @p dragSensitivity, the drag sensitivity too.
    void applyGraphicsPreferences(bool dragSensitivity);
    /// updateZoomState(): the controller's zoom scale and fitting flag; zoomChanged() when they
    /// changed (above the tolerance).
    void updateZoomState();
    /// A frame of the surface, while the view renders.
    void requestFrame();

    OpenRocketDocument* m_document;
    GuiServices         m_services;
    QStackedLayout*     m_stack;
    /// The surface (null: none made, given up, or unavailable).
    View3DSurface*                       m_surface{nullptr};
    View3DFailurePanel*                  m_failurePanel{nullptr};
    int                                  m_surfacesMade{0};
    bool                                 m_availabilityAsked{false};
    bool                                 m_unavailable{false};
    bool                                 m_rendering{false};
    std::unique_ptr<Scene3DOrchestrator> m_orchestrator;
    SceneSelection                       m_selection;
    std::vector<Uuid>                    m_highlighted;
    View3DFrame::Carets                  m_carets;
    RenderMode                           m_renderMode{RenderMode::FINISHED};
    bool                                 m_drawCarets{true};
    bool                                 m_panMode{false};
    std::optional<double>                m_pendingZoomScale;
    double                               m_zoomScale{1.0};
    bool                                 m_zoomFitting{true};
    QColor                               m_customBackground;
    QColor                               m_customText;
    Vector4f                             m_linearBackground;
    Signal<>::ScopedConnection           m_preferencesConnection;
    /// The surface's input (made with the view); the frames take its interaction mode
    /// (FramePlan::Frame::interactionMode).
    std::unique_ptr<SceneInteraction> m_interaction;
    /// Made with the scene; destroyed first (it works on the orchestrator and the selection, and
    /// its waiting rebuild goes with it).
    std::unique_ptr<SceneSynchronizer> m_synchronizer;
    /// The configuration's listener (followVisualEffects()), connected once the scene is made.
    Signal<const RenderingConfiguration&>::ScopedConnection m_configurationConnection;
};

}  // namespace QtRocket::Gui
