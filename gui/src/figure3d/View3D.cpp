#include "QtRocket/gui/figure3d/View3D.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <QColor>
#include <QCursor>
#include <QEvent>
#include <QObject>
#include <QSize>
#include <QStackedLayout>
#include <QString>
#include <QWidget>
#include <Qt>

#include "QtRocket/document/OpenRocketDocument.h"
#include "QtRocket/figure3d/CameraController.h"
#include "QtRocket/figure3d/DisplaySettings.h"
#include "QtRocket/figure3d/FramePlan.h"
#include "QtRocket/figure3d/GraphicsQualitySettings.h"
#include "QtRocket/figure3d/LightModel.h"
#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/figure3d/RenderMode.h"
#include "QtRocket/figure3d/RenderingConfiguration.h"
#include "QtRocket/figure3d/Scene3DOrchestrator.h"
#include "QtRocket/figure3d/SceneObject.h"
#include "QtRocket/figure3d/SceneSelection.h"
#include "QtRocket/figure3d/View3DPreferences.h"
#include "QtRocket/figure3d/ViewportDimensions.h"
#include "QtRocket/figure3d/VisualEffectsSettings.h"
#include "QtRocket/gui/figure3d/SceneInteraction.h"
#include "QtRocket/gui/figure3d/SceneSynchronizer.h"
#include "QtRocket/gui/figure3d/View3DClick.h"
#include "QtRocket/gui/figure3d/View3DFailurePanel.h"
#include "QtRocket/gui/util/ColorConversion.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/GuiServices.h"
#include "QtRocket/gui/util/MakeChild.h"
#include "QtRocket/gui/util/ThemeColors.h"
#include "QtRocket/gui/util/View3DAvailability.h"
#include "QtRocket/gui/util/View3DBackend.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/preferences/Preferences.h"
#include "QtRocket/rocket/Rocket.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Coordinate.h"
#include "QtRocket/util/Uuid.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the view's reports (Guard).
[[nodiscard]] QString context()
{
    return QStringLiteral("3D design view");
}

/// The reason of a backend that made no surface (an internal one: the application's backend
/// makes one wherever availability() says available).
[[nodiscard]] QString noSurfaceReason()
{
    return QStringLiteral("the 3D backend made no surface to show the 3D view");
}

/// The window size of @p widget, at least 1 pixel a side (Java's Math.max(1, getWidth())).
[[nodiscard]] QSize windowSizeOf(const QWidget& widget)
{
    return {std::max(1, widget.width()), std::max(1, widget.height())};
}

/// The framebuffer size of @p widget, its size times its devicePixelRatio() (rounded, as Qt
/// sizes a QOpenGLWidget's framebuffer), at least 1 pixel a side (getCurrentFramebufferSize()).
[[nodiscard]] QSize framebufferSizeOf(const QWidget& widget)
{
    const QSize device = widget.size() * widget.devicePixelRatio();
    return {std::max(1, device.width()), std::max(1, device.height())};
}

/// GLScenePanel.handlePendingResize(): @p scene resized to the window size @p window and the
/// framebuffer size @p framebuffer (each at least 1 pixel a side), unless its viewport has these
/// four sizes already: a resize fits a fitting camera again (Scene3DOrchestrator::resize()), which
/// would drop the user's pan (a pan keeps the camera fitting). Whether it resized.
[[nodiscard]] bool resizeIfChanged(Scene3DOrchestrator& scene, QSize window, QSize framebuffer)
{
    const int                 windowWidth       = std::max(1, window.width());
    const int                 windowHeight      = std::max(1, window.height());
    const int                 framebufferWidth  = std::max(1, framebuffer.width());
    const int                 framebufferHeight = std::max(1, framebuffer.height());
    const ViewportDimensions& viewport          = scene.getViewport();
    if (viewport.getWindowWidth() == windowWidth && viewport.getWindowHeight() == windowHeight &&
        viewport.getFramebufferWidth() == framebufferWidth &&
        viewport.getFramebufferHeight() == framebufferHeight)
    {
        return false;
    }
    scene.resize(windowWidth, windowHeight, framebufferWidth, framebufferHeight);
    return true;
}

