#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include <QImage>
#include <QMetaObject>
#include <QOpenGLWidget>
#include <QSize>
#include <QString>

#include "QtRocket/figure3d/Material3DFactory.h"
#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/util/View3DSurface.h"
#include "QtRocket/util/Error.h"

class QEvent;
class QWidget;

namespace QtRocket
{
class RenderingConfiguration;
}  // namespace QtRocket

namespace QtRocket::Gui
{

class View3DSurfaceHost;
struct View3DFrame;

/// The OpenGL surface of a window's 3D view (util/View3DSurface, whose contract it keeps): the
/// QOpenGLWidget that draws the frames its host gives it (View3DSurfaceHost::frame(), the GUI area
/// figure3d's View3D) with RealisticRenderer. OpenRocket's GLScenePanel, its OpenGL half (initGL(),
/// configureGlState(), paintGL(), render(), disposeGL(); GLScenePanel.java:842-1020, 1322-1385):
/// the scene, the camera and the input are the host's (GLScenePanel's GL-free half is View3D's).
/// DesktopView3DBackend makes it (makeSurface()) at a window's first switch to 3D, after its probe
/// said OpenGL can show the view; no test outside a gl suite makes one (on the offscreen platform a
/// QOpenGLWidget warns when it is made).
///
/// Its life (CLAUDE.md's OpenGL bullet):
/// - Made: a child of the host's widget (makeChild(), Qt owns it), focus policy Qt::StrongFocus
///   (the view's keys), its texture lookup (DecalTextureLookup of the host's document's images,
///   with the largest texture size the backend's probe read) made at once, before any OpenGL
///   context, and kept for the widget's life: textureLoadCheck() is that lookup's check, which the
///   host gives the scene's objects as it makes them. No OpenGL yet: Qt makes the widget's context
///   when it is first shown or grabbed (grabFramebuffer()).
/// - initializeGL() (initGL()): the context's state (GlSceneState::configure(): the depth test,
///   culling and GL_FRAMEBUFFER_SRGB on, before anything is made or drawn), the release of the
///   renderer hooked to the context's aboutToBeDestroyed(), and the renderer
///   (RealisticRenderer::create() through the renderer factory, with the host's configuration and
///   frame size, GlErrors::beginResourceCreation() first; Qt's warnings meanwhile held with
///   QtMessageHold into the reason of a failure) when the host gives a frame then; else at the
///   first paint that has one.
/// - resizeGL() (the resize listener and handlePendingResize()): the host told the widget's size
///   and its framebuffer's (the size times devicePixelRatio(), as Qt sizes the widget's framebuffer
///   object), as at every change of the device pixel ratio too, and at initializeGL() and every
///   paint when they changed since they were last told (handlePendingResize() at each paintGL():
///   Qt makes the framebuffer object at a grab without resizeGL(), at the size of the moment).
/// - paintGL() (paintGL() and renderer.render()): the host's frame (none: nothing drawn: the host
///   does not render, or has no scene yet), the renderer made if it is not yet, the frame rendered
///   and presented into the widget's framebuffer object (defaultFramebufferObject()).
/// - aboutToBeDestroyed() of the context (disposeGL(), cleanupGLResources()) and the destructor:
///   the renderer released with the context current (RealisticRenderer::release()). A widget that
///   changes its top-level window loses its context (Qt makes another, as after a grab before it
///   was shown): the next initializeGL() makes a renderer again.
/// - captureFrame() (GLScenePanel.requestImageCapture() and handleExport(), Milestone 6 run 4,
///   part V3): the host's frame of the moment, rendered with the widget's renderer (made as at a
///   paint when there is none yet) and presented through the gamma pass into a framebuffer object
///   of its own (a QOpenGLFramebufferObject of GL_RGBA8, its size the frame's), read back
///   (glReadPixels() of its colour attachment, captureResolvedFramebuffer() and bufferToImage():
///   the rows turned top down, the alpha straight), the framebuffer bindings it found (after
///   makeCurrent(): the widget's own framebuffer object, which Qt records as bound) bound again, as
///   captureResolvedFramebuffer() binds its previousFramebuffer again, and the OpenGL errors
///   checked, with the context made current (makeCurrent()) and released (doneCurrent()) around it
///   all; the framebuffer object is deleted with the context current. An OpenGL error left before
///   the capture (by Qt or the frame before: it would fail the next paint, "before 3D view
///   frame"), a frame that fails, a renderer that cannot be made and an exception (reported
///   through Guard) fail the widget as a paint's do; a framebuffer object that cannot be made or
///   an OpenGL error of the readback fails the capture alone (its errors cleared: none is left for
///   the next frame).
/// - A failure (render()'s catch, glInitFailureCallback and reportFatalRenderException()): no
///   context (a widget shown with a size that Qt gave no valid context by the next turn of the
///   event loop: Qt warned why), functions without OpenGL 3.2's core, a renderer that cannot be
///   made, a frame that fails (a pass's Result), or an exception out of initializeGL(), resizeGL()
///   or paintGL() (reported through Guard as well, the internal error OpenRocket reports: a
///   BugError that left paintGL() would end the program on macOS): the widget draws nothing more
///   and tells the host once, with the reason, from a zero-time QTimer
///   (View3DSurfaceHost::surfaceFailed(), never from inside initializeGL() or paintGL()), which
///   gives the widget up (deleteLater()) and shows its failure panel.
///
/// The default surface format is the process's (util/DefaultSurfaceFormat: OpenGL 3.2 core,
/// samples 0): the widget never changes it, and the renderer's own framebuffers hold its
/// multisampling (no Qt::AA_ShareOpenGLContexts). The host is never called from the destructor or
/// from aboutToBeDestroyed().
///
/// Deviations from OpenRocket: no render thread (O-M6-18: a frame is the widget's paint on the GUI
/// thread, asked for by requestFrame(), Qt's update()); no robust context and no recovery from a
/// context reset, no LWJGL capabilities, no GL debug output, no frame export queue and no debug
/// counters (O-M6-18); a capture is drawn at once, outside a paint, into a framebuffer object of
/// its own through the gamma present (Java's export request waits for the render thread's next
/// frame and reads the renderer's resolved framebuffer, with a timeout of its own), and its pixels
/// whose alpha is below 1 (none where the frame draws its background) are made straight in their
/// sRGB values by Qt (Java's bufferToImage() divides in linear light); the renderer is made at the
/// first paint that has a frame when the host gave
/// none at initializeGL() (Java makes it in initGL() from the scene it makes there; here the host
/// made its scene before); GlErrors::beginResourceCreation() runs before the renderer is made
/// (Java's runs before the meshes' upload, RocketMeshBuilder.prepareSnapshot(), which QtRocket does
/// at the first draw), and RealisticRenderer::render() runs it at every frame; the sizes are told
/// at each resize and compared with those last told at each paint (Java compares them with the
/// viewport's at each paint, handlePendingResize()); every failure goes to the host, which shows
/// its panel (Java: a failure before the canvas was initialized shows the panel, one afterwards
/// stops the canvas and reports a BugException; H1's retry rule, View3D.h), and only an exception
/// is reported as an internal error (a failed Result is the panel's reason alone). For the GUI
/// thread only.
class GlSceneWidget final : public QOpenGLWidget, public View3DSurface
{
    Q_OBJECT

public:
    /// Makes the renderer of a context: RealisticRenderer::create() of the functions, the texture
    /// lookup, the view's configuration and the framebuffer size, in the application (with the
    /// GPU's memory profile detected in the context, as Java's); a test's may fail or inject a
    /// profile.
    using RendererFactory = std::function<Result<std::unique_ptr<RealisticRenderer>>(
        const GlFunctions& gl, DecalTextureLookup& textureLookup,
        const RenderingConfiguration& configuration, int framebufferWidth, int framebufferHeight)>;

