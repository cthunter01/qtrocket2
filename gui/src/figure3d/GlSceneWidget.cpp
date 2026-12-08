#include "QtRocket/gui/figure3d/GlSceneWidget.h"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <QDebug>
#include <QEvent>
#include <QMessageLogContext>
#include <QObject>
#include <QOpenGLContext>
#include <QOpenGLWidget>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QWidget>
#include <Qt>
#include <QtContainerFwd>

#include "QtRocket/gui/figure3d/DecalTextureLookup.h"
#include "QtRocket/gui/figure3d/GlErrors.h"
#include "QtRocket/gui/figure3d/GlFunctions.h"
#include "QtRocket/gui/figure3d/GlSceneState.h"
#include "QtRocket/gui/figure3d/QtMessageHold.h"
#include "QtRocket/gui/figure3d/RealisticRenderer.h"
#include "QtRocket/gui/util/Guard.h"
#include "QtRocket/gui/util/QtStrings.h"
#include "QtRocket/gui/util/View3DFrame.h"
#include "QtRocket/gui/util/View3DSurfaceHost.h"
#include "QtRocket/util/BugError.h"
#include "QtRocket/util/Error.h"

namespace QtRocket::Gui
{

namespace
{

/// The context of the widget's reports (Guard).
[[nodiscard]] QString callbackContext()
{
    return QStringLiteral("3D view's OpenGL surface");
}

/// The renderer's input of the host's @p frame (the same pointers, valid during the paint).
[[nodiscard]] RealisticRenderer::FrameInput inputOf(const View3DFrame& frame)
{
    return RealisticRenderer::FrameInput{
        .objects       = frame.objects,
        .selection     = frame.selection,
        .configuration = frame.configuration,
        .frame         = frame.frame,
        .preferences   = frame.preferences,
        .camera        = frame.camera,
        .rotation      = frame.rotation,
        .lights        = frame.lights,
        .carets =
            RealisticRenderer::DesignCarets{
                .cg = frame.carets.cg, .cp = frame.carets.cp, .length = frame.carets.length},
        .displayScale = frame.displayScale};
}

/// @p reason with Qt's @p messages, held back while it came about: "<reason> (Qt: <messages>)",
/// as GlSupport::availability() gives a context's failure.
[[nodiscard]] QString withQtMessages(const QString& reason, const std::vector<QString>& messages)
{
    if (messages.empty())
    {
        return reason;
    }
    const QStringList list(messages.begin(), messages.end());
    return QStringLiteral("%1 (Qt: %2)").arg(reason, list.join(QStringLiteral("; ")));
}

}  // namespace

GlSceneWidget::GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize,
                             RendererFactory rendererFactory, QWidget* parent)
  : QOpenGLWidget(parent),
    m_host(&host),
    m_textureLookup(maxTextureSize, DecalTextureLookup::imagesOf(host.document())),
    m_textureLoadCheck(m_textureLookup.loadCheck()),
    m_rendererFactory(std::move(rendererFactory))
{
    QTROCKET_ASSERT(m_rendererFactory != nullptr);
    setObjectName(QStringLiteral("glSceneWidget"));
    // The view's keys need the focus (a QOpenGLWidget takes none by default).
    setFocusPolicy(Qt::StrongFocus);
}

GlSceneWidget::GlSceneWidget(View3DSurfaceHost& host, int maxTextureSize, QWidget* parent)
  : GlSceneWidget(host, maxTextureSize, applicationRenderers(), parent)
{
}

GlSceneWidget::~GlSceneWidget()
{
    // The renderer released with its context current, before QOpenGLWidget's destructor deletes the
    // context (whose aboutToBeDestroyed() must not reach this half-destroyed widget any more).
    QObject::disconnect(m_contextConnection);
    static_cast<void>(Guard::run([this] { releaseRenderer(); }, callbackContext()));
}

GlSceneWidget::RendererFactory GlSceneWidget::applicationRenderers()
{
    return [](const GlFunctions& gl, DecalTextureLookup& textureLookup,
              const RenderingConfiguration& configuration, int framebufferWidth,
              int framebufferHeight) {
        return RealisticRenderer::create(gl, textureLookup, configuration, framebufferWidth,
                                         framebufferHeight);
    };
}

void GlSceneWidget::requestFrame()
{
    if (!hasFailed())
    {
        update();
    }
}

QString GlSceneWidget::noContextReason()
{
    return QStringLiteral("the 3D view's OpenGL widget got no OpenGL context");
}

QString GlSceneWidget::internalErrorReason()
{
    return QStringLiteral("the 3D view failed while initializing or rendering (an internal error)");
}

// ------------------------------------------------------------------- the OpenGL callbacks

template <class Body>
void GlSceneWidget::guardedCallback(Body&& body)
{
    if (hasFailed())
    {
        return;
    }
    if (!Guard::run(std::forward<Body>(body), callbackContext()))
    {
        fail(internalErrorReason());
    }
}

void GlSceneWidget::initializeGL()
{
    guardedCallback([this] { initializeContext(); });
}

void GlSceneWidget::resizeGL(int /*width*/, int /*height*/)
{
    // Qt gives the logical size; the framebuffer is the size times the device pixel ratio.
    guardedCallback([this] { reportSize(true); });
}

void GlSceneWidget::paintGL()
{
    guardedCallback([this] { paintFrame(); });
}