/// The failure panel's reason when the scene could not be made (@p error: a programming error of
/// the scene's generators or of the surface's texture lookup).
[[nodiscard]] QString sceneFailureReason(const std::exception& error)
{
    return QStringLiteral("the 3D scene could not be made: %1")
        .arg(QString::fromUtf8(error.what()));
}

}  // namespace

View3D::View3D(OpenRocketDocument& document, const GuiServices& services, QWidget* parent)
  : QWidget(parent),
    m_document(&document),
    m_services(services),
    m_stack(makeChild<QStackedLayout>(this)),
    m_linearBackground(ColorConversion::linearColor(backgroundColor())),
    m_interaction(std::make_unique<SceneInteraction>(static_cast<SceneInteraction::Host&>(*this)))
{
    m_stack->setContentsMargins(0, 0, 0, 0);
    // GLScenePanel's graphics preferences listener (installGraphicsPreferencesListener()).
    m_preferencesConnection = m_services.preferences().changed().connect(guarded(
        [this] {
            applyGraphicsPreferences(false);
            requestFrame();
        },
        context()));
}

View3D::~View3D()
{
    // RocketFigure3d.cleanup(): no frame from now on. The surface (a child) goes after the members:
    // it no longer sends its events here.
    m_rendering = false;
    if (m_surface != nullptr)
    {
        m_surface->widget().removeEventFilter(this);
    }
}

// ----------------------------------------------------------------------------------- the life

void View3D::startRendering()
{
    // RocketFigure3d.startRendering() and ensureCanvasCreatedOnEdt().
    if (m_unavailable)
    {
        return;
    }
    if (!m_availabilityAsked)
    {
        m_availabilityAsked = true;
        const View3DAvailability availability =
            View3DBackend::availabilityOf(m_services.view3DBackend());
        if (!availability.available)
        {
            showFailure(availability.reason, true);
            return;
        }
    }
    if (m_surface == nullptr)
    {
        if (!makeSurface())
        {
            return;
        }
        if (m_orchestrator == nullptr)
        {
            try
            {
                createScene();
            }
            catch (const std::exception& error)
            {
                // GLScenePanel.createScene() failing inside initializeGL() (glInitFailed): nothing
                // of the scene is kept (createScene() keeps it only once it is whole), the surface
                // is given up and the failure panel shows for the window (showGLInitFailureUI());
                // the error goes on to its report (Guard).
                abandonScene(sceneFailureReason(error));
                throw;
            }
        }
        else
        {
            // A surface made again after a failure: the kept scene on the new surface's sizes
            // (only when they differ: the camera, a pan included, is kept, as Java's
            // rebuildCanvas() restores it), its objects with the new surface's texture lookup
            // (with the changes made meanwhile).
            static_cast<void>(resizeIfChanged(*m_orchestrator, windowSizeOf(m_surface->widget()),
                                              framebufferSizeOf(m_surface->widget())));
            rebuildScene();
            updateZoomState();
        }
    }
    else if (m_synchronizer != nullptr)
    {
        // The design's changes made while the view did not render (Java's GL tasks run at the
        // next frame).
        m_synchronizer->runPendingRebuild();
    }
    m_rendering = true;
    requestFrame();
}

void View3D::stopRendering() noexcept
{
    m_rendering = false;
    // The surface hides: a gesture under way gets no release.
    m_interaction->cancel();
}

bool View3D::makeSurface()
{
    View3DBackend* const backend = m_services.view3DBackend();
    View3DSurface* const surface =
        backend != nullptr ? backend->makeSurface(*this, static_cast<View3DSurfaceHost&>(*this))
                           : nullptr;
    if (surface == nullptr)
    {
        showFailure(noSurfaceReason(), true);
        return false;
    }
    QWidget& widget = surface->widget();
    QTROCKET_ASSERT(widget.parentWidget() == this);
    m_surface = surface;
    ++m_surfacesMade;
    widget.setFocusPolicy(Qt::StrongFocus);
    widget.installEventFilter(this);
    applyCursor();
    // The stack shows the surface at the view's size (QWidget::setVisible() lays the view out
    // before the show), so its first size report is its own.
    m_stack->addWidget(&widget);
    m_stack->setCurrentWidget(&widget);
    // The surface's size now, from the view's (a view never shown has none of its own yet).
    m_stack->activate();
    // Milestone 6 run 4, group V: the surface shows (the design view's overlay goes above it).
    Q_EMIT surfaceChanged();
    return true;
}