    /// The surface of @p host (which outlives it), a child of @p parent (the host's widget), whose
    /// textures are at most @p maxTextureSize texels wide and high (the backend's probe's
    /// GL_MAX_TEXTURE_SIZE; positive) and whose renderers @p rendererFactory makes (not empty).
    GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize, RendererFactory rendererFactory,
                  QWidget* parent);
    /// The application's surface: the renderers of applicationRenderers().
    GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize, QWidget* parent);
    ~GlSceneWidget() override;

    GlSceneWidget(const GlSceneWidget&)            = delete;
    GlSceneWidget& operator=(const GlSceneWidget&) = delete;
    GlSceneWidget(GlSceneWidget&&)                 = delete;
    GlSceneWidget& operator=(GlSceneWidget&&)      = delete;

    /// The application's renderers: RealisticRenderer::create() with the GPU's memory profile
    /// detected in the context (GpuMemoryProfile::detect()).
    [[nodiscard]] static RendererFactory applicationRenderers();

    // View3DSurface
    [[nodiscard]] QWidget& widget() noexcept override { return *this; }
    /// Qt's update(): a paint at the next turn of the event loop (several before it make one);
    /// nothing once the widget failed.
    void                                                     requestFrame() override;
    [[nodiscard]] const Material3DFactory::TextureLoadCheck& textureLoadCheck()
        const noexcept override
    {
        return m_textureLoadCheck;
    }
    /// The host's frame of the moment as an image (View3DSurface::captureFrame(); the class
    /// comment): its framebuffer size, sRGB, Format_ARGB32 at a device pixel ratio of 1. Fails
    /// when the widget failed (its reason), has no OpenGL context yet (noContextYetReason()), the
    /// host gives no frame (noFrameReason()), or the frame or the capture fails.
    [[nodiscard]] Result<QImage> captureFrame() override;

    /// The widget's texture lookup (made at construction, kept for its life).
    [[nodiscard]] const DecalTextureLookup& textureLookup() const noexcept
    {
        return m_textureLookup;
    }
    /// The renderer of the widget's context, null before it is made, after its context went and
    /// after a failure to make it.
    [[nodiscard]] const RealisticRenderer* renderer() const noexcept { return m_renderer.get(); }
    /// How many renderers the widget made (one per context, unless one failed).
    [[nodiscard]] int renderersMade() const noexcept { return m_renderersMade; }
    /// How many frames the widget rendered and presented.
    [[nodiscard]] int framesRendered() const noexcept { return m_framesRendered; }
    /// How many frames captureFrame() drew and read back.
    [[nodiscard]] int framesCaptured() const noexcept { return m_framesCaptured; }
    /// Whether the widget failed (it draws nothing more).
    [[nodiscard]] bool hasFailed() const noexcept { return m_failure.has_value(); }
    /// Why it failed, empty when it did not.
    [[nodiscard]] QString failureReason() const { return m_failure.value_or(QString()); }

    /// The reason of a widget that got no OpenGL context from Qt (Qt warned why).
    [[nodiscard]] static QString noContextReason();
    /// The reason of an exception out of the widget's OpenGL callbacks (reported through Guard).
    [[nodiscard]] static QString internalErrorReason();
    /// Why captureFrame() of a widget that has no OpenGL context yet (never shown or grabbed)
    /// fails.
    [[nodiscard]] static QString noContextYetReason();
    /// Why captureFrame() fails while the host gives no frame (it does not render, or has no
    /// scene).
    [[nodiscard]] static QString noFrameReason();

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void paintGL() override;
    /// After Qt's handling: a widget that was shown or resized without getting its context fails
    /// (noContextReason()); a new device pixel ratio is told to the host.
    bool event(QEvent* event) override;