bool GlSceneWidget::event(QEvent* event)
{
    const bool handled = QOpenGLWidget::event(event);
    switch (event->type())
    {
        case QEvent::Show:
        case QEvent::Resize:
            scheduleContextCheck();
            break;
        case QEvent::DevicePixelRatioChange:
            // Qt made the framebuffer object again at the new ratio, without resizeGL().
            if (isValid())
            {
                guardedCallback([this] { reportSize(false); });
            }
            break;
        default:
            break;
    }
    return handled;
}

void GlSceneWidget::initializeContext()
{
    // A renderer of a context that went without telling (its names went with it): forgotten.
    m_renderer.reset();
    QObject::disconnect(m_contextConnection);
    m_contextConnection = connect(context(), &QOpenGLContext::aboutToBeDestroyed, this,
                                  guarded([this] { releaseRenderer(); }, callbackContext()));
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        fail(QtStrings::fromUtf8(gl.error().message));
        return;
    }
    // GLScenePanel.configureGlState(): before anything is made or drawn.
    GlSceneState::configure(*gl);
    // handlePendingResize(): Qt makes a context at a grab without resizeGL(), at the widget's size
    // of the moment, which the host may not know yet (a widget resized while it was hidden).
    reportSize(false);
    // GLScenePanel.createScene(): the renderer, when the host has a frame now (it made its scene
    // before the widget was shown); else at the first paint that has one.
    if (const std::optional<View3DFrame> frame = m_host->frame(*this); frame.has_value())
    {
        static_cast<void>(makeRenderer(*frame));
    }
}

void GlSceneWidget::paintFrame()
{
    // paintGL()'s handlePendingResize(): the sizes compared at every paint, as Qt makes the
    // widget's framebuffer object again without resizeGL() (a grab of a widget resized while it
    // was hidden, a new device pixel ratio).
    reportSize(false);
    const std::optional<View3DFrame> frame = m_host->frame(*this);
    if (!frame.has_value())
    {
        return;
    }
    if (m_renderer == nullptr && !makeRenderer(*frame))
    {
        return;
    }
    // renderer.render(sceneView, true), then presentResolvedToCurrentFramebuffer(): into the
    // widget's framebuffer object, which Qt bound for the paint.
    const Result<void> drawn = m_renderer->render(inputOf(*frame), defaultFramebufferObject());
    if (!drawn.has_value())
    {
        fail(QtStrings::fromUtf8(drawn.error().message));
        return;
    }
    ++m_framesRendered;
}

bool GlSceneWidget::makeRenderer(const View3DFrame& frame)
{
    const Result<GlFunctions> gl = GlFunctions::current();
    if (!gl.has_value())
    {
        fail(QtStrings::fromUtf8(gl.error().message));
        return false;
    }
    // The flags Qt's own setup may have left (a transient GL_INVALID_FRAMEBUFFER_OPERATION of the
    // native window's) cleared, so that the renderer's check sees its own errors alone.
    if (const Result<void> begun = GlErrors::beginResourceCreation(*gl, "3D view initialization");
        !begun.has_value())
    {
        fail(QtStrings::fromUtf8(begun.error().message));
        return false;
    }
    std::vector<QString>                       messages;
    Result<std::unique_ptr<RealisticRenderer>> made = [&] {
        QtMessageHold                              hold;
        Result<std::unique_ptr<RealisticRenderer>> renderer =
            m_rendererFactory(*gl, m_textureLookup, *frame.configuration,
                              frame.frame.framebufferWidth, frame.frame.framebufferHeight);
        messages = hold.release();
        return renderer;
    }();
    if (!made.has_value())
    {
        fail(withQtMessages(QtStrings::fromUtf8(made.error().message), messages));
        return false;
    }
    // Nothing failed: what Qt said meanwhile is given back to the log.
    for (const QString& message : messages)
    {
        qWarning().noquote() << message;
    }
    m_renderer = std::move(*made);
    ++m_renderersMade;
    return true;
}

void GlSceneWidget::releaseRenderer()
{
    if (m_renderer == nullptr)
    {
        return;
    }
    // cleanupGLResources(): with the context current (Qt lets a slot of aboutToBeDestroyed() make
    // it current, as the destructor does).
    makeCurrent();
    m_renderer->release();
    m_renderer.reset();
    doneCurrent();
}

void GlSceneWidget::reportSize(bool always)
{
    const QSize                   windowSize      = size();
    const QSize                   framebufferSize = size() * devicePixelRatio();
    const std::pair<QSize, QSize> sizes{windowSize, framebufferSize};
    if (!always && m_reportedSizes == sizes)
    {
        return;
    }
    m_reportedSizes = sizes;
    m_host->surfaceResized(*this, windowSize, framebufferSize);
}

void GlSceneWidget::scheduleContextCheck()
{
    if (m_contextCheckPending || hasFailed())
    {
        return;
    }
    m_contextCheckPending = true;
    // At the next turn: Qt makes the context at the widget's first resize or show, and may make it
    // again at the show (after a grab before it), so a widget is judged after both.
    const QObject* const receiver = this;
    QTimer::singleShot(0, receiver,
                       guarded(
                           [this] {
                               m_contextCheckPending = false;
                               if (!hasFailed() && isVisible() && !size().isEmpty() && !isValid())
                               {
                                   fail(noContextReason());
                               }
                           },
                           callbackContext()));
}

void GlSceneWidget::fail(const QString& reason)
{
    if (hasFailed())
    {
        return;
    }
    m_failure = reason;
    // Never from inside initializeGL() or paintGL(): the host replaces the widget at once.
    const QObject* const receiver = this;
    QTimer::singleShot(
        0, receiver,
        guarded([this] { m_host->surfaceFailed(*this, failureReason()); }, callbackContext()));
}

}  // namespace QtRocket::Gui