void View3D::discardSurface()
{
    if (m_surface == nullptr)
    {
        return;
    }
    QWidget& widget = m_surface->widget();
    m_surface       = nullptr;
    widget.removeEventFilter(this);
    m_interaction->cancel();
    m_stack->removeWidget(&widget);
    widget.hide();
    widget.deleteLater();
    // Milestone 6 run 4, group V: the surface is gone (the design view's overlay hides).
    Q_EMIT surfaceChanged();
}

void View3D::createScene()
{
    // GLScenePanel.createScene(): the orchestrator of the surface's sizes, the scene's objects,
    // the fit. Made aside and kept only once whole: a failure leaves no scene (startRendering()).
    const QSize window       = windowSizeOf(m_surface->widget());
    const QSize framebuffer  = framebufferSizeOf(m_surface->widget());
    auto        orchestrator = std::make_unique<Scene3DOrchestrator>(
        m_document->getRocket(), m_services.preferences(), window.width(), window.height(),
        framebuffer.width(), framebuffer.height());
    // The orchestrator's constructor makes the synchronizer (Scene3DOrchestrator.java:367), and
    // createScene() makes the objects through it (rebuildRocketScene(false)).
    auto synchronizer =
        std::make_unique<SceneSynchronizer>(m_document->getRocket(), *orchestrator, m_selection,
                                            static_cast<SceneSynchronizer::Host&>(*this));
    synchronizer->rebuildRocketScene(false);
    RenderingConfiguration& config = orchestrator->getRenderingConfiguration();
    // The tree's selection kept for the scene (RocketFigure3d's pendingSelection).
    m_selection.setComponents(orchestrator->getObjects(), m_highlighted);
    orchestrator->focusOnRocket();

    // RocketFigure3d's initialization hook (RocketFigure3d.java:184-196): the mode, the carets'
    // visibility, a zoom scale asked for before, the zoom state.
    config.getDisplay().setMode(m_renderMode);
    config.getVisualEffects().setCaretsVisible(m_drawCarets);
    config.notifyListeners();
    if (m_pendingZoomScale.has_value())
    {
        orchestrator->getCameraController().setZoomScale(*m_pendingZoomScale);
    }
    m_orchestrator = std::move(orchestrator);
    m_synchronizer = std::move(synchronizer);
    // The objects of "Show origin axes" and "Show light visualizers" follow the configuration
    // (Java's DisplaySettingsDialog changes them itself, applyVisualEffectsChange()).
    m_configurationConnection = m_orchestrator->getRenderingConfiguration().changed().connect(
        guarded([this] { followVisualEffects(); }, context()));
    updateZoomState();
}

void View3D::abandonScene(const QString& reason)
{
    m_selection.clear();
    discardSurface();
    showFailure(reason, true);
}

void View3D::rebuildScene()
{
    if (m_synchronizer == nullptr || m_surface == nullptr)
    {
        return;
    }
    // Scene3DOrchestrator.rebuildRocketScene(false), RocketSceneSynchronizer's commit: the new
    // objects (turned with the rocket), the selection restored, no refit (but that of a rebuild
    // that waited).
    m_synchronizer->rebuildRocketScene(false);
}

void View3D::followConfiguration()
{
    if (m_synchronizer == nullptr ||
        m_orchestrator->getRenderingConfiguration().getQuality().getQuality() ==
            m_synchronizer->sceneQuality())
    {
        return;
    }
    // DisplaySettingsDialog.applyRenderingChange()'s GL task, rebuildRocketScene(false), which
    // Java runs at the next frame: at once while the view renders, else when it renders again.
    if (m_rendering)
    {
        rebuildScene();
    }
    else
    {
        m_synchronizer->requestRebuild(SceneSynchronizer::CameraUpdate::NONE);
    }
}