private:
    /// initializeGL()'s body.
    void initializeContext();
    /// paintGL()'s body.
    void paintFrame();
    /// captureFrame()'s body, with the context current.
    [[nodiscard]] Result<QImage> captureInContext();
    /// Makes the renderer for @p frame in the current context: false, after fail(), when it cannot.
    bool makeRenderer(const View3DFrame& frame);
    /// The renderer released with the context current (makeCurrent()), and forgotten.
    void releaseRenderer();
    /// Tells the host the widget's size and its framebuffer's, when one changed since the last time
    /// (or always, with @p always).
    void reportSize(bool always);
    /// Checks at the next turn of the event loop (once for several asks) that a widget shown with
    /// a size got its context from Qt; else it fails (noContextReason()).
    void scheduleContextCheck();
    /// The widget failed for @p reason: no more frames, and the host told from a zero-time QTimer.
    /// Only the first reason counts.
    void fail(const QString& reason);
    /// Runs @p body of an OpenGL callback: an exception out of it is reported (Guard) and fails
    /// the widget.
    template <class Body>
    void guardedCallback(Body&& body);

    View3DSurfaceHost* m_host;
    /// Before the renderer: its decal textures refer to it.
    DecalTextureLookup                  m_textureLookup;
    Material3DFactory::TextureLoadCheck m_textureLoadCheck;
    RendererFactory                     m_rendererFactory;
    std::unique_ptr<RealisticRenderer>  m_renderer;
    /// The connection to the current context's aboutToBeDestroyed().
    QMetaObject::Connection m_contextConnection;
    /// The sizes last told to the host (window, framebuffer).
    std::optional<std::pair<QSize, QSize>> m_reportedSizes;
    std::optional<QString>                 m_failure;
    bool                                   m_contextCheckPending{false};
    int                                    m_renderersMade{0};
    int                                    m_framesRendered{0};
    int                                    m_framesCaptured{0};
};

}  // namespace QtRocket::Gui