void View3D::followVisualEffects()
{
    if (m_orchestrator == nullptr || m_synchronizer == nullptr)
    {
        return;
    }
    const VisualEffectsSettings& effects =
        m_orchestrator->getRenderingConfiguration().getVisualEffects();
    // LightController.setVisualizersVisible(): the scene makes or removes the parts.
    LightModel& lights  = m_orchestrator->getLightModel();
    bool        changed = lights.areVisualizersVisible() != effects.areLightVisualizersVisible();
    lights.setVisualizersVisible(effects.areLightVisualizersVisible());
    // RocketMeshBuilder.rebuildOriginAxes(), when the scene's axes are not the setting's.
    const std::span<const SceneObject> objects   = std::as_const(*m_orchestrator).getObjects();
    const bool                         axesShown = std::ranges::any_of(
        objects, [](const SceneObject& object) { return object.isOriginAxis(); });
    if (axesShown != effects.isOriginAxesVisible())
    {
        m_synchronizer->rebuildOriginAxes();
        changed = true;
    }
    if (changed)
    {
        requestFrame();
    }
}

void View3D::showFailure(const QString& reason, bool permanent)
{
    // RocketFigure3d.showGLInitFailureUI(): no frames, the panel in the view's place.
    m_rendering = false;
    if (permanent)
    {
        m_unavailable = true;
    }
    if (m_failurePanel == nullptr)
    {
        m_failurePanel = makeChild<View3DFailurePanel>(this);
        m_stack->addWidget(m_failurePanel);
    }
    m_failurePanel->setReason(reason);
    m_failurePanel->setBackgroundColor(backgroundColor());
    m_stack->setCurrentWidget(m_failurePanel);
}

// ---------------------------------------------------------------------- the surface's host

std::optional<View3DFrame> View3D::frame(const View3DSurface& surface)
{
    if (&surface != m_surface || !m_rendering || m_orchestrator == nullptr)
    {
        return std::nullopt;
    }
    // GLScenePanel.paintGL(): the frame's camera (the input was applied as it came).
    m_orchestrator->update();
    const RenderingConfiguration& config   = m_orchestrator->getRenderingConfiguration();
    const ViewportDimensions&     viewport = m_orchestrator->getViewport();
    return View3DFrame{
        .objects       = m_orchestrator->getObjects(),
        .selection     = &m_selection,
        .configuration = &config,
        .frame         = {.framebufferWidth  = viewport.getFramebufferWidth(),
                          .framebufferHeight = viewport.getFramebufferHeight(),
                          .background        = m_linearBackground,
                          .renderBackground  = true,
                          .interactionMode   = m_interaction->isInteracting()},
        .preferences   = &m_services.preferences(),
        .camera        = &m_orchestrator->getCamera(),
        .rotation      = &m_orchestrator->getRocketRotation(),
        .lights        = &m_orchestrator->getLightModel(),
        .carets        = m_carets,
        .drawCarets    = config.getVisualEffects().areCaretsVisible(),
        .displayScale  = m_orchestrator->getDisplayScale(),
        .document      = m_document,
    };
}

const OpenRocketDocument& View3D::document() const noexcept
{
    return *m_document;
}

void View3D::surfaceResized(const View3DSurface& surface, QSize windowSize, QSize framebufferSize)
{
    if (&surface != m_surface || m_orchestrator == nullptr)
    {
        return;
    }
    // Scene3DOrchestrator.resize() (GLScenePanel's handlePendingResize()), when the sizes changed:
    // the fit again while it fits.
    if (!resizeIfChanged(*m_orchestrator, windowSize, framebufferSize))
    {
        return;
    }
    updateZoomState();
    requestFrame();
}

void View3D::surfaceFailed(const View3DSurface& surface, const QString& reason)
{
    if (&surface != m_surface)
    {
        return;
    }
    discardSurface();
    showFailure(reason, m_surfacesMade >= kSurfaceAttempts);
}

// ---------------------------------------------------------------- the synchronizer's host

bool View3D::rendersScene() const noexcept
{
    return m_rendering;
}

const Material3DFactory::TextureLoadCheck* View3D::sceneTextureLoadCheck() const noexcept
{
    return m_surface != nullptr ? &m_surface->textureLoadCheck() : nullptr;
}

void View3D::sceneChanged(bool /*rebuilt*/)
{
    // After a refit the zoom state again (RocketFigure3d.updateZoomState()), then a frame.
    updateZoomState();
    requestFrame();
}

// ------------------------------------------------------------------ the interaction's host

Scene3DOrchestrator* View3D::interactionScene() noexcept
{
    return m_orchestrator.get();
}

bool View3D::interactionPanMode() const noexcept
{
    return m_panMode;
}

void View3D::interactionMoved()
{
    // The zoom state after the user's input (the wheel, F), which Java updates after each frame;
    // then a frame.
    updateZoomState();
    requestFrame();
}

void View3D::interactionModeChanged()
{
    requestFrame();
}

void View3D::interactionClicked(const View3DClick& click)
{
    Q_EMIT sceneClicked(click);
}

// ----------------------------------------------------------------------------------- the API

void View3D::setRenderMode(RenderMode mode)
{
    m_renderMode = mode;
    if (m_orchestrator != nullptr)
    {
        // applyViewType(): the mode alone, no notification.
        m_orchestrator->getRenderingConfiguration().getDisplay().setMode(mode);
    }
    requestFrame();
}

void View3D::setHighlightedComponents(std::span<const Uuid> componentIds)
{
    m_highlighted.assign(componentIds.begin(), componentIds.end());
    if (m_orchestrator != nullptr)
    {
        m_selection.setComponents(m_orchestrator->getObjects(), m_highlighted);
    }
    requestFrame();
}

void View3D::setCaretPositions(const Coordinate& cg, const Coordinate& cp, double length)
{
    m_carets = {.cg = cg, .cp = cp, .length = length};
    requestFrame();
}

void View3D::setDrawCarets(bool draw)
{
    m_drawCarets = draw;
    if (m_orchestrator != nullptr)
    {
        // applyCaretVisibility().
        RenderingConfiguration& config = m_orchestrator->getRenderingConfiguration();
        config.getVisualEffects().setCaretsVisible(draw);
        config.notifyListeners();
    }
    requestFrame();
}

void View3D::setDragRotationSensitivity(float sensitivity)
{
    if (m_orchestrator == nullptr)
    {
        return;
    }
    RenderingConfiguration& config = m_orchestrator->getRenderingConfiguration();
    config.getVisualEffects().setDragRotationSensitivity(sensitivity);
    config.notifyListeners();
    requestFrame();
}

void View3D::setPanModeEnabled(bool enabled)
{
    m_panMode = enabled;
    applyCursor();
    requestFrame();
}

void View3D::setZoomScale(double scale)
{
    if (!std::isfinite(scale) || scale <= 0.0)
    {
        return;
    }
    m_pendingZoomScale = scale;
    if (m_orchestrator == nullptr)
    {
        return;
    }
    m_orchestrator->getCameraController().setZoomScale(scale);
    updateZoomState();
    requestFrame();
}

void View3D::zoomToFit()
{
    m_pendingZoomScale = 1.0;
    if (m_orchestrator == nullptr)
    {
        return;
    }
    m_orchestrator->resetViewAndFocusOnRocket();
    updateZoomState();
    requestFrame();
}

void View3D::setCustomBackgroundColor(const QColor& color)
{
    m_customBackground = color;
    applyBackground();
}

QColor View3D::backgroundColor() const
{
    // getBackgroundColor(): the custom colour, else the theme's (UITheme's background).
    return m_customBackground.isValid()
               ? m_customBackground
               : ThemeColors::color(ThemeColors::Key::BACKGROUND, palette());
}

void View3D::setCustomTextColor(const QColor& color)
{
    m_customText = color;
    updateFigure();
}

RenderingConfiguration* View3D::renderingConfiguration() noexcept
{
    return m_orchestrator != nullptr ? &m_orchestrator->getRenderingConfiguration() : nullptr;
}

const RenderingConfiguration* View3D::renderingConfiguration() const noexcept
{
    return m_orchestrator != nullptr ? &m_orchestrator->getRenderingConfiguration() : nullptr;
}

void View3D::updateFigure()
{
    followConfiguration();
    requestFrame();
}

void View3D::refreshFromPreferences()
{
    applyGraphicsPreferences(true);
    requestFrame();
}

bool View3D::eventFilter(QObject* watched, QEvent* event)
{
    if (event != nullptr && m_surface != nullptr && watched == &m_surface->widget())
    {
        bool taken = false;
        Guard::run([this, event, &taken] { taken = m_interaction->handleEvent(*event); },
                   context());
        if (taken)
        {
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void View3D::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange)
    {
        Guard::run([this] { applyBackground(); }, context());
    }
}

// ------------------------------------------------------------------------------- the helpers

void View3D::applyBackground()
{
    // RocketFigure3d.applyBackgroundColor(); on a theme change GLScenePanel.applyThemeBackground()
    // applied the theme's colour even over a custom one: OpenRocket bug 121, fixed here.
    const QColor shown = backgroundColor();
    m_linearBackground = ColorConversion::linearColor(shown);
    if (m_failurePanel != nullptr)
    {
        m_failurePanel->setBackgroundColor(shown);
    }
    requestFrame();
}

void View3D::applyCursor()
{
    if (m_surface == nullptr)
    {
        return;
    }
    // GLScenePanel.setPanModeEnabled(): the move cursor, else the default.
    QWidget& widget = m_surface->widget();
    if (m_panMode)
    {
        widget.setCursor(Qt::SizeAllCursor);
    }
    else
    {
        widget.unsetCursor();
    }
}

void View3D::applyGraphicsPreferences(bool dragSensitivity)
{
    if (m_orchestrator == nullptr)
    {
        return;
    }
    // GLScenePanel.applyLiveGraphicsPreferences(): the two flags, notified when one changed.
    const Preferences& preferences = m_services.preferences();
    const bool reduce = View3DPreferences::shouldReduceEffectsDuringInteraction(preferences);
    const bool msaa   = View3DPreferences::isMsaaEnabled(preferences);
    RenderingConfiguration&  config  = m_orchestrator->getRenderingConfiguration();
    GraphicsQualitySettings& quality = config.getQuality();
    bool                     changed =
        quality.shouldReduceEffectsDuringInteraction() != reduce || quality.isMsaaEnabled() != msaa;
    quality.setReduceEffectsDuringInteraction(reduce);
    quality.setMsaaEnabled(msaa);
    if (dragSensitivity)
    {
        // The Graphics page's live drag sensitivity, read again (OpenRocket bug 123).
        VisualEffectsSettings& effects = config.getVisualEffects();
        const float            before  = effects.getDragRotationSensitivity();
        effects.setDragRotationSensitivity(
            View3DPreferences::getDragRotationSensitivity(preferences));
        changed = changed || before != effects.getDragRotationSensitivity();
    }
    if (changed)
    {
        config.notifyListeners();
    }
}

void View3D::updateZoomState()
{
    if (m_orchestrator == nullptr)
    {
        return;
    }
    // RocketFigure3d.updateZoomState().
    const double zoomScale = m_orchestrator->getCameraController().getZoomScale();
    const bool   fitting   = m_orchestrator->getCameraController().isZoomFitting();
    if (std::abs(zoomScale - m_zoomScale) <= kZoomChangeTolerance && fitting == m_zoomFitting)
    {
        return;
    }
    m_zoomScale   = zoomScale;
    m_zoomFitting = fitting;
    Q_EMIT zoomChanged();
}

void View3D::requestFrame()
{
    if (m_rendering && m_surface != nullptr)
    {
        m_surface->requestFrame();
    }
}

}  // namespace QtRocket::Gui
